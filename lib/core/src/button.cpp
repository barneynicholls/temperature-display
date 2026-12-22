#include "button.h"

namespace core {

constexpr uint32_t Button::kDebounce;
constexpr uint32_t Button::kShort;
constexpr uint32_t Button::kHold;
constexpr uint32_t Button::kLongestGap;

Button::Event Button::update(bool down, uint32_t now) {
  uint32_t gap = now - last_;
  last_ = now;
  if (!down) {
    bool pressed = state_ == State::Down && held_ >= kDebounce && held_ < kShort;
    state_ = State::Up;
    return pressed ? Event::Pressed : Event::None;
  }
  if (state_ == State::Up) {
    state_ = State::Down;
    held_ = 0;
    return Event::None;
  }
  if (state_ == State::Done) return Event::None;
  // Sending a large file can keep us away for seconds, and two short presses must not
  // look like one long hold. So a long gap counts for little.
  held_ += gap < kLongestGap ? gap : kLongestGap;
  if (held_ < kHold) return Event::None;
  state_ = State::Done;
  return Event::Held;
}

}  // namespace core
