#include "log_format.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

namespace core {
namespace {

void tenths(char* out, size_t size, int16_t value) {
  int magnitude = abs(value);
  snprintf(out, size, "%s%d.%d", value < 0 ? "-" : "", magnitude / 10, magnitude % 10);
}

}  // namespace

void logFileName(char* out, size_t size, uint32_t epoch) {
  time_t t = epoch;
  struct tm utc;
  gmtime_r(&t, &utc);
  strftime(out, size, "%Y%m%d.csv", &utc);
}

void csvRow(char* out, size_t size, const Reading& r, uint32_t epoch) {
  char when[24] = "";
  if (epoch != 0) {
    time_t t = epoch;
    struct tm utc;
    gmtime_r(&t, &utc);
    strftime(when, sizeof(when), "%Y-%m-%dT%H:%M:%SZ", &utc);
  }
  char temp[12];
  char humidity[12];
  tenths(temp, sizeof(temp), r.tempC10);
  tenths(humidity, sizeof(humidity), r.humidity10);
  snprintf(out, size, "%s,%lu,%s,%s", when, static_cast<unsigned long>(r.uptime), temp, humidity);
}

bool isLogFileName(const char* name) {
  if (strcmp(name, kUndatedLog) == 0) return true;
  if (strlen(name) != 12 || strcmp(name + 8, ".csv") != 0) return false;
  for (int i = 0; i < 8; ++i) {
    if (!isdigit(static_cast<unsigned char>(name[i]))) return false;
  }
  return true;
}

}  // namespace core
