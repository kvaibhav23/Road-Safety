// Host tests of the firmware core. Every test named in spec/04 "Tests that must exist" is here.
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "third_party/doctest.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <deque>
#include <fstream>
#include <functional>
#include <string>
#include "constants.h"
#include "geo.h"
#include "sanket.h"
#include "sha256.h"
#include "scenario.h"
#include "vectors_gen.h"
using namespace sanket;

static std::string hex(const uint8_t* p, size_t n) { std::string s; char b[3]; for (size_t i = 0; i < n; i++) { snprintf(b, 3, "%02x", p[i]); s += b; } return s; }
static const uint8_t* KEY = reinterpret_cast<const uint8_t*>(kVectorKey);

// A box on the bench: the test holds the clock, the GPS text, the radio and the battery.
struct Bench : Hal {
  uint32_t ms = 1000, utc = 1768458600;
  std::string gps;
  std::deque<std::vector<uint8_t>> in;
  std::vector<std::pair<uint32_t, std::vector<uint8_t>>> out;
  std::vector<LogEntry> logs;
  std::vector<std::pair<uint32_t, Clip>> clips;
  std::vector<SafePlace> safe;
  float volts = 14.1f;
  bool seal = true, busy = false, l = false, r = false, buzz = false, noFix = false, unplugged = false, hazard = false;
  int pulses = 0, beeps = 0;
  LampSense sense;
  Config conf;
  double lat = 25.93, lon = 80.8, kmh = 0, heading = 0;
  Sanket box{*this};
  Bench(VClass c = VClass::CAR, SoundType s = SoundType::SPEAKER, LampMode m = LampMode::DIRECT) { conf.vclass = c; conf.sound = s; conf.lampMode = m; memcpy(conf.key, KEY, 32); conf.entropy[0] = 7; }
  uint32_t millis() override { return ms; }
  int gpsRead() override { if (gps.empty()) return -1; int c = uint8_t(gps[0]); gps.erase(0, 1); return c; }
  bool radioBusy() override { return busy; }
  void radioSend(const uint8_t* p, size_t n) override { out.push_back({ms, {p, p + n}}); }
  int radioReceive(uint8_t* p, size_t, int* rssi) override { if (in.empty()) return 0; memcpy(p, in[0].data(), in[0].size()); int n = int(in[0].size()); in.pop_front(); *rssi = -80; return n; }
  float batteryVolts() override { return volts; }
  bool sealClosed() override { return seal; }
  LampSense lampSense() override { LampSense s = sense; if (hazard) s.left = s.right = SideSense::ON; return s; }
  void lamps(bool a, bool b) override { l = a; r = b; }
  void hazardPulse() override { pulses++; hazard = !hazard; }
  void playClip(Clip c, uint8_t) override { clips.push_back({ms, c}); }
  void buzzer(bool on) override { if (on && !buzz) beeps++; buzz = on; }
  void pod(PodState) override {}
  void logWrite(const LogEntry& e) override { logs.push_back(e); }
  bool loadConfig(Config& c) override { c = conf; c.safePlaces = safe.data(); c.safePlaceCount = safe.size(); return true; }
  void begin() { box.begin(); }
  void run(double seconds, double accel = 0) {                      // 20 ms ticks, one fix a second, moves along the heading
    for (int i = 0; i < int(seconds * 50 + 0.5); i++) {
      ms += 20;
      kmh = std::max(0.0, kmh + accel * 3.6 * 0.02);
      const double d = kmh / 3.6 * 0.02, h = heading * kPi / 180;
      lat += d * std::cos(h) / kMetresPerDeg; lon += d * std::sin(h) / (kMetresPerDeg * std::cos(lat * kPi / 180));
      if (ms % 1000 == 0) { utc++; if (!unplugged) gps += sim::nmeaSentences(lat, lon, kmh, heading, kmh > 1, utc, 9, !noFix); }
      box.tick();
    }
  }
  const Status& st() const { return box.status(); }
  int logCount(LogCode c) const { int n = 0; for (auto& e : logs) n += e.code == c; return n; }
  void driveThenStop(double v = 60) { kmh = v; run(70); run(v / 3.6 / 2 + 0.1, -2); kmh = 0; }
  // a message from another box, metres ahead of me on my own straight line
  std::vector<uint8_t> msg(double ahead, MsgState s, double speed = 0, bool trail = true, int ageS = 0, uint32_t id = 0xABCDEF, double side = 0) const {
    Message m;
    const double h = heading * kPi / 180, e = ahead * std::sin(h) + side * std::cos(h), n = ahead * std::cos(h) - side * std::sin(h);
    m.state = uint8_t(s); m.vclass = 1; m.id = id; m.headingDeg = heading; m.speedKmh = speed; m.utcOfDay = uint32_t(utc - ageS) % 86400;
    m.lat = lat + n / kMetresPerDeg; m.lon = lon + e / (kMetresPerDeg * std::cos(lat * kPi / 180));
    if (trail) for (int i = 0; i < 5; i++) m.trail[i] = {-k::trail::distances_m[i] * std::sin(h), -k::trail::distances_m[i] * std::cos(h)};
    std::vector<uint8_t> b(kMsgSize);
    encode(m, KEY, b.data());
    return b;
  }
};

