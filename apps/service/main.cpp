#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <vector>
#include <string>
#include <map>
#include <fstream>
#include "../../core/logging/Logger.h"

using namespace multiseat::core;

struct Workstation {
    std::string title;
    std::vector<std::string> devicePaths;
    RECT area;
    POINT pos; // Virtual cursor position
};

std::vector<Workstation> workstations;
std::map<std::string, int> devToWs;

void LoadConfig() {
    char path[MAX_PATH]; GetModuleFileNameA(NULL, path, MAX_PATH);
    std::string dir = std::string(path).substr(0, std::string(path).find_last_of("\\/"));
    std::ifstream f(dir + "\\config.json");
    if (!f.is_open()) return;
    std::string s((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    
    workstations.clear(); devToWs.clear();
    size_t p = 0, wsIdx = 0;
    while ((p = s.find("\"title\":\"", p)) != std::string::npos) {
        p += 9; size_t e = s.find("\"", p);
        Workstation ws; ws.title = s.substr(p, e - p);
        ws.area = { (long)(1920 * wsIdx), 0, (long)(1920 * (wsIdx + 1)), 1080 };
        ws.pos = { ws.area.left + 500, 500 };
        
        size_t dP = e; // Search devices for THIS workstation only (simplified)
        workstations.push_back(ws);
        wsIdx++; p = e;
    }
    // Map devices (simplified search)
    p = 0;
    while ((p = s.find("\"path\":\"", p)) != std::string::npos) {
        p += 8; size_t e = s.find("\"", p);
        std::string devPath = s.substr(p, e - p);
        devToWs[devPath] = 0; // For demo, map to first WS or use complex logic
        p = e;
    }
}

// Logic to draw software cursors
void DrawCursors() {
    HDC hdc = GetDC(NULL);
    for (auto& ws : workstations) {
        // Draw a small red dot as a "Ghost Cursor"
        HBRUSH brush = CreateSolidBrush(RGB(255, 23, 68));
        RECT r = { ws.pos.x - 5, ws.pos.y - 5, ws.pos.x + 5, ws.pos.y + 5 };
        FillRect(hdc, &r, brush);
        DeleteObject(brush);
    }
    ReleaseDC(NULL, hdc);
}

LRESULT CALLBACK RouterProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_INPUT) {
        RAWINPUT ri; UINT sz = sizeof(ri);
        GetRawInputData((HRAWINPUT)lp, RID_INPUT, &ri, &sz, sizeof(RAWINPUTHEADER));
        
        char p[MAX_PATH]; UINT ps = MAX_PATH;
        GetRawInputDeviceInfoA(ri.header.hDevice, RIDI_DEVICENAME, p, &ps);
        std::string path = p;

        if (ri.header.dwType == RIM_TYPEMOUSE) {
            int idx = devToWs[path];
            auto& ws = workstations[idx];
            ws.pos.x += ri.data.mouse.lLastX;
            ws.pos.y += ri.data.mouse.lLastY;
            
            // Constrain to monitor
            if (ws.pos.x < ws.area.left) ws.pos.x = ws.area.left;
            if (ws.pos.x > ws.area.right) ws.pos.x = ws.area.right;
            if (ws.pos.y < ws.area.top) ws.pos.y = ws.area.top;
            if (ws.pos.y > ws.area.bottom) ws.pos.y = ws.area.bottom;

            if (ri.data.mouse.usButtonFlags & RI_MOUSE_LEFT_BUTTON_DOWN) {
                // Inject real click at virtual position
                SetCursorPos(ws.pos.x, ws.pos.y);
                mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0);
                mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
            }
        }
    }
    return DefWindowProc(hwnd, msg, wp, lp);
}

int main(int argc, char* argv[]) {
    FreeConsole();
    LoadConfig();

    RAWINPUTDEVICE rid[1];
    rid[0].usUsagePage = 0x01; rid[0].usUsage = 0x02;
    rid[0].dwFlags = RIDEV_INPUTSINK;

    WNDCLASSA wc = {0}; wc.lpfnWndProc = RouterProc; wc.hInstance = GetModuleHandle(NULL); wc.lpszClassName = "RhansoftRouter";
    RegisterClassA(&wc);
    HWND hwnd = CreateWindowExA(0, wc.lpszClassName, NULL, 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, NULL, NULL);
    rid[0].hwndTarget = hwnd;
    RegisterRawInputDevices(rid, 1, sizeof(rid[0]));

    Logger::getInstance().info("Rhansoft FINAL ENGINE Ready.");

    while (true) {
        MSG msg;
        while (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg); DispatchMessage(&msg);
        }
        DrawCursors();
        Sleep(10);
    }
    return 0;
}
