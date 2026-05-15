#include "Logger.h"
#include <windows.h>
#include <sstream>
#include <iostream>
#include <ctime>

namespace multiseat::core {

Logger& Logger::getInstance() {
    static Logger instance;
    return instance;
}

Logger::Logger() {
    char path[MAX_PATH];
    GetModuleFileNameA(NULL, path, MAX_PATH);
    std::string dir = std::string(path).substr(0, std::string(path).find_last_of("\\/"));
    std::string logDir = dir + "\\logs";
    CreateDirectoryA(logDir.c_str(), NULL);
}

Logger::~Logger() {
}

void Logger::log(LogLevel level, const std::string& message) {
    std::lock_guard<std::mutex> lock(m_mutex);
    
    std::stringstream ss;
    ss << "[" << getCurrentTimestamp() << "] [" << levelToString(level) << "] " << message << "\n";
    std::string fullMessage = ss.str();
    
    // Open, Write, and Close immediately to prevent file locking
    std::ofstream file;
    char path[MAX_PATH];
    GetModuleFileNameA(NULL, path, MAX_PATH);
    std::string dir = std::string(path).substr(0, std::string(path).find_last_of("\\/"));
    std::string logFile = dir + "\\logs\\multiseat.log";
    
    file.open(logFile, std::ios::app);
    if (file.is_open()) {
        file << fullMessage;
        file.close();
    }
    
    std::cout << fullMessage;
    OutputDebugStringA(fullMessage.c_str());
}

std::string Logger::levelToString(LogLevel level) {
    switch (level) {
        case LogLevel::Debug:   return "DEBUG";
        case LogLevel::Info:    return "INFO";
        case LogLevel::Warning: return "WARN";
        case LogLevel::Error:   return "ERROR";
        default:                return "UNKNOWN";
    }
}

std::string Logger::getCurrentTimestamp() {
    std::time_t now = std::time(nullptr);
    struct tm tstruct;
    char buf[80];
    localtime_s(&tstruct, &now);
    strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &tstruct);
    return std::string(buf);
}

} // namespace multiseat::core
