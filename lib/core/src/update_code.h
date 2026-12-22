#pragma once
#include <stdint.h>

namespace core {

// The 6 digit code that must be read off the small screen before the device takes
// new firmware. The web pages have no login, so this is what stops others on the
// same Wi-Fi from installing their own.
class UpdateCode {
 public:
  static constexpr uint32_t kLifetime = 300000;  // ms
  static constexpr uint32_t kLockout = 300000;   // ms
  static constexpr int kTries = 5;

  // False while locked out by wrong tries. They count across codes, so asking for
  // new codes does not help someone who is guessing.
  bool start(uint32_t random, uint32_t now);
  void cancel() { on_ = false; }
  bool active(uint32_t now) const { return on_ && now - started_ < kLifetime; }
  bool check(const char* text, uint32_t now);
  const char* text() const { return text_; }

 private:
  char text_[7] = "";
  uint32_t started_ = 0;
  uint32_t lastWrong_ = 0;
  int wrong_ = 0;
  bool on_ = false;
};

}  // namespace core
