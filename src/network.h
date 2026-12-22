// Joins the strongest saved Wi-Fi network, and runs the setup access point when
// none can be reached.
#pragma once
#include <Arduino.h>

#include "config.h"
#include "wifi_flow.h"

namespace network {
void begin(Config& c);
void loop();

core::WifiState state();
const char* stateName();
// The last network in range that could not be joined. "" if none, and once it works
// or another is picked.
const String& failedSsid();
const char* error();  // why it failed, or ""
bool portalOpen();
bool joiningNew();       // trying a network that was just picked
bool joiningSaved(uint8_t& number, uint8_t& count);  // trying saved network 1 of 2, and so on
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

const SavedNetwork* findSaved(const String& ssid);
void submit(const SavedNetwork& network);  // stored only if it works
void forget(const String& ssid);
void forgetAll();
void nameChanged();  // applies the new .local address
}  // namespace network
