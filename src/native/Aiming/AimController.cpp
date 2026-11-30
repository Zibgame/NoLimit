#include <NoLimit/Aiming/AimController.hpp>
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <limits>
namespace nolimit::aiming {
namespace {
bool valid(const AimSettings& s) {
    return std::isfinite(s.skill_level) && s.skill_level >= 0 && s.skill_level <= 1 &&
           std::isfinite(s.mouse_sensitivity) && s.mouse_sensitivity >= 0 &&
           s.mouse_sensitivity <= 2 && std::isfinite(s.smoothing) && s.smoothing >= 0 &&
           s.smoothing <= 100 && std::isfinite(s.reaction_time_ms) && s.reaction_time_ms >= 0 &&
           s.reaction_time_ms <= 2000 && std::isfinite(s.prediction_ticks) &&
           s.prediction_ticks >= 0 && s.prediction_ticks <= 20 && s.flick_speed >= 0 &&
           s.flick_speed <= 100 && s.tremor_strength >= 0 && s.tremor_strength <= 100 &&
           s.mouse_jitter >= 0 && s.mouse_jitter <= 20 && s.sticky_grace >= 0 &&
           s.sticky_grace <= 300 && s.sticky_threshold >= 0 && s.sticky_threshold <= 100 &&
           s.aim_tolerance >= 0 && s.aim_tolerance <= 100 &&
           s.aim_tolerance_head >= 0 && s.aim_tolerance_head <= 100 &&
           s.snap_strength >= 0 && s.snap_strength <= 100 &&
           s.snap_smoothing >= 0 && s.snap_smoothing <= 100 &&
           std::isfinite(s.camera_gain) && s.camera_gain >= .1 && s.camera_gain <= 8;
}
double capture_ms(const DetectionBatch& batch, double fallback) {
    return batch.captured == Clock::time_point{} ? fallback
                                                 : milliseconds(batch.captured.time_since_epoch());
}
bool profile_changed(const AimSettings& a, const AimSettings& b) {
    return a.mouse_sensitivity != b.mouse_sensitivity || a.smoothing != b.smoothing ||
           a.flick_speed != b.flick_speed || a.tremor_strength != b.tremor_strength ||
           a.skill_level != b.skill_level || a.mouse_jitter != b.mouse_jitter;
}
} // namespace
AimController::AimController(std::uint64_t seed)
    : movement_(seed), rng_(seed ? seed : std::random_device{}()) {}
void AimController::reset() noexcept {
    movement_.reset();
    output_.reset();
    snap_.reset();
    target_ = {};
    active_ = button_down_ = has_time_ = has_sample_ = false;
    tracking_contact_ = false;
    locked_ = false;
    last_tracking_contact_ms_ = -1e9;
    stable_point_valid_ = false;
    box_fx_.reset();
    box_fy_.reset();
    box_min_x_ = box_min_y_ = box_max_x_ = box_max_y_ = 0;
    box_w_ = box_h_ = 0;
    applied_px_x_ = applied_px_y_ = 0;
    applied_read_ = applied_count_ = 0;
    wvx_ = wvy_ = 0;
    wv_valid_ = false;
    last_error_distance_ = -1;
    phase_ = Phase::idle;
    pending_class_ = -1;
    vx_ = vy_ = 0;
    last_delta_px_x_ = last_delta_px_y_ = 0;
    sample_sequence_ = 0;
    width_ = height_ = 0;
    aim_x_ = aim_y_ = -1;
    last_gain_ = 2.0;
}
MovementProfile AimController::movement_profile(const AimSettings& s) {
    if (!valid(s))
        throw std::invalid_argument("Invalid Aim settings");
    MovementProfile p;
    p.skill = s.skill_level;
    p.reaction_time_ms = 0;
    const double gain = std::clamp<double>(s.mouse_sensitivity, .05, 2),
                 flick = s.flick_speed / 100.0;
    // Acquisition profile; continuous FOV feedback is handled by SnapMotion.
    p.fitts_a = .02 * (1 - flick * .7) / gain;
    p.fitts_b = .02 * (1 - flick * .8) / gain;
    // Flick controls the trajectory's own speed limit; gain never scales an emitted delta.
    p.max_speed_px_per_ms = 10.0 * (.25 + .75 * s.skill_level) * (.5 + .5 * flick);
    p.noise_k = .025 * (1 - s.skill_level * .8);
    p.tremor_freq_hz = 9 + s.skill_level * 3;
    p.tremor_amp_px = .3 * (1 - s.skill_level * .9);
    p.tremor_strength = s.tremor_strength / 100.0;
    p.overshoot_prob = .25 * (1 - s.skill_level * .8);
    p.overshoot_amount = .08 * (1 - s.skill_level * .6);
    p.correction_interval_ms = std::clamp((100 - s.skill_level * 50) / gain, 30.0, 2000.0);
    p.jitter_amp_px = s.mouse_jitter;
    if (s.detection_area == 1) {
        // Dedicated snap profile: no decorative overshoot, noise or tremor. The
        // speed limit is high enough that acquisition is bounded by the snap
        // controller, not by the humanized trajectory.
        p.max_speed_px_per_ms = 140.0 * (.25 + .75 * s.skill_level) * (.5 + .5 * flick);
        p.overshoot_prob = p.overshoot_amount = 0;
        p.noise_k = p.jitter_amp_px = p.tremor_strength = 0;
        p.curved_path = false;
    }
    return p;
}
bool AimController::same_target(const TargetSelection& candidate, double now) const noexcept {
    if (!target_.found || !candidate.found)
        return false;
    const auto& a = target_.detection.bounds;
    const auto& b = candidate.detection.bounds;
    const double area =
        std::max(0.F, std::min(a.x + a.width, b.x + b.width) - std::max(a.x, b.x)) *
        std::max(0.F, std::min(a.y + a.height, b.y + b.height) - std::max(a.y, b.y));
    const double minimum = std::min(a.width * a.height, b.width * b.height);
    // Head/body fallback can belong to the same visible person; no identity is inferred.
    if (minimum > 0 && area / minimum > .7)
        return true;
    if (target_.detection.class_id != candidate.detection.class_id)
        return false;
    // Fast targets must remain associated while waiting for the next image:
    // predict with the measured velocity over the actual observation age.
    const double age = has_sample_ ? std::clamp(now - sample_ms_, 0.0, 250.0) / 1000 : 0;
    // Association must predict with the target's world velocity (own camera
    // motion removed); the screen velocity contains our own chase and would
    // misplace the estimate whenever the camera moves fast.
    const double x = has_sample_ ? sample_x_ + wvx_ * age : target_.x;
    const double y = has_sample_ ? sample_y_ + wvy_ * age : target_.y;
    return std::hypot(candidate.x - x, candidate.y - y) <= std::max(24.0, .5 * (a.width + b.width));
}
AimCommand AimController::step(const DetectionBatch& batch, const AimSettings& s, double mx,
                               double my, int width, int height, int head, double now) {
    AimCommand command;
    const auto stop = [&] {
        const bool release = button_down_;
        reset();
        AimCommand result;
        result.release = release;
        return result;
    };
    if (!valid(s) || !s.enabled || s.mouse_sensitivity == 0 || s.detection_area < 0 ||
        s.detection_area > 2 || !std::isfinite(now) || !std::isfinite(mx) || !std::isfinite(my) ||
        mx < 0 || my < 0 || mx >= width || my >= height || s.fov_radius <= 0)
        return stop();
    if (has_time_ && now <= time_ms_) {
        command.active = active_;
        return command;
    }
    if (has_time_ && (now - time_ms_ > 250 || width != width_ || height != height_)) {
        command.release = button_down_;
        reset();
    }
    const double previous_time = has_time_ ? time_ms_ : now;
    const double dt = has_time_ ? now - time_ms_ : 1000.0 / 240;
    time_ms_ = now;
    has_time_ = true;
    width_ = width;
    height_ = height;
    last_gain_ = std::clamp<double>(s.camera_gain, .1, 8.0);
    auto chosen = select_detection(batch, s, mx, my, width, height, head);
    // Keep the current visible head instead of selecting another overlapping box
    // merely because its center became a fraction closer to the reticle.
    if (s.detection_area == 1 && s.target_head && head >= 0 && target_.found &&
        target_.detection.class_id == head) {
        double best = std::numeric_limits<double>::infinity();
        for (std::size_t i = 0; i < std::min(batch.count, batch.detections.size()); ++i) {
            const auto point = eligible_point(batch.detections[i], s, width, height);
            if (!point.found || point.detection.class_id != head || !same_target(point, now))
                continue;
            const double distance = std::hypot(point.x - target_.x, point.y - target_.y);
            if (distance < best) {
                best = distance;
                chosen = point;
            }
        }
    }
    if (s.sticky_aim && s.sticky_threshold > 0 && target_.found &&
        !(s.target_head && head >= 0 && chosen.found && chosen.detection.class_id == head &&
          target_.detection.class_id != head)) {
        const double age = has_sample_ ? std::clamp(now - sample_ms_, 0.0, 100.0) / 1000 : 0;
        const double px = has_sample_ ? sample_x_ + wvx_ * age : target_.x,
                     py = has_sample_ ? sample_y_ + wvy_ * age : target_.y;
        double best = s.sticky_threshold;
        for (std::size_t i = 0; i < std::min(batch.count, batch.detections.size()); ++i) {
            const auto point = eligible_point(batch.detections[i], s, width, height);
            if (!point.found || point.detection.class_id != target_.detection.class_id)
                continue;
            const double distance = std::hypot(point.x - px, point.y - py);
            if (distance <= best) {
                best = distance;
                chosen = point;
            }
        }
    }
    // Head priority is absolute while a valid head is visible. Never delay a
    // promotion to head or let an overlapping body replace a visible head.
    const bool head_selected =
        s.target_head && head >= 0 && chosen.found && chosen.detection.class_id == head;
    const bool head_missing_fallback = s.target_head && head >= 0 && chosen.found &&
                                       chosen.detection.class_id != head && target_.found &&
                                       target_.detection.class_id == head;
    if (s.detection_area == 1 && !head_selected && !head_missing_fallback && chosen.found &&
        target_.found && chosen.detection.class_id != target_.detection.class_id &&
        same_target(chosen, now)) {
        TargetSelection previous;
        double nearest = std::numeric_limits<double>::infinity();
        for (std::size_t i = 0; i < std::min(batch.count, batch.detections.size()); ++i) {
            const auto point = eligible_point(batch.detections[i], s, width, height);
            if (!point.found || point.detection.class_id != target_.detection.class_id ||
                !same_target(point, now))
                continue;
            const double distance = std::hypot(point.x - target_.x, point.y - target_.y);
            if (distance < nearest) {
                nearest = distance;
                previous = point;
            }
        }
        if (previous.found) {
            // A visible locked head wins indefinitely, not just for a timeout.
            chosen = previous;
            pending_class_ = -1;
        } else {
            if (pending_class_ != chosen.detection.class_id) {
                pending_class_ = chosen.detection.class_id;
                pending_class_since_ms_ = now;
            }
            const double fallback_delay =
                s.target_head && target_.detection.class_id == head ? 120 : 80;
            if (now - pending_class_since_ms_ < fallback_delay) {
                // Missing head: pause instead of dragging down to the body and back.
                discard_motion();
                command.release = command.release || button_down_;
                button_down_ = false;
                command.active = false;
                active_ = false;
                return command;
            }
        }
    } else
        pending_class_ = -1;
    bool retained = false;
    if (!chosen.found && s.sticky_aim && target_.found && now - last_seen_ms_ < s.sticky_grace) {
        // Revalidate the cached detection under the current FOV/offsets every tick.
        chosen = eligible_point(target_.detection, s, width, height);
        retained = chosen.found;
    }
    if (!chosen.found) {
        const bool release = command.release || button_down_;
        reset();
        command = {};
        command.release = release;
        return command;
    }
    const bool changed = !same_target(chosen, now);
    const bool class_changed =
        target_.found && chosen.detection.class_id != target_.detection.class_id;
    if (changed) {
        // A target that was being tracked moments ago resumes immediately:
        // reacquisition is not a fresh acquisition and gets no reaction delay.
        const bool reacquired_recently =
            last_tracking_contact_ms_ >= 0 && now - last_tracking_contact_ms_ <= 250;
        tracking_contact_ = false;
        locked_ = false;
        command.release = command.release || button_down_;
        button_down_ = false;
        discard_motion();
        has_sample_ = false;
        vx_ = vy_ = 0;
        wvx_ = wvy_ = 0;
        wv_valid_ = false;
        applied_read_ = applied_count_ = 0;
        reaction_until_ms_ =
            now + (reacquired_recently ? 0.F : std::min(s.reaction_time_ms, 60.0F));
        next_shot_ms_ = now + 50 + (1 - s.skill_level) * 150;
    } else if (profile_changed(s, previous_settings_)) {
        // Keep FOV snap velocity when tuning the response of the same target.
        movement_.reset();
        output_.reset();
    }
    if (class_changed && !changed) {
        // Never carry the previous hitbox's velocity or smoothing into the new one.
        discard_motion();
        has_sample_ = false;
        vx_ = vy_ = 0;
    }
    previous_settings_ = s;
    target_ = chosen;
    active_ = true;
    command.active = true;
    aim_x_ = chosen.x;
    aim_y_ = chosen.y;
    if (!retained)
        last_seen_ms_ = now;
    double observed_x = chosen.x, observed_y = chosen.y;
    // Apply the head-specific point before measuring velocity, so head tracking
    // and body tracking use the same coordinate history without artificial jumps.
    const bool is_head_target = head >= 0 && chosen.detection.class_id == head;
    if (is_head_target) {
        const auto& b = chosen.detection.bounds;
        const float fx = s.x_offset_pct_enabled ? s.x_offset_pct / 100.F : .5F;
        const float fy = s.y_offset_pct_enabled ? s.y_offset_pct / 100.F
                         : s.head_aim_boundary == 0 ? .1F
                         : s.head_aim_boundary == 2 ? .9F
                                                    : .5F;
        observed_x = b.x + b.width * fx + s.x_offset;
        observed_y = b.y + b.height * fy + s.y_offset;
    }
    // Tolerances are a short time filter on the bounding box, not a positional
    // dead zone. A dead zone around the aim point leaves the reticle behind on
    // a moving target; a speed-adaptive (1 Euro) filter removes detector
    // jitter on a still target without adding perceptible lag on a fast one.
    const double point_tolerance =
        std::max(.5, static_cast<double>(is_head_target ? s.aim_tolerance_head
                                                        : s.aim_tolerance));
    if (s.detection_area == 1) {
        const auto& b = chosen.detection.bounds;
        const double raw_cx = b.x + b.width * .5, raw_cy = b.y + b.height * .5;
        if (!stable_point_valid_ || changed || class_changed) {
            box_fx_.reset();
            box_fy_.reset();
            box_w_ = b.width;
            box_h_ = b.height;
        }
        // aim_tolerance maps to the low-speed cutoff: 0 disables filtering,
        // higher values smooth stationary jitter harder. beta makes the filter
        // open up as soon as the measured box speed rises, so a real fast move
        // is never swallowed by the tolerance.
        double fcx = raw_cx, fcy = raw_cy;
        if (point_tolerance > .5) {
            const double min_cutoff =
                1000.0 / (2 * 3.14159265358979323846 *
                          (1.0 + std::clamp(point_tolerance, 0.0, 50.0) * .35));
            box_fx_.set_parameters(min_cutoff, .05, 1.0);
            box_fy_.set_parameters(min_cutoff, .05, 1.0);
            const double dt_s = std::clamp(dt, .000001, 50.0) / 1000;
            fcx = box_fx_.filter(raw_cx, dt_s);
            fcy = box_fy_.filter(raw_cy, dt_s);
        } else {
            // Zero tolerance: filtering is disabled exactly, no residual lag.
            box_fx_.reset();
            box_fy_.reset();
        }
        const double size_alpha = -std::expm1(-std::clamp(dt, .000001, 50.0) / 30.0);
        box_w_ += (b.width - box_w_) * size_alpha;
        box_h_ += (b.height - box_h_) * size_alpha;
        box_min_x_ = fcx - box_w_ * .5;
        box_max_x_ = fcx + box_w_ * .5;
        box_min_y_ = fcy - box_h_ * .5;
        box_max_y_ = fcy + box_h_ * .5;
        // The fractional aim point rides the filtered center, so offsets do
        // not reintroduce raw detector jitter.
        observed_x = fcx + (observed_x - raw_cx);
        observed_y = fcy + (observed_y - raw_cy);
    }
    stable_point_valid_ = s.detection_area == 1;
    const double sample_time = capture_ms(batch, now);
    const bool fresh =
        !retained && (!has_sample_ || class_changed || batch.sequence != sample_sequence_ ||
                      (batch.sequence == 0 &&
                       std::hypot(observed_x - sample_x_, observed_y - sample_y_) > 1e-5));
    if (fresh) {
        const double elapsed = sample_time - sample_ms_;
        // A capture only observes commands submitted before it was taken:
        // sum the applied ledger over the exact interval between the two
        // capture timestamps, consume those entries, keep the rest.
        applied_px_x_ = applied_px_y_ = 0;
        while (applied_count_ && applied_log_[applied_read_].time < sample_time) {
            applied_px_x_ += applied_log_[applied_read_].px_x;
            applied_px_y_ += applied_log_[applied_read_].px_y;
            applied_read_ = (applied_read_ + 1) % applied_log_.size();
            --applied_count_;
        }
        if (has_sample_ && !changed && !class_changed && elapsed > 0 && elapsed <= 250) {
            vx_ = (observed_x - sample_x_) * 1000 / elapsed;
            vy_ = (observed_y - sample_y_) * 1000 / elapsed;
            if (s.detection_area == 1) {
                // Screen velocity contains the shift caused by our own camera
                // commands (the camera moving right slides the box left).
                // Add the applied displacement back exactly once to obtain the
                // target's world velocity; never compensate the same motion
                // twice.
                const double inst_wx = vx_ + applied_px_x_ * 1000 / elapsed;
                const double inst_wy = vy_ + applied_px_y_ * 1000 / elapsed;
                if (!wv_valid_) {
                    // First interval: adopt the estimate immediately instead
                    // of blending up from zero, so a fast target is matched
                    // from the first pair of captures.
                    wvx_ = inst_wx;
                    wvy_ = inst_wy;
                    wv_valid_ = true;
                } else {
                    const double blend = -std::expm1(-elapsed / 80.0);
                    wvx_ += (inst_wx - wvx_) * blend;
                    wvy_ += (inst_wy - wvy_) * blend;
                }
                const double speed = std::hypot(wvx_, wvy_);
                if (speed > 2400) {
                    wvx_ *= 2400 / speed;
                    wvy_ *= 2400 / speed;
                }
            }
        } else {
            vx_ = vy_ = 0;
            wvx_ = wvy_ = 0;
            wv_valid_ = false;
        }
        applied_px_x_ = applied_px_y_ = 0;
        sample_x_ = observed_x;
        sample_y_ = observed_y;
        sample_ms_ = sample_time;
        sample_sequence_ = batch.sequence;
        has_sample_ = true;
    }
    const double regional_assistance =
        s.detection_area == 1 ? fov_assistance(batch, chosen, head, width * .5, height * .5) : 1.0;
    if (s.detection_area == 1 && !retained) {
        const auto& box = chosen.detection.bounds;
        const double cx = width * .5, cy = height * .5;
        const bool contact =
            cx >= box.x && cy >= box.y && cx <= box.x + box.width && cy <= box.y + box.height;
        if (contact || regional_assistance <= 0) {
            tracking_contact_ = true;
            last_tracking_contact_ms_ = now;
        }
    }
    if (tracking_contact_)
        last_tracking_contact_ms_ = now;
    if (tracking_contact_ && now < reaction_until_ms_)
        reaction_until_ms_ = now;
    if (now < reaction_until_ms_) {
        phase_ = Phase::reacting;
        return command;
    }
    double x = observed_x, y = observed_y;
    // FOV tracking always compensates the observation age: the detection is
    // already stale when it arrives, so aiming at its raw position would lag a
    // moving target by one capture interval. The optional prediction ticks add
    // speculative lead on top; the base latency compensation is not optional.
    const bool predict_here = s.detection_area == 1 ? true : (s.prediction_enabled && !retained);
    if (predict_here && has_sample_ && now - sample_time <= 100) {
        // Legacy ticks are fixed 1/60-second units, never render frames.
        // The horizon covers the observation age plus optional speculative
        // ticks, and stays bounded: an extrapolated lead is only useful while
        // the velocity estimate is reliable, so both the horizon and the lead
        // magnitude are capped.
        const double horizon =
            std::clamp(now - sample_time + s.prediction_ticks * (1000.0 / 60), 0.0, 40.0) / 1000;
        // Latency extrapolation must use the target's world velocity (own
        // camera motion removed). Extrapolating with the screen velocity —
        // which contains our own chase — feeds the correction back into the
        // prediction and produces the classic overshoot/zigzag loop.
        double lead_vx = s.detection_area == 1 ? wvx_ : vx_;
        double lead_vy = s.detection_area == 1 ? wvy_ : vy_;
        const double lead = std::hypot(lead_vx, lead_vy) * horizon;
        if (lead > 32.0) {
            const double k = 32.0 / lead;
            lead_vx *= k;
            lead_vy *= k;
        }
        const double px = x + lead_vx * horizon, py = y + lead_vy * horizon;
        if (px >= 0 && py >= 0 && px < width && py < height &&
            within_fov(std::hypot(px - width * .5, py - height * .5), s)) {
            x = px;
            y = py;
        }
    }
    double dx = x - mx, dy = y - my, distance = std::hypot(dx, dy);
    aim_x_ = x;
    aim_y_ = y;
    motion_dt_ms_ = std::clamp(now - std::max(previous_time, reaction_until_ms_), .000001, 50.0);
    const bool body_fallback =
        s.detection_area == 1 && s.target_head && head >= 0 && chosen.detection.class_id != head;
    const double assistance =
        body_fallback ? regional_assistance : (tracking_contact_ ? 1.0 : regional_assistance);
    if (s.detection_area == 1) {
        // Error to the nearest valid point of the (prediction-shifted)
        // stabilized box — not to the fractional aim point. Q is the clamp of
        // the reticle onto the box; E = Q − R. Inside the box E is exactly
        // zero and no recentring correction may exist.
        const double shift_x = x - observed_x, shift_y = y - observed_y;
        const double qx = std::clamp(mx, box_min_x_ + shift_x, box_max_x_ + shift_x);
        const double qy = std::clamp(my, box_min_y_ + shift_y, box_max_y_ + shift_y);
        dx = qx - mx;
        dy = qy - my;
        distance = std::hypot(dx, dy);
        // Hysteresis: enter "inside" as soon as the reticle reaches the zone,
        // exit only a few pixels past the edge so box jitter at the boundary
        // cannot toggle the behaviour every frame. This band is independent
        // from the detector-noise filter above.
        const double exit_margin = std::max(2.0, last_gain_);
        if (!locked_ && distance <= 0)
            locked_ = true;
        else if (locked_ && distance > exit_margin)
            locked_ = false;
        if (locked_) {
            dx = dy = 0;
            distance = 0;
        }
    } else {
        // Aim tolerance is a real positional dead zone: while the aim point
        // stays inside it the reticle is considered on target and does not
        // move. The minimum is one raw count so integer mouse steps cannot
        // oscillate.
        const double tolerance_px =
            std::max(1.0, static_cast<double>(is_head_target ? s.aim_tolerance_head
                                                            : s.aim_tolerance));
        const double hold_enter = std::max(tolerance_px, last_gain_);
        const double hold_exit = hold_enter + std::max(2.0, hold_enter * 0.2);
        if (!locked_ && distance <= hold_enter)
            locked_ = true;
        else if (locked_ && distance > hold_exit)
            locked_ = false;
        if (locked_) {
            dx = dy = 0;
            distance = 0;
        }
    }
    last_error_distance_ = distance;
    if (assistance <= 0 || distance < .5) {
        if (s.detection_area == 1 && locked_ && assistance > 0) {
            // Inside the zone: sticky velocity matching only. The position
            // term is exactly zero; the camera simply moves with the target's
            // world velocity so the relative reticle offset is preserved. The
            // user keeps full freedom inside the box on top of this.
            const auto px = snap_.update(0, 0, motion_dt_ms_, s.snap_strength / 100.0,
                                         movement_profile(s).max_speed_px_per_ms,
                                         wvx_ / 1000, wvy_ / 1000);
            last_delta_px_x_ = px.first;
            last_delta_px_y_ = px.second;
            const auto emitted =
                output_.sample_snap(px.first / last_gain_, px.second / last_gain_,
                                    std::min(dt, 50.0), s.snap_smoothing);
            command.dx = emitted.first;
            command.dy = emitted.second;
        } else
            discard_motion();
        phase_ = Phase::aligned;
    } else {
        std::pair<double, double> delta;
        if (s.detection_area == 1) {
            // Snap acquisition and tracking in one continuous controller with
            // the two control components kept separate: the feed-forward term
            // matches the target's world velocity (velocity matching) and the
            // proportional term closes the remaining box distance (catch-up).
            // The aim point is already predicted to the current instant for
            // latency; that lead is not velocity matching and the world
            // velocity below is computed with our own camera motion removed,
            // so no effect is counted twice.
            const auto pending = output_.pending();
            const double pending_px = pending.first * last_gain_;
            const double pending_py = pending.second * last_gain_;
            const auto px = snap_.update(dx - pending_px, dy - pending_py, motion_dt_ms_,
                                         s.snap_strength / 100.0,
                                         movement_profile(s).max_speed_px_per_ms, wvx_ / 1000,
                                         wvy_ / 1000);
            last_delta_px_x_ = px.first;
            last_delta_px_y_ = px.second;
            delta = {px.first / last_gain_, px.second / last_gain_};
        } else {
            const double target_width =
                std::max(1.F, std::min(chosen.detection.bounds.width, chosen.detection.bounds.height));
            if (movement_.is_completed())
                movement_.start_movement(dx, dy, movement_profile(s), target_width);
            else {
                const auto queued = output_.outstanding();
                movement_.observe_target(dx - queued.first, dy - queued.second, target_width);
            }
            delta = movement_.update(motion_dt_ms_);
        }
        const auto emitted = s.detection_area == 1
                                 ? output_.sample_snap(delta.first, delta.second,
                                                       std::min(dt, 50.0), s.snap_smoothing)
                                 : output_.sample(delta.first, delta.second, std::min(dt, 50.0),
                                                  s.smoothing);
        command.dx = emitted.first;
        command.dy = emitted.second;
        phase_ = distance < 8 ? Phase::aligned : distance < 30 ? Phase::tracking : Phase::flicking;
    }
    const double observed_error =
        s.detection_area == 1 ? std::hypot(chosen.x - mx, chosen.y - my) : distance;
    update_clicks(command, s, observed_error < 6 && !retained, now);
    return command;
}
void AimController::update_clicks(AimCommand& command, const AimSettings& s, bool on_target,
                                  double now) {
    if (button_down_ && (!s.auto_fire || !on_target || now >= release_at_ms_)) {
        command.release = true;
        button_down_ = false;
    } else if (s.auto_fire && on_target && !button_down_ && now >= next_shot_ms_) {
        command.press = true;
        button_down_ = true;
        ++shots_;
        release_at_ms_ = now + std::uniform_real_distribution<double>(30, 80)(rng_);
        next_shot_ms_ = now + 50 + (1 - s.skill_level) * 150 +
                        std::uniform_real_distribution<double>(-20, 20)(rng_);
    }
}

} // namespace nolimit::aiming
