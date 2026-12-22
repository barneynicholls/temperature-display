#include "display.h"

#include <U8g2lib.h>
#include <Wire.h>
#include <time.h>

#include "board.h"
#include "button.h"
#include "history.h"
#include "network.h"
#include "platform.h"
#include "screens.h"
#include "sensor.h"
#include "storage.h"
#include "updater.h"
#include "wall_clock.h"
#include "wifi_flow.h"

using core::WifiState;

namespace {
constexpr uint32_t kRedrawEvery = 500;  // ms
constexpr uint32_t kCountdownRedraw = 200;  // ms
constexpr uint32_t kStayFor = 30000;  // ms on a screen picked with the button
constexpr uint32_t kFailedFor = 10000;  // ms
constexpr uint32_t kDay = 24 * 60 * 60;
constexpr uint32_t kChartNeeds = 2 * 60 * 60;  // s of history before the chart is shown

U8G2_SSD1306_128X64_NONAME_F_HW_I2C u(U8G2_R0, U8X8_PIN_NONE, board::kI2cScl, board::kI2cSda);
bool found = false;
uint32_t lastDraw = 0;
uint32_t everydaySince = 0;
bool everyday = false;

enum class Page { Reading, Chart, Connection };  // Connection is the setup steps until joined
Page page = Page::Reading;  // the everyday screen being shown
bool picked = false;        // with the button, so stay on it for a while
uint32_t pickedAt = 0;
bool skipJoined = false;    // the button was pressed on the screen shown after joining
uint32_t holding = 0;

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

void showConnection() {
  screens::connection(u, network::address().c_str(), network::host(), network::ssid().c_str(),
                      network::signalBars());
}

bool joined() {
  return network::state() == WifiState::Connected && WiFi.status() == WL_CONNECTED;
}

bool chartReady() {
  const history::Buffer& points = history::points();
  return sensor::latest() && points.size() > 0 &&
         platform::uptime() - points[0].uptime >= kChartNeeds;
}

bool available(Page p) {
  if (p == Page::Chart) return chartReady();
  if (p == Page::Connection) return joined() || network::portalOpen();
  return true;
}

// Someone is setting up the Wi-Fi, or there is none to join.
bool settingUp() {
  WifiState state = network::state();
  return state == WifiState::Setup || state == WifiState::Failed ||
         (state != WifiState::Connected && network::phonesJoined() > 0);
}

// Reading for 20 s and the chart for 5 s. A problem keeps the reading up, because that
// is where it is shown. The connection, with its QR code, waits for the button.
Page scheduledPage() {
  if (settingUp()) return Page::Connection;
  uint32_t elapsed = millis() - everydaySince;
  if (!joined()) {
    bool offerSetup = network::portalOpen() && elapsed % 30000 >= 20000;
    return offerSetup ? Page::Connection : Page::Reading;
  }
  if (!sensor::latest() || storage::error()[0] || elapsed % 25000 < 20000) {
    return Page::Reading;
  }
  return chartReady() ? Page::Chart : Page::Reading;
}

void showEveryday(const Config& c) {
  if (picked && (millis() - pickedAt >= kStayFor || !available(page))) {
    picked = false;
    everydaySince = millis();
  }
  if (!picked) page = scheduledPage();

  bool fahrenheit = c.unit == 'F';
  if (page == Page::Reading) {
    showReading(fahrenheit);
  } else if (page == Page::Chart) {
    showChart(fahrenheit);
  } else if (joined()) {
    showConnection();
  } else if (settingUp()) {
    showSetupStep(c);
  } else {
    screens::noNetwork(u, network::apName().c_str(), c.apPassword.c_str());
  }
}

void showCountdown() {
  uint32_t left = core::HoldTimer::kHold - holding;
  screens::erasing(u, (left + 999) / 1000, holding * 100 / core::HoldTimer::kHold);
}

void showConnecting(const char* step) {
  uint32_t percent = network::inState() * 100 / core::WifiFlow::kConnectTimeout;
  screens::connecting(u, network::ssid().c_str(), step, percent > 100 ? 100 : percent);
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
  if (!found || millis() - lastDraw < (holding ? kCountdownRedraw : kRedrawEvery)) return;
  lastDraw = millis();
  u.clearBuffer();

  WifiState state = network::state();
  bool wasEveryday = everyday;
  everyday = false;
  if (!network::justSetUp()) skipJoined = false;
  uint8_t number, count;
  if (holding) {
    showCountdown();
  } else if (updater::code().active(millis())) {
    screens::updateCode(u, updater::code().text());
  } else if (updater::failedRecently()) {
    screens::updateFailed(u, FIRMWARE_VERSION);
  } else if (network::joiningNew()) {
    showConnecting("");
  } else if (network::joiningSaved(number, count) && !network::portalOpen()) {
    char step[12];
    snprintf(step, sizeof(step), "%u of %u", number, count);
    showConnecting(step);
  } else if (network::justSetUp() && !skipJoined) {
    screens::joined(u, network::address().c_str(), network::host());
  } else if (state == WifiState::Failed && network::inState() < kFailedFor) {
    showFailure();
  } else {
    everyday = true;
    if (!wasEveryday && !picked) everydaySince = millis();
    showEveryday(c);
  }
  u.sendBuffer();
}

void next() {
  if (network::justSetUp() && !skipJoined) {
    skipJoined = true;
    page = Page::Reading;
  } else if (everyday) {
    do {
      page = static_cast<Page>((static_cast<int>(page) + 1) % 3);
    } while (!available(page));
  } else {
    return;  // the other screens follow what is happening
  }
  picked = true;
  pickedAt = millis();
  lastDraw = millis() - kRedrawEvery;  // draw it now
}

void setHolding(uint32_t ms) {
  // Clear the countdown as soon as the button is let go.
  if (holding && !ms) lastDraw = millis() - kRedrawEvery;
  holding = ms;
}

void showUpdating(const char* version, int percent) {
  if (!found) return;
  u.clearBuffer();
  screens::updating(u, version, percent);
  u.sendBuffer();
}

}  // namespace display
