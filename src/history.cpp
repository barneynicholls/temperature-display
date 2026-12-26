#include "history.h"

#include <vector>

#include "log_format.h"
#include "platform.h"
#include "saved_history.h"
#include "storage.h"
#include "wall_clock.h"

namespace {
constexpr const char* kPath = "/history.bin";
constexpr const char* kTempPath = "/history.tmp";
constexpr size_t kChunk = 32;  // points read or written at a time, to spare the stack

history::Buffer buffer;
core::Averager average;
uint32_t lastPoint = 0;
bool havePoint = false;  // since power-on
bool restored = false;
bool unsaved = false;

void restoreFromFlash(uint32_t now) {
  File f = LittleFS.open(kPath, "r");
  if (!f) return;
  uint32_t uptime = platform::uptime();
  core::SavedPoint chunk[kChunk];
  // Newest first, so from the end of the file.
  for (size_t left = f.size() / sizeof(core::SavedPoint); left > 0;) {
    size_t count = left < kChunk ? left : kChunk;
    left -= count;
    size_t bytes = count * sizeof(core::SavedPoint);
    if (!f.seek(left * sizeof(core::SavedPoint)) ||
        f.read(reinterpret_cast<uint8_t*>(chunk), bytes) != bytes) {
      break;
    }
    // One that does not fit is skipped, such as one a little ahead of a corrected clock.
    while (count > 0) core::restorePoint(buffer, chunk[--count], uptime, now, history::kDay);
  }
  f.close();
}

// Versions before 0.1.0-beta7 kept nothing in flash, but the card has the readings.
void restoreFromCard(uint32_t now) {
  uint32_t uptime = platform::uptime();
  std::vector<core::Reading> recent;  // since power-on, which go last
  for (uint16_t i = 0; i < buffer.size(); ++i) recent.push_back(buffer[i]);
  uint32_t end = recent.empty() ? now : core::epochAt(recent[0].uptime, uptime, now);
  buffer = history::Buffer();

  uint32_t last = 0;
  for (uint32_t day : {now - history::kDay, now}) {
    char name[16];
    core::logFileName(name, sizeof(name), day);
    File f = storage::openLog(name);
    if (!f) continue;
    f.setTimeout(10);
    while (f.available()) {
      char row[64];
      row[f.readBytesUntil('\n', row, sizeof(row) - 1)] = 0;
      uint32_t epoch;
      core::Reading reading;
      if (!core::parseCsvRow(row, epoch, reading.tempC10, reading.humidity10)) continue;
      // The card may have a row every minute. A little slack allows for one every five.
      if (epoch >= end || now - epoch > history::kDay) continue;
      if (last && epoch < last + history::kSpacing - 30) continue;
      last = epoch;
      reading.uptime = uptime - (now - epoch);
      buffer.push(reading);
      yield();
    }
    f.close();
  }
  for (const core::Reading& reading : recent) buffer.push(reading);
  unsaved = true;
}

void restore(uint32_t now) {
  uint16_t before = buffer.size();
  restoreFromFlash(now);
  if (buffer.size() == before) restoreFromCard(now);
  Serial.printf("The chart has %u points\n", buffer.size());
}

// Every five minutes this wears each part of the flash about a thousand times a year, and
// it lasts about 100,000.
bool save(uint32_t now) {
  // Write to the side first, so losing power midway keeps the old points.
  File f = LittleFS.open(kTempPath, "w");
  if (!f) return false;
  uint32_t uptime = platform::uptime();
  core::SavedPoint chunk[kChunk];
  size_t count = 0;
  bool ok = true;
  for (uint16_t i = 0; ok && i < buffer.size(); ++i) {
    chunk[count++] = core::savePoint(buffer[i], uptime, now);
    if (count < kChunk && i + 1 < buffer.size()) continue;
    size_t bytes = count * sizeof(core::SavedPoint);
    ok = f.write(reinterpret_cast<const uint8_t*>(chunk), bytes) == bytes;
    count = 0;
  }
  f.close();
  return ok && LittleFS.rename(kTempPath, kPath);
}

}  // namespace

namespace history {

void add(float tempC, float humidity) {
  average.add(tempC, humidity);
  uint32_t now = platform::uptime();
  // The first point goes in at once, so the chart is not empty for five minutes.
  if (havePoint && now - lastPoint < kSpacing) return;
  buffer.push(average.take(now));
  lastPoint = now;
  havePoint = true;
  unsaved = true;
}

void loop() {
  uint32_t now = wall_clock::now();
  if (now == 0) return;  // without the time, old and new points cannot be put together
  if (!restored) {
    restored = true;
    restore(now);
  }
  if (!unsaved) return;
  unsaved = false;
  if (!save(now)) Serial.println("Could not store the chart");
}

const Buffer& points() { return buffer; }

}  // namespace history
