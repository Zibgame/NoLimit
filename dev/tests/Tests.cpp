#include <NoLimit/Core/LatestMailbox.hpp>
#include <NoLimit/Core/Windows.hpp>
#include <NoLimit/Capture/IFrameSource.hpp>
#include <NoLimit/Inference/IDetector.hpp>
#include <NoLimit/Inference/YoloDetector.hpp>
#include <NoLimit/App/Pipeline.hpp>
#include <NoLimit/Profiling/Metrics.hpp>
#include <NoLimit/Renderer/Renderer.hpp>
#include <NoLimit/Renderer/Window.hpp>
#include <NoLimit/Renderer/Displays.hpp>
#include <NoLimit/Renderer/DetectionHistory.hpp>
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

TEST(Window, OverlayCoversMonitorAndRestoresWindowBounds) {
    renderer::Window window(800,600);
    RECT before{};ASSERT_TRUE(GetWindowRect(window.handle(),&before));
    window.set_mode(renderer::WindowMode::overlay);
    window.show();
    const auto deadline=Clock::now()+250ms;
    while(!(GetWindowLongPtrW(window.handle(),GWL_EXSTYLE)&WS_EX_TOPMOST) && Clock::now()<deadline) {
        ASSERT_TRUE(window.pump());std::this_thread::sleep_for(1ms);
    }
    EXPECT_TRUE(window.overlay());EXPECT_TRUE(window.click_through());
    MONITORINFO monitor{};monitor.cbSize=sizeof(monitor);
    ASSERT_TRUE(GetMonitorInfoW(MonitorFromWindow(window.handle(),MONITOR_DEFAULTTONEAREST),&monitor));
    RECT bounds{};ASSERT_TRUE(GetWindowRect(window.handle(),&bounds));
    EXPECT_EQ(bounds.left,monitor.rcMonitor.left);EXPECT_EQ(bounds.top,monitor.rcMonitor.top);
    EXPECT_EQ(bounds.right,monitor.rcMonitor.right);EXPECT_EQ(bounds.bottom,monitor.rcMonitor.bottom);
    RECT client{};ASSERT_TRUE(GetClientRect(window.handle(),&client));
    EXPECT_EQ(client.right,monitor.rcMonitor.right-monitor.rcMonitor.left);
    EXPECT_EQ(client.bottom,monitor.rcMonitor.bottom-monitor.rcMonitor.top);
    auto style=GetWindowLongPtrW(window.handle(),GWL_EXSTYLE);
    EXPECT_NE(style & WS_EX_TOPMOST,0);
    EXPECT_NE(style & WS_EX_LAYERED,0);
    EXPECT_NE(style & WS_EX_TRANSPARENT,0);
    EXPECT_NE(style & WS_EX_NOACTIVATE,0);
    window.set_always_on_top(false);
    ASSERT_TRUE(window.pump());
    style=GetWindowLongPtrW(window.handle(),GWL_EXSTYLE);
    EXPECT_EQ(style & WS_EX_TOPMOST,0);
    window.set_always_on_top(true);
    ASSERT_TRUE(window.pump());
    style=GetWindowLongPtrW(window.handle(),GWL_EXSTYLE);
    EXPECT_NE(style & WS_EX_TOPMOST,0);
    window.set_click_through(false);
    EXPECT_FALSE(window.click_through());
    ASSERT_TRUE(window.pump());
    style=GetWindowLongPtrW(window.handle(),GWL_EXSTYLE);
    EXPECT_NE(style & WS_EX_TOPMOST,0);
    EXPECT_EQ(style & WS_EX_TRANSPARENT,0);EXPECT_EQ(style & WS_EX_NOACTIVATE,0);
    window.set_mode(renderer::WindowMode::windowed);
    EXPECT_FALSE(window.overlay());EXPECT_FALSE(window.click_through());
    ASSERT_TRUE(GetWindowRect(window.handle(),&bounds));
    EXPECT_EQ(bounds.left,before.left);EXPECT_EQ(bounds.top,before.top);
    EXPECT_EQ(bounds.right,before.right);EXPECT_EQ(bounds.bottom,before.bottom);
    style=GetWindowLongPtrW(window.handle(),GWL_EXSTYLE);
    EXPECT_EQ(style & WS_EX_TOPMOST,0);EXPECT_EQ(style & WS_EX_LAYERED,0);
}

