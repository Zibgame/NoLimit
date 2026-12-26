#pragma once
#include <NoLimit/Aiming/AimSettings.hpp>
#include <NoLimit/Humanization/Primitives.hpp>
#include <utility>
#include <cstdint>
namespace nolimit::aiming {
// Relative counts/s, seconds for integration; no device access or queued motion.
class RecoilDynamics final {
  public:
    explicit RecoilDynamics(std::uint64_t seed = 0) noexcept : random_(seed) {}
    void reset() noexcept {
        started_ = last_ = -1;
        vy_ = ry_ = lateral_ = 0;
        lateral_emitted_ = 0;
        lateral_noise_ = {};
        slow_ = {};
        fast_ = {}; // Preserve RNG state: next press gets a new pattern.
    }
    std::pair<int, int> step(bool held, const AimSettings& s, double now) noexcept {
        if (!held || !s.recoil_enabled || !std::isfinite(now) || now < 0 ||
            !std::isfinite(s.recoil_vertical_speed) || s.recoil_vertical_speed < 0 ||
            s.recoil_vertical_speed > 500 || s.recoil_left_limit < 0 || s.recoil_left_limit > 100 ||
            s.recoil_right_limit < 0 || s.recoil_right_limit > 100 ||
            !std::isfinite(s.recoil_lateral_hz) || s.recoil_lateral_hz < .2F ||
            s.recoil_lateral_hz > 12 || !std::isfinite(s.recoil_horizontal_speed) ||
            std::abs(s.recoil_horizontal_speed) > 100 || !std::isfinite(s.recoil_humanization) ||
            s.recoil_humanization < 0 || s.recoil_humanization > 5 || s.recoil_smoothing_ms < 0 ||
            s.recoil_smoothing_ms > 50 || s.recoil_acceleration_ms < 0 ||
            s.recoil_acceleration_ms > 500 || s.recoil_delay_ms < 0 || s.recoil_delay_ms > 1000) {
            reset();
            return {};
        }
        if (last_ < 0 || now < last_ || now - last_ > 100) {
            reset();
            started_ = last_ = now;
            return {};
        }
        const double dt =
            std::clamp((now - std::max(last_, started_ + s.recoil_delay_ms)) / 1000., 0., .033);
        last_ = now;
        if (dt <= 0)
            return {};
        const float elapsed = static_cast<float>(std::max(0., now - started_ - s.recoil_delay_ms));
        const float ramp =
            s.recoil_acceleration_ms
                ? std::clamp((nolimit::humanization::acquisition_speed_scale(
                                  elapsed, static_cast<float>(s.recoil_acceleration_ms)) -
                              .4F) /
                                 .6F,
                             0.F, 1.F)
                : 1.F;
        // Keep the old 0..1 intensity range gentle; extend it to visibly stronger 1..5.
        const float amount = s.recoil_humanization <= 1
                                 ? .12F * s.recoil_humanization
                                 : .12F + .195F * (s.recoil_humanization - 1);
        const float slow = slow_.sample(random_, elapsed, 120, 420);
        const float fast = fast_.sample(random_, elapsed, 25, 90);
        const float variation = .75F * slow + .25F * fast;
        const double vertical = s.recoil_vertical_speed * ramp * (1 + amount * variation);
        const double alpha =
            s.recoil_smoothing_ms ? -std::expm1(-dt * 1000 / s.recoil_smoothing_ms) : 1;
        vy_ += alpha * (vertical - vy_);
        ry_ += vy_ * dt;
        const int y = static_cast<int>(std::round(ry_));
        ry_ -= y;

        // Absolute bounded offset, not a velocity bias: no accumulated left/right drift.
        const float interval = 500.F / s.recoil_lateral_hz;
        const float wave = lateral_noise_.sample(random_, elapsed, interval * .5F, interval * 1.5F);
        const float limit =
            static_cast<float>(wave < 0 ? s.recoil_left_limit : s.recoil_right_limit);
        const float amplitude = 1 - amount * .25F * (1 + slow);
        const double desired = wave * limit * ramp * amplitude;
        lateral_ += alpha * (desired - lateral_);
        const int offset = std::clamp(static_cast<int>(std::round(lateral_)), -s.recoil_left_limit,
                                      s.recoil_right_limit);
        const int x = offset - lateral_emitted_;
        lateral_emitted_ = offset;
        return {x, y};
    }

  private:
    nolimit::humanization::RandomSource random_;
    nolimit::humanization::RandomSegment slow_, fast_, lateral_noise_;
    double started_{-1}, last_{-1}, vy_{}, ry_{}, lateral_{};
    int lateral_emitted_{};
};
} // namespace nolimit::aiming
