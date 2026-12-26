#pragma once
#include <NoLimit/Aiming/AimSettings.hpp>
#include <NoLimit/Core/Types.hpp>
#include <NoLimit/Humanization/Primitives.hpp>
#include <algorithm>
#include <cmath>

namespace nolimit::aiming {
[[nodiscard]] inline bool click_box_contains(const Detection& detection,int target,int head_class,
                                              double x,double y,int center_percent=100,SceneShift shift={}) noexcept {
    const bool is_head=head_class>=0 && detection.class_id==head_class;
    const bool selected=target==0 || (target==1 && !is_head) || (target==2 && is_head);
    const auto& box=detection.bounds;
    const double center_x=box.x+box.width*.5+(shift.valid?shift.x:0);
    const double center_y=box.y+box.height*.5+(shift.valid?shift.y:0);
    const double half_fraction=std::clamp(center_percent,10,100)*.005;
    return selected && box.width>0 && box.height>0 &&
        std::abs(x-center_x)<=box.width*half_fraction && std::abs(y-center_y)<=box.height*half_fraction;
}

class ClickManagement final {
public:
    template<class Send>
    void reset(Send&& send) noexcept {
        ready_at_=-1;
        tapped_=false;
        release(send);
    }

    template<class Send>
    void update(const AimSettings& settings, bool armed, bool on_box, bool button_free,
                double now, Send&& send) noexcept {
        if(!settings.click_management_enabled || !armed || !on_box) {
            reset(send);
            return;
        }
        if(tap_mode_!=settings.click_tap_on_entry) {
            const bool was_pressed=pressed_>=0;
            reset(send);
            tap_mode_=settings.click_tap_on_entry;
            if(was_pressed)return;
        }
        if(pressed_>=0) {
            if(cancelling_ || pressed_!=settings.click_button || (tap_mode_ && now>=release_at_))
                release(send);
            return;
        }
        if(!button_free) {
            ready_at_=-1;
            if(tap_mode_)tapped_=true;
            return;
        }
        if(tap_mode_ && tapped_)return;
        if(ready_at_<0 || scheduled_button_!=settings.click_button) {
            const auto variation=(2.0*random_.next()-1.0)*settings.click_delay_variation_ms;
            ready_at_=now+std::max(0.0,settings.click_delay_ms+variation);
            scheduled_button_=settings.click_button;
        }
        if(now>=ready_at_ && send(static_cast<unsigned>(scheduled_button_),true)) {
            pressed_=scheduled_button_;
            ready_at_=-1;
            if(tap_mode_) {
                constexpr double tap_ms=40;
                tapped_=true;
                release_at_=now+tap_ms;
            }
            ++clicks_;
        }
    }

    [[nodiscard]] int pressed() const noexcept {return pressed_;}
    [[nodiscard]] bool assists_aim(const AimSettings& settings) const noexcept {
        return settings.enabled && settings.click_management_enabled && settings.click_aim_assist &&
            pressed_>=0 && pressed_==settings.click_button && !cancelling_;
    }
    [[nodiscard]] std::uint64_t clicks() const noexcept {return clicks_;}
    [[nodiscard]] bool waiting_for_reentry() const noexcept {return tap_mode_ && tapped_;}

private:
    template<class Send>
    void release(Send& send) noexcept {
        if(pressed_<0)return;
        cancelling_=true;
        if(send(static_cast<unsigned>(pressed_),false)) {
            pressed_=-1;
            cancelling_=false;
        }
    }
    humanization::RandomSource random_;
    double ready_at_{-1},release_at_{};
    int scheduled_button_{},pressed_{-1};
    bool cancelling_{},tap_mode_{},tapped_{};
    std::uint64_t clicks_{};
};
}
