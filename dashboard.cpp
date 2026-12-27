#include "dashboard.h"
#include "theme.h"
#include "system_monitor.h"
#include "speedtest.h"
#include "stress_test.h"
#include "format.h"
#include "anomaly.h"
#include "ui_text.h"
#include "raylib.h"
#include <string>
#include <vector>
#include <ctime>
#include <cmath>
#include <cstdio>
#include <thread>
#include <atomic>

// ── Global definitions ────────────────────────────────────────────────────────
SystemStats      stats;
std::vector<LogEntry> logEntries;
float            timeAccumulator = 0.0f;
Font             retroFont;
bool             hasCustomFont   = false;
int              currentMenu     = MENU_DASHBOARD;
int              selectedOption  = 0;
bool             showMenu        = false;
float            menuBlinkTimer  = 0.0f;
DashboardWidgets widgets;
bool             showWidgetMenu  = false;
int              selectedWidget  = 0;
bool             isFirstRun      = true;
AnomalyState     anomaly;

// ── Widget state helper ───────────────────────────────────────────────────────
void GetWidgetStates(bool* states[WIDGET_COUNT]) {
    states[WIDGET_CPU]          = &widgets.showCPU;
    states[WIDGET_RAM]          = &widgets.showRAM;
    states[WIDGET_DISK]         = &widgets.showDisk;
    states[WIDGET_NETWORK]      = &widgets.showNetwork;
    states[WIDGET_ANOMALY]      = &widgets.showAnomaly;
    states[WIDGET_LOG]          = &widgets.showSystemLog;
    states[WIDGET_TIME]         = &widgets.showSystemTime;
    states[WIDGET_PROCESSES]    = &widgets.showProcesses;
    states[WIDGET_UPTIME]       = &widgets.showUptime;
    states[WIDGET_COMPUTERNAME] = &widgets.showComputerName;
}

// ── Log ───────────────────────────────────────────────────────────────────────
void AddLogEntry(const std::string& message, Color entryColor) {
    logEntries.push_back({ message, GetTime(), entryColor });
    if (logEntries.size() > 40)
        logEntries.erase(logEntries.begin());
}

// ── Stats ─────────────────────────────────────────────────────────────────────
void InitializeStats() {
    srand(static_cast<unsigned>(time(nullptr)));
    stats = SystemStats{};
    stats.cpu      = stats.targetCpu      = 45.f;
    stats.ram      = stats.targetRam      = 60.f;
    stats.disk     = stats.targetDisk     = 70.f;
    stats.netDown  = stats.targetNetDown  = 15.f;
    stats.netUp    = stats.targetNetUp    = 3.f;
    stats.useRealData = false;
    stats.processCount  = 120;
    stats.uptimeSeconds = 3600;
    GetHostName(stats.computerName, sizeof(stats.computerName));
}

void UpdateStats(float deltaTime) {
    PollSpeedTest();

    // Network is always real regardless of mode
    static float netTimer = 0.f;
    netTimer += deltaTime;
    if (netTimer >= 1.f) {
        UpdateNetworkStats();
        stats.targetNetDown = GetNetDownKBps();
        stats.targetNetUp   = GetNetUpKBps();
        netTimer = 0.f;
    }

    if (stats.useRealData) {
        // Sample OS counters a few times per second instead of every frame.
        static float sampleTimer = 1.f;
        sampleTimer += deltaTime;
        if (sampleTimer >= 0.25f) {
            stats.targetCpu  = GetRealCPUUsage();
            stats.targetRam  = GetRealRAMUsage();
            stats.targetDisk = GetRealDiskUsage();
            sampleTimer = 0.f;
        }

        static float infoTimer = 2.f;
        infoTimer += deltaTime;
        if (infoTimer >= 2.f) {
            stats.processCount  = GetProcessCount();
            stats.uptimeSeconds = GetSystemUptimeSeconds();
            infoTimer = 0.f;
        }
    } else {
        if (GetRandomValue(0, 100) < 2) {
            stats.targetCpu  = static_cast<float>(GetRandomValue(20, 80));
            stats.targetRam  = static_cast<float>(GetRandomValue(40, 90));
            stats.targetDisk = static_cast<float>(GetRandomValue(60, 95));
        }
        stats.processCount  = 120 + GetRandomValue(-5, 5);
        stats.uptimeSeconds = static_cast<unsigned long long>(GetTime()) + 3600;

        static float simLogTimer = 0.f;
        simLogTimer += deltaTime;
        if (simLogTimer >= 2.4f) {
            GenerateRandomLog();
            simLogTimer = 0.f;
        }
    }
    const float S = stats.useRealData ? 5.f : 2.f;
    float k = deltaTime * S;
    if (k > 1.f) k = 1.f;
    stats.cpu     += (stats.targetCpu     - stats.cpu)     * k;
    stats.ram     += (stats.targetRam     - stats.ram)     * k;
    stats.disk    += (stats.targetDisk    - stats.disk)    * k;
    stats.netDown += (stats.targetNetDown - stats.netDown) * k;
    stats.netUp   += (stats.targetNetUp   - stats.netUp)   * k;
    if (stats.netDown < 0.f) stats.netDown = 0.f;
    if (stats.netUp   < 0.f) stats.netUp   = 0.f;

    // ── Anomaly detection ───────────────────────────────────────────────────
    if (stats.useRealData) {
        // Update rolling network baseline (EMA, ~30s time constant)
        float netTotal = stats.netDown + stats.netUp;
        anomaly.netBaseline = UpdateNetBaseline(anomaly.netBaseline, netTotal, deltaTime);

        bool wasTriggered = anomaly.triggered;

        // CPU sustained above 90%
        static float cpuHighTimer = 0.f;
        if (stats.cpu > 90.f) cpuHighTimer += deltaTime;
        else                  cpuHighTimer  = 0.f;

        AnomalyInput input;
        input.cpu = stats.cpu;
        input.ram = stats.ram;
        input.netTotalKBps = netTotal;
        input.netBaselineKBps = anomaly.netBaseline;
        input.cpuHighSeconds = cpuHighTimer;
        AnomalyResult result = EvaluateAnomaly(input);
        anomaly.triggered = result.triggered;
        anomaly.reason = result.reason;

        // Log when state changes
        if (anomaly.triggered && !wasTriggered)
            AddLogEntry("[ANOMALY] " + anomaly.reason, RED);
        else if (!anomaly.triggered && wasTriggered)
            AddLogEntry("[ANOMALY] Condition cleared", GREEN_PHOSPHOR);
    } else {
        // In sim mode reset everything
        anomaly.triggered   = false;
        anomaly.reason      = "NONE DETECTED";
        anomaly.netBaseline = -1.f;
        static float cpuHighTimer = 0.f; cpuHighTimer = 0.f;
    }
}

