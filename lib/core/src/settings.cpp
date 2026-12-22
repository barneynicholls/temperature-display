#include "settings.h"

#include <ctype.h>
#include <string.h>

namespace core {
namespace {

bool printable(const char* text) {
  for (; *text; ++text) {
    if (*text < 0x20 || *text > 0x7e) return false;
  }
  return true;
}

}  // namespace

bool validSsid(const char* ssid) {
  size_t n = strlen(ssid);
  return n >= 1 && n <= 32;
}

bool validWifiPassword(const char* password) {
  size_t n = strlen(password);
  return n == 0 || (n >= 8 && n <= 64);
}

bool validDeviceName(const char* name) {
  int characters = 0;
  for (; *name; ++name) {
    unsigned char c = static_cast<unsigned char>(*name);
    if (c < 0x20 || c == 0x7f) return false;
    if ((c & 0xc0) != 0x80) ++characters;  // not the inside of a longer character
  }
  return characters >= 1 && characters <= 32;
}

bool validTimeZone(const char* tz) {
  size_t n = strlen(tz);
  return n >= 4 && n <= 47 && printable(tz);
}

bool validLogInterval(long seconds) {
  return seconds >= kMinLogInterval && seconds <= kMaxLogInterval;
}

void hostName(char* out, size_t size, const char* deviceName) {
  size_t n = 0;
  for (; *deviceName && n + 1 < size; ++deviceName) {
    unsigned char c = static_cast<unsigned char>(*deviceName);
    if (isalnum(c)) {
      out[n++] = static_cast<char>(tolower(c));
    } else if (n > 0 && out[n - 1] != '-') {
      out[n++] = '-';
    }
  }
  while (n > 0 && out[n - 1] == '-') --n;
  out[n] = '\0';
  if (n == 0) {
    strncpy(out, "temperature", size - 1);
    out[size - 1] = '\0';
  }
}

}  // namespace core
