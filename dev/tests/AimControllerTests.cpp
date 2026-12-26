#include <NoLimit/App/SceneMotion.hpp>
#include <NoLimit/Aiming/AimController.hpp>
#include <NoLimit/Aiming/Humanization.hpp>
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
    s.humanization_enabled=s.bezier_enabled=s.tremor_enabled=s.motion_smoothing_enabled=s.transitions_enabled=false;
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
TEST(AimBuddyAdapter, ReticlePriorityRetainsOccupiedBoxAndAllowsTransfer) {
    AimController c;
    auto s = config();
    s.detection_area = 0;
    s.sticky_aim = true;
    s.precise_lock = true;
    std::uint64_t sequence = 0;
    const auto sample = [&](double cursor, float rival) {
        const double now = 1000 + 16 * sequence;
        auto b = image(460, 500, ++sequence, now);
        b.detections[0].bounds = {410, 460, 100, 80};
        b.count = 2;
        b.detections[1] = {{rival - 16, 460, 32, 80}, .96F, 0};
        (void)c.step(b, s, cursor, 500, 1000, 1000, -1, now);
    };

    for (int i = 0; i < 8; ++i)
        sample(500, 570);
    ASSERT_TRUE(c.target().found);
    EXPECT_NEAR(c.target().detection.bounds.x, 410, 2);
    const auto first = c.target().track_id;

    for (int i = 0; i < 16; ++i) {
        sample(505, 570 - i * 1.8F);
        ASSERT_TRUE(c.target().found);
        EXPECT_EQ(c.target().track_id, first);
    }

    for (int i = 0; i < 8; ++i)
        sample(543, 543);
    ASSERT_TRUE(c.target().found);
    EXPECT_NE(c.target().track_id, first);
    EXPECT_NEAR(c.target().detection.bounds.x, 527, 2);
}

TEST(AimBuddyAdapter, StickyFovKeepsNearestLockWhenARivalCrossesTheReticle) {
    AimController c;
    auto s=config();
    s.detection_area=1;
    s.sticky_aim=true;
    int frame=0;
    const auto observe=[&](float rival){
        const double now=1000+frame*20;
        auto b=image(430,500,++frame,now);
        b.count=2;
        b.detections[1]={{rival-20,460,40,80},.96F,1};
        return c.step(b,s,500,500,1000,1000,-1,now);
    };
    for(int i=0;i<8;++i)(void)observe(600);
    ASSERT_TRUE(c.target().found);
    ASSERT_EQ(c.target().detection.class_id,0);
    const auto identity=c.target().track_id;
    for(int i=0;i<24;++i)(void)observe(std::max(500.F,600.F-i*10.F));
    ASSERT_TRUE(c.target().found);
    EXPECT_EQ(c.target().track_id,identity);
}

