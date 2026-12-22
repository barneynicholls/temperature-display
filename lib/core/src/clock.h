#pragma once
#include <stdint.h>

namespace core {

// Any earlier time means the clock has not been set yet (2024-01-01).
constexpr uint32_t kEarliestValidEpoch = 1704067200;

inline bool validEpoch(uint32_t epoch) { return epoch >= kEarliestValidEpoch; }

// The boards have no battery-backed clock, so readings carry uptime. Once the
// real time is known, this dates readings taken before it was.
inline uint32_t epochAt(uint32_t uptime, uint32_t nowUptime, uint32_t nowEpoch) {
  return nowEpoch - (nowUptime - uptime);
}

}  // namespace core
