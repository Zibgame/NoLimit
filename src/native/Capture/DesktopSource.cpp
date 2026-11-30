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
    DesktopSource(HMONITOR monitor, std::stop_token stop,DesktopUpdates updates,
                  std::uint32_t center_crop=0)
        : stop_(stop),heartbeat_(updates==DesktopUpdates::with_heartbeat),crop_side_(center_crop) {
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
            // Acquire returns the current coalesced desktop surface. Bound the
            // extra acquire so continuous updates cannot starve the consumer.
            bool have_image=false;
            frame.capture_ms=0;
            for(int pass=0;pass<2;++pass) {
                DXGI_OUTDUPL_FRAME_INFO info{};
                ComPtr<IDXGIResource> resource;
                const auto result=duplication_->AcquireNextFrame(pass==0?50:0,&info,&resource);
                if(result==DXGI_ERROR_WAIT_TIMEOUT) break;
                if(result==DXGI_ERROR_ACCESS_LOST) { duplicate(); break; }
                check(result,"AcquireNextFrame");
                AcquiredFrame acquired(duplication_.Get());
                // DXGI also wakes for cursor updates. No new desktop image exists then.
                if(info.LastPresentTime.QuadPart==0) {
                    ++pointer_updates_skipped_;
                    continue;
                }
                LARGE_INTEGER qpc{},frequency{};QueryPerformanceCounter(&qpc);QueryPerformanceFrequency(&frequency);
                const auto present=Clock::now()-std::chrono::duration_cast<Clock::duration>(
                    std::chrono::duration<double>(std::max(0.0,double(qpc.QuadPart-info.LastPresentTime.QuadPart)/frequency.QuadPart)));
                copy_image(resource.Get(),frame,present);
                have_image=true;
            }
            if(stop_.stop_requested()) return false;
            if(have_image) {
                frame.pointer_updates_skipped=pointer_updates_skipped_;
                return true;
            }
            if(heartbeat_ && staging_){frame.unchanged=true;frame.pointer_updates_skipped=pointer_updates_skipped_;return true;}
        }
        return false;
    }
private:
    void copy_image(IDXGIResource* resource, Frame& frame,Clock::time_point present) {
        const auto capture_started=Clock::now();
        frame.unchanged=false;
        ComPtr<ID3D11Texture2D> texture;
        check(resource->QueryInterface(IID_PPV_ARGS(texture.GetAddressOf())),"Desktop texture");
        D3D11_TEXTURE2D_DESC desc{};texture->GetDesc(&desc);
        if(desc.Width==0 || desc.Height==0 || desc.Width>8192 || desc.Height>8192 ||
           desc.Format!=DXGI_FORMAT_B8G8R8A8_UNORM) throw std::runtime_error("Unsupported desktop texture");
        // Center crop on the GPU when the analysis only uses a centered
        // region: the readback, the PCIe transfer and the CPU copy shrink
        // from the full desktop to the crop, which directly lowers the
        // per-frame capture cost and the GPU contention with inference.
        // Rotated outputs keep the full copy (crop is applied on CPU later).
        const bool identity=rotation_==DXGI_MODE_ROTATION_IDENTITY ||
                            rotation_==DXGI_MODE_ROTATION_UNSPECIFIED;
        const UINT side=identity && crop_side_ ? std::min({crop_side_,desc.Width,desc.Height}) : 0;
        if(!staging_ || width_!=desc.Width || height_!=desc.Height) {
            staging_.Reset();width_=desc.Width;height_=desc.Height;
            desc.Usage=D3D11_USAGE_STAGING;desc.BindFlags=0;desc.MiscFlags=0;
            desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
            if(side){desc.Width=side;desc.Height=side;}
            check(device_->CreateTexture2D(&desc,nullptr,&staging_),"Desktop staging texture");
        }
        if(side) {
            // Recreate the staging texture if the crop size changed.
            D3D11_TEXTURE2D_DESC have{};staging_->GetDesc(&have);
            if(have.Width!=side || have.Height!=side) {
                staging_.Reset();
                D3D11_TEXTURE2D_DESC cropped=desc;
                cropped.Usage=D3D11_USAGE_STAGING;cropped.BindFlags=0;cropped.MiscFlags=0;
                cropped.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
                cropped.Width=side;cropped.Height=side;
                check(device_->CreateTexture2D(&cropped,nullptr,&staging_),"Desktop staging texture");
            }
            D3D11_BOX box{};
            box.left=(width_-side)/2;box.top=(height_-side)/2;
            box.right=box.left+side;box.bottom=box.top+side;box.back=1;
            context_->CopySubresourceRegion(staging_.Get(),0,0,0,0,texture.Get(),0,&box);
        } else
            context_->CopyResource(staging_.Get(),texture.Get());
        TextureMap map(context_.Get(),staging_.Get());
        const bool swapped=rotation_==DXGI_MODE_ROTATION_ROTATE90 || rotation_==DXGI_MODE_ROTATION_ROTATE270;
        frame.width=side?side:(swapped?height_:width_);
        frame.height=side?side:(swapped?width_:height_);
        frame.bgra.resize(static_cast<std::size_t>(frame.width)*frame.height*4);
        const auto* data=static_cast<const BYTE*>(map.get().pData);
        if(identity) {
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
        frame.desktop=true;
        frame.desktop_left=left_+(side?static_cast<LONG>((width_-side)/2):0);
        frame.desktop_top=top_+(side?static_cast<LONG>((height_-side)/2):0);
        // The freshest copy defines the capture instant; capture_ms accumulates
        // the copy cost of every image drained during this read.
        frame.capture_ms+=milliseconds(Clock::now()-capture_started);
        frame.captured=present;
        frame.media_time=std::chrono::duration_cast<std::chrono::nanoseconds>(frame.captured-epoch_);
    }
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
    std::uint32_t crop_side_{};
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
std::unique_ptr<IFrameSource> make_desktop_source(HMONITOR monitor, std::stop_token stop,
                                                  DesktopUpdates updates,
                                                  std::uint32_t center_crop) {
    return std::make_unique<DesktopSource>(monitor,stop,updates,center_crop);
}
}
