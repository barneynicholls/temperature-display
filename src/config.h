// Settings and Wi-Fi details, stored in the board's own flash.
#pragma once
#include <Arduino.h>

struct Config {
  String name = "Temperature";
  char unit = 'C';
  uint16_t logInterval = 300;  // seconds
  String tz = "UTC0";  // for the clock on the screen, in the form the C library uses
  String tzName;       // such as "Europe/London", empty until a browser has set it

  String ssid;
  String password;
  String apPassword;  // made up on first start and shown on the screen
};

namespace config {
Config load();
bool save(const Config& c);
}  // namespace config
