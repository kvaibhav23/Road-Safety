// The 30-byte message. Layout in spec/04-firmware.md, test bytes in data/test-vectors.json.
#pragma once
#include "constants.h"
#include "types.h"
namespace sanket {
constexpr size_t kMsgSize = 30;
constexpr int kTrailPoints = 5;
static_assert(k::radio::payload_bytes == int(kMsgSize), "message size");
static_assert(sizeof(k::trail::distances_m) / sizeof(int) == kTrailPoints, "trail points");

struct Message {
  uint8_t version = 1;
  uint8_t state = 0;       // MsgState
  uint8_t vclass = 0;      // VClass
  uint32_t id = 0;         // 24 bits
  double lat = 0, lon = 0;
  double headingDeg = 0, speedKmh = 0;
  Point trail[kTrailPoints];
  uint32_t utcOfDay = 0;   // seconds, 2 s steps on the air
  bool hasTrail() const;
};
void encode(const Message& m, const uint8_t key[32], uint8_t out[kMsgSize]);
bool decode(const uint8_t* p, size_t n, const uint8_t key[32], Message& m);      // false if the security code is wrong
}  // namespace sanket
