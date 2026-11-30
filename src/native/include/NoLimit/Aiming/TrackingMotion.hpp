#pragma once
#include <algorithm>
#include <cmath>
#include <utility>

namespace nolimit::aiming {
// Continuous feedback for a moving screen-space target. Units: pixels and ms.
// The controller follows an intercept: measured target velocity supplies the
// feed-forward term, while distance-dependent proportional feedback closes the
// remaining error. Exponential velocity smoothing keeps the motion continuous.
class TrackingMotion final {
  public:
    void reset() noexcept {
        vx_ = vy_ = 0;
    }

    [[nodiscard]] std::pair<double, double> update(double dx, double dy, double dt, double response,
                                                   double max_speed, double strength = 1.0,
                                                   double target_vx = 0.0,
                                                   double target_vy = 0.0) noexcept {
        const double distance = std::hypot(dx, dy);
        // Far errors accelerate acquisition; near errors progressively brake.
        // Unlike a fixed-speed flick, this term never stops chasing a target
        // which keeps moving away from the reticle.
        const double distance_blend = 1.0 - std::exp(-distance / 70.0);
        const double safe_response = std::max(.01, response);
        // Boosted pursuit: long-range acquisition is roughly 3x faster while
        // the same exponential velocity model preserves smooth braking inside.
        const double acquisition_boost = 1.0 + 2.0 * distance_blend;
        const double response_ms = (6.0 + 14.0 * distance_blend) / (safe_response * acquisition_boost);
        const double velocity_tau_ms = (3.0 + 7.0 * distance_blend) / (safe_response * acquisition_boost);
        const double assistance = std::clamp(strength, 0.0, 1.0);
        const double speed_limit = std::max(0.0, max_speed);

        // Bound only detection-velocity spikes. The final cap additionally
        // includes this feed-forward speed, so following a fast box cannot
        // consume the entire correction budget and fall behind indefinitely.
        // Detection noise is bounded well above plausible screen-space box speed;
        // a genuinely fast target keeps its measured velocity for interception.
        constexpr double max_follow_speed = 24.0;
        const double measured_speed = std::hypot(target_vx, target_vy);
        const double target_scale =
            measured_speed > max_follow_speed && measured_speed > 1e-9
                ? max_follow_speed / measured_speed
                : 1.0;
        const double follow_x = target_vx * target_scale * assistance;
        const double follow_y = target_vy * target_scale * assistance;
        double desired_x = follow_x + dx * assistance / response_ms;
        double desired_y = follow_y + dy * assistance / response_ms;
        const double speed_cap = speed_limit + std::hypot(follow_x, follow_y);
        const double desired_speed = std::hypot(desired_x, desired_y);
        if (desired_speed > speed_cap && desired_speed > 1e-9) {
            desired_x *= speed_cap / desired_speed;
            desired_y *= speed_cap / desired_speed;
        }

        // Exact integral of exponentially smoothed velocity for this sample.
        // This is frame-rate independent and avoids abrupt per-frame increments.
        const double alpha = -std::expm1(-dt / velocity_tau_ms);
        const double x = desired_x * dt + (vx_ - desired_x) * velocity_tau_ms * alpha;
        const double y = desired_y * dt + (vy_ - desired_y) * velocity_tau_ms * alpha;
        vx_ += (desired_x - vx_) * alpha;
        vy_ += (desired_y - vy_) * alpha;
        return {x, y};
    }

    // Anti-windup: retain the velocity actually allowed by the output limiter,
    // without restarting target acquisition or its reaction timer.
    void accepted(int dx, int dy, double dt, bool limit_x, bool limit_y) noexcept {
        if (limit_x)
            vx_ = dx / dt;
        if (limit_y)
            vy_ = dy / dt;
    }

  private:
    double vx_{}, vy_{};
};
} // namespace nolimit::aiming
