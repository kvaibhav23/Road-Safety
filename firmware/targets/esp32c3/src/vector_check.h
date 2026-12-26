// The same message vectors as the laptop tests, run on this chip at every start
#pragma once
#include <string.h>
#include "message.h"
#include "vectors_gen.h"
inline int vectorsMatch(void (*show)(int, const char*, bool) = nullptr) {
  int ok = 0;
  for (int i = 0; i < kVectorCount; i++) {
    const MsgVector& v = kVectors[i];
    sanket::Message m;
    m.state = uint8_t(v.state); m.vclass = uint8_t(v.vclass); m.id = v.id; m.lat = v.lat; m.lon = v.lon; m.headingDeg = v.heading; m.speedKmh = v.speed; m.utcOfDay = uint32_t(v.utc);
    for (int k = 0; k < 5; k++) m.trail[k] = {v.trail[k][0], v.trail[k][1]};
    uint8_t b[sanket::kMsgSize];
    encode(m, reinterpret_cast<const uint8_t*>(kVectorKey), b);
    char hex[61];
    for (size_t k = 0; k < sizeof b; k++) { hex[2 * k] = "0123456789abcdef"[b[k] >> 4]; hex[2 * k + 1] = "0123456789abcdef"[b[k] & 15]; }
    hex[60] = 0;
    const bool same = !strcmp(hex, v.hex);
    ok += same;
    if (show) show(i, hex, same);
  }
  return ok;
}
