#include <NoLimit/App/SceneMotion.hpp>
#include "global_motion.h"
#include <algorithm>
#include <array>
namespace nolimit::app {
struct SceneMotion::Impl {
    aimbuddy::GlobalMotionEstimator estimator;
    std::array<std::uint8_t, 64 * 64 * 4> rgba{};
    std::array<aimbuddy::MovingBox, 64> movers{};
    Clock::time_point previous{};
    std::uint32_t width{}, height{};
};
SceneMotion::SceneMotion() : impl_(std::make_unique<Impl>()) {}
SceneMotion::~SceneMotion() = default;
void SceneMotion::measure(const Frame& f, DetectionBatch& b) {
    const auto start = Clock::now();
    auto& p = *impl_;
    b.motion_from = {};
    b.motion_to = {};
    b.scene_dx = b.scene_dy = b.scene_quality = 0;
    b.scene_motion_ms = 0;
    if (f.width < 64 || f.height < 64 || f.bgra.size() < std::size_t(f.width) * f.height * 4 ||
        f.captured == Clock::time_point{})
        return;
    if (p.width != f.width || p.height != f.height || f.captured <= p.previous) {
        p.estimator.reset();
        p.previous = {};
        p.width = f.width;
        p.height = f.height;
    }
    const int side = static_cast<int>(std::min(f.width, f.height));
    const int left = (static_cast<int>(f.width) - side) / 2,
              top = (static_cast<int>(f.height) - side) / 2;
    // Same 3x3 block sampling as upstream, converting only its tiny input to RGBA.
    for (int gy = 0; gy < 64; ++gy)
        for (int gx = 0; gx < 64; ++gx) {
            unsigned red = 0, green = 0, blue = 0;
            for (int sy = 0; sy < 3; ++sy)
                for (int sx = 0; sx < 3; ++sx) {
                    int x = left +
                            std::min(side - 1, static_cast<int>((gx + (sx + .5) / 3) * side / 64));
                    int y = top +
                            std::min(side - 1, static_cast<int>((gy + (sy + .5) / 3) * side / 64));
                    const auto* pixel = f.bgra.data() + (std::size_t(y) * f.width + x) * 4;
                    blue += pixel[0];
                    green += pixel[1];
                    red += pixel[2];
                }
            auto* dst = p.rgba.data() + (gy * 64 + gx) * 4;
            dst[0] = red / 9;
            dst[1] = green / 9;
            dst[2] = blue / 9;
            dst[3] = 255;
        }
    const float to_grid = 64.F / side;
    int count = 0;
    for (std::size_t i = 0; i < std::min({b.count, b.detections.size(), p.movers.size()}); ++i) {
        const auto& box = b.detections[i].bounds;
        p.movers[count++] = {(box.x - left) * to_grid, (box.y - top) * to_grid,
                             (box.x + box.width - left) * to_grid,
                             (box.y + box.height - top) * to_grid};
    }
    const auto shift = p.estimator.push(p.rgba.data(), 64, 64 * 4, p.movers.data(), count);
    b.motion_from = p.previous;
    b.motion_to = f.captured;
    b.scene_dx = shift.dx / to_grid;
    b.scene_dy = shift.dy / to_grid;
    b.scene_quality = p.previous == Clock::time_point{} ? 0 : shift.quality;
    p.previous = f.captured;
    b.scene_motion_ms = milliseconds(Clock::now() - start);
}
} // namespace nolimit::app
