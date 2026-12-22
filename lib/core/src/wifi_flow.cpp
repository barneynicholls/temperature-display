#include "wifi_flow.h"

namespace core {

constexpr uint32_t WifiFlow::kConnectTimeout;
constexpr uint32_t WifiFlow::kScanTimeout;
constexpr uint32_t WifiFlow::kSettle;
constexpr uint32_t WifiFlow::kDropGrace;
constexpr uint32_t WifiFlow::kRetryInterval;
constexpr uint32_t WifiFlow::kFailedHold;
constexpr uint32_t WifiFlow::kPortalLinger;

void WifiFlow::enter(WifiState s, uint32_t now) {
  state_ = s;
  since_ = now;
}

void WifiFlow::connect(bool isNew, uint32_t now) {
  new_ = isNew;
  step_ = Step::Start;
  enter(WifiState::Connecting, now);
}

void WifiFlow::begin(bool hasSaved, uint32_t now) {
  saved_ = hasSaved;
  if (hasSaved) {
    connect(false, now);
  } else {
    portal_ = true;
    enter(WifiState::Setup, now);
  }
}

void WifiFlow::submit(uint32_t now) { connect(true, now); }

WifiFlow::Action WifiFlow::joinCandidate(uint8_t index, uint32_t now) {
  candidate_ = index;
  step_ = Step::Joining;
  since_ = now;
  return Action::JoinSaved;
}

WifiFlow::Action WifiFlow::updateConnecting(uint32_t now, const Inputs& in) {
  uint32_t elapsed = now - since_;
  switch (step_) {
    case Step::Start:
      since_ = now;
      step_ = new_ ? Step::Joining : Step::Scanning;
      return new_ ? Action::JoinNew : Action::Scan;

    case Step::Scanning:
      if (!in.scanDone && elapsed < kScanTimeout) return Action::None;
      candidates_ = in.scanDone ? in.candidates : 0;
      if (candidates_ > 0) return joinCandidate(0, now);
      break;

    case Step::Joining:
      if (elapsed < kSettle) return Action::None;
      if (in.linkUp) {
        newlyJoined_ = new_;
        lastUp_ = now;
        enter(WifiState::Connected, now);
        if (!new_) return Action::None;
        new_ = false;
        saved_ = true;
        return Action::Save;
      }
      if (!in.rejected && elapsed < kConnectTimeout) return Action::None;
      if (new_) {
        new_ = false;
        portal_ = true;
        enter(WifiState::Failed, now);
        return Action::None;
      }
      if (candidate_ + 1 < candidates_ && !in.portalInUse) {
        return joinCandidate(candidate_ + 1, now);
      }
      break;
  }
  portal_ = true;
  enter(WifiState::Offline, now);
  return Action::None;
}

WifiFlow::Action WifiFlow::update(uint32_t now, const Inputs& in) {
  switch (state_) {
    case WifiState::Setup:
      break;
    case WifiState::Connecting:
      return updateConnecting(now, in);
    case WifiState::Connected:
      if (in.linkUp) {
        lastUp_ = now;
        if (portal_ && now - since_ >= kPortalLinger) portal_ = false;
      } else if (now - lastUp_ >= kDropGrace) {
        connect(false, now);
      }
      break;
    case WifiState::Failed:
      if (saved_ && !in.portalInUse && now - since_ >= kFailedHold) connect(false, now);
      break;
    case WifiState::Offline:
      if (!in.portalInUse && now - since_ >= kRetryInterval) connect(false, now);
      break;
  }
  return Action::None;
}

uint8_t joinOrder(const int8_t* rssi, const bool* hidden, uint8_t count, uint8_t* out) {
  uint8_t n = 0;
  for (uint8_t i = 0; i < count; ++i) {
    if (rssi[i] == 0) continue;
    uint8_t at = n++;
    for (; at > 0 && rssi[out[at - 1]] < rssi[i]; --at) out[at] = out[at - 1];
    out[at] = i;
  }
  for (uint8_t i = 0; i < count; ++i) {
    if (rssi[i] == 0 && hidden[i]) out[n++] = i;
  }
  return n;
}

}  // namespace core
