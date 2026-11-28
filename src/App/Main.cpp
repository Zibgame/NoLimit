#include <NoLimit/App/Pipeline.hpp>
#include <NoLimit/Core/Windows.hpp>
#include <NoLimit/Renderer/Renderer.hpp>
#include <NoLimit/Renderer/Window.hpp>
#include <NoLimit/UI/Overlay.hpp>
#include <NoLimit/Profiling/Metrics.hpp>
#include <nlohmann/json.hpp>
#include <spdlog/sinks/basic_file_sink.h>
#include <spdlog/spdlog.h>
#include <shellapi.h>
#include <array>
#include <cmath>
#include <fstream>
#include <memory>

namespace {
using namespace nolimit;
std::filesystem::path executable_directory() {
    std::wstring buffer(32768,L'\0');
    const DWORD count=GetModuleFileNameW(nullptr,buffer.data(),static_cast<DWORD>(buffer.size()));
    if(!count || count==buffer.size()) throw std::runtime_error("Cannot locate executable");
    buffer.resize(count); return std::filesystem::path(buffer).parent_path();
}
struct Options {
    std::filesystem::path source,config,report;
    unsigned frames{};
    bool smoke{},warp{};
    renderer::WindowMode mode{renderer::WindowMode::overlay};
};
Options parse_options(const std::filesystem::path& directory) {
    int argc{};
    auto* raw=CommandLineToArgvW(GetCommandLineW(),&argc);
    if(!raw) throw std::runtime_error("CommandLineToArgvW failed");
    const std::unique_ptr<LPWSTR,decltype(&LocalFree)> arguments(raw,&LocalFree);
    Options options; options.config=directory/L"demo.json"; options.report=directory/L"smoke-report.json";
    for(int i=1;i<argc;++i) {
        const std::wstring arg=raw[i];
        const auto value=[&] { if(i+1>=argc) throw std::runtime_error("Missing command line value"); return std::wstring(raw[++i]); };
        if(arg==L"--source") options.source=value();
        else if(arg==L"--config") options.config=value();
        else if(arg==L"--report") options.report=value();
        else if(arg==L"--frames") {
            const auto text=value(); std::size_t end{};
            const auto count=std::stoul(text,&end);
            if(end!=text.size() || count<1 || count>1'000'000) throw std::runtime_error("Invalid frame count");
            options.frames=static_cast<unsigned>(count);
        } else if(arg==L"--smoke-test") options.smoke=true;
        else if(arg==L"--warp") options.warp=true;
        else if(arg==L"--windowed") options.mode=renderer::WindowMode::windowed;
        else if(arg==L"--overlay") options.mode=renderer::WindowMode::overlay;
        else throw std::runtime_error("Unknown argument");
    }
    if(options.smoke && !options.frames) options.frames=120;
    return options;
}
int run() {
    const auto directory=executable_directory();
    spdlog::set_default_logger(spdlog::basic_logger_mt("NoLimit",(directory/"NoLimit.log").string(),true));
    const auto options=parse_options(directory);
    std::ifstream input(options.config);
    if(!input) throw std::runtime_error("Cannot read rectangle configuration");
    const auto config=nlohmann::json::parse(input);
    const int width=config.at("window").at("width").get<int>();
    const int height=config.at("window").at("height").get<int>();
    if(width<320 || height<240 || width>8192 || height>8192) throw std::runtime_error("Invalid window dimensions");
    std::array<nolimit::Rectangle,64> rectangles{};
    std::size_t rectangle_count=0;
    for(const auto& item:config.at("rectangles")) {
        if(rectangle_count==rectangles.size()) throw std::runtime_error("Too many rectangles");
        auto& r=rectangles[rectangle_count++];
        r.bounds={item.at("x"),item.at("y"),item.at("width"),item.at("height")};
        const auto& c=item.at("color");
        r.color={c.at(0),c.at(1),c.at(2),c.at(3)};
        r.thickness=item.value("thickness",2.0F);
        const std::array values{r.bounds.x,r.bounds.y,r.bounds.width,r.bounds.height,
                                r.color.r,r.color.g,r.color.b,r.color.a,r.thickness};
        for(const float v:values) if(!std::isfinite(v)) throw std::runtime_error("Nonfinite rectangle value");
        if(r.bounds.width<=0 || r.bounds.height<=0 || r.thickness<=0) throw std::runtime_error("Invalid rectangle dimensions");
    }
    if(rectangle_count==0) throw std::runtime_error("At least one rectangle is required");
    ComApartment apartment;
    inference::OnnxRuntime runtime;
    const auto ort_version=runtime.version();
    renderer::Window window(width,height,options.mode);
    renderer::Renderer renderer(window.handle(),options.warp);
    ui::Overlay overlay(window,renderer);
    app::Pipeline pipeline(options.source);
    const std::string source_label=options.source.empty() ? "Synthetic test image" : options.source.filename().string();
    profiling::Metrics metrics;
    DetectionBatch latest;
    std::array<nolimit::Rectangle,max_detections> detected_rectangles{};
    unsigned rendered=0;
    bool alpha_ok=false,rectangle_ok=false;
    window.show();
    spdlog::info("Started NoLimit: backend={}, ORT={}, source={}",renderer.hardware()?"hardware":"WARP",ort_version,options.source.string());
    while(window.pump()) {
        pipeline.check_error();
        if(window.minimized()) { MsgWaitForMultipleObjectsEx(0,nullptr,100,QS_ALLINPUT,MWMO_INPUTAVAILABLE); continue; }
        HANDLE event=renderer.frame_event();
        const DWORD ready=MsgWaitForMultipleObjectsEx(1,&event,1000,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
        if(ready==WAIT_FAILED) throw std::runtime_error("Frame wait failed");
        if(ready!=WAIT_OBJECT_0) continue;
        const auto start=Clock::now();
        if(!renderer.begin_frame()) continue;
        pipeline.latest(latest);
        metrics.set_pipeline(latest,start);
        const bool quit=overlay.draw(metrics.snapshot(),rectangles[0],pipeline.captured(),pipeline.inferred(),
                                     pipeline.dropped(),pipeline.eof(),renderer.hardware(),ort_version,source_label);
        renderer.draw_rectangles(std::span(rectangles.data(),rectangle_count));
        if(options.smoke && rendered==0) {
            // Probe before ImGui: alpha-zero clear and a known opaque nolimit::Rectangle edge.
            const auto clear=renderer.read_pixel(renderer.width()-1,renderer.height()-1);
            alpha_ok=clear[3]==0;
            const nolimit::Rectangle probe{{8,8,32,24},{1,0,0,1},3};
            renderer.draw_rectangles(std::span(&probe,1));
            const auto red=renderer.read_pixel(9,9);
            rectangle_ok=red[2]>=250 && red[3]>=250 && red[0]<=5;
        }
        if(latest.width && latest.height) {
            const float sx=static_cast<float>(renderer.width())/static_cast<float>(latest.width);
            const float sy=static_cast<float>(renderer.height())/static_cast<float>(latest.height);
            for(std::size_t i=0;i<latest.count;++i) {
                const auto& b=latest.detections[i].bounds;
                detected_rectangles[i]={{b.x*sx,b.y*sy,b.width*sx,b.height*sy},{1,.8F,.15F,.85F},2};
            }
            renderer.draw_rectangles(std::span(detected_rectangles.data(),latest.count));
        }
        overlay.submit();
        metrics.record(start,milliseconds(Clock::now()-start));
        renderer.present();
        ++rendered;
        if(quit || (options.frames && rendered>=options.frames)) break;
    }
    pipeline.check_error();
    if(options.smoke) {
        const auto& m=metrics.snapshot();
        MONITORINFO monitor{}; monitor.cbSize=sizeof(monitor);
        if(!GetMonitorInfoW(MonitorFromWindow(window.handle(),MONITOR_DEFAULTTONEAREST),&monitor))
            throw std::runtime_error("Cannot verify overlay monitor");
        const bool monitor_covered=!window.overlay() ||
            (renderer.width()==static_cast<UINT>(monitor.rcMonitor.right-monitor.rcMonitor.left) &&
             renderer.height()==static_cast<UINT>(monitor.rcMonitor.bottom-monitor.rcMonitor.top));
        const bool passed=rendered==options.frames && alpha_ok && rectangle_ok && monitor_covered && pipeline.inferred()>0;
        const nlohmann::json report{{"passed",passed},{"frames",rendered},{"hardware",renderer.hardware()},
            {"overlay",window.overlay()},{"click_through",window.click_through()},
            {"width",renderer.width()},{"height",renderer.height()},{"monitor_covered",monitor_covered},
            {"ort_version",ort_version},{"transparent_pixel_verified",alpha_ok},{"rectangle_pixel_verified",rectangle_ok},
            {"captured",pipeline.captured()},{"inferred",pipeline.inferred()},{"dropped",pipeline.dropped()},
            {"fps",m.fps},{"frame_ms",m.frame_ms},{"capture_ms",m.capture_ms},
            {"inference_ms",m.inference_ms},{"frame_age_ms",m.frame_age_ms},{"render_cpu_ms",m.render_cpu_ms}};
        std::ofstream output(options.report);
        output<<report.dump(2);
        if(!output) throw std::runtime_error("Cannot write smoke report");
        if(!passed) throw std::runtime_error("Application smoke validation failed");
    }
    spdlog::info("Normal shutdown after {} rendered frames",rendered);
    return 0;
}
}
int WINAPI wWinMain(HINSTANCE,HINSTANCE,PWSTR,int) {
    try { return run(); }
    catch(const std::exception& error) {
        spdlog::error("Fatal: {}",error.what());
        // Automated bounded runs must never block on a modal message box.
        if(!wcsstr(GetCommandLineW(),L"--frames") && !wcsstr(GetCommandLineW(),L"--smoke-test"))
            MessageBoxA(nullptr,error.what(),"NoLimit",MB_OK|MB_ICONERROR);
        return 1;
    }
}
