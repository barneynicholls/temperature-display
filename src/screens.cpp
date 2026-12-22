#include "screens.h"

#include <stdio.h>
#include <string.h>

#include "digits.h"
#include "qr.h"

namespace {

constexpr int kWidth = 128;
constexpr int kSmallHeight = 7;
constexpr int kMediumHeight = 12;

const uint8_t kCardIcon[] PROGMEM = {0x1f, 0x21, 0x55, 0x95, 0x81, 0x81, 0x81, 0xff};
const uint8_t kRing[] PROGMEM = {0x1c, 0x3e, 0x63, 0x63, 0x63, 0x3e, 0x1c};

// Positions are the top left of the text, as in the design.
void small(U8G2& u, int x, int y, const char* text) {
  u.setFont(u8g2_font_6x10_tf);
  u.drawUTF8(x, y + kSmallHeight, text);
}

void smallRight(U8G2& u, int right, int y, const char* text) {
  u.setFont(u8g2_font_6x10_tf);
  // The last column of each letter is its spacing.
  u.drawUTF8(right + 1 - u.getUTF8Width(text), y + kSmallHeight, text);
}

// Shortens text to fit the current font, never splitting a UTF-8 character.
void shorten(U8G2& u, char* text, int width) {
  size_t n = strlen(text);
  while (n > 0 && u.getUTF8Width(text) > width) {
    do {
      --n;
    } while (n > 0 && (text[n] & 0xc0) == 0x80);
    strcpy(text + n, "...");
  }
}

// Bold text, stepping down through the sizes until it fits.
void medium(U8G2& u, int y, const char* text) {
  const uint8_t* fonts[] = {u8g2_font_helvB12_tf, u8g2_font_helvB10_tf, u8g2_font_helvB08_tf};
  for (const uint8_t* font : fonts) {
    u.setFont(font);
    if (u.getUTF8Width(text) < kWidth) break;
  }
  char fitted[40];
  snprintf(fitted, sizeof(fitted) - 3, "%s", text);
  shorten(u, fitted, kWidth - 1);
  u.drawUTF8(0, y + kMediumHeight, fitted);
}

int digitsWidth(const DigitGlyph* set, int gap, const char* text) {
  int width = -gap;
  for (; *text; ++text) width += set[*text - '0'].w + gap;
  return width;
}

int drawDigits(U8G2& u, const DigitGlyph* set, int gap, int x, int y, const char* text) {
  for (; *text; ++text) {
    const DigitGlyph& glyph = set[*text - '0'];
    u.drawXBMP(x, y, glyph.w, glyph.h, glyph.bits);
    x += glyph.w + gap;
  }
  return x - gap;
}

void drawBars(U8G2& u, int bars) {
  for (int i = 0; i < 3; ++i) {
    int height = i < bars ? 2 + i * 3 : 1;
    u.drawBox(117 + i * 4, 11 - height, 3, height);
  }
}

void drawStatus(U8G2& u, const screens::Status& status) {
  small(u, 0, 4, status.time);
  if (status.cardOk && status.bars > 0) {
    small(u, 40, 4, status.date);
    u.drawXBMP(105, 3, 8, 8, kCardIcon);
    drawBars(u, status.bars);
  } else if (status.cardOk) {
    smallRight(u, 115, 4, "No Wi-Fi");
    u.drawXBMP(120, 3, 8, 8, kCardIcon);
  } else if (status.bars > 0) {
    smallRight(u, 112, 4, "No SD card");
    drawBars(u, status.bars);
  } else {
    smallRight(u, 127, 4, "No SD or Wi-Fi");
  }
}

// A code for the page at this address, 48 pixels square with its white border.
void drawQr(U8G2& u, const char* address) {
  char url[core::kQrMaxText + 1];
  snprintf(url, sizeof(url), "HTTP://%s", address);
  uint32_t rows[core::kQrSize];
  if (!core::makeQr(url, rows)) return;
  u.drawBox(0, 16, 48, 48);
  u.setDrawColor(0);
  for (int y = 0; y < core::kQrSize; ++y) {
    for (int x = 0; x < core::kQrSize; ++x) {
      if (rows[y] >> (core::kQrSize - 1 - x) & 1) u.drawBox(3 + x * 2, 19 + y * 2, 2, 2);
    }
  }
  u.setDrawColor(1);
}

// How much of a host name goes on the first line. A long one breaks after the last
// hyphen that fits.
int firstLine(const char* host, int limit) {
  int length = strlen(host);
  if (length <= limit) return length;
  int first = limit;
  for (int i = 0; i < limit; ++i) {
    if (host[i] == '-' && length - i - 1 <= limit) first = i + 1;
  }
  return first;
}

void drawProgress(U8G2& u, int percent) {
  u.drawFrame(0, 55, kWidth, 6);
  u.drawBox(0, 55, kWidth * percent / 100, 6);
}

void setupTitle(U8G2& u, const char* step) {
  small(u, 0, 4, "Set up Wi-Fi");
  smallRight(u, 127, 4, step);
}

}  // namespace

