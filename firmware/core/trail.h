// Remembers the last 1 km driven, one point every 10 m. Kept in RAM only and lost at power off: no trip history.
#pragma once
#include "message.h"
#include "tuning.h"
#include "types.h"
namespace sanket {
class Trail {
 public:
  void add(double lat, double lon, bool moving);
  void clear() { count_ = 0; }
  double lengthM() const;
  // Five points at the distances in the data, in metres from (lat, lon). False and all zeros if there is no trail yet.
  bool points(double lat, double lon, Point out[kTrailPoints]) const;
 private:
  struct P { double lat, lon; };
  static constexpr int kCap = tune::kTrailLengthM / tune::kTrailStepM + 2;
  const P& at(int back) const { return pts_[(head_ - back + 2 * kCap) % kCap]; }   // 0 = newest
  P pts_[kCap] = {};
  int head_ = 0, count_ = 0;
};
}  // namespace sanket