TEST_CASE("HMAC-SHA256 gives the RFC 4231 answers") {
  uint8_t o[32];
  hmacSha256(reinterpret_cast<const uint8_t*>("Jefe"), 4, reinterpret_cast<const uint8_t*>("what do ya want for nothing?"), 28, o);
  CHECK(hex(o, 32) == "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843");
}

TEST_CASE("message vectors match byte for byte") {
  for (const MsgVector& v : kVectors) {
    Message m;
    m.state = uint8_t(v.state); m.vclass = uint8_t(v.vclass); m.id = v.id; m.lat = v.lat; m.lon = v.lon; m.headingDeg = v.heading; m.speedKmh = v.speed; m.utcOfDay = uint32_t(v.utc);
    for (int i = 0; i < 5; i++) m.trail[i] = {v.trail[i][0], v.trail[i][1]};
    uint8_t b[kMsgSize];
    encode(m, KEY, b);
    CHECK(hex(b, kMsgSize) == v.hex);
    Message d;
    REQUIRE(decode(b, kMsgSize, KEY, d));
    CHECK(d.id == v.id); CHECK(d.state == v.state); CHECK(d.vclass == v.vclass); CHECK(std::fabs(d.lat - v.lat) < 1e-6); CHECK(std::fabs(d.lon - v.lon) < 1e-6);
  }
}

TEST_CASE("a corrupted message is refused, whichever byte is hit") {
  uint8_t b[kMsgSize]; Message m; m.id = 5; m.lat = 25; m.lon = 80;
  encode(m, KEY, b);
  for (size_t i = 0; i < kMsgSize; i++) for (int bit = 0; bit < 8; bit++) { b[i] ^= uint8_t(1 << bit); Message d; CHECK_FALSE(decode(b, kMsgSize, KEY, d)); b[i] ^= uint8_t(1 << bit); }
  Message d; CHECK_FALSE(decode(b, 29, KEY, d));
  Bench x; x.kmh = 100; x.begin(); x.run(5);
  auto bad = x.msg(300, MsgState::STOPPED); bad[9] ^= 4; x.in.push_back(bad); x.run(2);
  CHECK(x.st().n.badCode == 1); CHECK(x.st().warnings == 0); CHECK(x.logCount(LogCode::BAD_MESSAGE) == 1);
}

TEST_CASE("1,000 random path checks agree with the Python reference within 1 m") {
  const char* file = std::getenv("PATH_CASES");
  std::ifstream f(file ? file : "build/path_cases.txt");
  REQUIRE_MESSAGE(f.good(), "run tools/gen_path_cases.py first");
  int n = 0, both = 0, silent = 0, wrong = 0;
  double worst = 0;
  std::string w[14];
  while (f >> w[0]) {
    for (int i = 1; i < 14; i++) f >> w[i];
    Point tr[5];
    for (int i = 0; i < 5; i++) tr[i] = {std::stod(w[2 * i]), std::stod(w[2 * i + 1])};
    const PathResult r = pathCheck(tr, {std::stod(w[10]), std::stod(w[11])}, std::stod(w[12]));
    n++;
    if (r.onPath != (w[13] != "none")) { wrong++; continue; }
    if (r.onPath) { both++; worst = std::max(worst, std::fabs(r.distanceM - std::stod(w[13]))); } else silent++;
  }
  MESSAGE(n << " cases: " << both << " on the path, " << silent << " not on the path, " << wrong << " disagreements, largest difference " << worst << " m");
  CHECK(n == 1000); CHECK(wrong == 0); CHECK(worst < 1.0); CHECK(both > 300);
}

