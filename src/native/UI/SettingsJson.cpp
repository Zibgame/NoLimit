#include "SettingsJson.hpp"
#include <NoLimit/Core/Keybind.hpp>
#include <nlohmann/json.hpp>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace nolimit::ui::settings_codec {
namespace {
using Json=nlohmann::json;
std::string hex_color(const Color& c) {
    char text[8]{};
    std::snprintf(text,sizeof(text),"#%02x%02x%02x",
        static_cast<unsigned>(std::lround(c.r*255)),static_cast<unsigned>(std::lround(c.g*255)),
        static_cast<unsigned>(std::lround(c.b*255)));
    return text;
}
Color parse_color(const Json& j,float alpha) {
    const auto value=j.get<std::string>();
    if(value.size()!=7 || value[0]!='#')throw std::invalid_argument("Couleur hexadecimale invalide");
    const auto channel=[&](std::size_t offset) {
        unsigned result=0;
        for(std::size_t i=offset;i<offset+2;++i) {
            const char c=value[i];
            const int n=c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:c>='A'&&c<='F'?c-'A'+10:-1;
            if(n<0)throw std::invalid_argument("Couleur hexadecimale invalide");
            result=result*16+static_cast<unsigned>(n);
        }
        return static_cast<float>(result)/255;
    };
    return {channel(1),channel(3),channel(5),alpha};
}
float number(const Json& j,const char* key,float min,float max) {
    const float value=j.at(key).get<float>();
    if(!std::isfinite(value) || value<min || value>max)throw std::invalid_argument(std::string("Valeur hors limites : ")+key);
    return value;
}
int integer(const Json& j,const char* key,int min,int max) {
    if(!j.at(key).is_number_integer())throw std::invalid_argument(std::string("Entier requis : ")+key);
    const auto value=j.at(key).get<std::int64_t>();
    if(value<min || value>max)throw std::invalid_argument(std::string("Valeur hors limites : ")+key);
    return static_cast<int>(value);
}
Json style_json(const BoxAppearance& s) {
    return {{"enabled",s.enabled},{"color",hex_color(s.color)},{"opacity",s.color.a},
        {"width",s.thickness},{"style",s.corners?"corners":"full"},{"rainbow",s.rainbow},
        {"speed",s.speed},{"filled",s.filled},{"fillOpacity",s.fill_opacity}};
}
BoxAppearance parse_style(const Json& j) {
    BoxAppearance s;s.enabled=j.at("enabled").get<bool>();s.color=parse_color(j.at("color"),number(j,"opacity",0,1));
    s.thickness=number(j,"width",1,6);const auto style=j.at("style").get<std::string>();
    if(style!="full" && style!="corners")throw std::invalid_argument("Style de box inconnu");
    s.corners=style=="corners";s.rainbow=j.at("rainbow").get<bool>();s.speed=number(j,"speed",.02F,2);
    s.filled=j.at("filled").get<bool>();s.fill_opacity=number(j,"fillOpacity",0,.5F);return s;
}
Json tiger_json(const aiming::AimSettings& t) {
    // Click settings are separate from the legacy autoFire flag.
    return {{"enabled",t.enabled},{"makcuPort",t.makcu_port},{"recoilEnabled",t.recoil_enabled},{"recoilVerticalSpeed",t.recoil_vertical_speed},{"recoilHorizontalSpeed",t.recoil_horizontal_speed},{"recoilLeftLimit",t.recoil_left_limit},{"recoilRightLimit",t.recoil_right_limit},{"recoilLateralHz",t.recoil_lateral_hz},
        {"recoilHumanization",t.recoil_humanization},{"recoilSmoothingMs",t.recoil_smoothing_ms},{"recoilAccelerationMs",t.recoil_acceleration_ms},{"recoilDelayMs",t.recoil_delay_ms},{"bezierEnabled",t.bezier_enabled},{"bezierCurvature",t.bezier_curvature},{"bezierDurationMs",t.bezier_duration_ms},
        {"tremorEnabled",t.tremor_enabled},{"tremorAmplitudePx",t.tremor_amplitude_px},{"tremorFrequencyHz",t.tremor_frequency_hz},
        {"motionSmoothingEnabled",t.motion_smoothing_enabled},{"motionSmoothingMs",t.motion_smoothing_ms},
        {"transitionsEnabled",t.transitions_enabled},{"transitionMs",t.transition_ms},{"humanizationEnabled",t.humanization_enabled},{"humanizationRampMs",t.humanization_ramp_ms},{"autoFire",t.auto_fire},{"targetHead",t.target_head},
        {"trackTarget",t.track_target},{"aimFov",t.aim_fov_degrees},
        {"reactionTime",t.reaction_time_ms},{"skillLevel",t.skill_level},
        {"predictionTicks",t.prediction_ticks},{"predictionEnabled",t.prediction_enabled},
        {"aimKey",t.aim_key},{"smoothing",t.smoothing},
        {"hipfireFov",t.hipfire_fov},{"adsFov",t.ads_fov},
        {"adsMode",t.ads_mode},{"hitboxPadding",t.hitbox_padding},
        {"stickyAim",t.sticky_aim},{"preciseLock",t.precise_lock},{"preferReticleTarget",t.prefer_reticle_target},
        {"fastHandoff",t.fast_handoff},
        {"stickyThreshold",t.sticky_threshold},{"stickyGrace",t.sticky_grace},
        {"mouseMethod",t.mouse_method},{"movementPath",t.movement_path},
        {"mouseSensitivity",t.mouse_sensitivity},{"mouseJitter",t.mouse_jitter},
        {"speedCeiling",t.speed_ceiling},
        {"responsePct",t.response_pct},
        {"travelPct",t.travel_pct},
        {"pacingPct",t.pacing_pct},
        {"rampExponent",t.ramp_exponent},
        {"tremorStrength",t.tremor_strength},{"flickSpeed",t.flick_speed},{"snapStrength",t.snap_strength},{"snapSmoothing",t.snap_smoothing},{"cameraGain",t.camera_gain},
        {"strafeCompensation",t.strafe_compensation},{"strafeIntensity",t.strafe_intensity},
        {"strafeInverted",t.strafe_inverted},{"finishBriefAcquisition",t.finish_brief_acquisition},
        {"innerBoxEnabled",t.inner_box_enabled},{"innerBoxWidthPct",t.inner_box_width_pct},{"innerBoxDebug",t.inner_box_debug},
        {"aimTolerance",t.aim_tolerance},{"aimToleranceHead",t.aim_tolerance_head},
        {"headAimBoundary",t.head_aim_boundary},{"headHeightPct",t.head_height_pct},
        {"aimKeybind",t.aim_keybind},{"secondAimKeybind",t.second_aim_keybind},
        {"clickManagementEnabled",t.click_management_enabled},{"clickButton",t.click_button},
        {"clickDelayMs",t.click_delay_ms},
        {"clickDelayVariationMs",t.click_delay_variation_ms},
        {"clickTarget",t.click_target},{"clickTapOnEntry",t.click_tap_on_entry},{"clickAimAssist",t.click_aim_assist},
        {"clickCenterOnly",t.click_center_only},{"clickCenterPercent",t.click_center_percent},
        {"autoBodyInFov",t.auto_body_in_fov},
        {"aimClassFilter",t.aim_class_filter},
        {"detectionArea",t.detection_area},{"aimBoundary",t.aim_boundary},{"fovRadius",t.fov_radius},{"secondaryFovEnabled",t.secondary_fov_enabled},{"secondaryFovRadius",t.secondary_fov_radius},
        {"xOffsetPctEnabled",t.x_offset_pct_enabled},{"yOffsetPctEnabled",t.y_offset_pct_enabled},
        {"xOffset",t.x_offset},{"yOffset",t.y_offset},
        {"xOffsetPct",t.x_offset_pct},{"yOffsetPct",t.y_offset_pct}};
}
aiming::AimSettings parse_tiger(const Json& j) {
    aiming::AimSettings t;
    t.enabled=j.at("enabled").get<bool>();
    const auto port=j.at("makcuPort").get<std::string>();
    if(port!="Auto" && (port.size()<4 || port.size()>=sizeof(t.makcu_port) || !port.starts_with("COM") || !std::all_of(port.begin()+3,port.end(),[](char c){return c>='0'&&c<='9';})))throw std::invalid_argument("Port MAKCU invalide");
    std::memcpy(t.makcu_port,port.c_str(),port.size()+1);

    t.recoil_enabled=j.at("recoilEnabled").get<bool>();
    t.recoil_vertical_speed=number(j,"recoilVerticalSpeed",0,500);t.recoil_horizontal_speed=number(j,"recoilHorizontalSpeed",-100,100);
    t.recoil_left_limit=integer(j,"recoilLeftLimit",0,100);t.recoil_right_limit=integer(j,"recoilRightLimit",0,100);t.recoil_lateral_hz=number(j,"recoilLateralHz",.2F,12);
    t.recoil_humanization=number(j,"recoilHumanization",0,5);t.recoil_smoothing_ms=integer(j,"recoilSmoothingMs",0,50);
    t.recoil_acceleration_ms=integer(j,"recoilAccelerationMs",0,500);t.recoil_delay_ms=integer(j,"recoilDelayMs",0,1000);
    t.auto_fire=j.at("autoFire").get<bool>();
    t.target_head=j.at("targetHead").get<bool>();
    t.track_target=j.at("trackTarget").get<bool>();
    t.bezier_enabled=j.at("bezierEnabled").get<bool>();t.bezier_curvature=number(j,"bezierCurvature",0,.2F);t.bezier_duration_ms=integer(j,"bezierDurationMs",20,300);
    t.tremor_enabled=j.at("tremorEnabled").get<bool>();t.tremor_amplitude_px=number(j,"tremorAmplitudePx",0,1.5F);t.tremor_frequency_hz=number(j,"tremorFrequencyHz",1,20);
    t.motion_smoothing_enabled=j.at("motionSmoothingEnabled").get<bool>();t.motion_smoothing_ms=integer(j,"motionSmoothingMs",0,12);
    t.transitions_enabled=j.at("transitionsEnabled").get<bool>();t.transition_ms=integer(j,"transitionMs",10,120);
    t.strafe_compensation=j.at("strafeCompensation").get<bool>();
    t.strafe_inverted=j.value("strafeInverted",false);
    t.finish_brief_acquisition=j.value("finishBriefAcquisition",false);
    t.strafe_intensity=number(j,"strafeIntensity",0,1);
    t.humanization_enabled=j.at("humanizationEnabled").get<bool>();
    t.humanization_ramp_ms=integer(j,"humanizationRampMs",0,120);
    if(j.contains("speedCeiling")) t.speed_ceiling=integer(j,"speedCeiling",800,12800);
    if(j.contains("responsePct")) t.response_pct=integer(j,"responsePct",25,250);
    if(j.contains("travelPct")) t.travel_pct=integer(j,"travelPct",25,250);
    if(j.contains("pacingPct")) t.pacing_pct=integer(j,"pacingPct",25,300);
    if(j.contains("rampExponent")) t.ramp_exponent=integer(j,"rampExponent",25,300);
    t.aim_fov_degrees=number(j,"aimFov",1,180);
    t.reaction_time_ms=number(j,"reactionTime",0,500);
    t.skill_level=number(j,"skillLevel",0,1);
    t.prediction_ticks=number(j,"predictionTicks",0,20);
    t.prediction_enabled=j.at("predictionEnabled").get<bool>();
    t.aim_key=integer(j,"aimKey",0,2);
    t.smoothing=number(j,"smoothing",0,100);
    t.hipfire_fov=number(j,"hipfireFov",3,90);
    t.ads_fov=number(j,"adsFov",2,45);
    t.ads_mode=j.at("adsMode").get<bool>();
    t.hitbox_padding=number(j,"hitboxPadding",-20,20);
    t.sticky_aim=j.value("stickyAim",false);
    t.precise_lock=j.value("preciseLock",false);
    t.prefer_reticle_target=j.value("preferReticleTarget",true);
    t.fast_handoff=j.value("fastHandoff",true);
    t.sticky_threshold=integer(j,"stickyThreshold",0,100);
    t.sticky_grace=integer(j,"stickyGrace",0,300);
    t.mouse_method=1; // MAKCU uniquement
    t.movement_path=integer(j,"movementPath",0,2);
    t.mouse_sensitivity=number(j,"mouseSensitivity",0,2);
    t.mouse_jitter=integer(j,"mouseJitter",0,20);
    t.tremor_strength=integer(j,"tremorStrength",0,100);
    t.flick_speed=integer(j,"flickSpeed",0,100);t.snap_strength=integer(j,"snapStrength",0,100);t.snap_smoothing=integer(j,"snapSmoothing",0,100);t.camera_gain=number(j,"cameraGain",.1F,8);
    t.aim_tolerance=integer(j,"aimTolerance",0,100);
    t.inner_box_enabled=j.at("innerBoxEnabled").get<bool>();
    t.inner_box_width_pct=integer(j,"innerBoxWidthPct",10,100);
    t.inner_box_debug=j.at("innerBoxDebug").get<bool>();
    t.aim_tolerance_head=integer(j,"aimToleranceHead",0,100);
    t.head_aim_boundary=integer(j,"headAimBoundary",0,2);
    t.head_height_pct=integer(j,"headHeightPct",0,100);
    t.click_management_enabled=j.value("clickManagementEnabled",false);
    t.click_button=integer(j,"clickButton",0,4);
    t.click_delay_ms=integer(j,"clickDelayMs",0,5000);
    t.click_delay_variation_ms=integer(j,"clickDelayVariationMs",0,1000);
    t.click_target=integer(j,"clickTarget",0,2);
    t.click_tap_on_entry=j.value("clickTapOnEntry",false);
    t.click_aim_assist=j.value("clickAimAssist",false);
    t.click_center_only=j.value("clickCenterOnly",false);
    t.click_center_percent=j.contains("clickCenterPercent")?integer(j,"clickCenterPercent",10,100):50;
    t.auto_body_in_fov=j.value("autoBodyInFov",false);
    t.aim_class_filter=integer(j,"aimClassFilter",-3,9999);
    const auto binding=[&](const char* key,auto& destination) {
        const auto value=j.value(key,std::string{});
        if(value.size()>=sizeof(destination) || !input::valid_binding_list(value))
            throw std::invalid_argument(std::string("Touche non prise en charge : ")+key);
        std::memcpy(destination,value.c_str(),value.size()+1);
    };
    binding("aimKeybind",t.aim_keybind);binding("secondAimKeybind",t.second_aim_keybind);
    t.detection_area=integer(j,"detectionArea",0,3);
    t.aim_boundary=integer(j,"aimBoundary",0,2);
    t.fov_radius=integer(j,"fovRadius",10,2000);
    t.secondary_fov_enabled=j.at("secondaryFovEnabled").get<bool>();t.secondary_fov_radius=integer(j,"secondaryFovRadius",10,2000);
    t.x_offset_pct_enabled=j.value("xOffsetPctEnabled",false);
    t.y_offset_pct_enabled=j.value("yOffsetPctEnabled",false);
    t.x_offset=integer(j,"xOffset",-100,100);
    t.y_offset=integer(j,"yOffset",-100,100);
    t.x_offset_pct=integer(j,"xOffsetPct",0,100);
    t.y_offset_pct=integer(j,"yOffsetPct",0,100);
    return t;
}
} // namespace

