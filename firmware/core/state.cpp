#include "state.h"
#include "constants.h"
#include "geo.h"
#include "tuning.h"
namespace sanket {
namespace {
constexpr double kSafeLeaveExtraM = 20;     // GPS drift at the edge must not switch SAFE on and off
bool slowClass(const Config& c) { return (k::slow_class_mask >> int(c.vclass)) & 1; }
}  // namespace

bool VehicleState::nearSafePlace(const Fix& f, const Config& c) const {
  const double r = k::detect::safe_place_radius_m + (state_ == State::SAFE || state_ == State::SLEEP ? kSafeLeaveExtraM : 0);
  const double latSpan = r / kMetresPerDeg;
  for (size_t i = 0; i < c.safePlaceCount; i++) {
    const double la = c.safePlaces[i].lat7 / 1e7, lo = c.safePlaces[i].lon7 / 1e7;
    if (la > f.lat + latSpan || la < f.lat - latSpan) continue;
    if (dist({0, 0}, toLocal(la, lo, f.lat, f.lon)) <= r) return true;
  }
  return false;
}

MsgState VehicleState::msgState() const {
  if (parkedQuiet_) return MsgState::NONE;
  switch (state_) {
    case State::SLOW: return MsgState::SLOW;
    case State::STOPPED: return MsgState::STOPPED;
    case State::POSSIBLE_BREAKDOWN: return MsgState::POSSIBLE_BREAKDOWN;
    case State::DRIVING: return brakeTell_ ? MsgState::SLOW : MsgState::NONE;
    default: return MsgState::NONE;
  }
}

void VehicleState::onFix(const Fix& f, const Config& c) {
  if (!f.valid || !gpsAwake()) return;
  const double v = f.speedKmh;
  const uint32_t t = f.ms;
  // hard braking, from the change in speed between two fixes
  if (haveSpeed_ && t != lastMs_ && t - lastMs_ < 2500) {
    const double decel = (lastSpeed_ - v) / 3.6 / ((t - lastMs_) / 1000.0);
    if (decel > k::detect::hard_brake_ms2) { hardSeen_ = true; hardMs_ = t; brakeTell_ = highway_; }
  }
  if (brakeTell_ && t - hardMs_ > tune::kBrakeTellMs) brakeTell_ = false;
  if (hardSeen_ && t - hardMs_ > 2000) hardSeen_ = false;
  if (hardSeen_ && v < k::detect::slow_speed_kmh) hardBrake_ = true;
  if (hardBrake_ && (v >= k::detect::slow_speed_kmh || (v >= k::detect::stopped_speed_kmh && t - hardMs_ > 5000))) hardBrake_ = false;
  haveSpeed_ = true; lastSpeed_ = v; lastMs_ = t;

  if (v > k::detect::highway_speed_kmh) { highway_ = true; highwayMs_ = t; }
  if (highway_ && t - highwayMs_ > uint32_t(k::detect::highway_memory_s) * 1000) highway_ = false;
  if (v < k::detect::slow_speed_kmh) { if (!slow_) { slow_ = true; slowSince_ = t; } } else slow_ = false;
  if (v > k::detect::move_off_speed_kmh) { if (!fast_) { fast_ = true; fastSince_ = t; } } else fast_ = false;
  movingFixes_ = v >= k::detect::stopped_speed_kmh ? movingFixes_ + 1 : 0;

  if (nearSafePlace(f, c)) {
    if (state_ != State::SLEEP) state_ = State::SAFE;
    return;
  }
  if (state_ == State::SAFE || state_ == State::SLEEP) state_ = State::DRIVING;

  if (state_ != State::DRIVING && fast_ && t - fastSince_ + tune::kFixJitterMs >= uint32_t(k::detect::move_off_hold_s) * 1000) state_ = State::DRIVING;
  if (state_ == State::DRIVING && slow_ && t - slowSince_ + tune::kFixJitterMs >= uint32_t(k::detect::slow_hold_s) * 1000 && (highway_ || slowClass(c))) state_ = State::SLOW;
  if (state_ == State::SLOW && v < k::detect::stopped_speed_kmh) { state_ = State::STOPPED; stoppedAt_ = t; }
  // Creeping forward again: back to SLOW, so the lamps never blink while moving
  if (stopped() && movingFixes_ >= 2) state_ = State::SLOW;
}

void VehicleState::tick(uint32_t now, bool engineRunning, const Config& c) {
  if (engineRunning) engineOff_ = false;
  else if (!engineOff_) { engineOff_ = true; engineOffMs_ = now; }
  if (state_ == State::STOPPED && now - stoppedAt_ >= uint32_t(k::detect::possible_breakdown_s) * 1000) state_ = State::POSSIBLE_BREAKDOWN;
  parkedQuiet_ = slowClass(c) && stopped() && engineOff_ && now - engineOffMs_ >= uint32_t(k::detect::slow_class_sleep_s) * 1000;
  if (state_ == State::SAFE && engineOff_ && now - engineOffMs_ >= tune::kSleepAfterMs) { state_ = State::SLEEP; sleepMs_ = now; looking_ = false; }
  if (state_ == State::SLEEP) {
    if (engineRunning) state_ = State::SAFE;
    else if (!looking_ && now - sleepMs_ >= tune::kSleepCheckMs) { looking_ = true; sleepMs_ = now; }
    else if (looking_ && now - sleepMs_ >= tune::kSleepLookMs) { looking_ = false; sleepMs_ = now; }
  }
}
}  // namespace sanket
