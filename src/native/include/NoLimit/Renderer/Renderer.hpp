#pragma once
#include <NoLimit/Core/Types.hpp>
#include <NoLimit/Core/Windows.hpp>
#include <d3d11_1.h>
#include <dcomp.h>
#include <dxgi1_3.h>
#include <span>

namespace nolimit::renderer {
class Renderer final {
public:
    explicit Renderer(HWND window, bool force_warp = false);
    ~Renderer();
    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;
    bool begin_frame();
    void draw_rectangles(std::span<const Rectangle> rectangles);
    void present();
    [[nodiscard]] HANDLE frame_event() const noexcept { return frame_event_.get(); }
    [[nodiscard]] ID3D11Device* device() const noexcept { return device_.Get(); }
    [[nodiscard]] ID3D11DeviceContext* context() const noexcept { return context_.Get(); }
    [[nodiscard]] UINT width() const noexcept { return width_; }
    [[nodiscard]] UINT height() const noexcept { return height_; }
    [[nodiscard]] bool hardware() const noexcept { return hardware_; }
    // Readback is for smoke validation only, never used in the render loop.
    [[nodiscard]] std::array<std::uint8_t, 4> read_pixel(UINT x, UINT y);
private:
    void target();
    HWND window_;
    UINT width_{}, height_{};
    bool hardware_{};
    ComPtr<ID3D11Device> device_;
    ComPtr<ID3D11DeviceContext> context_;
    ComPtr<ID3D11DeviceContext1> context1_;
    ComPtr<IDXGISwapChain2> swap_chain_;
    ComPtr<ID3D11RenderTargetView> target_;
    ComPtr<IDCompositionDevice> composition_;
    ComPtr<IDCompositionTarget> composition_target_;
    ComPtr<IDCompositionVisual> visual_;
    UniqueHandle frame_event_;
};
}
