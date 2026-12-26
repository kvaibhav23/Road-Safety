#include "geo.h"
#include <cmath>
namespace sanket {
double wrap180(double d) {
  d = std::fmod(d + 180.0, 360.0);
  if (d < 0) d += 360.0;
  return d - 180.0;
}
Point toLocal(double lat0, double lon0, double lat, double lon) {
  return {(lon - lon0) * kMetresPerDeg * std::cos(lat0 * kPi / 180.0), (lat - lat0) * kMetresPerDeg};
}
double dist(Point a, Point b) { return std::sqrt((a.e - b.e) * (a.e - b.e) + (a.n - b.n) * (a.n - b.n)); }
}  // namespace sanket
