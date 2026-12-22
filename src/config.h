// Settings and Wi-Fi details, stored in the board's own flash.
#pragma once
#include <Arduino.h>

#include <vector>

struct SavedNetwork {
  String ssid;
  String password;  // empty for an open network
  bool hidden;      // a scan cannot see it, so it is tried anyway
};

struct Config {
  String name = "Temperature";
  char unit = 'C';
  uint16_t logInterval = 300;  // seconds
  String tz = "UTC0";  // for the clock on the screen, in the form the C library uses
  String tzName;       // such as "Europe/London", empty until a browser has set it

  std::vector<SavedNetwork> networks;  // newest first
  // The last version whose changes have been read. Empty after an update from
  // 0.1.0-beta5 or earlier, which did not store it.
  String seenVersion = FIRMWARE_VERSION;
  String apPassword;  // made up on first start and shown on the screen
};

namespace config {
Config load();
bool save(const Config& c);
}  // namespace config
