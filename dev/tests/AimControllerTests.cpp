#include <NoLimit/Aiming/AimController.hpp>
#include <NoLimit/Aiming/FovFeedback.hpp>
#include <gtest/gtest.h>
#include <cmath>
#include <deque>
using namespace nolimit;
using namespace nolimit::aiming;
namespace {
aiming::AimSettings settings() {
    aiming::AimSettings s;s.enabled=true;s.reaction_time_ms=0;s.aim_boundary=1;s.fov_radius=400;
    return s;
}
DetectionBatch frame(float x=550,float y=500,std::uint64_t sequence=1,double captured_ms=0) {
    DetectionBatch b;b.count=1;b.sequence=sequence;b.detections[0]={{x-5,y-10,10,20},.9F,0};
    if(captured_ms>0)b.captured=Clock::time_point(std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double,std::milli>(captured_ms)));
    return b;
}
AimCommand tick(AimController& c,const DetectionBatch& b,const aiming::AimSettings& s,double time,double mx=500,double my=500) {
    return c.step(b,s,mx,my,1000,1000,-1,time);
}
}
TEST(AimController, StickyUsesIdenticalTrajectoryForOneTargetOnBothSidesOfItsRadius) {
    for(float distance:{19.99F,20.01F,90.F}) {
        AimController a(42),b(42);auto ordinary=settings(),sticky=ordinary;ordinary.camera_gain=sticky.camera_gain=1;sticky.sticky_aim=true;sticky.sticky_threshold=20;
        double x=500,y=500;
        for(int i=0;i<240;++i){
            const auto input=frame(500+distance,500,static_cast<std::uint64_t>(i+1));
            const auto first=tick(a,input,ordinary,i*1000./240,x,y);
            const auto second=tick(b,input,sticky,i*1000./240,x,y);
            EXPECT_EQ(first.dx,second.dx);EXPECT_EQ(first.dy,second.dy);
            EXPECT_EQ(first.active,second.active);x+=first.dx;y+=first.dy;
        }
        EXPECT_NEAR(x,500+distance,6.5);EXPECT_NEAR(y,500,6.5);
    }
}
TEST(AimController, ReactionRestartsOnTargetSwitchAndDiscardsPreviousOutput) {
    AimController c(42);auto s=settings();s.reaction_time_ms=50;s.smoothing=100;s.camera_gain=1;
    auto out=tick(c,frame(),s,0);EXPECT_EQ(c.phase(),1);EXPECT_EQ(out.dx,0);
    out=tick(c,frame(),s,49);EXPECT_EQ(out.dx,0);EXPECT_EQ(c.phase(),1);
    (void)tick(c,frame(),s,51);EXPECT_NE(c.phase(),1);
    out=tick(c,frame(750),s,60);EXPECT_EQ(c.phase(),1);EXPECT_EQ(out.dx,0);EXPECT_EQ(out.dy,0);
    out=tick(c,frame(750),s,109);EXPECT_EQ(c.phase(),1);EXPECT_EQ(out.dx,0);
    (void)tick(c,frame(750),s,111);EXPECT_NE(c.phase(),1);
}
TEST(AimController, SameMovingTargetDoesNotRestartReactionEveryFrame) {
    AimController c(42);auto s=settings();s.reaction_time_ms=50;
    for(int i=0;i<=20;++i){
        (void)tick(c,frame(550+i,500,static_cast<std::uint64_t>(i+1)),s,i*10);
        if(i*10>50){EXPECT_NE(c.phase(),1);}
    }
}
TEST(AimController, StickyGraceExpiresAndCannotBypassDisabledSelectionOrFov) {
    AimController c(42);auto s=settings();s.sticky_aim=true;s.sticky_grace=150;
    (void)tick(c,frame(700),s,0);(void)tick(c,frame(700),s,10);
    DetectionBatch empty;
    EXPECT_TRUE(tick(c,empty,s,100).active);
    EXPECT_FALSE(tick(c,empty,s,160).active);
    (void)tick(c,frame(700),s,170);
    s.fov_radius=50;const auto out=tick(c,empty,s,180);
    EXPECT_FALSE(out.active);EXPECT_EQ(out.dx,0);EXPECT_EQ(out.dy,0);
    s.fov_radius=400;(void)tick(c,frame(),s,190);
    s.detection_area=3;EXPECT_FALSE(tick(c,empty,s,200).active);
}
TEST(AimController, StickyAssociationKeepsNearbyPlayerInsteadOfJumpingToNewCenterCandidate) {
    AimController c(42);auto s=settings();s.sticky_aim=true;s.sticky_threshold=20;
    (void)tick(c,frame(550),s,0);
    auto both=frame(552,500,2);both.count=2;both.detections[1]={{497,490,10,20},.99F,0};
    (void)tick(c,both,s,10);EXPECT_FLOAT_EQ(c.target().x,552);
}
TEST(AimController, ReactivityNeverMultipliesTheOutputPastTheTrajectorySpeedLimit) {
    for(float gain:{.5F,1.F,2.F})for(bool sticky:{false,true}) {
        AimController c(42);auto s=settings();s.mouse_sensitivity=gain;s.sticky_aim=sticky;s.sticky_threshold=100;
        double x=500,y=500;std::deque<std::pair<int,int>> window;
        const double speed=AimController::movement_profile(s).max_speed_px_per_ms;
        for(int i=0;i<1500;++i){
            const auto command=tick(c,frame(680,500,static_cast<std::uint64_t>(i+1)),s,i,x,y);
            x+=command.dx;y+=command.dy;window.emplace_back(command.dx,command.dy);
            if(window.size()>10)window.pop_front();
            int dx=0,dy=0;for(const auto& step:window){dx+=step.first;dy+=step.second;}
            EXPECT_LE(std::hypot(dx,dy),speed*window.size()+std::sqrt(2.0)+1e-7);
        }
        // The hold dead band is one raw count (camera_gain pixels), so the
        // reticle intentionally stops within that band instead of zigzagging.
        EXPECT_NEAR(x,680,6.5);EXPECT_NEAR(y,500,6.5);
    }
}
TEST(AimController, ZeroReactivityAndDisableClearSmoothingBacklog) {
    AimController c(42);auto s=settings();s.smoothing=100;
    for(int i=0;i<100;++i)(void)tick(c,frame(680),s,i);
    s.mouse_sensitivity=0;auto out=tick(c,frame(680),s,100);
    EXPECT_FALSE(out.active);EXPECT_EQ(out.dx,0);EXPECT_EQ(out.dy,0);
    s.mouse_sensitivity=1;s.reaction_time_ms=50;
    out=tick(c,frame(680),s,101);EXPECT_EQ(out.dx,0);EXPECT_EQ(c.phase(),1);
    s.enabled=false;out=tick(c,frame(680),s,102);EXPECT_FALSE(out.active);EXPECT_EQ(out.dx,0);
}
TEST(AimController, LiveSmoothingChangeCannotFlushAnOldBacklogAsOneBurst) {
    AimController c(42);auto s=settings();s.smoothing=100;
    for(int i=0;i<150;++i)(void)tick(c,frame(680),s,i);
    s.smoothing=0;const auto out=tick(c,frame(680),s,150);
    EXPECT_LE(std::hypot(out.dx,out.dy),AimController::movement_profile(s).max_speed_px_per_ms+std::sqrt(2.0));
}
TEST(AimController, FlickParameterStillChangesLongTrajectoryDuration) {
    auto s=settings();s.detection_area=0;HumanizedMovement slow(42),fast(42);
    s.flick_speed=70;slow.start_movement(180,0,AimController::movement_profile(s),20);
    s.flick_speed=100;fast.start_movement(180,0,AimController::movement_profile(s),20);
    EXPECT_LT(fast.duration(),slow.duration());
}
TEST(AimController, DesktopTremorParameterStillAffectsTheTrajectoryWithStickyEnabled) {
    AimController a(42),b(42);auto low=settings(),high=low;
    low.detection_area=high.detection_area=0;
    low.sticky_aim=high.sticky_aim=true;low.sticky_threshold=high.sticky_threshold=100;
    low.tremor_strength=0;high.tremor_strength=100;
    double ax=500,ay=500,bx=500,by=500;int differences=0;
    for(int i=0;i<1000;++i){
        auto one=tick(a,frame(590,500,i+1),low,i,ax,ay);
        auto two=tick(b,frame(590,500,i+1),high,i,bx,by);
        differences+=one.dx!=two.dx||one.dy!=two.dy;
        ax+=one.dx;ay+=one.dy;bx+=two.dx;by+=two.dy;
    }
    EXPECT_GT(differences,0);EXPECT_NEAR(ax,590,2.5);EXPECT_NEAR(bx,590,2.5);
}
TEST(AimController, PredictionUsesCaptureTimeAndIsStableAcrossRenderRates) {
    for(int fps:{60,120,240}) {
        AimController c(42);auto s=settings();s.prediction_enabled=true;s.prediction_ticks=1;
        for(int i=0;i<=fps/2;++i){
            const double time=i*1000.0/fps;
            const int captured_index=static_cast<int>(std::floor((time+1e-7)/(1000.0/30)));
            const double captured=captured_index*(1000.0/30);
            (void)tick(c,frame(static_cast<float>(550+captured*.1),500,captured_index+1,1000+captured),s,1000+time);
        }
        EXPECT_NEAR(c.aim_point().first,550+50+100./60,.01);
    }
}
TEST(AimController, PredictionCannotSelectAPointOutsideTheFov) {
    AimController c(42);auto s=settings();s.prediction_enabled=true;s.prediction_ticks=20;s.fov_radius=50;
    (void)tick(c,frame(530,500,1,1000),s,1000);
    (void)tick(c,frame(540,500,2,1010),s,1010);
    EXPECT_DOUBLE_EQ(c.aim_point().first,540);
    EXPECT_LE(std::hypot(c.aim_point().first-500,c.aim_point().second-500),50);
}
TEST(AimController, OldRepeatedCaptureCannotKeepExtrapolatingAStoppedImage) {
    AimController c(42);auto s=settings();s.prediction_enabled=true;s.prediction_ticks=1;
    (void)tick(c,frame(530,500,1,1000),s,1000);
    (void)tick(c,frame(540,500,2,1010),s,1010);
    (void)tick(c,frame(540,500,2,1010),s,1120);
    EXPECT_DOUBLE_EQ(c.aim_point().first,540);
}
TEST(AimController, ClickCommandsReleaseOnDisableTargetSwitchOrMissingDetection) {
    AimController c(42);auto s=settings();s.auto_fire=true;s.sticky_aim=true;
    (void)tick(c,frame(500),s,0);
    auto out=tick(c,frame(500),s,100);ASSERT_TRUE(out.press);ASSERT_TRUE(c.button_down());
    s.auto_fire=false;out=tick(c,frame(500),s,101);EXPECT_TRUE(out.release);EXPECT_FALSE(c.button_down());
    s.auto_fire=true;(void)tick(c,frame(500),s,220);ASSERT_TRUE(c.button_down());
    out=tick(c,frame(750),s,221);EXPECT_TRUE(out.release);EXPECT_FALSE(c.button_down());
    (void)tick(c,frame(500),s,222);(void)tick(c,frame(500),s,400);ASSERT_TRUE(c.button_down());
    DetectionBatch empty;out=tick(c,empty,s,401);EXPECT_TRUE(out.release);EXPECT_FALSE(out.press);
    s.enabled=false;out=tick(c,empty,s,402);EXPECT_FALSE(out.active);EXPECT_FALSE(c.button_down());
}
TEST(AimController, PauseResetClearsOldTrajectoryAndRestartsReaction) {
    AimController c(42);auto s=settings();s.reaction_time_ms=50;
    (void)tick(c,frame(),s,0);(void)tick(c,frame(),s,100);
    c.reset();auto out=tick(c,frame(),s,101);
    EXPECT_EQ(out.dx,0);EXPECT_EQ(c.phase(),1);
}
TEST(AimController, InvalidSettingsFailClosedWithoutCommands) {
    AimController c(42);auto s=settings();s.mouse_sensitivity=-1;
    const auto out=tick(c,frame(),s,0);EXPECT_FALSE(out.active);EXPECT_EQ(out.dx,0);
    EXPECT_THROW((void)AimController::movement_profile(s),std::invalid_argument);
}
TEST(MotionOutput, LastFivePercentOfSmoothingHasAnActualEffect) {
    MotionOutput a,b;
    const auto first=a.sample(100,0,1000.0/240,95),second=b.sample(100,0,1000.0/240,100);
    EXPECT_GT(first.first,second.first);
}

