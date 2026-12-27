#pragma once

struct AppCli {
    bool help = false;
    bool smoke = false;
    bool live = false;
    bool requireVga = false;
    int smokeFrames = 45;
    const char* screenshotPath = nullptr;
};

AppCli ParseAppCli(int argc, char** argv);
void PrintAppHelp();
