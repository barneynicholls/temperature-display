#pragma once
#include <stdint.h>

namespace sensor {
struct Sample {
  float tempC;
  float humidity;
  uint32_t uptime;
};

void begin();
// Reads the DHT11 when one is due. True when there is a new sample.
bool loop();
// The latest sample, or nullptr if the sensor has not answered recently.
const Sample* latest();
}  // namespace sensor
