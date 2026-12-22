// Wemos D1 mini (ESP8266). Matches the breadboard layout.
#pragma once
#include <stdint.h>

namespace board {
constexpr const char* kName = "Wemos D1 mini";
constexpr const char* kBuild = "d1_mini";  // names the matching update

constexpr uint8_t kI2cSda = 4;   // D2
constexpr uint8_t kI2cScl = 5;   // D1
constexpr uint8_t kSdSck = 14;   // D5, fixed by the hardware SPI port
constexpr uint8_t kSdMiso = 12;  // D6, fixed by the hardware SPI port
constexpr uint8_t kSdMosi = 13;  // D7, fixed by the hardware SPI port
constexpr uint8_t kSdCs = 16;    // D0. Not D8, which an SD module can pull high and stop the boot
constexpr uint8_t kDht = 2;      // D4, shared with the on-board LED
constexpr uint8_t kButton = 0;   // D3 to GND, optional. Held at reset it enters flash mode
}  // namespace board
