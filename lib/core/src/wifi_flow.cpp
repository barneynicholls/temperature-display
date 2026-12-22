#include "wifi_flow.h"

namespace core {

constexpr uint32_t WifiFlow::kConnectTimeout;
constexpr uint32_t WifiFlow::kDropGrace;
constexpr uint32_t WifiFlow::kRetryInterval;
constexpr uint32_t WifiFlow::kPortalLinger;

void WifiFlow::enter(WifiState s, uint32_t now) {
  state_ = s;
  since_ = now;
}

void WifiFlow::begin(bool hasSavedNetwork, uint32_t now) {
  saved_ = hasSavedNetwork;
  portal_ = !hasSavedNetwork;
  joinPending_ = hasSavedNetwork;
  enter(hasSavedNetwork ? WifiState::Connecting : WifiState::Setup, now);
}

void WifiFlow::submit(uint32_t now) {
  candidate_ = true;
  joinPending_ = true;
  enter(WifiState::Connecting, now);
}

void WifiFlow::forget(uint32_t now) {
  saved_ = false;
  candidate_ = false;
  joinPending_ = false;
  portal_ = true;
  enter(WifiState::Setup, now);
}

WifiFlow::Actions WifiFlow::update(uint32_t now, bool linkUp, bool rejected, bool portalInUse) {
  Actions actions;
  if (joinPending_) {
    // The link status still describes the previous network, so ignore it this time.
    joinPending_ = false;
    since_ = now;
    actions.join = true;
    return actions;
  }

  switch (state_) {
    case WifiState::Setup:
      break;

    case WifiState::Connecting:
      if (linkUp) {
        newlyJoined_ = candidate_;
        if (candidate_) {
          candidate_ = false;
          saved_ = true;
          actions.saveNetwork = true;
        }
        lastUp_ = now;
        enter(WifiState::Connected, now);
      } else if (rejected || now - since_ >= kConnectTimeout) {
        portal_ = true;
        if (candidate_) {
          candidate_ = false;
          actions.restoreNetwork = true;
          enter(WifiState::Failed, now);
        } else {
          enter(WifiState::Offline, now);
        }
      }
      break;

    case WifiState::Connected:
      if (linkUp) {
        lastUp_ = now;
        if (portal_ && now - since_ >= kPortalLinger) portal_ = false;
      } else if (now - lastUp_ >= kDropGrace) {
        joinPending_ = true;
        enter(WifiState::Connecting, now);
      }
      break;

    case WifiState::Failed:
    case WifiState::Offline:
      if (saved_ && !portalInUse && now - since_ >= kRetryInterval) {
        joinPending_ = true;
        enter(WifiState::Connecting, now);
      }
      break;
  }
  return actions;
}

}  // namespace core
