#include "InputRouter.h"
#include "../../core/logging/Logger.h"
#include "../cursor/CursorManager.h"
#include "../session/SeatSessionManager.h"
#include "InputManager.h"
#include <windows.h>
#include <cwctype>
#include <vector>

#ifndef MOUSEEVENTF_VIRTUALDESKTOP
#define MOUSEEVENTF_VIRTUALDESKTOP 0x4000
#endif

namespace multiseat::modules::input {

namespace {

std::wstring normalizeDevicePath(std::wstring p) {
    if (p.rfind(L"\\\\?\\", 0) == 0) p = p.substr(4);
    else if (p.rfind(L"\\\\.\\", 0) == 0) p = p.substr(4);
    else if (p.rfind(L"\\??\\", 0) == 0) p = p.substr(4);
    else if (p.rfind(L"??\\", 0) == 0) p = p.substr(3);

    std::wstring cleaned;
    cleaned.reserve(p.size());
    for (wchar_t c : p) {
        cleaned += static_cast<wchar_t>(towlower(c));
    }
    return cleaned;
}

std::wstring queryDevicePath(HANDLE hDevice) {
    if (!hDevice) return L"";
    wchar_t name[1024];
    UINT nameSize = static_cast<UINT>(std::size(name));
    if (GetRawInputDeviceInfoW(hDevice, RIDI_DEVICENAME, name, &nameSize) == static_cast<UINT>(-1)) {
        return L"";
    }
    return normalizeDevicePath(name);
}

HWND resolveTargetWindow(HWND hWnd, POINT screenPt) {
    if (!hWnd) return nullptr;
    HWND root = GetAncestor(hWnd, GA_ROOT);
    if (!root) root = hWnd;

    POINT clientPt = screenPt;
    ScreenToClient(root, &clientPt);
    HWND child = ChildWindowFromPointEx(root, clientPt, CWP_SKIPINVISIBLE);
    if (child && child != root) {
        return child;
    }
    return root;
}

struct ThreadInputScope {
    DWORD fgThread = 0;
    DWORD targetThread = 0;
    DWORD ourThread = 0;
    bool attachedFg = false;
    bool attachedUs = false;

    explicit ThreadInputScope(HWND targetRoot) {
        if (!targetRoot) return;
        ourThread = GetCurrentThreadId();
        fgThread = GetWindowThreadProcessId(GetForegroundWindow(), nullptr);
        targetThread = GetWindowThreadProcessId(targetRoot, nullptr);
        if (fgThread && targetThread && fgThread != targetThread) {
            attachedFg = AttachThreadInput(fgThread, targetThread, TRUE) != FALSE;
        }
        if (targetThread && ourThread != targetThread) {
            attachedUs = AttachThreadInput(ourThread, targetThread, TRUE) != FALSE;
        }
    }

