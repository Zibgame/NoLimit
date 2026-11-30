#pragma once

#include <cmath>

namespace nolimit::aiming {
// 1 Euro Filter (Casiez, Roussel, Vogel — CHI 2012): speed-adaptive low-pass.
// Slow or stationary signals are smoothed aggressively; fast signals are
// tracked with almost no lag. cutoff = min_cutoff + beta * |filtered speed|.
// Times are in seconds, positions in the caller's unit (screen pixels here).
class OneEuroFilter final {
  public:
    OneEuroFilter(double min_cutoff_hz = 1.0, double beta = 0.0,
                  double derivative_cutoff_hz = 1.0) noexcept
        : min_cutoff_(min_cutoff_hz), beta_(beta), dcutoff_(derivative_cutoff_hz) {}

    void set_parameters(double min_cutoff_hz, double beta,
                        double derivative_cutoff_hz = 1.0) noexcept {
        if (std::isfinite(min_cutoff_hz) && min_cutoff_hz > 0)
            min_cutoff_ = min_cutoff_hz;
        if (std::isfinite(beta) && beta >= 0)
            beta_ = beta;
        if (std::isfinite(derivative_cutoff_hz) && derivative_cutoff_hz > 0)
            dcutoff_ = derivative_cutoff_hz;
    }

    void reset() noexcept {
        first_ = true;
        x_ = dx_ = 0;
    }

    [[nodiscard]] double filter(double value, double dt_s) noexcept {
        if (!std::isfinite(value))
            return x_;
        if (first_ || !std::isfinite(dt_s) || dt_s <= 0) {
            first_ = false;
            x_ = value;
            dx_ = 0;
            return value;
        }
        const double derivative = (value - x_) / dt_s;
        dx_ += alpha(dcutoff_, dt_s) * (derivative - dx_);
        const double cutoff = min_cutoff_ + beta_ * std::abs(dx_);
        x_ += alpha(cutoff, dt_s) * (value - x_);
        return x_;
    }

  private:
    static double alpha(double cutoff_hz, double dt_s) noexcept {
        const double tau = 1.0 / (2 * 3.14159265358979323846 * cutoff_hz);
        return 1.0 / (1.0 + tau / dt_s);
    }
    double min_cutoff_, beta_, dcutoff_;
    double x_{}, dx_{};
    bool first_{true};
};
} // namespace nolimit::aiming
