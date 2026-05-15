#pragma once
#include <string>
#include <vector>
#include <map>

namespace multiseat::core {

struct WorkstationConfig {
    int id;
    std::wstring name;
    std::vector<std::wstring> monitorIds;
    std::vector<std::wstring> devicePaths;
};

class ConfigManager {
public:
    static ConfigManager& getInstance();

    bool initialize(const std::string& dbPath);
    
    // Workstation CRUD
    bool saveWorkstation(const WorkstationConfig& config);
    std::vector<WorkstationConfig> loadAllWorkstations();
    
    // Global Settings
    void setGlobalSetting(const std::string& key, const std::string& value);
    std::string getGlobalSetting(const std::string& key, const std::string& defaultValue = "");

private:
    ConfigManager() = default;
    std::string m_dbPath;
    
    bool createSchema();
};

} // namespace multiseat::core
