#include <NoLimit/App/SceneMotion.hpp>
#include <NoLimit/Aiming/AimController.hpp>
#include <gtest/gtest.h>
#include <cmath>
#include <deque>
#include <limits>
using namespace nolimit;
using namespace nolimit::aiming;
namespace {
AimSettings config() {
    AimSettings s;
    s.enabled = true;
    s.aim_boundary = 1;
    s.mouse_sensitivity = 1.2F;
    s.camera_gain = 2;
    s.fov_radius = 200;
    return s;
}
DetectionBatch image(float x, float y, std::uint64_t seq, double ms, bool with_head = false) {
    DetectionBatch b;
    b.count = with_head ? 2 : 1;
    b.sequence = seq;
    b.captured = Clock::time_point(
        std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double, std::milli>(ms)));
    b.detections[0] = {{x - 20, y - 40, 40, 80}, .95F, 0};
    if (with_head)
        b.detections[1] = {{x - 7, y - 35, 14, 14}, .95F, 1};
    return b;
}
AimCommand tick(AimController& c, const DetectionBatch& b, const AimSettings& s, double now,
                int head = -1) {
    const auto out = c.step(b, s, 500, 500, 1000, 1000, head, now);
    if (out.dx || out.dy)
        c.record_applied(out.dx, out.dy, now);
    return out;
}
} // namespace
TEST(AimBuddyAdapter, DisabledAndInvalidInputProduceNoMotion) {
    AimController c;
    auto s = config();
    s.enabled = false;
    auto out = tick(c, image(560, 500, 1, 1000), s, 1000);
    EXPECT_EQ(out.dx, 0);
    EXPECT_FALSE(out.active);
    s.enabled = true;
    s.camera_gain = std::numeric_limits<float>::quiet_NaN();
    out = tick(c, image(560, 500, 1, 1000), s, 1000);
    EXPECT_EQ(out.dx, 0);
    EXPECT_FALSE(out.active);
}
TEST(AimBuddyAdapter, OriginalHeadBodyAssociationUsesMeasuredHead) {
    AimController c;
    auto s = config();
    s.target_head = true;
    for (int i = 0; i < 8; ++i)
        (void)tick(c, image(530, 500, i + 1, 1000 + i * 30), s, 1000 + i * 30, 1);
    ASSERT_TRUE(c.target().found);
    EXPECT_EQ(c.target().detection.class_id, 0);
    EXPECT_NEAR(c.aim_point().first, 530, 15);
    EXPECT_LT(c.aim_point().second, 485);
    EXPECT_GE(c.target().track_id, 0);
}
TEST(AimBuddyAdapter, OutsideFovNeverGeneratesMotion) {
    AimController c;
    auto s = config();
    s.fov_radius = 30;
    for (int i = 0; i < 20; ++i) {
        auto out = tick(c, image(700, 500, i + 1, 1000 + i * 20), s, 1000 + i * 20);
        EXPECT_EQ(out.dx, 0);
        EXPECT_EQ(out.dy, 0);
        EXPECT_FALSE(out.active);
    }
}
TEST(AimBuddyAdapter, RepeatedImageDoesNotCreateNewIdentityAndStaleInputStops) {
    AimController c;
    auto s = config();
    DetectionBatch b;
    for (int i = 0; i < 5; ++i) {
        b = image(530, 500, i + 1, 1000 + i * 25);
        (void)tick(c, b, s, 1000 + i * 25);
    }
    ASSERT_TRUE(c.target().found);
    const auto id = c.target().track_id;
    for (int i = 1; i < 12; ++i) {
        (void)tick(c, b, s, 1100 + i * 4);
        EXPECT_EQ(c.target().track_id, id);
    }
    const auto out = tick(c, b, s, 1400);
    EXPECT_EQ(out.dx, 0);
    EXPECT_FALSE(out.active);
}
TEST(AimBuddyAdapter, VirtualTouchNeverProducesAnchorJump) {
    AimController c;
    auto s = config();
    int total = 0;
    for (int i = 0; i < 15; ++i) {
        const auto out = tick(c, image(560, 500, i + 1, 1000 + i * 16), s, 1000 + i * 16);
        EXPECT_LE(std::hypot(out.dx, out.dy), 60);
        total += out.dx;
    }
    EXPECT_GT(total, 0);
}
TEST(AimBuddyAdapter, DelayedCameraLoopConvergesOnBothSides) {
    for (double direction : {-1., 1.}) {
        SCOPED_TRACE(direction);
        AimController c;
        auto s = config();
        struct Move {
            double due;
            int dx;
        };
        std::deque<Move> moves;
        std::deque<DetectionBatch> frames;
        DetectionBatch observed;
        double x = 500 + direction * 70, last_capture = -1000;
        int maximum = 0;
        for (int i = 0; i < 960; ++i) {
            const double now = 1000 + i * 1000. / 240;
            while (!moves.empty() && moves.front().due <= now) {
                x -= 2 * moves.front().dx;
                moves.pop_front();
            }
            if (now - last_capture >= 1000. / 30 - 1e-6) {
                frames.push_back(image(static_cast<float>(x), 500, i + 1, now));
                last_capture = now;
            }
            while (!frames.empty() &&
                   milliseconds(frames.front().captured.time_since_epoch()) <= now - 25) {
                observed = frames.front();
                frames.pop_front();
            }
            const auto out = tick(c, observed, s, now);
            maximum = std::max(maximum, std::abs(out.dx));
            if (out.dx)
                moves.push_back({now + 50, out.dx});
        }
        EXPECT_LE(std::abs(x - 500), 8);
        EXPECT_LE(maximum, 40);
    }
}

