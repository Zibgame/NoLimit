#pragma once
#include <NoLimit/Core/Types.hpp>
namespace nolimit::profiling {
struct Snapshot { double fps{}, frame_ms{}, render_cpu_ms{}, capture_ms{}, inference_ms{}, frame_age_ms{}; };
class Metrics final {
public:
    void record(Clock::time_point now, double render_cpu_ms) noexcept;
    void set_pipeline(const DetectionBatch& batch, Clock::time_point now) noexcept;
    [[nodiscard]] const Snapshot& snapshot() const noexcept { return snapshot_; }
private:
    Clock::time_point previous_{};
    Snapshot snapshot_{};
};
}
