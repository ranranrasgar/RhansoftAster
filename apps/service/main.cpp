#include <windows.h>
#include <iostream>
#include <vector>
#include <string>
#include "../../core/logging/Logger.h"
#include "../../modules/input/InputManager.h"
#include "../../modules/input/InputRouter.h"
#include "../../modules/cursor/CursorManager.h"

using namespace multiseat::modules::input;
using namespace multiseat::modules::cursor;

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
    Logger::getInstance().info("RyzeR Service Engine Active.");
    ExtendDisplays();

    // Initialize Input
    InputManager::startHooks();
    InputManager::setHooksActive(true);

    // Register for raw input (we need a window for this)
    HWND hWnd = CreateWindowExA(0, "STATIC", "InputSink", 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, NULL, NULL);
    InputManager::registerDevices(hWnd);

    Logger::getInstance().info("Input routing and hooks initialized.");

    // Message loop for Raw Input and Hooks
    MSG msg;
    while (GetMessage(&msg, NULL, 0, 0)) {
        if (msg.message == WM_INPUT) {
            InputRouter::getInstance().handleRawInput((HRAWINPUT)msg.lParam);
        }
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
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
