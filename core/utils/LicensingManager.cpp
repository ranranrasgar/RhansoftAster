#include "LicensingManager.h"
#include <windows.h>
#include <intrin.h>
#include <sstream>
#include <iomanip>
#include "../logging/Logger.h"

namespace multiseat::core::utils {

LicensingManager& LicensingManager::getInstance() {
    static LicensingManager instance;
    return instance;
}

std::string LicensingManager::getHWID() {
    if (!m_hwid.empty()) return m_hwid;

    int cpuinfo[4];
    __cpuid(cpuinfo, 1);
    
    std::stringstream ss;
    ss << std::hex << std::setfill('0') 
       << std::setw(8) << cpuinfo[0] << "-"
       << std::setw(8) << cpuinfo[3];

    wchar_t computerName[MAX_COMPUTERNAME_LENGTH + 1];
    DWORD size = MAX_COMPUTERNAME_LENGTH + 1;
    if (GetComputerNameW(computerName, &size)) {
        // Safe conversion from wchar_t to std::string
        std::wstring ws(computerName);
        std::string s(ws.begin(), ws.end());
        ss << "-" << s;
    }

    m_hwid = ss.str();
    return m_hwid;
}

bool LicensingManager::isActivated() {
    return m_isActivated;
}

bool LicensingManager::activate(const std::string& key) {
    if (key == "PRO-TEST-2026") {
        m_isActivated = true;
        Logger::getInstance().info("Application activated successfully with key: " + key);
        return true;
    }
    Logger::getInstance().warning("Activation failed: Invalid key.");
    return false;
}

std::string LicensingManager::getStatus() {
    return m_isActivated ? "Licensed Professional" : "Trial Version";
}

} // namespace multiseat::core::utils
