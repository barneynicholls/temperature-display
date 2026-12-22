// Installs new firmware sent by the Settings page, which downloads it from the
// flashing site in the visitor's browser. Settings are kept.
#pragma once
#include <Arduino.h>

#include "update_code.h"

namespace updater {
core::UpdateCode& code();

// Each returns "" or a short error for the page.
const char* begin(const String& codeText, size_t size, const String& md5, const String& version);
const char* write(uint8_t* data, size_t size);
const char* finish();
void abort();

bool failedRecently();  // for the small screen
void restartSoon();     // once the answer has reached the browser
void loop();
}  // namespace updater