TEST(AimController, FovReferenceIgnoresDesktopCursorAndSteersTowardReticleTarget) {
    auto s=settings();s.tremor_strength=0;s.mouse_jitter=0;s.skill_level=1;s.camera_gain=1;
    for (const double target_x : {440.,560.}) {
        AimController c(42);
        double target=target_x;
        int total=0;
        for(int i=0;i<240;++i) {
            // Cursor is beyond the target: using it would reverse the movement.
            const auto [x,y]=movement_reference(s,target_x<500?100.:900.,-200.,1000,1000);
            ASSERT_DOUBLE_EQ(x,500.);ASSERT_DOUBLE_EQ(y,500.);
            const auto command=tick(c,frame(static_cast<float>(target),500,i+1),s,i*1000./240,x,y);
            total+=command.dx;
            // Simulate camera feedback: the reticle stays centered as the target moves.
            target-=command.dx;
            c.record_applied(command.dx,command.dy,i*1000./240);
        }
        EXPECT_GT(total*(target_x-500.),0.);
        EXPECT_NEAR(target,500.,6.5);
    }
}
TEST(AimController, CursorReferenceIsPreservedOutsideFovSelectionMode) {
    auto s=settings();
    for(const int mode : {0,2}) {
        s.detection_area=mode;
        const auto [x,y]=movement_reference(s,123.,456.,1000,800);
        EXPECT_DOUBLE_EQ(x,123.);EXPECT_DOUBLE_EQ(y,456.);
    }
}
TEST(FovFeedback, UnobservedCommandsAreNotForgottenOnRepeatedOrStaleFrames) {
    FovFeedback feedback;
    auto b=frame(550,500,1,1000);
    ASSERT_TRUE(feedback.prepare(b,1010,1000,1000));
    feedback.record(10,-2,1010);
    ASSERT_TRUE(feedback.prepare(b,1020,1000,1000));
    EXPECT_DOUBLE_EQ(feedback.reference(500,500).first,520);
    EXPECT_FALSE(feedback.prepare(b,1101,1000,1000));
    EXPECT_DOUBLE_EQ(feedback.reference(500,500).first,520);
    b=frame(540,502,2,1021);
    ASSERT_TRUE(feedback.prepare(b,1030,1000,1000));
    EXPECT_DOUBLE_EQ(feedback.reference(500,500).first,500);
    EXPECT_DOUBLE_EQ(feedback.reference(500,500).second,500);
}
TEST(FovFeedback, NearCenterAndOutwardNoiseCannotPushTheReticleOutside) {
    FovFeedback feedback;
    auto s=settings();
    for (float x:{499.5F,500.F,500.5F}) {
        auto b=frame(x,500,1,1000);
        auto point=eligible_point(b.detections[0],s,1000,1000);
        AimCommand command{20,-20};
        EXPECT_TRUE(feedback.constrain(command,point,500,500));
        EXPECT_EQ(command.dx,0);EXPECT_EQ(command.dy,0);
    }
    auto b=frame(510,500,1,1000);
    auto point=eligible_point(b.detections[0],s,1000,1000);
    AimCommand outward{-20,10};
    EXPECT_TRUE(feedback.constrain(outward,point,500,500));
    EXPECT_EQ(outward.dx,0);EXPECT_EQ(outward.dy,0);
    AimCommand toward{100,0};
    EXPECT_TRUE(feedback.constrain(toward,point,500,500));
    EXPECT_EQ(toward.dx,5);
}
TEST(AimController, FovProfileDoesNotAddDecorativeOvershootOrNoise) {
    auto s=settings();s.mouse_jitter=20;s.tremor_strength=100;s.skill_level=0;
    const auto p=AimController::movement_profile(s);
    EXPECT_EQ(p.overshoot_prob,0);EXPECT_EQ(p.noise_k,0);
    EXPECT_EQ(p.tremor_strength,0);EXPECT_EQ(p.jitter_amp_px,0);
    EXPECT_FALSE(p.curved_path);
}
TEST(FovFeedback, DelayedLowRateCapturesConvergeWithoutSustainedOscillation) {
    for(int fps:{60,240})for(double gain:{.5,1.,2.})for(double sign:{-1.,1.}) {
        SCOPED_TRACE(::testing::Message()<<fps<<" fps, camera gain="<<gain<<", sign="<<sign);
        auto s=settings();s.skill_level=1;s.tremor_strength=100;s.mouse_jitter=20;s.camera_gain=static_cast<float>(gain);
        AimController controller(42);FovFeedback feedback;
        std::deque<DetectionBatch> images;
        DetectionBatch observed;
        double target=500+sign*90;
        double last_capture=-1000;
        int late_corrections=0;
        for(int i=0;i<fps*4;++i) {
            const double now=1000+i*1000./fps;
            if(now-last_capture>=1000./30-1e-6) {
                images.push_back(frame(static_cast<float>(target),500,i+1,now));
                last_capture=now;
            }
            while(!images.empty()&&milliseconds(images.front().captured.time_since_epoch())<=now-45) {
                observed=images.front();images.pop_front();
            }
            if(!feedback.prepare(observed,now,1000,1000))continue;
            const auto [x,y]=feedback.reference(500,500,gain);
            auto command=tick(controller,observed,s,now,x,y);
            if(feedback.constrain(command,controller.target(),500,500,gain))controller.discard_motion();
            target-=gain*command.dx;
            feedback.record(command.dx,command.dy,now+.001);
            if(i>fps*3&&(command.dx||command.dy))++late_corrections;
            EXPECT_LE(sign*(500-target),3.);
        }
        EXPECT_NEAR(target,500,6.5);
        EXPECT_EQ(late_corrections,0);
    }
}

