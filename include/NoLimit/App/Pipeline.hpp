#pragma once
#include <NoLimit/Core/LatestMailbox.hpp>
#include <NoLimit/Core/Types.hpp>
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
                      std::unique_ptr<inference::IDetector> detector = std::make_unique<inference::DemoDetector>());
    ~Pipeline();
    Pipeline(const Pipeline&) = delete;
    Pipeline& operator=(const Pipeline&) = delete;
    bool latest(DetectionBatch& batch);
    void check_error() const;
    [[nodiscard]] bool eof() const noexcept { return eof_.load(); }
    [[nodiscard]] std::uint64_t captured() const noexcept { return captured_.load(); }
    [[nodiscard]] std::uint64_t inferred() const noexcept { return inferred_.load(); }
    [[nodiscard]] std::uint64_t dropped() const { return frames_.dropped(); }
private:
    void capture_loop(std::stop_token, const std::filesystem::path&);
    void inference_loop(std::stop_token);
    void fail() noexcept;
    LatestMailbox<Frame> frames_;
    LatestMailbox<DetectionBatch> results_;
    std::unique_ptr<inference::IDetector> detector_;
    std::atomic<bool> eof_{};
    std::atomic<std::uint64_t> captured_{}, inferred_{};
    mutable std::mutex error_mutex_;
    std::exception_ptr error_;
    std::jthread capture_thread_, inference_thread_; // destroyed before state
};
}
