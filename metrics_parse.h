#pragma once

#include <string>
#include <vector>

struct CpuTimes {
    unsigned long long idle = 0;
    unsigned long long total = 0;
    bool valid = false;
};

struct MemInfoKb {
    unsigned long long totalKb = 0;
    unsigned long long availableKb = 0;
    bool valid = false;
};

// Parse the aggregate "cpu " line from /proc/stat.
CpuTimes ParseProcStatCpuLine(const std::string& line);

// CPU busy percentage from two successive samples. Returns 0 if invalid.
float CpuUsageFromSamples(const CpuTimes& prev, const CpuTimes& cur);

// Parse MemTotal / MemAvailable from /proc/meminfo text.
MemInfoKb ParseMemInfo(const std::string& text);

float RamUsagePercent(const MemInfoKb& info);
unsigned long long UsedRamMb(const MemInfoKb& info);

// True for filesystems that should not appear as dashboard disks.
bool IsVirtualFilesystem(const std::string& fstype);

// Parse one /proc/net/dev data line. Returns false for headers or loopback.
bool ParseNetDevLine(const std::string& line, unsigned long long& bytesIn,
                     unsigned long long& bytesOut);
