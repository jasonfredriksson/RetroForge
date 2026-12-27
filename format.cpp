#include "format.h"

#include <cstdio>

float ClampPercent(float value) {
    if (value < 0.f) return 0.f;
    if (value > 100.f) return 100.f;
    return value;
}

std::string FormatNetRate(float kbps) {
    if (kbps < 0.f) kbps = 0.f;
    char buf[32];
    if (kbps >= 1024.f)
        std::snprintf(buf, sizeof(buf), "%.2f MB/s", kbps / 1024.f);
    else
        std::snprintf(buf, sizeof(buf), "%.1f KB/s", kbps);
    return buf;
}

std::string FormatUptime(unsigned long long seconds, bool includeSeconds) {
    unsigned long long days = seconds / 86400;
    unsigned long long hours = (seconds % 86400) / 3600;
    unsigned long long minutes = (seconds % 3600) / 60;
    unsigned long long secs = seconds % 60;
    char buf[64];
    if (includeSeconds) {
        std::snprintf(buf, sizeof(buf), "%llud %02lluh %02llum %02llus",
                      days, hours, minutes, secs);
    } else {
        std::snprintf(buf, sizeof(buf), "%llud %02lluh %02llum",
                      days, hours, minutes);
    }
    return buf;
}

std::string DiskLabelFromMount(const std::string& mountPoint, char letter) {
    if (!mountPoint.empty()) {
        if (mountPoint.size() >= 2 && mountPoint[1] == ':')
            return mountPoint.substr(0, 2);
        return mountPoint;
    }
    char buf[4];
    std::snprintf(buf, sizeof(buf), "%c:", letter ? letter : '?');
    return buf;
}

std::string EllipsizeToWidth(const std::string& text, int fontSize, int maxWidth,
                             int (*measure)(const char*, int)) {
    if (maxWidth <= 0) return "";
    if (!measure) return text;
    if (measure(text.c_str(), fontSize) <= maxWidth) return text;
    std::string clipped = text;
    while (!clipped.empty() && measure((clipped + "...").c_str(), fontSize) > maxWidth)
        clipped.pop_back();
    return clipped.empty() ? "..." : clipped + "...";
}
