// CSV logging to the micro SD card, one file per UTC day in /logs.
#pragma once
#include <Arduino.h>
#include <SD.h>

#include "reading.h"

namespace storage {
void begin();
// Queues a reading. It is written once the card is ready and the time is known.
void log(const core::Reading& r);
void loop();
bool present();
const char* error();  // "" when logging works

File openLog(const char* name);
// Calls visit(name, size) for each log file.
void eachLog(void (*visit)(const char* name, size_t size, void* ctx), void* ctx);
}  // namespace storage
