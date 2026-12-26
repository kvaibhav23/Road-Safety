// Settings, safe places and the log, in their own flash partitions
#pragma once
#include "types.h"
namespace storage {
struct Settings { uint8_t vehicle = 0; char number[16] = ""; char language[4] = "hi"; bool fitted = false; uint16_t lampOffMv = 0; char wifiPass[12] = ""; };
void begin();
Settings& settings();
void save();
void fill(sanket::Config& c);          // key, random bytes, vehicle profile, safe places, saved log
void append(const sanket::LogEntry& e); // fast: the sector is erased in advance
}  // namespace storage