TEST_CASE("NMEA: bad checksums, empty fields, no fix") {
  Nmea g; int got = 0;
  auto feed = [&](const std::string& s) { got = 0; for (char c : s) got += g.feed(c, 5); };
  feed(sim::nmeaSentences(25.93, 80.8, 90, 112.5, true, 1768458600, 9, true));
  CHECK(got == 1); CHECK(g.fix().valid); CHECK(std::fabs(g.fix().lat - 25.93) < 1e-6); CHECK(std::fabs(g.fix().speedKmh - 90) < 0.02); CHECK(g.fix().epoch == 1768458600u); CHECK(g.satellites() == 9);
  std::string s = sim::nmeaSentences(25.93, 80.8, 90, 112.5, true, 1768458600, 9, true); s[20] = s[20] == '1' ? '2' : '1';
  feed(s); CHECK(got == 0); CHECK(g.badSentences() >= 1);
  feed(sim::nmeaSentences(-33.5, -70.25, 0, 0, false, 1768458600, 9, true)); CHECK(g.fix().lat < -33.4); CHECK(g.fix().lon < -70.2); CHECK_FALSE(g.fix().hasHeading);
  feed(sim::nmeaSentences(0, 0, 0, 0, false, 1768458600, 0, false)); CHECK(got == 1); CHECK_FALSE(g.fix().valid);
  feed("$" + std::string(300, 'x') + "\r\n"); CHECK(got == 0);
}

TEST_CASE("states: driving, slow, stopped, possible breakdown, driving again") {
  Bench x; x.begin(); x.kmh = 60; x.run(5); CHECK(x.st().state == State::DRIVING);
  x.kmh = 15; x.run(1); CHECK(x.st().state == State::DRIVING); x.run(3); CHECK(x.st().state == State::SLOW); CHECK(x.out.size() >= 1);
  x.kmh = 0; x.run(2); CHECK(x.st().state == State::STOPPED);
  x.run(590); CHECK(x.st().state == State::STOPPED); x.run(20); CHECK(x.st().state == State::POSSIBLE_BREAKDOWN);
  bool said = false; for (auto& c : x.clips) said = said || c.second == Clip::LONG_STOP; CHECK(said);
  x.kmh = 10; x.run(3); CHECK(x.st().state == State::SLOW); CHECK_FALSE(x.st().blinking);          // creeping: lamps must not blink
  x.kmh = 30; x.run(2); CHECK(x.st().state == State::SLOW); x.run(3); CHECK(x.st().state == State::DRIVING);
}

TEST_CASE("GPS readings that come a little early do not cost a second") {
  Bench x; x.begin(); x.kmh = 60; x.run(5); REQUIRE(x.ms % 1000 == 0);
  auto fix = [&](double v, uint32_t after) { for (uint32_t i = 0; i < after / 20; i++) { x.ms += 20; x.box.tick(); } x.utc++; x.gps += sim::nmeaSentences(x.lat, x.lon, v, 0, true, x.utc, 9, true); x.box.tick(); };
  fix(15, 980); fix(12, 980); CHECK(x.st().state == State::DRIVING); fix(8, 980); CHECK(x.st().state == State::SLOW);       // 1.96 s after the first slow reading
}

TEST_CASE("a car that was never fast stays silent, a tractor does not need the highway test") {
  Bench car; car.begin(); car.kmh = 30; car.run(60); car.kmh = 0; car.run(60); CHECK(car.out.empty()); CHECK(car.st().state == State::DRIVING);
  Bench old; old.begin(); old.kmh = 60; old.run(10); old.run(3, -2.78); old.kmh = 30; old.run(310); old.kmh = 0; old.run(20); CHECK(old.out.empty());   // fast, but more than 5 minutes ago
  Bench t(VClass::TRACTOR); t.begin(); t.kmh = 18; t.run(10); CHECK(t.st().state == State::SLOW); CHECK(t.out.size() >= 3); CHECK_FALSE(t.st().blinking);
}

TEST_CASE("safe place, sleep and wake") {
  Bench x; x.kmh = 60;
  x.safe.push_back({int32_t((x.lat + 1100 / kMetresPerDeg) * 1e7), int32_t(x.lon * 1e7)});
  x.begin(); x.run(60); x.run(8.5, -2); x.kmh = 0; x.run(5);                                        // stops about 1070 m on, inside 60 m
  CHECK(x.st().state == State::SAFE); CHECK(x.out.empty()); x.run(30); CHECK_FALSE(x.st().blinking);
  x.volts = 12.6f; x.run(320); CHECK(x.st().state == State::SLEEP); CHECK(x.st().pod.health == Light::OFF);
  x.run(200); CHECK(x.st().state == State::SLEEP);
  x.volts = 14.1f; x.run(15); CHECK(x.st().state == State::SAFE);
  x.kmh = 60; x.run(10); CHECK(x.st().state == State::DRIVING);
}

