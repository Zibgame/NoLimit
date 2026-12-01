#pragma once
#include <NoLimit/Core/Keybind.hpp>
#include <NoLimit/Aiming/AimController.hpp>
#include <atomic>
#include <NoLimit/Aiming/RecoilDynamics.hpp>
namespace nolimit::aiming {
class AimingEngine final {
  public:
    AimingEngine() = default;
    ~AimingEngine();
    void set_settings(const AimSettings&) noexcept;
    [[nodiscard]] AimSettings get_settings() const noexcept;
    bool update(const DetectionBatch&, const AimSettings&, double, double, int, int,
                int head_class = -1);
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
        return 0;
    }
    [[nodiscard]] std::uint64_t shots_hit() const noexcept {
        return 0;
    }
    [[nodiscard]] bool is_trigger_pressed() const noexcept {
        const auto s=get_settings();
        return input::is_down(s.aim_keybind)||input::is_down(s.second_aim_keybind)||(s.recoil_enabled&&input::is_down("MouseLeft"));
    }

  private:
    AimController controller_;
    RecoilDynamics recoil_;
    std::atomic<AimSettings> settings_{};
};
} // namespace nolimit::aiming
