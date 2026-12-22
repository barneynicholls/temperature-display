// Chooses what the small screen shows. The drawing is in screens.cpp.
#pragma once
#include "config.h"

namespace display {
void begin();
void loop(const Config& c);
// Drawn at once, because an update holds up the loop.
void showUpdating(const char* version, int percent);
}  // namespace display
