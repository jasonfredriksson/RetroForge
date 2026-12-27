#pragma once

#include <string>

// Pure formatting helpers shared by the dashboard and unit tests.
// These functions have no raylib or OS dependencies.

float ClampPercent(float value);

std::string FormatNetRate(float kbps);
std::string FormatUptime(unsigned long long seconds, bool includeSeconds);
std::string DiskLabelFromMount(const std::string& mountPoint, char letter);

// Truncate text so it fits maxWidth, appending "..." when needed.
// measure(text, fontSize) must return the pixel width of text.
std::string EllipsizeToWidth(const std::string& text, int fontSize, int maxWidth,
                             int (*measure)(const char*, int));
