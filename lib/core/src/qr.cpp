#include "qr.h"

#include <string.h>

namespace core {
namespace {

constexpr int kDataBytes = 19;
constexpr int kCheckBytes = 7;
constexpr const char* kAlphabet = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ $%*+-./:";

struct Bits {
  uint8_t bytes[kDataBytes + kCheckBytes] = {};
  int size = 0;

  void add(uint32_t value, int count) {
    while (count-- > 0) {
      if (value >> count & 1) bytes[size / 8] |= 0x80 >> (size % 8);
      ++size;
    }
  }
};

uint8_t multiply(uint8_t a, uint8_t b) {
  int product = 0;
  for (int i = 7; i >= 0; --i) {
    product = (product << 1) ^ ((product >> 7) * 0x11d);
    if (b >> i & 1) product ^= a;
  }
  return static_cast<uint8_t>(product);
}

void addCheckBytes(uint8_t* bytes) {
  // Coefficients of the generator polynomial for 7 check bytes.
  static const uint8_t generator[kCheckBytes] = {127, 122, 154, 164, 11, 68, 117};
  uint8_t* check = bytes + kDataBytes;
  for (int i = 0; i < kDataBytes; ++i) {
    uint8_t factor = bytes[i] ^ check[0];
    memmove(check, check + 1, kCheckBytes - 1);
    check[kCheckBytes - 1] = 0;
    for (int j = 0; j < kCheckBytes; ++j) check[j] ^= multiply(generator[j], factor);
  }
}

void set(uint32_t* rows, int x, int y, bool dark) {
  uint32_t bit = 1UL << (kQrSize - 1 - x);
  rows[y] = dark ? rows[y] | bit : rows[y] & ~bit;
}

void drawFinder(uint32_t* rows, int left, int top) {
  for (int y = 0; y < 7; ++y) {
    for (int x = 0; x < 7; ++x) {
      bool ring = x == 0 || x == 6 || y == 0 || y == 6;
      bool centre = x >= 2 && x <= 4 && y >= 2 && y <= 4;
      set(rows, left + x, top + y, ring || centre);
    }
  }
}

// Finders with their borders and the format bits, then the timing lines.
bool reserved(int x, int y) {
  return (x < 9 && y < 9) || (x > 12 && y < 9) || (x < 9 && y > 12) || x == 6 || y == 6;
}

}  // namespace

bool makeQr(const char* text, uint32_t rows[kQrSize]) {
  int length = strlen(text);
  if (length == 0 || length > kQrMaxText) return false;

  Bits bits;
  bits.add(2, 4);  // alphanumeric mode
  bits.add(length, 9);
  for (int i = 0; i < length; i += 2) {
    const char* first = strchr(kAlphabet, text[i]);
    if (!first) return false;
    int value = first - kAlphabet;
    if (i + 1 == length) {
      bits.add(value, 6);
      break;
    }
    const char* second = strchr(kAlphabet, text[i + 1]);
    if (!second) return false;
    bits.add(value * 45 + (second - kAlphabet), 11);
  }
  int room = kDataBytes * 8 - bits.size;
  bits.size += room < 4 ? room : 4;  // end marker, already zero
  bits.size = (bits.size + 7) / 8 * 8;
  for (uint8_t pad = 0xec; bits.size < kDataBytes * 8; pad ^= 0xec ^ 0x11) bits.add(pad, 8);
  addCheckBytes(bits.bytes);

  memset(rows, 0, kQrSize * sizeof(rows[0]));
  drawFinder(rows, 0, 0);
  drawFinder(rows, 14, 0);
  drawFinder(rows, 0, 14);
  for (int i = 8; i <= 12; ++i) {
    set(rows, i, 6, i % 2 == 0);
    set(rows, 6, i, i % 2 == 0);
  }

  // Format bits for level L with mask 0, in both places. Any mask is valid, and
  // the pattern of mask 0 is the simplest: dark where x + y is even.
  constexpr int kFormat = 0x77c4;
  for (int i = 0; i < 15; ++i) {
    bool dark = kFormat >> i & 1;
    int along = i < 6 ? i : i < 8 ? i + 1 : 14 - i;
    if (i < 8) {
      set(rows, 8, along, dark);
      set(rows, 20 - i, 8, dark);
    } else {
      set(rows, i == 8 ? 7 : along, 8, dark);
      set(rows, 8, 6 + i, dark);
    }
  }
  set(rows, 8, 13, true);

  // Data runs up and down in two-column strips from the right.
  int bit = 0;
  for (int right = kQrSize - 1; right > 0; right -= 2) {
    if (right == 6) --right;
    bool up = ((right + 1) & 2) == 0;
    for (int step = 0; step < kQrSize; ++step) {
      int y = up ? kQrSize - 1 - step : step;
      for (int x = right; x > right - 2; --x) {
        if (reserved(x, y)) continue;
        bool dark = bits.bytes[bit / 8] >> (7 - bit % 8) & 1;
        ++bit;
        set(rows, x, y, dark != ((x + y) % 2 == 0));
      }
    }
  }
  return true;
}

}  // namespace core
