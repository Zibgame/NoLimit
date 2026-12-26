#pragma once
#include <NoLimit/Core/Types.hpp>
#include <NoLimit/UI/Controls.hpp>
#include <NoLimit/Profiling/Metrics.hpp>
#include <NoLimit/Renderer/Renderer.hpp>
#include <NoLimit/Renderer/Window.hpp>
#include <string>
#include <vector>
struct ImFont;
namespace nolimit::ui {
struct OverlayState {
    profiling::Snapshot metrics;
    std::uint64_t captured{},inferred{},dropped{};
    std::size_t detections{},displayed{},candidates{};
    float best_score{};
    std::uint64_t pointer_updates_skipped{};
    std::vector<std::string> monitors;
    bool eof{},hardware{},demo{};
    std::string version,source,model,status,capture_warning;
    std::string stream_visibility{"pending"};
    std::string requested_model,active_model,model_state{"unloaded"},model_error,model_fingerprint;
    int input_width{},input_height{},model_classes{},effective_format{-1};
    std::vector<std::string> class_names;
    std::vector<int> head_classes;
    std::uint64_t model_generation{};
    // Tiger Bot telemetry
    bool tiger_active{false};
    std::string click_status{"idle"};
    std::string aim_status{"waiting-keybind"};
    Rect inner_box_debug_bounds{};
    float aim_gain_x{},aim_gain_y{},aim_delay_ms{},aim_confidence{},aim_pending_counts{};
    int tiger_target_x{-1},tiger_target_y{-1};
    int tiger_screen_x{-1},tiger_screen_y{-1};
    float tiger_target_score{0};
    int tiger_aim_phase{0};
    std::uint64_t tiger_shots_fired{0};
    std::uint64_t tiger_shots_hit{0};
};
class Overlay final {
public:
    Overlay(renderer::Window&, renderer::Renderer&);
    ~Overlay();
    Overlay(const Overlay&)=delete;
    Overlay& operator=(const Overlay&)=delete;
    void draw(const OverlayState&,const Controls&);
    void submit();
private:
    renderer::Window& window_;
    bool win32_ready_{},dx11_ready_{};
    ImFont* fps_font_{};
};
}
