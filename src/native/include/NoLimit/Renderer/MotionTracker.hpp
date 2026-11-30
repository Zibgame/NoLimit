#pragma once
#include <NoLimit/Core/Types.hpp>
#include <algorithm>
#include <cmath>

namespace nolimit::renderer {
// Display prediction only: never changes the detector output or drives input.
class MotionTracker final {
public:
    void reset() noexcept {previous_={};velocity_={};}
    void update(const DetectionBatch& batch) noexcept {
        std::array<Velocity,max_detections> next{};std::array<bool,max_detections> used{};
        const double dt=std::chrono::duration<double>(batch.captured-previous_.captured).count();
        if(dt>=.005 && dt<=.2 && previous_.width==batch.width && previous_.height==batch.height &&
           previous_.desktop_left==batch.desktop_left && previous_.desktop_top==batch.desktop_top) {
            for(std::size_t i=0;i<batch.count;++i) {
                const auto& d=batch.detections[i];const auto& a=d.bounds;std::size_t best=max_detections;float cost=2.25F;
                for(std::size_t j=0;j<previous_.count;++j) {
                    const auto& old=previous_.detections[j];if(used[j] || old.class_id!=d.class_id)continue;
                    const auto& b=old.bounds;
                    if(a.width<std::max(1.0F,b.width)*.4F || a.width>b.width*2.5F || a.height<b.height*.4F || a.height>b.height*2.5F)continue;
                    const float dx=a.x+a.width*.5F-b.x-b.width*.5F-velocity_[j].x*static_cast<float>(dt);
                    const float dy=a.y+a.height*.5F-b.y-b.height*.5F-velocity_[j].y*static_cast<float>(dt);
                    const float score=(dx*dx+dy*dy)/std::max(100.0F,b.width*b.width+b.height*b.height);
                    if(score<cost){cost=score;best=j;}
                }
                if(best!=max_detections) {
                    used[best]=true;const auto& b=previous_.detections[best].bounds;
                    const float vx=(a.x+a.width*.5F-b.x-b.width*.5F)/static_cast<float>(dt);
                    const float vy=(a.y+a.height*.5F-b.y-b.height*.5F)/static_cast<float>(dt);
                    const float weight=velocity_[best].valid && vx*velocity_[best].x+vy*velocity_[best].y>=0?.7F:1.0F;
                    next[i]={std::clamp(weight*vx+(1-weight)*velocity_[best].x,-10000.0F,10000.0F),
                             std::clamp(weight*vy+(1-weight)*velocity_[best].y,-10000.0F,10000.0F),true};
                }
            }
        }
        previous_=batch;velocity_=next;
    }
    const DetectionBatch& project(const DetectionBatch& shown,Clock::time_point now,bool enabled,int horizon_ms,int stale_ms,bool unchanged=false) noexcept {
        projected_=shown;
        if(!shown.sequence || shown.captured==Clock::time_point{})return projected_;
        const double age=std::max(0.0,milliseconds(now-shown.captured));
        // A DXGI timeout confirms these exact pixels are still current. Keep raw
        // boxes without drifting prediction or recomputing the neural network.
        if(unchanged)return projected_;
        if(age>stale_ms){projected_.count=0;return projected_;}
        if(!enabled || shown.sequence!=previous_.sequence)return projected_;
        const float dt=static_cast<float>(std::min(age,static_cast<double>(horizon_ms))*.001);
        for(std::size_t i=0;i<projected_.count;++i)if(velocity_[i].valid) {
            auto& b=projected_.detections[i].bounds;
            const float max_offset=std::min(80.0F,.5F*std::hypot(b.width,b.height));
            float dx=velocity_[i].x*dt,dy=velocity_[i].y*dt;
            const float offset=std::hypot(dx,dy);if(offset>max_offset){dx*=max_offset/offset;dy*=max_offset/offset;}
            b.x=std::clamp(b.x+dx,0.0F,std::max(0.0F,static_cast<float>(shown.width)-b.width));
            b.y=std::clamp(b.y+dy,0.0F,std::max(0.0F,static_cast<float>(shown.height)-b.height));
        }
        return projected_;
    }
private:
    struct Velocity {float x{},y{};bool valid{};};
    DetectionBatch previous_,projected_;
    std::array<Velocity,max_detections> velocity_{};
};
}
