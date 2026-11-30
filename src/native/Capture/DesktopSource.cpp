#include <NoLimit/Capture/IFrameSource.hpp>
#include <NoLimit/Core/Windows.hpp>
#include <d3d11.h>
#include <dxgi1_2.h>
#include <cstring>
#include <stop_token>
#include <algorithm>

namespace nolimit::capture {
namespace {
class AcquiredFrame final {
public:
    explicit AcquiredFrame(IDXGIOutputDuplication* duplication) noexcept : duplication_(duplication) {}
    ~AcquiredFrame() { duplication_->ReleaseFrame(); }
    AcquiredFrame(const AcquiredFrame&) = delete;
    AcquiredFrame& operator=(const AcquiredFrame&) = delete;
private:
    IDXGIOutputDuplication* duplication_;
};
class TextureMap final {
public:
    TextureMap(ID3D11DeviceContext* context, ID3D11Texture2D* texture) : context_(context), texture_(texture) {
        check(context_->Map(texture_,0,D3D11_MAP_READ,0,&mapped_), "Desktop texture Map");
    }
    ~TextureMap() { context_->Unmap(texture_,0); }
    TextureMap(const TextureMap&) = delete;
    TextureMap& operator=(const TextureMap&) = delete;
    const D3D11_MAPPED_SUBRESOURCE& get() const noexcept { return mapped_; }
private:
    ID3D11DeviceContext* context_;
    ID3D11Texture2D* texture_;
    D3D11_MAPPED_SUBRESOURCE mapped_{};
};
class DesktopSource final : public IFrameSource {
public:
    DesktopSource(HMONITOR monitor, std::stop_token stop,DesktopUpdates updates) : stop_(stop),heartbeat_(updates==DesktopUpdates::with_heartbeat) {
        ComPtr<IDXGIFactory1> factory;
        check(CreateDXGIFactory1(IID_PPV_ARGS(factory.GetAddressOf())), "Desktop DXGI factory");
        for(UINT a=0;;++a) {
            ComPtr<IDXGIAdapter1> adapter;
            const auto adapter_result=factory->EnumAdapters1(a,&adapter);
            if(adapter_result==DXGI_ERROR_NOT_FOUND) break;
            check(adapter_result,"Desktop adapter enumeration");
            for(UINT o=0;;++o) {
                ComPtr<IDXGIOutput> output;
                const auto output_result=adapter->EnumOutputs(o,&output);
                if(output_result==DXGI_ERROR_NOT_FOUND) break;
                check(output_result,"Desktop output enumeration");
                DXGI_OUTPUT_DESC description{};
                check(output->GetDesc(&description),"Desktop output description");
                if(description.Monitor!=monitor) continue;
                // The adapter owning the selected output is required by DuplicateOutput.
                check(D3D11CreateDevice(adapter.Get(),D3D_DRIVER_TYPE_UNKNOWN,nullptr,D3D11_CREATE_DEVICE_BGRA_SUPPORT,
                    nullptr,0,D3D11_SDK_VERSION,&device_,nullptr,&context_),"Desktop D3D11 device");
                check(output.As(&output_),"Desktop output interface");
                duplicate();
                return;
            }
        }
        throw std::runtime_error("Selected monitor has no DXGI desktop output");
    }
    bool read(Frame& frame) override {
        while(!stop_.stop_requested()) {
            DXGI_OUTDUPL_FRAME_INFO info{};
            ComPtr<IDXGIResource> resource;
            const auto result=duplication_->AcquireNextFrame(50,&info,&resource);
            if(result==DXGI_ERROR_WAIT_TIMEOUT) {
                if(heartbeat_ && staging_){frame.unchanged=true;return true;}
                continue;
            }
            if(result==DXGI_ERROR_ACCESS_LOST) { duplicate(); continue; }
            check(result,"AcquireNextFrame");
            AcquiredFrame acquired(duplication_.Get());
            // DXGI also wakes for cursor updates. No new desktop image exists then.
            if(info.LastPresentTime.QuadPart==0) {
                ++pointer_updates_skipped_;
                if(heartbeat_ && staging_){frame.unchanged=true;frame.pointer_updates_skipped=pointer_updates_skipped_;return true;}
                continue;
            }
            const auto capture_started=Clock::now();
            frame.unchanged=false;frame.captured=capture_started;
            ComPtr<ID3D11Texture2D> texture;
            check(resource.As(&texture),"Desktop texture");
            D3D11_TEXTURE2D_DESC desc{};texture->GetDesc(&desc);
            if(desc.Width==0 || desc.Height==0 || desc.Width>8192 || desc.Height>8192 ||
               desc.Format!=DXGI_FORMAT_B8G8R8A8_UNORM) throw std::runtime_error("Unsupported desktop texture");
            if(!staging_ || width_!=desc.Width || height_!=desc.Height) {
                staging_.Reset();width_=desc.Width;height_=desc.Height;
                desc.Usage=D3D11_USAGE_STAGING;desc.BindFlags=0;desc.MiscFlags=0;
                desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
                check(device_->CreateTexture2D(&desc,nullptr,&staging_),"Desktop staging texture");
            }
            context_->CopyResource(staging_.Get(),texture.Get());
            TextureMap map(context_.Get(),staging_.Get());
            const bool swapped=rotation_==DXGI_MODE_ROTATION_ROTATE90 || rotation_==DXGI_MODE_ROTATION_ROTATE270;
            frame.width=swapped?height_:width_;frame.height=swapped?width_:height_;
            frame.bgra.resize(static_cast<std::size_t>(frame.width)*frame.height*4);
            const auto* data=static_cast<const BYTE*>(map.get().pData);
            if(rotation_==DXGI_MODE_ROTATION_IDENTITY || rotation_==DXGI_MODE_ROTATION_UNSPECIFIED) {
                for(UINT y=0;y<frame.height;++y)
                    std::memcpy(frame.bgra.data()+static_cast<std::size_t>(y)*frame.width*4,
                                data+static_cast<std::size_t>(y)*map.get().RowPitch,frame.width*4);
            } else {
                for(UINT y=0;y<frame.height;++y) for(UINT x=0;x<frame.width;++x) {
                    UINT source_x{},source_y{};
                    if(rotation_==DXGI_MODE_ROTATION_ROTATE90) {source_x=y;source_y=height_-1-x;}
                    else if(rotation_==DXGI_MODE_ROTATION_ROTATE180) {source_x=width_-1-x;source_y=height_-1-y;}
                    else {source_x=width_-1-y;source_y=x;}
                    std::memcpy(frame.bgra.data()+(static_cast<std::size_t>(y)*frame.width+x)*4,
                                data+static_cast<std::size_t>(source_y)*map.get().RowPitch+source_x*4,4);
                }
            }
            frame.pointer_updates_skipped=pointer_updates_skipped_;
            frame.desktop=true;frame.desktop_left=left_;frame.desktop_top=top_;
            frame.capture_ms=milliseconds(Clock::now()-capture_started);
            frame.media_time=std::chrono::duration_cast<std::chrono::nanoseconds>(frame.captured-epoch_);
            return true;
        }
        return false;
    }
private:
    void duplicate() {
        staging_.Reset();width_=0;height_=0;
        duplication_.Reset();
        DXGI_OUTPUT_DESC desc{};
        check(output_->GetDesc(&desc),"Desktop output state");
        left_=desc.DesktopCoordinates.left;top_=desc.DesktopCoordinates.top;rotation_=desc.Rotation;
        check(output_->DuplicateOutput(device_.Get(),&duplication_),"DuplicateOutput");
    }
    std::stop_token stop_;
    bool heartbeat_{};
    Clock::time_point epoch_{Clock::now()};
    ComPtr<ID3D11Device> device_;
    ComPtr<ID3D11DeviceContext> context_;
    ComPtr<IDXGIOutput1> output_;
    ComPtr<IDXGIOutputDuplication> duplication_;
    ComPtr<ID3D11Texture2D> staging_;
    UINT width_{},height_{};
    std::uint64_t pointer_updates_skipped_{};
    LONG left_{},top_{};
    DXGI_MODE_ROTATION rotation_{DXGI_MODE_ROTATION_IDENTITY};
};
}
std::unique_ptr<IFrameSource> make_desktop_source(HMONITOR monitor, std::stop_token stop,DesktopUpdates updates) {
    return std::make_unique<DesktopSource>(monitor,stop,updates);
}
}
