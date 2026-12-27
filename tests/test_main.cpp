// RetroForge unit tests. These cover parsing, formatting, config, and
// anomaly rules without opening a window. The native UI is exercised
// separately by `RetroForge --smoke` under a virtual display.

#include "anomaly.h"
#include "app_cli.h"
#include "config_io.h"
#include "format.h"
#include "metrics_parse.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

static int gFails = 0;
static int gPasses = 0;

#define CHECK(cond)                                                                          \
    do {                                                                                     \
        if (cond) {                                                                          \
            gPasses++;                                                                       \
        } else {                                                                             \
            gFails++;                                                                        \
            std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);              \
        }                                                                                    \
    } while (0)

#define CHECK_EQ(a, b)                                                                       \
    do {                                                                                     \
        auto _va = (a);                                                                      \
        auto _vb = (b);                                                                      \
        if (_va == _vb) {                                                                    \
            gPasses++;                                                                       \
        } else {                                                                             \
            gFails++;                                                                        \
            std::fprintf(stderr, "FAIL %s:%d: %s == %s\n", __FILE__, __LINE__, #a, #b);      \
        }                                                                                    \
    } while (0)

static int FakeMeasure(const char* text, int fontSize) {
    int n = 0;
    for (const char* p = text; *p; ++p) n++;
    return n * fontSize / 2;
}

static void TestFormat() {
    CHECK(ClampPercent(-4.f) == 0.f);
    CHECK(ClampPercent(140.f) == 100.f);
    CHECK(ClampPercent(42.5f) == 42.5f);

    CHECK_EQ(FormatNetRate(12.34f), std::string("12.3 KB/s"));
    CHECK_EQ(FormatNetRate(2048.f), std::string("2.00 MB/s"));
    CHECK_EQ(FormatNetRate(-0.4f), std::string("0.0 KB/s"));

    CHECK_EQ(FormatUptime(90061, false), std::string("1d 01h 01m"));
    CHECK_EQ(FormatUptime(90061, true), std::string("1d 01h 01m 01s"));

    CHECK_EQ(DiskLabelFromMount("C:\\", 'C'), std::string("C:"));
    CHECK_EQ(DiskLabelFromMount("/", '/'), std::string("/"));
    CHECK_EQ(DiskLabelFromMount("/home", '/'), std::string("/home"));
    CHECK_EQ(DiskLabelFromMount("", 'D'), std::string("D:"));

    CHECK_EQ(EllipsizeToWidth("short", 16, 1000, FakeMeasure), std::string("short"));
    std::string clipped = EllipsizeToWidth("abcdefghijklmnopqrstuvwxyz", 16, 40, FakeMeasure);
    CHECK(clipped.size() < 26);
    CHECK(clipped.find("...") != std::string::npos);
    CHECK_EQ(EllipsizeToWidth("abc", 16, 0, FakeMeasure), std::string(""));
}

static void TestConfig() {
    ConfigData missing = ParseConfigText("");
    CHECK(missing.firstRun == false);  // empty but present file is not first-run
    CHECK_EQ(missing.theme, 0);

    ConfigData parsed = ParseConfigText(
        "first_run=0\n"
        "theme=3\n"
        "widget_0=1\n"
        "widget_1=0\n"
        "widget_99=1\n"
        "bogus=1\n"
        "theme=not-a-number\n");
    CHECK(parsed.firstRun == false);
    CHECK_EQ(parsed.theme, 3);
    CHECK(parsed.widgets[0] == true);
    CHECK(parsed.widgets[1] == false);

    ConfigData badTheme = ParseConfigText("theme=99\nfirst_run=1\n");
    CHECK_EQ(badTheme.theme, 0);
    CHECK(badTheme.firstRun == true);

    ConfigData round;
    round.firstRun = false;
    round.theme = 4;
    round.widgets[2] = false;
    ConfigData again = ParseConfigText(SerializeConfig(round));
    CHECK(again.firstRun == false);
    CHECK_EQ(again.theme, 4);
    CHECK(again.widgets[2] == false);
    CHECK(again.widgets[0] == true);
}

static void TestAnomaly() {
    AnomalyInput idle;
    idle.cpu = 20.f;
    idle.ram = 40.f;
    idle.netTotalKBps = 10.f;
    idle.netBaselineKBps = 10.f;
    CHECK(EvaluateAnomaly(idle).triggered == false);

    AnomalyInput cpu;
    cpu.cpu = 96.f;
    cpu.cpuHighSeconds = 3.0f;
    AnomalyResult cpuHit = EvaluateAnomaly(cpu);
    CHECK(cpuHit.triggered);
    CHECK(cpuHit.reason.find("CPU HIGH") != std::string::npos);

    AnomalyInput cpuBrief = cpu;
    cpuBrief.cpuHighSeconds = 2.9f;
    CHECK(EvaluateAnomaly(cpuBrief).triggered == false);

    AnomalyInput ram;
    ram.ram = 96.f;
    AnomalyResult ramHit = EvaluateAnomaly(ram);
    CHECK(ramHit.triggered);
    CHECK(ramHit.reason.find("RAM CRITICAL") != std::string::npos);

    AnomalyInput net;
    net.netBaselineKBps = 20.f;
    net.netTotalKBps = 250.f;
    AnomalyResult netHit = EvaluateAnomaly(net);
    CHECK(netHit.triggered);
    CHECK(netHit.reason.find("NET SPIKE") != std::string::npos);

    CHECK(UpdateNetBaseline(-1.f, 12.f, 1.f) == 12.f);
    float next = UpdateNetBaseline(10.f, 40.f, 30.f);
    CHECK(std::fabs(next - 40.f) < 0.001f);
}

static void TestMetricsParse() {
    CpuTimes sample = ParseProcStatCpuLine(
        "cpu  100 0 50 800 50 0 0 0 0 0");
    CHECK(sample.valid);
    CHECK_EQ(sample.idle, 850ULL);
    CHECK_EQ(sample.total, 1000ULL);

    CpuTimes later = ParseProcStatCpuLine(
        "cpu  200 0 100 850 50 0 0 0 0 0");
    float usage = CpuUsageFromSamples(sample, later);
    CHECK(usage > 70.f && usage < 80.f);

    CpuTimes steal = ParseProcStatCpuLine(
        "cpu  10 0 10 70 0 0 0 10 0 0");
    CHECK(steal.valid);
    CHECK_EQ(steal.total, 100ULL);

    CHECK(ParseProcStatCpuLine("intr 1 2 3").valid == false);

    MemInfoKb mem = ParseMemInfo(
        "MemTotal:       8000000 kB\n"
        "MemFree:        1000000 kB\n"
        "MemAvailable:   2000000 kB\n");
    CHECK(mem.valid);
    CHECK(RamUsagePercent(mem) > 74.f && RamUsagePercent(mem) < 76.f);
    CHECK_EQ(UsedRamMb(mem), 5859ULL);

    CHECK(IsVirtualFilesystem("tmpfs"));
    CHECK(IsVirtualFilesystem("overlay"));
    CHECK(IsVirtualFilesystem("cgroup2"));
    CHECK(IsVirtualFilesystem("fuse.agent-store"));
    CHECK(IsVirtualFilesystem("ext4") == false);
    CHECK(IsVirtualFilesystem("ntfs") == false);

    unsigned long long inB = 0, outB = 0;
    CHECK(ParseNetDevLine("  eth0: 1000 1 0 0 0 0 0 0 2000 0 0 0 0 0 0 0", inB, outB));
    CHECK_EQ(inB, 1000ULL);
    CHECK_EQ(outB, 2000ULL);
    CHECK(ParseNetDevLine("    lo: 9 0 0 0 0 0 0 0 9 0 0 0 0 0 0 0", inB, outB) == false);
}

static void TestCli() {
    char arg0[] = "RetroForge";
    char help[] = "--help";
    char smoke[] = "--smoke";
    char frames[] = "--frames";
    char n[] = "12";
    char live[] = "--live";
    char requireVga[] = "--require-vga";
    char* argvHelp[] = {arg0, help};
    CHECK(ParseAppCli(2, argvHelp).help);

    char* argvSmoke[] = {arg0, smoke, frames, n, live, requireVga};
    AppCli cli = ParseAppCli(6, argvSmoke);
    CHECK(cli.smoke);
    CHECK(cli.live);
    CHECK(cli.requireVga);
    CHECK_EQ(cli.smokeFrames, 12);
}

int main() {
    TestFormat();
    TestConfig();
    TestAnomaly();
    TestMetricsParse();
    TestCli();

    std::printf("retroforge_tests: %d passed, %d failed\n", gPasses, gFails);
    return gFails == 0 ? 0 : 1;
}
