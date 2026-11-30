#include <NoLimit/Profiling/Metrics.hpp>
#include <NoLimit/Core/Windows.hpp>
#include <psapi.h>
#include <dxgi1_4.h>
#include <algorithm>
namespace nolimit::profiling {
void Metrics::record(const Clock::time_point now, const double cpu) noexcept {
    if (previous_ != Clock::time_point{}) {
        const double elapsed = milliseconds(now - previous_);
        snapshot_.frame_ms = elapsed;
        if (elapsed > 0.0) {
            const double fps = 1000.0 / elapsed;
            snapshot_.fps = snapshot_.fps == 0.0 ? fps : snapshot_.fps * 0.9 + fps * 0.1;
        }
    }
    previous_ = now;
    snapshot_.render_cpu_ms = cpu;
    if(last_resources_==Clock::time_point{} || now-last_resources_>=std::chrono::seconds(1)) {
        FILETIME created{},exited{},kernel{},user{};
        if(GetProcessTimes(GetCurrentProcess(),&created,&exited,&kernel,&user)) {
            const auto ticks=(static_cast<std::uint64_t>(kernel.dwHighDateTime)<<32)+kernel.dwLowDateTime+
                (static_cast<std::uint64_t>(user.dwHighDateTime)<<32)+user.dwLowDateTime;
            SYSTEM_INFO system{};GetSystemInfo(&system);
            if(last_resources_!=Clock::time_point{})snapshot_.cpu_percent=std::clamp((ticks-last_cpu_ticks_)*.0001/milliseconds(now-last_resources_)/system.dwNumberOfProcessors*100.0,0.0,100.0);
            last_cpu_ticks_=ticks;
        }
        PROCESS_MEMORY_COUNTERS memory{};memory.cb=sizeof(memory);
        if(GetProcessMemoryInfo(GetCurrentProcess(),&memory,sizeof(memory)))snapshot_.ram_mb=memory.WorkingSetSize/(1024.0*1024);
        ComPtr<IDXGIFactory1> factory;ComPtr<IDXGIAdapter1> adapter;ComPtr<IDXGIAdapter3> adapter3;
        if(SUCCEEDED(CreateDXGIFactory1(IID_PPV_ARGS(factory.GetAddressOf()))) && SUCCEEDED(factory->EnumAdapters1(0,&adapter)) && SUCCEEDED(adapter.As(&adapter3))) {
            DXGI_QUERY_VIDEO_MEMORY_INFO gpu{};
            if(SUCCEEDED(adapter3->QueryVideoMemoryInfo(0,DXGI_MEMORY_SEGMENT_GROUP_LOCAL,&gpu))){snapshot_.vram_mb=gpu.CurrentUsage/(1024.0*1024);snapshot_.vram_budget_mb=gpu.Budget/(1024.0*1024);}
        }
        if(age_count_){auto sorted=ages_;std::sort(sorted.begin(),sorted.begin()+static_cast<std::ptrdiff_t>(age_count_));snapshot_.latency_p50_ms=sorted[(age_count_-1)/2];snapshot_.latency_p95_ms=sorted[static_cast<std::size_t>((age_count_-1)*.95)];}
        last_resources_=now;
    }
}
void Metrics::set_pipeline(const DetectionBatch& batch, const Clock::time_point now) noexcept {
    if(batch.sequence && batch.sequence!=last_sequence_) {
        if(batch.sequence>last_sequence_ && last_completed_!=Clock::time_point{} && batch.completed>last_completed_) {
            const double fps=1000.0/milliseconds(batch.completed-last_completed_);
            snapshot_.inference_fps=snapshot_.inference_fps==0 ? fps : snapshot_.inference_fps*.9+fps*.1;
        } else snapshot_.inference_fps=0;
        last_sequence_=batch.sequence;last_completed_=batch.completed;
        if(batch.captured!=Clock::time_point{}){ages_[age_cursor_++%ages_.size()]=std::max(0.0,milliseconds(now-batch.captured));age_count_=std::min(age_count_+1,ages_.size());}
    }
    snapshot_.scene_motion_ms=batch.scene_motion_ms;snapshot_.scene_quality=batch.scene_quality;
    snapshot_.capture_ms = batch.capture_ms;
    snapshot_.inference_ms = batch.inference_ms;
    snapshot_.queue_ms=batch.queue_ms;snapshot_.preprocess_ms=batch.preprocess_ms;snapshot_.run_ms=batch.run_ms;snapshot_.postprocess_ms=batch.postprocess_ms;
    snapshot_.frame_age_ms = batch.captured == Clock::time_point{} ? 0.0 : milliseconds(now - batch.captured);
    if(last_completed_!=Clock::time_point{} && now-last_completed_>std::chrono::milliseconds(500))snapshot_.inference_fps=0;
}
}
