// Chip emulator build: the real core on an emulated ESP32-C3. GPS text comes in on the serial port, messages are printed.
#include <Arduino.h>
#include "sanket.h"
#include "vector_check.h"
using namespace sanket;
struct EmuHal : Hal {
  uint32_t millis() override { return ::millis(); }
  int gpsRead() override { return Serial.available() ? Serial.read() : -1; }
  bool radioBusy() override { return false; }
  void radioSend(const uint8_t* p, size_t n) override { Serial.printf("TX %lu ", (unsigned long)::millis()); for (size_t i = 0; i < n; i++) Serial.printf("%02x", p[i]); Serial.println(); }
  int radioReceive(uint8_t*, size_t, int*) override { return 0; }
  float batteryVolts() override { return 12.6f; }
  bool sealClosed() override { return true; }
  LampSense lampSense() override { return {}; }
  void lamps(bool l, bool r) override { digitalWrite(3, l); digitalWrite(10, r); Serial.printf("LAMPS %lu %d %d\n", (unsigned long)::millis(), l, r); }
  void hazardPulse() override { Serial.println("HAZARD PULSE"); }
  void playClip(Clip c, uint8_t v) override { Serial.printf("CLIP %lu %d %d\n", (unsigned long)::millis(), int(c), v); }
  void buzzer(bool on) override { Serial.printf("BUZZER %d\n", on); }
  void pod(PodState s) override { Serial.printf("POD %d %d\n", int(s.triangle), int(s.health)); }
  void logWrite(const LogEntry& e) override { Serial.printf("LOG %d\n", int(e.code)); }
  bool loadConfig(Config& c) override { c.vclass = VClass::HEAVY; memcpy(c.key, kVectorKey, 32); c.entropy[0] = 1; return true; }
};
static EmuHal hal;
static Sanket box(hal);
static State last = State::SAFE;

static double pathMs() {                      // how long does the heaviest calculation take on this chip?
  Point t[5];
  for (int i = 0; i < 5; i++) t[i] = {0, -double(k::trail::distances_m[i])};
  const uint32_t a = micros();
  volatile double d = 0;
  for (int i = 0; i < 10; i++) d = d + pathCheck(t, {3, -400.0 - i}, 0).distanceM;
  return (micros() - a) / 10000.0;
}

void setup() {
  pinMode(3, OUTPUT); pinMode(10, OUTPUT);
  Serial.setRxBufferSize(1024);
  Serial.begin(115200);
  Serial.printf("\nSANKET %s on %s rev %d, %d MHz\n", kFirmwareVersion, ESP.getChipModel(), ESP.getChipRevision(), getCpuFrequencyMhz());
  const int n = vectorsMatch([](int i, const char* h, bool ok) { Serial.printf("VECTOR %d %s %s\n", i + 1, h, ok ? "OK" : "WRONG"); });
  Serial.printf("VECTORS %d of %d\n", n, kVectorCount);
  Serial.printf("PATHCHECK %.2f ms\n", pathMs());
  box.begin();
  Serial.println("READY");
}
void loop() {
  box.tick();
  const Status& s = box.status();
  if (s.state != last) { last = s.state; Serial.printf("STATE %lu %d\n", (unsigned long)::millis(), int(last)); }
  delay(5);
}
