#include "display.h"

#include <U8g2lib.h>
#include <Wire.h>
#include <time.h>

#include "board.h"
#include "history.h"
#include "network.h"
#include "platform.h"
#include "screens.h"
#include "sensor.h"
#include "storage.h"
#include "wall_clock.h"
#include "wifi_flow.h"

using core::WifiState;

namespace {
constexpr uint32_t kRedrawEvery = 500;  // ms
constexpr uint32_t kFailedFor = 10000;  // ms
constexpr uint32_t kDay = 24 * 60 * 60;
constexpr uint32_t kChartNeeds = 2 * 60 * 60;  // s of history before the chart is shown

U8G2_SSD1306_128X64_NONAME_F_HW_I2C u(U8G2_R0, U8X8_PIN_NONE, board::kI2cScl, board::kI2cSda);
bool found = false;
uint32_t lastDraw = 0;
uint32_t everydaySince = 0;
bool everyday = false;

bool answers(uint8_t address) {
  Wire.beginTransmission(address);
  return Wire.endTransmission() == 0;
}

void formatTime(char* out, size_t size, const char* format, time_t when) {
  struct tm local;
  localtime_r(&when, &local);
  strftime(out, size, format, &local);
}

uint32_t dayAgo() {
  uint32_t uptime = platform::uptime();
  return uptime > kDay ? uptime - kDay : 0;
}

void showReading(bool fahrenheit) {
  char clock[8] = "";
  char date[10] = "";
  if (time_t now = wall_clock::now()) {
    formatTime(clock, sizeof(clock), "%H:%M", now);
    formatTime(date, sizeof(date), "%d %b", now);
  }
  screens::Status status = {clock, date[0] == '0' ? date + 1 : date, !storage::error()[0],
                            network::signalBars()};
  screens::Reading r = {};
  if (const sensor::Sample* s = sensor::latest()) {
    r.valid = true;
    r.temperature = core::wholeDegrees(lroundf(s->tempC * 10), fahrenheit);
    r.humidity = lroundf(s->humidity);
    core::Range range;
    r.hasRange = core::tempRange(history::points(), dayAgo(), range);
    if (r.hasRange) {
      r.high = core::wholeDegrees(range.high, fahrenheit);
      r.low = core::wholeDegrees(range.low, fahrenheit);
    }
  }
  screens::reading(u, status, r);
}

void showChart(bool fahrenheit) {
  static screens::Chart chart;  // too big for the D1 mini's stack
  const history::Buffer& points = history::points();
  uint32_t uptime = platform::uptime();
  for (int& column : chart.columns) column = screens::kNoValue;

  bool first = true;
  int previous = -1;
  for (uint16_t i = 0; i < points.size(); ++i) {
    uint32_t age = uptime - points[i].uptime;
    if (age > kDay) continue;
    int x = (kDay - age) * (screens::kChartColumns - 1) / kDay;
    int value = core::wholeDegrees(points[i].tempC10, fahrenheit);
    if (first || value > chart.high) chart.high = value;
    if (first || value < chart.low) chart.low = value;
    first = false;
    // Points are about three to a column. Fill a column that falls between two.
    if (previous >= 0 && x - previous == 2) chart.columns[x - 1] = value;
    chart.columns[x] = value;
    previous = x;
  }

  const sensor::Sample* s = sensor::latest();
  chart.current = core::wholeDegrees(lroundf(s->tempC * 10), fahrenheit);
  char start[8] = "-24h";
  char middle[8] = "-12h";
  if (time_t now = wall_clock::now()) {
    formatTime(start, sizeof(start), "%H:%M", now - kDay);
    formatTime(middle, sizeof(middle), "%H:%M", now - kDay / 2);
  }
  chart.start = start;
  chart.middle = middle;
  screens::chart(u, chart);
}

void showSetupStep(const Config& c) {
  if (network::phonesJoined() == 0) {
    screens::setupJoin(u, network::apName().c_str(), c.apPassword.c_str());
  } else if (!network::setupPageSeen()) {
    screens::setupOpenPage(u);
  } else {
    screens::setupChoose(u);
  }
}

// Reading for 20 s, then the chart and the connection for 5 s each. A problem
// keeps the reading up, because that is where it is shown.
void showEveryday(const Config& c) {
  bool fahrenheit = c.unit == 'F';
  uint32_t turn = (millis() - everydaySince) % 30000;
  bool joined = network::state() == WifiState::Connected && WiFi.status() == WL_CONNECTED;

  if (!joined && network::portalOpen() && turn >= 25000) {
    // Out of reach of the saved network, for example after a new router.
    showSetupStep(c);
  } else if (!joined || !sensor::latest() || storage::error()[0] || turn < 20000) {
    showReading(fahrenheit);
  } else if (turn < 25000) {
    const history::Buffer& points = history::points();
    bool enough = points.size() > 0 && platform::uptime() - points[0].uptime >= kChartNeeds;
    enough ? showChart(fahrenheit) : showReading(fahrenheit);
  } else {
    screens::connection(u, network::address().c_str(), network::ssid().c_str(), "Saving");
  }
}

void showFailure() {
  bool missing = strcmp(network::error(), "not_found") == 0;
  screens::failed(u, network::ssid().c_str(), missing ? "Network not found." : "Check the password",
                  missing ? "Is it 2.4 GHz?" : "and try again");
}

}  // namespace

namespace display {

void begin() {
  Wire.begin(board::kI2cSda, board::kI2cScl);
  uint8_t address = answers(0x3C) ? 0x3C : 0x3D;
  found = address == 0x3C || answers(address);
  if (!found) {
    Serial.println("No display found at 0x3C or 0x3D");
    return;
  }
  u.setI2CAddress(address * 2);
  u.begin();
}

void loop(const Config& c) {
  if (!found || millis() - lastDraw < kRedrawEvery) return;
  lastDraw = millis();
  u.clearBuffer();

  WifiState state = network::state();
  bool wasEveryday = everyday;
  everyday = false;
  if (network::joiningNew()) {
    uint32_t percent = network::inState() * 100 / core::WifiFlow::kConnectTimeout;
    screens::connecting(u, network::ssid().c_str(), percent > 100 ? 100 : percent);
  } else if (network::justSetUp()) {
    screens::connected(u, network::address().c_str());
  } else if (state == WifiState::Failed && network::inState() < kFailedFor) {
    showFailure();
  } else if (state == WifiState::Setup || state == WifiState::Failed ||
             network::phonesJoined() > 0) {
    showSetupStep(c);
  } else {
    everyday = true;
    if (!wasEveryday) everydaySince = millis();
    showEveryday(c);
  }
  u.sendBuffer();
}

}  // namespace display
