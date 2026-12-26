// Real pins. The core decides, this file only carries it out.
#include "chip_hal.h"
#include <Adafruit_NeoPixel.h>
#include <Arduino.h>
#include <RadioLib.h>
#include <SPI.h>
#include "audio.h"
#include "constants.h"
#include "message.h"
#include "pins.h"
#include "storage.h"
using namespace sanket;
namespace {
SemaphoreHandle_t spiLock;                    // radio and 74HC595 share the SPI wires: never both at once
struct Lock { Lock() { xSemaphoreTakeRecursive(spiLock, portMAX_DELAY); } ~Lock() { xSemaphoreGiveRecursive(spiLock); } };
SX1276 radio = new Module(PIN_RADIO_CS, PIN_RADIO_IRQ, RADIOLIB_NC, RADIOLIB_NC);
Adafruit_NeoPixel leds(8, PIN_POD, NEO_GRB + NEO_KHZ800);        // 0 to 6 triangle, 7 health
volatile bool radioFlag = false;
void IRAM_ATTR onRadio() { radioFlag = true; }
#if LAPTOP_GPS
bool inNmea = false;
#endif
}  // namespace

void ChipHal::put(uint8_t v) {                // the radio's traffic also runs through the 74HC595, so always load the whole byte again before the latch
  Lock l;
  SPI.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE0));
  digitalWrite(PIN_RADIO_CS, HIGH);
  SPI.transfer(v);
  SPI.endTransaction();
  digitalWrite(PIN_LATCH, HIGH); delayMicroseconds(1); digitalWrite(PIN_LATCH, LOW);
  out_ = v;
  if (!latched_) { latched_ = true; digitalWrite(PIN_OE_N, LOW); }          // outputs come alive only after a known byte is loaded
}

bool ChipHal::start() {
  digitalWrite(PIN_OE_N, HIGH); pinMode(PIN_OE_N, OUTPUT);
  digitalWrite(PIN_RADIO_CS, HIGH); pinMode(PIN_RADIO_CS, OUTPUT);
  digitalWrite(PIN_LATCH, LOW); pinMode(PIN_LATCH, OUTPUT);
  pinMode(PIN_SEAL, INPUT_PULLUP);
  pinMode(PIN_LAMP_SENSE, INPUT_PULLUP);                                    // weak bias, about 5 uA per lamp: see docs/deviations.md
  analogSetPinAttenuation(PIN_VBAT, ADC_11db); analogSetPinAttenuation(PIN_LAMP_SENSE, ADC_11db);
  spiLock = xSemaphoreCreateRecursiveMutex();
  SPI.begin(PIN_SCK, PIN_MISO, PIN_MOSI);
  put(OUT_GPS_PWR);                                                         // radio in reset, GPS on
  delay(10);
  put(OUT_GPS_PWR | OUT_RADIO_RST);
  delay(10);
  leds.begin(); leds.setBrightness(60);
  {
    Lock l;
    const int s = radio.begin(float(k::radio::centre_mhz), float(k::radio::bandwidth_khz), uint8_t(k::radio::spreading_factor), 5, 0x53, int8_t(k::radio::tx_power_dbm), uint16_t(k::radio::preamble_symbols));
    radioOk_ = s == RADIOLIB_ERR_NONE;
    if (radioOk_) { radio.setCRC(true); radio.setDio0Action(onRadio, RISING); radio.startReceive(); }
  }
#if !LAPTOP_GPS
  Serial1.setRxBufferSize(512);
  Serial1.begin(k::gps::baud, SERIAL_8N1, PIN_GPS_RX, -1);
#endif
  audio::begin();
  return radioOk_;
}

uint32_t ChipHal::millis() { return ::millis(); }

int ChipHal::gpsRead() {
#if LAPTOP_GPS
  while (Serial.available()) {                                              // only lines that start with $ are GPS text
    const int c = Serial.read();
    if (c == '$') inNmea = true;
    if (!inNmea) continue;
    if (c == '\n') inNmea = false;
    return c;
  }
  return -1;
#else
  return Serial1.available() ? Serial1.read() : -1;
#endif
}

bool ChipHal::radioBusy() {
  if (!radioOk_ || sending_) return true;
  Lock l;
  return radio.getModemStatus() & 0x0B;                                     // signal detected, synchronised, or header received
}

void ChipHal::radioSend(const uint8_t* p, size_t n) {
  if (!radioOk_) return;
  Lock l;
  radioFlag = false; sending_ = true; sentAt_ = ::millis();
  radio.startTransmit(const_cast<uint8_t*>(p), n);
}

int ChipHal::radioReceive(uint8_t* p, size_t max, int* rssi) {
  if (!radioFlag || sending_) return 0;
  radioFlag = false;
  Lock l;
  const size_t n = radio.getPacketLength();
  int got = 0;
  if (n > 0 && n <= max && radio.readData(p, n) == RADIOLIB_ERR_NONE) { got = int(n); *rssi = int(radio.getRSSI()); }
  radio.startReceive();
  return got;
}

