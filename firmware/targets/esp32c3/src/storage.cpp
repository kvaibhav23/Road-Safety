#include "storage.h"
#include <Arduino.h>
#include <Preferences.h>
#include <esp_partition.h>
#include <esp_random.h>
#include "faults.h"
#include "profiles_gen.h"
#include "vectors_gen.h"
using namespace sanket;
namespace storage {
namespace {
struct __attribute__((packed)) Rec { uint32_t seq, utc; int32_t lat7, lon7; float volts; uint8_t code, hasPos; uint8_t pad[10]; };   // 32 bytes
static_assert(sizeof(Rec) == 32, "log record");
constexpr uint32_t kSector = 4096, kPerSector = kSector / sizeof(Rec);
const esp_partition_t* logPart = nullptr;
uint32_t slots = 0, nextSlot = 0, nextSeq = 1;
Settings set_;
LogEntry saved_[kLogKeep];
size_t savedCount_ = 0;
const SafePlace* places_ = nullptr;
size_t placeCount_ = 0;

void openLog() {
  logPart = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, esp_partition_subtype_t(0x42), "log");
  if (!logPart) return;
  slots = logPart->size / sizeof(Rec);
  uint32_t best = 0;
  Rec r;
  for (uint32_t i = 0; i < slots; i++) {                                    // find the newest entry
    esp_partition_read(logPart, i * sizeof(Rec), &r, sizeof r);
    if (r.seq != 0xFFFFFFFFu && r.seq >= best) { best = r.seq; nextSlot = (i + 1) % slots; nextSeq = r.seq + 1; }
  }
  const uint32_t have = best < uint32_t(kLogKeep) ? best : uint32_t(kLogKeep);
  for (uint32_t k = have; k > 0; k--) {
    esp_partition_read(logPart, ((nextSlot + slots - k) % slots) * sizeof(Rec), &r, sizeof r);
    if (r.seq == 0xFFFFFFFFu) continue;
    LogEntry& e = saved_[savedCount_++];
    e.utc = r.utc; e.code = LogCode(r.code); e.volts = r.volts; e.hasPosition = r.hasPos; e.lat7 = r.lat7; e.lon7 = r.lon7;
  }
  if (best == 0) esp_partition_erase_range(logPart, 0, kSector);
}

void openPlaces() {                                                         // "SKP1", count, then lat, lon pairs x 10^7
  const esp_partition_t* p = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, esp_partition_subtype_t(0x41), "places");
  const void* mem = nullptr;
  spi_flash_mmap_handle_t h;
  if (!p || esp_partition_mmap(p, 0, p->size, SPI_FLASH_MMAP_DATA, &mem, &h) != ESP_OK) return;
  const uint32_t* w = static_cast<const uint32_t*>(mem);
  if (w[0] != 0x31504B53u || w[1] > (p->size - 8) / sizeof(SafePlace)) return;
  places_ = reinterpret_cast<const SafePlace*>(w + 2);
  placeCount_ = w[1];
}
}  // namespace

void begin() {
  Preferences p;
  p.begin("sanket", false);
  if (p.getBytesLength("set") == sizeof set_) p.getBytes("set", &set_, sizeof set_);
  if (!set_.wifiPass[0]) {
    for (int i = 0; i < 10; i++) set_.wifiPass[i] = "abcdefghjkmnpqrstuvwxyz23456789"[esp_random() % 31];
    p.putBytes("set", &set_, sizeof set_);
  }
  p.end();
  openLog();
  openPlaces();
}
Settings& settings() { return set_; }
void save() { Preferences p; p.begin("sanket", false); p.putBytes("set", &set_, sizeof set_); p.end(); }

void fill(Config& c) {
  const Profile& v = kProfiles[set_.vehicle < kProfileCount ? set_.vehicle : 0];
  c.vclass = v.vclass; c.lampMode = v.lampMode; c.sound = v.sound;
  memcpy(c.key, kVectorKey, 32);                                            // PROTOTYPE key. One key per box is a product step: docs/security.md
  esp_fill_random(c.entropy, sizeof c.entropy);
  c.safePlaces = places_; c.safePlaceCount = placeCount_;
  c.storedLog = saved_; c.storedLogCount = savedCount_;
}

void append(const LogEntry& e) {
  if (!logPart) return;
  Rec r;
  memset(&r, 0, sizeof r);
  r.seq = nextSeq++; r.utc = e.utc; r.lat7 = e.lat7; r.lon7 = e.lon7; r.volts = e.volts; r.code = uint8_t(e.code); r.hasPos = e.hasPosition;
  esp_partition_write(logPart, nextSlot * sizeof(Rec), &r, sizeof r);
  nextSlot = (nextSlot + 1) % slots;
  // Half way through a sector, erase the next one: a POWER_CUT line must never wait for an erase
  if (nextSlot % kPerSector == kPerSector / 2) esp_partition_erase_range(logPart, ((nextSlot / kPerSector + 1) * kSector) % (slots * sizeof(Rec)), kSector);
}
}  // namespace storage
