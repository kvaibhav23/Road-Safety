#include "message.h"
#include <cmath>
#include <cstring>
#include "sha256.h"
namespace sanket {
namespace {
void put32(uint8_t* p, int32_t v) { for (int i = 0; i < 4; i++) p[i] = uint8_t(uint32_t(v) >> (24 - 8 * i)); }
int32_t get32(const uint8_t* p) { return int32_t(uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3]); }
// std::rint rounds halves to even, like Python's round() in the reference
uint8_t step8(double metres) {
  double v = std::rint(metres / k::trail::unit_m);
  if (v > 127) v = 127;
  if (v < -127) v = -127;
  return uint8_t(int8_t(v));
}
}  // namespace

bool Message::hasTrail() const {
  for (const Point& p : trail) if (p.e != 0 || p.n != 0) return true;
  return false;
}

void encode(const Message& m, const uint8_t key[32], uint8_t out[kMsgSize]) {
  out[0] = uint8_t((m.version & 3) << 6 | (m.state & 7) << 3 | (m.vclass & 7));
  out[1] = uint8_t(m.id >> 16); out[2] = uint8_t(m.id >> 8); out[3] = uint8_t(m.id);
  put32(out + 4, int32_t(std::rint(m.lat * 1e7)));
  put32(out + 8, int32_t(std::rint(m.lon * 1e7)));
  out[12] = uint8_t(int(std::rint(m.headingDeg / 360.0 * 256.0)) & 255);
  const double s = std::rint(m.speedKmh * 2);
  out[13] = uint8_t(s > 255 ? 255 : s < 0 ? 0 : s);
  for (int i = 0; i < kTrailPoints; i++) { out[14 + 2 * i] = step8(m.trail[i].e); out[15 + 2 * i] = step8(m.trail[i].n); }
  const uint32_t t = (m.utcOfDay % 86400) / 2;
  out[24] = uint8_t(t >> 8); out[25] = uint8_t(t);
  uint8_t mac[32];
  hmacSha256(key, 32, out, 26, mac);
  memcpy(out + 26, mac, 4);
}

bool decode(const uint8_t* p, size_t n, const uint8_t key[32], Message& m) {
  if (n != kMsgSize) return false;
  uint8_t mac[32], diff = 0;
  hmacSha256(key, 32, p, 26, mac);
  for (int i = 0; i < 4; i++) diff |= uint8_t(mac[i] ^ p[26 + i]);
  if (diff) return false;
  m.version = p[0] >> 6; m.state = (p[0] >> 3) & 7; m.vclass = p[0] & 7;
  m.id = uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3];
  m.lat = get32(p + 4) / 1e7; m.lon = get32(p + 8) / 1e7;
  m.headingDeg = p[12] * 360.0 / 256.0; m.speedKmh = p[13] / 2.0;
  for (int i = 0; i < kTrailPoints; i++) m.trail[i] = {double(int8_t(p[14 + 2 * i])) * k::trail::unit_m, double(int8_t(p[15 + 2 * i])) * k::trail::unit_m};
  m.utcOfDay = (uint32_t(p[24]) << 8 | p[25]) * 2;
  return true;
}
}  // namespace sanket
