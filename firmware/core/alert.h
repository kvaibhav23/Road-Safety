// Receiving side. "Should I warn my driver, about which vehicle, and how loudly?"
// This is the only place where that is decided, for the chip, the tests and the web app.
#pragma once
#include "constants.h"
#include "message.h"
#include "path.h"
#include "trail.h"
#include "tuning.h"
#include "types.h"
namespace sanket {

struct Own {                         // my own vehicle at the last GPS fix
  bool known = false;
  double lat = 0, lon = 0, speedKmh = 0, headingDeg = 0;
  uint32_t fixMs = 0;
  uint32_t utcOfDay = 0;             // now, not at the fix
};

enum class Reject : uint8_t { NONE = 0, BAD_CODE, BAD_VERSION, TOO_OLD, OWN, IMPOSSIBLE };
enum { CHECK_GENUINE = 0, CHECK_POSSIBLE, CHECK_PATH, CHECK_SPEED, CHECK_TIME, CHECK_COUNT };

struct Check { bool ok = false; double value = 0, limit = 0; };
struct View {                        // the five checks for one vehicle, kept so a screen can show why
  bool has = false;
  uint32_t id = 0;
  uint8_t state = 0, vclass = 0;
  Check checks[CHECK_COUNT];
  double distanceM = 0, lateralM = 0, headingDiffDeg = 0, closingKmh = 0, timeLeftS = 0, stoppingM = 0, ageS = 0;
  bool passed = false;
  int level = 0;                     // 0 silent, 1 first voice, 2 louder
};

double stoppingDistanceM(double kmh);
int alertLevel(double distanceM, double myKmh, double otherKmh);    // same as alert_level in reference/sanket_ref.py

class Alert {
 public:
  // Takes one received packet. fromBehind is set when a vehicle on my own trail says it is alerting because of me.
  Reject receive(const uint8_t* p, size_t n, int rssi, uint32_t now, const uint8_t key[32], uint32_t myId, const Own& me, bool meStopped, const Trail& trail,
                 bool& fromBehind);
  void update(uint32_t now, const Own& me);      // on every GPS fix and every accepted message
  void tick(uint32_t now, const Own& me);        // GPS lost during an alert, repeat timer
  // Queue rule: a stopped or slow vehicle behind me on my own trail was heard lately
  bool queueQuiet(uint32_t now, const Own& me, const Trail& trail) const;

  bool active() const { return active_; }
  int level() const { return level_; }
  Clip clip() const { return level_ >= 2 ? Clip::BRAKE_NOW : slowTarget_ ? Clip::SLOW_AHEAD : Clip::STOPPED_AHEAD; }
  bool takeVoice() { bool v = voice_; voice_ = false; return v; }      // time to speak now
  bool takeLoud() { bool v = loud_; loud_ = false; return v; }         // just reached the 8 s level: tell the vehicle ahead
  const View& view() const { return view_; }
  int peers(uint32_t now) const;

 private:
  struct Peer { bool used = false; Message m; uint32_t rxMs = 0, behindMs = 0; double ageS = 0; int rssi = 0; bool warnedBehind = false; };
  View look(const Peer& p, uint32_t now, const Own& me) const;
  void raise(int level, uint32_t now);
  void clear();
  Peer peers_[tune::kPeers];
  View view_;
  bool active_ = false, voice_ = false, loud_ = false, slowTarget_ = false;
  int level_ = 0, misses_ = 0;
  uint32_t target_ = 0, voiceMs_ = 0;
};
}  // namespace sanket
