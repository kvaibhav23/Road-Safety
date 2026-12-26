// Virtual SX1276 for Wokwi: only the registers and the buffer that a send needs. Prints every message as hex, 72 ms on air.
#include "wokwi-api.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
enum { FIFO = 0x00, OP_MODE = 0x01, FIFO_PTR = 0x0D, TX_BASE = 0x0E, IRQ_FLAGS = 0x12, PAYLOAD_LEN = 0x22, VERSION = 0x42 };
typedef struct { spi_dev_t spi; pin_t nss, dio0; timer_t air; uint8_t reg[128], fifo[256], buf[1]; int addr; bool write; } radio_t;
static void sent(void *u) { radio_t *r = u; r->reg[IRQ_FLAGS] |= 0x08; r->reg[OP_MODE] = (uint8_t)((r->reg[OP_MODE] & 0xF8) | 1); pin_write(r->dio0, HIGH); }
static void put(radio_t *r, uint8_t v) {
  const int a = r->addr;
  if (a == FIFO) { r->fifo[r->reg[FIFO_PTR]++] = v; return; }
  if (a == IRQ_FLAGS) { r->reg[a] &= (uint8_t)~v; if (!(r->reg[a] & 0x08)) pin_write(r->dio0, LOW); }
  else if (a != VERSION) r->reg[a] = v;
  if (a == OP_MODE && (v & 7) == 3) {
    printf("RADIO ");
    for (int i = 0; i < r->reg[PAYLOAD_LEN]; i++) printf("%02x", r->fifo[(uint8_t)(r->reg[TX_BASE] + i)]);
    printf("\n");
    timer_start(r->air, 71900, false);
  }
  r->addr = (a + 1) & 0x7F;
}
static uint8_t get(radio_t *r) { if (r->addr == FIFO) return r->fifo[r->reg[FIFO_PTR]++]; const uint8_t v = r->reg[r->addr]; r->addr = (r->addr + 1) & 0x7F; return v; }
static void byte_done(void *u, uint8_t *b, uint32_t n) {
  radio_t *r = u;
  if (!n) return;
  if (r->addr < 0) { r->addr = b[0] & 0x7F; r->write = b[0] >> 7; } else if (r->write) put(r, b[0]);
  if (pin_read(r->nss) == LOW) { r->buf[0] = r->write ? 0 : get(r); spi_start(r->spi, r->buf, 1); }
}
static void selected(void *u, pin_t pin, uint32_t v) { (void)pin; radio_t *r = u; if (v == LOW) { r->addr = -1; r->write = false; r->buf[0] = 0; spi_start(r->spi, r->buf, 1); } else spi_stop(r->spi); }
void chip_init(void) {
  radio_t *r = calloc(1, sizeof *r);
  r->reg[VERSION] = 0x12; r->reg[OP_MODE] = 0x09; r->reg[TX_BASE] = 0x80;
  r->nss = pin_init("NSS", INPUT_PULLUP); r->dio0 = pin_init("DIO0", OUTPUT);
  const spi_config_t sc = {.sck = pin_init("SCK", INPUT), .mosi = pin_init("MOSI", INPUT), .miso = pin_init("MISO", OUTPUT), .mode = 0, .done = byte_done, .user_data = r};
  r->spi = spi_init(&sc);
  const pin_watch_config_t wc = {.edge = BOTH, .pin_change = selected, .user_data = r};
  pin_watch(r->nss, &wc);
  const timer_config_t tc = {.callback = sent, .user_data = r};
  r->air = timer_init(&tc);
}
