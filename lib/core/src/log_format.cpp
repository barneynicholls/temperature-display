#include "log_format.h"

#include <ctype.h>
#include <math.h>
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

bool parseCsvRow(const char* row, uint32_t& epoch, int16_t& tempC10, int16_t& humidity10) {
  int year, month, day, hour, minute, second, length = 0;
  if (sscanf(row, "%4d-%2d-%2dT%2d:%2d:%2dZ,%*u,%n", &year, &month, &day, &hour, &minute, &second,
             &length) != 6 || length == 0) {
    return false;
  }
  if (year < 2024 || year > 2105 || month < 1 || month > 12) return false;
  const char* temp = row + length;
  const char* humidity = strchr(temp, ',');
  // Each value ends in a tenth. Without it the row is not complete.
  const char* point = humidity ? strchr(humidity, '.') : nullptr;
  if (!point || !isdigit(static_cast<unsigned char>(point[1]))) return false;

  static const int kDaysBefore[] = {0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334};
  bool leapPassed = year % 4 == 0 && (year % 100 != 0 || year % 400 == 0) && month > 2;
  int y = year - 1;
  uint32_t days = y * 365 + y / 4 - y / 100 + y / 400 - 719162;  // since 1970
  days += kDaysBefore[month - 1] + leapPassed + day - 1;
  epoch = days * 86400UL + hour * 3600UL + minute * 60 + second;
  tempC10 = static_cast<int16_t>(lround(atof(temp) * 10));
  humidity10 = static_cast<int16_t>(lround(atof(humidity + 1) * 10));
  return true;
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
