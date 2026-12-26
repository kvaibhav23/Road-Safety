#pragma once
#include "types.h"
namespace sanket {
constexpr double kMetresPerDeg = 111319.49;
constexpr double kPi = 3.14159265358979323846;
double wrap180(double deg);                                                     // to -180 .. 180
Point toLocal(double lat0, double lon0, double lat, double lon);                // same formula as reference/sanket_ref.py
double dist(Point a, Point b);
}  // namespace sanket