TEST(Yolo, LetterboxAndRgbPlanarNormalization) {
    using namespace inference;
    const auto t=letterbox(1920,1080,640,640);
    EXPECT_EQ(t.resized_width,640);EXPECT_EQ(t.resized_height,360);EXPECT_EQ(t.left,0);EXPECT_EQ(t.top,140);
    Frame image;image.width=2;image.height=1;
    image.bgra={0,0,255,255,255,0,0,255}; // red then blue
    std::array<float,12> input{};
    prepare_yolo_input(image,letterbox(2,1,2,2),input);
    EXPECT_FLOAT_EQ(input[0],1);EXPECT_FLOAT_EQ(input[1],0);
    EXPECT_FLOAT_EQ(input[8],0);EXPECT_FLOAT_EQ(input[9],1);
    EXPECT_NEAR(input[2],114.0F/255,1e-6);
}
TEST(Yolo, V5ObjectnessNmsClassAwarenessAndCoordinateRecovery) {
    using namespace inference;
    // Two overlapping predictions of class 0, another class, and a low combined score.
    const std::array<float,28> predictions{
        320,320,128,128,.9F,.9F,.1F,
        322,320,128,128,.8F,.9F,.1F,
        320,320,128,128,.9F,.1F,.9F,
        100,100,30,30,.8F,.4F,.1F};
    const std::array<std::int64_t,3> shape{1,4,7};
    YoloOptions options;options.format=YoloFormat::v5;
    YoloDecoder decoder(4);DetectionBatch result;
    decoder.decode(predictions,shape,options,letterbox(1920,1080,640,640),1920,1080,result);
    ASSERT_EQ(result.count,2U);
    EXPECT_NEAR(result.detections[0].confidence,.81,1e-6);
    EXPECT_NEAR(result.detections[0].bounds.x,768,1e-3);
    EXPECT_NEAR(result.detections[0].bounds.y,348,1e-3);
    EXPECT_NEAR(result.detections[0].bounds.width,384,1e-3);
    options.class_filter=1;
    decoder.decode(predictions,shape,options,letterbox(1920,1080,640,640),1920,1080,result);
    ASSERT_EQ(result.count,1U);EXPECT_EQ(result.detections[0].class_id,1);
}
TEST(Yolo, V8ChannelsFirstAndFinalXyxyFormats) {
    using namespace inference;
    YoloOptions options;options.format=YoloFormat::v8;
    const std::array<float,12> predictions{320,100,320,100,100,20,100,20,.9F,.1F,.1F,.8F};
    const std::array<std::int64_t,3> shape{1,6,2};
    YoloDecoder decoder(2);DetectionBatch result;
    decoder.decode(predictions,shape,options,letterbox(640,640,640,640),640,640,result);
    ASSERT_EQ(result.count,2U);EXPECT_EQ(result.detections[0].class_id,0);
    EXPECT_FLOAT_EQ(result.detections[0].bounds.x,270);
    options.format=YoloFormat::xyxy;
    const std::array<float,6> final_prediction{10,20,40,60,.9F,1};
    const std::array<std::int64_t,3> final_shape{1,1,6};
    decoder.decode(final_prediction,final_shape,options,letterbox(640,640,640,640),640,640,result);
    ASSERT_EQ(result.count,1U);EXPECT_FLOAT_EQ(result.detections[0].bounds.width,30);
    EXPECT_FLOAT_EQ(result.detections[0].bounds.height,40);
}
TEST(Yolo, IgnoredWinningClassDoesNotBecomeItsRunnerUp) {
    using namespace nolimit::inference;
    const std::array<float,7> data{320,320,100,100,0.8F,0.1F,0.9F};
    const std::array<std::int64_t,3> shape{1,7,1};
    YoloOptions options;YoloDecoder decoder(1);nolimit::DetectionBatch result;
    const auto transform=letterbox(640,640,640,640);
    decoder.decode(data,shape,options,transform,640,640,result);
    ASSERT_EQ(result.count,1);EXPECT_EQ(result.detections[0].class_id,2);
    options.ignored_class=2;
    decoder.decode(data,shape,options,transform,640,640,result);
    EXPECT_EQ(result.count,0);EXPECT_EQ(result.candidates,0);
    options.class_filter=0;
    decoder.decode(data,shape,options,transform,640,640,result);
    EXPECT_EQ(result.count,0);
}
TEST(Yolo, RejectsMalformedShapesAndInvalidInput) {
    using namespace inference;
    YoloOptions options;options.format=YoloFormat::v5;
    YoloDecoder decoder(1);DetectionBatch result;
    const std::array<float,6> data{};const std::array<std::int64_t,3> shape{1,2,6};
    EXPECT_THROW(decoder.decode(data,shape,options,letterbox(640,640,640,640),640,640,result),std::runtime_error);
    Frame empty;std::array<float,3> input{};
    EXPECT_THROW(prepare_yolo_input(empty,letterbox(1,1,1,1),input),std::invalid_argument);
    EXPECT_THROW((void)letterbox(0,640,640,640),std::invalid_argument);
    YoloOptions cpu;cpu.use_gpu=false;
    EXPECT_THROW(YoloDetector(std::filesystem::path(NOLIMIT_ASSETS_DIR)/L"identity.onnx",cpu),std::runtime_error);
}
TEST(Capture, DesktopDuplicationReadsMonitorAndCanStop) {
    ComApartment apartment;
    const auto monitor=MonitorFromPoint(POINT{0,0},MONITOR_DEFAULTTOPRIMARY);
    std::stop_source stop;
    auto source=capture::make_desktop_source(monitor,stop.get_token());
    std::jthread timeout([&](std::stop_token token) {
        std::mutex mutex;std::condition_variable_any wake;std::unique_lock lock(mutex);
        wake.wait_for(lock,token,2s,[]{return false;});if(!token.stop_requested())stop.request_stop();
    });
    Frame frame;ASSERT_TRUE(source->read(frame));
    ASSERT_GT(frame.width,0U);ASSERT_GT(frame.height,0U);
    EXPECT_TRUE(frame.desktop);
    EXPECT_EQ(frame.bgra.size(),static_cast<std::size_t>(frame.width)*frame.height*4);
    stop.request_stop();EXPECT_FALSE(source->read(frame));
}

