#include "InputManager.h"
#include "InputRouter.h"
#include "../../core/logging/Logger.h"
#include <vector>

namespace multiseat::modules::input {

std::vector<KeyboardInfo> InputManager::enumerateKeyboards() {
    std::vector<KeyboardInfo> keyboards;
    UINT numDevices = 0;

    if (GetRawInputDeviceList(NULL, &numDevices, sizeof(RAWINPUTDEVICELIST)) != 0) return keyboards;

    std::vector<RAWINPUTDEVICELIST> deviceList(numDevices);
    GetRawInputDeviceList(deviceList.data(), &numDevices, sizeof(RAWINPUTDEVICELIST));

    for (const auto& dev : deviceList) {
        if (dev.dwType == RIM_TYPEKEYBOARD) {
            KeyboardInfo info;
            info.hDevice = dev.hDevice;

            wchar_t name[1024];
            UINT nameSize = 1024;
            GetRawInputDeviceInfoW(dev.hDevice, RIDI_DEVICENAME, name, &nameSize);
            info.devicePath = name;

            RID_DEVICE_INFO deviceInfo;
            deviceInfo.cbSize = sizeof(RID_DEVICE_INFO);
            UINT infoSize = sizeof(RID_DEVICE_INFO);
            GetRawInputDeviceInfoW(dev.hDevice, RIDI_DEVICEINFO, &deviceInfo, &infoSize);

            info.vendorId = deviceInfo.keyboard.dwType;
            info.productId = deviceInfo.keyboard.dwSubType;
            info.productName = L"Keyboard (Standard)";
            if (info.devicePath.find(L"HID#") != std::wstring::npos) {
                info.productName = L"USB Input Device";
            }

            keyboards.push_back(info);
        }
    }
    return keyboards;
}

std::vector<MouseInfo> InputManager::enumerateMice() {
    std::vector<MouseInfo> mice;
    UINT numDevices = 0;
    GetRawInputDeviceList(NULL, &numDevices, sizeof(RAWINPUTDEVICELIST));
    std::vector<RAWINPUTDEVICELIST> deviceList(numDevices);
    GetRawInputDeviceList(deviceList.data(), &numDevices, sizeof(RAWINPUTDEVICELIST));

    for (const auto& dev : deviceList) {
        if (dev.dwType == RIM_TYPEMOUSE) {
            MouseInfo info;
            info.hDevice = dev.hDevice;

            wchar_t name[1024];
            UINT nameSize = 1024;
            GetRawInputDeviceInfoW(dev.hDevice, RIDI_DEVICENAME, name, &nameSize);
            info.devicePath = name;
            info.productName = L"Mouse (Standard)";

            mice.push_back(info);
        }
    }
    return mice;
}

bool InputManager::registerDevices(HWND hWnd, DWORD flags) {
    RAWINPUTDEVICE rid[2];

    rid[0].usUsagePage = 0x01;
    rid[0].usUsage = 0x06;
    rid[0].dwFlags = flags;
    rid[0].hwndTarget = hWnd;

    rid[1].usUsagePage = 0x01;
    rid[1].usUsage = 0x02;
    rid[1].dwFlags = (flags & ~RIDEV_NOLEGACY);
    rid[1].hwndTarget = hWnd;

    return RegisterRawInputDevices(rid, 2, sizeof(rid[0]));
}

static HHOOK g_mouseHook = NULL;
static bool g_hooksActive = false;

LRESULT CALLBACK LowLevelMouseProc(int nCode, WPARAM wParam, LPARAM lParam) {
    if (nCode < 0) return CallNextHookEx(g_mouseHook, nCode, wParam, lParam);

    if (nCode == HC_ACTION && g_hooksActive) {
        MSLLHOOKSTRUCT* pMouse = reinterpret_cast<MSLLHOOKSTRUCT*>(lParam);
        if ((pMouse->flags & LLMHF_INJECTED) == 0) {
            return 1;
        }
    }
    return CallNextHookEx(g_mouseHook, nCode, wParam, lParam);
}

void InputManager::startHooks() {
    if (!g_mouseHook) {
        g_mouseHook = SetWindowsHookEx(WH_MOUSE_LL, LowLevelMouseProc, GetModuleHandle(NULL), 0);
    }
}

void InputManager::stopHooks() {
    if (g_mouseHook) {
        UnhookWindowsHookEx(g_mouseHook);
        g_mouseHook = NULL;
    }
}

void InputManager::setHooksActive(bool active) {
    g_hooksActive = active;
}

bool InputManager::isHooksActive() {
    return g_hooksActive;
}

} // namespace multiseat::modules::input