    ~ThreadInputScope() {
        if (attachedUs) AttachThreadInput(ourThread, targetThread, FALSE);
        if (attachedFg) AttachThreadInput(fgThread, targetThread, FALSE);
    }
};

LPARAM buildKeyLParam(const RAWKEYBOARD& kb) {
    LPARAM lParam = 1;
    lParam |= (static_cast<LPARAM>(kb.MakeCode) << 16);
    if (kb.Flags & RI_KEY_E0) lParam |= (1 << 24);
    if (kb.Flags & RI_KEY_BREAK) {
        lParam |= (1 << 30);
        lParam |= (1u << 31);
    }
    return lParam;
}

INPUT buildKeyboardInput(const RAWKEYBOARD& kb) {
    INPUT input = {};
    input.type = INPUT_KEYBOARD;
    input.ki.wScan = kb.MakeCode;
    input.ki.dwFlags = KEYEVENTF_SCANCODE;
    if (kb.Flags & RI_KEY_BREAK) input.ki.dwFlags |= KEYEVENTF_KEYUP;
    if (kb.Flags & RI_KEY_E0) input.ki.dwFlags |= KEYEVENTF_EXTENDEDKEY;
    if (kb.VKey) input.ki.wVk = kb.VKey;
    return input;
}

void injectKeyboard(HWND hTarget, const RAWKEYBOARD& kb) {
    if (!hTarget || !IsWindow(hTarget)) return;

    HWND root = GetAncestor(hTarget, GA_ROOT);
    if (!root) root = hTarget;

    ThreadInputScope scope(root);
    AllowSetForegroundWindow(ASFW_ANY);

    LPARAM lParam = buildKeyLParam(kb);
    const bool isUp = (kb.Flags & RI_KEY_BREAK) != 0;
    const UINT msg = isUp ? WM_KEYUP : WM_KEYDOWN;

    // SendMessage + AttachThreadInput: lebih andal daripada PostMessage untuk app Win32
    SendMessage(hTarget, msg, kb.VKey, lParam);

    if (!isUp) {
        BYTE keyboardState[256] = {};
        GetKeyboardState(keyboardState);
        WCHAR chars[8] = {};
        int count = ToUnicode(kb.VKey, kb.MakeCode, keyboardState, chars, 7, 0);
        for (int i = 0; i < count; ++i) {
            SendMessage(hTarget, WM_CHAR, chars[i], lParam);
        }
    }
}

void reinjectPrimaryKeyboard(const RAWKEYBOARD& kb) {
    INPUT input = buildKeyboardInput(kb);
    if (SendInput(1, &input, sizeof(INPUT)) == 0) {
        multiseat::core::Logger::getInstance().warning(
            "SendInput keyboard failed, vk=" + std::to_string(kb.VKey) +
            " scan=" + std::to_string(kb.MakeCode) +
            " err=" + std::to_string(GetLastError()));
    }
}

void reinjectPrimaryMouse(const RAWMOUSE& mouse) {
    INPUT inputs[10] = {};
    int count = 0;

    if (mouse.lLastX != 0 || mouse.lLastY != 0) {
        inputs[count].type = INPUT_MOUSE;
        inputs[count].mi.dx = mouse.lLastX;
        inputs[count].mi.dy = mouse.lLastY;
        inputs[count].mi.dwFlags = MOUSEEVENTF_MOVE;
        if (mouse.usFlags & MOUSE_MOVE_ABSOLUTE) {
            inputs[count].mi.dwFlags |= MOUSEEVENTF_ABSOLUTE | MOUSEEVENTF_VIRTUALDESKTOP;
        }
        count++;
    }

    if (mouse.usButtonFlags & RI_MOUSE_LEFT_BUTTON_DOWN) { inputs[count].type = INPUT_MOUSE; inputs[count].mi.dwFlags = MOUSEEVENTF_LEFTDOWN; count++; }
    if (mouse.usButtonFlags & RI_MOUSE_LEFT_BUTTON_UP) { inputs[count].type = INPUT_MOUSE; inputs[count].mi.dwFlags = MOUSEEVENTF_LEFTUP; count++; }
    if (mouse.usButtonFlags & RI_MOUSE_RIGHT_BUTTON_DOWN) { inputs[count].type = INPUT_MOUSE; inputs[count].mi.dwFlags = MOUSEEVENTF_RIGHTDOWN; count++; }
    if (mouse.usButtonFlags & RI_MOUSE_RIGHT_BUTTON_UP) { inputs[count].type = INPUT_MOUSE; inputs[count].mi.dwFlags = MOUSEEVENTF_RIGHTUP; count++; }
    if (mouse.usButtonFlags & RI_MOUSE_MIDDLE_BUTTON_DOWN) { inputs[count].type = INPUT_MOUSE; inputs[count].mi.dwFlags = MOUSEEVENTF_MIDDLEDOWN; count++; }
    if (mouse.usButtonFlags & RI_MOUSE_MIDDLE_BUTTON_UP) { inputs[count].type = INPUT_MOUSE; inputs[count].mi.dwFlags = MOUSEEVENTF_MIDDLEUP; count++; }
    if (mouse.usButtonFlags & RI_MOUSE_WHEEL) {
        inputs[count].type = INPUT_MOUSE;
        inputs[count].mi.dwFlags = MOUSEEVENTF_WHEEL;
        inputs[count].mi.mouseData = static_cast<DWORD>(static_cast<SHORT>(mouse.usButtonData));
        count++;
    }

    if (count > 0) SendInput(count, inputs, sizeof(INPUT));
}

bool windowOwnedByUser(HWND hwnd, const std::wstring& expectedUser) {
    if (!hwnd || !IsWindow(hwnd) || expectedUser.empty()) return false;

    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (!pid) return false;

    HANDLE hProc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!hProc) return false;