TEST(Displays, SelectionPinsOverlayGeometryOnEveryMonitor) {
    const auto displays=renderer::enumerate_displays();
    ASSERT_FALSE(displays.empty());EXPECT_TRUE(displays.front().primary);
    renderer::Window window(800,600);
    window.set_mode(renderer::WindowMode::overlay);window.show();
    for(const auto& display:displays) {
        std::cout<<display.label<<" origin "<<display.bounds.left<<","<<display.bounds.top<<"\n";
        window.set_monitor(display.handle);ASSERT_TRUE(window.pump());
        EXPECT_EQ(window.monitor(),display.handle);
        RECT bounds{};ASSERT_TRUE(GetWindowRect(window.handle(),&bounds));
        EXPECT_EQ(bounds.left,display.bounds.left);EXPECT_EQ(bounds.top,display.bounds.top);
        EXPECT_EQ(bounds.right,display.bounds.right);EXPECT_EQ(bounds.bottom,display.bounds.bottom);
        window.set_click_through(false);window.set_click_through(true);
        ASSERT_TRUE(window.pump());ASSERT_TRUE(GetWindowRect(window.handle(),&bounds));
        EXPECT_EQ(bounds.left,display.bounds.left);EXPECT_EQ(bounds.top,display.bounds.top);
    }
}
TEST(DetectionHistory, BriefMissExpiresWithoutExtendingOnFurtherMisses) {
    renderer::DetectionHistory history;
    const auto start=Clock::time_point{}+1s;
    DetectionBatch batch;batch.width=1920;batch.height=1080;batch.desktop=true;
    batch.completed=start;batch.sequence=1;batch.count=1;
    batch.detections[0]={{100,200,30,40},.8F,0};
    history.update(batch);
    EXPECT_EQ(history.visible(start,80).count,1U);
    batch.count=0;batch.sequence=2;batch.completed=start+40ms;history.update(batch);
    EXPECT_EQ(history.visible(start+41ms,80).count,1U);
    EXPECT_EQ(history.visible(start+41ms,0).count,0U);
    batch.sequence=3;batch.completed=start+70ms;history.update(batch);
    EXPECT_EQ(history.visible(start+81ms,80).count,0U);
}
TEST(DetectionHistory, FreshBoxesAreImmediateAndMonitorSwitchClearsHistory) {
    renderer::DetectionHistory history;
    const auto start=Clock::time_point{}+1s;
    DetectionBatch batch;batch.width=1920;batch.height=1080;batch.desktop=true;
    batch.completed=start;batch.count=1;batch.detections[0]={{100,200,30,40},.8F,0};
    history.update(batch);batch.completed=start+30ms;batch.detections[0].bounds.x=500;
    history.update(batch);EXPECT_FLOAT_EQ(history.visible(start+30ms,80).detections[0].bounds.x,500);
    batch.desktop_left=1920;batch.count=0;history.update(batch);
    EXPECT_EQ(history.visible(start+31ms,80).count,0U);
    history.reset();EXPECT_EQ(history.visible(start+32ms,80).count,0U);
}
TEST(Yolo, ReportsScoresBelowThresholdAndStretchPreservesCoordinates) {
    using namespace inference;
    YoloOptions options;options.format=YoloFormat::v5;
    const std::array<float,7> prediction{320,320,128,128,.5F,.5F,.1F};
    const std::array<std::int64_t,3> shape{1,1,7};
    YoloDecoder decoder(1);DetectionBatch result;
    const auto transform=resize_transform(1920,1080,640,640,true);
    decoder.decode(prediction,shape,options,transform,1920,1080,result);
    EXPECT_EQ(result.count,0U);EXPECT_EQ(result.candidates,0U);EXPECT_FLOAT_EQ(result.best_score,.25F);
    options.confidence=.2F;
    decoder.decode(prediction,shape,options,transform,1920,1080,result);
    ASSERT_EQ(result.count,1U);EXPECT_EQ(result.candidates,1U);
    EXPECT_NEAR(result.detections[0].bounds.x,768,1e-3);
    EXPECT_NEAR(result.detections[0].bounds.y,432,1e-3);
    EXPECT_NEAR(result.detections[0].bounds.height,216,1e-3);
}
TEST(Profiling, InferenceCadenceDoesNotCountRepeatedRenderFrames) {
    profiling::Metrics metrics;const auto start=Clock::time_point{}+1s;
    DetectionBatch batch;batch.sequence=1;batch.completed=start;
    metrics.set_pipeline(batch,start);
    batch.sequence=2;batch.completed=start+40ms;metrics.set_pipeline(batch,start+40ms);
    EXPECT_DOUBLE_EQ(metrics.snapshot().inference_fps,25);
    metrics.set_pipeline(batch,start+41ms);metrics.set_pipeline(batch,start+42ms);
    EXPECT_DOUBLE_EQ(metrics.snapshot().inference_fps,25);
    batch.sequence=1;batch.completed=start+100ms;metrics.set_pipeline(batch,start+100ms);
    EXPECT_DOUBLE_EQ(metrics.snapshot().inference_fps,0);
}
#ifdef NOLIMIT_TEST_MODEL
TEST(SuppliedModel, CpuAndGpuAgreeOnTheSameCapturedFrame) {
    ComApartment apartment;
    std::stop_source stop;
    auto source=capture::make_desktop_source(MonitorFromPoint(POINT{0,0},MONITOR_DEFAULTTOPRIMARY),stop.get_token());
    std::jthread timeout([&](std::stop_token token) {
        std::mutex mutex;std::condition_variable_any wake;std::unique_lock lock(mutex);
        wake.wait_for(lock,token,2s,[]{return false;});if(!token.stop_requested())stop.request_stop();
    });
    Frame frame;ASSERT_TRUE(source->read(frame));
    inference::YoloOptions options;options.format=inference::YoloFormat::v5;options.use_gpu=false;
    inference::YoloDetector cpu(std::filesystem::path(NOLIMIT_TEST_MODEL),options);
    options.use_gpu=true;inference::YoloDetector gpu(std::filesystem::path(NOLIMIT_TEST_MODEL),options);
    DetectionBatch reference,actual;
    cpu.detect(frame,reference);gpu.detect(frame,actual);
    EXPECT_NEAR(reference.best_score,actual.best_score,.02);
    for(std::size_t i=0;i<reference.count;++i) {
        const auto& a=reference.detections[i];
        if(a.confidence<.6F)continue;
        bool matched=false;
        for(std::size_t j=0;j<actual.count;++j) {
            const auto& b=actual.detections[j];if(a.class_id!=b.class_id)continue;
            const auto& x=a.bounds;const auto& y=b.bounds;
            const float w=std::max(0.0F,std::min(x.x+x.width,y.x+y.width)-std::max(x.x,y.x));
            const float h=std::max(0.0F,std::min(x.y+x.height,y.y+y.height)-std::max(x.y,y.y));
            const float intersection=w*h,area=x.width*x.height+y.width*y.height-intersection;
            if(area>0 && intersection/area>.8F){matched=true;break;}
        }
        EXPECT_TRUE(matched);
    }
    std::cout<<"CPU max="<<reference.best_score<<" GPU max="<<actual.best_score<<"\n";
}
#endif