TEST_CASE("sleep also ends when the 60 s look finds the vehicle somewhere else") {
  Bench x; x.safe.push_back({int32_t(x.lat * 1e7), int32_t(x.lon * 1e7)});
  x.volts = 12.6f; x.begin(); x.run(330); CHECK(x.st().state == State::SLEEP);
  x.lat += 0.01; x.run(130); CHECK(x.st().state == State::DRIVING);
}

TEST_CASE("start-up burst, period and jitter") {
  Bench x; x.begin(); x.driveThenStop(); x.run(120);
  REQUIRE(x.out.size() > 20);
  CHECK(std::abs(int(x.out[1].first - x.out[0].first) - 700) <= 20); CHECK(std::abs(int(x.out[2].first - x.out[1].first) - 700) <= 20);
  bool varies = false;
  for (size_t i = 3; i < x.out.size(); i++) { const int d = int(x.out[i].first - x.out[i - 1].first); CHECK(d >= 2700); CHECK(d <= 3320); varies = varies || d != int(x.out[3].first - x.out[2].first); }
  CHECK(varies);
}

TEST_CASE("listen before talk") {
  Bench x; x.begin(); x.busy = true; x.driveThenStop(); x.run(5); CHECK(x.out.empty()); CHECK(x.st().n.busyWaits > 10);
  x.busy = false; x.run(1); CHECK(x.out.size() >= 1);
}

TEST_CASE("duty limit holds under stress: 3 hours of stopping and starting") {
  Bench x(VClass::TRACTOR); x.begin();
  for (int i = 0; i < 720; i++) { x.kmh = 30; x.run(4.5); x.kmh = 0; x.run(10.5); }                 // a new burst every 15 s
  size_t worst = 0;
  for (size_t i = 0, j = 0; i < x.out.size(); i++) { while (x.out[i].first - x.out[j].first >= 3600000u) j++; worst = std::max(worst, i - j + 1); }
  const double duty = double(worst) * k::radio::airtime_ms / 3600000;
  MESSAGE(x.out.size() << " messages in 3 h, busiest hour " << worst << " messages = " << duty * 100 << " % airtime");
  CHECK(duty <= tune::kDutyLimit); CHECK(tune::kDutyLimit <= k::radio::duty_limit);
  // and a plain 3-hour breakdown
  Bench y; y.begin(); y.driveThenStop(); y.run(3 * 3600);
  worst = 0;
  for (size_t i = 0, j = 0; i < y.out.size(); i++) { while (y.out[i].first - y.out[j].first >= 3600000u) j++; worst = std::max(worst, i - j + 1); }
  CHECK(double(worst) * k::radio::airtime_ms / 3600000 <= tune::kDutyLimit); CHECK(worst > 440);
  uint32_t gap = 0;                                       // the limit must never make a broken-down vehicle fall silent
  for (size_t i = 1; i < y.out.size(); i++) gap = std::max(gap, y.out[i].first - y.out[i - 1].first);
  MESSAGE("3-hour breakdown: " << y.out.size() << " messages, busiest hour " << worst << " = " << double(worst) * k::radio::airtime_ms / 36000 << " % airtime, longest silence " << gap / 1000.0 << " s");
  CHECK(gap < 10000);
}

TEST_CASE("queue rule with 2 to 40 vehicles") {
  for (int n : {2, 3, 5, 10, 20, 40}) {
    sim::World w(uint64_t(n) + 77);
    for (int k = 0; k < n; k++) {
      const double rest = -2.0 * (n - 1 - k), lead = 1050 / (60 / 3.6) + 60 / 3.6 / 4;
      const int i = w.add("Q" + std::to_string(k + 1), "car_older", "1", -12.0 * k - 1050, 60, sim::Plan::STOP, int64_t((rest - lead) * 1000));
      w.cars[size_t(i)]->stopAtS = rest;
    }
    w.t = -160000 - w.t % 20; w.run(60);
    const int first = w.messages; std::vector<int> s0; for (auto& c : w.cars) s0.push_back(c->sent);
    w.run(180);
    const double rate = (w.messages - first) / 120.0;
    const int tail = w.cars.back()->sent - s0.back();
    int senders = 0; for (size_t i = 0; i < w.cars.size(); i++) senders += w.cars[i]->sent - s0[i] > 10;
    MESSAGE(n << " vehicles in a queue of " << 12 * (n - 1) << " m: " << rate << " messages/s, " << senders << " talking, last vehicle sent " << tail << " in 2 min");
    CHECK(tail >= 30);                                              // the last vehicle speaks for all
    CHECK(rate < 1.5);
    CHECK(senders <= 2 + 12 * (n - 1) / 200 * 2);
  }
}

