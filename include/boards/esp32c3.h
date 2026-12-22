// ESP32-C3. Modules avoid the boot pins (2, 8, 9) and the USB pins (18, 19).
#pragma once
#include <stdint.h>

namespace board {
constexpr const char* kName = "ESP32-C3";
constexpr const char* kBuild = "esp32c3";  // names the matching update

constexpr uint8_t kI2cSda = 3;
constexpr uint8_t kI2cScl = 10;
constexpr uint8_t kSdSck = 4;
constexpr uint8_t kSdMiso = 5;
constexpr uint8_t kSdMosi = 6;
constexpr uint8_t kSdCs = 7;
constexpr uint8_t kDht = 1;     // use 20 on a Seeed XIAO C3, which has no GPIO1
constexpr uint8_t kButton = 9;  // the BOOT button on most boards
}  // namespace board
