#include <NoLimit/Aiming/AimingEngine.hpp>
#include <NoLimit/Aiming/Makcu.hpp>
#include <NoLimit/Core/Keybind.hpp>
#include <algorithm>
#include <optional>
namespace nolimit::aiming {
AimingEngine::~AimingEngine() {
    reset();
}
void AimingEngine::set_settings(const AimSettings& s) noexcept {
    settings_.store(s, std::memory_order_release);
}
AimSettings AimingEngine::get_settings() const noexcept {
    return settings_.load(std::memory_order_acquire);
}
void AimingEngine::reset() noexcept {
    controller_.reset();
    recoil_.reset();
    clicks_.reset([](unsigned button,bool down){return mouse::makcu_device().button(button,down);});
    click_status_=clicks_.pressed()>=0?"release-pending":"idle";
    aim_status_="waiting-keybind";
}
bool AimingEngine::update(const DetectionBatch& batch, const AimSettings& s, double x, double y,
                          int width, int height, int head, bool current_detections, bool capture_foreground,
                          std::span<const bool> aim_class_matches, bool selected_head,SceneShift click_shift) {
    set_settings(s);
    const std::string_view primary(s.aim_keybind), secondary(s.second_aim_keybind);
    const auto synthetic=synthetic_button_key();
    const bool manual_input=s.detection_area==1 || (x>=0 && x<width && y>=0 && y<height);
    const bool manual_aiming=manual_input && s.enabled && (input::binding_is_down(primary,synthetic)||input::binding_is_down(secondary,synthetic));
    const bool firing=manual_input && s.recoil_enabled && synthetic!=VK_LBUTTON && input::is_down("MouseLeft");
    const bool valid_button=s.click_button>=0 && s.click_button<static_cast<int>(input::mouse_button_names.size());
    const auto click_key=valid_button?input::mouse_button_names[s.click_button]:"";
    const auto click_vk=input::virtual_key(click_key);
    const bool output_held=valid_button && synthetic!=click_vk && input::is_down(click_key);
    const bool click_armed=s.click_management_enabled && valid_button && capture_foreground;
    const bool auto_body=s.enabled && s.auto_body_in_fov && !selected_head && s.detection_area!=3 && capture_foreground;
    const char* inactive_click_status=!s.click_management_enabled?"disabled":!capture_foreground?"display-inactive":
        "idle";
    if (!manual_aiming && !firing && !click_armed && !auto_body) {
        reset();
        if(clicks_.pressed()<0)click_status_=inactive_click_status;
        return false;
    }
    auto& device = mouse::makcu_device();
    if (!device.connected()) {
        reset();
        click_status_="device-disconnected";
        aim_status_="device-disconnected";
        return false;
    }
    const auto time=Clock::now();
    const double now=milliseconds(time.time_since_epoch());
    const double cx=width*.5,cy=height*.5;
    const bool fresh=click_armed && current_detections && batch.captured!=Clock::time_point{} &&
        time>=batch.captured && time-batch.captured<=std::chrono::milliseconds(150);
    const auto end=batch.detections.begin()+std::min(batch.count,batch.detections.size());
    const int click_zone=s.click_center_only?s.click_center_percent:100;
    const bool on_box=fresh && std::any_of(batch.detections.begin(),end,[&](const auto& detection){
        return click_box_contains(detection,s.click_target,head,cx,cy,click_zone,click_shift);
    });
    bool write_failed=false;
    clicks_.update(s,click_armed,on_box,!output_held,now,
        [&device,&write_failed](unsigned button,bool down){
            const bool sent=device.button(button,down);
            write_failed=!sent;
            return sent;
        });
    if(write_failed)click_status_="write-failed";
    else if(clicks_.pressed()>=0)click_status_="pressed";
    else if(!click_armed)click_status_=inactive_click_status;
    else if(output_held)click_status_="output-held";
    else if(s.click_target==2 && head<0)click_status_="no-head-class";
    else if(!fresh)click_status_="waiting-detection";
    else if(!on_box)click_status_=s.click_center_only?"outside-center":"outside-box";
    else click_status_=clicks_.waiting_for_reentry()?"waiting-reentry":"delay";
    AimCommand command;
    const bool click_aiming=manual_input && on_box && clicks_.assists_aim(s);
    if (manual_aiming || click_aiming || auto_body) {
        aim_status_="waiting-target";
        if(!batch.count)aim_status_="waiting-detection";
        else if(batch.captured!=Clock::time_point{} && time-batch.captured>std::chrono::milliseconds(150))
            aim_status_="stale-detection";
        int scene_direction = 0;
        bool diagonal = false;
        if (s.strafe_compensation && s.strafe_intensity > 0) {
            const auto held = [](int key) { return (GetAsyncKeyState(key) & 0x8000) != 0; };
            const bool left = held('A') || held('Q');
            const bool right = held('D');
            scene_direction = static_cast<int>(left) - static_cast<int>(right);
            diagonal = scene_direction != 0 && ((held('W') || held('Z')) != held('S'));
        }
        auto active=s;
        if(auto_body && !manual_aiming) {
            active.target_head=false;
            active.detection_area=1;
        }
        if(!manual_aiming && (auto_body || click_aiming))active.tremor_enabled=false;
        std::optional<DetectionBatch> filtered;
        if(s.aim_class_filter!=-1) {
            filtered.emplace(batch);
            filtered->count=0;
            for(std::size_t i=0;i<std::min({batch.count,aim_class_matches.size(),batch.detections.size()});++i)
                if(aim_class_matches[i])filtered->detections[filtered->count++]=batch.detections[i];
            if(s.aim_class_filter>=0)active.target_head=false;
            if(selected_head) {
                // A head-only selection uses the measured head box as the track.
                active.y_offset_pct_enabled=true;
                active.y_offset_pct=s.head_height_pct;
                active.aim_boundary=1;
                active.aim_tolerance=s.aim_tolerance_head;
                head=-1;
            }
        }
        command = controller_.step(filtered?*filtered:batch, active, x, y, width, height, head, now, scene_direction,
                                   diagonal);
        if(command.active)aim_status_="tracking";
    } else {
        controller_.reset();
        aim_status_="waiting-keybind";
    }
    // One owner of output: AimBuddy tracking takes priority over recoil dynamics.
    const auto recoil = recoil_.step(firing && !command.active, s, now);
    if (!command.active) {
        command.dx = recoil.first;
        command.dy = recoil.second;
    }
    // A virtual touch down/up is not a mouse click. Only relative motion crosses
    // this boundary; only a successfully written packet is recorded below.
    if ((command.dx || command.dy) && !device.move(command.dx, command.dy)) {
        reset();
        aim_status_="write-failed";
        return false;
    }
    if (command.dx || command.dy)
        controller_.record_applied(command.dx, command.dy,
                                   milliseconds(Clock::now().time_since_epoch()));
    return command.active;
}
} // namespace nolimit::aiming