void GenerateRandomLog() {
    static const char* msgs[] = {
        "[INFO] Boot sequence complete",
        "[NET] Packet received from 192.168.1.1",
        "[CPU] Core 0 temperature normal",
        "[MEM] Cache flushed successfully",
        "[DISK] Defragmentation complete",
        "[SECURITY] Firewall active",
        "[NET] Connection established",
        "[SYSTEM] Heartbeat signal received",
        "[PROC] Task scheduler running",
        "[IO] Buffer cleared",
        "[NET] Data transmission complete",
        "[CPU] Frequency scaling active",
        "[TEMP] Thermal sensors calibrated",
        "[POWER] UPS status: ONLINE",
        "[LOG] Rotation complete"
    };
    AddLogEntry(msgs[GetRandomValue(0, 14)], GREEN_PHOSPHOR);
}

// ── Drawing helpers ───────────────────────────────────────────────────────────
static float ClampPct(float value) {
    return ClampPercent(value);
}

static float ContrastAgainstBlack(Color c) {
    auto lin = [](unsigned char v) {
        float x = v / 255.f;
        return x <= 0.04045f ? x / 12.92f : powf((x + 0.055f) / 1.055f, 2.4f);
    };
    float L = 0.2126f * lin(c.r) + 0.7152f * lin(c.g) + 0.0722f * lin(c.b);
    return (L + 0.05f) / 0.05f;
}

// Fade aged log lines, but never below WCAG AA contrast on the black panel.
static unsigned char ReadableLogAlpha(Color c, float fade) {
    if (fade > 1.f) fade = 1.f;
    if (fade < 0.f) fade = 0.f;
    unsigned char floorA = 255;
    for (int a = 255; a >= 1; --a) {
        Color faded = c;
        faded.r = static_cast<unsigned char>(c.r * a / 255);
        faded.g = static_cast<unsigned char>(c.g * a / 255);
        faded.b = static_cast<unsigned char>(c.b * a / 255);
        if (ContrastAgainstBlack(faded) < 4.5f) break;
        floorA = static_cast<unsigned char>(a);
    }
    unsigned char wanted = static_cast<unsigned char>(255.f * fade);
    return wanted < floorA ? floorA : wanted;
}

static std::string Ellipsize(const std::string& text, int fontSize, int maxWidth) {
    return EllipsizeToWidth(text, fontSize, maxWidth, MeasureUiText);
}

static std::string DiskLabel(const DiskInfo& drv) {
    return DiskLabelFromMount(drv.mountPoint, drv.letter);
}

void DrawProgressBar(int x, int y, int w, int h, float value, Color barColor) {
    value = ClampPct(value);
    DrawRectangle(x, y, w, h, COLOR_BLACK);
    DrawRectangleLines(x, y, w, h, DIM_GREEN);
    int fill = static_cast<int>((w - 4) * (value / 100.f));
    if (fill > 0) DrawRectangle(x + 2, y + 2, fill, h - 4, barColor);
    std::string txt = std::to_string(static_cast<int>(value)) + "%";
    int tw = MeasureUiText(txt.c_str(), 16);
    int tx = x + w / 2 - tw / 2;
    // Keep the label readable on both the empty track and the filled portion.
    Color txtCol = (fill >= (tx + tw - x)) ? COLOR_BLACK : barColor;
    DrawUiText(txt.c_str(), tx, y + h / 2 - 8, 16, txtCol);
}

