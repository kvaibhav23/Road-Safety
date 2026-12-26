#include "nmea.h"
#include <cstring>
namespace sanket {
namespace {
int hexv(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'F' ? c - 'A' + 10 : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; }
bool digits(const char* s, int n) { for (int i = 0; i < n; i++) if (s[i] < '0' || s[i] > '9') return false; return true; }
int two(const char* s) { return (s[0] - '0') * 10 + (s[1] - '0'); }
bool number(const char* s, double& out) {      // plain decimal, enough for NMEA
  if (!*s) return false;
  bool neg = *s == '-';
  if (neg) s++;
  double v = 0, f = 0.1;
  bool dot = false, any = false;
  for (; *s; s++) {
    if (*s == '.' && !dot) { dot = true; continue; }
    if (*s < '0' || *s > '9') return false;
    any = true;
    if (dot) { v += (*s - '0') * f; f *= 0.1; } else v = v * 10 + (*s - '0');
  }
  out = neg ? -v : v;
  return any;
}
bool angle(const char* v, const char* hemi, double& out) {      // ddmm.mmmm or dddmm.mmmm
  double x;
  if (!number(v, x) || x < 0) return false;
  const int deg = int(x / 100);
  const double min = x - deg * 100;
  if (min >= 60) return false;
  out = deg + min / 60.0;
  if (*hemi == 'S' || *hemi == 'W') out = -out;
  else if (*hemi != 'N' && *hemi != 'E') return false;
  return true;
}
uint32_t daysFromCivil(int y, int m, int d) {    // days since 1970-01-01
  y -= m <= 2;
  const int era = y / 400, yoe = y - era * 400, doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1, doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return uint32_t(era * 146097 + doe - 719468);
}
}  // namespace

bool Nmea::feed(char c, uint32_t nowMs) {
  if (c == '$') { len_ = 0; startMs_ = nowMs; return false; }
  if (len_ < 0) return false;
  if (c == '\r' || c == '\n') {
    buf_[len_] = 0;
    const bool ok = parse();
    len_ = -1;
    return ok;
  }
  if (len_ >= kMax) { len_ = -1; bad_++; return false; }
  buf_[len_++] = c;
  return false;
}

bool Nmea::parse() {
  uint8_t sum = 0;
  int star = 0;
  while (star < len_ && buf_[star] != '*') sum ^= uint8_t(buf_[star++]);
  if (star + 3 > len_ || hexv(buf_[star + 1]) < 0 || hexv(buf_[star + 1]) * 16 + hexv(buf_[star + 2]) != sum) { bad_++; return false; }
  buf_[star] = 0;
  const char* f[kFields];
  for (const char*& p : f) p = "";
  int n = 1;
  f[0] = buf_;
  for (int i = 0; i < star; i++)
    if (buf_[i] == ',') { buf_[i] = 0; if (n < kFields) f[n++] = buf_ + i + 1; }
  if (strlen(f[0]) != 5) return false;
  if (!strcmp(f[0] + 2, "GGA")) {
    double s = 0;
    sats_ = number(f[7], s) ? int(s) : 0;
    return false;
  }
  if (strcmp(f[0] + 2, "RMC")) return false;
  Fix x;
  x.ms = startMs_;
  if (strlen(f[1]) >= 6 && digits(f[1], 6)) {
    x.utcOfDay = uint32_t(two(f[1]) * 3600 + two(f[1] + 2) * 60 + two(f[1] + 4));
    if (strlen(f[9]) == 6 && digits(f[9], 6) && two(f[9] + 2) >= 1 && two(f[9] + 2) <= 12) {
      x.epoch = daysFromCivil(2000 + two(f[9] + 4), two(f[9] + 2), two(f[9])) * 86400u + x.utcOfDay;
      x.timeValid = true;
    }
  }
  double knots = 0;
  x.valid = f[2][0] == 'A' && x.timeValid && angle(f[3], f[4], x.lat) && angle(f[5], f[6], x.lon) && number(f[7], knots);
  x.speedKmh = knots * 1.852;
  x.hasHeading = number(f[8], x.headingDeg);
  fix_ = x;
  return true;
}
}  // namespace sanket
