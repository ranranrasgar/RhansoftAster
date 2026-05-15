#pragma once
#include <string>
#include <vector>
#include <windows.h>

namespace multiseat::modules::monitor {

struct MonitorInfo {
    std::wstring deviceName;
    std::wstring monitorName;
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
    int refreshRate = 0;
    bool isPrimary = false;
    HMONITOR hMonitor = nullptr;
};

class MonitorManager {
public:
    static std::vector<MonitorInfo> enumerateMonitors();
    
private:
    static BOOL CALLBACK MonitorEnumProc(HMONITOR hMonitor, HDC hdcMonitor, LPRECT lprcMonitor, LPARAM dwData);
};

} // namespace multiseat::modules::monitor
