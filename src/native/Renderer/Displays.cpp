#include <NoLimit/Renderer/Displays.hpp>
#include <algorithm>
#include <exception>
namespace nolimit::renderer {
namespace {
struct Collector {
    std::vector<Display> displays;
    std::exception_ptr error;
    static BOOL CALLBACK add(HMONITOR handle,HDC,LPRECT,LPARAM context) {
        auto& self=*reinterpret_cast<Collector*>(context);
        try {
            MONITORINFOEXW info{};info.cbSize=sizeof(info);
            if(!GetMonitorInfoW(handle,&info))throw std::runtime_error("Monitor information unavailable");
            std::string device;
            for(const auto* c=info.szDevice;*c;++c)device.push_back(static_cast<char>(*c));
            self.displays.push_back({handle,info.rcMonitor,(info.dwFlags&MONITORINFOF_PRIMARY)!=0,device});
            return TRUE;
        } catch(...) {self.error=std::current_exception();return FALSE;}
    }
};
}
std::vector<Display> enumerate_displays() {
    Collector collector;collector.displays.reserve(8);
    const auto ok=EnumDisplayMonitors(nullptr,nullptr,&Collector::add,reinterpret_cast<LPARAM>(&collector));
    if(collector.error)std::rethrow_exception(collector.error);
    if(!ok || collector.displays.empty())throw std::runtime_error("No monitors available");
    std::sort(collector.displays.begin(),collector.displays.end(),[](const Display& a,const Display& b) {
        if(a.primary!=b.primary)return a.primary;
        if(a.bounds.left!=b.bounds.left)return a.bounds.left<b.bounds.left;
        return a.bounds.top<b.bounds.top;
    });
    for(std::size_t i=0;i<collector.displays.size();++i) {
        auto& d=collector.displays[i];
        d.label="Ecran "+std::to_string(i+1)+" | "+d.label+" | "+
            std::to_string(d.bounds.right-d.bounds.left)+"x"+std::to_string(d.bounds.bottom-d.bounds.top);
    }
    return collector.displays;
}
}
