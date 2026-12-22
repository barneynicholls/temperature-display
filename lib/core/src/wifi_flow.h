#pragma once
#include <stdint.h>

namespace core {

enum class WifiState {
  Setup,       // no saved networks, access point open
  Connecting,  // looking for or trying a network
  Connected,
  Failed,   // the network just entered did not work, access point open
  Offline,  // no saved network can be reached, access point open between tries
};

constexpr uint8_t kMaxNetworks = 8;

// Decides when to look for networks, which to join, and when to open the access
// point. It makes no radio calls, so it can be tested on a computer. Times are in
// milliseconds and may wrap.
class WifiFlow {
 public:
  static constexpr uint32_t kConnectTimeout = 20000;
  static constexpr uint32_t kScanTimeout = 10000;
  static constexpr uint32_t kSettle = 1000;         // the radio still reports the last network
  static constexpr uint32_t kDropGrace = 60000;     // let the radio rejoin by itself first
  static constexpr uint32_t kRetryInterval = 60000;
  static constexpr uint32_t kFailedHold = 10000;    // before going back to a saved network
  static constexpr uint32_t kPortalLinger = 60000;  // lets the setup page show the new address

  struct Inputs {
    bool linkUp;         // joined with an address
    bool rejected;       // the radio reports a definite failure
    bool portalInUse;    // someone is on the access point, which a retry would disturb
    bool scanDone;
    uint8_t candidates;  // saved networks worth trying, once the scan is done
  };

  enum class Action {
    None,
    Scan,       // look for saved networks
    JoinNew,    // join the network that was just entered
    JoinSaved,  // join saved candidate number candidate()
    Save,       // the entered network works
  };

  void begin(bool hasSaved, uint32_t now);
  // A network was picked or entered on a page.
  void submit(uint32_t now);
  Action update(uint32_t now, const Inputs& in);

  WifiState state() const { return state_; }
  uint8_t candidate() const { return candidate_; }
  uint8_t candidates() const { return candidates_; }
  bool joining() const { return state_ == WifiState::Connecting && step_ == Step::Joining; }
  bool portalOpen() const { return portal_; }
  // True while trying a network that was just picked, rather than choosing a saved one.
  bool joiningNew() const { return state_ == WifiState::Connecting && new_; }
  // True for a minute after a picked network has worked.
  bool justSetUp(uint32_t now) const {
    return state_ == WifiState::Connected && newlyJoined_ && now - since_ < kPortalLinger;
  }
  uint32_t inState(uint32_t now) const { return now - since_; }

 private:
  enum class Step { Start, Scanning, Joining };

  void enter(WifiState s, uint32_t now);
  void connect(bool isNew, uint32_t now);
  Action updateConnecting(uint32_t now, const Inputs& in);
  Action joinCandidate(uint8_t index, uint32_t now);

  WifiState state_ = WifiState::Setup;
  Step step_ = Step::Start;
  uint32_t since_ = 0;
  uint32_t lastUp_ = 0;
  uint8_t candidate_ = 0;
  uint8_t candidates_ = 0;
  bool saved_ = false;
  bool new_ = false;
  bool newlyJoined_ = false;
  bool portal_ = false;
};

// Orders saved networks for joining: those in range by signal, then hidden ones,
// which a scan cannot see. rssi is 0 for a network that was not found. Writes
// indexes to out and returns how many.
uint8_t joinOrder(const int8_t* rssi, const bool* hidden, uint8_t count, uint8_t* out);

}  // namespace core
