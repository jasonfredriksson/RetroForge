#include "config_io.h"

#include <sstream>

static int ParseInt(const std::string& val, bool& ok) {
    ok = false;
    if (val.empty()) return 0;
    try {
        size_t idx = 0;
        int v = std::stoi(val, &idx);
        if (idx != val.size()) return 0;
        ok = true;
        return v;
    } catch (...) {
        return 0;
    }
}

ConfigData ParseConfigText(const std::string& text) {
    ConfigData data;
    // A present config file is not a first run unless first_run=1.
    data.firstRun = false;

    std::istringstream in(text);
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string key = line.substr(0, eq);
        std::string val = line.substr(eq + 1);
        if (val.empty()) continue;

        bool ok = false;
        int v = ParseInt(val, ok);
        if (!ok) continue;

        if (key == "first_run") {
            data.firstRun = (v != 0);
        } else if (key == "theme") {
            data.theme = (v >= 0 && v < kConfigThemeCount) ? v : 0;
        } else if (key.size() > 7 && key.substr(0, 7) == "widget_") {
            bool idxOk = false;
            int idx = ParseInt(key.substr(7), idxOk);
            if (idxOk && idx >= 0 && idx < kConfigWidgetCount)
                data.widgets[idx] = (v != 0);
        }
    }
    return data;
}

std::string SerializeConfig(const ConfigData& data) {
    std::ostringstream out;
    out << "first_run=" << (data.firstRun ? 1 : 0) << "\n";
    int theme = data.theme;
    if (theme < 0 || theme >= kConfigThemeCount) theme = 0;
    out << "theme=" << theme << "\n";
    for (int i = 0; i < kConfigWidgetCount; i++)
        out << "widget_" << i << "=" << (data.widgets[i] ? 1 : 0) << "\n";
    return out.str();
}
