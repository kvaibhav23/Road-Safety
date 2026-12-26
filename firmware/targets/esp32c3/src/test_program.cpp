// SOP step A3 to A9: checks one part at a time while you solder. Never transmits, so the antenna rule cannot be broken by accident.
#include <Adafruit_NeoPixel.h>
#include <Arduino.h>
#include <RadioLib.h>
#include <SPI.h>
#include "constants.h"
#include "pins.h"
static SX1276 radio = new Module(PIN_RADIO_CS, PIN_RADIO_IRQ, RADIOLIB_NC, RADIOLIB_NC);
static Adafruit_NeoPixel leds(8, PIN_POD, NEO_GRB + NEO_KHZ800);
static void put(uint8_t v) {
  SPI.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE0)); SPI.transfer(v); SPI.endTransaction();
  digitalWrite(PIN_LATCH, HIGH); delayMicroseconds(1); digitalWrite(PIN_LATCH, LOW);
}
void setup() {
  digitalWrite(PIN_OE_N, HIGH); pinMode(PIN_OE_N, OUTPUT);
  digitalWrite(PIN_RADIO_CS, HIGH); pinMode(PIN_RADIO_CS, OUTPUT);
  pinMode(PIN_LATCH, OUTPUT); pinMode(PIN_SEAL, INPUT_PULLUP);
  Serial.begin(115200);
  delay(1500);
  SPI.begin(PIN_SCK, PIN_MISO, PIN_MOSI);
  put(OUT_GPS_PWR | OUT_RADIO_RST);
  digitalWrite(PIN_OE_N, LOW);
  leds.begin();
  Serial1.begin(sanket::k::gps::baud, SERIAL_8N1, PIN_GPS_RX, -1);
  Serial.println("\nSANKET TEST");
  Serial.println(radio.begin(866.0) == RADIOLIB_ERR_NONE ? "RADIO OK" : "RADIO NOT FOUND: check 3.3 V, GPIO 2 4 5 6 7");
  Serial.println("Type: l = left lamp  r = right lamp  b = both  z = buzzer  s = speaker relay  p = light pod  0 = all off");
}
void loop() {
  static uint32_t t = 0;
  static uint8_t out = OUT_GPS_PWR | OUT_RADIO_RST;
  while (Serial.available()) {
    const char c = char(Serial.read());
    const uint8_t base = OUT_GPS_PWR | OUT_RADIO_RST;
    if (c == 'l') out = base | OUT_LAMP_L; else if (c == 'r') out = base | OUT_LAMP_R; else if (c == 'b') out = base | OUT_LAMP_L | OUT_LAMP_R;
    else if (c == 'z') out = base | OUT_BUZZER; else if (c == 's') out = base | OUT_SPK_SEL; else if (c == '0') out = base;
    else if (c == 'p') { static int k = 0; const uint32_t col[] = {0xFF0000, 0xFF7000, 0x00FF00, 0}; leds.fill(col[k++ & 3]); leds.show(); continue; }
    else continue;
    put(out);
  }
  static char line[100];
  static size_t n = 0;
  while (Serial1.available()) {
    const char c = char(Serial1.read());
    if (c == '\n') { line[n] = 0; if (strstr(line, "RMC")) Serial.printf("GPS %s\n", line); n = 0; } else if (n < sizeof line - 1) line[n++] = c;
  }
  if (millis() - t > 2000) {
    t = millis();
    Serial.printf("battery %.1f V   seal loop %s   lamp check %u mV\n", analogReadMilliVolts(PIN_VBAT) * 0.016f, digitalRead(PIN_SEAL) ? "OPEN" : "closed", unsigned(analogReadMilliVolts(PIN_LAMP_SENSE)));
  }
}
