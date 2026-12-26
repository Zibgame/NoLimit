#pragma once
#include <NoLimit/Aiming/AimSettings.hpp>
#include <NoLimit/Humanization/Primitives.hpp>

namespace nolimit::aiming::humanization {
using nolimit::humanization::acquisition_speed_scale;
using nolimit::humanization::RandomSegment;
using nolimit::humanization::RandomSource;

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
        reset();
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
