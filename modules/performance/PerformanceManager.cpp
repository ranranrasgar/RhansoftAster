#include "PerformanceManager.h"
#include "../../core/logging/Logger.h"
#include <psapi.h>
#pragma comment(lib, "pdh.lib")

namespace multiseat::modules::performance {

PerformanceManager& PerformanceManager::getInstance() {
    static PerformanceManager instance;
    return instance;
}

PerformanceManager::PerformanceManager() : m_cpuQuery(NULL), m_cpuCounter(NULL) {}

PerformanceManager::~PerformanceManager() {
    if (m_cpuQuery) PdhCloseQuery(m_cpuQuery);
}

bool PerformanceManager::initialize() {
    if (PdhOpenQuery(NULL, 0, &m_cpuQuery) != ERROR_SUCCESS) return false;
    
    // Total CPU usage across all cores
    if (PdhAddCounter(m_cpuQuery, L"\\Processor(_Total)\\% Processor Time", 0, &m_cpuCounter) != ERROR_SUCCESS) {
        return false;
    }
    
    PdhCollectQueryData(m_cpuQuery);
    return true;
}

PerformanceStats PerformanceManager::getCurrentStats() {
    PerformanceStats stats;

    // CPU
    PDH_FMT_COUNTERVALUE counterVal;
    PdhCollectQueryData(m_cpuQuery);
    PdhGetFormattedCounterValue(m_cpuCounter, PDH_FMT_DOUBLE, NULL, &counterVal);
    stats.cpuUsage = counterVal.doubleValue;

    // RAM
    MEMORYSTATUSEX memInfo;
    memInfo.dwLength = sizeof(MEMORYSTATUSEX);
    GlobalMemoryStatusEx(&memInfo);
    stats.totalRamMB = memInfo.ullTotalPhys / (1024 * 1024);
    stats.ramUsageMB = (memInfo.ullTotalPhys - memInfo.ullAvailPhys) / (1024 * 1024);

    stats.gpuName = L"Integrated/Dedicated GPU";

    return stats;
}

} // namespace multiseat::modules::performance
