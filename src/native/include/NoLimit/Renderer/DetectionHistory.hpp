#pragma once
#include <NoLimit/Core/Types.hpp>
namespace nolimit::renderer {
// Display-only grace period for a completely missed batch. No motion prediction,
// no coordinate smoothing and no extension when another empty batch arrives.
class DetectionHistory final {
public:
    void reset() noexcept {latest_={};last_nonempty_={};}
    void update(const DetectionBatch& batch) noexcept {
        const bool same=latest_.width==batch.width && latest_.height==batch.height &&
            latest_.desktop==batch.desktop && latest_.desktop_left==batch.desktop_left &&
            latest_.desktop_top==batch.desktop_top;
        if(!same)last_nonempty_={};
        latest_=batch;
        if(batch.count)last_nonempty_=batch;
    }
    [[nodiscard]] const DetectionBatch& visible(Clock::time_point now,int hold_ms) const noexcept {
        if(latest_.count || hold_ms<=0 || !last_nonempty_.count)return latest_;
        if(now>=last_nonempty_.completed &&
           now-last_nonempty_.completed<=std::chrono::milliseconds(hold_ms))return last_nonempty_;
        return latest_;
    }
private:
    DetectionBatch latest_,last_nonempty_;
};
}
