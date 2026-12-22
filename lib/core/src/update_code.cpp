#include "update_code.h"

#include <stdio.h>
#include <string.h>

namespace core {

constexpr uint32_t UpdateCode::kLifetime;
constexpr uint32_t UpdateCode::kLockout;

bool UpdateCode::start(uint32_t random, uint32_t now) {
  if (now - lastWrong_ >= kLockout) wrong_ = 0;
  if (wrong_ >= kTries) return false;
  snprintf(text_, sizeof(text_), "%06lu", static_cast<unsigned long>(random % 1000000));
  started_ = now;
  on_ = true;
  return true;
}

bool UpdateCode::check(const char* text, uint32_t now) {
  if (!active(now)) return false;
  if (strcmp(text, text_) == 0) return true;
  lastWrong_ = now;
  if (++wrong_ >= kTries) on_ = false;
  return false;
}

}  // namespace core
