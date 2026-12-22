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
const String& apName();
String ssid();
String address();  // on the local network, or "" when not joined
const char* host();

void submit(const String& ssid, const String& password);
void forget();
}  // namespace network
