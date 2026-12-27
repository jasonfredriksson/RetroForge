#include "resources.h"
#include "dashboard.h"

#include <string>

std::string ResolveResourcePath(const char* relativePath) {
    if (!relativePath) return "";
    const char* appDir = GetApplicationDirectory();
    if (appDir && appDir[0]) {
        std::string fromApp = std::string(appDir) + relativePath;
        if (FileExists(fromApp.c_str())) return fromApp;
    }
    if (FileExists(relativePath)) return relativePath;
    return relativePath;
}

void LoadRetroFont() {
    hasCustomFont = false;
    retroFont = GetFontDefault();

    std::string path = ResolveResourcePath("resources/fonts/VGA.ttf");
    if (!FileExists(path.c_str())) {
        TraceLog(LOG_WARNING, "FONT: VGA.ttf not found, using default font");
        return;
    }

    // Load at 32px so 16px UI text is an integer scale of the 8x16 VGA face.
    Font loaded = LoadFontEx(path.c_str(), 32, nullptr, 0);
    if (loaded.texture.id == 0 || loaded.glyphCount <= 0) {
        TraceLog(LOG_WARNING, "FONT: failed to load %s, using default font", path.c_str());
        return;
    }

    retroFont = loaded;
    hasCustomFont = true;
    SetTextureFilter(retroFont.texture, TEXTURE_FILTER_POINT);
    TraceLog(LOG_INFO, "FONT: loaded %s", path.c_str());
}

void UnloadRetroFont() {
    if (hasCustomFont) {
        UnloadFont(retroFont);
        hasCustomFont = false;
    }
    retroFont = GetFontDefault();
}

Shader LoadCrtShader() {
    std::string path = ResolveResourcePath("resources/shaders/crt.fsh");
    Shader shader = LoadShader(0, path.c_str());
    if (shader.id == 0)
        TraceLog(LOG_WARNING, "SHADER: CRT shader failed to load from %s", path.c_str());
    return shader;
}
