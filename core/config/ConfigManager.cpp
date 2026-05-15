#include "ConfigManager.h"
#include "../logging/Logger.h"
#include "../../third_party/sqlite3.h"

namespace multiseat::core {

ConfigManager& ConfigManager::getInstance() {
    static ConfigManager instance;
    return instance;
}

bool ConfigManager::initialize(const std::string& dbPath) {
    m_dbPath = dbPath;
    sqlite3* db;
    if (sqlite3_open(m_dbPath.c_str(), &db) != SQLITE_OK) {
        Logger::getInstance().error("Failed to open database: " + std::string(sqlite3_errmsg(db)));
        return false;
    }
    sqlite3_close(db);
    return createSchema();
}

bool ConfigManager::createSchema() {
    sqlite3* db;
    sqlite3_open(m_dbPath.c_str(), &db);
    
    const char* sql = 
        "CREATE TABLE IF NOT EXISTS workstations (id INTEGER PRIMARY KEY, name TEXT);"
        "CREATE TABLE IF NOT EXISTS monitor_mapping (ws_id INTEGER, monitor_id TEXT);"
        "CREATE TABLE IF NOT EXISTS device_mapping (ws_id INTEGER, device_path TEXT);"
        "CREATE TABLE IF NOT EXISTS settings (key TEXT PRIMARY KEY, value TEXT);";

    char* errMsg = nullptr;
    if (sqlite3_exec(db, sql, nullptr, nullptr, &errMsg) != SQLITE_OK) {
        Logger::getInstance().error("SQL Error: " + std::string(errMsg));
        sqlite3_free(errMsg);
        sqlite3_close(db);
        return false;
    }

    sqlite3_close(db);
    return true;
}

bool ConfigManager::saveWorkstation(const WorkstationConfig& config) {
    sqlite3* db;
    sqlite3_open(m_dbPath.c_str(), &db);

    std::string deleteSql = "DELETE FROM monitor_mapping WHERE ws_id = " + std::to_string(config.id);
    sqlite3_exec(db, deleteSql.c_str(), nullptr, nullptr, nullptr);
    
    for (const auto& mId : config.monitorIds) {
        std::string mIdStr(mId.begin(), mId.end());
        std::string sql = "INSERT INTO monitor_mapping (ws_id, monitor_id) VALUES (" + std::to_string(config.id) + ", '" + mIdStr + "')";
        sqlite3_exec(db, sql.c_str(), nullptr, nullptr, nullptr);
    }

    sqlite3_close(db);
    Logger::getInstance().info("Workstation " + std::to_string(config.id) + " configuration saved to SQLite.");
    return true;
}

std::vector<WorkstationConfig> ConfigManager::loadAllWorkstations() {
    return {};
}

void ConfigManager::setGlobalSetting(const std::string& key, const std::string& value) {
    sqlite3* db;
    sqlite3_open(m_dbPath.c_str(), &db);
    std::string sql = "INSERT OR REPLACE INTO settings (key, value) VALUES ('" + key + "', '" + value + "')";
    sqlite3_exec(db, sql.c_str(), nullptr, nullptr, nullptr);
    sqlite3_close(db);
}

std::string ConfigManager::getGlobalSetting(const std::string& key, const std::string& defaultValue) {
    return defaultValue;
}

} // namespace multiseat::core
