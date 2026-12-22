#include "display.h"

#include <U8g2lib.h>
#include <Wire.h>
#include <time.h>

#include "board.h"
#include "network.h"
#include "sensor.h"
#include "storage.h"
#include "wall_clock.h"

using core::WifiState;

namespace {
constexpr uint32_t kRedrawEvery = 1000;  // ms

U8G2_SSD1306_128X64_NONAME_F_HW_I2C screen(U8G2_R0, U8X8_PIN_NONE, board::kI2cScl,
                                           board::kI2cSda);
bool found = false;
uint32_t lastDraw = 0;

bool answers(uint8_t address) {
  Wire.beginTransmission(address);
  return Wire.endTransmission() == 0;
}

void centred(int y, const char* text) {
  int x = (128 - static_cast<int>(screen.getStrWidth(text))) / 2;
  screen.drawStr(x < 0 ? 0 : x, y, text);
}

void drawSetup(const Config& c) {
  screen.setFont(u8g2_font_6x10_tf);
  centred(10, "Wi-Fi setup: join");
  centred(26, network::apName().c_str());
  centred(40, "Password");
  screen.setFont(u8g2_font_9x15_tf);
  centred(58, c.apPassword.c_str());
}

void drawConnecting() {
  screen.setFont(u8g2_font_6x10_tf);
  centred(26, "Connecting to");
  centred(42, network::ssid().c_str());
}

void drawReading(const Config& c) {
  const sensor::Sample* s = sensor::latest();
  if (s) {
    float shown = c.unit == 'F' ? s->tempC * 9 / 5 + 32 : s->tempC;
    char text[16];
    snprintf(text, sizeof(text), "%.1f", shown);
    screen.setFont(u8g2_font_logisoso28_tn);
    screen.drawStr(0, 32, text);
    int x = screen.getStrWidth(text) + 4;
    screen.setFont(u8g2_font_9x15_tf);
    snprintf(text, sizeof(text), "\xb0%c", c.unit);
    screen.drawStr(x, 14, text);
    screen.setFont(u8g2_font_6x10_tf);
    snprintf(text, sizeof(text), "%.0f%% RH", s->humidity);
    screen.drawStr(0, 48, text);
  } else {
    screen.setFont(u8g2_font_9x15_tf);
    centred(24, "No sensor");
    screen.setFont(u8g2_font_6x10_tf);
    centred(40, "Check the DHT11");
  }

  screen.setFont(u8g2_font_6x10_tf);
  char footer[24] = "--:--";
  if (time_t now = wall_clock::now()) {
    struct tm local;
    localtime_r(&now, &local);
    strftime(footer, sizeof(footer), "%H:%M", &local);
  }
  screen.drawStr(0, 62, footer);
  const char* status = storage::error()[0] ? "No SD" : "SD ok";
  screen.drawStr(44, 62, status);
  status = network::state() == WifiState::Connected ? "Wi-Fi" : "No Wi-Fi";
  screen.drawStr(128 - screen.getStrWidth(status), 62, status);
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
  screen.setI2CAddress(address * 2);
  screen.begin();
}

void loop(const Config& c) {
  if (!found || millis() - lastDraw < kRedrawEvery) return;
  lastDraw = millis();
  screen.clearBuffer();
  WifiState state = network::state();
  if (state == WifiState::Setup || state == WifiState::Failed) {
    drawSetup(c);
  } else if (state == WifiState::Connecting && network::portalOpen()) {
    drawConnecting();
  } else if (state == WifiState::Offline && (millis() / 5000) % 3 == 2) {
    drawSetup(c);  // out of reach of the saved network: readings, with a reminder
  } else {
    drawReading(c);
  }
  screen.sendBuffer();
}

}  // namespace display
