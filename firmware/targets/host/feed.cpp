// Two boxes on the laptop for rehearsing tools/bench_test.py: the real firmware core, GPS text from stdin, a perfect radio between them.
//   in : "1 $GPRMC..." or "2 $GPRMC..." gives a box its GPS text, "TICK" runs one second.   out: "1 EVT ..." and "1 ST ...", as the real laptop build prints them
#include <cstdio>
#include <cstring>
#include <deque>
#include <iostream>
#include <string>
#include <vector>
#include "sanket.h"
#include "vectors_gen.h"
using namespace sanket;
struct Box : Hal {
  int no; uint32_t& ms; std::string gps; std::deque<std::vector<uint8_t>> in; Box* other = nullptr; Light health = Light::OFF; Sanket fw{*this};
  Box(int n, uint32_t& m) : no(n), ms(m) {}
  uint32_t millis() override { return ms; }
  int gpsRead() override { if (gps.empty()) return -1; const int c = uint8_t(gps[0]); gps.erase(0, 1); return c; }
  bool radioBusy() override { return false; }
  void radioSend(const uint8_t* p, size_t n) override { other->in.push_back({p, p + n}); }
  int radioReceive(uint8_t* p, size_t, int* rssi) override { if (in.empty()) return 0; const int n = int(in[0].size()); memcpy(p, in[0].data(), in[0].size()); in.pop_front(); *rssi = -60; return n; }
  float batteryVolts() override { return 12.6f; }
  bool sealClosed() override { return true; }
  LampSense lampSense() override { return {}; }
  void lamps(bool, bool) override {}
  void hazardPulse() override {}
  void playClip(Clip c, uint8_t v) override { printf("%d EVT %u CLIP %d VOL %d\n", no, ms, int(c), v); }
  void buzzer(bool) override {}
  void pod(PodState p) override { health = p.health; }
  void logWrite(const LogEntry& e) override { printf("%d EVT %u LOG %d %.2fV\n", no, ms, int(e.code), double(e.volts)); }
  bool loadConfig(Config& c) override { memcpy(c.key, kVectorKey, 32); c.entropy[0] = uint8_t(no); return true; }
};
int main() {
  uint32_t ms = 1000;
  Box a(1, ms), b(2, ms);
  a.other = &b; b.other = &a; a.fw.begin(); b.fw.begin();
  for (std::string l; std::getline(std::cin, l);) {
    if (l.size() > 2 && l[1] == ' ') { (l[0] == '1' ? a : b).gps += l.substr(2) + "\r\n"; continue; }
    if (l != "TICK") continue;
    for (int i = 0; i < 50; i++) { ms += 20; a.fw.tick(); b.fw.tick(); }
    for (Box* x : {&a, &b}) { const Status& s = x->fw.status(); printf("%d ST %u state=%d fix=%d v=%.1f alert=%d dist=%.0f sent=%u heard=%u blink=%d volts=%.1f health=%d\n", x->no, ms, int(s.state), s.hasFix, double(s.speedKmh), s.alertLevel, double(s.alert.distanceM), unsigned(s.n.sent), unsigned(s.n.accepted), s.blinking, double(s.volts), int(x->health)); }
    puts("OK"); fflush(stdout);
  }
}
