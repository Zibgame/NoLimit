#include <NoLimit/UI/WebControl.hpp>
#include "SettingsJson.hpp"
#include <NoLimit/Core/Windows.hpp>
#include <NoLimit/Core/Keybind.hpp>
#include <NoLimit/Aiming/Makcu.hpp>
#include <httplib.h>
#include <nlohmann/json.hpp>
#include <bcrypt.h>
#include <shellapi.h>
#include <atomic>
#include <fstream>
#include <iomanip>
#include <mutex>
#include <sstream>
#include <thread>
#include <algorithm>

namespace nolimit::ui {
namespace {
using Json=nlohmann::json;
using settings_codec::known_keys;
using settings_codec::parse_settings;
using settings_codec::settings_json;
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
bool studio_ready() {
    httplib::Client studio("127.0.0.1",9888);
    studio.set_connection_timeout(0,200000);
    studio.set_read_timeout(0,200000);
    const auto response=studio.Get("/api/health");
    if(!response || response->status!=200)return false;
    const auto health=Json::parse(response->body,nullptr,false);
    return health.is_object() && health.contains("application") && health["application"]=="NoLimitStudio";
}

bool start_studio(const std::filesystem::path& directory) {
    std::error_code error;
    for(const auto& folder:{directory/"training"/"studio",directory.parent_path()/"NoLimitStudio"}) {
        const auto script=folder/"server.py";
        if(!std::filesystem::is_regular_file(script,error))continue;
        if(studio_ready())return true;
        for(const auto& python:{folder/".venv"/"Scripts"/"python.exe",
                               std::filesystem::path(L"D:/NoLimit-training/venv/Scripts/python.exe")}) {
            if(!std::filesystem::is_regular_file(python,error))continue;
            auto command=L"\""+python.wstring()+L"\" \""+script.wstring()+L"\"";
            STARTUPINFOW startup{};startup.cb=sizeof(startup);
            PROCESS_INFORMATION process{};
            if(!CreateProcessW(python.c_str(),command.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,
                               nullptr,folder.c_str(),&startup,&process))return false;
            CloseHandle(process.hThread);
            CloseHandle(process.hProcess);
            return true;
        }
    }
    return false;
}
}
struct WebControl::Impl {
    Impl(const std::filesystem::path& root,WebSettings initial,std::vector<std::string> screens,int preferred,
         bool load_saved,bool save) : directory(root),monitors(std::move(screens)),settings(std::move(initial)),persist(save) {
        if(monitors.empty())throw std::invalid_argument("No monitors for web controller");
        storage=std::filesystem::is_directory(directory/"runtime")?directory/"data":directory;
        if(persist)std::filesystem::create_directories(storage);
        const auto configuration=storage/"nolimit.settings.json";
        if(persist) {
            std::error_code error;
            if(std::filesystem::is_directory(directory/"runtime",error))start_studio(directory);
        }
        if(load_saved && std::filesystem::exists(configuration)) {
            try {
                std::ifstream input(configuration);Json j;input>>j;
                if(j.contains("tiger") && j["tiger"].is_object()) {
                    j["tiger"].erase("clickHoldMs");
                    j["tiger"].erase("clickActivation");
                }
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
                    {"model",state.model},{"source",state.source},{"error",state.status},{"captureWarning",state.capture_warning},
                    {"streamVisibility",state.stream_visibility},{"demo",state.demo},
                    {"requestedModel",state.requested_model},{"activeModel",state.active_model},{"modelState",state.model_state},
                    {"modelError",state.model_error},{"modelFingerprint",state.model_fingerprint},{"modelGeneration",state.model_generation},
                    {"inputWidth",state.input_width},{"inputHeight",state.input_height},{"classCount",state.model_classes},{"effectiveFormat",state.effective_format},
                    {"classNames",state.class_names},{"headClasses",state.head_classes},
                    {"clickStatus",state.click_status},{"aimStatus",state.aim_status},
                    {"hardware",state.hardware},{"ort",state.version},{"aimPaused",makcu_test.load()!=0},{"tigerActive",state.tiger_active},{"tigerTargetX",state.tiger_target_x},{"tigerTargetY",state.tiger_target_y},{"tigerScreenX",state.tiger_screen_x},{"tigerScreenY",state.tiger_screen_y},{"tigerTargetScore",state.tiger_target_score},{"tigerAimPhase",state.tiger_aim_phase},{"tigerShotsFired",state.tiger_shots_fired},{"tigerShotsHit",state.tiger_shots_hit}}}});
        });
        server.Get("/api/models",[this](const auto&,auto& response) {
            auto entries=catalog();
            for(auto& entry:entries){const auto path=directory/entry.at("path").template get<std::string>();entry["available"]=std::filesystem::is_regular_file(path);entry["bytes"]=entry["available"].template get<bool>()?std::filesystem::file_size(path):0;}
            respond(response,{{"models",entries}});
        });
        server.Post("/api/studio/open",[this](const auto&,auto& response) {
            if(!start_studio(directory)) {
                respond(response,{{"error","Training Studio or its Python environment was not found."}},404);
                return;
            }
            const auto deadline=Clock::now()+std::chrono::seconds(3);
            while(!studio_ready()) {
                if(Clock::now()>=deadline)throw std::runtime_error("Training Studio did not respond on port 9888.");
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
            }
            const auto result=ShellExecuteW(nullptr,L"open",L"http://127.0.0.1:9888/#train",nullptr,nullptr,SW_SHOWNORMAL);
            if(reinterpret_cast<INT_PTR>(result)<=32)throw std::runtime_error("Could not open Training Studio in the browser.");
            respond(response,{{"started",true}});
        });
        server.Post("/api/models/select",[this](const auto& request,auto& response) {
            const auto id=Json::parse(request.body).at("id").template get<std::string>();
            for(const auto& entry:catalog())if(entry.at("id")==id) {
                const auto relative=entry.at("path").template get<std::string>();
                if(!std::filesystem::is_regular_file(directory/relative))throw std::invalid_argument("Modele absent du disque");
                const int catalog_head=entry.value("headClass",-1);
                const auto revision=update({{"model",{{"path",relative}}},{"heads",{{"classId",catalog_head>=0?catalog_head:-2}}},
                    {"tiger",{{"aimClassFilter",-1}}},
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
                ports.push_back({{"port",p.name},{"label",p.label},{"candidate",p.makcu_candidate},{"toolkitForwarding",p.toolkit_forwarding}});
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
                const auto requested=input.value("port",std::string{"Auto"});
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
                {"version","Import local"},{"path",relative},{"format",0},{"headClass",-2},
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
