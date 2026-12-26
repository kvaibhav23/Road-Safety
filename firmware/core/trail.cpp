#include "trail.h"
#include "geo.h"
namespace sanket {
void Trail::add(double lat, double lon, bool moving) {
  if (count_) {
    const double d = dist({0, 0}, toLocal(at(0).lat, at(0).lon, lat, lon));
    if (d > tune::kTrailJumpM) count_ = 0;                       // GPS jumped: the old trail is not ours any more
    else if (!moving || d < tune::kTrailStepM) return;           // drift while standing is not travel
  }
  head_ = (head_ + 1) % kCap;
  pts_[head_] = {lat, lon};
  if (count_ < kCap) count_++;
}

double Trail::lengthM() const {
  double s = 0;
  for (int i = 1; i < count_; i++) s += dist({0, 0}, toLocal(at(i - 1).lat, at(i - 1).lon, at(i).lat, at(i).lon));
  return s;
}

bool Trail::points(double lat, double lon, Point out[kTrailPoints]) const {
  for (int i = 0; i < kTrailPoints; i++) out[i] = {0, 0};
  Point a{0, 0}, from{0, 0};
  double done = 0;
  int idx = 0;
  for (int i = 0; i < count_ && idx < kTrailPoints; i++) {
    const Point b = toLocal(lat, lon, at(i).lat, at(i).lon);
    const double d = dist(a, b);
    while (idx < kTrailPoints && d > 0 && done + d >= k::trail::distances_m[idx]) {
      const double f = (k::trail::distances_m[idx] - done) / d;
      out[idx++] = {a.e + (b.e - a.e) * f, a.n + (b.n - a.n) * f};
    }
    done += d;
    if (d > 0) from = a;
    a = b;
  }
  if (done < tune::kTrailMinM) { for (int i = 0; i < kTrailPoints; i++) out[i] = {0, 0}; return false; }
  // Not driven far enough yet: carry on straight from the oldest part we know
  const double d = dist(from, a);
  for (; idx < kTrailPoints; idx++) {
    const double more = d > 0 ? (k::trail::distances_m[idx] - done) / d : 0;
    out[idx] = {a.e + (a.e - from.e) * more, a.n + (a.n - from.n) * more};
  }
  return true;
}
}  // namespace sanket