TEST(Displays, LiveCaptureWaitForUnavailableOutputCanBeCancelled) {
    ComApartment apartment;
    std::stop_source stop;
    auto source=capture::make_desktop_source(nullptr,stop.get_token(),capture::DesktopUpdates::with_heartbeat);
    std::jthread cancel([&] {
        std::this_thread::sleep_for(150ms);
        stop.request_stop();
    });
    Frame frame;
    EXPECT_FALSE(source->read(frame));
    EXPECT_TRUE(stop.stop_requested());
}

TEST(Displays, CompositedPixelsAlignWithCaptureOnLandscapeAndPortrait) {
    ComApartment apartment;
    const auto displays=renderer::enumerate_displays();
    renderer::Window window(800,600,renderer::WindowMode::overlay);
    renderer::Renderer renderer(window.handle(),true);
    window.show();
    for(const auto& display:displays) {
        window.set_monitor(display.handle);ASSERT_TRUE(window.pump());
        std::stop_source stop;
        auto source=capture::make_desktop_source(display.handle,stop.get_token());
        std::jthread timeout([&](std::stop_token token) {
            std::mutex mutex;std::condition_variable_any wake;std::unique_lock lock(mutex);
            wake.wait_for(lock,token,3s,[]{return false;});if(!token.stop_requested())stop.request_stop();
        });
        bool matched=false;
        std::array<unsigned,3> red_rgb{},green_rgb{};
        bool masked=false;
        for(int attempt=0;attempt<20 && !stop.stop_requested();++attempt) {
            ASSERT_TRUE(renderer.begin_frame());
            const std::array<nolimit::Rectangle,2> probes{{
                {{16,16,80,80},{1,0,0,1},40},
                {{static_cast<float>(renderer.width()-100),static_cast<float>(renderer.height()-100),80,80},{0,1,0,1},40}
            }};
            renderer.draw_rectangles(probes);renderer.present();
            Frame frame;if(!source->read(frame))break;
            ASSERT_EQ(frame.width,static_cast<UINT>(display.bounds.right-display.bounds.left));
            ASSERT_EQ(frame.height,static_cast<UINT>(display.bounds.bottom-display.bounds.top));
            const auto red=(40U*frame.width+40U)*4;
            const auto green=(static_cast<std::size_t>(frame.height-60)*frame.width+frame.width-60)*4;
            red_rgb={frame.bgra[red+2],frame.bgra[red+1],frame.bgra[red]};
            green_rgb={frame.bgra[green+2],frame.bgra[green+1],frame.bgra[green]};
            masked=frame.protected_content_masked;
            matched=red_rgb[0]>220 && red_rgb[1]<40 && red_rgb[2]<40 &&
                green_rgb[1]>220 && green_rgb[0]<40 && green_rgb[2]<40;
            if(matched)break;
        }
        EXPECT_TRUE(matched) << display.label << " red RGB=" << ::testing::PrintToString(red_rgb)
            << " green RGB=" << ::testing::PrintToString(green_rgb) << " DXGI masked=" << masked;
    }
}

#ifdef NOLIMIT_TEST_KOVAAKS
TEST(SuppliedModel, KovaaksSegmentationExposesOnlyTargetClass) {
    ComApartment apartment;
    inference::YoloOptions options;options.use_gpu=false;
    inference::YoloDetector detector(std::filesystem::path(NOLIMIT_TEST_KOVAAKS),options);
    const auto info=detector.info();
    EXPECT_EQ(info.classes,1);EXPECT_EQ(info.input_width,640);EXPECT_EQ(info.input_height,640);
    ASSERT_EQ(info.output_shape.size(),3U);EXPECT_EQ(info.output_shape[1],37);
    Frame frame;frame.width=frame.height=640;frame.bgra.resize(640*640*4,114);
    DetectionBatch batch;detector.detect(frame,batch);detector.detect(frame,batch);
    for(std::size_t i=0;i<batch.count;++i)EXPECT_EQ(batch.detections[i].class_id,0);
}
#endif
