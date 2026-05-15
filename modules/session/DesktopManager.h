#pragma once
#include <windows.h>
#include <string>
#include <vector>

namespace multiseat::modules::session {

struct DesktopInfo {
    std::wstring name;
    HDESK hDesk;
};

class DesktopManager {
public:
    static DesktopManager& getInstance();

    // Create a new desktop for a workstation
    HDESK createWorkstationDesktop(const std::wstring& name);
    
    // Launch a process on a specific desktop
    bool launchProcessOnDesktop(const std::wstring& desktopName, const std::wstring& commandLine);

    void closeDesktop(HDESK hDesk);

private:
    DesktopManager() = default;
    std::vector<HDESK> m_createdDesktops;
};

} // namespace multiseat::modules::session
