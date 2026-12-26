#include <NoLimit/UI/Overlay.hpp>
#include <imgui.h>
#include <imgui_impl_win32.h>
#include <imgui_impl_dx11.h>
#include <stdexcept>
#include <cstdio>
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND,UINT,WPARAM,LPARAM);
namespace nolimit::ui {
namespace {
bool handle(HWND window,UINT message,WPARAM wp,LPARAM lp) {return ImGui_ImplWin32_WndProcHandler(window,message,wp,lp)!=0;}
}
Overlay::Overlay(renderer::Window& window,renderer::Renderer& renderer) : window_(window) {
    IMGUI_CHECKVERSION();ImGui::CreateContext();ImGui::GetIO().IniFilename=nullptr;
    auto& fonts=*ImGui::GetIO().Fonts;
    fonts.AddFontDefault();
    char windows_directory[MAX_PATH]{};
    const UINT directory_length=GetWindowsDirectoryA(windows_directory,MAX_PATH);
    if(directory_length && directory_length<MAX_PATH) {
        const std::string font_path=std::string(windows_directory)+"/Fonts/arialbd.ttf";
        if(GetFileAttributesA(font_path.c_str())!=INVALID_FILE_ATTRIBUTES)
            fps_font_=fonts.AddFontFromFileTTF(font_path.c_str(),24.0F);
    }
    if(!fps_font_) {
        ImFontConfig font_config;font_config.SizePixels=24.0F;
        fps_font_=fonts.AddFontDefault(&font_config);
    }
    ImGui::StyleColorsDark();ImGui::GetStyle().WindowRounding=8;
    win32_ready_=ImGui_ImplWin32_Init(window.handle());
    if(win32_ready_)dx11_ready_=ImGui_ImplDX11_Init(renderer.device(),renderer.context());
    if(!dx11_ready_) {
        if(win32_ready_)ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext();throw std::runtime_error("ImGui backend initialization failed");
    }
    window_.set_message_handler(handle);
}
Overlay::~Overlay() {
    window_.set_message_handler(nullptr);
    if(dx11_ready_)ImGui_ImplDX11_Shutdown();
    if(win32_ready_)ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
}
void Overlay::draw(const OverlayState& state,const Controls& controls) {
    ImGui_ImplDX11_NewFrame();ImGui_ImplWin32_NewFrame();ImGui::NewFrame();
    if(controls.fov_enabled) {
        const auto size=ImGui::GetIO().DisplaySize;const auto& c=controls.fov_color;
        ImGui::GetBackgroundDrawList()->AddCircle({size.x*.5F,size.y*.5F},controls.fov_radius,
            ImGui::ColorConvertFloat4ToU32({c.r,c.g,c.b,c.a}),0,controls.fov_thickness);
    }
    const auto& box=state.inner_box_debug_bounds;
    if(controls.tiger.inner_box_debug && box.width>0 && box.height>0) {
        auto* draw=ImGui::GetForegroundDrawList();
        const float right=box.x+box.width, bottom=box.y+box.height;
        const float margin=box.width*(1-controls.tiger.inner_box_width_pct/100.F)*.5F;
        const float inner_left=box.x+margin, inner_right=right-margin;
        if(margin>0) {
            draw->AddRectFilled({box.x,box.y},{inner_left,bottom},IM_COL32(255,154,50,80));
            draw->AddRectFilled({inner_right,box.y},{right,bottom},IM_COL32(255,154,50,80));
        }
        draw->AddRect({box.x,box.y},{right,bottom},IM_COL32(50,238,120,255),0.0f,3.0f,0);
        draw->AddRect({inner_left,box.y},{inner_right,bottom},IM_COL32(66,155,255,255));
    }
    if(controls.show_fps) {
        char text[32]{};std::snprintf(text,sizeof(text),"%.1f",state.metrics.fps);
        auto* hud=ImGui::GetForegroundDrawList();
        const auto& c=controls.fps_color;
        hud->AddText(fps_font_,24.0F,ImVec2(7,5),IM_COL32(0,0,0,180),text);
        hud->AddText(fps_font_,24.0F,ImVec2(6,4),ImGui::ColorConvertFloat4ToU32({c.r,c.g,c.b,c.a}),text);
    }
    if(!state.status.empty())
        ImGui::GetForegroundDrawList()->AddText(ImVec2(6,34),IM_COL32(255,100,100,255),"Erreur - F8 : interface web");
    if(!state.capture_warning.empty())
        ImGui::GetForegroundDrawList()->AddText(ImVec2(6,58),IM_COL32(255,196,0,255),state.capture_warning.c_str());
}
void Overlay::submit() {ImGui::Render();ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());}
}
