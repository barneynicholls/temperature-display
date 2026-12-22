#include "storage.h"

#include <SPI.h>

#include "board.h"
#include "clock.h"
#include "log_format.h"
#include "platform.h"
#include "wall_clock.h"

namespace {
constexpr uint32_t kSpiHz = 4000000;        // slow enough for breadboard wiring
constexpr uint32_t kRemountEvery = 30000;   // ms
constexpr uint32_t kWaitForTime = 15 * 60;  // s before a reading is written undated
constexpr const char* kDir = "/logs";

core::Ring<core::Reading, 120> queue;
bool mounted = false;
const char* problem = "no_card";
uint32_t lastMount = 0;

String pathOf(const char* name) { return String(kDir) + "/" + name; }

bool mount() {
  lastMount = millis();
  SD.end();
#if defined(ESP8266)
  mounted = SD.begin(board::kSdCs, kSpiHz);
#else
  mounted = SD.begin(board::kSdCs, SPI, kSpiHz);
#endif
  if (mounted && !SD.exists(kDir)) mounted = SD.mkdir(kDir);
  problem = mounted ? "" : "no_card";
  return mounted;
}

bool append(const core::Reading& r, uint32_t epoch) {
  char name[16];
  if (epoch) {
    core::logFileName(name, sizeof(name), epoch);
  } else {
    strcpy(name, core::kUndatedLog);
  }
  char row[64];
  core::csvRow(row, sizeof(row), r, epoch);

  String path = pathOf(name);
  bool isNew = !SD.exists(path);
#if defined(ESP8266)
  File f = SD.open(path, FILE_WRITE);
#else
  File f = SD.open(path, FILE_APPEND);  // FILE_WRITE would empty the file here
#endif
  if (!f) return false;
  bool ok = !isNew || f.println(core::kCsvHeader) > 0;
  ok = ok && f.println(row) == strlen(row) + 2;
  f.close();
  return ok;
}

}  // namespace

namespace storage {

void begin() {
#if defined(ESP32)
  SPI.begin(board::kSdSck, board::kSdMiso, board::kSdMosi, board::kSdCs);
#endif
  mount();
}

void log(const core::Reading& r) { queue.push(r); }

void loop() {
  if (!mounted) {
    if (millis() - lastMount < kRemountEvery || !mount()) return;
  }
  if (queue.size() == 0) return;

  const core::Reading& r = queue[0];
  uint32_t uptime = platform::uptime();
  uint32_t now = wall_clock::now();
  if (now == 0 && uptime - r.uptime < kWaitForTime && !queue.full()) return;

  // One row per pass, so a backlog does not stall the web pages.
  if (append(r, now ? core::epochAt(r.uptime, uptime, now) : 0)) {
    queue.popFront();
    problem = "";
  } else {
    mounted = false;
    problem = "write_failed";
    lastMount = millis();
  }
}

bool present() { return mounted; }
const char* error() { return problem; }

File openLog(const char* name) {
  if (!mounted || !core::isLogFileName(name)) return File();
  return SD.open(pathOf(name), FILE_READ);
}

void eachLog(void (*visit)(const char*, size_t, void*), void* ctx) {
  if (!mounted) return;
  File dir = SD.open(kDir);
  if (!dir) return;
  while (File f = dir.openNextFile()) {
    const char* slash = strrchr(f.name(), '/');
    const char* name = slash ? slash + 1 : f.name();
    if (core::isLogFileName(name)) visit(name, f.size(), ctx);
    f.close();
    yield();
  }
  dir.close();
}

}  // namespace storage
