#include "app_cli.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

AppCli ParseAppCli(int argc, char** argv) {
    AppCli cli;
    for (int i = 1; i < argc; i++) {
        const char* arg = argv[i];
        if (std::strcmp(arg, "--help") == 0 || std::strcmp(arg, "-h") == 0) {
            cli.help = true;
        } else if (std::strcmp(arg, "--smoke") == 0) {
            cli.smoke = true;
        } else if (std::strcmp(arg, "--live") == 0) {
            cli.live = true;
        } else if (std::strcmp(arg, "--require-vga") == 0) {
            cli.requireVga = true;
        } else if (std::strcmp(arg, "--frames") == 0 && i + 1 < argc) {
            cli.smokeFrames = std::atoi(argv[++i]);
            if (cli.smokeFrames < 1) cli.smokeFrames = 1;
            if (cli.smokeFrames > 600) cli.smokeFrames = 600;
        } else if (std::strcmp(arg, "--screenshot") == 0 && i + 1 < argc) {
            cli.screenshotPath = argv[++i];
        }
    }
    return cli;
}

void PrintAppHelp() {
    std::puts(
        "RetroForge - CRT system monitoring dashboard\n"
        "\n"
        "Usage: RetroForge [options]\n"
        "  --help, -h           Show this help\n"
        "  --live               Start in real-time monitoring mode\n"
        "  --smoke              Hidden-window smoke test, then exit\n"
        "  --frames N           Frames to render in smoke mode (default 45)\n"
        "  --screenshot PATH    Save a PNG of the last smoke frame\n"
        "  --require-vga        Fail smoke mode if VGA.ttf did not load\n"
    );
}
