#pragma once
#include <string>

namespace multiseat::core::utils {

class LicensingManager {
public:
    static LicensingManager& getInstance();

    // Generate unique hardware ID
    std::string getHWID();

    // Check if the application is activated
    bool isActivated();

    // Activate with a key
    bool activate(const std::string& key);

    // Get activation status string
    std::string getStatus();

private:
    LicensingManager() = default;
    std::string m_hwid;
    bool m_isActivated = false;
};

} // namespace multiseat::core::utils
