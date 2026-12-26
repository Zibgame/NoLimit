#include <NoLimit/Aiming/AimController.hpp>
#include <NoLimit/Aiming/Humanization.hpp>
#include "aim_controller.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
namespace nolimit::aiming {
namespace {
std::int64_t ns(double ms) {
    return static_cast<std::int64_t>(std::llround(ms * 1e6));
}
bool valid(const AimSettings& s) {
    return std::isfinite(s.mouse_sensitivity) && s.mouse_sensitivity >= 0 &&
           s.mouse_sensitivity <= 2 && std::isfinite(s.camera_gain) && s.camera_gain >= .1F &&
           s.camera_gain <= 8 && s.detection_area >= 0 && s.detection_area <= 2 &&
           s.fov_radius > 0 && s.flick_speed >= 0 && s.flick_speed <= 100 && s.aim_tolerance >= 0 &&
           s.aim_tolerance <= 100 && s.aim_tolerance_head >= 0 && s.aim_tolerance_head <= 100 &&
           std::isfinite(s.bezier_curvature) && s.bezier_curvature >= 0 &&
           s.bezier_curvature <= .2F && std::isfinite(s.tremor_amplitude_px) &&
           s.tremor_amplitude_px >= 0 && s.tremor_amplitude_px <= 1.5F &&
           std::isfinite(s.tremor_frequency_hz) && s.tremor_frequency_hz >= 1 &&
           s.tremor_frequency_hz <= 20 && s.bezier_duration_ms >= 20 &&
           s.bezier_duration_ms <= 300 && s.motion_smoothing_ms >= 0 &&
           s.motion_smoothing_ms <= 12 && s.transition_ms >= 10 && s.transition_ms <= 120 &&
           s.humanization_ramp_ms >= 0 && s.humanization_ramp_ms <= 120 && s.head_height_pct >= 0 &&
           s.speed_ceiling >= 800 && s.speed_ceiling <= 12800 &&
           s.response_pct >= 25 && s.response_pct <= 250 &&
           s.travel_pct >= 25 && s.travel_pct <= 250 &&
           s.pacing_pct >= 25 && s.pacing_pct <= 300 &&
           s.ramp_exponent >= 25 && s.ramp_exponent <= 300 &&
           s.head_height_pct <= 100 &&
           (!s.y_offset_pct_enabled || (s.y_offset_pct >= 0 && s.y_offset_pct <= 100));
}
aimbuddy::AimSettings translate(const AimSettings& s) {
    aimbuddy::AimSettings out;
    out.zone = s.target_head         ? aimbuddy::AimZone::kHead
               : s.aim_boundary == 1 ? aimbuddy::AimZone::kCenter
                                     : aimbuddy::AimZone::kChest;
    out.strength = s.mouse_sensitivity * .5F;
    out.fovRadiusPx = static_cast<float>(s.fov_radius);
    out.priority = s.detection_area == 2 ? 2 : 0;
    out.setSwitching(s.sticky_aim ? aimbuddy::Switching::kSticky : aimbuddy::Switching::kBalanced);
    out.lockLossSeconds = s.sticky_aim ? std::clamp(s.sticky_grace / 1000.F, .05F, .3F) : .15F;
    out.deadzoneMinPx =
        std::max(2.F, static_cast<float>(s.target_head ? s.aim_tolerance_head : s.aim_tolerance));
    out.maxFingerSpeedPxS = 800.F + (s.speed_ceiling - 800.F) * s.flick_speed / 100.F;
    out.travelScale = s.travel_pct / 100.F;
    out.pacingScale = s.pacing_pct / 100.F;
    out.rampExponent = s.ramp_exponent / 100.F;
    out.responseSpeedScale = (.30F + .70F * s.flick_speed / 100.F) * (s.response_pct / 100.F);
    out.preciseLock = s.precise_lock;
    out.preferReticleTarget = s.prefer_reticle_target && s.detection_area != 2;
    out.keepTargetIdentity = s.sticky_aim;
    out.allowReticleTransfer = s.detection_area == 0;
    out.fastHandoff = s.fast_handoff;
    out.anchorX = out.anchorY = 0;
    out.recordMotion = false;
    out.guardNearLanding = true;
    out.acquisitionRampMs = static_cast<float>(s.humanization_ramp_ms);
    out.acquisitionSpeedScale =
        s.humanization_enabled ? humanization::acquisition_speed_scale : nullptr;
    out.innerBoxWidthFraction = s.inner_box_enabled && !s.precise_lock ? std::clamp(s.inner_box_width_pct, 10, 100) / 100.F : 1.F;
    out.bodyHeightFraction = s.y_offset_pct_enabled ? s.y_offset_pct / 100.F : -1.F;
    out.headHeightFraction = s.head_height_pct / 100.F;
    // Virtual touch coordinates only: TouchDown/Up never become mouse clicks.
    return out;
}
} // namespace
struct AimController::Impl {
    humanization::MotionEffects effects;
    aimbuddy::CameraMotion motion;
    aimbuddy::Tracker tracker;
    std::optional<aimbuddy::AimController> control;
    aimbuddy::AimSettings config;
    std::array<aimbuddy::Detection, max_detections> detections{};
    std::array<aimbuddy::TrackView, aimbuddy::kMaxTracks> views{};
    TargetSelection selected;
    double point_x{-1}, point_y{-1}, residual_x{}, residual_y{}, last_step_ms{-1};
    std::int64_t last_capture{}, missing_since{};
    std::uint64_t sequence{};
    int width{}, height{}, head{-2}, phase{};
    float camera_gain{};
    bool active{}, touching{}, has_frame{}, strafe_input_active{};
    float finger_x{}, finger_y{};
    explicit Impl(std::uint64_t seed) : effects(seed) {
        tracker.setEgoMotion(&motion);
        control.emplace(config, &motion);
    }
    void clear() noexcept {
        effects.reset();
        tracker.reset();
        motion.clear();
        control.emplace(config, &motion);
        selected = {};
        point_x = point_y = -1;
        residual_x = residual_y = 0;
        last_step_ms = -1;
        last_capture = missing_since = 0;
        sequence = 0;
        width = height = 0;
        head = -2;
        phase = 0;
        camera_gain = 0;
        active = touching = has_frame = strafe_input_active = false;
        finger_x = finger_y = 0;
    }
};
AimController::AimController(std::uint64_t seed) : impl_(std::make_unique<Impl>(seed)) {}
AimController::~AimController() = default;
void AimController::reset() noexcept {
    impl_->clear();
}
void AimController::record_applied(int dx, int dy, double sent_ms) {
    if ((dx || dy) && std::isfinite(sent_ms) && sent_ms >= 0 && sent_ms < 9e12)
        impl_->motion.recordFinger(ns(sent_ms), 0, static_cast<float>(dx), static_cast<float>(dy));
}
AimDiagnostics AimController::diagnostics() const {
    const auto response = impl_->motion.response();
    float x = 0, y = 0;
    impl_->motion.unseenFinger(&x, &y);
    return {response.gainX, response.gainY, response.delayS * 1000, impl_->motion.confidence(),
            std::hypot(x, y)};
}
bool AimController::active() const noexcept {
    return impl_->active;
}
int AimController::phase() const noexcept {
    return impl_->phase;
}
const TargetSelection& AimController::target() const noexcept {
    return impl_->selected;
}
std::pair<double, double> AimController::aim_point() const noexcept {
    return {impl_->point_x, impl_->point_y};
}
AimCommand AimController::step(const DetectionBatch& batch, const AimSettings& s, double mx,
                               double my, int width, int height, int head, double now_ms,
                               int strafe_scene_direction, bool diagonal) {
    auto& p = *impl_;
    if (!s.enabled || !valid(s) || s.mouse_sensitivity == 0 || width <= 0 || height <= 0 ||
        !std::isfinite(now_ms) || now_ms < 0 || now_ms > 9e12 || !std::isfinite(mx) ||
        !std::isfinite(my)) {
        reset();
        return {};
    }
    if (p.last_step_ms >= 0 && now_ms <= p.last_step_ms)
        return {};
    if ((p.has_frame && (width != p.width || height != p.height || head != p.head)) ||
        (p.last_step_ms >= 0 && now_ms - p.last_step_ms > 250))
        reset();
    p.width = width;
    p.height = height;
    p.head = head;
    const auto [cx, cy] = movement_reference(s, mx, my, width, height);
    if (cx < 0 || cy < 0 || cx >= width || cy >= height) {
        reset();
        return {};
    }
    const auto now = ns(now_ms);
    const bool acquisition_missing = s.finish_brief_acquisition && !batch.count;
    if (acquisition_missing && !p.missing_since)
        p.missing_since = now;
    else if (!acquisition_missing)
        p.missing_since = 0;
    const bool continue_acquisition = acquisition_missing && p.has_frame && p.touching &&
                                      p.phase == 2 && now - p.missing_since < ns(75);
    if (acquisition_missing && !continue_acquisition && batch.captured == Clock::time_point{}) {
        reset();
        return {};
    }
    const auto captured = continue_acquisition ? p.last_capture : batch.captured == Clock::time_point{}
                              ? now
                              : std::chrono::duration_cast<std::chrono::nanoseconds>(
                                    batch.captured.time_since_epoch())
                                    .count();
    if ((!continue_acquisition && batch.captured == Clock::time_point{} && !batch.count) || captured > now + 1000000) {
        reset();
        return {};
    }
    if(now - captured > 150000000) {
        // Expiration stops output immediately. A short gap must preserve
        // confirmations so a slow detector can acquire across several frames.
        if(now - captured > 250000000)reset();
        else {
            p.selected={};
            p.active=false;
            p.phase=0;
            p.point_x=p.point_y=-1;
            p.residual_x=p.residual_y=0;
        }
        return {};
    }
    p.config = translate(s);
    p.effects.settings = s;
    if(s.precise_lock)p.effects.settings.tremor_enabled=false;
    p.config.motionShapeContext = &p.effects;
    if (s.humanization_enabled || s.bezier_enabled || s.tremor_enabled ||
        s.motion_smoothing_enabled || s.transitions_enabled)
        p.config.beginAcquisition = [](void* context) {
            return static_cast<humanization::MotionEffects*>(context)->begin_acquisition();
        };
    if (s.bezier_enabled || s.tremor_enabled || s.motion_smoothing_enabled ||
        s.transitions_enabled) {
        p.config.motionShapeContext = &p.effects;
        p.config.shapeMotion = [](void* context, float elapsed, float dt, float ex, float ey,
                                  float deadzone, float* x, float* y) {
            static_cast<humanization::MotionEffects*>(context)->apply(elapsed, dt, ex, ey, deadzone,
                                                                      *x, *y);
        };
    } else
        p.effects.reset();
    p.control->setSettings(p.config);
    p.control->setCrosshair(static_cast<float>(cx), static_cast<float>(cy));
    if (p.camera_gain != s.camera_gain) {
        aimbuddy::CameraResponse prior;
        prior.gainX = prior.gainY = s.camera_gain;
        // Learn gain/delay only from quality-checked scene measurements.
        if (p.camera_gain > 0)
            p.motion.setPrior(prior, false);
        p.motion.setPrior(prior, true);
        p.camera_gain = s.camera_gain;
    }
    const bool strafe_input = s.strafe_compensation && s.strafe_intensity > 0 &&
                              strafe_scene_direction != 0;
    if (strafe_input || p.strafe_input_active) {
        const int direction = s.strafe_inverted ? -strafe_scene_direction : strafe_scene_direction;
        p.motion.setStrafeInput(strafe_input ? direction : 0, diagonal,
                                strafe_input ? s.strafe_intensity : 0.F, now);
    }
    p.strafe_input_active = strafe_input;
    aimbuddy::ModelProfile profile;
    if (!continue_acquisition && (!p.has_frame || captured != p.last_capture || batch.sequence != p.sequence)) {
        if (p.has_frame && captured < p.last_capture)
            return {};
        int count = 0;
        for (std::size_t i = 0; i < std::min(batch.count, batch.detections.size()); ++i) {
            const auto& d = batch.detections[i];
            const auto& b = d.bounds;
            if (d.class_id < 0 || d.class_id >= aimbuddy::kMaxModelClasses ||
                !std::isfinite(d.confidence) || d.confidence < 0 || d.confidence > 1 ||
                !std::isfinite(b.x) || !std::isfinite(b.y) || !std::isfinite(b.width) ||
                !std::isfinite(b.height) || b.width <= 0 || b.height <= 0)
                continue;
            p.detections[count++] = {
                b.x, b.y, b.width, b.height, d.confidence, d.class_id, aimbuddy::kClipNone};
        }
        if (count > aimbuddy::kMaxDetections)
            std::partial_sort(p.detections.begin(), p.detections.begin() + aimbuddy::kMaxDetections,
                              p.detections.begin() + count,
                              [](const auto& a, const auto& b) { return a.score > b.score; });
        count = std::min(count, aimbuddy::kMaxDetections);
        const auto from = p.has_frame ? p.last_capture : captured - 1;
        const auto measured_from = std::chrono::duration_cast<std::chrono::nanoseconds>(
                                       batch.motion_from.time_since_epoch())
                                       .count();
        if (batch.motion_from != Clock::time_point{} && batch.motion_to == batch.captured &&
            measured_from >= from && measured_from < captured) {
            // A dropped result leaves an unmeasured gap, not an invented measured shift.
            if (measured_from > from)
                p.motion.addMeasurement(from, measured_from, 0, 0, 0);
            p.motion.addMeasurement(measured_from, captured, batch.scene_dx, batch.scene_dy,
                                    batch.scene_quality);
        } else
            p.motion.addMeasurement(from, captured, 0, 0, 0);
        p.tracker.update(p.detections.data(), count, captured, nullptr, now);
        if(batch.sequence!=p.sequence || !p.has_frame)
            p.control->noteObservation(captured);
        p.last_capture = captured;
        p.sequence = batch.sequence;
        p.has_frame = true;
    }
    // Preserve detector class IDs. The CV decoder already removes ignored classes.
    const int view_count =
        p.tracker.snapshot(now, p.views.data(), static_cast<int>(p.views.size()), true);
    for (int i = 0; i < view_count; ++i) {
        const int id = p.views[i].classId;
        if (id >= 0 && id < aimbuddy::kMaxModelClasses)
            profile.roles[id] =
                id == head ? aimbuddy::ClassRole::kHead : aimbuddy::ClassRole::kBody;
    }
    // The original controller clamps its integration to >=2 ms. Do not double
    // its speed on renderers faster than 500 Hz.
    if (p.last_step_ms >= 0 && now_ms - p.last_step_ms < 2)
        return {};
    p.last_step_ms = now_ms;
    const auto out = p.control->step(now, p.tracker, profile, {});
    p.selected = {};
    p.active = false;
    p.phase = 0;
    p.point_x = p.point_y = -1;
    const auto& info = p.control->telemetry();
    for (int i = 0; i < view_count; ++i)
        if (p.views[i].id == info.targetId) {
            const auto& v = p.views[i];
            const auto* h = aimbuddy::findHeadFor(v, p.views.data(), view_count, profile);
            const auto point = aimbuddy::chooseAimPoint(
                v, h, p.config.zone, p.config.bodyHeightFraction, p.config.headHeightFraction);
            // NoLimit's visual circle is a strict boundary (upstream allows lock slack).
            if (std::hypot(point.x - cx, point.y - cy) > s.fov_radius) {
                reset();
                return {};
            }
            p.selected = {
                {{v.centerX - v.width * .5F, v.centerY - v.height * .5F, v.width, v.height},
                 v.score,
                 v.classId},
                point.x,
                point.y,
                true,
                v.id};
            p.point_x = point.x;
            p.point_y = point.y;
            p.active = true;
            p.phase = std::hypot(info.errorX, info.errorY) <= info.deadzone ? 5 : 2;
            break;
        }
    AimCommand command;
    command.active = p.active;
    switch (out.action) {
    case aimbuddy::AimAction::kTouchDown:
        p.touching = true;
        p.finger_x = out.x;
        p.finger_y = out.y;
        break;
    case aimbuddy::AimAction::kTouchMove:
        if (p.touching && p.active) {
            p.residual_x += out.x - p.finger_x;
            p.residual_y += out.y - p.finger_y;
            command.dx = static_cast<int>(std::round(p.residual_x));
            command.dy = static_cast<int>(std::round(p.residual_y));
            p.residual_x -= command.dx;
            p.residual_y -= command.dy;
        }
        p.finger_x = out.x;
        p.finger_y = out.y;
        break;
    case aimbuddy::AimAction::kTouchUp:
        p.touching = false;
        p.residual_x = p.residual_y = 0;
        break;
    case aimbuddy::AimAction::kNone:
        break;
    }
    return command;
}
} // namespace nolimit::aiming
