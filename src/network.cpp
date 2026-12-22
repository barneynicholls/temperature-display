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
SavedNetwork current = {};  // the one joined or being tried
String failedName;
const char* lastError = "";
uint8_t order[core::kMaxNetworks];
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

void startMdns() {
  if (mdnsRunning) MDNS.end();
  mdnsRunning = MDNS.begin(hostname);
  if (mdnsRunning) MDNS.addService("http", "tcp", 80);
}

void onConnected() {
  Serial.printf("Joined %s, http://%s\n", current.ssid.c_str(),
                WiFi.localIP().toString().c_str());
  platform::startNtp(cfg->tz.c_str());
  startMdns();
}

// Puts the saved networks that are worth trying in order. Returns how many.
uint8_t chooseCandidates(int found) {
  int8_t rssi[core::kMaxNetworks] = {};
  bool hidden[core::kMaxNetworks] = {};
  uint8_t count = cfg->networks.size();
  for (uint8_t i = 0; i < count; ++i) {
    hidden[i] = cfg->networks[i].hidden;
    for (int j = 0; j < found; ++j) {
      if (WiFi.SSID(j) != cfg->networks[i].ssid) continue;
      if (rssi[i] == 0 || WiFi.RSSI(j) > rssi[i]) rssi[i] = WiFi.RSSI(j);
    }
  }
  return core::joinOrder(rssi, hidden, count, order);
}

void join() {
  WiFi.scanDelete();
  WiFi.disconnect();
  WiFi.begin(current.ssid.c_str(), current.password.length() ? current.password.c_str() : nullptr);
}

void removeSaved(const String& ssid) {
  auto& list = cfg->networks;
  for (size_t i = list.size(); i-- > 0;) {
    if (list[i].ssid == ssid) list.erase(list.begin() + i);
  }
}

void saveCurrent() {
  removeSaved(current.ssid);
  auto& list = cfg->networks;
  if (list.size() >= core::kMaxNetworks) list.pop_back();  // the oldest makes room
  list.insert(list.begin(), current);
  if (!config::save(*cfg)) Serial.println("Could not store the Wi-Fi details");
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

  if (c.networks.size() > core::kMaxNetworks) c.networks.resize(core::kMaxNetworks);
  flow.begin(!c.networks.empty(), millis());
  setPortal(flow.portalOpen());
}

void loop() {
  phones = portalRunning ? WiFi.softAPgetStationNum() : 0;
  if (phones == 0) pageSeen = false;

  wl_status_t status = WiFi.status();
  WifiState before = flow.state();
  bool wasNew = flow.joiningNew();
  bool wasJoining = flow.joining();
  String tried = current.ssid;
  WifiFlow::Inputs in = {};
  in.linkUp = status == WL_CONNECTED && WiFi.SSID() == current.ssid;
  in.rejected = rejected(status);
  in.portalInUse = phones > 0;
  if (before == WifiState::Connecting && !wasNew) {
    int found = WiFi.scanComplete();
    in.scanDone = found >= 0;
    if (in.scanDone) in.candidates = chooseCandidates(found);
  }

  WifiFlow::Action action = flow.update(millis(), in);
  if (wasJoining && (flow.state() != WifiState::Connecting || action == WifiFlow::Action::JoinSaved)) {
    if (flow.state() == WifiState::Connected) {
      if (failedName == tried) failedName = "";
    } else if (wasNew || status != WL_NO_SSID_AVAIL) {
      failedName = tried;
      lastError = describe(status);
    }
  }
  switch (action) {
    case WifiFlow::Action::None:
      break;
    case WifiFlow::Action::Scan:
      WiFi.scanDelete();
      WiFi.disconnect();
      WiFi.scanNetworks(true);
      break;
    case WifiFlow::Action::JoinSaved:
      current = cfg->networks[order[flow.candidate()]];
      join();
      break;
    case WifiFlow::Action::JoinNew:
      join();
      break;
    case WifiFlow::Action::Save:
      saveCurrent();
      break;
  }

  if (before == WifiState::Connecting &&
      (flow.state() == WifiState::Failed || flow.state() == WifiState::Offline)) {
    WiFi.disconnect();  // stop hunting, which would disturb the access point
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

const String& failedSsid() { return failedName; }
const char* error() { return lastError; }
bool portalOpen() { return portalRunning; }
bool joiningNew() { return flow.joiningNew(); }
bool joiningSaved(uint8_t& number, uint8_t& count) {
  number = flow.candidate() + 1;
  count = flow.candidates();
  return flow.joining() && !flow.joiningNew();
}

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
String ssid() { return current.ssid; }

String address() {
  return WiFi.status() == WL_CONNECTED ? WiFi.localIP().toString() : String();
}

const char* host() { return hostname; }

const SavedNetwork* findSaved(const String& ssid) {
  for (const SavedNetwork& network : cfg->networks) {
    if (network.ssid == ssid) return &network;
  }
  return nullptr;
}

void submit(const SavedNetwork& network) {
  current = network;
  failedName = "";
  lastError = "";
  flow.submit(millis());
}

void forget(const String& ssid) {
  removeSaved(ssid);
  config::save(*cfg);
  if (ssid != current.ssid) return;
  WiFi.disconnect();
  current = {};
  flow.begin(!cfg->networks.empty(), millis());
}

void forgetAll() {
  cfg->networks.clear();
  config::save(*cfg);
  WiFi.disconnect();
  current = {};
  flow.begin(false, millis());
}

void nameChanged() {
  core::hostName(hostname, sizeof(hostname), cfg->name.c_str());
  platform::setHostName(hostname);  // the router sees it the next time we join
  if (flow.state() == WifiState::Connected) startMdns();
}

}  // namespace network
