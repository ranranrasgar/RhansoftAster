#include <windows.h>
#include <iostream>
#include <vector>
#include <string>
#include <fstream>
#include <sstream>
#include <cwctype>
#include "../../core/logging/Logger.h"
#include "../../modules/input/InputManager.h"
#include "../../modules/input/InputRouter.h"
#include "../../modules/cursor/CursorManager.h"
#include "../../modules/monitor/MonitorManager.h"
#include "../../core/RyzerProtocol.h"
#include "../../modules/session/SeatSessionManager.h"

using namespace multiseat::modules::input;
using namespace multiseat::modules::cursor;
using namespace multiseat::core;

#ifndef CDS_UPDATEREGISTRY
#define CDS_UPDATEREGISTRY 0x00000001
#endif
#ifndef CDS_NOFLUSH
#define CDS_NOFLUSH 0x00000008
#endif

static std::string wideToUtf8(const std::wstring& w) {
    if (w.empty()) return {};
    int size = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    std::string out(size, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), out.data(), size, nullptr, nullptr);
    return out;
}

static std::string escapeJson(const std::string& s) {
    std::string o;
    o.reserve(s.size() + 8);
    for (char c : s) {
        if (c == '\\') o += "\\\\";
        else if (c == '"') o += "\\\"";
        else if (c == '\n' || c == '\r' || c == '\t') o += ' ';
        else o += c;
    }
    return o;
}

static std::wstring getExeDirectory() {
    wchar_t path[MAX_PATH];
    GetModuleFileNameW(NULL, path, MAX_PATH);
    std::wstring exePath(path);
    size_t pos = exePath.find_last_of(L"\\/");
    return (pos != std::wstring::npos) ? exePath.substr(0, pos) : exePath;
}

static std::wstring getConfigPath() {
    return getExeDirectory() + L"\\config.json";
}

bool GenerateAutoConfig() {
    using multiseat::modules::monitor::MonitorManager;
    auto monitors = MonitorManager::enumerateMonitors();
    auto keyboards = InputManager::enumerateKeyboards();
    auto mice = InputManager::enumerateMice();

    Logger::getInstance().info(
        "Hardware scan: " + std::to_string(monitors.size()) + " monitors, " +
        std::to_string(keyboards.size()) + " keyboards, " + std::to_string(mice.size()) + " mice.");

    size_t seatCount = monitors.size();
    if (keyboards.size() > seatCount) seatCount = keyboards.size();
    if (mice.size() > seatCount) seatCount = mice.size();
    if (seatCount < 1) seatCount = 1;
    if (seatCount > 4) seatCount = 4;

    std::ostringstream json;
    json << "{\n  \"workstations\": [\n";

    for (size_t i = 0; i < seatCount; ++i) {
        if (i > 0) json << ",\n";
        json << "    {\n";
        json << "      \"title\": \"WS " << (i + 1) << "\",\n";
        json << "      \"devices\": [\n";

        bool firstDev = true;
        auto appendDevice = [&](const std::wstring& devicePath) {
            if (devicePath.empty()) return;
            if (!firstDev) json << ",\n";
            firstDev = false;
            json << "        {\"path\": \"" << escapeJson(wideToUtf8(devicePath)) << "\"}";
        };

        if (i < monitors.size()) appendDevice(monitors[i].deviceName);
        if (i < keyboards.size()) appendDevice(keyboards[i].devicePath);
        if (i < mice.size()) appendDevice(mice[i].devicePath);

        json << "\n      ]\n    }";
    }

    json << "\n  ],\n  \"autostart\": false,\n  \"accounts\": [\n";
    for (int i = 0; i < 4; ++i) {
        if (i > 0) json << ",\n";
        json << "    {\"username\": \"\", \"password\": \"\"}";
    }
    json << "\n  ]\n}\n";

    std::wstring configPath = getConfigPath();
    std::ofstream out(configPath, std::ios::binary);
    if (!out.is_open()) {
        Logger::getInstance().error("Failed to write config.json");
        return false;
    }
    const std::string body = json.str();
    out.write(body.data(), static_cast<std::streamsize>(body.size()));
    out.close();

    Logger::getInstance().info("Wrote auto config with " + std::to_string(seatCount) + " workstation(s).");
    return true;
}

