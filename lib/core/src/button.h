#pragma once
#include <stdint.h>

namespace core {

// Tells a short press of the button from a long hold. Letting go before the hold is
// complete does nothing, so it can be cancelled.
class Button {
 public:
  static constexpr uint32_t kDebounce = 30;    // ms
  static constexpr uint32_t kShort = 1000;     // ms. Held longer than this, the countdown shows
  static constexpr uint32_t kHold = 5000;      // ms
  static constexpr uint32_t kLongestGap = 200;  // ms

  enum class Event { None, Pressed, Held };

  // Call often with whether the button is down.
  Event update(bool down, uint32_t now);

  // How long it has been held once that is no longer a short press, otherwise 0.
  uint32_t holding() const { return state_ == State::Down && held_ >= kShort ? held_ : 0; }

 private:
  // Starts as Done, so a button that is stuck or wired as always pressed does nothing.
  enum class State { Up, Down, Done };
  State state_ = State::Done;
  uint32_t last_ = 0;
  uint32_t held_ = 0;
};

}  // namespace core
