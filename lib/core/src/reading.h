#pragma once
#include <stdint.h>

namespace core {

// Tenths are enough for a DHT11 and keep the stored history small.
struct Reading {
  uint32_t uptime;  // seconds since power-on
  int16_t tempC10;
  int16_t humidity10;
};

// Averages the sensor samples taken during one logging interval.
class Averager {
 public:
  void add(float tempC, float humidity);
  bool empty() const { return count_ == 0; }
  // Returns the average, stamped with uptime, and starts a new interval.
  Reading take(uint32_t uptime);

 private:
  float temp_ = 0;
  float humidity_ = 0;
  uint16_t count_ = 0;
};

// Fixed-size buffer that drops the oldest entry when it is full.
template <typename T, uint16_t N>
class Ring {
 public:
  void push(const T& item) {
    items_[(start_ + size_) % N] = item;
    if (size_ < N) {
      ++size_;
    } else {
      start_ = (start_ + 1) % N;
    }
  }
  // Adds before the oldest entry. False when there is no room.
  bool pushFront(const T& item) {
    if (size_ == N) return false;
    start_ = (start_ + N - 1) % N;
    items_[start_] = item;
    ++size_;
    return true;
  }
  void popFront() {
    if (size_ == 0) return;
    start_ = (start_ + 1) % N;
    --size_;
  }
  const T& operator[](uint16_t i) const { return items_[(start_ + i) % N]; }
  uint16_t size() const { return size_; }
  bool full() const { return size_ == N; }

 private:
  T items_[N];
  uint16_t start_ = 0;
  uint16_t size_ = 0;
};

struct Range {
  int16_t low;
  int16_t high;
};

// Lowest and highest temperature in the last maxAge seconds. False if there are none.
template <uint16_t N>
bool tempRange(const Ring<Reading, N>& readings, uint32_t now, uint32_t maxAge,
               Range& out) {
  bool found = false;
  for (uint16_t i = 0; i < readings.size(); ++i) {
    const Reading& r = readings[i];
    if (now - r.uptime > maxAge) continue;
    if (!found || r.tempC10 < out.low) out.low = r.tempC10;
    if (!found || r.tempC10 > out.high) out.high = r.tempC10;
    found = true;
  }
  return found;
}

// Tenths of a degree Celsius to whole degrees, which is all a DHT11 can measure.
int wholeDegrees(int16_t tempC10, bool fahrenheit);

}  // namespace core
