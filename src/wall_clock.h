#pragma once
#include <stdint.h>

namespace wall_clock {
// Unix time, or 0 while it is unknown. It comes from the internet, or from the
// browser of whoever opens the setup page.
uint32_t now();
bool set(uint32_t epoch);
void setTimeZone(const char* tz);
}  // namespace wall_clock
