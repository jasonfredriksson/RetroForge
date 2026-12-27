#include "config.h"
#include "config_io.h"
#include "theme.h"
#include "dashboard.h"
#include "raylib.h"
#include <fstream>
#include <sstream>
#include <string>

static std::string GetConfigPath() {
    return std::string(GetApplicationDirectory()) + "dashboard.cfg";
}

static ConfigData CaptureConfig() {
    ConfigData data;
    data.firstRun = isFirstRun;
    data.theme = currentTheme;
    bool* ws[WIDGET_COUNT];
    GetWidgetStates(ws);
    for (int i = 0; i < WIDGET_COUNT && i < kConfigWidgetCount; i++)
        data.widgets[i] = *ws[i];
    return data;
}

static void ApplyConfig(const ConfigData& data) {
    isFirstRun = data.firstRun;
    currentTheme = data.theme;
    bool* ws[WIDGET_COUNT];
    GetWidgetStates(ws);
    for (int i = 0; i < WIDGET_COUNT && i < kConfigWidgetCount; i++)
        *ws[i] = data.widgets[i];
}

void SaveConfig() {
    std::ofstream f(GetConfigPath());
    if (!f.is_open()) return;
    f << SerializeConfig(CaptureConfig());
}

void LoadConfig() {
    std::ifstream f(GetConfigPath());
    if (!f.is_open()) {
        isFirstRun = true;
        return;
    }
    std::ostringstream ss;
    ss << f.rdbuf();
    ApplyConfig(ParseConfigText(ss.str()));
}
