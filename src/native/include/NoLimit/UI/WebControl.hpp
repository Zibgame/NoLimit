#pragma once
#include <NoLimit/UI/Controls.hpp>
#include <NoLimit/UI/Overlay.hpp>
#include <filesystem>
#include <memory>
#include <string>
namespace nolimit::ui {
struct WebSettings {
    Controls controls;
    std::string model_path,source_path;
    bool screen{true},demo{};
    // Tiger Bot state (published by engine)
    int tiger_target_x{-1}, tiger_target_y{-1};
    float tiger_target_score{0};
    bool tiger_locked{false};
    int tiger_aim_phase{0};
};
// Loopback HTTP controller. Its worker owns HTTP/JSON/files; the render thread
// only consumes changed settings and publishes bounded telemetry snapshots.
class WebControl final {
public:
    WebControl(const std::filesystem::path& directory,WebSettings initial,
               std::vector<std::string> monitors,int preferred_port=9876,
               bool load_saved=true,bool persist=true);
    ~WebControl();
    WebControl(const WebControl&)=delete;
    WebControl& operator=(const WebControl&)=delete;
    [[nodiscard]] std::string url() const;
    bool changed(std::uint64_t& revision,WebSettings& output) const;
    void publish(const OverlayState& state);
    void applied(std::uint64_t revision);
    [[nodiscard]] bool take_quit() noexcept;
    [[nodiscard]] bool take_reload() noexcept;
    [[nodiscard]] bool input_pause_requested() const noexcept;
    void acknowledge_input_pause() noexcept; // render thread, after resetting Aim
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
}
