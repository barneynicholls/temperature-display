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

}  // namespace core
