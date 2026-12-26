#pragma once
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>

namespace nolimit::humanization {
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
} // namespace nolimit::humanization
