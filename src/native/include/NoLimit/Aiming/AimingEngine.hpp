#pragma once
#include <NoLimit/Aiming/AimController.hpp>
#include <NoLimit/Aiming/FovFeedback.hpp>
#include <atomic>
namespace nolimit::aiming {
// OS/device adapter. AimController owns the testable movement calculations.
class AimingEngine final {
  public:
    AimingEngine() = default;
    ~AimingEngine();
    void set_settings(const AimSettings&) noexcept;
    [[nodiscard]] AimSettings get_settings() const noexcept;
    bool update(const DetectionBatch&, const AimSettings&, double mouse_x, double mouse_y,
                int width, int height, int head_class = -1);
    void reset() noexcept;
    [[nodiscard]] bool is_active() const noexcept {
        return controller_.active();
    }
    [[nodiscard]] int target_x() const noexcept {
        return static_cast<int>(controller_.aim_point().first);
    }
    [[nodiscard]] int target_y() const noexcept {
        return static_cast<int>(controller_.aim_point().second);
    }
    [[nodiscard]] float target_score() const noexcept {
        return controller_.target().detection.confidence;
    }
    [[nodiscard]] int aim_phase() const noexcept {
        return controller_.phase();
    }
    [[nodiscard]] std::uint64_t shots_fired() const noexcept {
        return controller_.shots_fired();
    }
    [[nodiscard]] std::uint64_t shots_hit() const noexcept {
        return 0;
    } // no feedback from another process
    [[nodiscard]] bool is_trigger_pressed() const noexcept {
        return device_button_down_ || controller_.button_down();
    }

  private:
    AimController controller_;
    FovFeedback feedback_;
    bool fov_mode_{};
    std::atomic<AimSettings> settings_{};
    bool device_button_down_{};
};
} // namespace nolimit::aiming
