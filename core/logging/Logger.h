#pragma once
#include <string>
#include <fstream>
#include <mutex>
#include <iostream>
#include <chrono>

namespace multiseat::core {

enum class LogLevel {
    Debug,
    Info,
    Warning,
    Error
};

class Logger {
public:
    static Logger& getInstance();
    
    void log(LogLevel level, const std::string& message);
    
    // Simplified logging methods for VS 2019 compatibility
    void debug(const std::string& msg) { log(LogLevel::Debug, msg); }
    void info(const std::string& msg) { log(LogLevel::Info, msg); }
    void warning(const std::string& msg) { log(LogLevel::Warning, msg); }
    void error(const std::string& msg) { log(LogLevel::Error, msg); }

private:
    Logger();
    ~Logger();
    
    std::string levelToString(LogLevel level);
    std::string getCurrentTimestamp();

    std::ofstream m_file;
    std::mutex m_mutex;
};

} // namespace multiseat::core
