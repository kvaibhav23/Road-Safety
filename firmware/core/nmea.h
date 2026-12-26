// Reads RMC and GGA sentences byte by byte. No heap, no clock, checksum required.
#pragma once
#include "types.h"
namespace sanket {
struct Fix {
  bool valid = false;
  double lat = 0, lon = 0;
  double speedKmh = 0;
  double headingDeg = 0;
  bool hasHeading = false;       // GPS leaves the course empty when standing still
  uint32_t utcOfDay = 0, epoch = 0;
  bool timeValid = false;
  uint32_t ms = 0;               // local time when the sentence began
};
class Nmea {
 public:
  bool feed(char c, uint32_t nowMs);   // true when a complete, correct RMC sentence arrived
  const Fix& fix() const { return fix_; }
  int satellites() const { return sats_; }
  uint32_t badSentences() const { return bad_; }
 private:
  bool parse();
  static constexpr int kMax = 100, kFields = 20;
  char buf_[kMax + 1] = {0};
  int len_ = -1;                       // -1: waiting for '$'
  uint32_t startMs_ = 0, bad_ = 0;
  int sats_ = 0;
  Fix fix_;
};
}  // namespace sanket
