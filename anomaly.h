#pragma once

#include <string>

struct AnomalyInput {
    float cpu = 0.f;
    float ram = 0.f;
    float netTotalKBps = 0.f;
    float netBaselineKBps = -1.f;
    float cpuHighSeconds = 0.f;
};

struct AnomalyResult {
    bool triggered = false;
    std::string reason = "NONE DETECTED";
};

// CPU must stay above 90% for 3+ seconds, RAM above 95%, or network
// traffic must exceed 10x a rolling baseline greater than 1 KB/s.
AnomalyResult EvaluateAnomaly(const AnomalyInput& input);

// Exponential moving average with a ~30 second time constant.
float UpdateNetBaseline(float previousBaseline, float sample, float deltaTime);
