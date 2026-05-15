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
    std::string exePath(path);
    std::string dir = exePath.substr(0, exePath.find_last_of("\\/"));
    std::string logDir = dir + "\\logs";
    CreateDirectoryA(logDir.c_str(), NULL);
    
    std::string logFile = logDir + "\\multiseat.log";
    m_file.open(logFile, std::ios::app);
}

Logger::~Logger() {
    if (m_file.is_open()) {
        m_file.close();
    }
}

void Logger::log(LogLevel level, const std::string& message) {
    std::lock_guard<std::mutex> lock(m_mutex);
    
    std::string ts = getCurrentTimestamp();
    std::string lvl = levelToString(level);
    
    // Efficiently build message without excessive string copies
    std::string fullMessage = "[" + ts + "] [" + lvl + "] " + message + "\n";
    
    if (m_file.is_open()) {
        m_file << fullMessage;
        m_file.flush(); // Ensure it's written, but keep file open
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