void ExtendDisplays() {
    Logger::getInstance().info("Starting Auto-Extend Display Logic...");
    DISPLAY_DEVICEW dd;
    dd.cb = sizeof(dd);

    for (DWORD i = 0; EnumDisplayDevicesW(NULL, i, &dd, 0); ++i) {
        if (dd.StateFlags & DISPLAY_DEVICE_MIRRORING_DRIVER) continue;

        if (!(dd.StateFlags & DISPLAY_DEVICE_ATTACHED_TO_DESKTOP)) {
            DEVMODEW dm;
            dm.dmSize = sizeof(dm);
            if (EnumDisplaySettingsW(dd.DeviceName, ENUM_REGISTRY_SETTINGS, &dm)) {
                dm.dmFields = DM_POSITION | DM_PELSWIDTH | DM_PELSHEIGHT;
                dm.dmPosition.x = 1920 * i; 
                dm.dmPosition.y = 0;
                
                LONG res = ChangeDisplaySettingsExW(dd.DeviceName, &dm, (HWND)NULL, (DWORD)(CDS_UPDATEREGISTRY | CDS_NOFLUSH), (LPVOID)NULL);
                if (res == DISP_CHANGE_SUCCESSFUL) {
                    Logger::getInstance().info("Extension applied for display " + std::to_string(i));
                }
            }
        }
    }
    ChangeDisplaySettingsExW(NULL, NULL, NULL, 0, NULL);
}

void LoadInputConfiguration() {
    std::wstring configPath = getConfigPath();

    std::ifstream file(configPath);
    if (!file.is_open()) {
        Logger::getInstance().warning("Could not open config.json to load input mapping.");
        return;
    }

    std::stringstream buffer;
    buffer << file.rdbuf();
    std::string content = buffer.str();

    auto keyboards = InputManager::enumerateKeyboards();
    auto mice = InputManager::enumerateMice();

    Logger::getInstance().info("Loading input device mapping from config.json...");

    // Fungsi pembersih path untuk pencocokan yang tangguh (robust matching)
    auto getCleanPath = [](std::wstring p) {
        if (p.find(L"\\\\?\\") == 0) p = p.substr(4);
        else if (p.find(L"\\\\.\\") == 0) p = p.substr(4);
        else if (p.find(L"\\??\\") == 0) p = p.substr(4);
        else if (p.find(L"??\\") == 0) p = p.substr(3);
        
        std::wstring cleaned;
        for (wchar_t c : p) {
            cleaned += towlower(c);
        }
        return cleaned;
    };

    auto parseDevicePaths = [&](const std::string& devBlock, int wsId) {
        size_t pathPos = 0;
        while ((pathPos = devBlock.find("\"path\":\"", pathPos)) != std::string::npos) {
            size_t pathStart = pathPos + 8;
            size_t pathEnd = devBlock.find("\"", pathStart);
            if (pathEnd == std::string::npos) break;

            std::string rawPath = devBlock.substr(pathStart, pathEnd - pathStart);
            std::wstring wPath;
            for (size_t i = 0; i < rawPath.length(); ++i) {
                if (rawPath[i] == '\\' && i + 1 < rawPath.length() && rawPath[i + 1] == '\\') {
                    wPath += L'\\';
                    i++;
                } else {
                    wPath += static_cast<wchar_t>(rawPath[i]);
                }
            }

            std::wstring cleanWPath = getCleanPath(wPath);
            InputRouter::getInstance().assignDevicePathToWorkstation(wPath, wsId);
            Logger::getInstance().info("Mapped device to WS " + std::to_string(wsId) + ": " + rawPath);

            for (const auto& kbd : keyboards) {
                if (getCleanPath(kbd.devicePath) == cleanWPath) {
                    InputRouter::getInstance().assignDeviceToWorkstation(kbd.hDevice, wsId);
                }
            }
            for (const auto& mouse : mice) {
                if (getCleanPath(mouse.devicePath) == cleanWPath) {
                    InputRouter::getInstance().assignDeviceToWorkstation(mouse.hDevice, wsId);
                }
            }
            pathPos = pathEnd + 1;
        }
    };

    // Minifikasi JSON dengan menghapus semua spasi/newline di luar tanda kutip
    std::string cleanContent;
    bool inQuote = false;
    for (char c : content) {
        if (c == '"') inQuote = !inQuote;
        if (inQuote) {
            cleanContent += c;
        } else {
            if (c != ' ' && c != '\t' && c != '\r' && c != '\n') {
                cleanContent += c;
            }
        }
    }

    // Cari masing-masing workstation menggunakan pola minifikasi: "title":"WS X"
    size_t titlePos = 0;
    while ((titlePos = cleanContent.find("\"title\":\"WS ", titlePos)) != std::string::npos) {
        // Ekstraksi ID workstation (bisa 1 digit atau lebih)
        size_t idStart = titlePos + 12;
        size_t idEnd = cleanContent.find("\"", idStart);
        int wsId = 1;
        if (idEnd != std::string::npos) {
            std::string idStr = cleanContent.substr(idStart, idEnd - idStart);
            try {
                wsId = std::stoi(idStr);
            } catch (...) {}
        }

        // Qt menyimpan "title" sebelum "devices" — cari devices SETELAH title
        size_t devStart = cleanContent.find("\"devices\":[", titlePos);
        if (devStart != std::string::npos) {
            size_t devEnd = cleanContent.find("]", devStart);
            if (devEnd != std::string::npos) {
                std::string devBlock = cleanContent.substr(devStart, devEnd - devStart + 1);
                parseDevicePaths(devBlock, wsId);
            }
        }

        titlePos = (idEnd != std::string::npos) ? idEnd : (titlePos + 13);
    }
}

