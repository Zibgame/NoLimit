#include <NoLimit/Capture/IFrameSource.hpp>
#include <NoLimit/Core/Windows.hpp>
#include <wincodec.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <algorithm>
#include <cstring>
#include <cwctype>
#include <limits>

namespace nolimit::capture {
namespace {
std::size_t frame_bytes(const UINT width, const UINT height) {
    if (width == 0 || height == 0 || width > 8192 || height > 8192)
        throw std::runtime_error("Unsupported frame dimensions (1..8192)");
    return static_cast<std::size_t>(width) * height * 4;
}
class StillSource final : public IFrameSource {
public:
    explicit StillSource(const std::filesystem::path& path) {
        if (path.empty()) {
            width_ = 640; height_ = 480;
            pixels_.resize(frame_bytes(width_, height_));
            for (std::size_t i = 0; i < pixels_.size(); i += 4) {
                pixels_[i] = 40; pixels_[i+1] = 30; pixels_[i+2] = 20; pixels_[i+3] = 255;
            }
        } else {
            ComPtr<IWICImagingFactory> factory;
            check(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                   IID_PPV_ARGS(factory.GetAddressOf())), "WIC factory");
            ComPtr<IWICBitmapDecoder> decoder;
            check(factory->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ,
                 WICDecodeMetadataCacheOnLoad, &decoder), "WIC open image");
            ComPtr<IWICBitmapFrameDecode> image;
            check(decoder->GetFrame(0, &image), "WIC GetFrame");
            check(image->GetSize(&width_, &height_), "WIC GetSize");
            pixels_.resize(frame_bytes(width_, height_));
            ComPtr<IWICFormatConverter> converter;
            check(factory->CreateFormatConverter(&converter), "WIC converter");
            check(converter->Initialize(image.Get(), GUID_WICPixelFormat32bppBGRA,
                 WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom), "WIC BGRA");
            check(converter->CopyPixels(nullptr, width_*4, static_cast<UINT>(pixels_.size()), pixels_.data()), "WIC CopyPixels");
        }
    }
    bool read(Frame& frame) override {
        frame.width = width_; frame.height = height_;
        frame.bgra.resize(pixels_.size());
        std::memcpy(frame.bgra.data(), pixels_.data(), pixels_.size());
        frame.media_time = std::chrono::nanoseconds(index_++ * 33'333'333);
        return true;
    }
private:
    UINT width_{}, height_{};
    std::int64_t index_{};
    std::vector<std::uint8_t> pixels_;
};
class MfSession final {
public:
    MfSession() { check(MFStartup(MF_VERSION, MFSTARTUP_FULL), "MFStartup"); }
    ~MfSession() { MFShutdown(); }
    MfSession(const MfSession&) = delete;
    MfSession& operator=(const MfSession&) = delete;
};
class BufferLock final {
public:
    explicit BufferLock(IMFMediaBuffer* buffer) : buffer_(buffer) {
        buffer_->QueryInterface(IID_PPV_ARGS(two_d_.GetAddressOf()));
        if (two_d_) {
            check(two_d_->Lock2D(&data_, &pitch_), "Lock2D"); locked2d_ = true;
        } else {
            check(buffer_->Lock(&data_, nullptr, &size_), "Buffer Lock"); locked_ = true;
        }
    }
    ~BufferLock() { if (locked2d_) two_d_->Unlock2D(); else if (locked_) buffer_->Unlock(); }
    BufferLock(const BufferLock&) = delete;
    BufferLock& operator=(const BufferLock&) = delete;
    BYTE* data() const noexcept { return data_; }
    LONG pitch() const noexcept { return pitch_; }
    DWORD size() const noexcept { return size_; }
    bool is2d() const noexcept { return locked2d_; }
private:
    IMFMediaBuffer* buffer_;
    ComPtr<IMF2DBuffer> two_d_;
    BYTE* data_{};
    LONG pitch_{};
    DWORD size_{};
    bool locked_{}, locked2d_{};
};
class VideoSource final : public IFrameSource {
public:
    explicit VideoSource(const std::filesystem::path& path) {
        ComPtr<IMFAttributes> attributes;
        check(MFCreateAttributes(&attributes, 2), "MF attributes");
        check(attributes->SetUINT32(MF_SOURCE_READER_ENABLE_VIDEO_PROCESSING, TRUE), "MF video processing");
        check(MFCreateSourceReaderFromURL(path.c_str(), attributes.Get(), &reader_), "MF open video");
        check(reader_->SetStreamSelection(MF_SOURCE_READER_ALL_STREAMS, FALSE), "MF deselect");
        check(reader_->SetStreamSelection(MF_SOURCE_READER_FIRST_VIDEO_STREAM, TRUE), "MF video stream");
        ComPtr<IMFMediaType> type;
        check(MFCreateMediaType(&type), "MF media type");
        check(type->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video), "MF video");
        check(type->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_RGB32), "MF RGB32");
        check(reader_->SetCurrentMediaType(MF_SOURCE_READER_FIRST_VIDEO_STREAM, nullptr, type.Get()), "MF output type");
    }
    bool read(Frame& frame) override {
        ComPtr<IMFSample> sample;
        DWORD flags{};
        LONGLONG timestamp{};
        do {
            check(reader_->ReadSample(MF_SOURCE_READER_FIRST_VIDEO_STREAM, 0, nullptr, &flags, &timestamp, &sample), "MF ReadSample");
            if (flags & MF_SOURCE_READERF_ERROR) throw std::runtime_error("Media Foundation stream error");
            if (flags & MF_SOURCE_READERF_ENDOFSTREAM) return false;
        } while (!sample);
        ComPtr<IMFMediaType> type;
        check(reader_->GetCurrentMediaType(MF_SOURCE_READER_FIRST_VIDEO_STREAM, &type), "MF current type");
        UINT width{}, height{};
        check(MFGetAttributeSize(type.Get(), MF_MT_FRAME_SIZE, &width, &height), "MF frame size");
        frame.bgra.resize(frame_bytes(width, height));
        ComPtr<IMFMediaBuffer> buffer;
        check(sample->ConvertToContiguousBuffer(&buffer), "MF contiguous buffer");
        BufferLock lock(buffer.Get());
        LONG pitch = lock.pitch();
        if (!lock.is2d()) {
            UINT32 raw_stride{};
            if (SUCCEEDED(type->GetUINT32(MF_MT_DEFAULT_STRIDE, &raw_stride))) pitch = static_cast<LONG>(raw_stride);
            else check(MFGetStrideForBitmapInfoHeader(MFVideoFormat_RGB32.Data1, width, &pitch), "MF stride");
            const auto needed = static_cast<std::uint64_t>(pitch < 0 ? -static_cast<std::int64_t>(pitch) : pitch) * height;
            if (needed > lock.size()) throw std::runtime_error("Truncated video buffer");
        }
        if (static_cast<std::int64_t>(pitch < 0 ? -static_cast<std::int64_t>(pitch) : pitch) < width * 4LL)
            throw std::runtime_error("Invalid video pitch");
        const BYTE* top = lock.data();
        if (!lock.is2d() && pitch < 0) top += static_cast<std::size_t>(-static_cast<std::int64_t>(pitch)) * (height-1);
        for (UINT y = 0; y < height; ++y)
            std::memcpy(frame.bgra.data() + static_cast<std::size_t>(y)*width*4,
                        top + static_cast<std::ptrdiff_t>(y)*pitch, width*4);
        // MF RGB32 has an unused alpha byte.
        for (std::size_t i=3; i<frame.bgra.size(); i+=4) frame.bgra[i]=255;
        frame.width = width; frame.height = height;
        frame.media_time = std::chrono::nanoseconds(timestamp * 100);
        return true;
    }
private:
    MfSession session_; // outlives reader
    ComPtr<IMFSourceReader> reader_;
};
}
std::unique_ptr<IFrameSource> make_source(const std::filesystem::path& path) {
    if (path.empty()) return std::make_unique<StillSource>(path);
    auto extension = path.extension().wstring();
    std::transform(extension.begin(), extension.end(), extension.begin(), [](wchar_t c) { return static_cast<wchar_t>(towlower(c)); });
    if (extension == L".png" || extension == L".jpg" || extension == L".jpeg" ||
        extension == L".bmp" || extension == L".tif" || extension == L".tiff")
        return std::make_unique<StillSource>(path);
    return std::make_unique<VideoSource>(path);
}
}
