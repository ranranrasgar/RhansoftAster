#pragma once
#include <windows.h>
#include <map>
#include <mutex>
#include <string>
#include <vector>

namespace multiseat::modules::session {

class SessionManager {
public:
    static SessionManager& getInstance();

    void assignWindowToWorkstation(HWND hWnd, int wsId);
    HWND getWorkstationWindow(int wsId);

    void dispatchKeyToWorkstation(int wsId, UINT vKey, bool isDown);

    // Universal App Isolation
    bool launchUniversalIsolatedApp(int wsId, const std::wstring& appPath, const std::wstring& arguments = L"");

private:
    SessionManager() = default;
    std::map<int, HWND> m_wsWindows;
    std::mutex m_mutex;
};

} // namespace multiseat::modules::session
