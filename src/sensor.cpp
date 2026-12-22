#include "sensor.h"

#include <DHT.h>

#include "board.h"
#include "platform.h"

namespace {
constexpr uint32_t kReadEvery = 5000;  // ms. The DHT11 needs at least 1 s between reads
constexpr uint32_t kStaleAfter = 30;   // s

DHT dht(board::kDht, DHT11);
sensor::Sample sample;
bool have = false;
uint32_t lastRead = 0;
}  // namespace

namespace sensor {

void begin() {
  dht.begin();
  lastRead = millis() - kReadEvery + 1500;  // the sensor needs a moment after power-on
}

bool loop() {
  if (millis() - lastRead < kReadEvery) return false;
  lastRead = millis();
  float humidity = dht.readHumidity();
  float tempC = dht.readTemperature();
  if (isnan(humidity) || isnan(tempC)) return false;
  sample.tempC = tempC;
  sample.humidity = humidity;
  sample.uptime = platform::uptime();
  have = true;
  return true;
}

const Sample* latest() {
  return have && platform::uptime() - sample.uptime <= kStaleAfter ? &sample : nullptr;
}

const Sample* last() { return have ? &sample : nullptr; }

}  // namespace sensor