TEST_CASE("temporary ID: changes every 10 minutes, never during a stop, new at each start") {
  Bench x; x.begin(); const uint32_t a = x.st().tempId; x.kmh = 60; x.run(590); CHECK(x.st().tempId == a); x.run(20); const uint32_t b = x.st().tempId; CHECK(b != a);
  x.driveThenStop(); const uint32_t c = x.st().tempId; x.run(1500); CHECK(x.st().tempId == c);
  Bench y; y.conf.entropy[0] = 8; y.begin(); CHECK(y.st().tempId != a);
}

TEST_CASE("first voice, louder voice, repeat, clear") {
  Bench x; x.kmh = 100; x.begin(); x.run(10); x.clips.clear();
  double gap = 700;
  int first = -1, loud = -1;
  for (int s = 0; s < 24; s++) {
    const uint32_t t0 = x.ms;
    x.in.push_back(x.msg(gap, MsgState::STOPPED)); x.run(1);
    auto at = [&](uint32_t ms) { return int(gap - (ms - t0) / 3600.0 * 100); };                      // true gap at the moment of the clip
    if (first < 0 && !x.clips.empty()) first = at(x.clips[0].first);
    if (loud < 0 && !x.clips.empty() && x.clips.back().second == Clip::BRAKE_NOW) loud = at(x.clips.back().first);
    gap -= 100 / 3.6;
  }
  CHECK(first <= 418); CHECK(first >= 385); CHECK(loud <= 223); CHECK(loud >= 190);
  CHECK(x.clips[0].second == Clip::STOPPED_AHEAD); CHECK(x.clips[1].first - x.clips[0].first == 4000);
  int alerting = 0; for (auto& m : x.out) { Message d; REQUIRE(decode(m.second.data(), m.second.size(), KEY, d)); alerting += d.state == 4; }
  CHECK(alerting == 1); CHECK(x.out.size() == 1);
  CHECK(x.st().pod.triangle == Light::RED);
  x.kmh = 35; x.run(2); CHECK_FALSE(x.st().alertActive); CHECK(x.st().pod.triangle == Light::OFF);
}

TEST_CASE("each rule on its own keeps the driver in peace") {
  auto quiet = [](double kmh, std::function<std::vector<uint8_t>(Bench&)> make) { Bench x; x.kmh = kmh; x.begin(); x.run(8); x.in.push_back(make(x)); x.run(3); return x.st().warnings == 0; };
  CHECK_FALSE(quiet(100, [](Bench& x) { return x.msg(300, MsgState::STOPPED); }));                              // the control: this one must warn
  CHECK(quiet(100, [](Bench& x) { return x.msg(300, MsgState::STOPPED, 0, true, 14); }));                       // too old
  CHECK(quiet(100, [](Bench& x) { return x.msg(300, MsgState::STOPPED, 0, true, 0, x.st().tempId); }));         // my own echo
  CHECK(quiet(100, [](Bench& x) { return x.msg(3300, MsgState::STOPPED); }));                                   // too far to be possible
  CHECK(quiet(100, [](Bench& x) { return x.msg(300, MsgState::STOPPED, 0, true, 0, 9, 32); }));                 // 32 m to the side
  CHECK(quiet(100, [](Bench& x) { return x.msg(-200, MsgState::STOPPED); }));                                   // behind me
  CHECK(quiet(45, [](Bench& x) { return x.msg(100, MsgState::STOPPED); }));                                     // I am slow
  CHECK(quiet(100, [](Bench& x) { return x.msg(200, MsgState::SLOW, 80); }));                                   // hardly closing
  CHECK(quiet(100, [](Bench& x) { return x.msg(600, MsgState::STOPPED); }));                                    // still far away
}

TEST_CASE("a stopped vehicle cannot jump") {
  Bench x; x.kmh = 100; x.begin(); x.run(8);
  x.in.push_back(x.msg(900, MsgState::STOPPED)); x.run(1); x.in.push_back(x.msg(300, MsgState::STOPPED)); x.run(1);
  CHECK(x.st().n.impossible == 1); CHECK(x.st().warnings == 0);
}

TEST_CASE("a sender with an empty trail uses the simple rule") {
  Bench x; x.kmh = 100; x.begin(); x.run(8); x.in.push_back(x.msg(350, MsgState::STOPPED, 0, false)); x.run(2); CHECK(x.st().warnings >= 1);
  Bench y; y.kmh = 100; y.begin(); y.run(8); y.in.push_back(y.msg(350, MsgState::STOPPED, 0, false, 0, 9, 25)); y.run(2); CHECK(y.st().warnings == 0);
  Bench z; z.kmh = 100; z.begin(); z.run(8); z.in.push_back(z.msg(-100, MsgState::STOPPED, 0, false)); z.run(2); CHECK(z.st().warnings == 0);
  Bench s; s.begin(); s.kmh = 60; s.run(3); s.kmh = 0; s.run(8); REQUIRE(!s.out.empty());            // just powered up, 50 m driven: sends zeros
  Message d; REQUIRE(decode(s.out[0].second.data(), kMsgSize, KEY, d)); CHECK_FALSE(d.hasTrail());
}

