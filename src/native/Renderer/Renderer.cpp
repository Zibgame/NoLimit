#include <NoLimit/Renderer/Renderer.hpp>
#include <algorithm>
#include <cmath>
namespace nolimit::renderer {
Renderer::Renderer(HWND window, const bool force_warp) : window_(window) {
    RECT client{}; GetClientRect(window_, &client);
    width_ = static_cast<UINT>(client.right); height_ = static_cast<UINT>(client.bottom);
    const UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
    HRESULT result = E_FAIL;
    if (!force_warp) {
        result = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, flags, nullptr, 0,
                                  D3D11_SDK_VERSION, &device_, nullptr, &context_);
        hardware_ = SUCCEEDED(result);
    }
    if (FAILED(result)) check(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, flags, nullptr, 0,
                              D3D11_SDK_VERSION, &device_, nullptr, &context_), "D3D11CreateDevice WARP");
    check(context_.As(&context1_), "D3D11.1 context");
    ComPtr<IDXGIDevice> dxgi_device;
    check(device_.As(&dxgi_device), "DXGI device");
    ComPtr<IDXGIAdapter> adapter; check(dxgi_device->GetAdapter(&adapter), "DXGI adapter");
    ComPtr<IDXGIFactory2> factory; check(adapter->GetParent(IID_PPV_ARGS(factory.GetAddressOf())), "DXGI factory");
    DXGI_SWAP_CHAIN_DESC1 desc{};
    desc.Width=width_; desc.Height=height_;
    desc.Format=DXGI_FORMAT_B8G8R8A8_UNORM;
    desc.SampleDesc.Count=1;
    desc.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;
    desc.BufferCount=2;
    desc.Scaling=DXGI_SCALING_STRETCH;
    desc.SwapEffect=DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
    desc.AlphaMode=DXGI_ALPHA_MODE_PREMULTIPLIED;
    desc.Flags=DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT;
    ComPtr<IDXGISwapChain1> swap;
    check(factory->CreateSwapChainForComposition(device_.Get(), &desc, nullptr, &swap), "Composition swap chain");
    check(swap.As(&swap_chain_), "DXGI swap chain 2");
    check(swap_chain_->SetMaximumFrameLatency(1), "Maximum frame latency");
    // Frame latency handle is owned by the caller (DXGI documentation).
    HANDLE event = swap_chain_->GetFrameLatencyWaitableObject();
    if (!event) throw std::runtime_error("No DXGI frame latency event");
    frame_event_.reset(event);
    check(DCompositionCreateDevice(dxgi_device.Get(), IID_PPV_ARGS(composition_.GetAddressOf())), "DCompositionCreateDevice");
    check(composition_->CreateTargetForHwnd(window_, TRUE, &composition_target_), "Composition target");
    check(composition_->CreateVisual(&visual_), "Composition visual");
    check(visual_->SetContent(swap_chain_.Get()), "Composition content");
    check(composition_target_->SetRoot(visual_.Get()), "Composition root");
    check(composition_->Commit(), "Composition commit");
    target();
}
Renderer::~Renderer() {
    if (context_) { context_->ClearState(); context_->Flush(); }
}
void Renderer::target() {
    ComPtr<ID3D11Texture2D> buffer;
    check(swap_chain_->GetBuffer(0, IID_PPV_ARGS(buffer.GetAddressOf())), "Swap chain buffer");
    check(device_->CreateRenderTargetView(buffer.Get(), nullptr, &target_), "Render target");
}
bool Renderer::begin_frame() {
    RECT r{}; GetClientRect(window_, &r);
    const auto width = static_cast<UINT>(r.right), height = static_cast<UINT>(r.bottom);
    if (width == 0 || height == 0) return false;
    if (width != width_ || height != height_) {
        context_->OMSetRenderTargets(0, nullptr, nullptr); target_.Reset();
        check(swap_chain_->ResizeBuffers(0, width, height, DXGI_FORMAT_UNKNOWN,
              DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT), "ResizeBuffers");
        width_=width; height_=height; target();
    }
    const float clear[4]{0,0,0,0};
    context_->ClearRenderTargetView(target_.Get(), clear);
    ID3D11RenderTargetView* view=target_.Get();
    context_->OMSetRenderTargets(1, &view, nullptr);
    return true;
}
void Renderer::draw_rectangles(const std::span<const Rectangle> rectangles) {
    // D3D11.1 ClearView is a GPU operation, requiring no shaders or dynamic vertex allocation.
    for (const auto& rectangle : rectangles) {
        const auto& b=rectangle.bounds;
        if (!std::isfinite(b.x) || !std::isfinite(b.y) || !std::isfinite(b.width) ||
            !std::isfinite(b.height) || !std::isfinite(rectangle.thickness) ||
            b.width<=0 || b.height<=0 || rectangle.thickness<=0) continue;
        const auto coordinate=[](float v, UINT limit) {
            return static_cast<LONG>(std::clamp(v, 0.0F, static_cast<float>(limit)));
        };
        const LONG l=coordinate(b.x,width_), t=coordinate(b.y,height_);
        const LONG r=coordinate(b.x+b.width,width_), bot=coordinate(b.y+b.height,height_);
        const float thickness=std::min({rectangle.thickness,b.width*.5F,b.height*.5F});
        const LONG top_end=coordinate(b.y+thickness,height_);
        const LONG bottom_start=coordinate(b.y+b.height-thickness,height_);
        const LONG left_end=coordinate(b.x+thickness,width_);
        const LONG right_start=coordinate(b.x+b.width-thickness,width_);
        std::array<D3D11_RECT,8> edges{};UINT edge_count=0;
        const auto edge=[&](LONG x1,LONG y1,LONG x2,LONG y2) {
            if(x1<x2 && y1<y2)edges[edge_count++]={x1,y1,x2,y2};
        };
        if(rectangle.corners) {
            const float length=std::max(thickness,std::min(b.width,b.height)*.25F);
            const LONG lx=coordinate(b.x+length,width_),rx=coordinate(b.x+b.width-length,width_);
            const LONG ty=coordinate(b.y+length,height_),by=coordinate(b.y+b.height-length,height_);
            edge(l,t,lx,top_end);edge(rx,t,r,top_end);
            edge(l,bottom_start,lx,bot);edge(rx,bottom_start,r,bot);
            edge(l,t,left_end,ty);edge(l,by,left_end,bot);
            edge(right_start,t,r,ty);edge(right_start,by,r,bot);
        } else {
            edge(l,t,r,top_end);edge(l,bottom_start,r,bot);
            edge(l,top_end,left_end,bottom_start);edge(right_start,top_end,r,bottom_start);
        }
        const auto& c=rectangle.color;
        const float a=std::clamp(c.a,0.0F,1.0F);
        const float rgba[4]{std::clamp(c.r,0.0F,1.0F)*a,std::clamp(c.g,0.0F,1.0F)*a,std::clamp(c.b,0.0F,1.0F)*a,a};
        if(rectangle.filled && std::isfinite(rectangle.fill_opacity) && l<r && t<bot) {
            const float opacity=std::clamp(rectangle.fill_opacity,0.0F,1.0F);
            const float fill[4]{rgba[0]*opacity,rgba[1]*opacity,rgba[2]*opacity,a*opacity};
            const D3D11_RECT area{l,t,r,bot};
            context1_->ClearView(target_.Get(),fill,&area,1);
        }
        if(edge_count)context1_->ClearView(target_.Get(),rgba,edges.data(),edge_count);
    }
}
void Renderer::present() { check(swap_chain_->Present(1,0), "Present"); }
std::array<std::uint8_t,4> Renderer::read_pixel(const UINT x, const UINT y) {
    if(x>=width_ || y>=height_) throw std::out_of_range("Read pixel outside render target");
    ComPtr<ID3D11Texture2D> back; check(swap_chain_->GetBuffer(0,IID_PPV_ARGS(back.GetAddressOf())), "Readback buffer");
    D3D11_TEXTURE2D_DESC desc{}; back->GetDesc(&desc);
    desc.Width=1; desc.Height=1; desc.BindFlags=0; desc.MiscFlags=0;
    desc.Usage=D3D11_USAGE_STAGING; desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
    ComPtr<ID3D11Texture2D> staging; check(device_->CreateTexture2D(&desc,nullptr,&staging),"Readback staging");
    D3D11_BOX box{x,y,0,x+1,y+1,1};
    context_->CopySubresourceRegion(staging.Get(),0,0,0,0,back.Get(),0,&box);
    D3D11_MAPPED_SUBRESOURCE mapped{};
    check(context_->Map(staging.Get(),0,D3D11_MAP_READ,0,&mapped),"Readback map");
    const auto* p=static_cast<const std::uint8_t*>(mapped.pData);
    const std::array<std::uint8_t,4> pixel{p[0],p[1],p[2],p[3]};
    context_->Unmap(staging.Get(),0); return pixel;
}
}
