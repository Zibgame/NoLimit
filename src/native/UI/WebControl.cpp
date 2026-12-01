#include <NoLimit/UI/WebControl.hpp>
#include <NoLimit/Core/Windows.hpp>
#include <NoLimit/Core/Keybind.hpp>
#include <NoLimit/Aiming/Makcu.hpp>
#include <httplib.h>
#include <nlohmann/json.hpp>
#include <bcrypt.h>
#include <cstring>
#include <atomic>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <mutex>
#include <sstream>
#include <thread>
#include <algorithm>

namespace nolimit::ui {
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
        {"stickyAim",t.sticky_aim},{"stickyThreshold",t.sticky_threshold},{"stickyGrace",t.sticky_grace},
        {"mouseMethod",t.mouse_method},{"movementPath",t.movement_path},
        {"mouseSensitivity",t.mouse_sensitivity},{"mouseJitter",t.mouse_jitter},
        {"tremorStrength",t.tremor_strength},{"flickSpeed",t.flick_speed},{"snapStrength",t.snap_strength},{"snapSmoothing",t.snap_smoothing},{"cameraGain",t.camera_gain},
        {"strafeCompensation",t.strafe_compensation},{"strafeIntensity",t.strafe_intensity},
        {"innerBoxEnabled",t.inner_box_enabled},{"innerBoxWidthPct",t.inner_box_width_pct},{"innerBoxDebug",t.inner_box_debug},
        {"aimTolerance",t.aim_tolerance},{"aimToleranceHead",t.aim_tolerance_head},
        {"headAimBoundary",t.head_aim_boundary},{"headHeightPct",t.head_height_pct},
        {"aimKeybind",t.aim_keybind},{"secondAimKeybind",t.second_aim_keybind},
        {"detectionArea",t.detection_area},{"aimBoundary",t.aim_boundary},{"fovRadius",t.fov_radius},{"secondaryFovEnabled",t.secondary_fov_enabled},{"secondaryFovRadius",t.secondary_fov_radius},
        {"xOffsetPctEnabled",t.x_offset_pct_enabled},{"yOffsetPctEnabled",t.y_offset_pct_enabled},
        {"xOffset",t.x_offset},{"yOffset",t.y_offset},
        {"xOffsetPct",t.x_offset_pct},{"yOffsetPct",t.y_offset_pct}};
}
aiming::AimSettings parse_tiger(const Json& j) {
    aiming::AimSettings t;
    t.enabled=j.at("enabled").get<bool>();
    const auto port=j.at("makcuPort").get<std::string>();
    if(port.size()<4 || port.size()>=sizeof(t.makcu_port) || !port.starts_with("COM") || !std::all_of(port.begin()+3,port.end(),[](char c){return c>='0'&&c<='9';}))throw std::invalid_argument("Port MAKCU invalide");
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
    t.strafe_intensity=number(j,"strafeIntensity",0,1);
    t.humanization_enabled=j.at("humanizationEnabled").get<bool>();
    t.humanization_ramp_ms=integer(j,"humanizationRampMs",0,120);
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
    const auto binding=[&](const char* key,char (&destination)[32]) {
        const auto value=j.value(key,std::string{});
        if(value.size()>31 || (!value.empty() && !input::virtual_key(value)))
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
Json settings_json(const WebSettings& s) {
    const auto& c=s.controls;
    auto heads=style_json(c.heads);heads["classId"]=c.head_class;
        return {{"boxes",style_json(c.boxes)},{"heads",heads},{"hud",{{"fps",c.show_fps},{"color",hex_color(c.fps_color)}}},
        {"detection",{{"confidence",c.confidence},{"iou",c.iou},{"classFilter",c.class_filter},
            {"format",c.format},{"cpu",c.cpu},{"stretch",c.stretch},{"holdMs",c.hold_ms},
            {"tracking",c.tracking},{"predictionMs",c.prediction_ms},{"staleMs",c.stale_ms},{"inputSize",c.input_size},{"captureSize",c.capture_size}}},
        {"tiger",tiger_json(c.tiger)},
        {"fov",{{"enabled",c.fov_enabled},{"radius",c.fov_radius},{"width",c.fov_thickness},
            {"color",hex_color(c.fov_color)},{"opacity",c.fov_color.a}}},
        {"capture",{{"monitor",c.monitor_index},{"mode",s.demo?"demo":s.screen?"screen":"file"},{"path",s.source_path}}},
        {"model",{{"path",s.model_path}}}};
}
std::string local_path(const Json& j) {
    auto value=j.get<std::string>();
    if(value.size()>4096 || value.find('\0')!=std::string::npos || value.find('\n')!=std::string::npos)
        throw std::invalid_argument("Chemin local invalide");
    return value;
}
WebSettings parse_settings(const Json& j,std::size_t monitors) {
    WebSettings s;auto& c=s.controls;
    c.boxes=parse_style(j.at("boxes"));c.heads=parse_style(j.at("heads"));
    c.head_class=integer(j.at("heads"),"classId",-1,9999);
    c.show_fps=j.at("hud").at("fps").get<bool>();c.fps_color=parse_color(j.at("hud").at("color"),1);
    const auto& d=j.at("detection");c.confidence=number(d,"confidence",.01F,1);c.iou=number(d,"iou",0,1);
    c.class_filter=integer(d,"classFilter",-1,9999);c.format=integer(d,"format",0,2);
    c.input_size=integer(d,"inputSize",320,1280);c.capture_size=integer(d,"captureSize",0,2160);
    c.cpu=d.at("cpu").get<bool>();c.stretch=d.at("stretch").get<bool>();c.hold_ms=integer(d,"holdMs",0,200);
    c.tracking=d.at("tracking").get<bool>();c.prediction_ms=integer(d,"predictionMs",0,80);c.stale_ms=integer(d,"staleMs",50,500);
    const auto& f=j.at("fov");c.fov_enabled=f.at("enabled").get<bool>();c.fov_radius=number(f,"radius",10,2000);
    c.fov_thickness=number(f,"width",1,6);c.fov_color=parse_color(f.at("color"),number(f,"opacity",0,1));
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
void respond(httplib::Response& response,const Json& json,int status=200) {
    response.status=status;response.set_content(json.dump(),"application/json; charset=utf-8");
}
std::string token() {
    std::array<unsigned char,32> bytes{};
    if(BCryptGenRandom(nullptr,bytes.data(),static_cast<ULONG>(bytes.size()),BCRYPT_USE_SYSTEM_PREFERRED_RNG)<0)
        throw std::runtime_error("Cannot initialize local controller");
    constexpr char hex[]="0123456789abcdef";std::string result;result.reserve(64);
    for(auto b:bytes){result.push_back(hex[b>>4]);result.push_back(hex[b&15]);}return result;
}
}
struct WebControl::Impl {
    Impl(const std::filesystem::path& root,WebSettings initial,std::vector<std::string> screens,int preferred,
         bool load_saved,bool save) : directory(root),monitors(std::move(screens)),settings(std::move(initial)),persist(save) {
        if(monitors.empty())throw std::invalid_argument("No monitors for web controller");
        storage=std::filesystem::is_directory(directory/"runtime")?directory/"data":directory;
        if(persist)std::filesystem::create_directories(storage);
        const auto configuration=storage/"nolimit.settings.json";
        if(load_saved && std::filesystem::exists(configuration)) {
            try {
                std::ifstream input(configuration);Json j;input>>j;
                auto baseline=settings_json(settings);known_keys(j,baseline);baseline.merge_patch(j);
                if(baseline["capture"].value("monitor",0)>=static_cast<int>(monitors.size()))
                    baseline["capture"]["monitor"]=0;
                settings=parse_settings(baseline,monitors.size());
                // Before the switch, a saved width below 100% enabled the feature.
                if(j.contains("tiger") && !j["tiger"].contains("innerBoxEnabled"))
                    settings.controls.tiger.inner_box_enabled=settings.controls.tiger.inner_box_width_pct<100;
                settings.controls.tiger.fov_radius = settings.controls.fov_radius;
            } catch(const std::exception& e) {warning=std::string("Reglages ignores : ")+e.what();}
        }
        server.new_task_queue=[] {return new httplib::ThreadPool(3,3,16);};
        server.set_read_timeout(3,0);server.set_write_timeout(3,0);
        server.set_keep_alive_timeout(1);server.set_payload_max_length(256ULL*1024*1024);
        server.set_default_headers({{"Cache-Control","no-store"},{"X-Content-Type-Options","nosniff"},
            {"Referrer-Policy","no-referrer"},{"Content-Security-Policy",
             "default-src 'self'; script-src 'self'; style-src 'self'; connect-src 'self'; img-src 'self' data:; frame-ancestors 'none'; base-uri 'none'"}});
        server.set_pre_routing_handler([this](const httplib::Request& request,httplib::Response& response) {
            const auto host=request.get_header_value("Host");
            const auto suffix=":"+std::to_string(port);
            const auto origin=request.get_header_value("Origin");
            if((host!="127.0.0.1"+suffix && host!="localhost"+suffix) ||
               (!origin.empty() && origin!=address && origin!="http://localhost"+suffix) ||
               request.get_header_value("Sec-Fetch-Site")=="cross-site") {
                respond(response,{{"error","Origine refusee"}},403);return httplib::Server::HandlerResponse::Handled;
            }
            if(request.method!="GET" && request.method!="HEAD") {
                if(request.get_header_value("X-NoLimit-Token")!=csrf) {
                    respond(response,{{"error","Session locale requise"}},403);return httplib::Server::HandlerResponse::Handled;
                }
                if(request.path!="/api/model" && request.path!="/api/media" &&
                   request.get_header_value("Content-Type").find("application/json")!=0) {
                    respond(response,{{"error","JSON requis"}},415);return httplib::Server::HandlerResponse::Handled;
                }
            }
            return httplib::Server::HandlerResponse::Unhandled;
        });
        server.set_exception_handler([](const httplib::Request&,httplib::Response& response,std::exception_ptr error) {
            try {std::rethrow_exception(error);}catch(const std::exception& e){respond(response,{{"error",e.what()}},400);}
        });
        server.Get("/api/session",[this](const auto&,auto& response) {
            respond(response,{{"token",csrf},{"application","NoLimit"}});
        });
        server.Get("/api/state",[this](const auto&,auto& response) {
            WebSettings snapshot;OverlayState state;std::uint64_t current;
            {std::scoped_lock lock(mutex);snapshot=settings;state=telemetry;current=revision;}
            const auto& m=state.metrics;
            respond(response,{{"instanceId",instance},{"settings",settings_json(snapshot)},{"revision",current},{"appliedRevision",applied_revision.load()},
                {"monitors",monitors},{"warning",warning},{"telemetry",{
                    {"renderFps",m.fps},{"inferenceFps",m.inference_fps},{"captureMs",m.capture_ms},
                    {"inferenceMs",m.inference_ms},{"frameAgeMs",m.frame_age_ms},{"renderMs",m.render_cpu_ms},
                    {"queueMs",m.queue_ms},{"preprocessMs",m.preprocess_ms},{"runMs",m.run_ms},{"postprocessMs",m.postprocess_ms},
                    {"sceneMotionMs",m.scene_motion_ms},{"sceneQuality",m.scene_quality},
                    {"aimGainX",state.aim_gain_x},{"aimGainY",state.aim_gain_y},{"aimDelayMs",state.aim_delay_ms},
                    {"aimConfidence",state.aim_confidence},{"aimPendingCounts",state.aim_pending_counts},
                    {"latencyP50Ms",m.latency_p50_ms},{"latencyP95Ms",m.latency_p95_ms},
                    {"cpuPercent",m.cpu_percent},{"ramMb",m.ram_mb},{"vramMb",m.vram_mb},{"vramBudgetMb",m.vram_budget_mb},
                    {"detections",state.detections},{"displayed",state.displayed},{"bestScore",state.best_score},
                    {"captured",state.captured},{"inferred",state.inferred},{"dropped",state.dropped},
                    {"model",state.model},{"source",state.source},{"error",state.status},{"demo",state.demo},
                    {"requestedModel",state.requested_model},{"activeModel",state.active_model},{"modelState",state.model_state},
                    {"modelError",state.model_error},{"modelFingerprint",state.model_fingerprint},{"modelGeneration",state.model_generation},
                    {"inputWidth",state.input_width},{"inputHeight",state.input_height},{"classCount",state.model_classes},{"effectiveFormat",state.effective_format},
                    {"hardware",state.hardware},{"ort",state.version},{"aimPaused",makcu_test.load()!=0},{"tigerActive",state.tiger_active},{"tigerTargetX",state.tiger_target_x},{"tigerTargetY",state.tiger_target_y},{"tigerScreenX",state.tiger_screen_x},{"tigerScreenY",state.tiger_screen_y},{"tigerTargetScore",state.tiger_target_score},{"tigerAimPhase",state.tiger_aim_phase},{"tigerShotsFired",state.tiger_shots_fired},{"tigerShotsHit",state.tiger_shots_hit}}}});
        });
        server.Get("/api/models",[this](const auto&,auto& response) {
            auto entries=catalog();
            for(auto& entry:entries){const auto path=directory/entry.at("path").template get<std::string>();entry["available"]=std::filesystem::is_regular_file(path);entry["bytes"]=entry["available"].template get<bool>()?std::filesystem::file_size(path):0;}
            respond(response,{{"models",entries}});
        });
        server.Post("/api/models/select",[this](const auto& request,auto& response) {
            const auto id=Json::parse(request.body).at("id").template get<std::string>();
            for(const auto& entry:catalog())if(entry.at("id")==id) {
                const auto relative=entry.at("path").template get<std::string>();
                if(!std::filesystem::is_regular_file(directory/relative))throw std::invalid_argument("Modele absent du disque");
                const auto revision=update({{"model",{{"path",relative}}},{"heads",{{"classId",entry.value("headClass",-1)}}},
                    {"detection",{{"format",entry.value("format",0)},{"classFilter",-1},{"stretch",false}}}});
                respond(response,{{"revision",revision}});return;
            }
            throw std::invalid_argument("Modele inconnu");
        });
        server.Patch("/api/settings",[this](const auto& request,auto& response) {
            if(request.body.size()>32768)throw std::invalid_argument("Reglages trop volumineux");
            const auto patch=Json::parse(request.body);
            const auto current=update(patch);
            respond(response,{{"revision",current}});
        });
        server.Get("/api/makcu",[](const auto&,auto& response) {
            Json ports=Json::array();for(const auto& p:mouse::serial_ports())
                ports.push_back({{"port",p.name},{"label",p.label},{"candidate",p.makcu_candidate}});
            const auto state=mouse::makcu_device().status();
            respond(response,{{"ports",ports},{"connected",state.connected},{"port",state.port},{"baud",state.baud}});
        });
        server.Post("/api/makcu/test",[this](const auto& request,auto& response) {
            int idle=0;
            if(!makcu_test.compare_exchange_strong(idle,1)) {
                respond(response,{{"error","Un test MAKCU est deja en cours."}},409);return;
            }
            struct ResumeInput {
                std::atomic<int>& state;
                ~ResumeInput(){state.store(0);}
            } resume{makcu_test};
            try {
                const auto input=Json::parse(request.body);
                const auto deadline=std::chrono::steady_clock::now()+std::chrono::milliseconds(1500);
                while(makcu_test.load()!=2) {
                    if(std::chrono::steady_clock::now()>=deadline)
                        throw std::runtime_error("Pause du moteur non confirmee. Aucun mouvement de test envoye.");
                    std::this_thread::sleep_for(std::chrono::milliseconds(5));
                }
                const auto requested=input.value("port",std::string{"COM3"});
                update({{"tiger",{{"makcuPort",requested}}}});
                const auto result=mouse::makcu_device().test_three_moves(requested);
                respond(response,{{"ok",true},{"connected",result.connected},{"port",result.port},
                    {"baud",result.baud},{"movements",result.movements},{"message","Trois commandes de deplacement envoyees au MAKCU."}});
            }catch(const std::exception& e){respond(response,{{"error",e.what()}},503);}
        });
        server.Post("/api/action",[this](const auto& request,auto& response) {
            const auto action=Json::parse(request.body).at("action").template get<std::string>();
            if(action=="quit")quit_requested.store(true);
            else if(action=="reload")reload_requested.store(true);
            else throw std::invalid_argument("Action inconnue");
            respond(response,{{"ok",true}});
        });
        const auto upload=[this](const httplib::Request& request,httplib::Response& response,bool model) {
            if(request.body.empty())throw std::invalid_argument("Fichier vide");
            std::string extension=model?".onnx":request.get_param_value("extension");
            if(!model && extension!=".png" && extension!=".jpg" && extension!=".jpeg" && extension!=".bmp" &&
               extension!=".mp4" && extension!=".mkv" && extension!=".avi" && extension!=".wmv" && extension!=".mov")
                throw std::invalid_argument("Extension media non prise en charge");
            const auto folder=model?directory/"models":storage/"media";
            std::filesystem::create_directories(folder);
            const auto stamp=std::chrono::duration_cast<std::chrono::microseconds>(Clock::now().time_since_epoch()).count();
            const auto filename="import-"+std::to_string(stamp)+"-"+std::to_string(upload_count.fetch_add(1))+extension;
            const auto path=folder/filename;
            {
                std::ofstream file(path,std::ios::binary);
                file.write(request.body.data(),static_cast<std::streamsize>(request.body.size()));
                if(!file)throw std::runtime_error("Ecriture du fichier impossible");
            }
            const auto relative=(folder/filename).lexically_relative(directory).generic_string();
            const Json patch=model?Json{{"model",{{"path",relative}}}}:
                Json{{"capture",{{"mode","file"},{"path",relative}}}};
            const auto current=update(patch);
            respond(response,{{"path",relative},{"revision",current}});
        };
        server.Post("/api/model",[upload](const auto& request,auto& response){upload(request,response,true);});
        server.Post("/api/media",[upload](const auto& request,auto& response){upload(request,response,false);});
        const auto web_directory=std::filesystem::is_directory(directory/"runtime")?directory/"runtime/web":directory/"web";
        if(!server.set_mount_point("/",web_directory.string()))
            throw std::runtime_error("Web interface missing: runtime/web is required");
        if(preferred>0 && server.bind_to_port("127.0.0.1",preferred))port=preferred;
        else port=server.bind_to_any_port("127.0.0.1");
        if(port<=0)throw std::runtime_error("Cannot start local web controller");
        address="http://127.0.0.1:"+std::to_string(port);
        worker=std::jthread([this] {server.listen_after_bind();});
        server.wait_until_ready();
        if(!server.is_running())throw std::runtime_error("Local web controller stopped unexpectedly");
    }
    ~Impl() {server.stop();if(worker.joinable())worker.join();}
    Json catalog() const {
        const auto file=directory/"models"/"catalog.json";Json entries=Json::array();
        if(std::filesystem::exists(file)){std::ifstream stream(file);Json j;stream>>j;entries=j.at("models");}
        const auto folder=directory/"models";
        if(std::filesystem::is_directory(folder))for(const auto& item:std::filesystem::directory_iterator(folder)) {
            if(!item.is_regular_file() || item.path().extension()!=L".onnx")continue;
            const auto relative="models/"+item.path().filename().string();bool known=false;
            for(const auto& entry:entries)if(entry.at("path")==relative){known=true;break;}
            if(!known)entries.push_back({{"id",item.path().filename().string()},{"name",item.path().stem().string()},
                {"version","Import local"},{"path",relative},{"format",0},{"headClass",-1},
                {"description","Caracteristiques verifiees au chargement par le moteur."},{"experimental",true}});
        }
        return entries;
    }
    std::uint64_t update(const Json& patch) {
        std::scoped_lock lock(mutex);
        auto next=settings_json(settings);known_keys(patch,next);next.merge_patch(patch);
        auto candidate=parse_settings(next,monitors.size());
        candidate.controls.tiger.fov_radius = candidate.controls.fov_radius;
        if(persist) {
            const auto temporary=storage/"nolimit.settings.json.tmp";
            {std::ofstream file(temporary);file<<settings_json(candidate).dump(2);if(!file)throw std::runtime_error("Sauvegarde impossible");}
            if(!MoveFileExW(temporary.c_str(),(storage/"nolimit.settings.json").c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))
                throw std::runtime_error("Sauvegarde impossible");
        }
        settings=std::move(candidate);return ++revision;
    }
    std::filesystem::path directory,storage;
    std::vector<std::string> monitors;
    mutable std::mutex mutex;
    WebSettings settings;
    OverlayState telemetry;
    std::uint64_t revision{1};
    std::atomic<std::uint64_t> applied_revision{},upload_count{};
    std::atomic<bool> quit_requested{},reload_requested{};
    std::atomic<int> makcu_test{}; // 0=idle, 1=pause requested, 2=render thread paused
    bool persist;
    std::string csrf{token()},instance{token()},address,warning;
    int port{};
    httplib::Server server;
    std::jthread worker;
};
WebControl::WebControl(const std::filesystem::path& root,WebSettings settings,std::vector<std::string> monitors,
    int port,bool load,bool persist) : impl_(std::make_unique<Impl>(root,std::move(settings),std::move(monitors),port,load,persist)) {}
WebControl::~WebControl()=default;
std::string WebControl::url() const {return impl_->address;}
bool WebControl::changed(std::uint64_t& revision,WebSettings& output) const {
    std::unique_lock lock(impl_->mutex,std::try_to_lock);
    if(!lock || revision==impl_->revision)return false;
    output=impl_->settings;revision=impl_->revision;return true;
}
void WebControl::publish(const OverlayState& state) {
    std::unique_lock lock(impl_->mutex,std::try_to_lock);
    if(lock)impl_->telemetry=state;
}
void WebControl::applied(std::uint64_t revision) {impl_->applied_revision.store(revision);}
bool WebControl::take_quit() noexcept {return impl_->quit_requested.exchange(false);}
bool WebControl::take_reload() noexcept {return impl_->reload_requested.exchange(false);}
bool WebControl::input_pause_requested() const noexcept {return impl_->makcu_test.load()!=0;}
void WebControl::acknowledge_input_pause() noexcept {
    int requested=1;impl_->makcu_test.compare_exchange_strong(requested,2);
}
}
