#pragma once
#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <utility>
namespace nolimit::aiming {
// Pure output stage: conserve fractional counts and the smoothing backlog.
// No OS/device access. Reset discards pending input on release/pause.
class MotionOutput final {
  public:
    void reset() noexcept {
        pending_x_ = pending_y_ = residual_x_ = residual_y_ = 0;
    }
    void discard_axes(bool x, bool y) noexcept {
        if (x)
            pending_x_ = residual_x_ = 0;
        if (y)
            pending_y_ = residual_y_ = 0;
    }
    [[nodiscard]] std::pair<double, double> outstanding() const noexcept {
        return {pending_x_ + residual_x_, pending_y_ + residual_y_};
    }
    // Un-emitted smoothing backlog only. The fractional rounding residual is
    // not a displacement the device has received, so snap feedback must not
    // subtract it from the error or it creates a sub-count dead zone.
    [[nodiscard]] std::pair<double, double> pending() const noexcept {
        return {pending_x_, pending_y_};
    }
    [[nodiscard]] std::pair<int, int> sample(double dx, double dy, double dt_ms, double smoothing) {
        if (!std::isfinite(dx) || !std::isfinite(dy) || !std::isfinite(dt_ms) || dt_ms <= 0 ||
            !std::isfinite(smoothing) || smoothing < 0 || smoothing > 100)
            throw std::invalid_argument("Invalid motion output sample");
        // Preserve 0..95 response; reserve the last 5% for a distinct, finite tail.
        const double retain = smoothing <= 95 ? smoothing / 100.0 : .95 + (smoothing - 95) * .008;
        const double alpha =
            retain == 0 ? 1 : -std::expm1(std::log(retain) * dt_ms / (1000.0 / 240));
        const auto axis = [&](double input, double& pending, double& residual) {
            pending += input;
            const double delivered = alpha * pending;
            pending -= delivered;
            residual += delivered;
            if (!std::isfinite(residual) || !std::isfinite(pending))
                throw std::overflow_error("Motion output overflow");
            const double whole = std::round(residual);
            if (whole < std::numeric_limits<int>::min() || whole > std::numeric_limits<int>::max())
                throw std::overflow_error("Motion output exceeds integer range");
            residual -= whole;
            return static_cast<int>(whole);
        };
        return {axis(dx, pending_x_, residual_x_), axis(dy, pending_y_, residual_y_)};
    }
    // Snap output: same fractional-count conservation, but the smoothing is a
    // light first-order tail instead of the humanized backlog. At 0 the whole
    // displacement is emitted immediately; at 100 the tail is still only ~9 ms,
    // so a snap is never reduced to a slow crawl.
    [[nodiscard]] std::pair<int, int> sample_snap(double dx, double dy, double dt_ms,
                                                  double smoothing) {
        if (!std::isfinite(dx) || !std::isfinite(dy) || !std::isfinite(dt_ms) || dt_ms <= 0 ||
            !std::isfinite(smoothing) || smoothing < 0 || smoothing > 100)
            throw std::invalid_argument("Invalid snap output sample");
        const double tau_ms = 1.0 + std::clamp(smoothing, 0.0, 100.0) * .08;
        const double alpha = -std::expm1(-dt_ms / tau_ms);
        const auto axis = [&](double input, double& pending, double& residual) {
            pending += input;
            const double delivered = alpha * pending;
            pending -= delivered;
            residual += delivered;
            if (!std::isfinite(residual) || !std::isfinite(pending))
                throw std::overflow_error("Snap output overflow");
            const double whole = std::round(residual);
            if (whole < std::numeric_limits<int>::min() || whole > std::numeric_limits<int>::max())
                throw std::overflow_error("Snap output exceeds integer range");
            residual -= whole;
            return static_cast<int>(whole);
        };
        return {axis(dx, pending_x_, residual_x_), axis(dy, pending_y_, residual_y_)};
    }

  private:
    double pending_x_{}, pending_y_{}, residual_x_{}, residual_y_{};
};
} // namespace nolimit::aiming
