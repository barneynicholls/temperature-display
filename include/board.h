// Picks the pin map for the board being built. Pins are defined only in include/boards/.
#pragma once

#if defined(BOARD_D1_MINI)
#include "boards/d1_mini.h"
#elif defined(BOARD_ESP32C3)
#include "boards/esp32c3.h"
#else
#error "No board selected. Build with -e d1_mini or -e esp32c3."
#endif
