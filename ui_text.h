#pragma once

#include "raylib.h"

// Draw and measure UI text with the loaded retro font when available,
// otherwise raylib's default font.
void DrawUiText(const char* text, int x, int y, int fontSize, Color color);
int MeasureUiText(const char* text, int fontSize);
