#include <NoLimit/Inference/YoloDetector.hpp>
#include <NoLimit/App/SceneMotionHistory.hpp>
#include <NoLimit/Renderer/MotionTracker.hpp>
#include <NoLimit/Renderer/DetectionHistory.hpp>
#include <gtest/gtest.h>
#include <cmath>
using namespace nolimit;
using namespace std::chrono_literals;
TEST(Preprocessor, SimdMatchesReferenceAcrossSizesAndTransforms) {
    inference::YoloPreprocessor processor;
    for(const auto size:std::array<std::pair<int,int>,3>{{{33,25},{127,81},{1920,1080}}})for(bool stretch:{false,true}) {
        Frame frame;frame.width=size.first;frame.height=size.second;frame.bgra.resize(frame.width*frame.height*4);
        for(std::size_t i=0;i<frame.bgra.size();++i)frame.bgra[i]=static_cast<std::uint8_t>((i*17+i/7)%256);
        const auto transform=inference::resize_transform(frame.width,frame.height,97,95,stretch);
        std::vector<float> reference(97*95*3),actual(reference.size());
        inference::prepare_yolo_input(frame,transform,reference);processor.prepare(frame,transform,actual);
        for(std::size_t i=0;i<actual.size();++i)ASSERT_NEAR(actual[i],reference[i],3e-7)<<i;
    }
}
TEST(YoloLayout, DetectsRawV8AndRejectsSilentV5Misinterpretation) {
    const std::array<std::int64_t,3> v8{1,6,18900},v5{1,25200,7};
    EXPECT_EQ(inference::resolve_yolo_format(v8,inference::YoloFormat::v5),inference::YoloFormat::v8);
    EXPECT_EQ(inference::resolve_yolo_format(v5,inference::YoloFormat::v8),inference::YoloFormat::v5);
    inference::YoloOptions options;options.format=inference::YoloFormat::v5;inference::YoloDecoder decoder(100000);
    std::vector<float> tensor(6*18900);DetectionBatch output;
    EXPECT_THROW(decoder.decode(tensor,v8,options,inference::letterbox(960,960,960,960),960,960,output),std::runtime_error);
}
namespace {
DetectionBatch batch(std::uint64_t sequence,Clock::time_point time,float x,int cls=0) {
    DetectionBatch b;b.sequence=sequence;b.width=1920;b.height=1080;b.captured=time;b.completed=time+20ms;b.count=1;
    b.detections[0]={{x,100,40,80},.9F,cls};return b;
}
}
TEST(MotionTracker, ReducesMeasuredConstantVelocityLagWithoutPositionSmoothing) {
    renderer::MotionTracker tracker;const auto time=Clock::time_point{}+1s;
    tracker.update(batch(1,time,100));auto current=batch(2,time+20ms,120);tracker.update(current);
    EXPECT_FLOAT_EQ(tracker.project(current,time+50ms,false,40,150).detections[0].bounds.x,120);
    const auto predicted=tracker.project(current,time+50ms,true,40,150).detections[0].bounds.x;
    EXPECT_NEAR(predicted,150,1e-5);EXPECT_LT(std::abs(predicted-150),std::abs(120-150));
}
TEST(MotionTracker, ExpiresNonemptyResultsAndResetsOnClassChangeOrGap) {
    renderer::MotionTracker tracker;const auto time=Clock::time_point{}+1s;
    tracker.update(batch(1,time,100));auto current=batch(2,time+20ms,120,1);tracker.update(current);
    EXPECT_FLOAT_EQ(tracker.project(current,time+50ms,true,40,150).detections[0].bounds.x,120);
    EXPECT_EQ(tracker.project(current,time+500ms,true,40,150).count,0U);
    EXPECT_EQ(tracker.project(current,time+500ms,true,40,150,true).count,0U);
    const auto& still=tracker.project(current,time+170ms,true,40,150,true);
    ASSERT_EQ(still.count,1U);
    EXPECT_FLOAT_EQ(still.detections[0].bounds.x,120);
    current=batch(3,time+1s,180,1);tracker.update(current);
    EXPECT_FLOAT_EQ(tracker.project(current,time+1020ms,true,40,150).detections[0].bounds.x,180);
}

