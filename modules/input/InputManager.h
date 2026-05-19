#pragma once
#include <string>
#include <vector>
#include <windows.h>

namespace multiseat::modules::input {

struct KeyboardInfo {
    HANDLE hDevice = nullptr;
    std::wstring devicePath;
    std::wstring productName;
    std::wstring manufacturer;
    int vendorId = 0;
    int productId = 0;
};

struct MouseInfo {
    HANDLE hDevice = nullptr;
    std::wstring devicePath;
    std::wstring productName;
    int vendorId = 0;
    int productId = 0;
    int buttonCount = 0;
    int sampleRate = 0;
};

class InputManager {
public:
    static std::vector<KeyboardInfo> enumerateKeyboards();
    static std::vector<MouseInfo> enumerateMice();
    
    // Register for raw input (needed for Phase 5)
    static bool registerDevices(HWND hWnd, DWORD flags = RIDEV_INPUTSINK | RIDEV_NOLEGACY);

    // Global Hooks
    static void startHooks();
    static void stopHooks();
    static void setHooksActive(bool active);
    static bool isHooksActive();
};

} // namespace multiseat::modules::input
