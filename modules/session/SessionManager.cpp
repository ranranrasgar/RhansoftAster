#include "SessionManager.h"
#include "../../core/logging/Logger.h"
#include <filesystem>
#include <shlobj.h>
#include <userenv.h>
#include "../audio/AudioManager.h"

#pragma comment(lib, "userenv.lib")

// Use stable std::filesystem (C++17)
namespace fs = std::filesystem;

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

bool SessionManager::launchUniversalIsolatedApp(int wsId, const std::wstring& appPath, const std::wstring& arguments) {
    std::wstring wsIdStr = std::to_wstring(wsId);
    std::wstring rootPath = L"C:\\RyzeR_Data\\WS" + wsIdStr;
    std::wstring appDataRoaming = rootPath + L"\\AppData\\Roaming";
    std::wstring appDataLocal = rootPath + L"\\AppData\\Local";
    std::wstring userProfile = rootPath + L"\\Home";
    std::wstring tempPath = rootPath + L"\\Temp";

    try {
        fs::create_directories(appDataRoaming);
        fs::create_directories(appDataLocal);
        fs::create_directories(userProfile);
        fs::create_directories(tempPath);
    } catch (...) {
        return false;
    }

    // Get current environment
    LPVOID pEnv = NULL;
    if (!CreateEnvironmentBlock(&pEnv, NULL, TRUE)) {
        return false;
    }

    // Convert environment block to a modifiable map
    std::map<std::wstring, std::wstring> envVars;
    wchar_t* pVar = (wchar_t*)pEnv;
    while (*pVar) {
        std::wstring var(pVar);
        size_t pos = var.find(L'=');
        if (pos != std::wstring::npos) {
            envVars[var.substr(0, pos)] = var.substr(pos + 1);
        }
        pVar += var.length() + 1;
    }
    DestroyEnvironmentBlock(pEnv);

    // Override with isolation paths
    envVars[L"APPDATA"] = appDataRoaming;
    envVars[L"LOCALAPPDATA"] = appDataLocal;
    envVars[L"USERPROFILE"] = userProfile;
    envVars[L"TEMP"] = tempPath;
    envVars[L"TMP"] = tempPath;

    // Build new environment block
    std::vector<wchar_t> newEnvBlock;
    for (auto const& [key, val] : envVars) {
        std::wstring line = key + L"=" + val;
        newEnvBlock.insert(newEnvBlock.end(), line.begin(), line.end());
        newEnvBlock.push_back(L'\0');
    }
    newEnvBlock.push_back(L'\0');

    // Handle special arguments for browsers/VSCode
    std::wstring finalArgs = arguments;
    if (appPath.find(L"chrome.exe") != std::wstring::npos || appPath.find(L"msedge.exe") != std::wstring::npos) {
        finalArgs += L" --user-data-dir=\"" + rootPath + L"\\BrowserProfile\"";
    } else if (appPath.find(L"Code.exe") != std::wstring::npos) {
        finalArgs += L" --user-data-dir=\"" + rootPath + L"\\VSCode\\Data\" --extensions-dir=\"" + rootPath + L"\\VSCode\\Extensions\"";
    }

    std::wstring commandLine = L"\"" + appPath + L"\" " + finalArgs;
    
    STARTUPINFOW si = { sizeof(si) };
    PROCESS_INFORMATION pi;

    if (CreateProcessW(NULL, const_cast<wchar_t*>(commandLine.c_str()), NULL, NULL, FALSE, 
                      CREATE_UNICODE_ENVIRONMENT | CREATE_NEW_CONSOLE, newEnvBlock.data(), NULL, &si, &pi)) {
        
        // Phase 3: Route Audio for the new process
        std::wstring audioId = multiseat::modules::audio::AudioManager::getInstance().getAssignedAudioDevice(wsId);
        if (!audioId.empty()) {
            multiseat::modules::audio::AudioManager::setProcessDefaultAudioDevice(pi.dwProcessId, audioId);
        }

        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
        multiseat::core::Logger::getInstance().info("Isolated app launched for WS " + std::to_string(wsId));
        return true;
    }

    return false;
}

} // namespace multiseat::modules::session
