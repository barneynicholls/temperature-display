// Joins the saved Wi-Fi network, and runs the setup access point when there is
// none or it cannot be reached.
#pragma once
#include <Arduino.h>

#include "config.h"
#include "wifi_flow.h"

namespace network {
void begin(Config& c);
void loop();

core::WifiState state();
const char* stateName();
const char* error();  // why the last attempt failed, or ""
bool portalOpen();
bool joiningNew();       // trying a network that was just entered
bool justSetUp();        // for a minute after that worked
uint32_t inState();      // ms since the state last changed
uint8_t phonesJoined();  // devices on the access point
void setupPageOpened();
bool setupPageSeen();    // since a phone last joined
int signalBars();        // 0 to 3
const String& apName();
String ssid();
String address();  // on the local network, or "" when not joined
const char* host();

void submit(const String& ssid, const String& password);
void forget();
}  // namespace network
