#include <NoLimit/UI/Overlay.hpp>
#include <imgui.h>
#include <imgui_impl_win32.h>
#include <imgui_impl_dx11.h>
#include <stdexcept>
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);
namespace nolimit::ui {
namespace {
bool handle(HWND window, UINT message, WPARAM wp, LPARAM lp) {
    return ImGui_ImplWin32_WndProcHandler(window,message,wp,lp)!=0;
}
}
Overlay::Overlay(renderer::Window& window, renderer::Renderer& renderer) : window_(window) {
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::GetIO().IniFilename=nullptr;
    ImGui::StyleColorsDark();
    ImGui::GetStyle().WindowRounding=8;
    win32_ready_=ImGui_ImplWin32_Init(window.handle());
    if(win32_ready_) dx11_ready_=ImGui_ImplDX11_Init(renderer.device(),renderer.context());
    if(!dx11_ready_) {
        if(win32_ready_) ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext();
        throw std::runtime_error("ImGui backend initialization failed");
    }
    window_.set_message_handler(handle);
}
Overlay::~Overlay() {
    window_.set_message_handler(nullptr);
    if(dx11_ready_) ImGui_ImplDX11_Shutdown();
    if(win32_ready_) ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
}
bool Overlay::draw(const profiling::Snapshot& metrics, Rectangle& rectangle,
                   const std::uint64_t captured, const std::uint64_t inferred,
                   const std::uint64_t dropped, const bool eof, const bool hardware,
                   const std::string& ort_version, const std::string& source_label) {
    ImGui_ImplDX11_NewFrame(); ImGui_ImplWin32_NewFrame(); ImGui::NewFrame();
    ImGui::SetNextWindowPos(ImVec2(24,44),ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(520,390),ImGuiCond_FirstUseEver);
    ImGui::Begin("NoLimit | Computer vision");
    ImGui::TextUnformatted("C++20 / DirectX 11 / DirectComposition");
    ImGui::Text("Backend: %s | ONNX Runtime %s",hardware?"GPU":"WARP (software)",ort_version.c_str());
    ImGui::Separator();
    ImGui::Text("FPS %.1f | frame %.2f ms",metrics.fps,metrics.frame_ms);
    ImGui::Text("Capture %.3f ms | inference %.3f ms",metrics.capture_ms,metrics.inference_ms);
    ImGui::Text("Frame age %.2f ms | render CPU %.3f ms",metrics.frame_age_ms,metrics.render_cpu_ms);
    ImGui::Text("Captured %llu | inferred %llu | dropped %llu",
        static_cast<unsigned long long>(captured),static_cast<unsigned long long>(inferred),static_cast<unsigned long long>(dropped));
    ImGui::Text("Source: %s",source_label.c_str());
    ImGui::TextUnformatted("MODEL: DEMO ONLY - no object detection");
    ImGui::TextWrapped("Local files only. YouTube/browser content is not captured.");
    if(eof) ImGui::TextUnformatted("Recorded source: end of stream");
    ImGui::TextUnformatted(window_.overlay() ? "OVERLAY: F8 = edit / pass clicks to browser" : "WINDOW: F11 = fullscreen overlay");
    if(window_.overlay()) ImGui::TextUnformatted("Ctrl+Alt+Q = quit from any app");
    ImGui::Separator();
    float position[2]{rectangle.bounds.x,rectangle.bounds.y};
    float size[2]{rectangle.bounds.width,rectangle.bounds.height};
    if(ImGui::DragFloat2("Position",position,1)) {rectangle.bounds.x=position[0];rectangle.bounds.y=position[1];}
    if(ImGui::DragFloat2("Size",size,1,1,8192)) {rectangle.bounds.width=size[0];rectangle.bounds.height=size[1];}
    if(!window_.overlay()) ImGui::TextUnformatted("Drag top edge to move | resize edges | Esc to exit");
    if(ImGui::Button(window_.overlay() ? "Windowed mode" : "Fullscreen overlay"))
        window_.set_mode(window_.overlay() ? renderer::WindowMode::windowed : renderer::WindowMode::overlay);
    const bool quit=ImGui::Button("Quit");
    ImGui::End();
    return quit;
}
void Overlay::submit() {
    ImGui::Render(); ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
}
}
