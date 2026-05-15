#include <windows.h>
#include <iostream>
#include <vector>
#include <string>
#include "../../core/logging/Logger.h"

using namespace multiseat::core;

// Ensure constants are defined
#ifndef CDS_UPDATEREGISTRY
#define CDS_UPDATEREGISTRY 0x00000001
#endif
#ifndef CDS_NOFLUSH
#define CDS_NOFLUSH 0x00000008
#endif

void ExtendDisplays() {
    Logger::getInstance().info("Starting Auto-Extend Display Logic...");
    DISPLAY_DEVICEW dd;
    dd.cb = sizeof(dd);

    for (DWORD i = 0; EnumDisplayDevicesW(NULL, i, &dd, 0); ++i) {
        if (dd.StateFlags & DISPLAY_DEVICE_MIRRORING_DRIVER) continue;

        // Try to extend if not already attached
        if (!(dd.StateFlags & DISPLAY_DEVICE_ATTACHED_TO_DESKTOP)) {
            DEVMODEW dm;
            dm.dmSize = sizeof(dm);
            if (EnumDisplaySettingsW(dd.DeviceName, ENUM_REGISTRY_SETTINGS, &dm)) {
                dm.dmFields = DM_POSITION | DM_PELSWIDTH | DM_PELSHEIGHT;
                dm.dmPosition.x = 1920 * i; 
                dm.dmPosition.y = 0;
                
                // Explicit 5 arguments with proper casting
                LONG res = ChangeDisplaySettingsExW(dd.DeviceName, &dm, (HWND)NULL, (DWORD)(CDS_UPDATEREGISTRY | CDS_NOFLUSH), (LPVOID)NULL);
                if (res == DISP_CHANGE_SUCCESSFUL) {
                    Logger::getInstance().info("Extension applied for display " + std::to_string(i));
                }
            }
        }
    }
    // Flush changes
    ChangeDisplaySettingsExW(NULL, NULL, NULL, 0, NULL);
}

void RunServiceLogic() {
    Logger::getInstance().info("Rhansoft Service Engine Active.");
    ExtendDisplays();
    while (true) { Sleep(1000); }
}

int main(int argc, char* argv[]) {
    bool showConsole = false;
    for (int i = 1; i < argc; ++i) {
        if (std::string(argv[i]) == "--console") showConsole = true;
    }
    if (!showConsole) FreeConsole();
    RunServiceLogic();
    return 0;
}
