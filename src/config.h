// Settings and Wi-Fi details, stored in the board's own flash.
#pragma once
#include <Arduino.h>

struct Config {
  String name = "Temperature";
  char unit = 'C';
  uint16_t logInterval = 60;  // seconds
  String tz = "GMT0BST,M3.5.0/1,M10.5.0";  // used only for the clock on the screen

  String ssid;
  String password;
  String apPassword;  // made up on first start and shown on the screen
};

namespace config {
Config load();
bool save(const Config& c);
}  // namespace config
