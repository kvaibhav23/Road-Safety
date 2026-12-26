// Pin map from spec/02 and data/netlist.csv, ESP32-C3 SuperMini
#pragma once
#include <stdint.h>
enum Pin : uint8_t {
  PIN_VBAT = 0, PIN_SEAL = 1, PIN_RADIO_CS = 2, PIN_LAMP_SENSE = 3, PIN_SCK = 4, PIN_MISO = 5, PIN_MOSI = 6,
  PIN_RADIO_IRQ = 7, PIN_POD = 8, PIN_LATCH = 9, PIN_OE_N = 10, PIN_GPS_RX = 20, PIN_AUDIO = 21
};
enum Out : uint8_t { OUT_LAMP_L = 1, OUT_LAMP_R = 2, OUT_SPK_SEL = 4, OUT_BUZZER = 8, OUT_AMP_EN = 16, OUT_RADIO_RST = 32, OUT_GPS_PWR = 64, OUT_HAZ = 128 };