namespace screens {

void reading(U8G2& u, const Status& status, const Reading& r) {
  drawStatus(u, status);
  if (!r.valid) {
    medium(u, 21, "No reading");
    small(u, 0, 42, "Check the sensor");
    small(u, 0, 54, "wiring");
    return;
  }

  char text[12];
  int magnitude = r.temperature < 0 ? -r.temperature : r.temperature;
  snprintf(text, sizeof(text), "%d", magnitude);
  int x = 0;
  if (r.temperature < 0) {
    u.drawBox(0, 39, 8, 4);
    x = 11;
  }
  // The ring needs 9 columns after the digits, and the humidity label starts at 80.
  if (x + digitsWidth(DIGITS_LARGE, DIGITS_LARGE_GAP, text) + 9 <= 80) {
    x = drawDigits(u, DIGITS_LARGE, DIGITS_LARGE_GAP, x, 19, text);
  } else {
    x = drawDigits(u, DIGITS_MEDIUM, DIGITS_MEDIUM_GAP, x, 26, text);
  }
  u.drawXBMP(x + 2, 19, 7, 7, kRing);

  smallRight(u, 127, 19, "Humidity");
  snprintf(text, sizeof(text), "%d", r.humidity);
  const DigitGlyph& percent = DIGITS_SMALL[10];
  int percentX = 127 - percent.w;
  u.drawXBMP(percentX, 31, percent.w, percent.h, percent.bits);
  drawDigits(u, DIGITS_SMALL, DIGITS_SMALL_GAP,
             percentX - DIGITS_SMALL_GAP - digitsWidth(DIGITS_SMALL, DIGITS_SMALL_GAP, text), 31,
             text);

  if (!r.hasRange) return;
  // Laid out from the right, so three digits in Fahrenheit still fit.
  u.setFont(u8g2_font_6x10_tf);
  snprintf(text, sizeof(text), "%d", r.low);
  x = kWidth - u.getUTF8Width(text);
  small(u, x, 53, text);
  x -= 7;
  for (int i = 0; i < 3; ++i) u.drawHLine(x + i, 55 + i, 5 - 2 * i);
  snprintf(text, sizeof(text), "%d", r.high);
  x -= 7 + u.getUTF8Width(text);
  small(u, x, 53, text);
  x -= 7;
  for (int i = 0; i < 3; ++i) u.drawHLine(x + 2 - i, 55 + i, 1 + 2 * i);
}

void chart(U8G2& u, const Chart& c) {
  char text[12];
  small(u, 0, 4, "Last 24 hours");
  snprintf(text, sizeof(text), "%d\xc2\xb0", c.current);
  smallRight(u, 127, 4, text);

  constexpr int kTop = 20;
  constexpr int kBottom = 44;
  snprintf(text, sizeof(text), "%d", c.high);
  small(u, 0, 17, text);
  if (c.low != c.high) {
    snprintf(text, sizeof(text), "%d", c.low);
    small(u, 0, 41, text);
  }

  int previous = -1;
  for (int i = 0; i < kChartColumns; ++i) {
    if (c.columns[i] == kNoValue) {
      previous = -1;
      continue;
    }
    int y = c.high == c.low
                ? kTop
                : kBottom - (c.columns[i] - c.low) * (kBottom - kTop) / (c.high - c.low);
    int from = previous < 0 || y < previous ? y : previous;
    int to = previous < 0 || y > previous ? y : previous;
    // Three-digit labels are wider than the margin, so keep the line off them.
    if (kChartLeft + i >= (c.high > 99 ? 20 : 0)) u.drawVLine(kChartLeft + i, from, to - from + 2);
    previous = y;
  }

  small(u, 16, 56, c.start);
  small(u, 62, 56, c.middle);
  smallRight(u, 127, 56, "Now");
}

void joined(U8G2& u, const char* address, const char* host) {
  small(u, 0, 4, "Connected, now open");
  medium(u, 20, address);
  int first = firstLine(host, 21);
  char text[40];
  snprintf(text, sizeof(text), "%.*s%s", first, host, host[first] ? "" : ".local");
  if (strlen(text) <= 21) {
    small(u, 0, 42, text);
    snprintf(text, sizeof(text), "%s%s", host + first, host[first] ? ".local" : "");
    small(u, 0, 54, host[first] ? text : "on your phone");
  } else {
    small(u, 0, 42, host);
    small(u, 0, 54, ".local");
  }
}

void connection(U8G2& u, const char* address, const char* host, const char* network, int bars) {
  constexpr int kLeft = 54;
  constexpr int kLine = 12;  // characters that fit beside the code
  small(u, 0, 4, address);
  drawBars(u, bars);
  drawQr(u, address);

  int length = strlen(host);
  int first = firstLine(host, kLine);
  char text[40];
  int y = 18;
  snprintf(text, sizeof(text), "%.*s", first, host);
  small(u, kLeft, y, text);
  if (first < length) small(u, kLeft, y += 10, host + first);
  small(u, kLeft, y + 10, ".local");

  snprintf(text, sizeof(text) - 3, "%s", network);
  shorten(u, text, kWidth - kLeft);
  small(u, kLeft, 54, text);
}

void setupJoin(U8G2& u, const char* network, const char* password) {
  setupTitle(u, "1 of 3");
  small(u, 0, 18, "Join on your phone");
  medium(u, 29, network);
  small(u, 0, 53, "Password");
  smallRight(u, 127, 53, password);
}

void setupOpenPage(U8G2& u) {
  setupTitle(u, "2 of 3");
  drawQr(u, "192.168.4.1");
  small(u, 54, 18, "Page not");
  small(u, 54, 28, "open? Scan");
  small(u, 54, 38, "or visit");
  small(u, 54, 53, "192.168.4.1");
}

void setupChoose(U8G2& u) {
  setupTitle(u, "3 of 3");
  small(u, 0, 18, "On your phone");
  medium(u, 29, "Name it, then");
  small(u, 0, 53, "pick your Wi-Fi");
}

void connecting(U8G2& u, const char* network, const char* step, int percent) {
  small(u, 0, 4, "Connecting");
  smallRight(u, 127, 4, step);
  medium(u, 20, network);
  if (step[0]) small(u, 0, 42, "Saved network");
  drawProgress(u, percent);
}

void noNetwork(U8G2& u, const char* setupNetwork, const char* password) {
  small(u, 0, 4, "No saved Wi-Fi here");
  small(u, 0, 18, "To add one, join");
  medium(u, 29, setupNetwork);
  small(u, 0, 53, "Password");
  smallRight(u, 127, 53, password);
}

void failed(U8G2& u, const char* network, const char* advice1, const char* advice2) {
  small(u, 0, 4, "Couldn't connect");
  medium(u, 20, network);
  small(u, 0, 42, advice1);
  small(u, 0, 54, advice2);
}

void erasing(U8G2& u, int secondsLeft, int percent) {
  char text[16];
  small(u, 0, 4, "Erase saved Wi-Fi?");
  snprintf(text, sizeof(text), "In %d second%s", secondsLeft, secondsLeft == 1 ? "" : "s");
  medium(u, 20, text);
  small(u, 0, 42, "Let go to cancel");
  drawProgress(u, percent);
}

void updateCode(U8G2& u, const char* code) {
  small(u, 0, 4, "Update code");
  small(u, 0, 18, "Type on your phone");
  char half[4];
  snprintf(half, sizeof(half), "%s", code);
  int x = drawDigits(u, DIGITS_CODE, DIGITS_CODE_GAP, 0, 30, half);
  drawDigits(u, DIGITS_CODE, DIGITS_CODE_GAP, x + 9, 30, code + 3);
  small(u, 0, 56, "Not you? Ignore it");
}

void updating(U8G2& u, const char* version, int percent) {
  char text[40];
  small(u, 0, 4, "Updating");
  snprintf(text, sizeof(text), "%d%%", percent);
  smallRight(u, 127, 4, text);
  snprintf(text, sizeof(text), "Version %s", version);
  medium(u, 20, text);
  small(u, 0, 42, "Keep it plugged in");
  drawProgress(u, percent);
}

void updateFailed(U8G2& u, const char* version) {
  char text[40];
  small(u, 0, 4, "Update failed");
  snprintf(text, sizeof(text), "Still on %s", version);
  medium(u, 20, text);
  small(u, 0, 42, "Try again from");
  small(u, 0, 54, "Settings");
}

}  // namespace screens
