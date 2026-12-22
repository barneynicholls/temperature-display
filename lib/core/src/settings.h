#pragma once
#include <stddef.h>
#include <stdint.h>

namespace core {

constexpr uint16_t kMinLogInterval = 10;
constexpr uint16_t kMaxLogInterval = 3600;

// SSIDs are at most 32 bytes. WPA passphrases are 8 to 63, or 64 as a raw key.
bool validSsid(const char* ssid);
bool validWifiPassword(const char* password);  // empty means an open network
bool validDeviceName(const char* name);        // 1 to 32 characters, in UTF-8
bool validTimeZone(const char* tz);            // POSIX form, such as GMT0BST,M3.5.0/1,M10.5.0
bool validLogInterval(long seconds);

// Turns "Living Room" into "living-room" for the network address. web/api.js shows
// the same address while a name is typed, so keep the two alike.
void hostName(char* out, size_t size, const char* deviceName);

}  // namespace core
