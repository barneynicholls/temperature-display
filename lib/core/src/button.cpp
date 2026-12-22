#include "button.h"

namespace core {

constexpr uint32_t HoldTimer::kHold;
constexpr uint32_t HoldTimer::kLongestGap;

bool HoldTimer::update(bool down, uint32_t now) {
  uint32_t gap = now - last_;
  last_ = now;
  if (!down) {
    state_ = State::Up;
    return false;
  }
  if (state_ == State::Up) {
    state_ = State::Down;
    held_ = 0;
    return false;
  }
  if (state_ == State::Done) return false;
  // Sending a large file can keep us away for seconds, and two short presses must not
  // look like one long hold. So a long gap counts for little.
  held_ += gap < kLongestGap ? gap : kLongestGap;
  if (held_ < kHold) return false;
  state_ = State::Done;
  return true;
}

}  // namespace core
