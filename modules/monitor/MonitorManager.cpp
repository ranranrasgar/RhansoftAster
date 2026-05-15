#include "MonitorManager.h"
#include "../../core/logging/Logger.h"

namespace multiseat::modules::monitor {

std::vector<MonitorInfo> MonitorManager::enumerateMonitors() {
    std::vector<MonitorInfo> monitors;
    DISPLAY_DEVICEW dd;
    dd.cb = sizeof(dd);

    for (DWORD i = 0; EnumDisplayDevicesW(NULL, i, &dd, 0); ++i) {
        if (!(dd.StateFlags & DISPLAY_DEVICE_MIRRORING_DRIVER)) {
            MonitorInfo info;
            info.deviceName = dd.DeviceName;
            info.monitorName = dd.DeviceString;
            
            DISPLAY_DEVICEW ddMon;
            ddMon.cb = sizeof(ddMon);
            if (EnumDisplayDevicesW(dd.DeviceName, 0, &ddMon, 0)) {
                if (ddMon.DeviceString[0] != 0) {
                    info.monitorName = ddMon.DeviceString;
                }
            }

            DEVMODEW dm;
            dm.dmSize = sizeof(dm);
            if (EnumDisplaySettingsW(dd.DeviceName, ENUM_CURRENT_SETTINGS, &dm)) {
                info.x = dm.dmPosition.x;
                info.y = dm.dmPosition.y;
                info.width = dm.dmPelsWidth;
                info.height = dm.dmPelsHeight;
                info.refreshRate = dm.dmDisplayFrequency;
            } else {
                info.x = info.y = info.width = info.height = info.refreshRate = 0;
            }

            info.isPrimary = (dd.StateFlags & DISPLAY_DEVICE_PRIMARY_DEVICE);
            monitors.push_back(info);
            
            // Fix warning: avoid iterator-based string conversion
            multiseat::core::Logger::getInstance().info("Detected Display Device enumerated.");
        }
    }

    return monitors;
}

BOOL CALLBACK MonitorManager::MonitorEnumProc(HMONITOR, HDC, LPRECT, LPARAM) {
    return TRUE;
}

} // namespace multiseat::modules::monitor
