#include "faults.h"
#include "constants.h"
namespace sanket {
void Faults::history(const LogEntry& e) {
  if (e.code == LogCode::SELF_TEST_OK) { selfTestPassed(); pending_ = false; }
  if (e.code == LogCode::POWER_CUT) { pending_ = true; pendingUtc_ = e.utc; }
  if (e.code == LogCode::START && pending_) {
    pending_ = false;
    if (e.utc && pendingUtc_ && e.utc - pendingUtc_ > tune::kLongCutS) longCut_ = true;
    for (int i = tune::kCutsPerWeek; i > 0; i--) cutUtc_[i] = cutUtc_[i - 1];
    cutUtc_[0] = pendingUtc_;
    if (cuts_ <= tune::kCutsPerWeek) cuts_++;
  }
}

void Faults::begin(uint32_t now, const Config& c) {
  bootMs_ = now;
  for (size_t i = 0; i < c.storedLogCount; i++) history(c.storedLog[i]);
}

void Faults::onTimeKnown(uint32_t nowUtc) {
  if (started_) return;
  started_ = true;
  LogEntry e;
  e.code = LogCode::START; e.utc = nowUtc;
  history(e);
  push(LogCode::START);
}

bool Faults::powerHistoryBad(uint32_t nowUtc) const {
  if (longCut_) return true;
  return cuts_ > tune::kCutsPerWeek && nowUtc && nowUtc - cutUtc_[tune::kCutsPerWeek] < tune::kWeekS;    // more than 3 in a week
}

void Faults::tick(uint32_t now, uint32_t nowUtc, bool fixFresh, bool engineRunning, float volts, bool lampsIdle, Hal& hal) {
  (void)nowUtc;
  // Battery wire gone: the capacitors give a fraction of a second, so write the log at the second low reading
  if (volts < tune::kPowerCutV) {
    if (!powerT_) { powerT_ = true; powerMs_ = now; }
    else if (!power_ && now != powerMs_) { power_ = true; push(LogCode::POWER_CUT); }
  } else if (volts > tune::kPowerBackV) { powerT_ = false; power_ = false; }

  if (!hal.sealClosed()) {
    if (!sealT_) { sealT_ = true; sealMs_ = now; }
    else if (!seal_ && now - sealMs_ >= tune::kDebounceMs) { seal_ = true; push(LogCode::SEAL_OPEN); }
  } else { sealT_ = false; seal_ = false; }

  if (fixFresh) { noFix_ = false; gps_ = false; }
  else if (!engineRunning) noFix_ = false;                       // counted only while the engine runs
  else if (!noFix_) { noFix_ = true; noFixMs_ = now; }
  else if (!gps_ && now - noFixMs_ >= uint32_t(k::gps::no_fix_fault_s) * 1000) { gps_ = true; push(LogCode::GPS_LOST); }

  if (!power_ && lampsIdle) {
    const LampSense s = hal.lampSense();
    if (s.left != SideSense::OPEN) { lT_ = false; lampL_ = false; }
    else if (!lT_) { lT_ = true; lMs_ = now; }
    else if (!lampL_ && now - lMs_ >= tune::kLampFaultMs) { lampL_ = true; push(LogCode::LAMP_L_OPEN); }
    if (s.right != SideSense::OPEN) { rT_ = false; lampR_ = false; }
    else if (!rT_) { rT_ = true; rMs_ = now; }
    else if (!lampR_ && now - rMs_ >= tune::kLampFaultMs) { lampR_ = true; push(LogCode::LAMP_R_OPEN); }
  }
}

LogCode Faults::take() {
  if (!n_) return LogCode::NONE;
  const LogCode c = ev_[0];
  for (int i = 1; i < n_; i++) ev_[i - 1] = ev_[i];
  n_--;
  return c;
}
}  // namespace sanket
