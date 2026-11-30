#pragma once
#include <algorithm>
#include <cmath>
#include <utility>

namespace nolimit::aiming {
// Dedicated FOV snap controller. Units: screen pixels and milliseconds.
//
// This is not a humanized trajectory. It is a critically damped pursuit loop
// with velocity feed-forward and an arrival clamp:
//   * a long acquisition error is closed in one or two render frames;
//   * a moving target is led by its measured velocity instead of lagging;
//   * the output never steps past the target, so there is no overshoot;
//   * velocity stays continuous between frames, so tracking is fluid.
//
// The caller converts the returned pixel displacement to raw mouse counts.
class SnapMotion final {
  public:
    void reset() noexcept {
        vx_ = vy_ = 0;
    }

    [[nodiscard]] std::pair<double, double> update(double dx, double dy, double dt_ms,
                                                   double snap_strength, double max_speed,
                                                   double target_vx = 0.0,
                                                   double target_vy = 0.0) noexcept {
        if (!std::isfinite(dx) || !std::isfinite(dy) || !std::isfinite(dt_ms) || dt_ms <= 0 ||
            !std::isfinite(max_speed))
            return {0, 0};

        const double distance = std::hypot(dx, dy);
        if (!std::isfinite(distance)) {
            vx_ = vy_ = 0;
            return {0, 0};
        }

        const double s = std::clamp(snap_strength, 0.0, 1.0);
        // Response time: 4 ms at zero snap, 0.4 ms at full snap. Even the
        // lowest setting stays quick, so a snap never feels sluggish; the
        // arrival clamp keeps the loop stable and overshoot-free.
        const double response_ms = 4.0 - 3.6 * s;
        const double velocity_tau_ms = 2.0 - 1.8 * s;

        // Bound detection-velocity spikes; a genuinely fast target keeps its
        // measured velocity for interception.
        constexpr double max_follow_speed = 32.0; // px/ms
        const double measured = std::hypot(target_vx, target_vy);
        const double scale =
            measured > max_follow_speed && measured > 1e-9 ? max_follow_speed / measured : 1.0;
        const double follow_x = target_vx * scale;
        const double follow_y = target_vy * scale;

        // Zero position error (reticle inside the zone) must not kill the
        // velocity-matching term: this is the sticky-follow component, which
        // keeps the camera moving with the target without any recentring.
        double desired_x = follow_x + (distance >= 1e-9 ? dx / response_ms : 0.0);
        double desired_y = follow_y + (distance >= 1e-9 ? dy / response_ms : 0.0);
        const double speed_cap = std::max(0.0, max_speed) + std::hypot(follow_x, follow_y);
        const double desired_speed = std::hypot(desired_x, desired_y);
        if (desired_speed > speed_cap && desired_speed > 1e-9) {
            desired_x *= speed_cap / desired_speed;
            desired_y *= speed_cap / desired_speed;
        }

        // Exact integral of an exponentially smoothed velocity. Frame-rate
        // independent and free of per-frame jumps.
        const double alpha = -std::expm1(-dt_ms / velocity_tau_ms);
        double x = desired_x * dt_ms + (vx_ - desired_x) * velocity_tau_ms * alpha;
        double y = desired_y * dt_ms + (vy_ - desired_y) * velocity_tau_ms * alpha;
        vx_ += (desired_x - vx_) * alpha;
        vy_ += (desired_y - vy_) * alpha;

        // Arrival clamp: never step past the target in one frame. A moving
        // target gets its own feed-forward displacement as extra allowance.
        const double allowance = distance + std::hypot(follow_x, follow_y) * dt_ms;
        const double step = std::hypot(x, y);
        if (step > allowance && step > 1e-9) {
            const double k = allowance / step;
            x *= k;
            y *= k;
            // Bleed the velocity so the next frame does not overshoot either.
            const double v = std::hypot(vx_, vy_);
            if (v > 1e-9) {
                const double vk = std::min(1.0, allowance / (v * dt_ms));
                vx_ *= vk;
                vy_ *= vk;
            }
        }
        return {x, y};
    }

    // Anti-windup: adopt the velocity actually allowed by the output limiter.
    void accepted(double dx, double dy, double dt, bool limit_x, bool limit_y) noexcept {
        if (!std::isfinite(dx) || !std::isfinite(dy) || !std::isfinite(dt) || dt <= 0)
            return;
        if (limit_x)
            vx_ = dx / dt;
        if (limit_y)
            vy_ = dy / dt;
    }

  private:
    double vx_{}, vy_{};
};
} // namespace nolimit::aiming
