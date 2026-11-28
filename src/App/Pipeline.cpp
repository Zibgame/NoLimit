#include <NoLimit/App/Pipeline.hpp>
#include <NoLimit/Capture/IFrameSource.hpp>
#include <NoLimit/Core/Windows.hpp>
namespace nolimit::app {
Pipeline::Pipeline(std::filesystem::path path, std::unique_ptr<inference::IDetector> detector)
    : detector_(std::move(detector)) {
    if (!detector_) throw std::invalid_argument("Pipeline requires a detector");
    capture_thread_=std::jthread([this,path=std::move(path)](std::stop_token stop){ capture_loop(stop,path); });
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
void Pipeline::capture_loop(const std::stop_token stop, const std::filesystem::path& path) {
    try {
        ComApartment apartment;
        auto source=capture::make_source(path);
        Frame frame;
        std::uint64_t sequence=0;
        const auto epoch=Clock::now();
        std::chrono::nanoseconds origin{};
        std::mutex pacing_mutex;
        std::condition_variable_any pacing;
        std::unique_lock pacing_lock(pacing_mutex);
        while(!stop.stop_requested()) {
            const auto start=Clock::now();
            if(!source->read(frame)) { eof_.store(true); break; }
            const double capture_ms=milliseconds(Clock::now()-start);
            if(sequence==0) origin=frame.media_time;
            const auto due=epoch+(frame.media_time-origin);
            pacing.wait_until(pacing_lock,stop,due,[]{return false;});
            if(stop.stop_requested()) break;
            frame.captured=Clock::now(); frame.sequence=++sequence;
            frame.capture_ms=capture_ms;
            frames_.publish(frame);
            captured_.store(sequence);
        }
    } catch(...) { fail(); }
}
void Pipeline::inference_loop(const std::stop_token stop) {
    try {
        Frame frame;
        DetectionBatch batch;
        while(frames_.consume(frame,stop)) {
            if(stop.stop_requested()) break;
            const auto start=Clock::now();
            batch.count=0;
            detector_->detect(frame,batch);
            if(batch.count>max_detections) throw std::runtime_error("Detector exceeded result capacity");
            batch.sequence=frame.sequence;
            batch.width=frame.width; batch.height=frame.height;
            batch.captured=frame.captured;
            batch.completed=Clock::now();
            batch.inference_ms=milliseconds(batch.completed-start);
            batch.capture_ms=frame.capture_ms;
            results_.publish(batch); inferred_.fetch_add(1);
        }
    } catch(...) { fail(); }
}
}
