#include "path.h"
#include <cmath>
#include "constants.h"
#include "geo.h"
namespace sanket {
namespace {
constexpr double kStep = 5.0;
double floor1e6(double v) { return v > 1e-6 ? v : 1e-6; }
Point mix(Point p, Point q, double t0, double t1, double t) {
  const double a = (t1 - t) / (t1 - t0), b = (t - t0) / (t1 - t0);
  return {p.e * a + q.e * b, p.n * a + q.n * b};
}
}  // namespace

PathResult pathCheck(const Point trail[5], Point me, double myHeadingDeg) {
  // Catmull-Rom curve with knots by chord length through: mirrored start, vehicle, five points, continued bend
  Point P[8];
  P[1] = {0, 0};
  for (int i = 0; i < 5; i++) P[2 + i] = trail[i];
  P[0] = {2 * P[1].e - P[2].e, 2 * P[1].n - P[2].n};
  const Point a = P[4], b = P[5], c = P[6];
  const double h1 = dist(a, b), h2 = dist(b, c);
  const double last = std::atan2(c.n - b.n, c.e - b.e);
  double turn = std::fmod(last - std::atan2(b.n - a.n, b.e - a.e) + kPi, 2 * kPi);
  if (turn < 0) turn += 2 * kPi;
  turn -= kPi;
  const double ang = last + turn * h2 / floor1e6((h1 + h2) / 2);
  P[7] = {c.e + h2 * std::cos(ang), c.n + h2 * std::sin(ang)};
  double T[8] = {0};
  for (int i = 1; i < 8; i++) T[i] = T[i - 1] + floor1e6(dist(P[i - 1], P[i]));

  // Walk the curve once, keeping only the nearest point and its two neighbours
  Point prev{}, bestPrev{}, best{}, bestNext{};
  double along = 0, bestD2 = 1e300, bestAlong = 0;
  int idx = 0, bestIdx = -1;
  bool wantNext = false;
  for (int i = 1; i < 6; i++) {
    int n = int((T[i + 1] - T[i]) / kStep);
    if (n < 1) n = 1;
    const int stop = n + (i == 5 ? 1 : 0);
    for (int s = 0; s < stop; s++, idx++) {
      const double t = T[i] + (T[i + 1] - T[i]) * s / n;
      Point A[3], B[2];
      for (int j = 0; j < 3; j++) A[j] = mix(P[i + j - 1], P[i + j], T[i + j - 1], T[i + j], t);
      for (int j = 0; j < 2; j++) B[j] = mix(A[j], A[j + 1], T[i + j - 1], T[i + j + 1], t);
      const Point p = mix(B[0], B[1], T[i], T[i + 1], t);
      if (idx) along += dist(p, prev);
      if (wantNext) { bestNext = p; wantNext = false; }
      const double d2 = (p.e - me.e) * (p.e - me.e) + (p.n - me.n) * (p.n - me.n);
      if (d2 < bestD2) { bestD2 = d2; bestIdx = idx; bestAlong = along; best = p; bestPrev = prev; bestNext = p; wantNext = true; }
      prev = p;
    }
  }
  PathResult r;
  r.lateralM = std::sqrt(bestD2);
  r.distanceM = bestAlong;
  if (bestIdx == 0) bestPrev = best;
  const double road = std::atan2(bestPrev.e - bestNext.e, bestPrev.n - bestNext.n) * 180.0 / kPi;   // compass direction of travel
  r.headingDiffDeg = std::fabs(wrap180(road - myHeadingDeg));
  r.passed = bestIdx == 0;
  const bool atEnd = bestIdx == 0 || bestIdx == idx - 1;
  r.onPath = !atEnd && r.lateralM <= k::alert::lateral_limit_m && r.headingDiffDeg <= k::alert::heading_limit_deg;
  return r;
}

PathResult straightCheck(Point me, double myHeadingDeg, double otherHeadingDeg) {
  const double h = myHeadingDeg * kPi / 180.0, fe = std::sin(h), fn = std::cos(h);
  PathResult r;
  r.distanceM = -me.e * fe - me.n * fn;                      // the other vehicle is at (0,0)
  r.lateralM = std::fabs(-me.e * fn + me.n * fe);
  r.headingDiffDeg = std::fabs(wrap180(otherHeadingDeg - myHeadingDeg));
  r.passed = r.distanceM <= 0;
  r.onPath = r.distanceM > 0 && r.lateralM <= k::alert::lateral_limit_m && r.headingDiffDeg <= k::alert::heading_limit_deg;
  return r;
}
}  // namespace sanket
