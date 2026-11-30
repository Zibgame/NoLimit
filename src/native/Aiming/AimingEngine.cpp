#include <NoLimit/Aiming/AimingEngine.hpp>
#include <NoLimit/Aiming/Makcu.hpp>
#include <NoLimit/Core/Keybind.hpp>
namespace nolimit::aiming {
AimingEngine::~AimingEngine() {
    reset();
}
void AimingEngine::set_settings(const AimSettings& s) noexcept {
    settings_.store(s, std::memory_order_release);
}
AimSettings AimingEngine::get_settings() const noexcept {
    return settings_.load(std::memory_order_acquire);
}
void AimingEngine::reset() noexcept {
    controller_.reset();
    feedback_.reset();
    if (device_button_down_ && mouse::makcu_device().button(0, false))
        device_button_down_ = false;
}
bool AimingEngine::update(const DetectionBatch& batch, const AimSettings& s, double mx, double my,
                          int width, int height, int head_class) {
    set_settings(s);
    const std::string_view primary(s.aim_keybind), secondary(s.second_aim_keybind);
    if (!s.enabled || !input::binding_active(primary, secondary, input::is_down(primary),
                                             input::is_down(secondary))) {
        reset();
        return false;
    }
    auto& device = mouse::makcu_device();
    if (!device.status().connected) {
        reset();
        return false;
    }
    // Retry an unconfirmed release before accepting any new action.
    if (device_button_down_ && !controller_.button_down()) {
        if (!device.button(0, false)) {
            controller_.reset();
            return false;
        }
        device_button_down_ = false;
    }
    const bool fov = s.detection_area == 1;
    if (fov != fov_mode_) {
        reset();
        fov_mode_ = fov;
    }
    const double now = milliseconds(Clock::now().time_since_epoch());
    if (fov) {
        const double captured = batch.captured == Clock::time_point{}
                                    ? -1e9
                                    : milliseconds(batch.captured.time_since_epoch());
        const bool live = batch.count && captured <= now + 1.0 && now - captured <= 120.0;
        if (!live) {
            // No live detection: stop steering but keep the ledger and the
            // learned gain. A stale target must never keep dragging the mouse.
            controller_.reset();
            if (device_button_down_ && device.button(0, false))
                device_button_down_ = false;
            return false;
        }
        // Refresh the ledger on a new image. On the render frames in between we
        // keep stepping against the retained detection: the reference already
        // includes the commands still in flight, so the snap glides at render
        // cadence instead of stuttering once per detection and then waiting.
        (void)feedback_.prepare(batch, now, width, height);
    }
    // Self-calibrated gain: the controller, the reference and the limiter all share it so a wrong camera_gain cannot make a snap crawl.
    const double gain = fov ? feedback_.effective_gain(s.camera_gain) : s.camera_gain;
    const auto [rx, ry] = fov ? feedback_.reference(mx, my, gain) : std::pair{mx, my};
    auto motion_settings = s;
    if (fov) motion_settings.camera_gain = static_cast<float>(gain);
    // A predicted arrival is not an observed hit: never click on pending movement.
    if (fov && std::hypot(rx - mx, ry - my) > .5)
        motion_settings.auto_fire = false;
    DetectionBatch focused;
    const DetectionBatch* input = &batch;
    if (fov && s.target_head && head_class >= 0 && controller_.target().found) {
        focused = batch;
        focused.count = 0;
        // Prefer a head geometrically associated with the current player.
        for (std::size_t i = 0; i < std::min(batch.count, batch.detections.size()); ++i) {
            const auto point = eligible_point(batch.detections[i], s, width, height);
            if (point.found && point.detection.class_id == head_class &&
                controller_.matches_target(point, now))
                focused.detections[focused.count++] = point.detection;
        }
        if (!focused.count) {
            // No associated head: fall back to the associated body, rather than
            // jumping to another player's head or steering at a cached head.
            for (std::size_t i = 0; i < std::min(batch.count, batch.detections.size()); ++i) {
                const auto point = eligible_point(batch.detections[i], s, width, height);
                if (point.found && point.detection.class_id != head_class &&
                    controller_.matches_target(point, now))
                    focused.detections[focused.count++] = point.detection;
            }
        }
        if (focused.count)
            input = &focused;
    }
    auto command =
        controller_.step(*input, motion_settings, rx, ry, width, height, head_class, now);
    const auto proposed = command;
    if (fov) {
        const auto& observed = controller_.target();
        if (observed.found)
            feedback_.observe(observed.x, observed.y);
    }
    if (fov && feedback_.constrain(command, controller_.steering_target(), mx, my, gain))
        controller_.accept_limited_motion(proposed, command);
    if (command.release && device_button_down_) {
        if (!device.button(0, false)) {
            controller_.reset();
            return false;
        }
        device_button_down_ = false;
    }
    if (command.dx || command.dy) {
        // In FOV mode every step is sent with km.move_now so MAKCU's AUTO
        // interpolation cannot smear the movement across the gap between
        // detection frames. The controller already generates a smooth, damped
        // trajectory; letting the device interpolate as well would make the
        // in-flight ledger wrong and produce the classic close-range zigzag.
        // Humanized modes keep the smoothed path.
        const bool sent = fov ? device.move_now(command.dx, command.dy)
                              : device.move(command.dx, command.dy);        if (!sent) {
            reset();
            return false;
        }
        if (fov) {
            feedback_.record(command.dx, command.dy, milliseconds(Clock::now().time_since_epoch()));
            controller_.record_applied(command.dx, command.dy, milliseconds(Clock::now().time_since_epoch()));
        }
    }
    if (command.press) {
        if (!device.button(0, true)) {
            reset();
            return false;
        }
        device_button_down_ = true;
    }
    return command.active;
}
} // namespace nolimit::aiming
