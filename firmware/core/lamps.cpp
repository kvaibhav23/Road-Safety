#include "lamps.h"
#include "constants.h"
#include "tuning.h"
namespace sanket {
float Lamps::cutoffVolts(bool is24, const Config& c) {
  if (is24) return float(k::battery::lamp_cutoff_24v);
  return float(c.vclass == VClass::TWO_WHEELER ? k::battery::lamp_cutoff_12v_two_wheeler : k::battery::lamp_cutoff_12v);
}

void Lamps::direct(bool l, bool r, Hal& hal) {
  if (l != l_ || r != r_) { l_ = l; r_ = r; hal.lamps(l, r); }
}

void Lamps::allOff(Hal& hal) { direct(false, false, hal); blinking_ = false; }

void Lamps::tick(uint32_t now, bool want, uint32_t sinceMs, float volts, bool engineRunning, bool is24, Hal& hal, const Config& c) {
  const float cut = cutoffVolts(is24, c);
  // Battery: leave enough to start the engine again
  if (volts < cut) {
    if (!lowTiming_) { lowTiming_ = true; lowMs_ = now; }
    if (!low_ && now - lowMs_ >= tune::kSettleMs) { low_ = true; lowEvent_ = true; }
  } else {
    lowTiming_ = false;
    if (low_ && (engineRunning || (!want && volts > cut + tune::kRecoverV))) low_ = false;
  }
  if (c.vclass == VClass::TWO_WHEELER && want && now - sinceMs >= uint32_t(k::lamps::two_wheeler_max_blink_s) * 1000) want = false;
  if (low_) want = false;

  if (c.lampMode == LampMode::DIRECT) {
    if (want && !blinking_) { blinking_ = true; startMs_ = now; }
    if (!want) { allOff(hal); return; }
    const uint32_t period = 60000 / k::lamps::flashes_per_minute;
    const bool on = (now - startMs_) % period < uint32_t(period * k::lamps::duty);
    direct(on, on, hal);
    return;
  }

  // HAZ_PULSE: press the car's own hazard button electrically and watch the lamp wires to see that it worked
  const LampSense s = hal.lampSense();
  if (s.left == SideSense::ON && s.right == SideSense::ON) { hazSeen_ = true; seenMs_ = now; }
  if (hazSeen_ && now - seenMs_ > tune::kHazConfirmMs) hazSeen_ = false;
  blinking_ = hazSeen_ && hazWe_;
  l_ = r_ = hazSeen_ && now - seenMs_ < 40;
  if (want && !hazWe_ && !hazSeen_) { hazWe_ = true; tries_ = 0; hazMs_ = now - tune::kHazConfirmMs - 1; }
  if (!hazWe_) return;                                                              // driver's own hazard switch: leave it alone
  if (now - hazMs_ <= tune::kHazConfirmMs + 500) return;                            // wait and look first
  if (want == hazSeen_) { tries_ = 0; if (!want) hazWe_ = false; return; }
  if (tries_ >= tune::kHazTries) { if (!want) hazWe_ = false; return; }
  hal.hazardPulse();
  pulses_++; tries_++; hazMs_ = now;
}
}  // namespace sanket
