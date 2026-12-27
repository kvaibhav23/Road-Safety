// What is my own vehicle doing? Table in spec/04-firmware.md.
#pragma once
#include "nmea.h"
#include "types.h"
namespace sanket {
class VehicleState {
 public:
  void onFix(const Fix& f, const Config& c);
  void tick(uint32_t now, bool engineRunning, const Config& c);
  State state() const { return state_; }
  MsgState msgState() const;                       // NONE when nothing should be sent
  bool stopped() const { return state_ == State::STOPPED || state_ == State::POSSIBLE_BREAKDOWN; }
  uint32_t stoppedMs() const { return stoppedAt_; }
  bool hardBrake() const { return hardBrake_; }     // braked hard to walking speed: blink at once
  bool gpsAwake() const { return state_ != State::SLEEP || looking_; }
  bool parkedQuiet() const { return parkedQuiet_; } // slow class, parked a long time with the engine off
 private:
  bool nearSafePlace(const Fix& f, const Config& c) const;
  State state_ = State::DRIVING;
  bool haveSpeed_ = false, slow_ = false, fast_ = false, highway_ = false, hardBrake_ = false, hardSeen_ = false, brakeTell_ = false;
  bool engineOff_ = false, looking_ = false, parkedQuiet_ = false;
  int movingFixes_ = 0;
  double lastSpeed_ = 0;
  uint32_t lastMs_ = 0, slowSince_ = 0, fastSince_ = 0, highwayMs_ = 0, stoppedAt_ = 0, hardMs_ = 0, engineOffMs_ = 0, sleepMs_ = 0;
};
}  // namespace sanket
