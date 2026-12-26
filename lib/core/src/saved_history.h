#pragma once
#include <stdint.h>

#include "clock.h"
#include "reading.h"

namespace core {

// A chart point as it is kept in flash. Uptime starts again after a power cut, so it
// carries the real time instead.
struct SavedPoint {
  uint32_t epoch;
  int16_t tempC10;
  int16_t humidity10;
};
static_assert(sizeof(SavedPoint) == 8, "stored as it is in memory");

inline SavedPoint savePoint(const Reading& r, uint32_t nowUptime, uint32_t nowEpoch) {
  return {epochAt(r.uptime, nowUptime, nowEpoch), r.tempC10, r.humidity10};
}

// Puts a point from before the restart in front of the others. Call with the newest
// first. False if there is no room, or it is too old or not older than the others.
template <uint16_t N>
bool restorePoint(Ring<Reading, N>& points, const SavedPoint& p, uint32_t nowUptime,
                  uint32_t nowEpoch, uint32_t maxAge) {
  if (p.epoch > nowEpoch) return false;
  uint32_t age = nowEpoch - p.epoch;
  if (age > maxAge) return false;
  if (points.size() > 0 && age <= nowUptime - points[0].uptime) return false;
  // From before power-on, so this wraps below zero. Ages still come out right.
  return points.pushFront({nowUptime - age, p.tempC10, p.humidity10});
}

}  // namespace core
