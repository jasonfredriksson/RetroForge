#include "anomaly.h"

#include <cstdio>

AnomalyResult EvaluateAnomaly(const AnomalyInput& input) {
    AnomalyResult result;

    if (input.cpuHighSeconds >= 3.f && input.cpu > 90.f) {
        result.triggered = true;
        char buf[64];
        std::snprintf(buf, sizeof(buf), "CPU HIGH  %.0f%%", input.cpu);
        result.reason = buf;
        return result;
    }

    if (input.ram > 95.f) {
        result.triggered = true;
        char buf[64];
        std::snprintf(buf, sizeof(buf), "RAM CRITICAL  %.0f%%", input.ram);
        result.reason = buf;
        return result;
    }

    if (input.netBaselineKBps > 1.f &&
        input.netTotalKBps > input.netBaselineKBps * 10.f) {
        result.triggered = true;
        char buf[64];
        std::snprintf(buf, sizeof(buf), "NET SPIKE  %.0f KB/s", input.netTotalKBps);
        result.reason = buf;
        return result;
    }

    return result;
}

float UpdateNetBaseline(float previousBaseline, float sample, float deltaTime) {
    if (previousBaseline < 0.f) return sample;
    if (deltaTime < 0.f) deltaTime = 0.f;
    return previousBaseline + (sample - previousBaseline) * deltaTime * (1.f / 30.f);
}
