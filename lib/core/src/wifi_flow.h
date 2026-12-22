#pragma once
#include <stdint.h>

namespace core {

enum class WifiState {
  Setup,       // no saved network, access point open
  Connecting,  // trying a network
  Connected,
  Failed,   // the network just entered on the setup page did not work, access point open
  Offline,  // the saved network cannot be reached, access point open between retries
};

// Decides when to join, when to open the access point and when to save. It
// makes no radio calls, so it can be tested on a computer. Times are in
// milliseconds and may wrap.
class WifiFlow {
 public:
  static constexpr uint32_t kConnectTimeout = 20000;
  static constexpr uint32_t kDropGrace = 60000;      // let the radio rejoin by itself first
  static constexpr uint32_t kRetryInterval = 120000;
  static constexpr uint32_t kPortalLinger = 60000;   // lets the setup page show the new address

  struct Actions {
    bool join = false;           // start joining the current network
    bool saveNetwork = false;    // the entered network works, so store it
    bool restoreNetwork = false; // the entered network failed, so go back to the stored one
  };

  void begin(bool hasSavedNetwork, uint32_t now);
  // A network was entered on the setup page.
  void submit(uint32_t now);
  // The saved network was erased.
  void forget(uint32_t now);
  // linkUp: joined with an address. rejected: the radio reports a definite failure.
  // portalInUse: someone is on the access point, which a retry would disturb.
  Actions update(uint32_t now, bool linkUp, bool rejected, bool portalInUse);

  WifiState state() const { return state_; }
  bool portalOpen() const { return portal_; }
  // True while trying a network that was just entered, rather than the saved one.
  bool joiningNew() const { return state_ == WifiState::Connecting && candidate_; }
  // True for a minute after a newly entered network has worked.
  bool justSetUp(uint32_t now) const {
    return state_ == WifiState::Connected && newlyJoined_ && now - since_ < kPortalLinger;
  }
  uint32_t inState(uint32_t now) const { return now - since_; }

 private:
  void enter(WifiState s, uint32_t now);

  WifiState state_ = WifiState::Setup;
  uint32_t since_ = 0;
  uint32_t lastUp_ = 0;
  bool saved_ = false;
  bool candidate_ = false;
  bool newlyJoined_ = false;
  bool portal_ = false;
  bool joinPending_ = false;
};

}  // namespace core
