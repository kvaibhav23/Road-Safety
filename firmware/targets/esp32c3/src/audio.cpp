#include "audio.h"
#include <Arduino.h>
#include <driver/i2s.h>
#include <esp_partition.h>
#include "constants.h"
#include "pins.h"
using namespace sanket;
namespace audio {
namespace {
// voices partition: "SKV1", count, then {offset, bytes, samples} per clip, clip numbers as in types.h. Made by tools/make_voices.py
struct Entry { uint32_t offset, bytes, samples; };
const uint8_t* mem = nullptr;
uint32_t count = 0;
volatile uint32_t wanted = 0;                // clip | volume << 8 | serial << 16
volatile bool busy = false;
uint16_t serial = 0;
const int16_t kStep[89] = {7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767};
const int8_t kIdx[8] = {-1, -1, -1, -1, 2, 4, 6, 8};

void task(void*) {
  uint32_t seen = 0;
  static int16_t buf[256];
  for (;;) {
    if (wanted == seen) { busy = false; vTaskDelay(pdMS_TO_TICKS(5)); continue; }
    seen = wanted;
    const uint32_t clip = seen & 0xFF, vol = (seen >> 8) & 0xFF;
    const Entry* t = mem ? reinterpret_cast<const Entry*>(mem + 8) : nullptr;
    const bool have = t && clip < count && t[clip].bytes;
    const uint32_t n = have ? t[clip].samples : uint32_t(k::audio::sample_rate_hz) / 2;
    const uint8_t* d = have ? mem + t[clip].offset : nullptr;
    int32_t pred = 0;
    int idx = 0;
    for (uint32_t i = 0; i < n && wanted == seen;) {
      size_t m = 0;
      for (; m < 256 && i < n; m++, i++) {
        int32_t s;
        if (d) {
          const uint8_t nib = (i & 1) ? d[i / 2] >> 4 : d[i / 2] & 15;
          const int st = kStep[idx];
          int diff = st >> 3;
          if (nib & 1) diff += st >> 2;
          if (nib & 2) diff += st >> 1;
          if (nib & 4) diff += st;
          pred = constrain(pred + ((nib & 8) ? -diff : diff), -32768, 32767);
          idx = constrain(idx + kIdx[nib & 7], 0, 88);
          s = pred;
        } else s = (i / 9) & 1 ? 9000 : -9000;                 // no voice file: a plain tone is better than silence
        buf[m] = int16_t(s * int32_t(vol) / 100);
      }
      size_t done;
      i2s_write(I2S_NUM_0, buf, m * 2, &done, portMAX_DELAY);
    }
    i2s_zero_dma_buffer(I2S_NUM_0);
  }
}
}  // namespace

bool begin() {
  const esp_partition_t* p = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, esp_partition_subtype_t(0x40), "voices");
  const void* m = nullptr;
  spi_flash_mmap_handle_t h;
  if (p && esp_partition_mmap(p, 0, p->size, SPI_FLASH_MMAP_DATA, &m, &h) == ESP_OK && !memcmp(m, "SKV1", 4)) { mem = static_cast<const uint8_t*>(m); memcpy(&count, mem + 4, 4); }
  i2s_config_t c = {};
  c.mode = i2s_mode_t(I2S_MODE_MASTER | I2S_MODE_TX | I2S_MODE_PDM);
  c.sample_rate = uint32_t(k::audio::sample_rate_hz);
  c.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
  c.channel_format = I2S_CHANNEL_FMT_ONLY_LEFT;
  c.communication_format = I2S_COMM_FORMAT_STAND_I2S;
  c.dma_buf_count = 4; c.dma_buf_len = 256; c.tx_desc_auto_clear = true;
  if (i2s_driver_install(I2S_NUM_0, &c, 0, nullptr) != ESP_OK) return false;
  i2s_pin_config_t pins = {};
  pins.mck_io_num = pins.bck_io_num = pins.ws_io_num = pins.data_in_num = I2S_PIN_NO_CHANGE;
  pins.data_out_num = PIN_AUDIO;
  i2s_set_pin(I2S_NUM_0, &pins);
  i2s_zero_dma_buffer(I2S_NUM_0);
  xTaskCreate(task, "audio", 3072, nullptr, 5, nullptr);
  return mem != nullptr;
}
void play(Clip c, uint8_t volume) { busy = true; wanted = uint32_t(c) | uint32_t(volume) << 8 | uint32_t(++serial) << 16; }
bool playing() { return busy; }
}  // namespace audio