float ChipHal::batteryVolts() {
#if LAPTOP_GPS
  return 12.6f;                                                             // powered by USB on the table, engine off
#else
  return analogReadMilliVolts(PIN_VBAT) * 16.0f / 1000.0f;                  // divider 150k / 10k
#endif
}
bool ChipHal::sealClosed() { return digitalRead(PIN_SEAL) == LOW; }

uint16_t ChipHal::lampMv() { uint32_t s = 0; for (int i = 0; i < 16; i++) s += analogReadMilliVolts(PIN_LAMP_SENSE); return uint16_t(s / 16); }
void ChipHal::calibrateLamps() { if (!(out_ & 3)) { storage::settings().lampOffMv = lampMv(); storage::save(); } }

LampSense ChipHal::lampSense() {
  // 100k from the left lamp, 220k from the right, 10k to earth, about 45k pull-up inside the chip: 7.3k together
  const float mv = lampMv(), good = storage::settings().lampOffMv ? storage::settings().lampOffMv : 540.0f, v = batteryVolts() * 1000;
  const float L = v * 7.3f / 100.0f, R = v * 7.3f / 220.0f, d = mv - good;
  LampSense s;
  const float both = min(L + R, 2500.0f - good);
  if (d > (L + both) / 2) { s.left = s.right = SideSense::ON; return s; }
  if (d > (R + L) / 2) { s.left = SideSense::ON; return s; }
  if (d > max(R / 2, good * 0.2f)) { s.right = SideSense::ON; return s; }
  if (!storage::settings().lampOffMv || (out_ & 3)) return s;                // not calibrated yet, or lamps driven: cannot tell
  const float rise = d / good;                                               // cut wire: right +3.5 %, left +7.8 %, both +12 %
  if (rise > 0.10f) s.left = s.right = SideSense::OPEN;
  else if (rise > 0.055f) s.left = SideSense::OPEN;
  else if (rise > 0.02f) s.right = SideSense::OPEN;
  return s;
}

void ChipHal::lamps(bool l, bool r) { extra_ = uint8_t((extra_ & ~3) | (l ? OUT_LAMP_L : 0) | (r ? OUT_LAMP_R : 0)); }
void ChipHal::hazardPulse() { hazUntil_ = ::millis() + 150; extra_ |= OUT_HAZ; }       // like a finger press
void ChipHal::playClip(Clip c, uint8_t volume) { audio::play(c, volume); Serial.printf("EVT %lu CLIP %d VOL %d\n", (unsigned long)::millis(), int(c), volume); }
void ChipHal::buzzer(bool on) { extra_ = uint8_t(on ? extra_ | OUT_BUZZER : extra_ & ~OUT_BUZZER); }
void ChipHal::pod(PodState s) { pod_ = s; drawPod(); }

void ChipHal::drawPod() {                     // red also flashes and amber is steady, so colour is not the only signal
  const bool flash = (::millis() / 125) & 1;
  const uint32_t tri = pod_.triangle == Light::RED ? (flash ? 0xFF0000 : 0) : pod_.triangle == Light::AMBER ? 0xFF7000 : 0;
  for (int i = 0; i < 7; i++) leds.setPixelColor(i, tri);
  leds.setPixelColor(7, pod_.health == Light::GREEN ? 0x002000 : pod_.health == Light::RED ? 0x400000 : 0);
  leds.show();
}

void ChipHal::logWrite(const LogEntry& e) { storage::append(e); Serial.printf("EVT %lu LOG %d %.2fV\n", (unsigned long)::millis(), int(e.code), e.volts); }
bool ChipHal::loadConfig(Config& c) { storage::fill(c); return true; }

void ChipHal::sleepRadio(bool on) { if (!radioOk_) return; Lock l; if (on) radio.sleep(); else { radio.standby(); radio.startReceive(); } }

void ChipHal::service(uint8_t core) {
  const uint32_t now = ::millis();
  if ((extra_ & OUT_HAZ) && int32_t(now - hazUntil_) >= 0) extra_ &= uint8_t(~OUT_HAZ);
  uint8_t v = uint8_t(extra_ | OUT_RADIO_RST | (core & OUT_GPS_PWR));
  if (audio::playing()) v |= OUT_SPK_SEL | OUT_AMP_EN;                       // the car stereo is connected whenever we are not speaking
  if (v != out_) put(v);
  if (sending_ && (radioFlag || now - sentAt_ > 300)) { Lock l; radioFlag = false; sending_ = false; radio.finishTransmit(); radio.startReceive(); }
  if (pod_.triangle == Light::RED && now - podMs_ > 60) { podMs_ = now; drawPod(); }
}
