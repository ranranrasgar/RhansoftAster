#include "MonitorManager.h"
#include "../../core/logging/Logger.h"

namespace multiseat::modules::monitor {

std::vector<MonitorInfo> MonitorManager::enumerateMonitors() {
    std::vector<MonitorInfo> monitors;
    DISPLAY_DEVICEW dd;
    dd.cb = sizeof(dd);

    for (DWORD i = 0; EnumDisplayDevicesW(NULL, i, &dd, 0); ++i) {
        // Skip mirroring drivers (virtual displays)
        if (dd.StateFlags & DISPLAY_DEVICE_MIRRORING_DRIVER) continue;

        // For each adapter, we check if there is an ACTUAL monitor attached
        DISPLAY_DEVICEW ddMon;
        ddMon.cb = sizeof(ddMon);
        
        // We only add it if EnumDisplayDevices on the device name finds a monitor
        if (EnumDisplayDevicesW(dd.DeviceName, 0, &ddMon, 0)) {
            // IMPORTANT: If DeviceString is empty or contains the same name as the adapter, 
            // it's likely not a real monitor. We also check if it's active.
            if (ddMon.DeviceString[0] != 0 && (dd.StateFlags & DISPLAY_DEVICE_ATTACHED_TO_DESKTOP)) {
                MonitorInfo info;
                info.deviceName = dd.DeviceName;
                info.monitorName = ddMon.DeviceString;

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
                
                multiseat::core::Logger::getInstance().info("Monitor Verified: " + std::string(info.deviceName.begin(), info.deviceName.end()));
            }
        }
    }

    return monitors;
}

BOOL CALLBACK MonitorManager::MonitorEnumProc(HMONITOR, HDC, LPRECT, LPARAM) {
    return TRUE;
}

} // namespace multiseat::modules::monitor
