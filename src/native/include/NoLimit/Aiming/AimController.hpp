#pragma once
#include <NoLimit/Aiming/AimSettings.hpp>
#include <NoLimit/Aiming/AimReference.hpp>
#include <NoLimit/Core/Types.hpp>
#include <memory>
#include <utility>
namespace nolimit::aiming {
struct AimDiagnostics {
    float gain_x{}, gain_y{}, delay_ms{}, confidence{}, pending_counts{};
};
struct AimCommand {
    int dx{}, dy{};
    bool active{};
};
struct TargetSelection {
    Detection detection{};
    float x{-1}, y{-1};
    bool found{};
    int track_id{-1};
};
// NoLimit boundary adapter: AimBuddy tracking/control with an optional acquisition envelope.
class AimController final {
  public:
    explicit AimController(std::uint64_t compatibility_seed = 0);
    ~AimController();
    AimController(const AimController&) = delete;
    AimController& operator=(const AimController&) = delete;
    [[nodiscard]] AimCommand step(const DetectionBatch&, const AimSettings&, double mouse_x,
                                  double mouse_y, int width, int height, int head_class,
                                  double now_ms, int strafe_scene_direction = 0, bool diagonal = false);
    void reset() noexcept;
    void record_applied(int dx, int dy, double sent_ms);
    [[nodiscard]] AimDiagnostics diagnostics() const;
    [[nodiscard]] bool active() const noexcept;
    [[nodiscard]] int phase() const noexcept;
    [[nodiscard]] const TargetSelection& target() const noexcept;
    [[nodiscard]] std::pair<double, double> aim_point() const noexcept;

  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
} // namespace nolimit::aiming
