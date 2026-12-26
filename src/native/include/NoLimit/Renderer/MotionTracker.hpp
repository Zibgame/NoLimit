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
        const bool same_geometry=previous_.desktop==batch.desktop &&
            previous_.width==batch.width && previous_.height==batch.height &&
            previous_.desktop_left==batch.desktop_left && previous_.desktop_top==batch.desktop_top;
        if(!batch.count) {
            // DetectionHistory may still show the last nonempty result during a brief miss.
            // Keep its velocity available without extending the configured hold time.
            if(!same_geometry || dt<0 || dt>.2) reset();
            return;
        }
        if(dt>=.005 && dt<=.2 && same_geometry) {
            const bool measured=batch.motion_from==previous_.captured && batch.motion_to==batch.captured &&
                batch.scene_quality>=.35F && std::isfinite(batch.scene_dx) && std::isfinite(batch.scene_dy);
            for(std::size_t i=0;i<batch.count;++i) {
                const auto& d=batch.detections[i];const auto& a=d.bounds;std::size_t best=max_detections;float cost=2.25F;
                for(std::size_t j=0;j<previous_.count;++j) {
                    const auto& old=previous_.detections[j];if(used[j] || old.class_id!=d.class_id)continue;
                    const auto& b=old.bounds;
                    if(a.width<std::max(1.0F,b.width)*.4F || a.width>b.width*2.5F || a.height<b.height*.4F || a.height>b.height*2.5F)continue;
                    const auto& prior=velocity_[j];
                    const float dx=a.x+a.width*.5F-b.x-b.width*.5F-
                        (measured?batch.scene_dx+prior.relative_x*static_cast<float>(dt):prior.x*static_cast<float>(dt));
                    const float dy=a.y+a.height*.5F-b.y-b.height*.5F-
                        (measured?batch.scene_dy+prior.relative_y*static_cast<float>(dt):prior.y*static_cast<float>(dt));
                    const float score=(dx*dx+dy*dy)/std::max(100.0F,b.width*b.width+b.height*b.height);
                    if(score<cost){cost=score;best=j;}
                }
                if(best!=max_detections) {
                    used[best]=true;const auto& b=previous_.detections[best].bounds;
                    const float vx=(a.x+a.width*.5F-b.x-b.width*.5F)/static_cast<float>(dt);
                    const float vy=(a.y+a.height*.5F-b.y-b.height*.5F)/static_cast<float>(dt);
                    const auto& prior=velocity_[best];
                    const float residual_x=(vx-prior.x)*static_cast<float>(dt);
                    const float residual_y=(vy-prior.y)*static_cast<float>(dt);
                    const float jitter_limit=std::clamp(.08F*std::min(a.width,a.height),1.0F,4.0F);
                    const bool small_update=prior.valid && dt<=.075 &&
                        std::hypot(residual_x,residual_y)<=jitter_limit;
                    const float weight=small_update?.15F:
                        (prior.valid && vx*prior.x+vy*prior.y>=0?.7F:1.0F);
                    next[i]={std::clamp(weight*vx+(1-weight)*prior.x,-10000.0F,10000.0F),
                             std::clamp(weight*vy+(1-weight)*prior.y,-10000.0F,10000.0F),
                             small_update?-.75F*residual_x:0.0F,
                             small_update?-.75F*residual_y:0.0F,true};
                    if(measured) {
                        next[i].relative_x=vx-batch.scene_dx/static_cast<float>(dt);
                        next[i].relative_y=vy-batch.scene_dy/static_cast<float>(dt);
                    }
                }
            }
        }
        previous_=batch;velocity_=next;
    }
    const DetectionBatch& project(const DetectionBatch& shown,Clock::time_point now,bool enabled,int horizon_ms,int stale_ms,
                                  bool unchanged=false,SceneShift shift={},Clock::time_point verified={}) noexcept {
        projected_=shown;
        if(!shown.sequence || shown.captured==Clock::time_point{})return projected_;
        const double age=std::max(0.0,milliseconds(now-shown.captured));
        const auto evidence=verified<=now ? std::max(verified,shown.captured) : shown.captured;
        if(milliseconds(now-evidence)>stale_ms){projected_.count=0;return projected_;}
        // A quiet capture suppresses drift but cannot refresh an old detection.
        // A stalled producer can also stop delivering new desktop images.
        if(unchanged)return projected_;
        if(!enabled || horizon_ms<=0)return projected_;
        if(shift.valid) {
            const float dt=static_cast<float>(std::min(age,static_cast<double>(horizon_ms))*.001);
            std::size_t visible=0;
            for(std::size_t i=0;i<projected_.count;++i) {
                auto detection=projected_.detections[i];
                auto& b=detection.bounds;
                b.x+=shift.x;
                b.y+=shift.y;
                if(shown.sequence==previous_.sequence) {
                    // The detector velocity already includes camera translation.
                    // Add only residual object movement to the measured scene shift.
                    const auto& motion=velocity_[i];
                    const float limit=.25F*std::min(b.width,b.height);
                    b.x+=std::clamp(motion.relative_x*dt,-limit,limit);
                    b.y+=std::clamp(motion.relative_y*dt,-limit,limit);
                }
                if(b.x+b.width>0 && b.y+b.height>0 && b.x<shown.width && b.y<shown.height)
                    projected_.detections[visible++]=detection;
            }
            projected_.count=visible;
            return projected_;
        }
        if(shown.sequence!=previous_.sequence)return projected_;
        const float dt=static_cast<float>(std::min(age,static_cast<double>(horizon_ms))*.001);
        // Consume each new result immediately and briefly soften only its sub-box correction.
        const float blend=static_cast<float>(std::clamp(1.0-milliseconds(now-shown.completed)/24.0,0.0,1.0));
        for(std::size_t i=0;i<projected_.count;++i)if(velocity_[i].valid) {
            auto& b=projected_.detections[i].bounds;
            const float max_offset=std::min(80.0F,.5F*std::hypot(b.width,b.height));
            const auto& motion=velocity_[i];
            float dx=motion.x*dt+motion.correction_x*blend;
            float dy=motion.y*dt+motion.correction_y*blend;
            const float offset=std::hypot(dx,dy);if(offset>max_offset){dx*=max_offset/offset;dy*=max_offset/offset;}
            b.x=std::clamp(b.x+dx,0.0F,std::max(0.0F,static_cast<float>(shown.width)-b.width));
            b.y=std::clamp(b.y+dy,0.0F,std::max(0.0F,static_cast<float>(shown.height)-b.height));
        }
        return projected_;
    }
private:
    struct Velocity {float x{},y{},correction_x{},correction_y{};bool valid{};float relative_x{},relative_y{};};
    DetectionBatch previous_,projected_;
    std::array<Velocity,max_detections> velocity_{};
};
}
