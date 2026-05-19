#include "SessionManager.h"
#include "../../core/logging/Logger.h"
#include "../audio/AudioManager.h"
#include "../monitor/MonitorManager.h"
#include <cwctype>
#include <fstream>
#include <sstream>
#include <vector>

namespace multiseat::modules::session {

SessionManager& SessionManager::getInstance() {
    static SessionManager instance;
    return instance;
}

void SessionManager::assignWindowToWorkstation(HWND hWnd, int wsId) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_wsWindows[wsId] = hWnd;
    multiseat::core::Logger::getInstance().info("Window assigned to WS " + std::to_string(wsId));
}

HWND SessionManager::getWorkstationWindow(int wsId) {
    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = m_wsWindows.find(wsId);
    return (it != m_wsWindows.end()) ? it->second : NULL;
}

void SessionManager::dispatchKeyToWorkstation(int wsId, UINT vKey, bool isDown) {
    HWND target = getWorkstationWindow(wsId);
    if (!target) return;

    // Send input directly to the window's message queue
    PostMessage(target, isDown ? WM_KEYDOWN : WM_KEYUP, vKey, 0);
}

struct WSMonitorRect {
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
    bool valid = false;
};

// Fungsi penolong untuk mengambil koordinat layar monitor yang dipetakan ke workstation tertentu
WSMonitorRect GetWorkstationMonitorRect(int wsId) {
    WSMonitorRect rect;
    
    // Ambil path ke berkas config.json di direktori aplikasi
    wchar_t path[MAX_PATH];
    GetModuleFileNameW(NULL, path, MAX_PATH);
    std::wstring exePath(path);
    size_t pos = exePath.find_last_of(L"\\/");
    std::wstring configPath = exePath.substr(0, pos) + L"\\config.json";

    std::ifstream file(configPath);
    if (!file.is_open()) {
        return rect;
    }

    std::stringstream buffer;
    buffer << file.rdbuf();
    std::string content = buffer.str();

    // Cari blok workstation spesifik (misal: "WS 2")
    std::string wsTitle = "\"WS " + std::to_string(wsId) + "\"";
    size_t wsPos = content.find(wsTitle);
    if (wsPos == std::string::npos) return rect;

    // Ambil batas blok workstation dari config.json
    size_t blockStart = content.rfind("{", wsPos);
    size_t blockEnd = content.find("}", wsPos);
    if (blockStart == std::string::npos || blockEnd == std::string::npos) return rect;

    std::string wsBlock = content.substr(blockStart, blockEnd - blockStart);
    
    // Cari path DISPLAY pada blok workstation bersangkutan
    size_t displayPos = wsBlock.find("\\\\.\\\\DISPLAY");
    if (displayPos == std::string::npos) {
        displayPos = wsBlock.find("\\\\.\\DISPLAY");
    }
    if (displayPos == std::string::npos) return rect;

    size_t pathEnd = wsBlock.find("\"", displayPos);
    if (pathEnd == std::string::npos) return rect;
    std::string displayPathStr = wsBlock.substr(displayPos, pathEnd - displayPos);

    // Hapus karakter escaping JSON (\\\\ menjadi \\)
    std::wstring wDisplayPath;
    for (size_t i = 0; i < displayPathStr.length(); ++i) {
        if (displayPathStr[i] == '\\' && i + 1 < displayPathStr.length() && displayPathStr[i+1] == '\\') {
            wDisplayPath += L'\\';
            i++;
        } else {
            wDisplayPath += displayPathStr[i];
        }
    }

    // Cocokkan dengan data monitor aktif di Windows
    auto monitors = multiseat::modules::monitor::MonitorManager::enumerateMonitors();
    for (const auto& mon : monitors) {
        if (mon.deviceName == wDisplayPath) {
            rect.x = mon.x;
            rect.y = mon.y;
            rect.width = mon.width;
            rect.height = mon.height;
            rect.valid = true;
            break;
        }
    }

    return rect;
}

static std::wstring buildProfileArgs(int wsId, const std::wstring& appPath, const std::wstring& arguments) {
    std::wstring lowerPath = appPath;
    for (auto& c : lowerPath) c = static_cast<wchar_t>(towlower(c));

    std::wstring args = arguments;
    std::wstring profileRoot = L"C:\\ProgramData\\RyzeR\\Profiles\\WS" + std::to_wstring(wsId);
    CreateDirectoryW(L"C:\\ProgramData\\RyzeR", NULL);
    CreateDirectoryW(L"C:\\ProgramData\\RyzeR\\Profiles", NULL);
    CreateDirectoryW(profileRoot.c_str(), NULL);

    if (lowerPath.find(L"chrome.exe") != std::wstring::npos ||
        lowerPath.find(L"msedge.exe") != std::wstring::npos ||
        lowerPath.find(L"firefox.exe") != std::wstring::npos ||
        lowerPath.find(L"brave.exe") != std::wstring::npos) {
        args += L" --user-data-dir=\"" + profileRoot + L"\\Browser\"";
        args += L" --no-first-run --no-default-browser-check";
    }

    return args;
}

