#include "web.h"

#include <ArduinoJson.h>

#include "board.h"
#include "clock.h"
#include "history.h"
#include "network.h"
#include "platform.h"
#include "sensor.h"
#include "settings.h"
#include "storage.h"
#include "wall_clock.h"
#include "web_assets.h"

using core::WifiState;

namespace {

HttpServer server(80);
Config* cfg = nullptr;

void sendJson(int code, const JsonDocument& doc) {
  String body;
  serializeJson(doc, body);
  server.sendHeader("Cache-Control", "no-store");
  server.send(code, "application/json", body);
}

void sendError(int code, const char* error) {
  JsonDocument doc;
  doc["error"] = error;
  sendJson(code, doc);
}

void sendOk() {
  JsonDocument doc;
  doc["ok"] = true;
  sendJson(200, doc);
}

// Reads a JSON request body. Requiring the JSON content type stops other web
// sites from posting here through a visitor's browser.
bool readBody(JsonDocument& doc) {
  if (!server.header("Content-Type").startsWith("application/json")) {
    sendError(415, "json_required");
    return false;
  }
  String body = server.arg("plain");
  if (body.length() > 1024 || deserializeJson(doc, body) != DeserializationError::Ok ||
      !doc.is<JsonObject>()) {
    sendError(400, "bad_json");
    return false;
  }
  return true;
}

void getStatus() {
  JsonDocument doc;
  doc["device"] = network::apName();
  doc["version"] = FIRMWARE_VERSION;
  doc["board"] = board::kName;
  doc["host"] = String(network::host()) + ".local";
  doc["uptime_s"] = platform::uptime();

  if (const sensor::Sample* s = sensor::latest()) {
    JsonObject reading = doc["reading"].to<JsonObject>();
    reading["temperature_c"] = s->tempC;
    reading["humidity"] = s->humidity;
    reading["age_s"] = platform::uptime() - s->uptime;
  } else {
    doc["reading"] = nullptr;
  }
  if (const sensor::Sample* s = sensor::last()) {
    doc["last_reading_age_s"] = platform::uptime() - s->uptime;
  }

  JsonObject wifi = doc["wifi"].to<JsonObject>();
  wifi["state"] = network::stateName();
  wifi["ssid"] = network::ssid();
  wifi["ip"] = network::address();
  if (network::state() == WifiState::Connected) wifi["rssi"] = WiFi.RSSI();
  wifi["error"] = network::error();

  JsonObject time = doc["time"].to<JsonObject>();
  uint32_t now = wall_clock::now();
  time["synced"] = now != 0;
  time["epoch"] = now;

  JsonObject sd = doc["sd"].to<JsonObject>();
  sd["present"] = storage::present();
  sd["error"] = storage::error();

  JsonObject settings = doc["settings"].to<JsonObject>();
  settings["name"] = cfg->name;
  settings["unit"] = String(cfg->unit);
  settings["log_interval_s"] = cfg->logInterval;
  settings["tz"] = cfg->tz;
  settings["tz_name"] = cfg->tzName;
  sendJson(200, doc);
}

bool onAccessPoint() {
  return network::portalOpen() && server.client().localIP() == WiFi.softAPIP();
}

// The first call starts a scan. Call again until scanning is false.
void getNetworks() {
  // Counted here and not when the page is sent, because phones fetch the page by
  // themselves to test the network. Only an open page runs the script that asks this.
  if (onAccessPoint()) network::setupPageOpened();
  JsonDocument doc;
  JsonArray list = doc["networks"].to<JsonArray>();
  int found = WiFi.scanComplete();
  // Scanning would break off an attempt to join.
  bool busy = network::state() == WifiState::Connecting;
  if (found == WIFI_SCAN_FAILED && !busy) WiFi.scanNetworks(true);
  doc["scanning"] = found < 0 && !busy;
  for (int i = 0; i < found && list.size() < 20; ++i) {
    String ssid = WiFi.SSID(i);
    if (ssid.isEmpty()) continue;
    // One entry per name, with the strongest signal.
    JsonObject entry;
    for (JsonObject other : list) {
      if (other["ssid"] == ssid) entry = other;
    }
    if (entry.isNull()) {
      entry = list.add<JsonObject>();
    } else if (entry["rssi"].as<int>() >= WiFi.RSSI(i)) {
      continue;
    }
    entry["ssid"] = ssid;
    entry["rssi"] = WiFi.RSSI(i);
    entry["secure"] = platform::secureNetwork(i);
  }
  if (found >= 0) WiFi.scanDelete();
  sendJson(200, doc);
}

void postWifi() {
  JsonDocument doc;
  if (!readBody(doc)) return;
  const char* ssid = doc["ssid"] | "";
  const char* password = doc["password"] | "";
  if (!core::validSsid(ssid)) return sendError(400, "bad_ssid");
  if (!core::validWifiPassword(password)) return sendError(400, "bad_password");
  network::submit(ssid, password);
  sendOk();
}

void postForget() {
  JsonDocument doc;
  if (!readBody(doc)) return;
  sendOk();
  delay(200);  // let the answer leave before the network goes
  network::forget();
}

void postTime() {
  JsonDocument doc;
  if (!readBody(doc)) return;
  // Network time is better than a browser's, so only fill the gap.
  if (wall_clock::now() == 0 && !wall_clock::set(doc["epoch"] | 0UL)) {
    return sendError(400, "bad_time");
  }
  sendOk();
}

void postSettings() {
  JsonDocument doc;
  if (!readBody(doc)) return;
  Config next = *cfg;
  if (!doc["name"].isNull()) {
    const char* name = doc["name"] | "";
    if (!core::validDeviceName(name)) return sendError(400, "bad_name");
    next.name = name;
  }
  if (!doc["unit"].isNull()) {
    const char* unit = doc["unit"] | "";
    if (strcmp(unit, "C") != 0 && strcmp(unit, "F") != 0) return sendError(400, "bad_unit");
    next.unit = unit[0];
  }
  if (!doc["log_interval_s"].isNull()) {
    long interval = doc["log_interval_s"] | 0L;
    if (!core::validLogInterval(interval)) return sendError(400, "bad_log_interval");
    next.logInterval = interval;
  }
  if (!doc["tz"].isNull()) {
    const char* tz = doc["tz"] | "";
    if (!core::validTimeZone(tz)) return sendError(400, "bad_tz");
    next.tz = tz;
    const char* tzName = doc["tz_name"] | "";
    if (strlen(tzName) > 40) return sendError(400, "bad_tz");
    next.tzName = tzName;
  }
  if (!config::save(next)) return sendError(500, "save_failed");
  *cfg = next;
  wall_clock::setTimeZone(cfg->tz.c_str());
  sendOk();
}

// Sent in pieces, because the whole list would not fit in the D1 mini's memory.
void getHistory() {
  uint32_t now = wall_clock::now();
  uint32_t uptime = platform::uptime();
  server.sendHeader("Cache-Control", "no-store");
  server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server.send(200, "application/json", "");
  String chunk = String("{\"now\":") + now + ",\"points\":[";
  const history::Buffer& points = history::points();
  // Without the time there is nothing to put on the chart's axis.
  for (uint16_t i = 0; now && i < points.size(); ++i) {
    const core::Reading& r = points[i];
    char item[48];
    snprintf(item, sizeof(item), "%s[%lu,%.1f,%.1f]", i ? "," : "",
             static_cast<unsigned long>(core::epochAt(r.uptime, uptime, now)), r.tempC10 / 10.0,
             r.humidity10 / 10.0);
    chunk += item;
    if (chunk.length() > 900) {
      server.sendContent(chunk);
      chunk = "";
    }
  }
  chunk += "]}";
  server.sendContent(chunk);
  server.sendContent("");
}

struct LogList {
  String chunk;
  bool first;
};

void getLogs() {
  server.sendHeader("Cache-Control", "no-store");
  server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server.send(200, "application/json", "");
  LogList list = {"{\"files\":[", true};
  storage::eachLog(
      [](const char* name, size_t size, void* ctx) {
        LogList& l = *static_cast<LogList*>(ctx);
        char item[64];
        snprintf(item, sizeof(item), "%s{\"name\":\"%s\",\"size\":%lu}", l.first ? "" : ",", name,
                 static_cast<unsigned long>(size));
        l.first = false;
        l.chunk += item;
        if (l.chunk.length() > 900) {
          server.sendContent(l.chunk);
          l.chunk = "";
        }
      },
      &list);
  list.chunk += "]}";
  server.sendContent(list.chunk);
  server.sendContent("");
}

void getLogFile() {
  String name = server.arg("name");
  File f = storage::openLog(name.c_str());
  if (!f) return sendError(404, "not_found");
  server.sendHeader("Content-Disposition", "attachment; filename=\"" + name + "\"");
  server.streamFile(f, "text/csv");
  f.close();
}

bool sendAsset(const char* path) {
  for (const WebAsset& asset : kWebAssets) {
    if (strcmp(asset.path, path) != 0) continue;
    server.sendHeader("Content-Encoding", "gzip");
    server.sendHeader("Cache-Control", "no-cache");
    server.send_P(200, asset.type, reinterpret_cast<const char*>(asset.data), asset.size);
    return true;
  }
  return false;
}

void getRoot() { sendAsset(onAccessPoint() ? "/setup.html" : "/index.html"); }

void notFound() {
  if (server.method() == HTTP_GET) {
    // Phones test a new network by loading a known page. Sending them here
    // instead makes them open the setup page.
    String home = WiFi.softAPIP().toString();
    if (onAccessPoint() && server.hostHeader() != home) {
      server.sendHeader("Location", "http://" + home + "/");
      server.send(302, "text/plain", "");
      return;
    }
    if (sendAsset(server.uri().c_str())) return;
  }
  sendError(404, "not_found");
}

}  // namespace

namespace web {

void begin(Config& c) {
  cfg = &c;
  static const char* headers[] = {"Content-Type"};
  server.collectHeaders(headers, static_cast<size_t>(1));
  server.on("/", HTTP_GET, getRoot);
  server.on("/api/status", HTTP_GET, getStatus);
  server.on("/api/networks", HTTP_GET, getNetworks);
  server.on("/api/history", HTTP_GET, getHistory);
  server.on("/api/logs", HTTP_GET, getLogs);
  server.on("/api/logs/file", HTTP_GET, getLogFile);
  server.on("/api/wifi", HTTP_POST, postWifi);
  server.on("/api/wifi/forget", HTTP_POST, postForget);
  server.on("/api/time", HTTP_POST, postTime);
  server.on("/api/settings", HTTP_POST, postSettings);
  server.onNotFound(notFound);
  server.begin();
}

void loop() { server.handleClient(); }

}  // namespace web
