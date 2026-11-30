#include <NoLimit/Aiming/HumanizedMovement.hpp>
#include <NoLimit/Aiming/MotionOutput.hpp>
#include <NoLimit/Aiming/TrackingMotion.hpp>
#include <gtest/gtest.h>
#include <cmath>
#include <limits>
#include <numbers>
using namespace nolimit::aiming;
namespace {
MovementProfile quiet() {
    MovementProfile p;p.skill=.7;p.reaction_time_ms=0;p.noise_k=0;
    p.tremor_amp_px=0;p.jitter_amp_px=0;p.overshoot_prob=0;
    return p;
}
void finish(HumanizedMovement& movement,double dt=1) {
    int steps=0;
    while(!movement.is_completed()&&steps++<30000)(void)movement.update(dt);
    ASSERT_TRUE(movement.is_completed());
}
}
TEST(Humanization, MinimumJerkBoundaryConditionsAndBezierEndpoints) {
    EXPECT_DOUBLE_EQ(HumanizedMovement::minimum_jerk_position(0),0);
    EXPECT_DOUBLE_EQ(HumanizedMovement::minimum_jerk_position(1),1);
    EXPECT_DOUBLE_EQ(HumanizedMovement::minimum_jerk_position(.5),.5);
    const double h=1e-4;
    EXPECT_NEAR(HumanizedMovement::minimum_jerk_position(h)/h,0,1e-6);
    EXPECT_NEAR((1-HumanizedMovement::minimum_jerk_position(1-h))/h,0,1e-6);
    EXPECT_NEAR((HumanizedMovement::minimum_jerk_position(2*h)-2*HumanizedMovement::minimum_jerk_position(h))/(h*h),0,.007);
    const auto first=HumanizedMovement::bezier_point(0,1,2,50,-20,60,80,100,200);
    const auto last=HumanizedMovement::bezier_point(1,1,2,50,-20,60,80,100,200);
    EXPECT_EQ(first,(std::pair<double,double>{1,2}));EXPECT_EQ(last,(std::pair<double,double>{100,200}));
}
TEST(Humanization, LognormalDensityIsDerivativeOfCdfAndHasCorrectAmplitude) {
    MotorStroke s{100,10,std::log(60.0),.35,.4,{}};
    EXPECT_DOUBLE_EQ(HumanizedMovement::evaluate_stroke_position(10,s),0);
    EXPECT_NEAR(HumanizedMovement::evaluate_stroke_position(100000,s),100,1e-9);
    for(double t:{30.,60.,100.,200.}) {
        const double h=1e-3;
        const double derivative=(HumanizedMovement::evaluate_stroke_position(t+h,s)-HumanizedMovement::evaluate_stroke_position(t-h,s))/(2*h);
        EXPECT_NEAR(derivative,HumanizedMovement::evaluate_stroke_velocity(t,s),1e-7);
    }
}
TEST(Humanization, CurvedSigmaStrokeMatchesIntegratedVectorVelocity) {
    MotorStroke s{100,0,std::log(60.0),.35,.2,1.4};
    double x=0,y=0;
    constexpr double dt=.05;
    for(double t=dt*.5;t<1000;t+=dt) {
        const double f=HumanizedMovement::evaluate_stroke_position(t,s)/s.D;
        const double angle=s.theta+(*s.end_angle-s.theta)*f;
        const double speed=HumanizedMovement::evaluate_stroke_velocity(t,s);
        x+=dt*speed*std::cos(angle);y+=dt*speed*std::sin(angle);
    }
    const auto actual=HumanizedMovement::evaluate_stroke_displacement(1000,s);
    EXPECT_NEAR(actual.first,x,1e-5);EXPECT_NEAR(actual.second,y,1e-5);
}
TEST(Humanization, DisplacementIsConservedAndCompletionReachesTargetAcrossSizesAndRates) {
    for(auto timing:{MovementTiming::minimum_jerk,MovementTiming::lognormal})
    for(double dt:{1.,1000./60,1000./144,1000./240,50.})
    for(double distance:{.2,2.,100.,1000.,3000.}) {
        auto p=quiet();p.timing=timing;p.overshoot_prob=.3;
        HumanizedMovement m(42);m.start_movement(distance,-distance*.3,p,10);
        double x=0,y=0;int steps=0;
        while(!m.is_completed()&&steps++<30000) {
            const auto delta=m.update(dt);x+=delta.first;y+=delta.second;
            ASSERT_TRUE(std::isfinite(x)&&std::isfinite(y));
            EXPECT_NEAR(x,m.state().x,1e-8);EXPECT_NEAR(y,m.state().y,1e-8);
            EXPECT_LE(std::hypot(delta.first,delta.second),2.5*(.25+.75*p.skill)*(dt+1)+1e-8);
        }
        ASSERT_TRUE(m.is_completed());EXPECT_NEAR(x,distance,1e-7);EXPECT_NEAR(y,-distance*.3,1e-7);
        EXPECT_LT(m.state().remaining_distance,1e-7);
    }
}
TEST(Humanization, NoiseAndTremorAreSeededAndIndependentOfRenderRate) {
    auto p=quiet();p.noise_k=.04;p.tremor_amp_px=.3;p.tremor_strength=.8;p.jitter_amp_px=2;
    double reference_x=0,reference_y=0;
    for(double dt:{1.,1000./60,1000./144,1000./240,50.}) {
        HumanizedMovement m(42);m.start_movement(3000,100,p);
        const int steps=static_cast<int>(std::round(1000/dt));
        for(int i=0;i<steps;++i)(void)m.update(dt);
        if(dt==1){reference_x=m.state().x;reference_y=m.state().y;}
        EXPECT_NEAR(m.state().x,reference_x,1e-9);EXPECT_NEAR(m.state().y,reference_y,1e-9);
        finish(m,dt);EXPECT_NEAR(m.state().x,3000,1e-7);EXPECT_NEAR(m.state().y,100,1e-7);
    }
}
TEST(Humanization, PlannedOvershootReturnsToItsActualEndpoint) {
    for(auto timing:{MovementTiming::minimum_jerk,MovementTiming::lognormal}) {
        auto p=quiet();p.curved_path=false;p.overshoot_prob=1;p.overshoot_amount=.15;p.timing=timing;
        HumanizedMovement m(42);m.start_movement(100,0,p);double peak=0;
        while(!m.is_completed()){(void)m.update(1);peak=std::max(peak,m.state().x);}
        EXPECT_GT(peak,100);EXPECT_NEAR(m.state().x,100,1e-7);
    }
}
TEST(Humanization, TremorFrequencyUsesElapsedMilliseconds) {
    auto p=quiet();p.tremor_freq_hz=11.1;
    for(double dt:{1.,1000./60,1000./240,50.}) {
        HumanizedMovement m(42);m.start_movement(3000,0,p);
        double phase=0;
        const int samples=static_cast<int>(std::round(100/dt));
        for(int i=0;i<samples;++i){
            const double before=m.state().tremor_phase;(void)m.update(dt);
            double change=m.state().tremor_phase-before;
            if(change<0)change+=2*std::numbers::pi;
            phase+=change;
        }
        EXPECT_NEAR(phase/(2*std::numbers::pi)*1000/(samples*dt),11.1,1e-9);
    }
}
TEST(Humanization, IntermittentObservationChangesTargetBeforeOldTrajectoryEnds) {
    auto p=quiet();p.correction_interval_ms=20;p.sensorimotor_delay_ms=15;
    HumanizedMovement m(42);m.start_movement(1000,0,p);
    (void)m.update(20);m.observe_target(-50-m.state().x,80-m.state().y,10);
    (void)m.update(14);EXPECT_DOUBLE_EQ(m.state().target_x,1000);
    (void)m.update(1);EXPECT_DOUBLE_EQ(m.state().target_x,-50);EXPECT_DOUBLE_EQ(m.state().target_y,80);
    EXPECT_EQ(m.state().correction_count,1);finish(m);
    EXPECT_NEAR(m.state().x,-50,1e-7);EXPECT_NEAR(m.state().y,80,1e-7);
}
TEST(Humanization, StationaryObservedTargetDoesNotRestartItsTrajectory) {
    auto p=quiet();p.correction_interval_ms=20;
    HumanizedMovement m(42);m.start_movement(500,10,p);
    for(int i=0;i<10000&&!m.is_completed();++i){
        m.observe_target(500-m.state().x,10-m.state().y,20);(void)m.update(1);
    }
    ASSERT_TRUE(m.is_completed());EXPECT_EQ(m.state().correction_count,0);
    EXPECT_NEAR(m.state().x,500,1e-7);
}
TEST(Humanization, FittsUsesActualTargetWidthAndReactionIsAppliedOnce) {
    auto p=quiet();p.fitts_a=.12;p.fitts_b=.08;
    HumanizedMovement small(1),large(1);small.start_movement(100,0,p,5);large.start_movement(100,0,p,100);
    EXPECT_GT(small.state().fitts_duration_ms,large.state().fitts_duration_ms);
    EXPECT_NEAR(large.state().fitts_duration_ms,200,1e-9);
    p.reaction_time_ms=50;HumanizedMovement reaction(1);reaction.start_movement(100,0,p);
    EXPECT_EQ(reaction.update(50),(std::pair<double,double>{0,0}));
    EXPECT_GT(reaction.update(1).first,0);
}
TEST(Humanization, InvalidTimesProfilesAndStrokesAreRejectedWithoutNanState) {
    HumanizedMovement m(1);auto p=quiet();m.start_movement(100,0,p);
    for(double dt:{0.,-1.,std::numeric_limits<double>::infinity(),std::numeric_limits<double>::quiet_NaN()})
        EXPECT_THROW((void)m.update(dt),std::invalid_argument);
    EXPECT_TRUE(std::isfinite(m.state().vx));EXPECT_DOUBLE_EQ(m.state().elapsed_ms,0);
    p.noise_k=-1;EXPECT_THROW(m.start_movement(100,0,p),std::invalid_argument);
    EXPECT_THROW(m.start_movement(100,0,quiet(),0),std::invalid_argument);
    MotorStroke s;s.sigma=0;EXPECT_THROW((void)HumanizedMovement::evaluate_stroke_position(1,s),std::invalid_argument);
    m.start_movement(0,0,quiet());EXPECT_TRUE(m.is_completed());EXPECT_EQ(m.update(1),(std::pair<double,double>{0,0}));
}
TEST(Humanization, SignalNoiseVarianceScalesWithControlAmplitudeSquared) {
    double variance_a=0,variance_b=0;
    for(std::uint64_t seed=1;seed<=1000;++seed){
        auto p=quiet();p.curved_path=false;
        HumanizedMovement base(seed),a(seed),b(seed);
        base.start_movement(100,0,p);const double nominal=base.update(1).first;
        p.noise_k=.05;a.start_movement(100,0,p);
        p.noise_k=.10;b.start_movement(100,0,p);
        variance_a+=std::pow(a.update(1).first-nominal,2);
        variance_b+=std::pow(b.update(1).first-nominal,2);
    }
    ASSERT_GT(variance_a,0);EXPECT_NEAR(variance_b/variance_a,4,1e-8);
}
TEST(MotionOutput, FractionsSurviveAndSmoothingBacklogConvergesAcrossRates) {
    MotionOutput output;int x=0,y=0;
    for(int i=0;i<20;++i){const auto step=output.sample(.1,-.1,1,0);x+=step.first;y+=step.second;}
    EXPECT_EQ(x,2);EXPECT_EQ(y,-2);
    for(double dt:{1.,1000./60,1000./240}){
        output.reset();x=y=0;auto first=output.sample(20,-10,dt,95);x+=first.first;y+=first.second;
        for(double time=0;time<2000;time+=dt){auto step=output.sample(0,0,dt,95);x+=step.first;y+=step.second;}
        EXPECT_EQ(x,20);EXPECT_EQ(y,-10);
    }
    output.reset();EXPECT_EQ(output.sample(0,0,1,95),(std::pair<int,int>{0,0}));
}
TEST(MotionOutput, FullTwoPixelTrajectoryProducesTwoIntegerCounts) {
    for(double dt:{1.,1000./60,1000./240}){
        HumanizedMovement m(42);m.start_movement(2,0,quiet());MotionOutput output;int total=0;
        while(!m.is_completed()){auto delta=m.update(dt);total+=output.sample(delta.first,delta.second,dt,0).first;}
        EXPECT_EQ(total,2);
    }
}
TEST(MotionOutput, SmoothingFeedbackDoesNotInventAMovingTarget) {
    auto p=quiet();p.correction_interval_ms=20;
    HumanizedMovement m(42);MotionOutput output;m.start_movement(100,0,p,20);
    double pointer=0,pointer_y=0;
    constexpr double dt=1000./240;
    for(int i=0;i<2000;++i){
        if(!m.is_completed()){
            const auto queued=output.outstanding();
            m.observe_target(100-pointer-queued.first,-pointer_y-queued.second,20);
        }
        const auto delta=m.update(dt);
        const auto command=output.sample(delta.first,delta.second,dt,95);
        pointer+=command.first;pointer_y+=command.second;
    }
    EXPECT_EQ(m.state().correction_count,0);
    EXPECT_EQ(pointer,100);
    EXPECT_EQ(pointer_y,0);
}
TEST(TrackingMotion, DistanceAndTargetVelocityCatchMovingBoxesSmoothly) {
    constexpr double dt = 1000.0 / 240;
    TrackingMotion near_tracker, far_tracker;
    const auto near = near_tracker.update(5, 0, dt, 1, 8);
    const auto far = far_tracker.update(120, 0, dt, 1, 8);
    EXPECT_GT(std::hypot(far.first, far.second), 4 * std::hypot(near.first, near.second));
    EXPECT_LE(std::hypot(far.first, far.second), 8 * dt + 1e-9);

    // A moving box advances while the reticle follows it. Feed-forward target
    // velocity must remove sustained lag instead of settling behind the box.
    for (const double target_speed : {1.25, 3.0}) {
        TrackingMotion tracking;
        double error = 90, max_step = 0;
        for (int i = 0; i < 240; ++i) {
            const auto step = tracking.update(error, 0, dt, 1, 4, 1, target_speed, 0);
            ASSERT_TRUE(std::isfinite(step.first));
            ASSERT_TRUE(std::isfinite(step.second));
            error += target_speed * dt - step.first;
            max_step = std::max(max_step, std::hypot(step.first, step.second));
        }
        EXPECT_LT(std::abs(error), 2.5);
        EXPECT_LE(max_step, (4 + target_speed) * dt + 1e-9);
    }
}
