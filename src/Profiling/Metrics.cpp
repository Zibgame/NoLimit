#include <NoLimit/Profiling/Metrics.hpp>
namespace nolimit::profiling {
void Metrics::record(const Clock::time_point now, const double cpu) noexcept {
    if (previous_ != Clock::time_point{}) {
        const double elapsed = milliseconds(now - previous_);
        snapshot_.frame_ms = elapsed;
        if (elapsed > 0.0) {
            const double fps = 1000.0 / elapsed;
            snapshot_.fps = snapshot_.fps == 0.0 ? fps : snapshot_.fps * 0.9 + fps * 0.1;
        }
    }
    previous_ = now;
    snapshot_.render_cpu_ms = cpu;
}
void Metrics::set_pipeline(const DetectionBatch& batch, const Clock::time_point now) noexcept {
    snapshot_.capture_ms = batch.capture_ms;
    snapshot_.inference_ms = batch.inference_ms;
    snapshot_.frame_age_ms = batch.captured == Clock::time_point{} ? 0.0 : milliseconds(now - batch.captured);
}
}
