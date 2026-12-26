#pragma once
#include <NoLimit/Core/Types.hpp>
#include <cmath>
#include <mutex>

namespace nolimit::app {
// Store measured positions in sequence order so the renderer can compensate
// from the actual inference image, even when the inference mailbox dropped frames.
class SceneMotionHistory final {
public:
    void update(std::uint64_t sequence,const DetectionBatch& motion) {
        std::scoped_lock lock(mutex_);
        const auto previous=latest_;
        Entry next{sequence,motion.motion_to,previous.segment,previous.x,previous.y};
        if(previous.sequence+1==sequence && previous.captured==motion.motion_from &&
           previous.captured!=Clock::time_point{} && motion.motion_to>previous.captured &&
           motion.motion_to-previous.captured<=std::chrono::milliseconds(100) &&
           motion.scene_quality>=.35F && std::isfinite(motion.scene_dx) && std::isfinite(motion.scene_dy)) {
            next.x+=motion.scene_dx;
            next.y+=motion.scene_dy;
        } else {
            ++next.segment;
            next.x=next.y=0;
        }
        entries_[sequence%entries_.size()]=latest_=next;
    }

    [[nodiscard]] SceneShift between(std::uint64_t from,Clock::time_point now) const {
        if(!from)return {};
        std::scoped_lock lock(mutex_);
        const auto& base=entries_[from%entries_.size()];
        if(base.sequence!=from || base.segment!=latest_.segment ||
           latest_.captured==Clock::time_point{} || latest_.captured>now ||
           now-latest_.captured>std::chrono::milliseconds(80))return {};
        return {static_cast<float>(latest_.x-base.x),static_cast<float>(latest_.y-base.y),true};
    }

private:
    struct Entry {
        std::uint64_t sequence{};
        Clock::time_point captured{};
        std::uint64_t segment{};
        double x{},y{};
    };
    mutable std::mutex mutex_;
    std::array<Entry,128> entries_{};
    Entry latest_{};
};
}