    HANDLE hToken = nullptr;
    if (!OpenProcessToken(hProc, TOKEN_QUERY, &hToken)) {
        CloseHandle(hProc);
        return false;
    }

    DWORD tokenInfoLen = 0;
    GetTokenInformation(hToken, TokenUser, nullptr, 0, &tokenInfoLen);
    std::vector<BYTE> tokenBuf(tokenInfoLen);
    bool ok = false;
    if (GetTokenInformation(hToken, TokenUser, tokenBuf.data(), tokenInfoLen, &tokenInfoLen)) {
        auto* tokenUser = reinterpret_cast<TOKEN_USER*>(tokenBuf.data());
        wchar_t name[256] = {};
        wchar_t domain[256] = {};
        DWORD nameLen = 256;
        DWORD domainLen = 256;
        SID_NAME_USE sidType;
        if (LookupAccountSidW(nullptr, tokenUser->User.Sid, name, &nameLen, domain, &domainLen, &sidType)) {
            ok = (_wcsicmp(name, expectedUser.c_str()) == 0);
        }
    }

    CloseHandle(hToken);
    CloseHandle(hProc);
    return ok;
}

struct EnumSeatWindowCtx {
    int wsId;
    std::wstring username;
    POINT pt;
    HMONITOR targetMonitor;
    HWND best = nullptr;
};

BOOL CALLBACK EnumSeatWindowProc(HWND hwnd, LPARAM lParam) {
    auto* ctx = reinterpret_cast<EnumSeatWindowCtx*>(lParam);
    if (!IsWindowVisible(hwnd)) return TRUE;
    if (GetWindow(hwnd, GW_OWNER)) return TRUE;

    wchar_t cls[64] = {};
    GetClassNameW(hwnd, cls, 64);
    if (wcscmp(cls, L"MultiseatCursorWindow") == 0) return TRUE;
    if (wcscmp(cls, L"RyzerServiceSink") == 0) return TRUE;

    RECT wr;
    if (!GetWindowRect(hwnd, &wr)) return TRUE;
    POINT center = { (wr.left + wr.right) / 2, (wr.top + wr.bottom) / 2 };
    if (MonitorFromPoint(center, MONITOR_DEFAULTTONULL) != ctx->targetMonitor) return TRUE;

    if (!windowOwnedByUser(hwnd, ctx->username)) return TRUE;

    ctx->best = hwnd;
    return FALSE;
}

HWND resolveSecondaryFocus(int wsId) {
    using multiseat::modules::session::SeatSessionManager;
    auto& seats = SeatSessionManager::getInstance();
    if (!seats.isLoggedIn(wsId)) return nullptr;

    const std::wstring seatUser = seats.getUsername(wsId);
    if (seatUser.empty()) return nullptr;

    auto& cm = multiseat::modules::cursor::CursorManager::getInstance();
    HWND hFocus = cm.getVirtualFocus(wsId);
    if (hFocus && IsWindow(hFocus) && windowOwnedByUser(hFocus, seatUser)) {
        return hFocus;
    }

    auto* cursor = cm.getCursor(wsId);
    if (!cursor) return nullptr;

    POINT pt = cursor->getScreenPoint();
    HWND atPoint = resolveTargetWindow(WindowFromPoint(pt), pt);
    if (atPoint && windowOwnedByUser(atPoint, seatUser)) {
        cursor->setVirtualFocus(atPoint);
        return atPoint;
    }

    HMONITOR mon = MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST);
    EnumSeatWindowCtx ctx{ wsId, seatUser, pt, mon, nullptr };
    EnumWindows(EnumSeatWindowProc, reinterpret_cast<LPARAM>(&ctx));
    if (ctx.best) {
        cursor->setVirtualFocus(ctx.best);
    }
    return ctx.best;
}

} // namespace

