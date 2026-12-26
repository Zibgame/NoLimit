#pragma once
#include <NoLimit/Core/LatestMailbox.hpp>
#include <NoLimit/App/SceneMotionHistory.hpp>
#include <NoLimit/Core/Types.hpp>
#include <NoLimit/Core/Windows.hpp>
#include <NoLimit/Inference/IDetector.hpp>
#include <atomic>
#include <exception>
#include <filesystem>
#include <memory>
#include <thread>

namespace nolimit::app {
class Pipeline final {
public:
    explicit Pipeline(std::filesystem::path source,
                      std::unique_ptr<inference::IDetector> detector = std::make_unique<inference::DemoDetector>(), HMONITOR monitor=nullptr,
                      std::uint32_t center_crop=0);
    ~Pipeline();
    Pipeline(const Pipeline&) = delete;
    Pipeline& operator=(const Pipeline&) = delete;
    bool latest(DetectionBatch& batch);
    // Main-thread handoff after loading/warming a candidate detector. Capture
    // remains alive: DXGI permits only one duplication per output per process.
    void replace_detector(std::unique_ptr<inference::IDetector> detector);
    void check_error() const;
    [[nodiscard]] bool eof() const noexcept { return eof_.load(); }
    [[nodiscard]] std::uint64_t captured() const noexcept { return captured_.load(); }
    [[nodiscard]] std::uint64_t inferred() const noexcept { return inferred_.load(); }
    [[nodiscard]] std::uint64_t dropped() const { return frames_.dropped(); }
    [[nodiscard]] Clock::time_point scene_verified_at(std::uint64_t sequence,Clock::time_point now) const noexcept {
        if(!sequence || verified_sequence_.load()!=sequence)return {};
        const auto verified=Clock::time_point(Clock::duration(verified_time_.load()));
        if(verified_sequence_.load()!=sequence || now<verified || now-verified>=std::chrono::milliseconds(100))return {};
        return verified;
    }
    [[nodiscard]] SceneShift scene_shift(std::uint64_t sequence,Clock::time_point now) const {
        return scene_motion_.between(sequence,now);
    }
private:
    void capture_loop(std::stop_token, const std::filesystem::path&, HMONITOR);
    void inference_loop(std::stop_token, bool replay=false);
    void fail() noexcept;
    LatestMailbox<Frame> frames_;
    LatestMailbox<DetectionBatch> results_;
    std::unique_ptr<inference::IDetector> detector_;
    std::uint32_t center_crop_{};
    Frame inference_frame_; // accessed only by inference thread, or after join
    std::atomic<bool> eof_{};
    std::atomic<std::uint64_t> captured_{}, inferred_{};
    std::atomic<std::uint64_t> verified_sequence_{};
    std::atomic<Clock::duration::rep> verified_time_{};
    SceneMotionHistory scene_motion_;
    mutable std::mutex error_mutex_;
    std::exception_ptr error_;
    std::jthread capture_thread_, inference_thread_; // destroyed before state
};
}
