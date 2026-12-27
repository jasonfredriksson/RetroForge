#pragma once

#include <string>
#include <vector>

static const int kConfigThemeCount = 5;
static const int kConfigWidgetCount = 10;

struct ConfigData {
    bool firstRun = true;
    int theme = 0;
    bool widgets[kConfigWidgetCount] = {
        true, true, true, true, true, true, true, true, true, true
    };
};

// Parse dashboard.cfg contents. Unknown keys are ignored.
// Missing file contents should be handled by the caller (first run).
ConfigData ParseConfigText(const std::string& text);

// Serialize config using the same keys LoadConfig understands.
std::string SerializeConfig(const ConfigData& data);
