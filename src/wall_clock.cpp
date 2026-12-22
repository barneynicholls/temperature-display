#include "wall_clock.h"

#include <stdlib.h>
#include <sys/time.h>
#include <time.h>

#include "clock.h"

namespace wall_clock {

uint32_t now() {
  uint32_t t = static_cast<uint32_t>(time(nullptr));
  return core::validEpoch(t) ? t : 0;
}

bool set(uint32_t epoch) {
  if (!core::validEpoch(epoch)) return false;
  struct timeval tv = {};
  tv.tv_sec = epoch;
  return settimeofday(&tv, nullptr) == 0;
}

void setTimeZone(const char* tz) {
  setenv("TZ", tz, 1);
  tzset();
}

}  // namespace wall_clock
