#include "platform.h"

#if defined(ESP32)
#include <esp_timer.h>
#endif

namespace platform {
namespace {
constexpr const char* kNtp1 = "pool.ntp.org";
constexpr const char* kNtp2 = "time.google.com";
}  // namespace

#if defined(ESP8266)

uint32_t uptime() { return micros64() / 1000000ULL; }
uint32_t randomNumber() { return ESP.random(); }
uint32_t chipId() { return ESP.getChipId(); }
bool mountFlash() { return LittleFS.begin(); }  // formats itself on first use
void startNtp(const char* tz) { configTime(tz, kNtp1, kNtp2); }
void setHostName(const char* host) { WiFi.hostname(host); }
bool secureNetwork(int i) { return WiFi.encryptionType(i) != ENC_TYPE_NONE; }

#else

uint32_t uptime() { return esp_timer_get_time() / 1000000LL; }
uint32_t randomNumber() { return esp_random(); }
uint32_t chipId() { return static_cast<uint32_t>(ESP.getEfuseMac() >> 24); }
bool mountFlash() { return LittleFS.begin(true); }  // true: format on first use
void startNtp(const char* tz) { configTzTime(tz, kNtp1, kNtp2); }
void setHostName(const char* host) { WiFi.setHostname(host); }
bool secureNetwork(int i) { return WiFi.encryptionType(i) != WIFI_AUTH_OPEN; }

#endif

}  // namespace platform
