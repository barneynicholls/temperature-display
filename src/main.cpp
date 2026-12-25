#include <Arduino.h>

#include "board.h"
#include "button.h"
#include "config.h"
#include "display.h"
#include "history.h"
#include "network.h"
#include "platform.h"
#include "reading.h"
#include "sensor.h"
#include "storage.h"
#include "updater.h"
#include "wall_clock.h"
#include "web.h"

namespace {

Config cfg;
core::Averager logAverage;
uint32_t lastLog = 0;

void handleReadings() {
  if (sensor::loop()) {
    const sensor::Sample* s = sensor::latest();
    logAverage.add(s->tempC, s->humidity);
    history::add(s->tempC, s->humidity);
  }
  uint32_t now = platform::uptime();
  if (now - lastLog >= cfg.logInterval) {
    lastLog = now;
    if (!logAverage.empty()) storage::log(logAverage.take(now));
  }
}

core::TapDetector tap;

void IRAM_ATTR onButtonChange() { tap.edge(digitalRead(board::kButton) == LOW, millis()); }

// A short press shows the next screen. A long hold erases all the saved networks.
void handleButton() {
  static core::HoldTimer hold;
  if (tap.take()) {
    Serial.println("Button pressed");
    display::next();
  }
  if (hold.update(digitalRead(board::kButton) == LOW, millis())) {
    Serial.println("Button held, erasing the saved networks");
    network::forgetAll();
  }
  display::setHolding(hold.holding());
}

}  // namespace

void setup() {
  Serial.begin(115200);
  Serial.printf("\nTemperature display %s on %s\n", FIRMWARE_VERSION, board::kName);
  if (!platform::mountFlash()) Serial.println("Could not open the settings storage");
  cfg = config::load();
  wall_clock::setTimeZone(cfg.tz.c_str());
  pinMode(board::kButton, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(board::kButton), onButtonChange, CHANGE);
  display::begin();
  sensor::begin();
  storage::begin();
  network::begin(cfg);
  web::begin(cfg);
}

void loop() {
  network::loop();
  web::loop();
  handleReadings();
  storage::loop();
  history::loop();
  handleButton();
  updater::loop();
  display::loop(cfg);
  delay(2);  // lets the radio run and the chip idle
}