void DrawPanel(int x, int y, int w, int h, const char* title) {
    DrawRectangle(x, y, w, h, COLOR_BLACK);
    DrawRectangleLines(x, y, w, h, DIM_GREEN);
    if (title && title[0]) {
        int tw = MeasureUiText(title, 14);
        DrawRectangle(x + 10, y - 8, tw + 8, 16, COLOR_BLACK);
        DrawUiText(title, x + 14, y - 7, 14, GREEN_PHOSPHOR);
    }
}

// ── Main menu overlay (inside shader) ────────────────────────────────────────
void DrawMenu() {
    if (!showMenu) return;

    int mX = WINDOW_WIDTH - 440, mY = 80, mW = 400, mH = MENU_COUNT * 38 + 130;
    DrawRectangle(mX, mY, mW, mH, COLOR_BLACK);
    DrawRectangleLines(mX, mY, mW, mH, GREEN_PHOSPHOR);
    DrawUiText("CONTROL PANEL", mX + 20, mY + 16, 22, GREEN_PHOSPHOR);
    DrawLine(mX + 10, mY + 46, mX + mW - 10, mY + 46, DIM_GREEN);
    DrawUiText("UP/DOWN  ENTER select  TAB close", mX + 20, mY + mH - 28, 13, DIM_GREEN);

    int oY = mY + 56;
    for (int i = 0; i < MENU_COUNT; i++) {
        Color c = (i == selectedOption) ? CYAN_HIGHLIGHT : GREEN_PHOSPHOR;
        if (i == selectedOption)
            DrawRectangle(mX + 4, oY - 4, mW - 8, 30, ColorAlpha(GREEN_PHOSPHOR, 0.12f));
        if (i == selectedOption && fmod(menuBlinkTimer, 1.f) < 0.5f)
            DrawUiText(">", mX + 14, oY + 2, 18, CYAN_HIGHLIGHT);
        DrawUiText(MENU_OPTIONS[i], mX + 36, oY + 2, 18, c);
        if (i == currentMenu)
            DrawUiText("[ACTIVE]", mX + mW - 90, oY + 4, 13, AMBER_PHOSPHOR);
        oY += 38;
    }
}

// ── Hardware info (fetched once on background thread) ─────────────────────────
static HardwareInfo s_hwInfo;
static std::atomic<bool> s_hwReady{false};
static bool s_hwFetchStarted = false;

static void FetchHardwareInfoThread() {
    s_hwInfo  = GetHardwareInfo();
    s_hwReady = true;
}

static void EnsureHardwareInfo() {
    if (!s_hwFetchStarted) {
        s_hwFetchStarted = true;
        std::thread(FetchHardwareInfoThread).detach();
    }
}

