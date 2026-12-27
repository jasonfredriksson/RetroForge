#include "metrics_parse.h"

#include <cstdio>
#include <sstream>

static void Trim(std::string& s) {
    size_t a = s.find_first_not_of(" \t\r\n");
    size_t b = s.find_last_not_of(" \t\r\n");
    s = (a == std::string::npos) ? "" : s.substr(a, b - a + 1);
}

CpuTimes ParseProcStatCpuLine(const std::string& line) {
    CpuTimes times;
    if (line.rfind("cpu ", 0) != 0 && line.rfind("cpu\t", 0) != 0)
        return times;

    std::istringstream ss(line.substr(3));
    unsigned long long user = 0, nice = 0, system = 0, idle = 0;
    unsigned long long iowait = 0, irq = 0, softirq = 0, steal = 0;
    unsigned long long guest = 0, guestNice = 0;
    ss >> user >> nice >> system >> idle >> iowait >> irq >> softirq >> steal >> guest >> guestNice;
    if (!ss && idle == 0 && user == 0) return times;

    times.idle = idle + iowait;
    // guest/guest_nice are already included in user/nice on Linux.
    times.total = user + nice + system + idle + iowait + irq + softirq + steal;
    times.valid = times.total > 0;
    return times;
}

float CpuUsageFromSamples(const CpuTimes& prev, const CpuTimes& cur) {
    if (!prev.valid || !cur.valid) return 0.f;
    if (cur.total < prev.total || cur.idle < prev.idle) return 0.f;
    unsigned long long dIdle = cur.idle - prev.idle;
    unsigned long long dTotal = cur.total - prev.total;
    if (dTotal == 0) return 0.f;
    if (dIdle > dTotal) dIdle = dTotal;
    return static_cast<float>(dTotal - dIdle) * 100.f / static_cast<float>(dTotal);
}

MemInfoKb ParseMemInfo(const std::string& text) {
    MemInfoKb info;
    std::istringstream in(text);
    std::string line;
    bool haveTotal = false, haveAvail = false;
    while (std::getline(in, line)) {
        if (line.rfind("MemTotal:", 0) == 0) {
            std::sscanf(line.c_str(), "MemTotal: %llu", &info.totalKb);
            haveTotal = true;
        } else if (line.rfind("MemAvailable:", 0) == 0) {
            std::sscanf(line.c_str(), "MemAvailable: %llu", &info.availableKb);
            haveAvail = true;
        }
    }
    info.valid = haveTotal && haveAvail && info.totalKb > 0;
    return info;
}

float RamUsagePercent(const MemInfoKb& info) {
    if (!info.valid) return 0.f;
    unsigned long long used = (info.totalKb > info.availableKb)
                                  ? (info.totalKb - info.availableKb)
                                  : 0;
    return static_cast<float>(used) * 100.f / static_cast<float>(info.totalKb);
}

unsigned long long UsedRamMb(const MemInfoKb& info) {
    if (!info.valid) return 0;
    unsigned long long usedKb = (info.totalKb > info.availableKb)
                                    ? (info.totalKb - info.availableKb)
                                    : 0;
    return usedKb / 1024;
}

bool IsVirtualFilesystem(const std::string& fstype) {
    static const char* kSkip[] = {
        "tmpfs", "devtmpfs", "sysfs", "proc", "cgroup", "cgroup2", "devpts",
        "securityfs", "pstore", "efivarfs", "bpf", "tracefs", "debugfs",
        "hugetlbfs", "mqueue", "fusectl", "configfs", "autofs", "squashfs",
        "overlay", "overlayfs", "nsfs", "rpc_pipefs", "binfmt_misc",
        "selinuxfs", "ramfs", "devfs", "fuse.portal", "fuse.gvfsd-fuse",
        "fuse.agent-store"
    };
    for (const char* skip : kSkip) {
        if (fstype == skip) return true;
    }
    return false;
}

bool ParseNetDevLine(const std::string& raw, unsigned long long& bytesIn,
                     unsigned long long& bytesOut) {
    bytesIn = bytesOut = 0;
    auto colon = raw.find(':');
    if (colon == std::string::npos) return false;
    std::string iface = raw.substr(0, colon);
    Trim(iface);
    if (iface.empty() || iface == "lo") return false;
    std::istringstream ss(raw.substr(colon + 1));
    unsigned long long rb = 0, rp = 0, re = 0, rr = 0, rt = 0, rm = 0, rn = 0, rc = 0, tb = 0;
    ss >> rb >> rp >> re >> rr >> rt >> rm >> rn >> rc >> tb;
    if (!ss && rb == 0 && tb == 0) return false;
    bytesIn = rb;
    bytesOut = tb;
    return true;
}