TEST_CASE("midnight: the clock goes from 86,399 to 0") {
  Bench x; x.utc = 1768521600 - 12; x.kmh = 100; x.begin(); x.run(11);                               // now 23:59:59
  auto before = x.msg(420, MsgState::STOPPED); x.run(3);                                            // sent before midnight, heard after
  x.in.push_back(before); x.run(1); CHECK(x.st().n.accepted == 1); CHECK(x.st().n.tooOld == 0); CHECK(x.st().warnings >= 1);
  x.in.push_back(x.msg(300, MsgState::STOPPED, 0, true, 20, 77)); x.run(1); CHECK(x.st().n.tooOld == 1);
}

TEST_CASE("the millisecond counter rolls over after 49.7 days") {
  Bench x; x.ms = 0xFFFFFFFFu - 90000; x.ms -= x.ms % 1000; x.begin(); x.driveThenStop(); x.run(60);
  CHECK(x.st().state == State::STOPPED); CHECK(x.st().blinking); CHECK(x.out.size() > 12);
}

TEST_CASE("GPS loss during an alert: carries on, then stops by itself") {
  Bench x; x.kmh = 100; x.begin(); x.run(8); x.in.push_back(x.msg(400, MsgState::STOPPED)); x.run(2); REQUIRE(x.st().alertActive); CHECK(x.st().alertLevel == 1);
  x.unplugged = true; x.run(7); CHECK(x.st().alertActive); CHECK(x.st().alertLevel == 2);             // 400 m less 7 to 9 s of driving: louder, from the last speed
  x.run(8); CHECK_FALSE(x.st().alertActive);
  Bench y; y.kmh = 100; y.begin(); y.run(8); y.unplugged = true; y.run(12); y.in.push_back(y.msg(50, MsgState::STOPPED)); y.run(3);
  CHECK(y.st().n.accepted == 1); CHECK(y.st().warnings == 0);                                         // my last known position is 12 s old: do not start a warning from it
}

TEST_CASE("GPS fault after 10 minutes, only with the engine running") {
  Bench x; x.begin(); x.run(5); x.unplugged = true; x.run(590); CHECK_FALSE(x.st().faultGps); x.run(20); CHECK(x.st().faultGps);
  CHECK(x.logCount(LogCode::GPS_LOST) == 1); CHECK(x.st().pod.health == Light::RED); CHECK(x.clips.back().second == Clip::FAULT_GPS);
  x.unplugged = false; x.run(3); CHECK_FALSE(x.st().faultGps); CHECK(x.st().pod.health == Light::GREEN);
  Bench y; y.volts = 12.6f; y.begin(); y.unplugged = true; y.run(700); CHECK_FALSE(y.st().faultGps);
}

TEST_CASE("lamps: 75 flashes a minute after 10 s, both sides, off when moving") {
  Bench x; x.begin(); x.driveThenStop(); x.run(8); CHECK_FALSE(x.st().blinking); x.run(4); CHECK(x.st().blinking);
  int flashes = 0; bool was = x.l; for (int i = 0; i < 3000; i++) { x.run(0.02); if (x.l && !was) flashes++; was = x.l; CHECK(x.l == x.r); }
  CHECK(std::abs(flashes - 75) <= 1);
  x.kmh = 30; x.run(5); CHECK_FALSE(x.st().blinking); CHECK_FALSE(x.l);
}

TEST_CASE("hard braking blinks at once, normal braking does not") {
  Bench x; x.begin(); x.kmh = 60; x.run(10); x.run(2.4, -7); x.kmh = 0; x.run(1.2); CHECK(x.st().blinking);
  Bench y; y.begin(); y.kmh = 60; y.run(10); y.run(5.6, -3); y.kmh = 0; y.run(1.2); CHECK_FALSE(y.st().blinking);
}