TEST(FovFeedback, SelfCalibratesAConfiguredGainThatIsTooHigh) {
    // The game really moves .5 px per count but the user left camera_gain at 2.
    // A wrong gain used to make the closed loop crawl (and even reverse when the
    // pending estimate overshot). The ledger must learn the real gain and land.
    constexpr double true_gain = .5;
    auto s = settings();
    s.skill_level = 1;
    s.camera_gain = 2.F;
    AimController controller(42);
    FovFeedback feedback;
    std::deque<DetectionBatch> images;
    DetectionBatch observed;
    double target = 700;
    double last_capture = -1000;
    constexpr double fps = 60;
    for (int i = 0; i < static_cast<int>(fps * 2); ++i) {
        const double now = 1000 + i * 1000. / fps;
        if (now - last_capture >= 1000. / 30 - 1e-6) {
            images.push_back(frame(static_cast<float>(target), 500, i + 1, now));
            last_capture = now;
        }
        while (!images.empty() &&
               milliseconds(images.front().captured.time_since_epoch()) <= now - 45) {
            observed = images.front();
            images.pop_front();
        }
        if (!feedback.prepare(observed, now, 1000, 1000))
            continue;
        const double gain = feedback.effective_gain(s.camera_gain);
        const auto [x, y] = feedback.reference(500, 500, gain);
        auto command = tick(controller, observed, s, now, x, y);
        const auto& chosen = controller.target();
        if (chosen.found)
            feedback.observe(chosen.x, chosen.y);
        if (feedback.constrain(command, controller.steering_target(), 500, 500, gain))
            controller.discard_motion();
        target -= true_gain * command.dx;
        feedback.record(command.dx, command.dy, now + .001);
    }
    EXPECT_NEAR(feedback.effective_gain(s.camera_gain), true_gain, .2);
    EXPECT_NEAR(target, 500, 6.5);
}
TEST(FovFeedback, LearnedGainMakesLaterAcquisitionsFast) {
    // First acquisition with a wrong configured gain calibrates the ledger.
    // After a release (reset) the learned gain must survive, so the next
    // acquisition closes as fast as the detection latency allows.
    constexpr double true_gain = .5;
    AimController controller(42);
    FovFeedback feedback;
    auto acquire = [&](double start, int& frames) {
        std::deque<DetectionBatch> images;
        double target = start;
        double last_capture = -1e9;
        frames = -1;
        for (int i = 0; i < 240; ++i) {
            const double now = 1000 + i * 1000. / 60;
            if (now - last_capture >= 1000. / 60 - 1e-9) {
                images.push_back(
                    frame(static_cast<float>(target), 500, static_cast<std::uint64_t>(i + 1), now));
                last_capture = now;
            }
            while (!images.empty() &&
                   milliseconds(images.front().captured.time_since_epoch()) <= now - 45)
                images.pop_front();
            if (images.empty())
                continue;
            const DetectionBatch& observed = images.front();
            if (!feedback.prepare(observed, now, 1000, 1000))
                continue;
            const double gain = feedback.effective_gain(2.F);
            const auto [x, y] = feedback.reference(500, 500, gain);
            auto motion = settings();
            motion.camera_gain = static_cast<float>(gain);
            AimCommand command = tick(controller, observed, motion, now, x, y);
            if (controller.target().found)
                feedback.observe(controller.target().x, controller.target().y);
            if (feedback.constrain(command, controller.target(), 500, 500, gain))
                controller.discard_motion();
            target -= true_gain * command.dx;
            feedback.record(command.dx, command.dy, now + .001);
            if (std::abs(target - 500) <= 6) {
                frames = i;
                break;
            }
        }
        return target;
    };
    int first = -1, second = -1;
    EXPECT_NEAR(acquire(800, first), 500, 6.5);
    EXPECT_GE(first, 0);
    feedback.reset();
    controller.reset();
    EXPECT_NEAR(acquire(800, second), 500, 6.5);
    EXPECT_GE(second, 0);
    // The second acquisition reuses the learned gain and lands in the first
    // couple of observed frames instead of crawling frame by frame.
    EXPECT_LE(second, 10);
    EXPECT_NEAR(feedback.effective_gain(2.F), true_gain, .2);
}
TEST(SnapMotion, LargeAcquisitionLandsInOneOrTwoFramesWithoutOvershoot) {
    SnapMotion snap;
    constexpr double frame = 1000.0 / 240;
    double x = 0;
    const auto first = snap.update(300, 0, frame, .85, 120.0);
    EXPECT_GT(first.first, 200.0);
    EXPECT_LE(first.first, 300.0 + 1e-9);
    x += first.first;
    const auto second = snap.update(300 - x, 0, frame, .85, 120.0);
    x += second.first;
    EXPECT_NEAR(x, 300, .5);
}
TEST(SnapMotion, FeedsForwardAMovingTargetWithoutLag) {
    SnapMotion snap;
    constexpr double frame = 1000.0 / 240;
    double error = 0;
    for (int i = 0; i < 240; ++i) {
        const auto step = snap.update(error, 0, frame, .85, 120.0, 1.0, 0.0);
        error += 1.0 * frame - step.first;
    }
    EXPECT_NEAR(error, 0, 1.0);
}
TEST(SnapMotion, SpeedLimitPreventsUnboundedSingleTickOutput) {
    SnapMotion snap;
    const auto step = snap.update(500, 0, 1.0, 1.0, 40.0);
    EXPECT_LE(std::hypot(step.first, step.second), 40.0 + 1e-9);
}
TEST(SnapMotion, VelocityMatchingContinuesWithZeroPositionError) {
    // Reticle inside the zone: no position term, but the feed-forward term
    // must still move the camera with the target (sticky follow).
    SnapMotion snap;
    constexpr double frame = 1000.0 / 240;
    double moved = 0;
    for (int i = 0; i < 60; ++i) {
        const auto step = snap.update(0, 0, frame, .85, 120.0, 1.0, 0.0);
        moved += step.first;
        EXPECT_DOUBLE_EQ(step.second, 0.0);
    }
    EXPECT_NEAR(moved, 1.0 * frame * 60, frame);
    const auto still = SnapMotion{}.update(0, 0, frame, .85, 120.0);
    EXPECT_DOUBLE_EQ(still.first, 0.0);
    EXPECT_DOUBLE_EQ(still.second, 0.0);
}
TEST(OneEuroFilter, StillSignalIsSmoothedAndFastSignalIsTracked) {
    // Slow/noisy signal: strong smoothing. Fast ramp: small lag.
    nolimit::aiming::OneEuroFilter slow(1.0, .05, 1.0), fast(1.0, .05, 1.0);
    double noisy_max_dev = 0;
    for (int i = 0; i < 240; ++i) {
        const double noise = (i % 2 ? 4. : -4.);
        const double out = slow.filter(500 + noise, i ? 1 / 240.0 : 0);
        if (i > 60)
            noisy_max_dev = std::max(noisy_max_dev, std::abs(out - 500));
    }
    EXPECT_LT(noisy_max_dev, 2.0); // ±4 px detector jitter nearly removed
    double lag = 0;
    for (int i = 0; i < 240; ++i) {
        const double x = i * 4.0; // ~960 px/s ramp
        const double out = fast.filter(x, i ? 1 / 240.0 : 0);
        if (i > 60)
            lag = std::max(lag, x - out);
    }
    EXPECT_LT(lag, 30.0); // a fixed 1 Hz filter would lag by ~150 px
}
TEST(AimController, ReticleInsideStationaryBoxGetsNoRecentringCorrection) {
    AimController c(42);
    auto s = settings();
    s.reaction_time_ms = 0;
    s.camera_gain = 1;
    // Box x in [498,508], y in [490,510]; reticle at 500,500 is inside, 3 px
    // off the fractional aim point. No correction may ever be emitted.
    for (int i = 0; i < 240; ++i) {
        const auto out = tick(c, frame(503, 500, static_cast<std::uint64_t>(i + 1)), s, i);
        EXPECT_EQ(out.dx, 0);
        EXPECT_EQ(out.dy, 0);
        if (i > 2) {
            EXPECT_TRUE(c.inside_box());
        }
    }
    EXPECT_DOUBLE_EQ(c.last_error_distance(), 0.0);
}
TEST(AimController, SlowRealDriftIsNotSwallowedByTheJitterFilter) {
    // 1 px per 10 ms (100 px/s) with tolerance 20: the drift is coherent and
    // must displace the reticle instead of being filtered as noise.
    AimController c(42);
    auto s = settings();
    s.reaction_time_ms = 0;
    s.camera_gain = 1;
    s.aim_tolerance = 20;
    double cam = 0;
    for (int i = 0; i < 240; ++i) {
        const double now = i * 10.0;
        const double world = 560 + i * 1.0; // coherent drift, 100 px/s
        const auto out = tick(c, frame(static_cast<float>(world - cam), 500,
                                       static_cast<std::uint64_t>(i + 1), 1000 + now),
                              s, 1000 + now);
        cam += out.dx;
    }
    const double apparent = 560 + 239 - cam;
    // The reticle ended up on or inside the drifting box (half width 5).
    EXPECT_NEAR(apparent, 500, 12.0);
}
TEST(AimController, MovingTargetIsCaughtUpAndFollowedWithoutGrowingLag) {
    // Closed loop: world target moves at 600 px/s, detections arrive at 60 Hz
    // with ~16 ms latency, commands move the apparent position by gain*counts.
    // The reticle must enter the box and stay inside: no steady-state lag.
    for (double gain : {1.0, 2.0}) {
        AimController c(42);
        FovFeedback feedback;
        auto s = settings();
        s.reaction_time_ms = 0;
        s.camera_gain = static_cast<float>(gain);
        std::deque<DetectionBatch> images;
        DetectionBatch observed;
        double world = 700, cam = 0, last_capture = -1000;
        double max_late_distance = 0;
        int inside = 0, total = 0;
        for (int i = 0; i < 240 * 2; ++i) {
            const double now = 1000 + i * 1000. / 240;
            if (now - last_capture >= 1000. / 60 - 1e-6) {
                images.push_back(frame(static_cast<float>(world - cam), 500,
                                       static_cast<std::uint64_t>(i + 1), now));
                last_capture = now;
            }
            while (!images.empty() &&
                   milliseconds(images.front().captured.time_since_epoch()) <= now - 16) {
                observed = images.front();
                images.pop_front();
            }
            if (!feedback.prepare(observed, now, 1000, 1000))
                continue;
            const double g = feedback.effective_gain(s.camera_gain);
            const auto [x, y] = feedback.reference(500, 500, g);
            auto motion = s;
            motion.camera_gain = static_cast<float>(g);
            auto command = tick(c, observed, motion, now, x, y);
            const auto proposed = command;
            // Gain self-calibration is intentionally left out of this loop:
            // with a 600 px/s target the observed shift mixes target motion
            // with camera motion, which biases the estimate. The control loop
            // is tested here with the true gain; calibration has its own tests.
            if (feedback.constrain(command, c.steering_target(), 500, 500, g))
                c.accept_limited_motion(proposed, command);
            cam += gain * command.dx;
            feedback.record(command.dx, command.dy, now + .001);
            c.record_applied(command.dx, command.dy, now + .001);
            world += 600.0 * (1000. / 240) / 1000; // 600 px/s
            const double apparent_center = world - cam;
            if (i > 240) {
                const double dev = std::abs(apparent_center - 500) - 5.0;
                max_late_distance = std::max(max_late_distance, dev);
                ++total;
                // 600 px/s at 60 Hz moves the box 10 px between captures; the
                // in-flight ledger can only be exact at capture instants.
                inside += std::abs(apparent_center - 500) <= 5.0 + 12.0;
            }
        }
        EXPECT_LE(max_late_distance, 12.0) << "gain=" << gain;
        EXPECT_GT(inside, total * 9 / 10) << "gain=" << gain;
    }
}
