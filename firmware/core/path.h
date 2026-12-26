// "Is that vehicle ahead of me, on my path, and how far along it?"  Must match path_check in reference/sanket_ref.py.
#pragma once
#include "types.h"
namespace sanket {
struct PathResult {
  bool onPath = false;       // all of the checks below passed
  double distanceM = 0;      // along the path
  double lateralM = 0;       // how far I am from the path
  double headingDiffDeg = 0;
  bool passed = false;       // nearest point is the vehicle itself: I am level with it or beyond
};
// me: my position in metres from the other vehicle. trail: its five trail points, also from the vehicle.
PathResult pathCheck(const Point trail[5], Point me, double myHeadingDeg);
// Simple rule for a sender that has no trail yet.
PathResult straightCheck(Point me, double myHeadingDeg, double otherHeadingDeg);
}  // namespace sanket
