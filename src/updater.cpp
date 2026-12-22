#include "updater.h"

#if defined(ESP32)
#include <Update.h>
#endif

#include "display.h"

namespace {
constexpr uint32_t kRestartDelay = 1500;  // ms
constexpr uint32_t kShowFailure = 10000;  // ms

core::UpdateCode updateCode;
size_t total = 0;
size_t received = 0;
int shownPercent = 0;
String newVersion;
uint32_t restartAt = 0;
bool restarting = false;
uint32_t failedAt = 0;
bool failed = false;

const char* fail(const char* reason) {
  Serial.printf("Update failed: %s\n", reason);
  Update.end(false);
  failed = true;
  failedAt = millis();
  return reason;
}
}  // namespace

namespace updater {

core::UpdateCode& code() { return updateCode; }

const char* begin(const String& codeText, size_t size, const String& md5, const String& version) {
  if (!updateCode.check(codeText.c_str(), millis())) return "wrong_code";
  updateCode.cancel();
  failed = false;
  if (md5.length() != 32) return fail("bad_request");
  if (!Update.begin(size)) {
#if defined(ESP8266)
    // After flashing over USB the chip cannot restart itself until its power or
    // reset has been cycled once.
    if (Update.getError() == UPDATE_ERROR_BOOTSTRAP) return fail("needs_power_cycle");
#endif
    return fail("no_room");
  }
  // Checked at the end, so a damaged download is never started.
  Update.setMD5(md5.c_str());
  total = size;
  received = 0;
  shownPercent = 0;
  newVersion = version;
  display::showUpdating(newVersion.c_str(), 0);
  return "";
}

const char* write(uint8_t* data, size_t size) {
  if (Update.write(data, size) != size) return fail("write_failed");
  received += size;
  int percent = received * 100ULL / total;
  if (percent >= shownPercent + 2) {
    shownPercent = percent;
    display::showUpdating(newVersion.c_str(), percent);
  }
  return "";
}

const char* finish() {
  if (received != total) return fail("incomplete");
  if (!Update.end()) return fail("damaged");
  return "";
}

void abort() { fail("interrupted"); }

bool failedRecently() { return failed && millis() - failedAt < kShowFailure; }

void restartSoon() {
  restarting = true;
  restartAt = millis() + kRestartDelay;
}

void loop() {
  if (restarting && static_cast<int32_t>(millis() - restartAt) >= 0) ESP.restart();
}

}  // namespace updater
