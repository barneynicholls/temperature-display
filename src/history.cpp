#include "history.h"

#include "platform.h"

namespace {
history::Buffer buffer;
core::Averager average;
uint32_t lastPoint = 0;
}  // namespace

namespace history {

void add(float tempC, float humidity) {
  average.add(tempC, humidity);
  uint32_t now = platform::uptime();
  // The first point goes in at once, so the chart is not empty for five minutes.
  if (buffer.size() > 0 && now - lastPoint < kSpacing) return;
  buffer.push(average.take(now));
  lastPoint = now;
}

const Buffer& points() { return buffer; }

}  // namespace history
