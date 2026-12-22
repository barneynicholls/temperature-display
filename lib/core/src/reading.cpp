#include "reading.h"

#include <math.h>

namespace core {

void Averager::add(float tempC, float humidity) {
  temp_ += tempC;
  humidity_ += humidity;
  ++count_;
}

Reading Averager::take(uint32_t uptime) {
  Reading r;
  r.uptime = uptime;
  r.tempC10 = count_ ? static_cast<int16_t>(lroundf(temp_ * 10 / count_)) : 0;
  r.humidity10 = count_ ? static_cast<int16_t>(lroundf(humidity_ * 10 / count_)) : 0;
  *this = Averager();
  return r;
}

int wholeDegrees(int16_t tempC10, bool fahrenheit) {
  float degrees = tempC10 / 10.0f;
  return static_cast<int>(lroundf(fahrenheit ? degrees * 9 / 5 + 32 : degrees));
}

}  // namespace core
