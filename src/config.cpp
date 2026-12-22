#include "config.h"

#include <ArduinoJson.h>

#include "platform.h"
#include "settings.h"

namespace {
constexpr const char* kPath = "/config.json";
constexpr const char* kTempPath = "/config.tmp";

String newApPassword() {
  char digits[9];
  snprintf(digits, sizeof(digits), "%08lu",
           static_cast<unsigned long>(platform::randomNumber() % 100000000UL));
  return digits;
}
}  // namespace

namespace config {

Config load() {
  Config c;
  File f = LittleFS.open(kPath, "r");
  if (f) {
    JsonDocument doc;
    if (deserializeJson(doc, f) == DeserializationError::Ok) {
      const char* name = doc["name"] | "";
      if (core::validDeviceName(name)) c.name = name;
      if (strcmp(doc["unit"] | "", "F") == 0) c.unit = 'F';
      long interval = doc["log_interval_s"] | 0L;
      if (core::validLogInterval(interval)) c.logInterval = interval;
      const char* tz = doc["tz"] | "";
      if (core::validTimeZone(tz)) c.tz = tz;
      c.tzName = doc["tz_name"] | "";
      for (JsonObjectConst n : doc["networks"].as<JsonArrayConst>()) {
        c.networks.push_back({n["ssid"] | "", n["password"] | "", n["hidden"] | false});
      }
      // Versions up to 0.1.0-beta2 stored one network, without saying if it was hidden.
      const char* ssid = doc["ssid"] | "";
      if (ssid[0]) c.networks.push_back({ssid, doc["password"] | "", true});
      c.seenVersion = doc["seen_version"] | "";
      c.apPassword = doc["ap_password"] | "";
    }
    f.close();
  }
  if (c.apPassword.length() < 8) {
    c.apPassword = newApPassword();
    save(c);
  }
  return c;
}

bool save(const Config& c) {
  JsonDocument doc;
  doc["name"] = c.name;
  doc["unit"] = String(c.unit);
  doc["log_interval_s"] = c.logInterval;
  doc["tz"] = c.tz;
  doc["tz_name"] = c.tzName;
  JsonArray networks = doc["networks"].to<JsonArray>();
  for (const SavedNetwork& network : c.networks) {
    JsonObject n = networks.add<JsonObject>();
    n["ssid"] = network.ssid;
    n["password"] = network.password;
    n["hidden"] = network.hidden;
  }
  doc["seen_version"] = c.seenVersion;
  doc["ap_password"] = c.apPassword;

  // Write to the side first, so losing power midway keeps the old settings.
  File f = LittleFS.open(kTempPath, "w");
  if (!f) return false;
  size_t written = serializeJson(doc, f);
  f.close();
  return written > 0 && written == measureJson(doc) && LittleFS.rename(kTempPath, kPath);
}

}  // namespace config
