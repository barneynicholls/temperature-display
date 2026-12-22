#pragma once
#include <stddef.h>
#include <stdint.h>

#include "reading.h"

namespace core {

constexpr const char* kCsvHeader = "time_utc,uptime_s,temperature_c,humidity_pct";
constexpr const char* kUndatedLog = "undated.csv";

// "20261222.csv" for the UTC day of epoch.
void logFileName(char* out, size_t size, uint32_t epoch);

// One CSV row with no line ending. An epoch of 0 leaves the time column empty.
void csvRow(char* out, size_t size, const Reading& r, uint32_t epoch);

// True only for names this firmware creates, so a request cannot reach other files.
bool isLogFileName(const char* name);

}  // namespace core
