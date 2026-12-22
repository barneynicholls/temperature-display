// Everything drawn on the 128x64 SSD1306. The look lives only in display.cpp.
#pragma once
#include "config.h"

namespace display {
void begin();
void loop(const Config& c);
}  // namespace display
