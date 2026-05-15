#pragma once
#include <windows.h>
#include <pdh.h>
#include <string>
#include <vector>

namespace multiseat::modules::performance {

struct PerformanceStats {
    double cpuUsage = 0.0;
    double ramUsageMB = 0.0;
    double totalRamMB = 0.0;
    std::wstring gpuName;
};

class PerformanceManager {
public:
    static PerformanceManager& getInstance();

    bool initialize();
    PerformanceStats getCurrentStats();

private:
    PerformanceManager();
    ~PerformanceManager();

    PDH_HQUERY m_cpuQuery;
    PDH_HCOUNTER m_cpuCounter;
};

} // namespace multiseat::modules::performance
