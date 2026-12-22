#include "network.h"

#include <DNSServer.h>

#include "platform.h"
#include "settings.h"

using core::WifiFlow;
using core::WifiState;

namespace {

Config* cfg = nullptr;
WifiFlow flow;
DNSServer dns;
bool portalRunning = false;
bool mdnsRunning = false;
const String apSsid = "Temp-Setup";
char hostname[25];
String trySsid;
String failedSsid;
String tryPassword;
const char* lastError = "";
uint8_t phones = 0;
bool pageSeen = false;

void setPortal(bool open) {
  if (open == portalRunning) return;
  portalRunning = open;
  if (open) {
    WiFi.mode(WIFI_AP_STA);
    WiFi.softAP(apSsid.c_str(), cfg->apPassword.c_str());
    // Answering every name with our address makes phones open the setup page.
    dns.start(53, "*", WiFi.softAPIP());
    Serial.printf("Setup network %s, password %s, http://%s\n", apSsid.c_str(),
                  cfg->apPassword.c_str(), WiFi.softAPIP().toString().c_str());
  } else {
    dns.stop();
    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_STA);
  }
}

bool rejected(wl_status_t status) {
#if defined(ESP8266)
  if (status == WL_WRONG_PASSWORD) return true;
#endif
  return status == WL_CONNECT_FAILED;
}

const char* describe(wl_status_t status) {
  if (rejected(status)) return "password";
  if (status == WL_NO_SSID_AVAIL) return "not_found";
  return "timeout";
}

void onConnected() {
  lastError = "";
  Serial.printf("Joined %s, http://%s\n", trySsid.c_str(), WiFi.localIP().toString().c_str());
  platform::startNtp(cfg->tz.c_str());
  if (mdnsRunning) MDNS.end();
  mdnsRunning = MDNS.begin(hostname);
  if (mdnsRunning) MDNS.addService("http", "tcp", 80);
}

}  // namespace

namespace network {

void begin(Config& c) {
  cfg = &c;
  core::hostName(hostname, sizeof(hostname), c.name.c_str());

  WiFi.persistent(false);  // the only stored copy is ours
  WiFi.mode(WIFI_STA);
  platform::setHostName(hostname);
  WiFi.setAutoReconnect(true);

  trySsid = c.ssid;
  tryPassword = c.password;
  flow.begin(c.ssid.length() > 0, millis());
  setPortal(flow.portalOpen());
}

void loop() {
  phones = portalRunning ? WiFi.softAPgetStationNum() : 0;
  if (phones == 0) pageSeen = false;

  wl_status_t status = WiFi.status();
  WifiState before = flow.state();
  WifiFlow::Actions act = flow.update(millis(), status == WL_CONNECTED, rejected(status),
                                      phones > 0);

  if (before == WifiState::Connecting &&
      (flow.state() == WifiState::Failed || flow.state() == WifiState::Offline)) {
    lastError = describe(status);
    WiFi.disconnect();  // stop hunting, which would disturb the access point
  }
  if (act.join) {
    WiFi.scanDelete();
    WiFi.disconnect();
    WiFi.begin(trySsid.c_str(), tryPassword.length() ? tryPassword.c_str() : nullptr);
  }
  if (act.saveNetwork) {
    cfg->ssid = trySsid;
    cfg->password = tryPassword;
    if (!config::save(*cfg)) Serial.println("Could not store the Wi-Fi details");
  }
  if (act.restoreNetwork) {
    failedSsid = trySsid;
    trySsid = cfg->ssid;
    tryPassword = cfg->password;
  }
  if (before != WifiState::Connected && flow.state() == WifiState::Connected) onConnected();

  setPortal(flow.portalOpen());
  if (portalRunning) dns.processNextRequest();
#if defined(ESP8266)
  if (mdnsRunning) MDNS.update();
#endif
}

WifiState state() { return flow.state(); }

const char* stateName() {
  switch (flow.state()) {
    case WifiState::Setup: return "setup";
    case WifiState::Connecting: return "connecting";
    case WifiState::Connected: return "connected";
    case WifiState::Failed: return "failed";
    case WifiState::Offline: return "offline";
  }
  return "";
}

const char* error() { return lastError; }
bool portalOpen() { return portalRunning; }
bool joiningNew() { return flow.joiningNew(); }
bool justSetUp() { return flow.justSetUp(millis()); }
uint32_t inState() { return flow.inState(millis()); }
uint8_t phonesJoined() { return phones; }
void setupPageOpened() { pageSeen = true; }
bool setupPageSeen() { return pageSeen; }

int signalBars() {
  if (WiFi.status() != WL_CONNECTED) return 0;
  int rssi = WiFi.RSSI();
  return rssi >= -60 ? 3 : rssi >= -72 ? 2 : 1;
}
const String& apName() { return apSsid; }
String ssid() { return flow.state() == WifiState::Failed ? failedSsid : trySsid; }

String address() {
  return WiFi.status() == WL_CONNECTED ? WiFi.localIP().toString() : String();
}

const char* host() { return hostname; }

void submit(const String& ssid, const String& password) {
  trySsid = ssid;
  tryPassword = password;
  lastError = "";
  flow.submit(millis());
}

void forget() {
  cfg->ssid = "";
  cfg->password = "";
  config::save(*cfg);
  trySsid = "";
  tryPassword = "";
  lastError = "";
  WiFi.disconnect();
  flow.forget(millis());
}

}  // namespace network