TEST(AimBuddyAdapter, UnsentMovesAreNotRecordedAndRealPacketsAreAcknowledged) {
    AimController c;
    auto s = config();
    bool moving = false;
    for (int i = 0; i < 20; ++i) {
        const double now = 1000 + i * 16;
        const auto b = image(560, 500, i + 1, now);
        const auto out = c.step(b, s, 500, 500, 1000, 1000, -1, now);
        EXPECT_EQ(c.diagnostics().pending_counts, 0);
        if (out.dx || out.dy) {
            c.record_applied(out.dx, out.dy, now);
            EXPECT_GT(c.diagnostics().pending_counts, 0);
            moving = true;
            break;
        }
    }
    EXPECT_TRUE(moving);
}
TEST(SceneMotion, MeasuresTranslatedBackgroundAndResetsAcrossGeometryChanges) {
    app::SceneMotion scene;
    Frame f;
    f.width = f.height = 128;
    f.bgra.resize(128 * 128 * 4);
    std::array<unsigned char, 128 * 128> texture{};
    unsigned seed = 42;
    for (auto& value : texture) {
        seed = seed * 1664525u + 1013904223u;
        value = seed >> 24;
    }
    const auto make = [&](int shift, double ms) {
        f.captured = Clock::time_point(std::chrono::duration_cast<Clock::duration>(
            std::chrono::duration<double, std::milli>(ms)));
        for (int y = 0; y < 128; ++y)
            for (int x = 0; x < 128; ++x) {
                auto* pixel = f.bgra.data() + (y * 128 + x) * 4;
                pixel[0] = pixel[1] = pixel[2] = texture[y * 128 + (x - shift + 128) % 128];
                pixel[3] = 255;
            }
    };
    DetectionBatch first;
    make(0, 1000);
    scene.measure(f, first);
    EXPECT_EQ(first.scene_quality, 0);
    DetectionBatch second;
    make(6, 1033);
    scene.measure(f, second);
    EXPECT_NEAR(second.scene_dx, 6, 1);
    EXPECT_NEAR(second.scene_dy, 0, 1);
    EXPECT_GT(second.scene_quality, .35);
    EXPECT_EQ(second.motion_from, first.motion_to);
    EXPECT_EQ(second.motion_to, f.captured);
    f.width = f.height = 64;
    f.bgra.resize(64 * 64 * 4);
    f.captured += std::chrono::milliseconds(33);
    DetectionBatch resized;
    scene.measure(f, resized);
    EXPECT_EQ(resized.scene_quality, 0);
    EXPECT_EQ(resized.motion_from, Clock::time_point{});
}

TEST(AimBuddyAdapter, CustomBodyHeightCoversFullBoxAndOverridesPreset) {
    for (int pct : {0, 8, 25, 50, 100}) {
        AimController c;
        auto s = config();
        s.y_offset_pct_enabled = true;
        s.y_offset_pct = pct;
        for (int i = 0; i < 3; ++i)
            (void)tick(c, image(530, 500, i + 1, 1000 + i * 30), s, 1000 + i * 30);
        ASSERT_TRUE(c.target().found);
        EXPECT_NEAR(c.aim_point().second, 460 + 80 * pct / 100., .01);
    }
}
TEST(AimBuddyAdapter, MeasuredHeadHeightIsIndependentOfBodyHeight) {
    for (int pct : {0, 50, 100}) {
        AimController c;
        auto s = config();
        s.target_head = true;
        s.y_offset_pct_enabled = true;
        s.y_offset_pct = 90;
        s.head_height_pct = pct;
        for (int i = 0; i < 3; ++i)
            (void)tick(c, image(530, 500, i + 1, 1000 + i * 30, true), s, 1000 + i * 30, 1);
        ASSERT_TRUE(c.target().found);
        EXPECT_NEAR(c.aim_point().second, 465 + 14 * pct / 100., .01);
    }
}
TEST(AimBuddyAdapter, CustomHeightRejectsOutOfRangeValues) {
    AimController c;
    auto s = config();
    s.y_offset_pct_enabled = true;
    s.y_offset_pct = 101;
    auto out = tick(c, image(530, 500, 1, 1000), s, 1000);
    EXPECT_FALSE(out.active);
    EXPECT_EQ(out.dx, 0);
    s.y_offset_pct = 50;
    s.head_height_pct = -1;
    out = tick(c, image(530, 500, 2, 1010), s, 1010);
    EXPECT_FALSE(out.active);
}
