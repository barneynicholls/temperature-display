// The last 24 hours, for the chart. Kept in memory and in the board's own flash, so
// that a power cut does not lose them. The full record is on the card.
#pragma once
#include "reading.h"

namespace history {
constexpr uint32_t kSpacing = 300;  // seconds
constexpr uint32_t kDay = 24 * 60 * 60;
using Buffer = core::Ring<core::Reading, 288>;

void add(float tempC, float humidity);
void loop();
// A point from before the last restart has an uptime that wrapped below zero, so
// compare ages (uptime now minus the point's) and not uptimes.
const Buffer& points();
}  // namespace history