TEST(MotionTracker, KeepsVisualVelocityAcrossOneMissWithoutExtendingHold) {
    renderer::MotionTracker tracker;
    renderer::DetectionHistory history;
    const auto t=Clock::time_point{}+1s;
    const auto consume=[&](const DetectionBatch& value) {
        tracker.update(value);
        history.update(value);
    };
    consume(batch(1,t,100));
    consume(batch(2,t+20ms,120));
    auto missing=batch(3,t+40ms,0);
    missing.count=0;
    consume(missing);
    const auto now=t+60ms;
    const auto& held=history.visible(now,40);
    ASSERT_EQ(held.count,1u);
    EXPECT_NEAR(tracker.project(held,now,true,40,150).detections[0].bounds.x,160,1e-5);
    EXPECT_EQ(history.visible(now,0).count,0u);
    EXPECT_EQ(history.visible(t+90ms,40).count,0u);
    const auto next=batch(4,t+60ms,160);
    consume(next);
    EXPECT_NEAR(tracker.project(next,t+80ms,true,40,150).detections[0].bounds.x,180,1e-5);
}

TEST(MotionTracker, UsesRecentCameraMeasurementsAcrossSkippedInferenceFrames) {
    app::SceneMotionHistory scene;
    renderer::MotionTracker tracker;
    const auto t=Clock::time_point{}+1s;
    auto first=batch(1,t,160);
    first.motion_to=t;
    scene.update(1,first);
    tracker.update(first);
    auto second=batch(2,t+20ms,185);
    second.motion_from=t;second.motion_to=t+20ms;
    second.scene_dx=25;second.scene_quality=.9F;
    scene.update(2,second);
    tracker.update(second);

    // The camera abruptly changes direction after the last inference frame.
    for(std::uint64_t i=3;i<=4;++i) {
        auto capture=second;
        capture.motion_from=t+(i-2)*20ms;
        capture.motion_to=capture.motion_from+20ms;
        capture.scene_dx=-40;
        scene.update(i,capture);
    }
    const auto now=t+65ms;
    const auto shift=scene.between(second.sequence,now);
    ASSERT_TRUE(shift.valid);
    const auto& shown=tracker.project(second,now,true,40,120,false,shift);
    ASSERT_EQ(shown.count,1u);
    EXPECT_FLOAT_EQ(shown.detections[0].bounds.x,105.F);
    EXPECT_FLOAT_EQ(second.detections[0].bounds.x,185.F);
    EXPECT_FALSE(scene.between(second.sequence,t+200ms).valid);
    auto cut=second;cut.motion_from=t+60ms;cut.motion_to=t+80ms;cut.scene_quality=0;
    scene.update(5,cut);
    EXPECT_FALSE(scene.between(second.sequence,t+80ms).valid);
}

TEST(MotionTracker, KeepsOlderBoxOnlyWhileTheDesktopConfirmsIdenticalPixels) {
    renderer::MotionTracker tracker;
    const auto t=Clock::time_point{}+1s;
    const auto detection=batch(1,t,100);
    const auto& still=tracker.project(detection,t+500ms,true,40,120,true,{},t+480ms);
    ASSERT_EQ(still.count,1u);
    EXPECT_FLOAT_EQ(still.detections[0].bounds.x,100.F);
    EXPECT_EQ(tracker.project(detection,t+650ms,true,40,120).count,0u);
}

TEST(MotionTracker, SoftensSmallDetectionJitterButAcceptsLargeChangesImmediately) {
    renderer::MotionTracker tracker;
    const auto t=Clock::time_point{}+1s;
    tracker.update(batch(1,t,100));
    tracker.update(batch(2,t+20ms,100));
    const auto noisy=batch(3,t+40ms,102);
    tracker.update(noisy);
    const auto at=t+60ms;
    EXPECT_LT(std::fabs(tracker.project(noisy,at,true,35,150).detections[0].bounds.x-100),1.F);
    EXPECT_FLOAT_EQ(tracker.project(noisy,at,false,35,150).detections[0].bounds.x,102);
    EXPECT_FLOAT_EQ(tracker.project(noisy,at,true,0,150).detections[0].bounds.x,102);
    const auto moved=batch(4,t+60ms,130);
    tracker.update(moved);
    EXPECT_GE(tracker.project(moved,t+80ms,true,35,150).detections[0].bounds.x,130);
}
