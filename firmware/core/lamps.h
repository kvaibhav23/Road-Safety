// Hazard lamps: flash timing, the two wiring modes, battery cut-off.
#pragma once
#include "sanket_hal.h"
#include "types.h"
namespace sanket {
class Lamps {
 public:
  // want: my vehicle is stopped long enough (or braked very hard). sinceMs: when this stop began.
  void tick(uint32_t now, bool want, uint32_t sinceMs, float volts, bool engineRunning, bool is24, Hal& hal, const Config& c);
  void allOff(Hal& hal);
  void direct(bool l, bool r, Hal& hal);         // used by the self-test
  bool blinking() const { return blinking_; }
  bool left() const { return l_; }
  bool right() const { return r_; }
  bool lowBattery() const { return low_; }
  bool takeLowEvent() { bool v = lowEvent_; lowEvent_ = false; return v; }
  uint32_t hazardPulses() const { return pulses_; }
  static float cutoffVolts(bool is24, const Config& c);
 private:
  bool blinking_ = false, l_ = false, r_ = false, low_ = false, lowEvent_ = false, lowTiming_ = false;
  bool hazWe_ = false, hazSeen_ = false;           // did we switch the car's own flasher on, and is it blinking
  int tries_ = 0;
  uint32_t startMs_ = 0, lowMs_ = 0, hazMs_ = 0, seenMs_ = 0, pulses_ = 0;
};
}  // namespace sanket
