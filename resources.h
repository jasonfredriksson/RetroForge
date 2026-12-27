#pragma once

#include "raylib.h"
#include <string>

// Resolve a resources/... path against the executable directory, then cwd.
std::string ResolveResourcePath(const char* relativePath);

// Load VGA.ttf when present. On failure, keep the default font.
void LoadRetroFont();
void UnloadRetroFont();

// Load the CRT fragment shader from the application directory or cwd.
Shader LoadCrtShader();