void InitializeWorkstationCursors() {
    std::wstring configPath = getConfigPath();

    std::ifstream file(configPath);
    if (!file.is_open()) return;

    std::stringstream buffer;
    buffer << file.rdbuf();
    std::string content = buffer.str();

    // Minifikasi JSON
    std::string cleanContent;
    bool inQuote = false;
    for (char c : content) {
        if (c == '"') inQuote = !inQuote;
        if (inQuote) {
            cleanContent += c;
        } else {
            if (c != ' ' && c != '\t' && c != '\r' && c != '\n') {
                cleanContent += c;
            }
        }
    }

    auto getCleanPath = [](std::wstring p) {
        if (p.find(L"\\\\?\\") == 0) p = p.substr(4);
        else if (p.find(L"\\\\.\\") == 0) p = p.substr(4);
        else if (p.find(L"\\??\\") == 0) p = p.substr(4);
        
        std::wstring cleaned;
        for (wchar_t c : p) {
            cleaned += towlower(c);
        }
        return cleaned;
    };

    auto monitors = multiseat::modules::monitor::MonitorManager::enumerateMonitors();

    size_t titlePos = 0;
    while ((titlePos = cleanContent.find("\"title\":\"WS ", titlePos)) != std::string::npos) {
        size_t idStart = titlePos + 12;
        size_t idEnd = cleanContent.find("\"", idStart);
        int wsId = 1;
        if (idEnd != std::string::npos) {
            std::string idStr = cleanContent.substr(idStart, idEnd - idStart);
            try {
                wsId = std::stoi(idStr);
            } catch (...) {}
        }

        if (wsId > 1) {
            size_t devStart = cleanContent.find("\"devices\":[", titlePos);
            if (devStart != std::string::npos) {
                size_t devEnd = cleanContent.find("]", devStart);
                if (devEnd != std::string::npos) {
                    std::string devBlock = cleanContent.substr(devStart, devEnd - devStart + 1);

                    size_t pathPos = 0;
                    while ((pathPos = devBlock.find("\"path\":\"", pathPos)) != std::string::npos) {
                        size_t pathStart = pathPos + 8;
                        size_t pathEnd = devBlock.find("\"", pathStart);
                        if (pathEnd == std::string::npos) break;

                        std::string rawPath = devBlock.substr(pathStart, pathEnd - pathStart);
                        std::wstring wPath;
                        for (size_t i = 0; i < rawPath.length(); ++i) {
                            if (rawPath[i] == '\\' && i + 1 < rawPath.length() && rawPath[i + 1] == '\\') {
                                wPath += L'\\';
                                i++;
                            } else {
                                wPath += static_cast<wchar_t>(rawPath[i]);
                            }
                        }

                        if (wPath.find(L"DISPLAY") != std::wstring::npos) {
                            for (const auto& mon : monitors) {
                                if (getCleanPath(mon.deviceName) == getCleanPath(wPath)) {
                                    CursorManager::getInstance().createCursor(wsId, mon.x, mon.y, mon.width, mon.height);
                                    Logger::getInstance().info(
                                        "Virtual cursor WS " + std::to_string(wsId) + " on " + rawPath +
                                        " at " + std::to_string(mon.x) + "," + std::to_string(mon.y));
                                }
                            }
                        }
                        pathPos = pathEnd + 1;
                    }
                }
            }
        }
        titlePos = (idEnd != std::string::npos) ? idEnd : (titlePos + 13);
    }
}

bool IsAnySecondaryWorkstationActive() {
    auto keyboards = InputManager::enumerateKeyboards();
    auto mice = InputManager::enumerateMice();
    
    for (const auto& kbd : keyboards) {
        int wsId = InputRouter::getInstance().getWorkstationId(kbd.hDevice);
        if (wsId > 1) return true;
    }
    for (const auto& mouse : mice) {
        int wsId = InputRouter::getInstance().getWorkstationId(mouse.hDevice);
        if (wsId > 1) return true;
    }
    return false;
}