InputRouter& InputRouter::getInstance() {
    static InputRouter instance;
    return instance;
}

void InputRouter::assignDevicePathToWorkstation(const std::wstring& devicePath, int workstationId) {
    if (devicePath.empty()) return;
    std::lock_guard<std::mutex> lock(m_mutex);
    m_pathMap[normalizeDevicePath(devicePath)] = workstationId;
}

void InputRouter::assignDeviceToWorkstation(HANDLE hDevice, int workstationId) {
    assignDevicePathToWorkstation(queryDevicePath(hDevice), workstationId);
    std::lock_guard<std::mutex> lock(m_mutex);
    m_deviceMap[hDevice] = workstationId;
}

int InputRouter::getWorkstationId(HANDLE hDevice) {
    std::wstring path = queryDevicePath(hDevice);
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (!path.empty()) {
            auto pit = m_pathMap.find(path);
            if (pit != m_pathMap.end()) return pit->second;
        }
        auto it = m_deviceMap.find(hDevice);
        if (it != m_deviceMap.end()) return it->second;
    }
    return -1;
}

void InputRouter::setRoutingCallback(InputCallback callback) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_callback = callback;
}

void InputRouter::handleRawInput(HRAWINPUT hRawInput) {
    UINT dwSize = 0;
    GetRawInputData(hRawInput, RID_INPUT, NULL, &dwSize, sizeof(RAWINPUTHEADER));
    if (dwSize == 0) return;

    BYTE stackBuffer[512];
    LPBYTE lpb = stackBuffer;
    if (dwSize > sizeof(stackBuffer)) {
        lpb = static_cast<LPBYTE>(malloc(dwSize));
        if (!lpb) return;
    }

    if (GetRawInputData(hRawInput, RID_INPUT, lpb, &dwSize, sizeof(RAWINPUTHEADER)) != dwSize) {
        if (lpb != stackBuffer) free(lpb);
        return;
    }

    RAWINPUT* raw = reinterpret_cast<RAWINPUT*>(lpb);
    if (raw->header.hDevice == NULL) {
        if (lpb != stackBuffer) free(lpb);
        return;
    }

    InputEvent event;
    event.hDevice = raw->header.hDevice;
    int wsId = getWorkstationId(event.hDevice);
    const bool hooksActive = InputManager::isHooksActive();

    if (raw->header.dwType == RIM_TYPEKEYBOARD) {
        event.type = DeviceType::Keyboard;
        event.data.keyboard = raw->data.keyboard;

        if (wsId <= 1) {
            if (hooksActive) {
                reinjectPrimaryKeyboard(raw->data.keyboard);
            }
            // Jika hook tidak aktif, biarkan Windows menangani keyboard WS1 secara native
        } else if (wsId > 1) {
            if (!multiseat::modules::session::SeatSessionManager::getInstance().isLoggedIn(wsId)) {
                // ASTER: keyboard WS2+ hanya aktif setelah login Windows seat tersebut
            } else {
                HWND hFocus = resolveSecondaryFocus(wsId);
                if (hFocus) {
                    injectKeyboard(hFocus, raw->data.keyboard);
                }
            }
        }
    } else if (raw->header.dwType == RIM_TYPEMOUSE) {
        event.type = DeviceType::Mouse;
        event.data.mouse = raw->data.mouse;

        if ((wsId <= 1) && hooksActive) {
            reinjectPrimaryMouse(raw->data.mouse);
        } else if (wsId > 1) {
            multiseat::modules::cursor::CursorManager::getInstance().handleInput(wsId, event);
        }
    }

    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_callback) {
        m_callback(event, wsId);
    }

    if (lpb != stackBuffer) free(lpb);
}

} // namespace multiseat::modules::input
