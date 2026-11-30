#pragma once
#include <NoLimit/Aiming/AimController.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace nolimit::aiming {
// Commands newer than the captured image have not yet been observed. Keep them
// in a bounded ledger instead of repeatedly steering against the same old error.
// camera_gain is the screen pixels moved per raw mouse count in the game; it is
// the single unit bridge between the pixel-space controller and the device.
class FovFeedback final {
  public:
    void reset() noexcept {
        read_ = count_ = 0;
        pending_x_ = pending_y_ = 0;
        interval_x_ = interval_y_ = 0;
        captured_ms_ = 0;
        width_ = height_ = 0;
        has_obs_ = false;
        new_image_ = false;
        // Keep the learned gain across releases: it describes the game's
        // sensitivity, not this particular engagement. Only a change to the
        // configured camera_gain restarts the estimate.
    }
    // Effective screen pixels per raw count. Starts from the configured
    // camera_gain and self-calibrates from observed target motion, so a wrong
    // setting no longer turns a snap into a slow crawl. A change to the
    // configured value restarts the estimate from that value.
    [[nodiscard]] double effective_gain(double requested = 2.0) noexcept {
        const double r = std::clamp(requested, .1, 8.0);
        if (std::abs(r - requested_gain_) > 1e-6) {
            requested_gain_ = r;
            gain_ = r;
        }
        return gain_;
    }
    // Feed the raw target point of the newest observation. Called once per new
    // image; it measures how far the target actually moved on screen compared
    // with the commands sent since the previous image and corrects the gain.
    void observe(double x, double y) noexcept {
        if (!new_image_ || !std::isfinite(x) || !std::isfinite(y)) {
            new_image_ = false;
            return;
        }
        new_image_ = false;
        if (!has_obs_) {
            obs_x_ = x;
            obs_y_ = y;
            has_obs_ = true;
            interval_x_ = interval_y_ = 0;
            return;
        }
        const double counts = std::hypot(interval_x_, interval_y_);
        const double shift_x = obs_x_ - x, shift_y = obs_y_ - y;
        const double shift = std::hypot(shift_x, shift_y);
        // Moving the camera right makes the target slide left: the observed
        // shift and the command point the same way in screen coordinates.
        const double dot = shift_x * interval_x_ + shift_y * interval_y_;
        // Only large commands are reliable: during tracking the target's own
        // motion dominates the observed shift, so a tiny correction would bias
        // the estimate. Acquisitions move many counts and are trustworthy.
        if (counts >= 6.0 && shift >= 4.0 && dot > 0) {
            const double measured = shift / counts;
            if (measured >= .15 && measured <= 6.0) {
                gain_ += (measured - gain_) * .9;
                gain_ = std::clamp(gain_, .1, 8.0);
            }
        }
        obs_x_ = x;
        obs_y_ = y;
        interval_x_ = interval_y_ = 0;
    }
    [[nodiscard]] bool prepare(const DetectionBatch& batch, double now, int width,
                               int height) noexcept {
        if (width != width_ || height != height_) {
            reset();
            width_ = width;
            height_ = height;
        }
        new_image_ = false;
        if (batch.captured == Clock::time_point{} || !batch.count)
            return false;
        const double captured = milliseconds(batch.captured.time_since_epoch());
        if (!std::isfinite(now) || captured > now || now - captured > 100 ||
            captured < captured_ms_)
            return false;
        new_image_ = captured > captured_ms_;
        captured_ms_ = captured;
        while (count_ && sent_[read_].time < captured) {
            pending_x_ -= sent_[read_].dx;
            pending_y_ -= sent_[read_].dy;
            interval_x_ += sent_[read_].dx;
            interval_y_ += sent_[read_].dy;
            read_ = (read_ + 1) % sent_.size();
            --count_;
        }
        return count_ < sent_.size();
    }
    [[nodiscard]] std::pair<double, double> reference(double x, double y,
                                                      double camera_gain = 2.0) const noexcept {
        const double gain = std::clamp(camera_gain, .05, 8.0);
        return {x + pending_x_ * gain, y + pending_y_ * gain};
    }
    // Allow the full observed correction in one frame. The only hard limits are
    // direction and overshoot: a pending-command estimate must never make the
    // controller drive past the selected point or away from it.
    [[nodiscard]] bool constrain(AimCommand& command, const TargetSelection& target, double x,
                                 double y, double camera_gain = 2.0) const noexcept {
        const double gain = std::clamp(camera_gain, .05, 8.0);
        const auto [rx, ry] = reference(x, y, gain);
        const auto arrived = [&](double px, double py) {
            return target.found && std::isfinite(px) && std::isfinite(py) &&
                   std::abs(target.x - px) <= std::max(.75, gain) &&
                   std::abs(target.y - py) <= std::max(.75, gain);
        };
        // The reticle is on target only when the delayed detection, shifted by
        // the commands already in flight, reaches the center. Comparing against
        // the raw center would stop the snap while the camera is still moving.
        if (arrived(rx, ry)) {
            command.dx = command.dy = 0;
            return true;
        }
        // Errors are in raw counts. The dead band is at least one raw count:
        // correcting below one count only makes the reticle zigzag as the
        // rounded integer output alternates around the target.
        const double deadband = std::max(.75, gain) / gain;
        const auto axis = [&](int value, double error) {
            if (!std::isfinite(error) || std::abs(error) <= deadband || value * error <= 0)
                return 0;
            const double limit = std::abs(error);
            return static_cast<int>(std::clamp<double>(value, -limit, limit));
        };
        const int dx = target.found ? axis(command.dx, (target.x - rx) / gain) : 0;
        const int dy = target.found ? axis(command.dy, (target.y - ry) / gain) : 0;
        const bool changed = dx != command.dx || dy != command.dy;
        command.dx = dx;
        command.dy = dy;
        return changed;
    }
    // Call only after successful device submission. Never overwrite unobserved commands.
    void record(int dx, int dy, double now) noexcept {
        if ((!dx && !dy) || count_ == sent_.size())
            return;
        sent_[(read_ + count_) % sent_.size()] = {now, dx, dy};
        ++count_;
        pending_x_ += dx;
        pending_y_ += dy;
    }

  private:
    struct Sent {
        double time{};
        int dx{}, dy{};
    };
    std::array<Sent, 512> sent_{};
    std::size_t read_{}, count_{};
    double pending_x_{}, pending_y_{}, captured_ms_{};
    double interval_x_{}, interval_y_{};
    double obs_x_{}, obs_y_{};
    bool has_obs_{}, new_image_{};
    double gain_{2.0}, requested_gain_{2.0};
    int width_{}, height_{};
};
} // namespace nolimit::aiming
