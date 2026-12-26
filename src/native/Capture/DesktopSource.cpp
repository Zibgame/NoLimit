#include <NoLimit/Capture/IFrameSource.hpp>
#include <NoLimit/Core/Windows.hpp>
#include <d3d11.h>
#include <dxgi1_2.h>
#include <condition_variable>
#include <cstring>
#include <mutex>
#include <stop_token>
#include <algorithm>

namespace nolimit::capture {
namespace {
class DuplicationError final : public std::runtime_error {
public:
    DuplicationError(HRESULT result, const std::string& message)
        : std::runtime_error(message), code(result) {}
    const HRESULT code;
};

bool retryable_duplication_error(HRESULT result) noexcept {
    switch(result) {
    case DXGI_ERROR_ACCESS_LOST:
    case DXGI_ERROR_SESSION_DISCONNECTED:
    case DXGI_ERROR_NOT_CURRENTLY_AVAILABLE:
    case DXGI_ERROR_UNSUPPORTED:
    case DXGI_ERROR_DEVICE_REMOVED:
    case DXGI_ERROR_DEVICE_RESET:
    case E_ACCESSDENIED:
        return true;
    default:
        return false;
    }
}

// Translate the few duplication HRESULTs that have an actionable meaning for
// the user.
[[noreturn]] void fail_duplication(HRESULT result, const char* operation) {
    std::string message(operation);
    switch (result) {
    case DXGI_ERROR_UNSUPPORTED:
        message += " : ce mode d'affichage ne permet pas la duplication DXGI "
                   "(plein ecran exclusif ou pilote incompatible). Utilisez le mode fenetre sans bordure."; break;
    case DXGI_ERROR_ACCESS_LOST:
        message += " : la duplication du bureau a ete interrompue."; break;
    case DXGI_ERROR_SESSION_DISCONNECTED:
        message += " : session Windows deconnectee ou verrouillee."; break;
    case DXGI_ERROR_NOT_CURRENTLY_AVAILABLE:
        message += " : limite de sessions de duplication DXGI atteinte."; break;
    case E_ACCESSDENIED:
        message += " : Windows refuse l'acces au bureau courant."; break;
    case DXGI_ERROR_DEVICE_REMOVED:
        message += " : peripherique graphique retire."; break;
    case DXGI_ERROR_DEVICE_RESET:
        message += " : peripherique graphique reinitialise."; break;
    default:
        message += " HRESULT=" + std::to_string(static_cast<unsigned long>(result)); break;
    }
    throw DuplicationError(result,message);
}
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
        : monitor_(monitor),stop_(stop),heartbeat_(updates==DesktopUpdates::with_heartbeat),crop_side_(center_crop) {
        if(!heartbeat_) duplicate();
    }
    bool read(Frame& frame) override {
        while(!stop_.stop_requested()) {
            if(!duplication_ && !reacquire()) return false;
            // Acquire returns the current coalesced desktop surface. Bound the
            // extra acquire so continuous updates cannot starve the consumer.
            bool have_image=false;
            bool protected_content_masked=false;
            frame.capture_ms=0;
            Clock::time_point present{};
            UINT staged_side=0;
            for(int pass=0;pass<2;++pass) {
                DXGI_OUTDUPL_FRAME_INFO info{};
                ComPtr<IDXGIResource> resource;
                const auto result=duplication_->AcquireNextFrame(pass==0?50:0,&info,&resource);
                if(result==DXGI_ERROR_WAIT_TIMEOUT) break;
                if(retryable_duplication_error(result)) {
                    have_image=false; // Reacquiring invalidates the staging texture.
                    if(!reacquire()) return false;
                    break;
                }
                if(FAILED(result)) fail_duplication(result,"AcquireNextFrame");
                AcquiredFrame acquired(duplication_.Get());
                // DXGI also wakes for cursor updates. No new desktop image exists then.
                if(info.LastPresentTime.QuadPart==0) {
                    ++pointer_updates_skipped_;
                    continue;
                }
                LARGE_INTEGER qpc{},frequency{};QueryPerformanceCounter(&qpc);QueryPerformanceFrequency(&frequency);
                present=Clock::now()-std::chrono::duration_cast<Clock::duration>(
                    std::chrono::duration<double>(std::max(0.0,double(qpc.QuadPart-info.LastPresentTime.QuadPart)/frequency.QuadPart)));
                const auto stage_started=Clock::now();
                staged_side=stage_image(resource.Get());
                protected_content_masked=info.ProtectedContentMaskedOut!=FALSE;
                frame.capture_ms+=milliseconds(Clock::now()-stage_started);
                have_image=true;
            }
            if(stop_.stop_requested()) return false;
            if(have_image) {
                read_staging(frame,staged_side,present);
                frame.protected_content_masked=protected_content_masked;
                frame.pointer_updates_skipped=pointer_updates_skipped_;
                return true;
            }
            if(heartbeat_ && staging_){frame.unchanged=true;frame.pointer_updates_skipped=pointer_updates_skipped_;return true;}
        }
        return false;
    }
private:
    UINT stage_image(IDXGIResource* resource) {
        ComPtr<ID3D11Texture2D> texture;
        check(resource->QueryInterface(IID_PPV_ARGS(texture.GetAddressOf())),"Desktop texture");
        D3D11_TEXTURE2D_DESC desc{};texture->GetDesc(&desc);
        if(desc.Width==0 || desc.Height==0 || desc.Width>8192 || desc.Height>8192)
            throw std::runtime_error("Dimensions de bureau non prises en charge (1..8192).");
        if(desc.Format!=DXGI_FORMAT_B8G8R8A8_UNORM)
            throw std::runtime_error("Format de capture DXGI non pris en charge. Utilisez le mode SDR ou fenetre sans bordure.");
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
        return side;
    }
    void read_staging(Frame& frame, UINT side, Clock::time_point present) {
        const auto capture_started=Clock::now();
        frame.unchanged=false;
        const bool identity=rotation_==DXGI_MODE_ROTATION_IDENTITY ||
                            rotation_==DXGI_MODE_ROTATION_UNSPECIFIED;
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
        // Sample a bounded grid to diagnose persistently black images.
        frame.black=true;
        if(frame.width && frame.height) {
            const UINT sample_x=std::min<UINT>(frame.width,32),sample_y=std::min<UINT>(frame.height,32);
            const auto stride=static_cast<std::size_t>(frame.width)*4;
            for(UINT row=0;row<sample_y && frame.black;++row) {
                const UINT y=sample_y>1?row*(frame.height-1)/(sample_y-1):0;
                const auto* line=frame.bgra.data()+static_cast<std::size_t>(y)*stride;
                for(UINT column=0;column<sample_x;++column) {
                    const UINT x=sample_x>1?column*(frame.width-1)/(sample_x-1):0;
                    const auto* pixel=line+static_cast<std::size_t>(x)*4;
                    if(pixel[0]||pixel[1]||pixel[2]) {frame.black=false;break;}
                }
            }
        }
        frame.desktop=true;
        frame.desktop_left=left_+(side?static_cast<LONG>((width_-side)/2):0);
        frame.desktop_top=top_+(side?static_cast<LONG>((height_-side)/2):0);
        // Only the freshest staged image incurs a CPU readback.
        frame.capture_ms+=milliseconds(Clock::now()-capture_started);
        frame.captured=present;
        frame.media_time=std::chrono::duration_cast<std::chrono::nanoseconds>(frame.captured-epoch_);
    }
    void rebind_output() {
        device_.Reset();context_.Reset();output_.Reset();duplication_.Reset();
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
                if(description.Monitor!=monitor_ || !description.AttachedToDesktop) continue;
                // The adapter owning the selected output is required by DuplicateOutput.
                check(D3D11CreateDevice(adapter.Get(),D3D_DRIVER_TYPE_UNKNOWN,nullptr,D3D11_CREATE_DEVICE_BGRA_SUPPORT,
                    nullptr,0,D3D11_SDK_VERSION,&device_,nullptr,&context_),"Desktop D3D11 device");
                check(output.As(&output_),"Desktop output interface");
                left_=description.DesktopCoordinates.left;
                top_=description.DesktopCoordinates.top;
                rotation_=description.Rotation;
                return;
            }
        }
        throw DuplicationError(DXGI_ERROR_NOT_FOUND,
            "L'ecran selectionne n'est plus connecte ou n'expose aucune sortie DXGI.");
    }
    void duplicate() {
        staging_.Reset();width_=0;height_=0;
        duplication_.Reset();
        if(output_) {
            DXGI_OUTPUT_DESC description{};
            if(SUCCEEDED(output_->GetDesc(&description)) && description.AttachedToDesktop) {
                left_=description.DesktopCoordinates.left;
                top_=description.DesktopCoordinates.top;
                rotation_=description.Rotation;
                if(SUCCEEDED(output_->DuplicateOutput(device_.Get(),&duplication_))) return;
            }
        }
        // The monitor may have moved to another adapter or been reconnected.
        rebind_output();
        const auto result=output_->DuplicateOutput(device_.Get(),&duplication_);
        if(FAILED(result)) fail_duplication(result,"DuplicateOutput");
    }
    bool reacquire() {
        // Live capture survives mode switches and resumes when Windows makes
        // the selected desktop available again. Keep one-shot reads bounded.
        const auto deadline=Clock::now()+std::chrono::seconds(2);
        auto retry_delay=std::chrono::milliseconds(50);
        std::mutex retry_mutex;
        std::condition_variable_any retry_wait;
        std::unique_lock lock(retry_mutex);
        for(;;) {
            if(stop_.stop_requested()) return false;
            try { duplicate(); return true; }
            catch(const DuplicationError& error) {
                if(!retryable_duplication_error(error.code) && error.code!=DXGI_ERROR_NOT_FOUND) throw;
                if(!heartbeat_ && Clock::now()>=deadline) throw;
                retry_wait.wait_for(lock,stop_,retry_delay,[]{return false;});
                retry_delay=std::min(retry_delay*2,std::chrono::milliseconds(500));
            }
        }
    }
    HMONITOR monitor_{};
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
