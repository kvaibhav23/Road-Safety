// GPS, lamp wire, seal, power cut, and the health light. Also the log ring that every target stores.
#pragma once
#include "sanket_hal.h"
#include "tuning.h"
#include "types.h"
namespace sanket {

template <int N>
class LogRing {                              // keeps the last N entries
 public:
  void add(const LogEntry& e) { e_[head_] = e; head_ = (head_ + 1) % N; if (count_ < N) count_++; }
  int count() const { return count_; }
  const LogEntry& at(int i) const { return e_[(head_ - count_ + i + N) % N]; }    // 0 = oldest
 private:
  LogEntry e_[N];
  int head_ = 0, count_ = 0;
};
constexpr int kLogKeep = 500;

class Faults {
 public:
  void begin(uint32_t now, const Config& c);
  void onTimeKnown(uint32_t nowUtc);         // first GPS time after a start
  void tick(uint32_t now, uint32_t nowUtc, bool fixFresh, bool engineRunning, float volts, bool lampsIdle, Hal& hal);
  bool gps() const { return gps_; }
  bool lampLeft() const { return lampL_; }
  bool lampRight() const { return lampR_; }
  bool sealOpen() const { return seal_; }
  bool powerCut() const { return power_; }
  bool powerHistoryBad(uint32_t nowUtc) const;
  bool any(uint32_t nowUtc) const { return gps_ || lampL_ || lampR_ || seal_ || power_ || powerHistoryBad(nowUtc); }
  void selfTestPassed() { longCut_ = false; cuts_ = 0; }
  LogCode take();                            // next event to write to the log
 private:
  void push(LogCode c) { if (n_ < 8) ev_[n_++] = c; }
  void history(const LogEntry& e);
  bool gps_ = false, lampL_ = false, lampR_ = false, seal_ = false, power_ = false, longCut_ = false, pending_ = false;
  bool sealT_ = false, powerT_ = false, lT_ = false, rT_ = false, noFix_ = false, started_ = false;
  uint32_t sealMs_ = 0, powerMs_ = 0, lMs_ = 0, rMs_ = 0, noFixMs_ = 0, pendingUtc_ = 0, bootMs_ = 0;
  uint32_t cutUtc_[tune::kCutsPerWeek + 1] = {0};
  int cuts_ = 0, n_ = 0;
  LogCode ev_[8] = {};
};
}  // namespace sanket
