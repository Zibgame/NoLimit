#pragma once
#include <NoLimit/Core/Types.hpp>
namespace nolimit::profiling {
struct Snapshot {
    double fps{}, inference_fps{}, frame_ms{}, render_cpu_ms{}, capture_ms{}, inference_ms{}, frame_age_ms{};
    double queue_ms{},preprocess_ms{},run_ms{},postprocess_ms{},latency_p50_ms{},latency_p95_ms{};
    double scene_motion_ms{},scene_quality{};
    double cpu_percent{-1},ram_mb{-1},vram_mb{-1},vram_budget_mb{-1};
};
class Metrics final {
public:
    void record(Clock::time_point now, double render_cpu_ms) noexcept;
    void set_pipeline(const DetectionBatch& batch, Clock::time_point now) noexcept;
    [[nodiscard]] const Snapshot& snapshot() const noexcept { return snapshot_; }
private:
    Clock::time_point previous_{};
    Snapshot snapshot_{};
    std::uint64_t last_sequence_{};
    Clock::time_point last_completed_{};
    std::array<double,256> ages_{};std::size_t age_count_{},age_cursor_{};
    Clock::time_point last_resources_{};std::uint64_t last_cpu_ticks_{};
};
}
