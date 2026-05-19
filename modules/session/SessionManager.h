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

    // ASTER-style single-session launch (same Windows user, per-seat profile dirs)
    bool launchSeatApp(int wsId, const std::wstring& appPath, const std::wstring& arguments = L"");

    // Multi-user launch when Windows credentials are configured
    bool launchUniversalIsolatedApp(int wsId, const std::wstring& appPath, const std::wstring& arguments = L"", const std::wstring& username = L"", const std::wstring& password = L"");

private:
    SessionManager() = default;
    std::map<int, HWND> m_wsWindows;
    std::mutex m_mutex;
};

} // namespace multiseat::modules::session