static void ReloadMultiseatEngine(HWND hWnd) {
    Logger::getInstance().info("Reloading multiseat configuration...");
    LoadInputConfiguration();
    CursorManager::getInstance().destroyAllCursors();

    bool hasSecondary = IsAnySecondaryWorkstationActive();
    if (hasSecondary) {
        InitializeWorkstationCursors();
    }

    InputManager::setHooksActive(hasSecondary);

    DWORD flags = RIDEV_INPUTSINK;
    if (hasSecondary) flags |= RIDEV_NOLEGACY;
    InputManager::registerDevices(hWnd, flags);

    Logger::getInstance().info("Reload complete. Secondary seats: " + std::string(hasSecondary ? "YES" : "NO"));
}

LRESULT CALLBACK ServiceWndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    if (uMsg == WM_INPUT) {
        InputRouter::getInstance().handleRawInput((HRAWINPUT)lParam);
        return 0;
    }
    if (uMsg == WM_RYZER_RELOAD_CONFIG) {
        ReloadMultiseatEngine(hWnd);
        return 0;
    }
    if (uMsg == WM_RYZER_WS_LOGIN) {
        multiseat::modules::session::SeatSessionManager::getInstance().loadFromDisk();
        Logger::getInstance().info("Seat login state reloaded for WS " + std::to_string((int)wParam));
        return 0;
    }
    if (uMsg == WM_DESTROY) {
        Logger::getInstance().info("Service received WM_DESTROY message.");
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProc(hWnd, uMsg, wParam, lParam);
}

void RunServiceLogic() {
    Logger::getInstance().info("RyzeR Service Engine Active.");
    multiseat::modules::session::SeatSessionManager::getInstance().loadFromDisk();
    ExtendDisplays();

    // Muat konfigurasi mapping dari config.json
    LoadInputConfiguration();

    bool hasSecondary = IsAnySecondaryWorkstationActive();
    Logger::getInstance().info("Secondary workstations active: " + std::string(hasSecondary ? "YES" : "NO"));

    // Inisialisasi kursor virtual untuk setiap workstation sekunder yang aktif
    if (hasSecondary) {
        InitializeWorkstationCursors();
    }

    // Inisialisasi Hook Input
    InputManager::startHooks();
    InputManager::setHooksActive(hasSecondary); // Hanya aktifkan hook jika ada workstation sekunder (WS 2, 3, 4)

    WNDCLASSA wc = {};
    wc.lpfnWndProc = ServiceWndProc;
    wc.hInstance = GetModuleHandle(NULL);
    wc.lpszClassName = "RyzerServiceSink";
    RegisterClassA(&wc);

    HWND hWnd = CreateWindowExA(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT, 
                                "RyzerServiceSink", "InputSink", 
                                WS_POPUP | WS_VISIBLE, 
                                -1000, -1000, 1, 1, 
                                NULL, NULL, GetModuleHandle(NULL), NULL);
    DWORD flags = RIDEV_INPUTSINK;
    if (hasSecondary) {
        flags |= RIDEV_NOLEGACY;
    }
    bool regSuccess = InputManager::registerDevices(hWnd, flags);
    Logger::getInstance().info("RegisterRawInputDevices status: " + std::string(regSuccess ? "SUCCESS" : "FAILED (Error: " + std::to_string(GetLastError()) + ")"));

    Logger::getInstance().info("Input routing and hooks initialized.");

    MSG msg;
    while (GetMessage(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    InputManager::stopHooks();
}

int main(int argc, char* argv[]) {
    SetPriorityClass(GetCurrentProcess(), HIGH_PRIORITY_CLASS);

    bool showConsole = false;
    bool autoConfig = false;
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--console") showConsole = true;
        if (arg == "--auto-config") autoConfig = true;
    }

    if (!showConsole && !autoConfig) {
        FreeConsole();
    }

    if (autoConfig) {
        if (!GenerateAutoConfig()) return 1;
        std::cout << "config.json generated at: " << wideToUtf8(getConfigPath()) << std::endl;
        return 0;
    }

    std::wstring configPath = getConfigPath();
    if (GetFileAttributesW(configPath.c_str()) == INVALID_FILE_ATTRIBUTES) {
        Logger::getInstance().warning("config.json missing - generating automatic workstation layout...");
        GenerateAutoConfig();
    }

    RunServiceLogic();
    return 0;
}
