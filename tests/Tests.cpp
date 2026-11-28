#include <NoLimit/Core/LatestMailbox.hpp>
#include <NoLimit/Core/Windows.hpp>
#include <NoLimit/Capture/IFrameSource.hpp>
#include <NoLimit/Inference/IDetector.hpp>
#include <NoLimit/App/Pipeline.hpp>
#include <NoLimit/Profiling/Metrics.hpp>
#include <NoLimit/Renderer/Renderer.hpp>
#include <NoLimit/Renderer/Window.hpp>
#include <gtest/gtest.h>
#include <atomic>
#include <future>
#include <thread>
using namespace nolimit;
using namespace std::chrono_literals;

TEST(Mailbox, KeepsNewestAndCountsOverwrites) {
    LatestMailbox<int> mailbox; int a=1,b=2,out=0;
    mailbox.publish(a);mailbox.publish(b);
    ASSERT_TRUE(mailbox.try_consume(out));EXPECT_EQ(out,2);
    EXPECT_EQ(mailbox.dropped(),1U);EXPECT_FALSE(mailbox.try_consume(out));
}
TEST(Mailbox, CancellationWakesBlockedConsumer) {
    LatestMailbox<int> mailbox;
    std::promise<bool> result;auto future=result.get_future();
    std::jthread worker([&](std::stop_token stop) { int out{};result.set_value(mailbox.consume(out,stop)); });
    worker.request_stop();
    ASSERT_EQ(future.wait_for(1s),std::future_status::ready);
    EXPECT_FALSE(future.get());
}
TEST(Mailbox, PreservesPayloadAcrossThreads) {
    struct Payload { std::uint64_t sequence{},check{}; };
    LatestMailbox<Payload> mailbox;
    std::jthread producer([&] { Payload p;for(std::uint64_t i=1;i<=10000;++i) {p={i,i^0xabcdef};mailbox.publish(p);} });
    Payload out;std::uint64_t last=0;
    const auto deadline=Clock::now()+2s;
    while(last<10000 && Clock::now()<deadline) {
        if(mailbox.try_consume(out)) { EXPECT_GT(out.sequence,last);EXPECT_EQ(out.check,out.sequence^0xabcdef);last=out.sequence; }
        else std::this_thread::yield();
    }
    EXPECT_EQ(last,10000U);
}
TEST(Profiling, ComputesDeterministicTiming) {
    profiling::Metrics metrics;const auto start=Clock::time_point{}+1s;
    metrics.record(start,1);metrics.record(start+20ms,2);
    EXPECT_DOUBLE_EQ(metrics.snapshot().fps,50);
    EXPECT_DOUBLE_EQ(metrics.snapshot().frame_ms,20);
    DetectionBatch batch;batch.captured=start;batch.capture_ms=2;batch.inference_ms=3;
    metrics.set_pipeline(batch,start+10ms);
    EXPECT_DOUBLE_EQ(metrics.snapshot().frame_age_ms,10);
    EXPECT_DOUBLE_EQ(metrics.snapshot().inference_ms,3);
}
TEST(Capture, WicLoadsRecordedBitmapAndReusesBuffer) {
    ComApartment apartment;
    auto source=capture::make_source(std::filesystem::path(NOLIMIT_ASSETS_DIR)/L"demo.bmp");
    Frame frame;ASSERT_TRUE(source->read(frame));
    EXPECT_EQ(frame.width,64U);EXPECT_EQ(frame.height,48U);
    ASSERT_EQ(frame.bgra.size(),64U*48*4);
    EXPECT_EQ(frame.bgra[2],200);EXPECT_EQ(frame.bgra[3],255);
    auto* data=frame.bgra.data();
    ASSERT_TRUE(source->read(frame));EXPECT_EQ(frame.bgra.data(),data);
    EXPECT_EQ(frame.media_time,33'333'333ns);
}
TEST(Capture, MissingSourceFailsExplicitly) {
    ComApartment apartment;
    EXPECT_THROW((void)capture::make_source(L"missing-input.png"),std::runtime_error);
    EXPECT_THROW((void)capture::make_source(L"missing-input.mp4"),std::runtime_error);
}
TEST(Detector, DemoUsesInputCoordinatesAndFixedCapacity) {
    inference::DemoDetector detector;Frame frame;frame.width=640;frame.height=480;
    DetectionBatch result;detector.detect(frame,result);
    ASSERT_EQ(result.count,2U);EXPECT_FLOAT_EQ(result.detections[0].bounds.x,64);
    EXPECT_FLOAT_EQ(result.detections[0].bounds.height,192);
}
TEST(OnnxRuntime, NativeLibraryLoadsAndRejectsInvalidModel) {
    inference::OnnxRuntime runtime;
    EXPECT_FALSE(runtime.version().empty());
    EXPECT_THROW(runtime.validate_model(L"missing-model.onnx"),std::exception);
}
TEST(Pipeline, RunsCaptureAndInferenceAndStopsCleanly) {
    app::Pipeline pipeline({});
    DetectionBatch result;
    const auto deadline=Clock::now()+2s;
    bool received=false;
    while(Clock::now()<deadline) {
        if(pipeline.latest(result)) {received=true;break;}
        std::this_thread::sleep_for(1ms);
    }
    ASSERT_TRUE(received);EXPECT_GT(result.sequence,0U);
    EXPECT_GE(result.completed,result.captured);EXPECT_EQ(result.width,640U);EXPECT_EQ(result.count,2U);
}
TEST(Pipeline, PropagatesWorkerFailure) {
    app::Pipeline pipeline(L"missing-source.png");
    bool failed=false;const auto deadline=Clock::now()+2s;
    while(Clock::now()<deadline) {
        try {pipeline.check_error();}catch(const std::runtime_error&) {failed=true;break;}
        std::this_thread::sleep_for(1ms);
    }
    EXPECT_TRUE(failed);
}
TEST(Renderer, WarpVerifiesAlphaRectangleClippingAndPremultiplication) {
    ComApartment apartment;renderer::Window window(640,480);
    renderer::Renderer renderer(window.handle(),true);
    ASSERT_TRUE(renderer.begin_frame());
    EXPECT_EQ(renderer.read_pixel(300,300)[3],0);
    const std::array<nolimit::Rectangle,2> rectangles{{
        {{10,10,80,60},{1,0,0,.5F},3},
        {{-10,100,30,40},{0,1,0,1},2}}};
    renderer.draw_rectangles(rectangles);
    const auto pixel=renderer.read_pixel(11,11);
    EXPECT_NEAR(pixel[2],128,1);EXPECT_NEAR(pixel[3],128,1);
    EXPECT_EQ(renderer.read_pixel(30,30)[3],0);
    EXPECT_EQ(renderer.read_pixel(0,100)[1],255);
    renderer.present();
}

