// When to transmit: start-up burst, period with jitter, listen first, duty limit.
#pragma once
#include "constants.h"
#include "tuning.h"
#include "types.h"
namespace sanket {
class Sender {
 public:
  void seed(uint32_t s) { rng_ = s ? s : 1; }
  uint32_t random(uint32_t lo, uint32_t hi);        // lo..hi inclusive
  void setActive(bool on, uint32_t now);
  void requestExtra(uint32_t now) { extra_ = true; extraMs_ = now; }        // the one ALERTING message
  bool due(uint32_t now) const { return active_ && int32_t(now - nextMs_) >= 0; }
  enum class Go { NO, PERIODIC, EXTRA };
  // quiet: the queue rule says someone behind me speaks for all
  Go poll(uint32_t now, bool quiet, bool (*busy)(void*), void* ctx);
  void sent(uint32_t now);
  double dutyUsed(uint32_t now) const;              // share of the window, 0.01 = limit
  uint32_t busyWaits = 0, dutyBlocked = 0, quietSkips = 0;
 private:
  bool dutyOk(uint32_t now) const;
  int sentInWindow(uint32_t now) const;
  uint32_t periodMs(uint32_t now) const;
  static constexpr double kLimit = k::radio::duty_limit < tune::kDutyLimit ? k::radio::duty_limit : tune::kDutyLimit;
  static constexpr int kMaxTx = int(kLimit * k::radio::duty_window_s * 1000 / k::radio::airtime_ms);
  uint32_t times_[kMaxTx] = {0};                    // send times inside the window
  int head_ = 0, count_ = 0, burst_ = 0;
  bool active_ = false, extra_ = false, waiting_ = false, blockedNoted_ = false;
  uint32_t nextMs_ = 0, extraMs_ = 0, waitMs_ = 0, rng_ = 1;
};
}  // namespace sanket
