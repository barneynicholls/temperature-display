#pragma once
#include <stdint.h>

namespace core {

constexpr uint32_t kTapMin = 30;    // ms. Anything shorter is the contacts bouncing
constexpr uint32_t kTapMax = 1000;  // ms. Held longer than this, the countdown shows

// Notices short presses. Called from an interrupt, so that a press is not missed while
// the main loop is busy. Inlined, because interrupt code must be in RAM on the ESP8266.
class TapDetector {
 public:
  __attribute__((always_inline)) inline void edge(bool down, uint32_t now) {
    if (down == down_) return;
    uint32_t held = now - since_;
    if (!down && held >= kTapMin && held < kTapMax) tapped_ = true;
    down_ = down;
    since_ = now;
  }

  // True once for each press since the last call, or for several close together.
  bool take() {
    if (!tapped_) return false;
    tapped_ = false;
    return true;
  }

 private:
  volatile bool down_ = false;
  volatile bool tapped_ = false;
  volatile uint32_t since_ = 0;
};

// Times a long hold. Letting go before it is complete cancels it.
class HoldTimer {
 public:
  static constexpr uint32_t kHold = 5000;       // ms
  static constexpr uint32_t kLongestGap = 200;  // ms

  // Call often with whether the button is down. True once when the hold is complete.
  bool update(bool down, uint32_t now);

  // How long it has been held once that is no longer a short press, otherwise 0.
  uint32_t holding() const { return state_ == State::Down && held_ >= kTapMax ? held_ : 0; }

 private:
  // Starts as Done, so a button that is stuck or wired as always pressed does nothing.
  enum class State { Up, Down, Done };
  State state_ = State::Done;
  uint32_t last_ = 0;
  uint32_t held_ = 0;
};

}  // namespace core
