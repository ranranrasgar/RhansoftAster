#include "DesktopManager.h"
#include "../../core/logging/Logger.h"

namespace multiseat::modules::session {

DesktopManager& DesktopManager::getInstance() {
    static DesktopManager instance;
    return instance;
}

HDESK DesktopManager::createWorkstationDesktop(const std::wstring& name) {
    HDESK hDesk = CreateDesktopW(
        name.c_str(),
        NULL, NULL, 0,
        GENERIC_ALL,
        NULL
    );

    if (hDesk == NULL) {
        multiseat::core::Logger::getInstance().error("Failed to create desktop: " + std::to_string(GetLastError()));
        return NULL;
    }

    m_createdDesktops.push_back(hDesk);
    multiseat::core::Logger::getInstance().info("Desktop created successfully.");
    return hDesk;
}

bool DesktopManager::launchProcessOnDesktop(const std::wstring& desktopName, const std::wstring& commandLine) {
    STARTUPINFOW si = { sizeof(si) };
    PROCESS_INFORMATION pi = { 0 };
    
    // Crucial: Set the lpDesktop member
    std::wstring desktopAttr = L"WinSta0\\" + desktopName;
    si.lpDesktop = const_cast<LPWSTR>(desktopAttr.c_str());

    std::vector<wchar_t> cmd(commandLine.begin(), commandLine.end());
    cmd.push_back(0);

    BOOL success = CreateProcessW(
        NULL,
        cmd.data(),
        NULL, NULL, FALSE,
        CREATE_NEW_CONSOLE,
        NULL, NULL,
        &si, &pi
    );

    if (success) {
        multiseat::core::Logger::getInstance().info("Process launched on desktop successfully.");
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
        return true;
    } else {
        multiseat::core::Logger::getInstance().error("Failed to launch process on desktop: " + std::to_string(GetLastError()));
        return false;
    }
}

void DesktopManager::closeDesktop(HDESK hDesk) {
    if (hDesk) CloseDesktop(hDesk);
}

} // namespace multiseat::modules::session
