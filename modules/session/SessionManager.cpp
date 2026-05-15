#include "SessionManager.h"
#include "../../core/logging/Logger.h"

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

} // namespace multiseat::modules::session