// ── Dashboard ─────────────────────────────────────────────────────────────────
void DrawDashboard() {
    ClearBackground(COLOR_BLACK);
    EnsureHardwareInfo();

    const int PAD  = 10;
    const int HDR  = 55;
    const int BOT  = 30;
    const int COLW = 620;
    const int LX   = PAD;
    const int RX   = COLW + PAD * 3;
    const int RW   = WINDOW_WIDTH - RX - PAD;
    const int CT   = HDR + PAD * 2;
    const int CB   = WINDOW_HEIGHT - BOT - PAD * 2;
    const int CH   = CB - CT;

    // Header
    DrawRectangle(0, 0, WINDOW_WIDTH, HDR, ColorAlpha(COLOR_BLACK, 0.85f));
    DrawLine(0, HDR, WINDOW_WIDTH, HDR, DIM_GREEN);
    const char* title = stats.useRealData ? "MAINFRAME ONLINE [LIVE]" : "MAINFRAME ONLINE [SIM]";
    int tw = MeasureUiText(title, 36);
    DrawUiText(title, WINDOW_WIDTH / 2 - tw / 2, 10, 36, GREEN_PHOSPHOR);

    const int titleLeft = WINDOW_WIDTH / 2 - tw / 2;
    const int headerMaxW = titleLeft - (LX + PAD) - 12;
    if (widgets.showComputerName && stats.computerName[0]) {
        std::string h = Ellipsize("HOST: " + std::string(stats.computerName), 14, headerMaxW);
        DrawUiText(h.c_str(), LX + PAD, 8, 14, DIM_GREEN);
    }
    if (s_hwReady.load()) {
        if (!s_hwInfo.cpuName.empty()) {
            std::string c = Ellipsize("CPU: " + s_hwInfo.cpuName, 13, headerMaxW);
            DrawUiText(c.c_str(), LX + PAD, 24, 13, DIM_GREEN);
        }
        if (!s_hwInfo.gpuName.empty()) {
            std::string g = Ellipsize("GPU: " + s_hwInfo.gpuName, 13, headerMaxW);
            DrawUiText(g.c_str(), LX + PAD, 38, 13, DIM_GREEN);
        }
    } else {
        DrawUiText("CPU: detecting...", LX + PAD, 24, 13, DIM_GREEN);
        DrawUiText("GPU: detecting...", LX + PAD, 38, 13, DIM_GREEN);
    }
    if (widgets.showSystemTime) {
        time_t now = time(nullptr);
        struct tm* t = localtime(&now);
        char buf[32]; strftime(buf, sizeof(buf), "%H:%M:%S", t);
        std::string ts = std::string("TIME: ") + buf;
        int tsw = MeasureUiText(ts.c_str(), 16);
        DrawUiText(ts.c_str(), WINDOW_WIDTH - tsw - PAD * 2, 20, 16, DIM_GREEN);
    }

    const bool showSystemInfo = (currentMenu == MENU_SYSTEM_INFO);
    const bool showNetworkView = (currentMenu == MENU_NETWORK_TEST);

    // Left panel - metrics (hidden while System Information occupies the workspace)
    if (!showSystemInfo) {
        DrawPanel(LX, CT, COLW, CH, "SYSTEM METRICS");
        int rowH = 38, barX = LX + 110, barW = 280, barH = 22;
        int detX = barX + barW + 10, rowY = CT + 20;
        const int metricsBottom = CT + CH - 8;

        if (widgets.showCPU) {
            if (stats.useRealData) {
                Color cpuCol = stats.cpu > 90.f ? YELLOW_ALERT : stats.cpu > 70.f ? AMBER_PHOSPHOR : GREEN_PHOSPHOR;
                DrawUiText("CPU", LX + 14, rowY + 2, 18, cpuCol);
                DrawProgressBar(barX, rowY, barW, barH, stats.cpu, cpuCol);
            } else {
                DrawUiText("CPU", LX + 14, rowY + 2, 18, DIM_GREEN);
                DrawUiText("-- enable real monitoring --", barX + 4, rowY + 4, 13, DIM_GREEN);
            }
            rowY += rowH;
        }
        if (widgets.showRAM) {
            if (stats.useRealData) {
                Color ramCol = stats.ram > 90.f ? YELLOW_ALERT : stats.ram > 75.f ? AMBER_PHOSPHOR : GREEN_PHOSPHOR;
                DrawUiText("RAM", LX + 14, rowY + 2, 18, ramCol);
                DrawProgressBar(barX, rowY, barW, barH, stats.ram, ramCol);
                std::string d = std::to_string(GetUsedRAM_MB()) + "/" + std::to_string(GetTotalRAM_MB()) + " MB";
                DrawUiText(d.c_str(), detX, rowY + 4, 14, DIM_GREEN);
            } else {
                DrawUiText("RAM", LX + 14, rowY + 2, 18, DIM_GREEN);
                DrawUiText("-- enable real monitoring --", barX + 4, rowY + 4, 13, DIM_GREEN);
            }
            rowY += rowH;
        }
        if (widgets.showDisk) {
            static std::vector<DiskInfo> drives;
            static float driveTimer = 5.f;
            driveTimer += GetFrameTime();
            if (driveTimer >= 5.f) { drives = GetAllDrives(); driveTimer = 0.f; }

            for (const auto& drv : drives) {
                if (rowY + rowH > metricsBottom) break;
                std::string label = Ellipsize(DiskLabel(drv), 16, 90);
                DrawUiText(label.c_str(), LX + 14, rowY + 2, 16, GREEN_PHOSPHOR);
                Color dCol = drv.usedPct > 90.f ? YELLOW_ALERT :
                             drv.usedPct > 70.f ? AMBER_PHOSPHOR : GREEN_PHOSPHOR;
                DrawProgressBar(barX, rowY, barW, barH, drv.usedPct, dCol);
                if (drv.ready) {
                    char detail[32];
                    snprintf(detail, sizeof(detail), "%llu/%llu GB", drv.usedGB, drv.totalGB);
                    DrawUiText(detail, detX, rowY + 4, 14, DIM_GREEN);
                }
                rowY += rowH;
            }
        }

        bool hasText = widgets.showNetwork || widgets.showProcesses || widgets.showUptime || widgets.showAnomaly;
        if (hasText && rowY > CT + 20) {
            DrawLine(LX + 10, rowY, LX + COLW - 10, rowY, DIM_GREEN);
            rowY += 10;
        }
        if (widgets.showNetwork) {
            std::string down = FormatNetRate(stats.netDown);
            std::string up = FormatNetRate(stats.netUp);
            char netBuf[80];
            snprintf(netBuf, sizeof(netBuf), "NET  %s DOWN   %s UP", down.c_str(), up.c_str());
            Color netCol = (stats.netDown > 512.f || stats.netUp > 512.f) ? AMBER_PHOSPHOR : GREEN_PHOSPHOR;
            DrawUiText(netBuf, LX + 14, rowY, 18, netCol);
            // Network throughput is sampled live in both SIM and LIVE modes.
            rowY += rowH;
        }
        if (widgets.showProcesses) {
            std::string s = "PROC  " + std::to_string(stats.processCount) + " running";
            DrawUiText(s.c_str(), LX + 14, rowY, 18, GREEN_PHOSPHOR);
            rowY += rowH;
        }
        if (widgets.showUptime) {
            unsigned long long up = stats.uptimeSeconds;
            std::string upLine = "UP    " + FormatUptime(up, false);
            DrawUiText(upLine.c_str(), LX + 14, rowY, 18, GREEN_PHOSPHOR);
            rowY += rowH;
        }
        if (widgets.showAnomaly) {
            anomaly.flashTimer += GetFrameTime() * (anomaly.triggered ? 6.f : 2.f);
            if (anomaly.triggered) {
                // Red flash when something is wrong
                Color ac = RED;
                ac.a = static_cast<unsigned char>(120 + 135 * fabsf(sinf(anomaly.flashTimer)));
                std::string label = "ANOMALY  " + anomaly.reason;
                DrawUiText(label.c_str(), LX + 14, rowY, 18, ac);
            } else {
                // Gentle green pulse when all clear
                Color ac = GREEN_PHOSPHOR;
                ac.a = static_cast<unsigned char>(160 + 95 * sinf(anomaly.flashTimer));
                DrawUiText("ANOMALY  NONE DETECTED", LX + 14, rowY, 18, ac);
            }
            rowY += rowH;
        }
    }  // !showSystemInfo

    // Right panel - log (overlay views replace this column)
    if (widgets.showSystemLog && !showSystemInfo && !showNetworkView) {
        DrawPanel(RX, CT, RW, CH, "SYSTEM LOG");
        int logY = CT + 18, logMax = CT + CH - 10;
        for (int i = (int)logEntries.size() - 1; i >= 0 && logY + 18 < logMax; i--) {
            float age = GetTime() - logEntries[i].time;
            Color c = logEntries[i].color;
            float fade = 1.f - age / 90.f;
            c.a = ReadableLogAlpha(c, fade);
            std::string line = Ellipsize(logEntries[i].message, 14, RW - 20);
            DrawUiText(line.c_str(), RX + 10, logY, 14, c);
            logY += 18;
        }
    }

    // Bottom bar
    DrawLine(0, WINDOW_HEIGHT - BOT, WINDOW_WIDTH, WINDOW_HEIGHT - BOT, DIM_GREEN);
    DrawUiText("TAB: Menu", PAD, WINDOW_HEIGHT - BOT + 8, 14, DIM_GREEN);

    // Stress test indicator / hint
    if (stressState == StressTestState::RUNNING) {
        static float stressFlash = 0.f;
        stressFlash += GetFrameTime() * 5.f;
        Color sc = AMBER_PHOSPHOR;
        sc.a = (unsigned char)(160 + 95 * fabsf(sinf(stressFlash)));
        char stressBuf[48];
        snprintf(stressBuf, sizeof(stressBuf), "STRESS  %.0f%%  [F5] STOP", stressProgress * 100.f);
        int sw = MeasureUiText(stressBuf, 14);
        DrawUiText(stressBuf, WINDOW_WIDTH / 2 - sw / 2, WINDOW_HEIGHT - BOT + 8, 14, sc);
    } else {
        const char* mode = stats.useRealData ? "MODE: LIVE  [F5] STRESS TEST" : "MODE: SIM";
        int mw = MeasureUiText(mode, 14);
        DrawUiText(mode, WINDOW_WIDTH / 2 - mw / 2, WINDOW_HEIGHT - BOT + 8, 14, DIM_GREEN);
    }

    const char* rightHint = THEME_NAMES[currentTheme];
    if (showNetworkView) rightHint = "ENTER: test   S: save   ESC: back";
    else if (showSystemInfo) rightHint = "ESC: back";
    int tnw = MeasureUiText(rightHint, 14);
    DrawUiText(rightHint, WINDOW_WIDTH - tnw - PAD, WINDOW_HEIGHT - BOT + 8, 14, DIM_GREEN);

    // View overlays (replace right panel / full area when active)
    if (currentMenu == MENU_NETWORK_TEST) {
        DrawNetworkDiagnostics();
    }
    if (currentMenu == MENU_SYSTEM_INFO) {
        DrawSystemInfo();
    }

    DrawMenu();
}

