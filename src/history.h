// The last 24 hours in memory, for the chart. The full record is on the card.
#pragma once
#include "reading.h"

namespace history {
constexpr uint32_t kSpacing = 300;  // seconds
using Buffer = core::Ring<core::Reading, 288>;

void add(float tempC, float humidity);
const Buffer& points();
}  // namespace history
