#pragma once
#include <stdint.h>

namespace core {

constexpr int kQrSize = 21;
constexpr int kQrMaxText = 25;

// Makes the smallest kind of QR code (version 1, error correction L) from up to 25
// digits, capital letters and " $%*+-./:". Bit 20 of each row is the left column
// and 1 is dark. False if the text does not fit. "HTTP://" and any IPv4 address do.
bool makeQr(const char* text, uint32_t rows[kQrSize]);

}  // namespace core
