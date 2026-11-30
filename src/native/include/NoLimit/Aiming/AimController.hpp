#pragma once
#include <NoLimit/Aiming/HumanizedMovement.hpp>
#include <NoLimit/Aiming/MotionOutput.hpp>
#include <NoLimit/Aiming/OneEuroFilter.hpp>
#include <NoLimit/Aiming/SnapMotion.hpp>
#include <NoLimit/Aiming/TargetSelection.hpp>
#include <array>
#include <random>
namespace nolimit::aiming {
struct AimCommand {
    int dx{}, dy{};
    bool press{}, release{}, active{};
};
// Render-thread controller. Pure calculation: no keyboard, device, OS or clock reads.
class AimController final {
  public:
    explicit AimController(std::uint64_t seed = 0);
    [[nodiscard]] AimCommand step(const DetectionBatch&, const AimSettings&, double mouse_x,
                                  double mouse_y, int width, int height, int head_class,
                                  double now_ms);
    void reset() noexcept;
    // Discard a constrained trajectory without restarting target reaction or clicks.
    void discard_motion() noexcept {
        movement_.reset();
        output_.reset();
        snap_.reset();
        last_delta_px_x_ = last_delta_px_y_ = 0;
    }
    [[nodiscard]] bool matches_target(const TargetSelection& candidate,
                                      double now_ms) const noexcept {
        return same_target(candidate, now_ms);
    }
    // Record the camera motion actually submitted to the device (post
    // limiter), with its submission time. A capture only observes the
    // commands submitted before it was taken, so the entries are kept in a
    // small timestamped ledger and summed over the exact interval between
    // two capture timestamps: observed screen motion = world − applied.
    void record_applied(int dx, int dy, double now_ms) noexcept {
        if ((!dx && !dy) || !std::isfinite(now_ms))
            return;
        if (applied_count_ == applied_log_.size()) {
            applied_read_ = (applied_read_ + 1) % applied_log_.size();
            --applied_count_;
        }
        applied_log_[(applied_read_ + applied_count_) % applied_log_.size()] = {
            now_ms, dx * last_gain_, dy * last_gain_};
        ++applied_count_;
    }
    void accept_limited_motion(const AimCommand& proposed, const AimCommand& applied) noexcept {
        bool x = proposed.dx != applied.dx, y = proposed.dy != applied.dy;
        if (!x && !y)
            x = y = true; // settled: discard fractions on both axes
        output_.discard_axes(x, y);
        snap_.accepted(applied.dx * last_gain_, applied.dy * last_gain_, motion_dt_ms_, x, y);
    }
    [[nodiscard]] static MovementProfile movement_profile(const AimSettings&);
    [[nodiscard]] bool active() const noexcept {
        return active_;
    }
    [[nodiscard]] bool button_down() const noexcept {
        return button_down_;
    }
    [[nodiscard]] int phase() const noexcept {
        return static_cast<int>(phase_);
    }
    [[nodiscard]] TargetSelection steering_target() const noexcept {
        auto result = target_;
        result.x = static_cast<float>(aim_x_);
        result.y = static_cast<float>(aim_y_);
        return result;
    }
    [[nodiscard]] const TargetSelection& target() const noexcept {
        return target_;
    }
    [[nodiscard]] std::pair<double, double> aim_point() const noexcept {
        return {aim_x_, aim_y_};
    }
    // Telemetry: geometry and control components of the last step.
    [[nodiscard]] double last_error_distance() const noexcept {
        return last_error_distance_;
    }
    [[nodiscard]] bool inside_box() const noexcept {
        return locked_;
    }
    // Estimated target world velocity (camera motion removed), px/s.
    [[nodiscard]] std::pair<double, double> world_velocity() const noexcept {
        return {wvx_, wvy_};
    }
    // Own camera motion counted between the last two captures, px.
    [[nodiscard]] std::pair<double, double> applied_interval() const noexcept {
        return {applied_px_x_, applied_px_y_};
    }
    // Raw screen velocity between the last two captures, px/s.
    [[nodiscard]] std::pair<double, double> screen_velocity() const noexcept {
        return {vx_, vy_};
    }
    [[nodiscard]] std::uint64_t shots_fired() const noexcept {
        return shots_;
    }

  private:
    enum class Phase { idle = 0, reacting = 1, flicking = 2, tracking = 4, aligned = 5 };
    void update_clicks(AimCommand&, const AimSettings&, bool on_target, double now_ms);
    [[nodiscard]] bool same_target(const TargetSelection&, double now_ms) const noexcept;
    HumanizedMovement movement_;
    SnapMotion snap_;
    double motion_dt_ms_{1000.0 / 240};
    double last_gain_{2.0};
    MotionOutput output_;
    std::mt19937_64 rng_;
    TargetSelection target_{};
    AimSettings previous_settings_{};
    bool active_{}, button_down_{}, has_time_{}, has_sample_{};
    bool tracking_contact_{};
    bool locked_{};
    double last_tracking_contact_ms_{-1e9};
    bool stable_point_valid_{};
    // Stabilized bounding box (FOV mode). Center goes through a 1 Euro filter,
    // size through a light constant-tau EMA. Units: screen pixels.
    OneEuroFilter box_fx_{1.0, .05}, box_fy_{1.0, .05};
    double box_min_x_{}, box_min_y_{}, box_max_x_{}, box_max_y_{};
    double box_w_{}, box_h_{};
    // Own camera motion observed between the last two capture timestamps,
    // in screen px. Used to recover the target's world velocity.
    struct AppliedEntry {
        double time{}, px_x{}, px_y{};
    };
    std::array<AppliedEntry, 64> applied_log_{};
    std::size_t applied_read_{}, applied_count_{};
    double applied_px_x_{}, applied_px_y_{};
    // Estimated target world velocity (camera motion removed), px/s.
    double wvx_{}, wvy_{};
    bool wv_valid_{};
    double last_error_distance_{-1};
    Phase phase_{Phase::idle};
    int width_{}, height_{};
    int pending_class_{-1};
    double pending_class_since_ms_{};
    double time_ms_{}, last_seen_ms_{}, reaction_until_ms_{}, release_at_ms_{}, next_shot_ms_{};
    double sample_x_{}, sample_y_{}, sample_ms_{}, vx_{}, vy_{};
    // Previous FOV snap output in screen pixels. Used to recover the camera's
    // own velocity so the feed-forward can target the *world* velocity instead
    // of the screen velocity (which already contains the camera motion).
    double last_delta_px_x_{}, last_delta_px_y_{};
    double aim_x_{-1}, aim_y_{-1};
    std::uint64_t sample_sequence_{}, shots_{};
};
} // namespace nolimit::aiming
