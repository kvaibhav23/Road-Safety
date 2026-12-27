// Chip emulator build: the real core on an emulated ESP32-C3. The emulator has no radio, so the serial port carries it:
//   in : GPS text, "RX <60 hex digits>" = a message from another box, "BOX <number> <class>" once at the start
//   out: "TX <ms> <60 hex digits>" = a message this box sends. tools/run_qemu.py passes TX of one box to RX of the other.
#include <Arduino.h>
#include "sanket.h"
#include "vector_check.h"
using namespace sanket;
static int boxNo = 1, boxClass = 1;
static char gps[1024];                        // GPS bytes waiting for the core
static size_t gpsIn = 0, gpsOut = 0;
static uint8_t inbox[4][kMsgSize];
static int inboxCount = 0;

static void serialLine(const char* l, size_t n) {
  if (!strncmp(l, "BOX ", 4)) { sscanf(l + 4, "%d %d", &boxNo, &boxClass); return; }
  if (!strncmp(l, "RX ", 3) && n == 3 + 2 * kMsgSize) {
    if (inboxCount == 4) return;
    for (size_t i = 0; i < kMsgSize; i++) { char h[3] = {l[3 + 2 * i], l[4 + 2 * i], 0}; inbox[inboxCount][i] = uint8_t(strtoul(h, nullptr, 16)); }
    inboxCount++;
    return;
  }
  for (size_t i = 0; i < n; i++) gps[gpsIn++ % sizeof gps] = l[i];
  gps[gpsIn++ % sizeof gps] = '\r'; gps[gpsIn++ % sizeof gps] = '\n';
}
static void readSerial() {
  static char line[128];
  static size_t n = 0;
  while (Serial.available()) {
    const char c = char(Serial.read());
    if (c == '\n') { line[n] = 0; serialLine(line, n); n = 0; }
    else if (c != '\r' && n < sizeof line - 1) line[n++] = c;
  }
}

struct EmuHal : Hal {
  uint32_t millis() override { return ::millis(); }
  int gpsRead() override { return gpsOut < gpsIn ? uint8_t(gps[gpsOut++ % sizeof gps]) : -1; }
  bool radioBusy() override { return false; }
  void radioSend(const uint8_t* p, size_t n) override { Serial.printf("TX %lu ", (unsigned long)::millis()); for (size_t i = 0; i < n; i++) Serial.printf("%02x", p[i]); Serial.println(); }
  int radioReceive(uint8_t* p, size_t, int* rssi) override {
    if (!inboxCount) return 0;
    memcpy(p, inbox[0], kMsgSize); memmove(inbox[0], inbox[1], sizeof inbox - kMsgSize); inboxCount--; *rssi = -60;
    return int(kMsgSize);
  }
  float batteryVolts() override { return 12.6f; }
  bool sealClosed() override { return true; }
  LampSense lampSense() override { return {}; }
  void lamps(bool l, bool r) override { digitalWrite(3, l); digitalWrite(10, r); Serial.printf("LAMPS %lu %d %d\n", (unsigned long)::millis(), l, r); }
  void hazardPulse() override { Serial.println("HAZARD PULSE"); }
  void playClip(Clip c, uint8_t v) override { Serial.printf("CLIP %lu %d %d\n", (unsigned long)::millis(), int(c), v); }
  void buzzer(bool on) override { Serial.printf("BUZZER %d\n", on); }
  void pod(PodState s) override { Serial.printf("POD %d %d\n", int(s.triangle), int(s.health)); }
  void logWrite(const LogEntry& e) override { Serial.printf("LOG %d\n", int(e.code)); }
  bool loadConfig(Config& c) override { c.vclass = VClass(boxClass); memcpy(c.key, kVectorKey, 32); c.entropy[0] = uint8_t(boxNo); return true; }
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
  Serial.println("BOX?");
  for (const uint32_t t = millis(); millis() - t < 1000; delay(5)) readSerial();
  box.begin();
  Serial.println("READY");
}
void loop() {
  static uint32_t shown = 0;
  readSerial();
  box.tick();
  const Status& s = box.status();
  if (s.state != last) { last = s.state; Serial.printf("STATE %lu %d\n", (unsigned long)::millis(), int(last)); }
  if (millis() - shown >= 1000) {
    shown = millis();
    Serial.printf("ST %lu state=%d v=%.1f alert=%d dist=%.0f sent=%lu heard=%lu refused=%lu\n", (unsigned long)shown, int(s.state), s.speedKmh, s.alertLevel, s.alert.distanceM, (unsigned long)s.n.sent, (unsigned long)s.n.accepted,
                  (unsigned long)s.n.rejected());
  }
  delay(5);
}