TEST_CASE("hard braking on a highway is told to the vehicles behind at once") {
  Bench x; x.begin(); x.kmh = 60; x.run(10); REQUIRE(x.out.empty());
  const uint32_t t0 = x.ms; x.run(2.4, -7);
  REQUIRE(!x.out.empty()); CHECK(x.out[0].first - t0 <= 1300); CHECK(x.st().state == State::DRIVING);      // long before "under 20 km/h for 2 s"
  Bench soft; soft.begin(); soft.kmh = 60; soft.run(10); soft.run(2.4, -3); CHECK(soft.out.empty());                // normal braking says nothing
  Bench town; town.begin(); town.kmh = 35; town.run(60); town.run(1.2, -7); town.run(1); CHECK(town.out.empty());   // nor does a town
  Bench on; on.begin(); on.kmh = 90; on.run(10); on.run(1.2, -7); on.kmh = 60; on.run(8); const size_t n = on.out.size(); CHECK(n >= 3); on.run(20); CHECK(on.out.size() == n);   // drives on: stops telling
}

TEST_CASE("battery: lamps stop to save it, the radio goes on") {
  struct C { VClass c; float ok, low; } cs[] = {{VClass::CAR, 12.2f, 11.7f}, {VClass::TWO_WHEELER, 12.2f, 11.9f}, {VClass::HEAVY, 24.4f, 23.5f}};
  for (auto& c : cs) {
    Bench x(c.c, c.c == VClass::TWO_WHEELER ? SoundType::BUZZER : SoundType::SPEAKER); x.volts = c.ok * 1.0f; x.begin(); x.driveThenStop(); x.run(15); CHECK(x.st().blinking);
    x.volts = c.low; x.run(15); CHECK_FALSE(x.st().blinking); CHECK(x.logCount(LogCode::LOW_BATTERY) == 1);
    const size_t n = x.out.size(); x.volts = c.ok; x.run(30); CHECK_FALSE(x.st().blinking); CHECK(x.out.size() > n + 5);     // voltage recovers without the load: stay off
  }
}

TEST_CASE("two-wheelers stop blinking after 20 minutes, the radio goes on") {
  Bench x(VClass::TWO_WHEELER, SoundType::BUZZER); x.volts = 12.7f; x.begin(); x.driveThenStop(50); x.run(1180); CHECK(x.st().blinking); x.run(40); CHECK_FALSE(x.st().blinking);
  const size_t n = x.out.size(); x.run(60); CHECK(x.out.size() >= n + 6); CHECK(x.clips.empty());
}

TEST_CASE("HAZ_PULSE: presses the button once, checks the lamps, presses again to stop") {
  Bench x(VClass::CAR, SoundType::SPEAKER, LampMode::HAZ_PULSE); x.begin(); x.driveThenStop(); x.run(20); CHECK(x.pulses == 1); CHECK(x.hazard); CHECK(x.st().blinking); CHECK_FALSE(x.l);
  x.kmh = 40; x.run(12); CHECK(x.pulses == 2); CHECK_FALSE(x.hazard);
  Bench y(VClass::CAR, SoundType::SPEAKER, LampMode::HAZ_PULSE); y.begin(); y.hazard = true; y.driveThenStop(); y.run(30); CHECK(y.pulses == 0);      // the driver pressed it already
}

TEST_CASE("lamp wire, seal and power faults reach the log and the light") {
  Bench x; x.begin(); x.kmh = 50; x.run(5); CHECK(x.st().pod.health == Light::GREEN);
  x.sense.left = SideSense::OPEN; x.run(4); CHECK(x.logCount(LogCode::LAMP_L_OPEN) == 1); CHECK(x.logCount(LogCode::LAMP_R_OPEN) == 0); CHECK(x.st().pod.health == Light::RED); CHECK(x.clips.back().second == Clip::FAULT_LAMP);
  x.sense.left = SideSense::OK; x.run(1); CHECK(x.st().pod.health == Light::GREEN);
  x.sense.right = SideSense::OPEN; x.run(4); CHECK(x.logCount(LogCode::LAMP_R_OPEN) == 1); x.sense.right = SideSense::OK; x.run(1);
  x.seal = false; x.run(1); CHECK(x.logCount(LogCode::SEAL_OPEN) == 1); CHECK(x.logs.back().hasPosition); CHECK(x.st().pod.health == Light::RED); x.seal = true;
  x.volts = 0; x.run(0.06); CHECK(x.logCount(LogCode::POWER_CUT) == 1); CHECK(x.logs.back().hasPosition);
  for (auto& e : x.logs) if (e.code != LogCode::POWER_CUT && e.code != LogCode::SEAL_OPEN) CHECK_FALSE(e.hasPosition);
}

