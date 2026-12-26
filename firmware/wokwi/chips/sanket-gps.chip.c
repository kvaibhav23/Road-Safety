// Virtual GPS for Wokwi: real NMEA text at 9600 baud, one reading a second. 60 km/h for 60 s, then brakes and stands still.
#include "wokwi-api.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct { uart_dev_t uart; pin_t en; int second; double north; char text[120]; } gps_t;
static void tick(void *u) {
  gps_t *g = u;
  const int t = g->second++;
  const double kmh = t < 60 ? 60 : t < 66 ? 60 - 10 * (t - 59) : 0;
  g->north += kmh / 3.6;
  if (!pin_read(g->en)) return;                       // the firmware can switch the GPS off
  const double lat = 25.93 + g->north / 111320.0, minutes = (lat - 25) * 60;
  const int s = 43200 + t;
  char body[100];
  snprintf(body, sizeof body, "GPRMC,%02d%02d%02d.00,A,25%08.5f,N,08048.00000,E,%.2f,%s,150126,,,A", s / 3600, s / 60 % 60, s % 60, minutes, kmh / 1.852, kmh > 1 ? "0.00" : "");
  unsigned char c = 0;
  for (char *p = body; *p; p++) c ^= (unsigned char)*p;
  const int n = snprintf(g->text, sizeof g->text, "$%s*%02X\r\n", body, c);
  uart_write(g->uart, (uint8_t *)g->text, (uint32_t)n);
}
void chip_init(void) {
  gps_t *g = calloc(1, sizeof *g);
  g->en = pin_init("EN", INPUT_PULLUP);
  const uart_config_t uc = {.tx = pin_init("TX", INPUT_PULLUP), .rx = NO_PIN, .baud_rate = 9600, .user_data = g};
  g->uart = uart_init(&uc);
  const timer_config_t tc = {.callback = tick, .user_data = g};
  timer_start(timer_init(&tc), 1000000, true);
}