TEST(AimBuddyAdapter, HandsOffDisappearedTargetAfterTwoMissesWithConfirmedAlternative) {
    AimController c;
    auto s=config();
    s.precise_lock=true;
    s.sticky_aim=true;
    s.sticky_grace=300;
    const auto observe=[&](int i,bool original){
        const double now=1000+i*80;
        auto b=image(original?500:650,500,i+1,now);
        if(original) {
            b.count=2;
            b.detections[1]={{630,460,40,80},.95F,0};
        }
        return c.step(b,s,500,500,1000,1000,-1,now+80);
    };
    for(int i=0;i<6;++i)(void)observe(i,true);
    ASSERT_TRUE(c.target().found);
    EXPECT_NEAR(c.target().x,500,2);
    const auto original_id=c.target().track_id;
    const auto missed=observe(6,false);
    EXPECT_FALSE(missed.active);
    EXPECT_EQ(missed.dx,0);
    (void)observe(7,false);
    ASSERT_TRUE(c.target().found);
    EXPECT_NE(c.target().track_id,original_id);
    EXPECT_NEAR(c.target().x,650,2);
}
TEST(AimBuddyAdapter, StickyFovReusesIdentityAfterTwoShortEmptyResults) {
    AimController c;
    auto s=config();
    s.detection_area=1;
    s.sticky_aim=true;
    const auto observe=[&](int i,bool visible){
        const double now=1000+i*25;
        auto b=image(430,500,i+1,now);
        if(!visible)b.count=0;
        return c.step(b,s,500,500,1000,1000,-1,now);
    };
    for(int i=0;i<6;++i)(void)observe(i,true);
    ASSERT_TRUE(c.target().found);
    const auto identity=c.target().track_id;
    for(int i=6;i<8;++i) {
        const auto output=observe(i,false);
        EXPECT_FALSE(output.active);
        EXPECT_EQ(output.dx,0);
    }
    (void)observe(8,true);
    ASSERT_TRUE(c.target().found);
    EXPECT_EQ(c.target().track_id,identity);
}
TEST(AimBuddyAdapter, StickyFovRecoversTargetInFlightBeforeConsideringTheRival) {
    AimController c;
    auto s=config();
    s.detection_area=1;
    s.sticky_aim=true;
    s.sticky_grace=300;
    const auto observe=[&](int i,bool original){
        const double now=1000+i*40;
        auto b=image(original?430:640,500,i+1,now);
        if(original) {
            b.count=2;
            b.detections[1]={{620,460,40,80},.96F,0};
        }
        return c.step(b,s,500,500,1000,1000,-1,now);
    };
    for(int i=0;i<6;++i)(void)observe(i,true);
    ASSERT_TRUE(c.target().found);
    const auto identity=c.target().track_id;
    for(int i=6;i<9;++i) {
        const auto output=observe(i,false);
        EXPECT_FALSE(output.active);
        EXPECT_EQ(output.dx,0);
    }
    (void)observe(9,true);
    ASSERT_TRUE(c.target().found);
    EXPECT_EQ(c.target().track_id,identity);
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
TEST(AimBuddyAdapter, BriefStaleIntervalsDoNotPreventAcquisitionAtCpuCadence) {
    AimController c;
    auto s=config();
    s.precise_lock=true;
    s.finish_brief_acquisition=true;
    int motion=0;
    for(int i=0;i<8;++i) {
        const double captured=1000+i*82;
        const auto observation=image(400,500,i+1,captured);
        for(int age=90;age<172;age+=4) {
            const auto out=c.step(observation,s,500,500,1000,1000,-1,captured+age);
            if(age>150) {
                EXPECT_EQ(out.dx,0);
                EXPECT_EQ(out.dy,0);
                EXPECT_FALSE(out.active);
            } else motion+=out.dx;
        }
    }
    EXPECT_LT(motion,0);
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

TEST(AimBuddyAdapter, OptionalAcquisitionContinuesThroughOneBriefEmptyResult) {
    auto settings=config();
    settings.finish_brief_acquisition=true;
    AimController enabled, disabled;
    auto default_settings=settings;
    default_settings.finish_brief_acquisition=false;
    for(int i=0;i<5;++i) {
        const auto now=1000+i*16;
        const auto target=image(640,500,i+1,now);
        (void)tick(enabled,target,settings,now);
        (void)tick(disabled,target,default_settings,now);
    }
    ASSERT_TRUE(enabled.active());
    ASSERT_TRUE(disabled.active());
    const DetectionBatch missing;
    const auto continued=tick(enabled,missing,settings,1080);
    EXPECT_TRUE(continued.active);
    EXPECT_GT(continued.dx,0);
    EXPECT_FALSE(tick(disabled,missing,default_settings,1080).active);
    EXPECT_FALSE(tick(enabled,missing,settings,1156).active);
    EXPECT_FALSE(tick(enabled,missing,settings,1160).active);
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
TEST(AimBuddyAdapter, HigherAcquisitionSpeedProducesMoreTravelOnTheSameObservations) {
    const auto travel=[](int speed) {
        AimController controller;
        auto s=config();
        s.flick_speed=speed;
        int total=0;
        for(int i=0;i<12;++i) {
            const double now=1000+i*10;
            total+=controller.step(image(620,500,i+1,now),s,500,500,1000,1000,-1,now).dx;
        }
        return total;
    };
    EXPECT_GT(travel(84),travel(6));
}
TEST(AimBuddyAdapter, PreciseLockCorrectsInsideTheConfiguredBodyTolerance) {
    const auto travel=[](bool precise) {
        AimController controller;
        auto s=config();
        s.aim_tolerance=20;
        s.precise_lock=precise;
        int total=0;
        for(int i=0;i<18;++i) {
            const double now=1000+i*10;
            total+=controller.step(image(509,500,i+1,now),s,500,500,1000,1000,-1,now).dx;
        }
        return total;
    };
    EXPECT_EQ(travel(false),0);
    EXPECT_GT(travel(true),0);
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

TEST(Humanization, EnvelopeIsBoundedMonotonicAndEndsAtConfiguredSpeed) {
    using nolimit::aiming::humanization::acquisition_speed_scale;
    EXPECT_FLOAT_EQ(acquisition_speed_scale(0, 60), .4F);
    EXPECT_FLOAT_EQ(acquisition_speed_scale(30, 60), .7F);
    EXPECT_FLOAT_EQ(acquisition_speed_scale(60, 60), 1);
    EXPECT_FLOAT_EQ(acquisition_speed_scale(100, 60), 1);
    EXPECT_FLOAT_EQ(acquisition_speed_scale(0, 0), 1);
    float last = 0;
    for (int ms = 0; ms <= 120; ++ms) {
        const auto value = acquisition_speed_scale(float(ms), 60);
        EXPECT_GE(value, last);
        EXPECT_LE(value, 1);
        last = value;
    }
}
TEST(AimBuddyAdapter, HumanizationZeroDurationMatchesDisabledOutput) {
    AimController original, integrated;
    auto s = config(), h = s;
    h.humanization_enabled = true;
    h.humanization_ramp_ms = 0;
    for (int i = 0; i < 100; ++i) {
        const double now = 1000 + i * 5;
        const auto frame = image(560, 500, i + 1, now);
        const auto a = tick(original, frame, s, now), b = tick(integrated, frame, h, now);
        EXPECT_EQ(a.dx, b.dx);
        EXPECT_EQ(a.dy, b.dy);
        EXPECT_EQ(a.active, b.active);
    }
}

TEST(Humanization, EffectsAreIndependentBoundedAndStopAtRest) {
    using nolimit::aiming::humanization::MotionEffects;
    for (int mode = 0; mode < 4; ++mode) {
        MotionEffects effects(42);
        auto& s = effects.settings;
        s.bezier_enabled = mode == 0;
        s.tremor_enabled = mode == 1;
        s.motion_smoothing_enabled = mode == 2;
        s.transitions_enabled = mode == 3;
        float x = 2, y = 0;
        effects.apply(0,.004F,100,0,2,x,y);x=2;y=0;
        effects.apply(5, .004F, 100, 0, 2, x, y);
        EXPECT_GT(std::abs(x - 2) + std::abs(y), 1e-5F) << mode;
        EXPECT_LE(std::hypot(x, y), 2.00001F);
        EXPECT_GE(x, 0);
        x = y = 0;
        effects.apply(9, .004F, 0, 0, 2, x, y);
        EXPECT_EQ(x, 0);
        EXPECT_EQ(y, 0);
    }
}
TEST(Humanization, TremorAmplitudeAndFrequencyChangeActualOutput) {
    using nolimit::aiming::humanization::MotionEffects;
    MotionEffects a(42), b(42), c(42);
    for (auto* e : {&a, &b, &c}) {
        e->settings.bezier_enabled = e->settings.motion_smoothing_enabled = e->settings.transitions_enabled = false;
        e->settings.tremor_enabled = true;
    }
    a.settings.tremor_amplitude_px = .1F;
    b.settings.tremor_amplitude_px = .6F;
    c.settings.tremor_amplitude_px = .6F;
    c.settings.tremor_frequency_hz = 4;
    for(auto* e:{&a,&b,&c}){float x=0,y=2;e->apply(0,.004F,0,100,2,x,y);}
    float ax = 0, ay = 2, bx = 0, by = 2, cx = 0, cy = 2;
    a.apply(13, .004F, 0, 100, 2, ax, ay);
    b.apply(13, .004F, 0, 100, 2, bx, by);
    c.apply(13, .004F, 0, 100, 2, cx, cy);
    EXPECT_GT(std::abs(bx), std::abs(ax));
    EXPECT_GT(std::abs(cx - bx) + std::abs(cy - by), 1e-5F);
}
TEST(Humanization, SmoothingAndTransitionsUseOneFilterAndRejectReverseTravel) {
    using nolimit::aiming::humanization::MotionEffects;
    MotionEffects a, b;
    a.settings.transitions_enabled = true;
    a.settings.transition_ms = 30;
    b.settings = a.settings;
    b.settings.motion_smoothing_enabled = true;
    b.settings.motion_smoothing_ms = 4;
    float ax = 2, ay = 0, bx = 2, by = 0;
    a.apply(0, .004F, 100, 0, 2, ax, ay);
    b.apply(0, .004F, 100, 0, 2, bx, by);
    EXPECT_FLOAT_EQ(ax, bx);
    EXPECT_FLOAT_EQ(ay, by);
    bx = -2;
    by = 0;
    b.apply(4, .004F, -100, 0, 2, bx, by);
    EXPECT_LE(bx, 0);
}

TEST(AimBuddyAdapter, InnerBoxLeavesReticleFreeAndCorrectsOnlySideMargins) {
    auto s = config();
    s.inner_box_enabled = true;
    s.inner_box_width_pct = 50;
    const auto simulate = [&](float offset) {
        AimController controller(42);
        int dx = 0;
        for (int i = 0; i < 12; ++i) {
            const double now = 1000 + i * 10;
            const auto command = tick(controller, image(500 + offset, 520, i + 1, now), s, now);
            dx += command.dx;
            if (s.inner_box_enabled) EXPECT_EQ(command.dy, 0);
        }
        EXPECT_TRUE(controller.active());
        return dx;
    };
    EXPECT_EQ(simulate(5), 0);
    EXPECT_GT(simulate(18), 0);
    EXPECT_LT(simulate(-18), 0);
    s.inner_box_enabled = false;
    const int disabled=simulate(15);
    s.inner_box_width_pct = 100;
    EXPECT_GT(disabled, 0);
    EXPECT_EQ(disabled, simulate(15));
}

TEST(AimBuddyAdapter, InnerBoxCrossesFractionalEdgeAtDeviceResolution) {
    auto s = config();
    s.inner_box_enabled = true;
    s.inner_box_width_pct = 50;
    s.aim_tolerance = 8; // This previously swallowed the entire subpixel margin.
    for (const float side : {-1.F, 1.F}) {
        AimController controller(42);
        float offset = side * 10.75F;
        int emitted = 0;
        for (int i = 0; i < 160; ++i) {
            const double now = 1000 + i * 10;
            const auto out = tick(controller, image(500 + offset, 520, i + 1, now), s, now);
            EXPECT_EQ(out.dy, 0);
            emitted += out.dx;
            offset -= out.dx * s.camera_gain;
        }
        EXPECT_EQ(emitted, static_cast<int>(side));
        EXPECT_LE(std::fabs(offset), 10.F);
    }
}