// ── Speed test panel (drawn here to avoid Windows/raylib header conflicts) ────
static void DrawSpeedTestPanel(int x, int y, int w, int h) {
    PollSpeedTest();
    const Color NT  = {255, 255, 255, 255};
    const int   PAD = 12;

    const char* stateStr = "IDLE - PRESS ENTER TO START";
    Color stateCol = DIM_GREEN;
    if      (speedTestState == SpeedTestState::RUNNING) { stateStr = "RUNNING..."; stateCol = AMBER_PHOSPHOR; }
    else if (speedTestState == SpeedTestState::DONE)    { stateStr = "COMPLETE";   stateCol = GREEN_PHOSPHOR; }
    else if (speedTestState == SpeedTestState::FAILED)  { stateStr = "FAILED - CHECK CONNECTION"; stateCol = YELLOW_ALERT; }

    DrawUiText(stateStr, x + PAD, y + PAD + 2, 13, stateCol);
    DrawLine(x + PAD, y + 30, x + w - PAD, y + 30, DIM_GREEN);

    int cy = y + 36;

    if (speedTestState == SpeedTestState::RUNNING) {
        int bw = w - PAD * 2;
        DrawRectangle(x + PAD, cy, bw, 14, COLOR_BLACK);
        DrawRectangleLines(x + PAD, cy, bw, 14, DIM_GREEN);
        int fill = static_cast<int>(bw * speedTestProgress);
        if (fill > 2) DrawRectangle(x + PAD + 1, cy + 1, fill - 2, 12, GREEN_PHOSPHOR);
        char pct[16]; snprintf(pct, sizeof(pct), "%.0f%%", speedTestProgress * 100.f);
        DrawUiText(pct, x + PAD + bw / 2 - 12, cy, 13, NT);
        cy += 20;
        DrawUiText("speed.cloudflare.com", x + PAD, cy, 12, DIM_GREEN);
    }

    if (speedTestState == SpeedTestState::DONE) {
        char buf[64];
        snprintf(buf, sizeof(buf), "DL  %.1f Mbps", speedTestResult.downloadMbps);
        DrawUiText(buf, x + PAD, cy, 15, GREEN_PHOSPHOR); cy += 20;

        snprintf(buf, sizeof(buf), "UL  est. %.1f Mbps", speedTestResult.uploadMbps);
        DrawUiText(buf, x + PAD, cy, 15, AMBER_PHOSPHOR); cy += 20;

        Color pingCol = speedTestResult.pingMs < 50.f ? GREEN_PHOSPHOR :
                        speedTestResult.pingMs < 100.f ? AMBER_PHOSPHOR : YELLOW_ALERT;
        snprintf(buf, sizeof(buf), "PING  %.0f ms", speedTestResult.pingMs);
        DrawUiText(buf, x + PAD, cy, 15, pingCol); cy += 20;

        DrawLine(x + PAD, cy, x + w - PAD, cy, {40, 40, 40, 255}); cy += 6;
        DrawUiText(speedTestResult.timestamp.c_str(), x + PAD, cy, 11, DIM_GREEN); cy += 16;
        DrawUiText("ENTER: rerun   S: save", x + PAD, cy, 12, DIM_GREEN);
    }

    if (speedTestHasSaved) {
        char saved[80];
        snprintf(saved, sizeof(saved), "Saved: %.1f Mbps  %s",
            speedTestLastSaved.downloadMbps, speedTestLastSaved.timestamp.c_str());
        DrawUiText(saved, x + PAD, y + h - 18, 11, DIM_GREEN);
    }
}

