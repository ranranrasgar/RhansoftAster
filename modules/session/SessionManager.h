#pragma once
#include <windows.h>
#include <map>
#include <mutex>

namespace multiseat::modules::session {

class SessionManager {
public:
    static SessionManager& getInstance();

    void assignWindowToWorkstation(HWND hWnd, int wsId);
    HWND getWorkstationWindow(int wsId);

    void dispatchKeyToWorkstation(int wsId, UINT vKey, bool isDown);

private:
    SessionManager() = default;
    std::map<int, HWND> m_wsWindows;
    std::mutex m_mutex;
};

} // namespace multiseat::modules::session