Json settings_json(const WebSettings& s) {
    const auto& c=s.controls;
    auto heads=style_json(c.heads);heads["classId"]=c.head_class;
    auto boxes=style_json(c.boxes);boxes["classId"]=c.box_class;
        return {{"boxes",boxes},{"heads",heads},{"hud",{{"fps",c.show_fps},{"color",hex_color(c.fps_color)}}},
        {"detection",{{"confidence",c.confidence},{"iou",c.iou},{"classFilter",c.class_filter},
            {"format",c.format},{"cpu",c.cpu},{"stretch",c.stretch},{"holdMs",c.hold_ms},
            {"tracking",c.tracking},{"predictionMs",c.prediction_ms},{"staleMs",c.stale_ms},{"inputSize",c.input_size},{"captureSize",c.capture_size}}},
        {"tiger",tiger_json(c.tiger)},
        {"fov",{{"enabled",c.fov_enabled},{"radius",c.fov_radius},{"width",c.fov_thickness},
            {"color",hex_color(c.fov_color)},{"opacity",c.fov_color.a}}},
        {"overlay",{{"alwaysOnTop",c.always_on_top},{"shareInCapture",c.share_in_capture}}},
        {"capture",{{"monitor",c.monitor_index},{"mode",s.demo?"demo":s.screen?"screen":"file"},{"path",s.source_path}}},
        {"model",{{"path",s.model_path}}}};
}
static std::string local_path(const Json& j) {
    auto value=j.get<std::string>();
    if(value.size()>4096 || value.find('\0')!=std::string::npos || value.find('\n')!=std::string::npos)
        throw std::invalid_argument("Chemin local invalide");
    return value;
}
WebSettings parse_settings(const Json& j,std::size_t monitors) {
    WebSettings s;auto& c=s.controls;
    c.boxes=parse_style(j.at("boxes"));c.heads=parse_style(j.at("heads"));
    c.head_class=integer(j.at("heads"),"classId",-2,9999);
    c.box_class=integer(j.at("boxes"),"classId",-1,9999);
    c.show_fps=j.at("hud").at("fps").get<bool>();c.fps_color=parse_color(j.at("hud").at("color"),1);
    const auto& d=j.at("detection");c.confidence=number(d,"confidence",.01F,1);c.iou=number(d,"iou",0,1);
    c.class_filter=integer(d,"classFilter",-1,9999);c.format=integer(d,"format",0,2);
    c.input_size=integer(d,"inputSize",320,1280);c.capture_size=integer(d,"captureSize",0,2160);
    c.cpu=d.at("cpu").get<bool>();c.stretch=d.at("stretch").get<bool>();c.hold_ms=integer(d,"holdMs",0,200);
    c.tracking=d.at("tracking").get<bool>();c.prediction_ms=integer(d,"predictionMs",0,80);c.stale_ms=integer(d,"staleMs",50,500);
    const auto& f=j.at("fov");c.fov_enabled=f.at("enabled").get<bool>();c.fov_radius=number(f,"radius",10,2000);
    c.fov_thickness=number(f,"width",1,6);c.fov_color=parse_color(f.at("color"),number(f,"opacity",0,1));
    if(j.contains("overlay")) {
        const auto& overlay=j.at("overlay");
        c.always_on_top=overlay.value("alwaysOnTop",true);
        c.share_in_capture=overlay.value("shareInCapture",false);
    }
    const auto& capture=j.at("capture");
    c.monitor_index=integer(capture,"monitor",0,static_cast<int>(monitors)-1);
    const auto mode=capture.at("mode").get<std::string>();
    if(mode!="screen" && mode!="file" && mode!="demo")throw std::invalid_argument("Source inconnue");
    s.screen=mode=="screen";s.demo=mode=="demo";s.source_path=local_path(capture.at("path"));
    s.model_path=local_path(j.at("model").at("path"));
    if(j.contains("tiger"))c.tiger=parse_tiger(j.at("tiger"));
    return s;
}
void known_keys(const Json& patch,const Json& schema) {
    if(!patch.is_object())throw std::invalid_argument("Objet JSON requis");
    for(auto it=patch.begin();it!=patch.end();++it) {
        if(!schema.contains(it.key()))throw std::invalid_argument("Reglage inconnu : "+it.key());
        if(it.value().is_object())known_keys(it.value(),schema.at(it.key()));
        if(it.value().is_null())throw std::invalid_argument("Un reglage ne peut pas etre nul");
    }
}
} // namespace nolimit::ui::settings_codec
