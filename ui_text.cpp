#include "ui_text.h"
#include "dashboard.h"

void DrawUiText(const char* text, int x, int y, int fontSize, Color color) {
    if (!text) return;
    if (hasCustomFont) {
        DrawTextEx(retroFont, text, {(float)x, (float)y}, (float)fontSize, 0.f, color);
    } else {
        DrawText(text, x, y, fontSize, color);
    }
}

int MeasureUiText(const char* text, int fontSize) {
    if (!text) return 0;
    if (hasCustomFont) {
        Vector2 size = MeasureTextEx(retroFont, text, (float)fontSize, 0.f);
        return (int)(size.x + 0.5f);
    }
    return MeasureText(text, fontSize);
}
