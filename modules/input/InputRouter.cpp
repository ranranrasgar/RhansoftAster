#include "InputRouter.h"
#include "../../core/logging/Logger.h"
#include "../cursor/CursorManager.h"
#include <windows.h>

#ifndef MOUSEEVENTF_VIRTUALDESKTOP
#define MOUSEEVENTF_VIRTUALDESKTOP 0x4000
#endif

namespace multiseat::modules::input {

InputRouter& InputRouter::getInstance() {
    static InputRouter instance;
    return instance;
}

void InputRouter::assignDeviceToWorkstation(HANDLE hDevice, int workstationId) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_deviceMap[hDevice] = workstationId;
    multiseat::core::Logger::getInstance().info("Device assigned to Workstation " + std::to_string(workstationId));
}

int InputRouter::getWorkstationId(HANDLE hDevice) {
    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = m_deviceMap.find(hDevice);
    return (it != m_deviceMap.end()) ? it->second : -1; // -1 means unassigned
}

void InputRouter::setRoutingCallback(InputCallback callback) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_callback = callback;
}

void InputRouter::handleRawInput(HRAWINPUT hRawInput) {
    UINT dwSize;
    GetRawInputData(hRawInput, RID_INPUT, NULL, &dwSize, sizeof(RAWINPUTHEADER));
    
    if (dwSize == 0) return;

    BYTE stackBuffer[256];
    LPBYTE lpb = stackBuffer;

    if (dwSize > 256) {
        // Fallback for unusually large raw input (should be rare)
        lpb = (LPBYTE)malloc(dwSize);
    }

    if (GetRawInputData(hRawInput, RID_INPUT, lpb, &dwSize, sizeof(RAWINPUTHEADER)) != dwSize) {
        if (lpb != stackBuffer) free(lpb);
        return;
    }

    RAWINPUT* raw = reinterpret_cast<RAWINPUT*>(lpb);
    InputEvent event;
    event.hDevice = raw->header.hDevice;
    
    int wsId = getWorkstationId(event.hDevice);

    if (raw->header.dwType == RIM_TYPEKEYBOARD) {
        // Ignore synthetic/injected input to prevent infinite loops
        if (raw->header.hDevice == NULL) {
            if (lpb != stackBuffer) free(lpb);
            return;
        }

        event.type = DeviceType::Keyboard;
        event.data.keyboard = raw->data.keyboard;
        
        if (wsId == 1 || wsId == -1) {
            INPUT input = {0};
            input.type = INPUT_KEYBOARD;
            input.ki.wVk = raw->data.keyboard.VKey;
            input.ki.wScan = raw->data.keyboard.MakeCode;
            input.ki.dwFlags = (raw->data.keyboard.Flags & RI_KEY_BREAK) ? KEYEVENTF_KEYUP : 0;
            if (raw->data.keyboard.Flags & RI_KEY_E0) input.ki.dwFlags |= KEYEVENTF_EXTENDEDKEY;
            SendInput(1, &input, sizeof(INPUT));
        }
    } 
    else if (raw->header.dwType == RIM_TYPEMOUSE) {
        // Ignore synthetic/injected input to prevent infinite loops
        if (raw->header.hDevice == NULL) {
            if (lpb != stackBuffer) free(lpb);
            return;
        }

        event.type = DeviceType::Mouse;
        event.data.mouse = raw->data.mouse;
        
        if (wsId == 1 || wsId == -1) {
            INPUT inputs[10] = {0};
            int count = 0;
            
            if (raw->data.mouse.lLastX != 0 || raw->data.mouse.lLastY != 0) {
                inputs[count].type = INPUT_MOUSE;
                inputs[count].mi.dx = raw->data.mouse.lLastX;
                inputs[count].mi.dy = raw->data.mouse.lLastY;
                
                // Fix: Handle absolute mouse movement properly with multi-monitor support
                inputs[count].mi.dwFlags = MOUSEEVENTF_MOVE;
                if (raw->data.mouse.usFlags & MOUSE_MOVE_ABSOLUTE) {
                    inputs[count].mi.dwFlags |= MOUSEEVENTF_ABSOLUTE;
                    // Always include virtual desktop for absolute coordinates to reach all monitors
                    inputs[count].mi.dwFlags |= MOUSEEVENTF_VIRTUALDESKTOP;
                }
                count++;
            }
            
            if (raw->data.mouse.usButtonFlags & RI_MOUSE_LEFT_BUTTON_DOWN) { inputs[count].type = INPUT_MOUSE; inputs[count].mi.dwFlags = MOUSEEVENTF_LEFTDOWN; count++; }
            if (raw->data.mouse.usButtonFlags & RI_MOUSE_LEFT_BUTTON_UP) { inputs[count].type = INPUT_MOUSE; inputs[count].mi.dwFlags = MOUSEEVENTF_LEFTUP; count++; }
            if (raw->data.mouse.usButtonFlags & RI_MOUSE_RIGHT_BUTTON_DOWN) { inputs[count].type = INPUT_MOUSE; inputs[count].mi.dwFlags = MOUSEEVENTF_RIGHTDOWN; count++; }
            if (raw->data.mouse.usButtonFlags & RI_MOUSE_RIGHT_BUTTON_UP) { inputs[count].type = INPUT_MOUSE; inputs[count].mi.dwFlags = MOUSEEVENTF_RIGHTUP; count++; }
            if (raw->data.mouse.usButtonFlags & RI_MOUSE_WHEEL) { 
                inputs[count].type = INPUT_MOUSE; 
                inputs[count].mi.dwFlags = MOUSEEVENTF_WHEEL; 
                inputs[count].mi.mouseData = (DWORD)(short)raw->data.mouse.usButtonData; 
                count++; 
            }
            
            if (count > 0) SendInput(count, inputs, sizeof(INPUT));
        }
    }

    if (wsId > 1) {
        // Handle virtual focus and routing for workstations
        if (event.type == DeviceType::Mouse) {
            multiseat::modules::cursor::CursorManager::getInstance().handleInput(wsId, event);
        } else if (event.type == DeviceType::Keyboard) {
            HWND target = multiseat::modules::cursor::CursorManager::getInstance().getVirtualFocus(wsId);
            if (target) {
                // Synthesize messages to the background window
                UINT msg = (event.data.keyboard.Flags & RI_KEY_BREAK) ? WM_KEYUP : WM_KEYDOWN;
                PostMessage(target, msg, event.data.keyboard.VKey, 0);
            }
        }
    }

    // Dispatch to callback if registered
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_callback) {
        m_callback(event, wsId);
    }

    if (lpb != stackBuffer) free(lpb);
}

} // namespace multiseat::modules::input
