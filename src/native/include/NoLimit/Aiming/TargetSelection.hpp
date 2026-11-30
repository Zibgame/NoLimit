#pragma once
#include <NoLimit/Core/Types.hpp>
#include <NoLimit/Aiming/AimSettings.hpp>
#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace nolimit::aiming {
// FOV mode steers the screen-center reticle, independent of the desktop cursor.
// Other selection modes retain desktop-cursor behavior.
[[nodiscard]] inline std::pair<double, double> movement_reference(const AimSettings& settings,
                                                                  double mouse_x, double mouse_y,
                                                                  int width, int height) noexcept {
    if (settings.detection_area == 1)
        return {width * .5, height * .5};
    return {mouse_x, mouse_y};
}

struct TargetSelection {
    Detection detection{};
    float x{-1}, y{-1};
    bool found{};
};
[[nodiscard]] inline TargetSelection eligible_point(const Detection& d, const AimSettings& s,
                                                    int width, int height) noexcept;
// Returns true if a target at distance_px (from center/reference) is within
// the visual FOV circle radius (fov_radius in pixels).
// Uses the same pixel radius as the visible FOV circle on the overlay.
[[nodiscard]] inline bool within_fov(double distance_px, const AimSettings& settings) noexcept {
    return settings.fov_radius > 0 && std::isfinite(distance_px) && distance_px >= 0 &&
           distance_px <= static_cast<double>(settings.fov_radius);
}
[[nodiscard]] inline TargetSelection eligible_point(const Detection& d, const AimSettings& s,
                                                    int width, int height) noexcept {
    const auto& b = d.bounds;
    if (width <= 0 || height <= 0 || s.detection_area < 0 || s.detection_area > 2 ||
        !std::isfinite(d.confidence) || d.confidence < .3F || d.confidence > 1 || b.width <= 0 ||
        b.height <= 0)
        return {};
    const float fx = s.x_offset_pct_enabled ? s.x_offset_pct / 100.F : .5F;
    const float fy = s.y_offset_pct_enabled ? s.y_offset_pct / 100.F
                     : s.aim_boundary == 0  ? .1F
                     : s.aim_boundary == 2  ? .9F
                                            : .5F;
    const float x = b.x + b.width * fx + s.x_offset, y = b.y + b.height * fy + s.y_offset;
    if (!std::isfinite(x) || !std::isfinite(y) || x < 0 || y < 0 || x >= width || y >= height ||
        !within_fov(std::hypot(x - width * .5, y - height * .5), s))
        return {};
    return {d, x, y, true};
}
// Stick to the selected point unconditionally: body/head fallback zones
// must not leave the reticle behind on an edge or inside a body interior.
[[nodiscard]] inline double fov_assistance(const DetectionBatch& batch,
                                           const TargetSelection& target, int head_class, double x,
                                           double y) noexcept {
    (void)batch;
    (void)head_class;
    (void)x;
    (void)y;
    return target.found ? 1.0 : 0.0;
}

// Pure geometry: usable in tests without sending input to the desktop.
// Only considers targets within the FOV cone, then selects via detection_area strategy.
[[nodiscard]] inline TargetSelection select_detection(const DetectionBatch& batch,
                                                      const AimSettings& settings, double mouse_x,
                                                      double mouse_y, int width, int height,
                                                      int head_class = -1) noexcept {
    TargetSelection best;
    if (settings.detection_area < 0 || settings.detection_area > 2 || width <= 0 || height <= 0 ||
        !std::isfinite(mouse_x) || !std::isfinite(mouse_y))
        return best;
    double best_rank = -std::numeric_limits<double>::infinity();
    const double reference_x = settings.detection_area == 1 ? width * .5 : mouse_x;
    const double reference_y = settings.detection_area == 1 ? height * .5 : mouse_y;
    for (std::size_t i = 0; i < batch.count && i < batch.detections.size(); ++i) {
        const auto& d = batch.detections[i];
        const auto point = eligible_point(d, settings, width, height);
        if (!point.found)
            continue;
        const float x = point.x, y = point.y;
        const double rdx = x - reference_x, rdy = y - reference_y;
        const double rank = settings.detection_area == 2 ? d.confidence : -(rdx * rdx + rdy * rdy);
        const bool prefer_head =
            settings.target_head && head_class >= 0 && d.class_id == head_class;
        const bool best_head = best.found && settings.target_head && head_class >= 0 &&
                               best.detection.class_id == head_class;
        if (!best.found || (prefer_head && !best_head) ||
            (prefer_head == best_head && rank > best_rank)) {
            best = {d, x, y, true};
            best_rank = rank;
        }
    }
    return best;
}
} // namespace nolimit::aiming