TEST(Capture, MediaFoundationDecodesVideoTimestampsAndEndOfStream) {
    ComApartment apartment;
    auto source=capture::make_source(std::filesystem::path(NOLIMIT_ASSETS_DIR)/L"demo.mp4");
    Frame frame;
    std::chrono::nanoseconds previous{-1};
    unsigned count=0;
    while(source->read(frame)) {
        ASSERT_LT(count,20U);
        EXPECT_EQ(frame.width,64U);EXPECT_EQ(frame.height,48U);
        EXPECT_GT(frame.media_time,previous);previous=frame.media_time;
        ASSERT_EQ(frame.bgra.size(),64U*48*4);
        EXPECT_EQ(frame.bgra[3],255);
        if(count==0) { EXPECT_NEAR(frame.bgra[0],40,8);EXPECT_NEAR(frame.bgra[1],100,8);EXPECT_NEAR(frame.bgra[2],200,8); }
        ++count;
    }
    EXPECT_EQ(count,12U);
    EXPECT_FALSE(source->read(frame));
}
TEST(OnnxRuntime, OpensValidIdentityModel) {
    inference::OnnxRuntime runtime;
    EXPECT_NO_THROW(runtime.validate_model(std::filesystem::path(NOLIMIT_ASSETS_DIR)/L"identity.onnx"));
}
