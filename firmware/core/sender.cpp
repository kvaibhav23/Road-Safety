#include "sender.h"
namespace sanket {
uint32_t Sender::random(uint32_t lo, uint32_t hi) {
  rng_ ^= rng_ << 13; rng_ ^= rng_ >> 17; rng_ ^= rng_ << 5;
  return lo + rng_ % (hi - lo + 1);
}

void Sender::setActive(bool on, uint32_t now) {
  if (on && !active_) { burst_ = 0; nextMs_ = now; }
  active_ = on;
}

bool Sender::dutyOk(uint32_t now) const {
  // times_ holds as many sends as fit in the window: a new one is allowed once the oldest has left it
  return count_ < kMaxTx || now - times_[head_] >= uint32_t(k::radio::duty_window_s) * 1000;
}

double Sender::dutyUsed(uint32_t now) const {
  int n = 0;
  for (int i = 0; i < count_; i++) if (now - times_[i] < uint32_t(k::radio::duty_window_s) * 1000) n++;
  return n * k::radio::airtime_ms / (k::radio::duty_window_s * 1000.0);
}

Sender::Go Sender::poll(uint32_t now, bool quiet, bool (*busy)(void*), void* ctx) {
  if (extra_ && now - extraMs_ > 2000) extra_ = false;                   // too late to be useful
  const bool periodic = active_ && int32_t(now - nextMs_) >= 0;
  if (!periodic && !extra_) { waiting_ = false; return Go::NO; }
  if (periodic && !extra_ && quiet) {
    quietSkips++;
    burst_ = tune::kBurstCount;
    nextMs_ = now + random(800, 1200);                                    // look again in about a second
    return Go::NO;
  }
  if (!dutyOk(now)) {
    if (!blockedNoted_) { dutyBlocked++; blockedNoted_ = true; }
    return Go::NO;
  }
  if (waiting_ && int32_t(now - waitMs_) < 0) return Go::NO;
  if (k::radio::listen_before_talk && busy(ctx)) {
    busyWaits++;
    waiting_ = true;
    waitMs_ = now + random(tune::kBusyMinMs, tune::kBusyMaxMs);
    return Go::NO;
  }
  waiting_ = false;
  return extra_ ? Go::EXTRA : Go::PERIODIC;
}

void Sender::sent(uint32_t now) {
  times_[head_] = now;
  head_ = (head_ + 1) % kMaxTx;
  if (count_ < kMaxTx) count_++;
  blockedNoted_ = false;
  if (extra_) { extra_ = false; return; }
  if (++burst_ < tune::kBurstCount) { nextMs_ = now + tune::kBurstGapMs; return; }
  const uint32_t p = uint32_t(k::radio::period_s * 1000), j = uint32_t(p * k::radio::jitter);
  nextMs_ = now + random(p - j, p + j);
}
}  // namespace sanket