// ── Network Diagnostics view ──────────────────────────────────────────────────
void DrawNetworkDiagnostics() {
    const int PAD = 10;
    const int HDR = 55;
    const int BOT = 30;
    const int RX  = 640 + PAD * 3;
    const int RW  = WINDOW_WIDTH - RX - PAD;
    const int CT  = HDR + PAD * 2;
    const int CH  = WINDOW_HEIGHT - BOT - PAD * 2 - CT;

    // Split: top 55% adapters, bottom 45% speed test
    const int ADAPTER_H  = static_cast<int>(CH * 0.52f);
    const int SPEEDTEST_H = CH - ADAPTER_H - PAD;
    const int SPEEDTEST_Y = CT + ADAPTER_H + PAD;

    // ── Adapter panel ─────────────────────────────────────────────────────────
    static std::vector<AdapterInfo> adapters;
    static float refreshTimer = 2.f;
    refreshTimer += GetFrameTime();
    if (refreshTimer >= 2.f) { adapters = GetAdapterList(); refreshTimer = 0.f; }

    DrawPanel(RX, CT, RW, ADAPTER_H, "NETWORK ADAPTERS");

    // Live throughput bar
    float down = stats.netDown, up = stats.netUp;
    char throughput[80];
    std::string downFmt = FormatNetRate(down);
    std::string upFmt = FormatNetRate(up);
    snprintf(throughput, sizeof(throughput), "LIVE  %s DOWN   %s UP", downFmt.c_str(), upFmt.c_str());
    Color tCol = (down > 512.f || up > 512.f) ? AMBER_PHOSPHOR : GREEN_PHOSPHOR;
    DrawUiText(throughput, RX + 10, CT + 16, 14, tCol);
    DrawLine(RX + 10, CT + 34, RX + RW - 10, CT + 34, DIM_GREEN);

    int ay = CT + 40;
    const int lineH = 16;
    if (adapters.empty()) {
        DrawUiText("No adapters found", RX + 10, ay, 13, DIM_GREEN);
    }
    for (const auto& a : adapters) {
        if (ay + lineH * 4 > CT + ADAPTER_H - 6) break;
        Color sc = a.connected ? GREEN_PHOSPHOR : DIM_GREEN;
        std::string name = a.name.size() > 30 ? a.name.substr(0, 27) + "..." : a.name;
        DrawUiText(name.c_str(), RX + 10, ay, 13, sc);
        DrawUiText(a.connected ? "[UP]" : "[DN]", RX + RW - 46, ay, 12, sc);
        ay += lineH;

        std::string ip = "  " + a.ipAddress;
        DrawUiText(ip.c_str(), RX + 10, ay, 12, DIM_GREEN);

        char spd[32];
        if      (a.speed >= 1000000000UL) snprintf(spd, sizeof(spd), "%.0fGbps", a.speed/1e9);
        else if (a.speed >= 1000000UL)    snprintf(spd, sizeof(spd), "%.0fMbps", a.speed/1e6);
        else if (a.speed > 0)             snprintf(spd, sizeof(spd), "%.0fKbps", a.speed/1e3);
        else                              snprintf(spd, sizeof(spd), "N/A");
        DrawUiText(spd, RX + RW - MeasureUiText(spd, 12) - 6, ay, 12, DIM_GREEN);
        ay += lineH;

        char rx[40];
        snprintf(rx, sizeof(rx), "  RX %.1fMB  TX %.1fMB",
            a.bytesIn/(1024.0*1024.0), a.bytesOut/(1024.0*1024.0));
        DrawUiText(rx, RX + 10, ay, 12, DIM_GREEN);
        ay += lineH;

        DrawLine(RX + 10, ay + 1, RX + RW - 10, ay + 1, {40, 40, 40, 255});
        ay += 6;
    }

    // ── Speed test panel ──────────────────────────────────────────────────────
    DrawPanel(RX, SPEEDTEST_Y, RW, SPEEDTEST_H, "SPEED TEST");
    DrawSpeedTestPanel(RX, SPEEDTEST_Y, RW, SPEEDTEST_H);
}

