#include <NoLimit/App/Pipeline.hpp>
#include <NoLimit/Core/Windows.hpp>
#include <NoLimit/Inference/YoloDetector.hpp>
#include <NoLimit/Renderer/Displays.hpp>
#include <NoLimit/Renderer/DetectionHistory.hpp>
#include <NoLimit/UI/WebControl.hpp>
#include <nlohmann/json.hpp>
#include <spdlog/sinks/basic_file_sink.h>
#include <spdlog/spdlog.h>
#include <shellapi.h>
#include <algorithm>
#include <array>
#include <future>
#include <condition_variable>
#include <NoLimit/Aiming/Makcu.hpp>
#include <optional>
#include <NoLimit/Core/Fingerprint.hpp>
#include <NoLimit/Renderer/MotionTracker.hpp>
#include <NoLimit/Aiming/AimingEngine.hpp>
#include <fstream>
#include <cctype>
namespace {
using namespace nolimit;
std::filesystem::path executable_directory() {
    std::wstring home(32768,L'\0');
    const DWORD home_length=GetEnvironmentVariableW(L"NOLIMIT_HOME",home.data(),static_cast<DWORD>(home.size()));
    if(home_length && home_length<home.size()){home.resize(home_length);return home;}
    std::wstring buffer(32768,L'\0');
    const DWORD count=GetModuleFileNameW(nullptr,buffer.data(),static_cast<DWORD>(buffer.size()));
    if(!count || count==buffer.size())throw std::runtime_error("Cannot locate executable");
    buffer.resize(count);return std::filesystem::path(buffer).parent_path();
}
struct Options {
    std::filesystem::path source,model,config,report;
    inference::YoloOptions yolo;
    unsigned frames{};
    int monitor_index{},web_port{9876};
    bool smoke{},warp{},screen{true},demo{},no_browser{},load_saved{true};
    renderer::WindowMode mode{renderer::WindowMode::overlay};
};
Options parse_options(const std::filesystem::path& directory) {
    int argc{};auto* raw=CommandLineToArgvW(GetCommandLineW(),&argc);
    if(!raw)throw std::runtime_error("CommandLineToArgvW failed");
    const std::unique_ptr<LPWSTR,decltype(&LocalFree)> arguments(raw,&LocalFree);
    Options options;const bool deployed=std::filesystem::is_directory(directory/"runtime");
    options.config=directory/(deployed?L"runtime/demo.json":L"demo.json");
    options.report=directory/(deployed?L"data/reports/smoke-report.json":L"smoke-report.json");
    options.yolo.format=inference::YoloFormat::v5;
    const auto bundled=directory/L"models"/L"fortnite.onnx";
    if(std::filesystem::is_regular_file(bundled))options.model=bundled;
    for(int i=1;i<argc;++i) {
        const std::wstring arg=raw[i];
        const auto value=[&] {if(i+1>=argc)throw std::runtime_error("Missing command line value");return std::wstring(raw[++i]);};
        if(arg!=L"--no-browser" && arg!=L"--web-port")options.load_saved=false;
        if(arg==L"--source"){options.source=value();options.screen=false;}
        else if(arg==L"--screen")options.screen=true;
        else if(arg==L"--model")options.model=value();
        else if(arg==L"--config")options.config=value();
        else if(arg==L"--report")options.report=value();
        else if(arg==L"--cpu")options.yolo.use_gpu=false;
        else if(arg==L"--monitor")options.monitor_index=std::stoi(value())-1;
        else if(arg==L"--stretch")options.yolo.stretch=true;
        else if(arg==L"--confidence")options.yolo.confidence=std::stof(value());
        else if(arg==L"--iou")options.yolo.iou=std::stof(value());
        else if(arg==L"--class")options.yolo.class_filter=std::stoi(value());
        else if(arg==L"--capture-size")options.yolo.capture_size=std::stoi(value());
        else if(arg==L"--web-port"){options.web_port=std::stoi(value());if(options.web_port<0 || options.web_port>65535)throw std::runtime_error("Invalid web port");}
        else if(arg==L"--no-browser")options.no_browser=true;
        else if(arg==L"--format") {
            const auto f=value();
            if(f==L"yolov5")options.yolo.format=inference::YoloFormat::v5;
            else if(f==L"yolov8")options.yolo.format=inference::YoloFormat::v8;
            else if(f==L"xyxy")options.yolo.format=inference::YoloFormat::xyxy;
            else throw std::runtime_error("Format must be yolov5, yolov8 or xyxy");
        } else if(arg==L"--frames") {
            const auto text=value();std::size_t end{};const auto count=std::stoul(text,&end);
            if(end!=text.size() || count<1 || count>1'000'000)throw std::runtime_error("Invalid frame count");
            options.frames=static_cast<unsigned>(count);
        } else if(arg==L"--smoke-test")options.smoke=true;
        else if(arg==L"--warp")options.warp=true;
        else if(arg==L"--demo"){options.demo=true;options.screen=false;options.source.clear();}
        else if(arg==L"--windowed")options.mode=renderer::WindowMode::windowed;
        else if(arg==L"--overlay")options.mode=renderer::WindowMode::overlay;
        else if(std::filesystem::path(arg).extension()==L".onnx")options.model=arg;
        else throw std::runtime_error("Unknown argument");
    }
    if(options.smoke && !options.frames)options.frames=120;
    return options;
}
void open_browser(const std::string& url) {
    const std::wstring address = std::wstring(url.begin(),url.end()) + L"/?panel=replace";
    std::array<wchar_t,32768> chrome{};DWORD bytes=static_cast<DWORD>(chrome.size()*sizeof(wchar_t));
    const wchar_t* key=L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\App Paths\\chrome.exe";
    auto result=RegGetValueW(HKEY_CURRENT_USER,key,nullptr,RRF_RT_REG_SZ,nullptr,chrome.data(),&bytes);
    if(result!=ERROR_SUCCESS) {
        bytes=static_cast<DWORD>(chrome.size()*sizeof(wchar_t));
        result=RegGetValueW(HKEY_LOCAL_MACHINE,key,nullptr,RRF_RT_REG_SZ,nullptr,chrome.data(),&bytes);
    }
    const auto opened=result==ERROR_SUCCESS ?
        ShellExecuteW(nullptr,L"open",chrome.data(),address.c_str(),nullptr,SW_SHOWNORMAL):
        ShellExecuteW(nullptr,L"open",address.c_str(),nullptr,nullptr,SW_SHOWNORMAL);
    if(reinterpret_cast<INT_PTR>(opened)<=32)spdlog::warn("Open the local interface manually: {}",url);
}
class EmptyDetector final : public inference::IDetector {
    void detect(const Frame&,DetectionBatch& output) override {output.count=0;}
};
int run() {
    const auto directory=executable_directory();
    const bool deployed=std::filesystem::is_directory(directory/"runtime");
    const auto data=deployed?directory/"data":directory;
    if(deployed){std::filesystem::create_directories(data/"logs");std::filesystem::create_directories(data/"reports");}
    spdlog::set_default_logger(spdlog::basic_logger_mt("NoLimit",(deployed?data/"logs/NoLimit.log":data/"NoLimit.log").string(),true));
    spdlog::flush_on(spdlog::level::info);
    auto options=parse_options(directory);
    std::ifstream input(options.config);if(!input)throw std::runtime_error("Cannot read rectangle configuration");
    const auto config=nlohmann::json::parse(input);
    const int width=config.at("window").at("width"),height=config.at("window").at("height");
    if(width<320 || height<240 || width>8192 || height>8192)throw std::runtime_error("Invalid window dimensions");
    std::array<nolimit::Rectangle,64> rectangles{};std::size_t rectangle_count=0;
    for(const auto& item:config.at("rectangles")) {
        if(rectangle_count==rectangles.size())throw std::runtime_error("Too many rectangles");
        auto& r=rectangles[rectangle_count++];r.bounds={item.at("x"),item.at("y"),item.at("width"),item.at("height")};
        const auto& c=item.at("color");r.color={c.at(0),c.at(1),c.at(2),c.at(3)};r.thickness=item.value("thickness",2.0F);
    }
    ComApartment apartment(COINIT_APARTMENTTHREADED);
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    const auto displays=renderer::enumerate_displays();
    if(options.monitor_index<0 || static_cast<std::size_t>(options.monitor_index)>=displays.size())
        throw std::runtime_error("Invalid monitor index");
    inference::OnnxRuntime runtime;
    renderer::Window window(width,height,options.mode);
    window.set_monitor(displays[options.monitor_index].handle);
    renderer::Renderer renderer(window.handle(),options.warp);
    ui::Overlay overlay(window,renderer);
    ui::OverlayState view;view.version=runtime.version();view.hardware=renderer.hardware();view.model="Chargement du modele...";
    const auto apply_stream_visibility=[&](const bool share) {
        const DWORD requested=share?WDA_NONE:WDA_EXCLUDEFROMCAPTURE;
        DWORD actual{};
        const bool applied=SetWindowDisplayAffinity(window.handle(),requested) &&
            GetWindowDisplayAffinity(window.handle(),&actual) && actual==requested;
        view.stream_visibility=applied?(share?"shared":"private"):(share?"share_error":"hidden");
        if(!applied)spdlog::warn("Windows did not apply overlay capture mode {}",requested);
        if(!share && !applied)ShowWindow(window.handle(),SW_HIDE);
    };
    for(const auto& display:displays)view.monitors.push_back(display.label);
    ui::WebSettings initial;auto& defaults=initial.controls;
    defaults.confidence=options.yolo.confidence;defaults.iou=options.yolo.iou;defaults.class_filter=options.yolo.class_filter;
    defaults.cpu=!options.yolo.use_gpu;defaults.stretch=options.yolo.stretch;defaults.monitor_index=options.monitor_index;
    defaults.format=options.yolo.format==inference::YoloFormat::v8?0:options.yolo.format==inference::YoloFormat::v5?1:2;
    initial.model_path=options.model.string();initial.source_path=options.source.string();initial.screen=options.screen;initial.demo=options.demo;
    ui::WebControl web(directory,initial,view.monitors,options.web_port,options.load_saved&&!options.smoke,!options.smoke);
    web.publish(view);
    if(!options.smoke) {
        std::ofstream shortcut(data/"NoLimit.url");shortcut<<"[InternetShortcut]\nURL="<<web.url()<<"\n";
        if(!options.no_browser)open_browser(web.url());
    }
    spdlog::info("Web control: {}",web.url());
    ui::WebSettings desired=initial;std::uint64_t revision=0;
    web.changed(revision,desired);
    ui::Controls controls=desired.controls;
    const auto resolve=[&](const std::string& value) {
        auto path=std::filesystem::path(std::u8string(value.begin(),value.end()));
        return value.empty()?std::filesystem::path{}:path.is_absolute()?path:directory/path;
    };
    const auto assign=[&](const ui::WebSettings& settings) {
        controls=settings.controls;options.model=resolve(settings.model_path);options.source=resolve(settings.source_path);
        options.screen=settings.screen;options.demo=settings.demo;options.monitor_index=controls.monitor_index;
        options.yolo.confidence=controls.confidence;options.yolo.iou=controls.iou;options.yolo.class_filter=controls.class_filter;
        options.yolo.use_gpu=!controls.cpu;options.yolo.stretch=controls.stretch;options.yolo.input_size=controls.input_size;options.yolo.capture_size=controls.capture_size;
        options.yolo.format=controls.format==0?inference::YoloFormat::v8:controls.format==1?inference::YoloFormat::v5:inference::YoloFormat::xyxy;
    };
    assign(desired);
    apply_stream_visibility(controls.share_in_capture);
    web.publish(view);
    window.set_always_on_top(controls.always_on_top);
    std::unique_ptr<app::Pipeline> pipeline;inference::YoloDetector* active_yolo=nullptr;
    DetectionBatch latest;renderer::DetectionHistory history;renderer::MotionTracker tracker;
    std::uint64_t consecutive_black_frames=0;
    aiming::AimingEngine aiming_engine;
    std::jthread makcu_connection;
    if(!options.smoke)makcu_connection=std::jthread([&, saved=desired](std::stop_token stop) mutable {
        std::uint64_t connection_revision=0;std::string last_error;
        std::mutex wait_mutex;std::condition_variable_any wake;std::unique_lock wait_lock(wait_mutex);
        while(!stop.stop_requested()) {
            web.changed(connection_revision,saved);
            if(!web.input_pause_requested())try {
                auto& device=mouse::makcu_device();const auto status=device.status();
                const std::string_view selected=saved.controls.tiger.makcu_port;
                if(selected=="Auto" || !status.connected || status.port!=selected) {
                    const auto connected=device.connect(selected);
                    if(!status.connected || status.port!=connected.port || !last_error.empty())
                        spdlog::info("MAKCU connected automatically on {} ({} baud)",connected.port,connected.baud);
                    last_error.clear();
                }
            } catch(const std::exception& e){if(last_error!=e.what()){last_error=e.what();spdlog::warn("MAKCU auto-connect: {}",last_error);}}
            wake.wait_for(wait_lock,stop,std::chrono::seconds(2),[]{return false;});
        }
    });

    struct LoadedEngine {
        std::unique_ptr<inference::IDetector> detector;
        std::unique_ptr<app::Pipeline> pipeline;inference::YoloDetector* yolo{};
        inference::ModelInfo info;Options options;std::string fingerprint;
    };
    const auto same_engine=[](const Options& a,const Options& b) {
        return a.model==b.model && a.source==b.source && a.screen==b.screen && a.demo==b.demo &&
            a.monitor_index==b.monitor_index && a.yolo.use_gpu==b.yolo.use_gpu && a.yolo.format==b.yolo.format && a.yolo.input_size==b.yolo.input_size && a.yolo.capture_size==b.yolo.capture_size;
    };
    const auto construct=[&](Options request,bool reuse_capture=false) {
        ComApartment worker_com;LoadedEngine ready;ready.options=request;
        if(!request.screen && !request.source.empty() && !std::filesystem::is_regular_file(request.source))
            throw std::runtime_error("Source file not found");
        std::unique_ptr<inference::IDetector> detector;
        if(request.demo)detector=std::make_unique<inference::DemoDetector>();
        else if(!request.model.empty()) {
            const auto before=sha256(request.model);
            auto yolo=std::make_unique<inference::YoloDetector>(request.model,request.yolo);
            ready.yolo=yolo.get();ready.info=yolo->info();ready.fingerprint=sha256(request.model);detector=std::move(yolo);
            if(before!=ready.fingerprint)throw std::runtime_error("Model file changed during loading");
        } else detector=std::make_unique<EmptyDetector>();
        if(reuse_capture){ready.detector=std::move(detector);return ready;}
        const auto monitor=request.screen?displays[request.monitor_index].handle:nullptr;
        ready.pipeline=std::make_unique<app::Pipeline>(request.source,std::move(detector),monitor,
                                                       request.yolo.capture_size>0?static_cast<std::uint32_t>(request.yolo.capture_size):0);
        // Validate the source on the loading worker before replacing a working
        // session. No wait or file decoding is performed by the render thread.
        const auto deadline=Clock::now()+std::chrono::seconds(5);
        while(!ready.pipeline->captured()) {
            ready.pipeline->check_error();
            if(ready.pipeline->eof() || Clock::now()>=deadline)throw std::runtime_error("Source produced no image");
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        return ready;
    };
    Options active_options=options,loading_options=options;
    std::optional<Options> pending_engine;
    std::future<LoadedEngine> loading;
    const auto commit=[&](LoadedEngine ready) {
        aiming_engine.reset(); // a new model/source must not inherit an old target or queued command
        if(pending_engine && same_engine(*pending_engine,ready.options))pending_engine.reset();
        if(ready.detector) {
            if(!pipeline)throw std::runtime_error("Capture session unavailable; retry loading");
            pipeline->replace_detector(std::move(ready.detector));
        } else pipeline=std::move(ready.pipeline);
        active_yolo=ready.yolo;active_options=ready.options;
        window.set_monitor(displays[active_options.monitor_index].handle);
        if(active_yolo){active_yolo->set_filter(controls.confidence,controls.iou,controls.class_filter);active_yolo->set_stretch(controls.stretch);}
        latest={};history.reset();tracker.reset();consecutive_black_frames=0;view.status.clear();view.capture_warning.clear();view.model_error.clear();view.demo=active_options.demo;
        view.source=active_options.screen?displays[active_options.monitor_index].label:active_options.source.empty()?"Image synthetique":active_options.source.filename().string();
        view.model=active_options.demo?"DEMONSTRATION":active_options.model.empty()?"AUCUN":active_options.model.filename().string()+(active_options.yolo.use_gpu?" | DirectML GPU":" | CPU");
        view.active_model=active_options.model.generic_string();view.model_state=active_yolo?"loaded":"unloaded";
        view.input_width=ready.info.input_width;view.input_height=ready.info.input_height;view.model_classes=ready.info.classes;
        view.class_names=std::move(ready.info.class_names);
        view.head_classes.clear();
        for(std::size_t id=0;id<view.class_names.size();++id) {
            auto name=view.class_names[id];
            for(auto& c:name) c=std::isalnum(static_cast<unsigned char>(c))?
                static_cast<char>(std::tolower(static_cast<unsigned char>(c))):'_';
            if(name=="head" || name.starts_with("head_") || name.ends_with("_head") || name.find("_head_")!=std::string::npos)
                view.head_classes.push_back(static_cast<int>(id));
        }
        view.effective_format=static_cast<int>(ready.info.format);view.model_fingerprint=std::move(ready.fingerprint);++view.model_generation;
        web.applied(revision);spdlog::info("Model committed: {} generation={}",view.model,view.model_generation);
    };
    const auto restart=[&] {
        pending_engine=options;view.requested_model=options.model.generic_string();view.model_state="loading";view.model_error.clear();view.status.clear();
    };
    restart();
    if(options.smoke){commit(std::async(std::launch::async,construct,options).get());pending_engine.reset();}
    profiling::Metrics metrics;
    std::array<nolimit::Rectangle,max_detections> drawn{};
    unsigned rendered=0;bool alpha_ok=false,rectangle_ok=false;
    std::uint64_t total_boxes=0,detection_frames=0,detections_produced=0;
    auto last_trace=Clock::now(),last_publish=Clock::now();const auto epoch=Clock::now();
    if(view.stream_visibility!="hidden")window.show();
    while(window.pump()) {
        if(web.take_quit())break;
        if(window.take_control_request())open_browser(web.url());
        const bool reload=web.take_reload();
        if(web.changed(revision,desired) || reload) {
            const auto previous=options;const auto old_controls=controls;
            assign(desired);
            if(controls.share_in_capture!=old_controls.share_in_capture) {
                const bool was_hidden=view.stream_visibility=="hidden";
                apply_stream_visibility(controls.share_in_capture);
                if(was_hidden && view.stream_visibility!="hidden")window.show();
                web.publish(view);
            }
            window.set_always_on_top(controls.always_on_top);
            const bool engine=reload || options.model!=previous.model || options.source!=previous.source ||
                options.screen!=previous.screen || options.demo!=previous.demo || options.monitor_index!=previous.monitor_index ||
                options.yolo.use_gpu!=previous.yolo.use_gpu || options.yolo.format!=previous.yolo.format || options.yolo.input_size!=previous.yolo.input_size || options.yolo.capture_size!=previous.yolo.capture_size;
            try {
                if(engine)restart();
                else {
                    if(active_yolo){active_yolo->set_filter(controls.confidence,controls.iou,controls.class_filter);active_yolo->set_stretch(controls.stretch);}
                    if(controls.class_filter!=old_controls.class_filter || controls.confidence!=old_controls.confidence ||
                       controls.iou!=old_controls.iou || controls.stretch!=old_controls.stretch) {
                        latest={};history.reset();tracker.reset();aiming_engine.reset();
                    }
                    if(controls.head_class!=old_controls.head_class ||
                       controls.tiger.aim_class_filter!=old_controls.tiger.aim_class_filter)aiming_engine.reset();
                }
                if(pipeline && !loading.valid() && !pending_engine && same_engine(active_options,options))web.applied(revision);
            } catch(const std::exception& e) {options=previous;view.status=e.what();spdlog::error("Configuration: {}",e.what());}
        }
        if(loading.valid() && loading.wait_for(std::chrono::seconds(0))==std::future_status::ready) {
            try {
                auto ready=loading.get();
                if(same_engine(ready.options,options))commit(std::move(ready));
            }catch(const std::exception& e){
                if(same_engine(loading_options,options)){
                    if(!options.model.empty() && !std::filesystem::is_regular_file(options.model))view.status="Fichier ONNX introuvable : "+options.model.filename().string();
                    else if(!options.screen && !options.source.empty() && !std::filesystem::is_regular_file(options.source))view.status="Source introuvable : "+options.source.filename().string();
                    else view.status="Chargement du pipeline impossible. Details dans NoLimit.log.";
                    view.model_error=view.status;view.model_state="error";
                }
                spdlog::error("Model loading: {}",e.what());
            }
        }
        if(!loading.valid() && pending_engine) {
            loading_options=*pending_engine;pending_engine.reset();
            const bool reuse_capture=pipeline && active_options.screen && loading_options.screen &&
                active_options.monitor_index==loading_options.monitor_index;
            loading=std::async(std::launch::async,construct,loading_options,reuse_capture);
        }
        if(window.minimized() || (view.stream_visibility=="hidden" && !options.smoke)){
            aiming_engine.reset();MsgWaitForMultipleObjectsEx(0,nullptr,100,QS_ALLINPUT,MWMO_INPUTAVAILABLE);continue;
        }
        HANDLE event=renderer.frame_event();
        const DWORD wait_ms=aiming_engine.synthetic_button_key()?150:1000;
        const DWORD ready=MsgWaitForMultipleObjectsEx(1,&event,wait_ms,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
        if(ready==WAIT_FAILED)throw std::runtime_error("Frame wait failed");
        if(ready==WAIT_TIMEOUT && aiming_engine.synthetic_button_key())aiming_engine.reset();
        if(ready!=WAIT_OBJECT_0)continue;
        // Consume AFTER the presentation wait, immediately before drawing.
        if(pipeline) {
            try {if(pipeline->latest(latest)){
                ++detection_frames;detections_produced+=latest.count;history.update(latest);tracker.update(latest);
                if(latest.desktop && latest.black) ++consecutive_black_frames;
                else consecutive_black_frames=0;
                if(latest.protected_content_masked)
                    view.capture_warning="Windows reports that DXGI masked protected pixels on this display.";
                else if(consecutive_black_frames>=30)
                    view.capture_warning="Capture is consistently black. Check the selected display or try borderless windowed mode.";
                else view.capture_warning.clear();
                // Tiger Bot — aim assist humanisé
                if(view.model_state=="loaded")view.model_state="active";
            }}catch(const std::exception& e){
                view.status=e.what();view.model_error=e.what();view.model_state="error";view.active_model.clear();
                pipeline.reset();active_yolo=nullptr;latest={};history.reset();tracker.reset();
                consecutive_black_frames=0;view.capture_warning.clear();if(options.smoke)throw;
            }
        }
        auto effective_controls=controls;
        if(controls.tiger.secondary_fov_enabled && !web.input_pause_requested() && input::binding_is_down(controls.tiger.second_aim_keybind,aiming_engine.synthetic_button_key())) {
            effective_controls.fov_radius=static_cast<float>(controls.tiger.secondary_fov_radius);
            effective_controls.tiger.fov_radius=static_cast<int>(effective_controls.fov_radius);
        }
        const auto start=Clock::now();if(!renderer.begin_frame())continue;
        const auto& retained=history.visible(start,controls.hold_ms);
        const auto verified=pipeline?pipeline->scene_verified_at(retained.sequence,start):Clock::time_point{};
        const auto shift=pipeline && controls.tracking && retained.count && verified==Clock::time_point{} ?
            pipeline->scene_shift(retained.sequence,start):SceneShift{};
        const auto& shown=tracker.project(retained,start,controls.tracking,controls.prediction_ms,controls.stale_ms,
            verified!=Clock::time_point{},shift,verified);
        const auto is_head=[&](int class_id) {
            if(controls.head_class==-2)
                return std::find(view.head_classes.begin(),view.head_classes.end(),class_id)!=view.head_classes.end();
            return controls.head_class>=0 && class_id==controls.head_class;
        };
        const int aim_head=controls.head_class==-2 ? (view.head_classes.empty()?-1:view.head_classes.front()) : controls.head_class;
        // The bindings are polled at render cadence, including when desktop
        // pixels are unchanged, so releasing a key immediately stops actions.
        DetectionBatch aim_frame;
        SceneShift click_shift;
        std::array<bool,max_detections> aim_class_matches{};
        const int aim_class=controls.tiger.aim_class_filter;
        const bool selected_head=aim_class>=0 && is_head(aim_class);
        if((controls.tiger.enabled || controls.tiger.click_management_enabled) && latest.sequence) {
            // Overlay projection is visual only. Steering uses timestamped observations;
            // otherwise display extrapolation and pending-command compensation add twice.
            aim_frame=latest;
            if(latest.sequence==retained.sequence && verified>aim_frame.captured) {
                // DXGI confirmed the same pixels. Refresh their observation time
                // without replaying the old motion measurement.
                aim_frame.captured=verified;
                aim_frame.motion_from=aim_frame.motion_to={};
            }
            POINT origin{};ClientToScreen(window.handle(),&origin);
            const float sx=latest.desktop?1.F:static_cast<float>(renderer.width())/latest.width;
            const float sy=latest.desktop?1.F:static_cast<float>(renderer.height())/latest.height;
            if(controls.tiger.click_management_enabled && pipeline && aim_frame.captured==latest.captured) {
                click_shift=pipeline->scene_shift(latest.sequence,start);
                click_shift.x*=sx;
                click_shift.y*=sy;
            }
            aim_frame.scene_dx*=sx;aim_frame.scene_dy*=sy;
            for(std::size_t i=0;i<aim_frame.count;++i) {
                auto& detection=aim_frame.detections[i];
                if(aim_class>=0)aim_class_matches[i]=detection.class_id==aim_class;
                else if(aim_class<-1 && detection.class_id>=0 &&
                        static_cast<std::size_t>(detection.class_id)<view.class_names.size())
                    aim_class_matches[i]=view.class_names[detection.class_id].starts_with(aim_class==-2?"ct_":"t_");
                if(is_head(detection.class_id)) detection.class_id=aim_head;
                auto& b=detection.bounds;
                b.x=latest.desktop?b.x+latest.desktop_left-origin.x:b.x*sx;
                b.y=latest.desktop?b.y+latest.desktop_top-origin.y:b.y*sy;
                b.width*=sx;b.height*=sy;
            }
        }
        POINT cursor{-1,-1};
        const bool cursor_inside=controls.tiger.detection_area!=1 && GetCursorPos(&cursor) && ScreenToClient(window.handle(),&cursor) &&
            cursor.x>=0 && cursor.y>=0 && cursor.x<static_cast<LONG>(renderer.width()) && cursor.y<static_cast<LONG>(renderer.height());
        if(web.input_pause_requested()) {
            aiming_engine.reset();
            if(!aiming_engine.is_trigger_pressed())web.acknowledge_input_pause();
        } else if(controls.tiger.detection_area==1 || cursor_inside || controls.tiger.click_management_enabled || controls.tiger.auto_body_in_fov) {
            const auto [reference_x,reference_y]=aiming::movement_reference(
                controls.tiger,cursor_inside?cursor.x:-1,cursor_inside?cursor.y:-1,renderer.width(),renderer.height());
            const HWND foreground=(controls.tiger.click_management_enabled || controls.tiger.auto_body_in_fov)?GetForegroundWindow():nullptr;
            const bool capture_foreground=foreground && foreground!=window.handle() &&
                MonitorFromWindow(foreground,MONITOR_DEFAULTTONULL)==MonitorFromWindow(window.handle(),MONITOR_DEFAULTTONEAREST);
            aiming_engine.update(aim_frame,effective_controls.tiger,reference_x,reference_y,
                                 renderer.width(),renderer.height(),aim_head,latest.count!=0,
                                 capture_foreground,aim_class_matches,selected_head,click_shift);
        } else aiming_engine.reset();
        view.candidates=latest.candidates;view.best_score=latest.best_score;view.pointer_updates_skipped=latest.pointer_updates_skipped;
        metrics.set_pipeline(latest,start);view.metrics=metrics.snapshot();view.detections=latest.count;
        view.captured=pipeline?pipeline->captured():0;view.inferred=pipeline?pipeline->inferred():0;
        view.dropped=pipeline?pipeline->dropped():0;view.eof=pipeline&&pipeline->eof();
    const auto aim_diagnostics=aiming_engine.diagnostics();
    view.aim_gain_x=aim_diagnostics.gain_x;view.aim_gain_y=aim_diagnostics.gain_y;
    view.aim_delay_ms=aim_diagnostics.delay_ms;view.aim_confidence=aim_diagnostics.confidence;view.aim_pending_counts=aim_diagnostics.pending_counts;
    view.tiger_active=aiming_engine.is_active();
    view.tiger_target_x=aiming_engine.target_x();
    view.tiger_target_y=aiming_engine.target_y();
    view.tiger_target_score=aiming_engine.target_score();
    view.tiger_aim_phase=aiming_engine.aim_phase();
    view.tiger_shots_fired=aiming_engine.shots_fired();
    view.click_status=aiming_engine.click_status();
    view.aim_status=aiming_engine.aim_status();
        if(view.demo)renderer.draw_rectangles({rectangles.data(),rectangle_count});
        if(options.smoke && rendered==0) {
            alpha_ok=renderer.read_pixel(renderer.width()-1,renderer.height()-1)[3]==0;
            const nolimit::Rectangle probe{{8,8,32,24},{1,0,0,1},3};renderer.draw_rectangles({&probe,1});
            const auto red=renderer.read_pixel(9,9);rectangle_ok=red[2]>=250 && red[3]>=250 && red[0]<=5;
        }
        std::size_t draw_count=0;
        if(shown.width && shown.height) {
            const float sx=shown.desktop?1.0F:static_cast<float>(renderer.width())/shown.width;
            const float sy=shown.desktop?1.0F:static_cast<float>(renderer.height())/shown.height;
            POINT origin{};ClientToScreen(window.handle(),&origin);
            const double seconds=std::chrono::duration<double>(start-epoch).count();
            for(std::size_t i=0;i<shown.count;++i) {
                const auto& detection=shown.detections[i];const auto& b=detection.bounds;
                const bool head=is_head(detection.class_id);
                if(!head && controls.box_class>=0 && detection.class_id!=controls.box_class)continue;
                const auto& style=head?controls.heads:controls.boxes;
                if(!style.enabled)continue;
                const float x=shown.desktop?b.x+shown.desktop_left-origin.x:b.x*sx;
                const float y=shown.desktop?b.y+shown.desktop_top-origin.y:b.y*sy;
                drawn[draw_count++]={{x,y,b.width*sx,b.height*sy},ui::color_at(style,seconds),
                    style.thickness,style.corners,style.filled,style.fill_opacity};
            }
            renderer.draw_rectangles({drawn.data(),draw_count});total_boxes+=draw_count;
        }
        view.displayed=draw_count;
        view.inner_box_debug_bounds={};
        if(controls.tiger.inner_box_enabled && controls.tiger.inner_box_debug && aiming_engine.is_active()) {
            const auto& target=aiming_engine.target().detection;
            const auto& tracked=target.bounds;
            float best_overlap=0;
            for(std::size_t i=0;i<aim_frame.count;++i) {
                const auto& detection=aim_frame.detections[i];
                if(detection.class_id!=target.class_id)continue;
                const auto& r=detection.bounds;
                const float w=std::min(r.x+r.width,tracked.x+tracked.width)-std::max(r.x,tracked.x);
                const float h=std::min(r.y+r.height,tracked.y+tracked.height)-std::max(r.y,tracked.y);
                if(w<=0 || h<=0)continue;
                const float area=w*h;
                const float overlap=area/(r.width*r.height+tracked.width*tracked.height-area);
                if(overlap>best_overlap){best_overlap=overlap;view.inner_box_debug_bounds=r;}
            }
        }
        if(effective_controls.fov_enabled || effective_controls.show_fps ||
           view.inner_box_debug_bounds.width>0 || !view.status.empty() || !view.capture_warning.empty()) {
            overlay.draw(view,effective_controls);
            overlay.submit();
        }
        metrics.record(start,milliseconds(Clock::now()-start));
        renderer.present();++rendered;
        if(Clock::now()-last_publish>=std::chrono::milliseconds(100)){web.publish(view);last_publish=Clock::now();}
        if(Clock::now()-last_trace>=std::chrono::seconds(2)) {
            spdlog::info("Detection: monitor={}, raw={}, shown={}, best={:.3f}, model_fps={:.1f}",
                options.monitor_index+1,latest.count,draw_count,latest.best_score,view.metrics.inference_fps);
            last_trace=Clock::now();
        }
        if(options.frames && rendered>=options.frames)break;
    }
    if(options.smoke) {
        if(pipeline)pipeline->check_error();
        MONITORINFO monitor{};monitor.cbSize=sizeof(monitor);
        if(!GetMonitorInfoW(MonitorFromWindow(window.handle(),MONITOR_DEFAULTTONEAREST),&monitor))throw std::runtime_error("Monitor verification failed");
        const bool covered=!window.overlay() || (renderer.width()==static_cast<UINT>(monitor.rcMonitor.right-monitor.rcMonitor.left) &&
            renderer.height()==static_cast<UINT>(monitor.rcMonitor.bottom-monitor.rcMonitor.top));
        const bool passed=rendered==options.frames && alpha_ok && rectangle_ok && covered && pipeline && pipeline->inferred()>0;
        const auto& m=metrics.snapshot();
        const nlohmann::json report{{"passed",passed},{"frames",rendered},{"hardware",renderer.hardware()},
            {"overlay",window.overlay()},{"screen_capture",options.screen},{"capture_excluded",view.stream_visibility=="private"},
            {"stream_visibility",view.stream_visibility},
            {"click_through",window.click_through()},{"width",renderer.width()},{"height",renderer.height()},{"monitor_covered",covered},
            {"ort_version",view.version},{"model",view.model},{"demo",options.demo},{"boxes_drawn",total_boxes},
            {"class_names",view.class_names},{"head_classes",view.head_classes},
            {"detection_frames",detection_frames},{"detections_produced",detections_produced},
            {"monitor_index",options.monitor_index+1},{"monitor_count",displays.size()},
            {"desktop_left",latest.desktop_left},{"desktop_top",latest.desktop_top},{"pointer_updates_skipped",latest.pointer_updates_skipped},
            {"best_score",latest.best_score},{"last_detection_count",latest.count},{"hold_ms",controls.hold_ms},
            {"transparent_pixel_verified",alpha_ok},{"rectangle_pixel_verified",rectangle_ok},
            {"captured",pipeline?pipeline->captured():0},{"inferred",pipeline?pipeline->inferred():0},{"dropped",pipeline?pipeline->dropped():0},
            {"fps",m.fps},{"model_fps",m.inference_fps},{"frame_ms",m.frame_ms},{"capture_ms",m.capture_ms},{"inference_ms",m.inference_ms},
            {"frame_age_ms",m.frame_age_ms},{"render_cpu_ms",m.render_cpu_ms},{"web_url",web.url()},
            {"preprocess_ms",m.preprocess_ms},{"run_ms",m.run_ms},{"postprocess_ms",m.postprocess_ms},{"queue_ms",m.queue_ms},
            {"latency_p50_ms",m.latency_p50_ms},{"latency_p95_ms",m.latency_p95_ms},
            {"active_model",view.active_model},{"effective_format",view.effective_format},{"model_state",view.model_state},
            {"model_fingerprint",view.model_fingerprint},{"model_generation",view.model_generation}};
        std::ofstream output(options.report);output<<report.dump(2);
        if(!output)throw std::runtime_error("Cannot write smoke report");
        if(!passed)throw std::runtime_error("Application smoke failed");
    }
    spdlog::info("Normal shutdown after {} frames",rendered);return 0;
}
}
int WINAPI wWinMain(HINSTANCE,HINSTANCE,PWSTR,int) {
    try{return run();}catch(const std::exception& e) {
        spdlog::error("Fatal: {}",e.what());
        if(!wcsstr(GetCommandLineW(),L"--frames")&&!wcsstr(GetCommandLineW(),L"--smoke-test"))MessageBoxA(nullptr,e.what(),"NoLimit",MB_OK|MB_ICONERROR);
        return 1;
    }
}
