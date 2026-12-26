#include <NoLimit/App/Pipeline.hpp>
#include <NoLimit/App/SceneMotion.hpp>
#include <NoLimit/Capture/IFrameSource.hpp>
#include <NoLimit/Core/Windows.hpp>
#include <algorithm>
namespace nolimit::app {
Pipeline::Pipeline(std::filesystem::path path, std::unique_ptr<inference::IDetector> detector, HMONITOR monitor, std::uint32_t center_crop)
    : detector_(std::move(detector)), center_crop_(center_crop) {
    if (!detector_) throw std::invalid_argument("Pipeline requires a detector");
    capture_thread_=std::jthread([this,path=std::move(path),monitor](std::stop_token stop){ capture_loop(stop,path,monitor); });
    inference_thread_=std::jthread([this](std::stop_token stop){ inference_loop(stop); });
}
Pipeline::~Pipeline() {
    capture_thread_.request_stop(); inference_thread_.request_stop();
    if(capture_thread_.joinable()) capture_thread_.join();
    if(inference_thread_.joinable()) inference_thread_.join();
}
void Pipeline::fail() noexcept {
    std::scoped_lock lock(error_mutex_);
    if(!error_) error_=std::current_exception();
}
void Pipeline::check_error() const {
    std::scoped_lock lock(error_mutex_);
    if(error_) std::rethrow_exception(error_);
}
bool Pipeline::latest(DetectionBatch& batch) { check_error(); return results_.try_consume(batch); }
void Pipeline::replace_detector(std::unique_ptr<inference::IDetector> detector) {
    if(!detector)throw std::invalid_argument("Pipeline requires a detector");
    check_error();
    inference_thread_.request_stop();
    if(inference_thread_.joinable())inference_thread_.join();
    DetectionBatch discarded;results_.try_consume(discarded);
    detector_=std::move(detector);
    // Reprocess the last pixels even when DXGI only reports unchanged frames.
    // Prefer any newer image already waiting in the mailbox.
    inference_thread_=std::jthread([this](std::stop_token stop){inference_loop(stop,inference_frame_.width>0);});
}
void Pipeline::capture_loop(const std::stop_token stop, const std::filesystem::path& path, HMONITOR monitor) {
    try {
        ComApartment apartment;
        auto source=monitor ? capture::make_desktop_source(monitor,stop,capture::DesktopUpdates::with_heartbeat,center_crop_) : capture::make_source(path);
        Frame frame;
        SceneMotion capture_motion;
        DetectionBatch motion;
        std::uint64_t sequence=0;
        const auto epoch=Clock::now();
        std::chrono::nanoseconds origin{};
        std::mutex pacing_mutex;
        std::condition_variable_any pacing;
        std::unique_lock pacing_lock(pacing_mutex);
        while(!stop.stop_requested()) {
            const auto start=Clock::now();
            if(!source->read(frame)) { eof_.store(true); break; }
            if(frame.unchanged){verified_time_.store(Clock::now().time_since_epoch().count());verified_sequence_.store(sequence);continue;}
            verified_sequence_.store(0);
            const double capture_ms=milliseconds(Clock::now()-start);
            if(sequence==0) origin=frame.media_time;
            const auto due=epoch+(frame.media_time-origin);
            if(!monitor) pacing.wait_until(pacing_lock,stop,due,[]{return false;});
            if(stop.stop_requested()) break;
            if(!monitor) frame.captured=Clock::now();
            frame.sequence=++sequence;
            if(!monitor)frame.capture_ms=capture_ms;
            capture_motion.measure(frame,motion);
            scene_motion_.update(sequence,motion);
            frames_.publish(frame);
            captured_.store(sequence);
        }
    } catch(...) { fail(); }
}
void Pipeline::inference_loop(const std::stop_token stop, bool replay) {
    try {
        auto& frame=inference_frame_;
        DetectionBatch batch;
        SceneMotion scene_motion;
        while(replay || frames_.consume(frame,stop)) {
            if(replay){frames_.try_consume(frame);replay=false;}
            if(stop.stop_requested()) break;
            const auto start=Clock::now();
            batch.queue_ms=std::max(0.0,milliseconds(start-frame.captured)-frame.capture_ms);
            batch.count=0;batch.candidates=0;batch.best_score=0;
            detector_->detect(frame,batch);
            const auto detected=Clock::now();
            scene_motion.measure(frame,batch);
            if(batch.count>max_detections) throw std::runtime_error("Detector exceeded result capacity");
            batch.sequence=frame.sequence;batch.pointer_updates_skipped=frame.pointer_updates_skipped;
            batch.width=frame.width; batch.height=frame.height;
            batch.desktop=frame.desktop;batch.black=frame.black;
            batch.protected_content_masked=frame.desktop && frame.protected_content_masked;
            batch.desktop_left=frame.desktop_left;batch.desktop_top=frame.desktop_top;
            batch.captured=frame.captured;
            batch.completed=Clock::now();
            batch.inference_ms=milliseconds(detected-start);
            batch.capture_ms=frame.capture_ms;
            results_.publish(batch); inferred_.fetch_add(1);
        }
    } catch(...) { fail(); }
}
}
