#pragma once
#include <NoLimit/Aiming/AimController.hpp>
#include <atomic>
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
        return false;
    }

  private:
    AimController controller_;
    std::atomic<AimSettings> settings_{};
};
} // namespace nolimit::aiming