TEST_CASE("power history: short cut green, long or repeated cut red, self-test clears it") {
  auto light = [](std::vector<LogEntry> log) { Bench x; x.conf.storedLog = log.data(); x.conf.storedLogCount = log.size(); x.begin(); x.run(5); return x.st().pod.health; };
  const uint32_t now = 1768458600;
  auto cut = [](uint32_t t) { LogEntry e; e.code = LogCode::POWER_CUT; e.utc = t; return e; };
  auto start = [](uint32_t t) { LogEntry e; e.code = LogCode::START; e.utc = t; return e; };
  LogEntry ok; ok.code = LogCode::SELF_TEST_OK; ok.utc = now - 50;
  CHECK(light({cut(now - 100)}) == Light::GREEN);
  CHECK(light({cut(now - 90000)}) == Light::RED);
  CHECK(light({cut(now - 90000), start(now - 200)}) == Light::RED);                                  // stays red after the next start
  CHECK(light({cut(now - 90000), start(now - 200), ok}) == Light::GREEN);
  CHECK(light({cut(now - 5000), start(now - 4000), cut(now - 3000), start(now - 2000), cut(now - 1000)}) == Light::GREEN);
  CHECK(light({cut(now - 7000), start(now - 6000), cut(now - 5000), start(now - 4000), cut(now - 3000), start(now - 2000), cut(now - 1000)}) == Light::RED);
}

TEST_CASE("the stopped driver is told when someone behind is coming fast") {
  Bench x; x.begin(); x.driveThenStop(); x.run(5); x.clips.clear();
  x.in.push_back(x.msg(-200, MsgState::ALERTING, 100, true, 0, 42)); x.run(1); REQUIRE(x.clips.size() == 1); CHECK(x.clips[0].second == Clip::BEHIND);
  x.in.push_back(x.msg(-150, MsgState::ALERTING, 100, true, 0, 42)); x.run(1); CHECK(x.clips.size() == 1);
  const size_t sent = x.out.size(); x.run(9); CHECK(x.out.size() >= sent + 2);                       // an alerting car behind must not silence me
}

TEST_CASE("buzzer patterns replace speech on open vehicles") {
  Bench x(VClass::TWO_WHEELER, SoundType::BUZZER); x.kmh = 70; x.begin(); x.run(8); const int ready = x.beeps; CHECK(ready == 1);
  x.in.push_back(x.msg(280, MsgState::STOPPED)); x.run(3.6); CHECK(x.beeps - ready == 6); CHECK(x.clips.empty());
  Bench y(VClass::TWO_WHEELER, SoundType::BUZZER); y.begin(); y.driveThenStop(50); y.run(5); const int b = y.beeps;
  y.in.push_back(y.msg(-150, MsgState::ALERTING, 90, true, 0, 42)); y.run(4); CHECK(y.beeps - b == 3);          // BEHIND: long beeps
}

TEST_CASE("tractor parked for an hour with the engine off goes quiet") {
  Bench x(VClass::TRACTOR, SoundType::BUZZER); x.volts = 12.7f; x.begin(); x.kmh = 18; x.run(60); x.kmh = 0; x.run(3000); const size_t a = x.out.size(); CHECK(a > 400);
  x.run(800); const size_t b = x.out.size(); x.run(300); CHECK(x.out.size() == b); CHECK_FALSE(x.st().blinking);
}

TEST_CASE("self-test passes on a good box and names what is wrong on a bad one") {
  struct Good : Bench { LampSense lampSense() override { LampSense s; s.left = l ? SideSense::ON : SideSense::OK; s.right = r ? SideSense::ON : SideSense::OK; return s; } };
  Good x; x.begin(); x.run(5); x.box.startSelfTest(); x.run(12); CHECK(x.st().selfTestPassed == TEST_ALL); CHECK(x.logCount(LogCode::SELF_TEST_OK) == 1);
  Bench y; y.begin(); y.run(5); y.box.startSelfTest(); y.run(12); CHECK((y.st().selfTestPassed & (TEST_LEFT | TEST_RIGHT)) == 0); CHECK(y.logCount(LogCode::SELF_TEST_OK) == 0);
}

TEST_CASE("alert level and stopping distance equal the reference") {
  CHECK(alertLevel(420, 100, 0) == 0); CHECK(alertLevel(416, 100, 0) == 1); CHECK(alertLevel(223, 100, 0) == 1); CHECK(alertLevel(222, 100, 0) == 2);
  CHECK(alertLevel(100, 49, 0) == 0); CHECK(alertLevel(100, 80, 55) == 0);
  CHECK(std::fabs(stoppingDistanceM(100) - 184.2) < 0.05); CHECK(std::fabs(stoppingDistanceM(120) - 251.9) < 0.05);
}

TEST_CASE("same seed, same result") {
  const sim::Result a = sim::runScenario("S05", 9), b = sim::runScenario("S05", 9);
  REQUIRE(a.rows.size() == b.rows.size());
  for (size_t i = 0; i < a.rows.size(); i++) CHECK(a.rows[i].measured == b.rows[i].measured);
}