bool SessionManager::launchSeatApp(int wsId, const std::wstring& appPath, const std::wstring& arguments) {
    std::wstring args = buildProfileArgs(wsId, appPath, arguments);
    std::wstring commandLine = L"\"" + appPath + L"\" " + args;

    WSMonitorRect wsRect = GetWorkstationMonitorRect(wsId);

    STARTUPINFOW si = { sizeof(si) };
    PROCESS_INFORMATION pi = {};

    if (wsRect.valid) {
        si.dwFlags |= STARTF_USEPOSITION | STARTF_USESIZE;
        si.dwX = wsRect.x + 40;
        si.dwY = wsRect.y + 40;
        si.dwXSize = wsRect.width > 80 ? wsRect.width - 80 : wsRect.width;
        si.dwYSize = wsRect.height > 80 ? wsRect.height - 80 : wsRect.height;
    }

    std::vector<wchar_t> cmdLineBuf(commandLine.begin(), commandLine.end());
    cmdLineBuf.push_back(L'\0');

    BOOL success = CreateProcessW(
        NULL,
        cmdLineBuf.data(),
        NULL,
        NULL,
        FALSE,
        CREATE_UNICODE_ENVIRONMENT,
        NULL,
        NULL,
        &si,
        &pi
    );

    if (!success) {
        multiseat::core::Logger::getInstance().error(
            "CreateProcess failed for WS " + std::to_string(wsId) +
            " error: " + std::to_string(GetLastError()));
        return false;
    }

    std::wstring audioId = multiseat::modules::audio::AudioManager::getInstance().getAssignedAudioDevice(wsId);
    if (!audioId.empty()) {
        multiseat::modules::audio::AudioManager::setProcessDefaultAudioDevice(pi.dwProcessId, audioId);
    }

    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    multiseat::core::Logger::getInstance().info(
        "ASTER-mode app launched on WS " + std::to_string(wsId));
    return true;
}

bool SessionManager::launchUniversalIsolatedApp(int wsId, const std::wstring& appPath, const std::wstring& arguments, const std::wstring& username, const std::wstring& password) {
    // WS2+ wajib akun Windows terpisah (seperti ASTER)
    if (wsId > 1 && (username.empty() || password.empty())) {
        multiseat::core::Logger::getInstance().error(
            "WS " + std::to_string(wsId) + " requires separate Windows user credentials.");
        return false;
    }
    if (wsId <= 1 && (username.empty() || password.empty())) {
        return launchSeatApp(wsId, appPath, arguments);
    }

    std::wstring commandLine = L"\"" + appPath + L"\" " + arguments;
    
    STARTUPINFOW si = { sizeof(si) };
    PROCESS_INFORMATION pi;

    // Dapatkan koordinat monitor untuk workstation ini agar window otomatis terbuka di monitor yang tepat
    WSMonitorRect wsRect = GetWorkstationMonitorRect(wsId);
    if (wsRect.valid) {
        si.dwFlags |= STARTF_USEPOSITION | STARTF_USESIZE;
        si.dwX = wsRect.x;
        si.dwY = wsRect.y;
        si.dwXSize = wsRect.width;
        si.dwYSize = wsRect.height;
        multiseat::core::Logger::getInstance().info("Routing WS " + std::to_string(wsId) + " app window to monitor coordinates: X=" + std::to_string(wsRect.x) + " Y=" + std::to_string(wsRect.y) + " (" + std::to_string(wsRect.width) + "x" + std::to_string(wsRect.height) + ")");
    }

    // Jalankan sebagai User Windows lain menggunakan CreateProcessWithLogonW
    std::vector<wchar_t> cmdLineBuf(commandLine.begin(), commandLine.end());
    cmdLineBuf.push_back(L'\0');

    BOOL success = CreateProcessWithLogonW(
        username.c_str(),
        L".", // Local machine domain
        password.c_str(),
        LOGON_WITH_PROFILE, // Loads user profile & registry
        NULL,
        cmdLineBuf.data(),
        CREATE_UNICODE_ENVIRONMENT | CREATE_NEW_CONSOLE,
        NULL, // Use target user's default environment
        NULL,
        &si,
        &pi
    );

    if (success) {
        // Rute Audio untuk proses baru
        std::wstring audioId = multiseat::modules::audio::AudioManager::getInstance().getAssignedAudioDevice(wsId);
        if (!audioId.empty()) {
            multiseat::modules::audio::AudioManager::setProcessDefaultAudioDevice(pi.dwProcessId, audioId);
        }

        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
        multiseat::core::Logger::getInstance().info("Multi-User app launched successfully for WS " + std::to_string(wsId));
        return true;
    }

    multiseat::core::Logger::getInstance().error("CreateProcessWithLogonW failed for WS " + std::to_string(wsId) + " with error code: " + std::to_string(GetLastError()));
    return false;
}

} // namespace multiseat::modules::session
