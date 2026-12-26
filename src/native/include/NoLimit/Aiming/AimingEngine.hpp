#pragma once
#include <NoLimit/Core/Keybind.hpp>
#include <NoLimit/Aiming/AimController.hpp>
#include <atomic>
#include <span>
#include <NoLimit/Aiming/RecoilDynamics.hpp>
#include <NoLimit/Aiming/ClickManagement.hpp>
namespace nolimit::aiming {
class AimingEngine final {
  public:
    AimingEngine() = default;
    ~AimingEngine();
    void set_settings(const AimSettings&) noexcept;
    [[nodiscard]] AimSettings get_settings() const noexcept;
    bool update(const DetectionBatch&, const AimSettings&, double, double, int, int,
                int head_class = -1, bool current_detections = false, bool capture_foreground = true,
                std::span<const bool> aim_class_matches = {}, bool selected_head = false, SceneShift click_shift={});
    void reset() noexcept;
    [[nodiscard]] AimDiagnostics diagnostics() const {
        return controller_.diagnostics();
    }
    [[nodiscard]] bool is_active() const noexcept {
        return controller_.active();
    }
    [[nodiscard]] int target_x() const noexcept {
        return static_cast<int>(controller_.aim_point().first);
    }
    [[nodiscard]] int target_y() const noexcept {
        return static_cast<int>(controller_.aim_point().second);
    }
    [[nodiscard]] const TargetSelection& target() const noexcept { return controller_.target(); }
    [[nodiscard]] float target_score() const noexcept {
        return controller_.target().detection.confidence;
    }
    [[nodiscard]] int aim_phase() const noexcept {
        return controller_.phase();
    }
    [[nodiscard]] std::uint64_t shots_fired() const noexcept {
        return clicks_.clicks();
    }
    [[nodiscard]] std::uint64_t shots_hit() const noexcept {
        return 0;
    }
    [[nodiscard]] const char* click_status() const noexcept {return click_status_;}
    [[nodiscard]] const char* aim_status() const noexcept {return aim_status_;}
    [[nodiscard]] bool is_trigger_pressed() const noexcept {
        const auto s=get_settings();
        const auto synthetic=synthetic_button_key();
        return input::binding_is_down(s.aim_keybind,synthetic)||input::binding_is_down(s.second_aim_keybind,synthetic)||
            (s.recoil_enabled&&synthetic!=VK_LBUTTON&&input::is_down("MouseLeft"));
    }
    [[nodiscard]] int synthetic_button_key() const noexcept {
        const int pressed=clicks_.pressed();
        return pressed<0?0:input::virtual_key(input::mouse_button_names[pressed]);
    }

  private:
    AimController controller_;
    RecoilDynamics recoil_;
    ClickManagement clicks_;
    const char* click_status_{"idle"};
    const char* aim_status_{"waiting-keybind"};
    std::atomic<AimSettings> settings_{};
};
} // namespace nolimit::aiming