// ── System Information view ───────────────────────────────────────────────────
void DrawSystemInfo() {
    const int PAD  = 10;
    const int HDR  = 55;
    const int BOT  = 30;
    const int CT   = HDR + PAD * 2;
    const int CB   = WINDOW_HEIGHT - BOT - PAD;
    const int CH   = CB - CT;
    const int HALF = (WINDOW_WIDTH - PAD * 3) / 2;
    const int LX   = PAD;
    const int RX   = LX + HALF + PAD;
    const int LH   = 20;   // line height
    const int FS   = 15;   // font size body
    const int FS_H = 13;   // font size sub-header

    // ── Left panel: Processor & Memory ───────────────────────────────────────
    DrawPanel(LX, CT, HALF, CH, "PROCESSOR & MEMORY");
    int y = CT + 20;

    // CPU
    DrawUiText("PROCESSOR", LX + 14, y, FS_H, AMBER_PHOSPHOR); y += LH;
    DrawLine(LX + 14, y, LX + HALF - 14, y, DIM_GREEN); y += 6;

    if (s_hwReady.load() && !s_hwInfo.cpuName.empty()) {
        // Word-wrap the CPU name across two lines if needed
        std::string cn = s_hwInfo.cpuName;
        if ((int)MeasureUiText(cn.c_str(), FS) > HALF - 28) {
            // Split at last space before midpoint
            size_t mid = cn.size() / 2;
            size_t sp  = cn.rfind(' ', mid + 10);
            if (sp != std::string::npos) {
                DrawUiText(cn.substr(0, sp).c_str(), LX + 14, y, FS, GREEN_PHOSPHOR); y += LH;
                DrawUiText(cn.substr(sp + 1).c_str(), LX + 14, y, FS, GREEN_PHOSPHOR); y += LH;
            } else {
                DrawUiText(cn.c_str(), LX + 14, y, FS, GREEN_PHOSPHOR); y += LH;
            }
        } else {
            DrawUiText(cn.c_str(), LX + 14, y, FS, GREEN_PHOSPHOR); y += LH;
        }
    } else {
        DrawUiText(s_hwReady.load() ? "Unknown" : "Detecting...", LX + 14, y, FS, DIM_GREEN); y += LH;
    }

    // Live CPU usage
    if (stats.useRealData) {
        char cpuBuf[48];
        snprintf(cpuBuf, sizeof(cpuBuf), "Usage: %.1f%%", stats.cpu);
        Color cpuCol = stats.cpu > 90.f ? YELLOW_ALERT : stats.cpu > 70.f ? AMBER_PHOSPHOR : GREEN_PHOSPHOR;
        DrawUiText(cpuBuf, LX + 14, y, FS, cpuCol);
    } else {
        DrawUiText("Usage: -- (enable real monitoring)", LX + 14, y, FS, DIM_GREEN);
    }
    y += LH + 8;

    // RAM
    DrawUiText("MEMORY", LX + 14, y, FS_H, AMBER_PHOSPHOR); y += LH;
    DrawLine(LX + 14, y, LX + HALF - 14, y, DIM_GREEN); y += 6;

    unsigned long long totalRam = GetTotalRAM_MB();
    unsigned long long usedRam  = GetUsedRAM_MB();
    char ramTotal[32], ramUsed[32];
    snprintf(ramTotal, sizeof(ramTotal), "Installed: %llu MB (%.1f GB)", totalRam, totalRam / 1024.f);
    DrawUiText(ramTotal, LX + 14, y, FS, GREEN_PHOSPHOR); y += LH;

    if (stats.useRealData) {
        snprintf(ramUsed, sizeof(ramUsed), "In use:    %llu MB", usedRam);
        float ramPct = totalRam > 0 ? (usedRam * 100.f / totalRam) : 0.f;
        Color ramCol = ramPct > 90.f ? YELLOW_ALERT : ramPct > 75.f ? AMBER_PHOSPHOR : GREEN_PHOSPHOR;
        DrawUiText(ramUsed, LX + 14, y, FS, ramCol); y += LH;
        // Mini bar
        int bw = HALF - 28;
        DrawRectangle(LX + 14, y, bw, 10, COLOR_BLACK);
        DrawRectangleLines(LX + 14, y, bw, 10, DIM_GREEN);
        int fill = (int)(bw * ramPct / 100.f);
        if (fill > 2) DrawRectangle(LX + 15, y + 1, fill - 2, 8, ramCol);
        y += 16;
    } else {
        DrawUiText("In use:    -- (enable real monitoring)", LX + 14, y, FS, DIM_GREEN); y += LH;
    }
    y += 8;

    // OS / System
    DrawUiText("SYSTEM", LX + 14, y, FS_H, AMBER_PHOSPHOR); y += LH;
    DrawLine(LX + 14, y, LX + HALF - 14, y, DIM_GREEN); y += 6;

    char hostBuf[80];
    snprintf(hostBuf, sizeof(hostBuf), "Hostname:  %s",
             stats.computerName[0] ? stats.computerName : "Unknown");
    DrawUiText(hostBuf, LX + 14, y, FS, GREEN_PHOSPHOR); y += LH;

    // OS version from HardwareInfo (fetched via wmic on background thread)
    if (s_hwReady.load() && !s_hwInfo.osVersion.empty()) {
        std::string osLine = Ellipsize("OS:        " + s_hwInfo.osVersion, FS, HALF - 28);
        DrawUiText(osLine.c_str(), LX + 14, y, FS, GREEN_PHOSPHOR); y += LH;
    }

    // Uptime
    unsigned long long up = GetSystemUptimeSeconds();
    std::string upLine = "Uptime:    " + FormatUptime(up, true);
    DrawUiText(upLine.c_str(), LX + 14, y, FS, GREEN_PHOSPHOR); y += LH;

    // Process count
    if (stats.useRealData) {
        char procBuf[40];
        snprintf(procBuf, sizeof(procBuf), "Processes: %d running", stats.processCount);
        DrawUiText(procBuf, LX + 14, y, FS, GREEN_PHOSPHOR);
    } else {
        DrawUiText("Processes: -- (enable real monitoring)", LX + 14, y, FS, DIM_GREEN);
    }

    // ── Right panel: GPU & Storage ────────────────────────────────────────────
    DrawPanel(RX, CT, HALF, CH, "GPU & STORAGE");
    y = CT + 20;

    // GPU
    DrawUiText("GRAPHICS", RX + 14, y, FS_H, AMBER_PHOSPHOR); y += LH;
    DrawLine(RX + 14, y, RX + HALF - 14, y, DIM_GREEN); y += 6;

    if (s_hwReady.load() && !s_hwInfo.gpuName.empty()) {
        std::string gn = s_hwInfo.gpuName;
        if ((int)MeasureUiText(gn.c_str(), FS) > HALF - 28) {
            size_t mid = gn.size() / 2;
            size_t sp  = gn.rfind(' ', mid + 10);
            if (sp != std::string::npos) {
                DrawUiText(gn.substr(0, sp).c_str(), RX + 14, y, FS, GREEN_PHOSPHOR); y += LH;
                DrawUiText(gn.substr(sp + 1).c_str(), RX + 14, y, FS, GREEN_PHOSPHOR); y += LH;
            } else {
                DrawUiText(gn.c_str(), RX + 14, y, FS, GREEN_PHOSPHOR); y += LH;
            }
        } else {
            DrawUiText(gn.c_str(), RX + 14, y, FS, GREEN_PHOSPHOR); y += LH;
        }
    } else {
        DrawUiText(s_hwReady.load() ? "Unknown" : "Detecting...", RX + 14, y, FS, DIM_GREEN); y += LH;
    }

    if (s_hwReady.load() && !s_hwInfo.gpuDriverVersion.empty()) {
        std::string drv = "Driver:    " + s_hwInfo.gpuDriverVersion;
        DrawUiText(drv.c_str(), RX + 14, y, FS, DIM_GREEN); y += LH;
    }
    y += 8;

    // Storage
    DrawUiText("STORAGE", RX + 14, y, FS_H, AMBER_PHOSPHOR); y += LH;
    DrawLine(RX + 14, y, RX + HALF - 14, y, DIM_GREEN); y += 6;

    static std::vector<DiskInfo> siDrives;
    static float siDriveTimer = 5.f;
    siDriveTimer += GetFrameTime();
    if (siDriveTimer >= 5.f) { siDrives = GetAllDrives(); siDriveTimer = 0.f; }

    for (const auto& drv : siDrives) {
        if (y + LH * 2 + 16 > CB) break;
        char drvBuf[96];
        std::string diskName = DiskLabel(drv);
        snprintf(drvBuf, sizeof(drvBuf), "%s   %llu / %llu GB used",
                 diskName.c_str(), drv.usedGB, drv.totalGB);
        Color dCol = drv.usedPct > 90.f ? YELLOW_ALERT :
                     drv.usedPct > 70.f ? AMBER_PHOSPHOR : GREEN_PHOSPHOR;
        DrawUiText(drvBuf, RX + 14, y, FS, dCol); y += LH;
        // Bar
        int bw = HALF - 28;
        DrawRectangle(RX + 14, y, bw, 8, COLOR_BLACK);
        DrawRectangleLines(RX + 14, y, bw, 8, DIM_GREEN);
        int fill = (int)(bw * drv.usedPct / 100.f);
        if (fill > 2) DrawRectangle(RX + 15, y + 1, fill - 2, 6, dCol);
        y += 14;
    }
    y += 8;

    DrawUiText("ESC  return to dashboard", LX + 14, CT + CH - 22, 12, DIM_GREEN);
}
