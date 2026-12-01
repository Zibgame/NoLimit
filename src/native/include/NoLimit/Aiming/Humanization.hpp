#pragma once
#include <NoLimit/Aiming/AimSettings.hpp>
#include <algorithm>
#include <cmath>
#include <chrono>
#include <cstdint>
namespace nolimit::aiming::humanization {
// Polynomial recovered from HumanizedMovement::minimum_jerk_position at fc20019^.
// This shapes a speed ceiling only; it is not a second trajectory/controller.
inline float acquisition_speed_scale(float elapsed_ms, float duration_ms) noexcept {
    if (!std::isfinite(elapsed_ms) || !std::isfinite(duration_ms) || duration_ms <= 0)
        return 1;
    const float u = std::clamp(elapsed_ms / duration_ms, 0.F, 1.F);
    const float position = u * u * u * (10 + u * (-15 + 6 * u));
    return .4F + .6F * position;
}
// Shared bounded random segments. RNG survives reset so a new press/target
// does not replay the same pattern. Seed injection supports local simulation.
class RandomSource {
  public:
    explicit RandomSource(std::uint64_t seed = 0) noexcept
        : state_(seed ? seed
                      : (static_cast<std::uint64_t>(
                             std::chrono::steady_clock::now().time_since_epoch().count()) |
                         1ULL)) {}
    float next() noexcept {
        auto x = state_;
        x ^= x >> 12;
        x ^= x << 25;
        x ^= x >> 27;
        state_ = x;
        return static_cast<float>((x * 2685821657736338717ULL) >> 40) * (1.F / 16777216.F);
    }

  private:
    std::uint64_t state_;
};
struct RandomSegment {
    float from{}, to{}, duration{};
    double started{-1};
    float sample(RandomSource& random, double now, float minimum, float maximum) noexcept {
        const auto next = [&] {
            to = 2 * random.next() - 1;
            duration = minimum + (maximum - minimum) * random.next();
        };
        if (started < 0) {
            started = now;
            next();
        }
        while (now >= started + duration) {
            from = to;
            started += duration;
            next();
        }
        const float u = std::clamp(static_cast<float>((now - started) / duration), 0.F, 1.F);
        const float blend = u * u * u * (10 + u * (-15 + 6 * u));
        return from + (to - from) * blend;
    }
};
// One feedback-shaping stage; random profiles, no repeated oscillator.
class MotionEffects {
  public:
    explicit MotionEffects(std::uint64_t seed=0) noexcept : random_(seed) {}
    AimSettings settings{};
    void reset() noexcept {
        vx_ = vy_ = previous_x_ = previous_y_ = 0;
        noise_x_ = {};
        noise_y_ = {};
    }
    float begin_acquisition() noexcept {
        noise_x_ = {};
        noise_y_ = {};
        previous_x_ = previous_y_ = 0;
        curve_scale_ = (random_.next() < .5F ? -1.F : 1.F) * (.5F + .5F * random_.next());
        curve_time_ = .8F + .2F * random_.next();
        transition_time_ = .8F + .2F * random_.next();
        smoothing_scale_ = .8F + .2F * random_.next();
        return .8F + .2F * random_.next();
    }
    void apply(float elapsed_ms, float dt, float ex, float ey, float deadzone, float& x,
               float& y) noexcept {
        const float input_length = std::hypot(x, y), distance = std::hypot(ex, ey);
        if (dt <= 0 || distance <= deadzone || input_length < 1e-6F) {
            reset();
            return;
        }
        const float quiet = std::clamp((distance - deadzone - 2.F) / 6.F, 0.F, 1.F);
        if (settings.bezier_enabled && elapsed_ms < settings.bezier_duration_ms * curve_time_) {
            const float u =
                std::clamp(elapsed_ms / (settings.bezier_duration_ms * curve_time_), 0.F, 1.F);
            // B(t) with control points (0,0),(1/3,c),(2/3,c),(1,0).
            const float slope = 3 * settings.bezier_curvature * curve_scale_ * (1 - 2 * u) * quiet;
            x -= ey / distance * input_length * slope;
            y += ex / distance * input_length * slope;
        }
        if (settings.tremor_enabled) {
            const float interval = 500.F / settings.tremor_frequency_hz;
            const float nx = noise_x_.sample(random_, elapsed_ms, interval * .5F, interval * 1.5F);
            const float ny = noise_y_.sample(random_, elapsed_ms, interval * .5F, interval * 1.5F);
            const float amp = settings.tremor_amplitude_px * quiet;
            x += amp * (nx - previous_x_);
            y += amp * (ny - previous_y_);
            previous_x_ = nx;
            previous_y_ = ny;
        } else {
            previous_x_ = previous_y_ = 0;
            noise_x_ = {};
            noise_y_ = {};
        }
        // Smoothing and transitions share ONE velocity filter: no cascaded delay.
        float tau = settings.motion_smoothing_enabled
                        ? settings.motion_smoothing_ms * smoothing_scale_ / 1000.F
                        : 0;
        if (settings.transitions_enabled &&
            elapsed_ms < settings.transition_ms * transition_time_) {
            const float u =
                std::clamp(elapsed_ms / (settings.transition_ms * transition_time_), 0.F, 1.F);
            tau = std::max(tau,
                           settings.transition_ms * transition_time_ / 3000.F * (1 - u) * (1 - u));
        }
        if (tau > 0) {
            const float a = -std::expm1(-dt / tau);
            x = (vx_ + a * (x / dt - vx_)) * dt;
            y = (vy_ + a * (y / dt - vy_)) * dt;
        }
        const float projection = x * ex + y * ey;
        if (projection < 0) {
            const float away = projection / (distance * distance);
            x -= away * ex;
            y -= away * ey;
        }
        const float length = std::hypot(x, y),
                    limit = std::min(input_length, std::max(0.F, distance - deadzone));
        if (length > limit) {
            x *= limit / length;
            y *= limit / length;
        }
        vx_ = x / dt;
        vy_ = y / dt;
    }

  private:
    RandomSource random_;
    RandomSegment noise_x_, noise_y_;
    float previous_x_{}, previous_y_{}, curve_scale_{1}, curve_time_{1}, transition_time_{1},
        smoothing_scale_{1};
    float vx_{}, vy_{};
};
} // namespace nolimit::aiming::humanization
