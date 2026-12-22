// Draws each view of the 128x64 SSD1306. Rows 0-15 are yellow and 16-63 blue on
// a two-colour module, so nothing crosses that line. display.cpp picks the view.
#pragma once
#include <U8g2lib.h>

namespace screens {

struct Status {
  const char* time;  // "" while unknown
  const char* date;
  bool cardOk;
  int bars;  // Wi-Fi signal from 1 to 3, or 0 when not joined
};

struct Reading {
  bool valid;
  int temperature;  // whole degrees in the chosen unit
  int humidity;
  bool hasRange;  // whether high and low are known
  int high;
  int low;
};

// One column per pixel. kNoValue leaves a break in the line.
constexpr int kChartLeft = 16;
constexpr int kChartColumns = 128 - kChartLeft;
constexpr int kNoValue = -1000;

struct Chart {
  int current;
  int high;
  int low;
  int columns[kChartColumns];
  const char* start;  // time at the left edge
  const char* middle;
};

void reading(U8G2& u, const Status& status, const Reading& r);
void chart(U8G2& u, const Chart& c);
void joined(U8G2& u, const char* address, const char* host);
// host is without ".local". The QR code opens the device's page.
void connection(U8G2& u, const char* address, const char* host, const char* network, int bars);
void setupJoin(U8G2& u, const char* network, const char* password);
void setupOpenPage(U8G2& u);
void setupChoose(U8G2& u);
// step is "1 of 2" while trying saved networks, or "" for one that was just picked.
void connecting(U8G2& u, const char* network, const char* step, int percent);
void noNetwork(U8G2& u, const char* setupNetwork, const char* password);
void failed(U8G2& u, const char* network, const char* advice1, const char* advice2);

void erasing(U8G2& u, int secondsLeft, int percent);
void updateCode(U8G2& u, const char* code);
void updating(U8G2& u, const char* version, int percent);
void updateFailed(U8G2& u, const char* version);

}  // namespace screens
