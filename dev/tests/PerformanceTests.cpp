#include <NoLimit/Inference/YoloDetector.hpp>
#include <NoLimit/Renderer/MotionTracker.hpp>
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
    EXPECT_EQ(tracker.project(current,time+500ms,true,40,150,true).count,1U);
    EXPECT_FLOAT_EQ(tracker.project(current,time+500ms,true,40,150,true).detections[0].bounds.x,120);
    current=batch(3,time+1s,180,1);tracker.update(current);
    EXPECT_FLOAT_EQ(tracker.project(current,time+1020ms,true,40,150).detections[0].bounds.x,180);
}
