// What the Studio can ask for. The web app only shows and controls; every decision comes from the firmware core inside.
#include <emscripten/emscripten.h>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include "constants.h"
#include "geo.h"
#include "scenario.h"
#include "vectors_gen.h"
#ifndef COMMIT
#define COMMIT "none"
#endif
using namespace sim;
using namespace sanket;
#define API extern "C" EMSCRIPTEN_KEEPALIVE
static std::string out;
static std::vector<double> nums;
static void add(const char* f, ...) { char b[600]; va_list a; va_start(a, f); vsnprintf(b, sizeof b, f, a); va_end(a); out += b; }
static const char* tf(bool b) { return b ? "true" : "false"; }
static std::string quoted(const std::string& s) { std::string r = "\""; for (char c : s) { if (c == '"' || c == '\\') r += '\\'; r += c; } return r + "\""; }
static std::string hex(const uint8_t* p, size_t n) { std::string s; char b[3]; for (size_t i = 0; i < n; i++) { snprintf(b, 3, "%02x", p[i]); s += b; } return s; }

API const char* sk_version() { out = std::string(kFirmwareVersion) + "+" + COMMIT; return out.c_str(); }

API World* sk_create(const char* id, double seed, int trucks, double sight, const char* front, const char* rear, double kmh, int frontBox, int rearBox, int ignore) {
  Options o;
  o.scenario = id; o.seed = uint64_t(seed); o.trucksBetween = trucks; o.sightM = sight; o.frontType = front; o.rearType = rear; o.rearKmh = kmh; o.frontBox = frontBox; o.rearBox = rearBox;
  o.driver = ignore ? Driver::IGNORE : Driver::OBEY;
  return build(o).release();
}
API void sk_free(World* w) { delete w; }

static std::vector<std::pair<double, double>> pairs(const double* p, int n) { std::vector<std::pair<double, double>> v; for (int i = 0; i < n; i++) v.push_back({p[2 * i], p[2 * i + 1]}); return v; }
// Lay the same road test on a real road shape. Call before the first sk_run.
API void sk_set_road(World* w, const double* latlon, int n, double fraction) { w->road.setPolyline(pairs(latlon, n), fraction); }

// A recorded drive (GPX): a car follows the recorded track and times exactly, a truck has broken down on that same road
API World* sk_replay(const double* latlon, const double* seconds, int n, double fraction, double seed, int trucks) {
  auto w = std::make_unique<World>(uint64_t(seed));
  w->trucksBetween = trucks;
  w->road.setPolyline(pairs(latlon, n), fraction);
  if (w->road.kind != Road::POLYLINE) return nullptr;
  const double back = std::min(1050.0, w->road.origin - 1), v0 = 60 / 3.6, lead = back / v0 + v0 / Model::kNormalStop / 2;
  const int T = w->add("T", "truck", "1", -back, 60, Plan::STOP, int64_t(-lead * 1000));
  w->cars[size_t(T)]->breakdown = true;
  const int C = w->add("C", "car_older", "1", -w->road.origin, 0, Plan::REPLAY, 0);
  Vehicle& c = *w->cars[size_t(C)];
  double along = 0;
  for (int i = 0; i < n; i++) {
    if (i) along += dist({0, 0}, toLocal(latlon[2 * i - 2], latlon[2 * i - 1], latlon[2 * i], latlon[2 * i + 1]));
    c.trackT.push_back(seconds[i] - seconds[0]); c.trackX.push_back(along - w->road.origin);
  }
  c.driver = Driver::IGNORE;
  w->hazard = T; w->watch = C;
  w->t = -int64_t(lead + 1) * 1000;
  return w.release();
}

API void sk_run(World* w, double ms) { const int64_t end = w->t + int64_t(ms); while (w->t + Model::kStepMs <= end) w->step(); }
API double sk_time(World* w) { return w->seconds(); }
API double sk_length(const char* id) { return scenarioSeconds(id); }

API const char* sk_info(World* w) {
  out = "[";
  for (auto& c : w->cars) add("%s{\"id\":\"%s\",\"type\":\"%s\",\"name\":%s,\"box\":%s,\"lane\":\"%s\",\"vclass\":%d,\"attacker\":%s,\"role\":\"%s\",\"volts\":%d,\"lamps\":%d,\"watt\":%g}", c->index ? "," : "", c->id.c_str(), c->prof().id, quoted(c->prof().name).c_str(),
                              tf(c->box), c->lane.c_str(), int(c->prof().vclass), tf(c->plan == Plan::ATTACKER), c->index == w->hazard ? "hazard" : c->index == w->watch ? "watch" : "", c->prof().volts, c->prof().lampCount, c->prof().lampWatt);
  out += "]";
  return out.c_str();
}

constexpr int kFields = 20;
API int sk_fields() { return kFields; }
API const double* sk_frame(World* w) {                        // fast numbers for drawing, kFields per vehicle
  nums.clear();
  for (auto& c : w->cars) {
    const Status* s = c->fw ? &c->fw->status() : nullptr;
    const bool lamp = c->lampL || c->lampR || c->hazardBlinkOn();
    const bool here = w->t >= c->spawnMs;
    for (double v : {here ? c->x : 1e9, c->left, c->e, c->n, c->heading, c->kmh(), s ? double(int(s->state)) : -1, s ? double(s->alertLevel) : 0, lamp ? 1.0 : 0.0, c->buzz ? 1.0 : 0.0, w->t - c->txStart < 400 ? 1.0 : 0.0,
                     c->hit ? 1.0 : 0.0, s ? double(int(s->pod.triangle)) : 0, s ? double(int(s->pod.health)) : 0, w->t - c->clipMs < 2500 ? double(int(c->lastClip)) : 0, c->hitKmh, double(c->voices), double(c->sent), c->dead ? 1.0 : 0.0, c->a})
      nums.push_back(v);
  }
  return nums.data();
}

API const char* sk_detail(World* w, int i) {
  Vehicle& c = *w->cars[size_t(i)];
  out = "{";
  add("\"id\":\"%s\",\"kmh\":%.2f,\"x\":%.2f,\"volts\":%.3f,\"amp\":%.3f,\"blinkAh\":%.4f,\"soc\":%.4f,\"batteryAh\":%g,\"engine\":%s,\"wireCut\":%s,\"dead\":%s,\"gpsUnplugged\":%s,\"cutL\":%s,\"cutR\":%s,\"sealBroken\":%s,\"firstVoiceM\":%.1f,\"secondVoiceM\":%.1f,\"voices\":%d,\"sent\":%d,\"hit\":%s,\"hitKmh\":%.1f",
      c.id.c_str(), c.kmh(), c.x, c.wireCut ? 0 : c.volts(), c.ampNow, c.blinkAh, c.soc, c.batteryAh, tf(c.engine), tf(c.wireCut), tf(c.dead), tf(c.gpsUnplugged), tf(c.cutL), tf(c.cutR), tf(c.sealBroken), c.firstVoiceM, c.secondVoiceM, c.voices, c.sent, tf(c.hit), c.hitKmh);
  double gap;
  const int f = w->ahead(c, &gap);
  add(",\"ahead\":%d,\"gap\":%.1f,\"stopping\":%.1f,\"lampL\":%s,\"lampR\":%s,\"carFlasher\":%s,\"log\":[", f, f < 0 ? -1 : gap, stoppingDistanceM(c.kmh()), tf(c.lampL), tf(c.lampR), tf(c.hazardBlinkOn()));
  for (int k = std::max(0, c.flash.count() - 12); k < c.flash.count(); k++) { const LogEntry& e = c.flash.at(k); add("%s{\"utc\":%u,\"code\":%d,\"volts\":%.2f,\"pos\":%s}", out.back() == '[' ? "" : ",", e.utc, int(e.code), e.volts, tf(e.hasPosition)); }
  out += "],\"fw\":";
  if (!c.fw) { out += "null}"; return out.c_str(); }
  const Status& s = c.fw->status();
  add("{\"state\":%d,\"hasFix\":%s,\"engine\":%s,\"is24v\":%s,\"queueQuiet\":%s,\"lat\":%.7f,\"lon\":%.7f,\"kmh\":%.2f,\"heading\":%.1f,\"trailM\":%.0f,\"utc\":%u,\"tempId\":%u,\"sats\":%d,\"peers\":%d,\"volts\":%.3f,",
      int(s.state), tf(s.hasFix), tf(s.engineRunning), tf(s.is24v), tf(s.queueQuiet), s.lat, s.lon, s.speedKmh, s.headingDeg, s.trailM, s.utc, s.tempId, s.satellites, s.peers, s.volts);
  add("\"alertActive\":%s,\"level\":%d,\"lastReject\":%d,\"clip\":%d,\"lastWarning\":%d,\"warnings\":%u,\"blinking\":%s,\"buzzer\":%s,\"lowBattery\":%s,\"faultGps\":%s,\"faultL\":%s,\"faultR\":%s,\"seal\":%s,\"powerCut\":%s,\"powerHistory\":%s,\"triangle\":%d,\"health\":%d,\"outputs\":%d,\"duty\":%.5f,",
      tf(s.alertActive), s.alertLevel, int(s.lastReject), int(s.clip), int(s.lastWarning), s.warnings, tf(s.blinking), tf(s.buzzer), tf(s.lowBattery), tf(s.faultGps), tf(s.faultLampL), tf(s.faultLampR), tf(s.sealOpen), tf(s.powerCut), tf(s.powerHistoryBad), int(s.pod.triangle), int(s.pod.health), int(s.outputs), s.dutyUsed);
  add("\"n\":{\"sent\":%u,\"accepted\":%u,\"badCode\":%u,\"tooOld\":%u,\"impossible\":%u,\"busy\":%u,\"duty\":%u,\"quiet\":%u,\"behind\":%u},", s.n.sent, s.n.accepted, s.n.badCode, s.n.tooOld, s.n.impossible, s.n.busyWaits, s.n.dutyBlocked, s.n.quietSkips, s.n.behind);
  add("\"lastTx\":\"%s\",\"lastRx\":\"%s\",\"selfTest\":{\"running\":%s,\"passed\":%d},", s.lastTxMs ? hex(s.lastTx, kMsgSize).c_str() : "", s.lastRxMs ? hex(s.lastRx, kMsgSize).c_str() : "", tf(s.selfTestRunning), s.selfTestPassed);
  const View& v = s.alert;
  add("\"view\":{\"has\":%s,\"id\":%u,\"state\":%d,\"vclass\":%d,\"distance\":%.1f,\"lateral\":%.1f,\"headingDiff\":%.1f,\"closing\":%.1f,\"timeLeft\":%.1f,\"stopping\":%.1f,\"age\":%.1f,\"passed\":%s,\"level\":%d,\"checks\":[", tf(v.has), v.id, v.state, v.vclass, v.distanceM, v.lateralM, v.headingDiffDeg,
      v.closingKmh, v.timeLeftS, v.stoppingM, v.ageS, tf(v.passed), v.level);
  for (int k = 0; k < CHECK_COUNT; k++) add("%s{\"ok\":%s,\"value\":%.2f,\"limit\":%.2f}", k ? "," : "", tf(v.checks[k].ok), v.checks[k].value, v.checks[k].limit);
  out += "]}}}";
  return out.c_str();
}

API int sk_event_count(World* w) { return int(w->events.size()); }
API const char* sk_events(World* w, int from) {
  out = "[";
  for (size_t i = size_t(from); i < w->events.size(); i++) { const Event& e = w->events[i]; add("%s[%.2f,%d,%d,%d,%.2f,%.2f]", out.size() > 1 ? "," : "", double(e.t) / 1000, e.vehicle, e.kind, e.code, e.a, e.b); }
  out += "]";
  return out.c_str();
}
API int sk_radio_count(World* w) { return int(w->radio.size()); }
API const char* sk_radio(World* w, int from) {
  out = "[";
  for (size_t i = size_t(from); i < w->radio.size(); i++) {
    const RadioRecord& r = w->radio[i];
    add("%s{\"t\":%.2f,\"from\":%d,\"hex\":\"%s\",\"heard\":\"%s\",\"lost\":%d,\"collided\":%d,\"attack\":%s}", out.size() > 1 ? "," : "", double(r.t) / 1000, r.from, hex(r.bytes, kMsgSize).c_str(), r.heardBy.c_str(), r.lost, r.collided, tf(r.attack));
  }
  out += "]";
  return out.c_str();
}
API const char* sk_decode(const char* h) {                     // the firmware's own decoder
  uint8_t b[kMsgSize] = {0};
  if (strlen(h) != 2 * kMsgSize) return "null";
  for (size_t i = 0; i < kMsgSize; i++) { unsigned v = 0; sscanf(h + 2 * i, "%2x", &v); b[i] = uint8_t(v); }
  Message m;
  if (!decode(b, kMsgSize, reinterpret_cast<const uint8_t*>(kVectorKey), m)) return "{\"genuine\":false}";
  out.clear();
  add("{\"genuine\":true,\"version\":%d,\"state\":%d,\"vclass\":%d,\"id\":%u,\"lat\":%.7f,\"lon\":%.7f,\"heading\":%.1f,\"kmh\":%.1f,\"utc\":%u,\"trail\":[", m.version, m.state, m.vclass, m.id, m.lat, m.lon, m.headingDeg, m.speedKmh, m.utcOfDay);
  for (int i = 0; i < kTrailPoints; i++) add("%s[%.0f,%.0f]", i ? "," : "", m.trail[i].e, m.trail[i].n);
  out += "]}";
  return out.c_str();
}

enum { F_POWER = 0, F_LAMP_L, F_LAMP_R, F_SEAL, F_GPS, F_BATTERY, F_ENGINE, F_RELEASE, F_SELFTEST };
API void sk_fault(World* w, int i, int kind, double v) {       // changes the vehicle or its wires, never the firmware
  Vehicle& c = *w->cars[size_t(i)];
  switch (kind) {
    case F_POWER: if (v > 0) w->powerCut(i); else if (c.wireCut) w->powerReturn(i, -v); break;      // v = minus the seconds it was away
    case F_LAMP_L: c.cutL = v > 0; break;
    case F_LAMP_R: c.cutR = v > 0; break;
    case F_SEAL: c.sealBroken = v > 0; break;
    case F_GPS: c.gpsUnplugged = v > 0; break;
    case F_BATTERY: c.soc = v; c.engine = false; break;
    case F_ENGINE: c.engine = v > 0; break;
    case F_RELEASE: c.released = v > 0; if (v > 0) c.engine = true; break;
    case F_SELFTEST: if (c.fw) c.fw->startSelfTest(); break;
  }
}

API const double* sk_road(World* w, double x0, double x1, int n) {
  nums.clear();
  for (int i = 0; i < n; i++) { double e, nn, h; w->road.at(x0 + (x1 - x0) * i / (n - 1), 0, e, nn, h); nums.push_back(e); nums.push_back(nn); }
  return nums.data();
}
API double sk_stopping(double kmh) { return stoppingDistanceM(kmh); }

API const char* sk_scenario(const char* id, double seed) {
  const Result r = runScenario(id, uint64_t(seed));
  out = "{\"id\":\"" + r.id + "\",\"name\":" + quoted(r.name) + ",\"pass\":" + tf(r.pass) + ",\"rows\":[";
  for (size_t i = 0; i < r.rows.size(); i++) { const CheckRow& c = r.rows[i]; out += std::string(i ? "," : "") + "{\"check\":" + quoted(c.check) + ",\"expected\":" + quoted(c.expected) + ",\"measured\":" + quoted(c.measured) + ",\"pass\":" + tf(c.pass) + ",\"recordOnly\":" + tf(c.recordOnly) + "}"; }
  out += "]}";
  return out.c_str();
}
API double sk_approach(double kmh, int trucks, double seed) { const Approach a = approach(kmh, trucks, uint64_t(seed)); return a.warned ? a.firstM : -1; }

API int sk_vectors() {
  int ok = 0;
  for (const MsgVector& v : kVectors) {
    Message m;
    m.state = uint8_t(v.state); m.vclass = uint8_t(v.vclass); m.id = v.id; m.lat = v.lat; m.lon = v.lon; m.headingDeg = v.heading; m.speedKmh = v.speed; m.utcOfDay = uint32_t(v.utc);
    for (int k = 0; k < kTrailPoints; k++) m.trail[k] = {v.trail[k][0], v.trail[k][1]};
    uint8_t b[kMsgSize];
    encode(m, reinterpret_cast<const uint8_t*>(kVectorKey), b);
    ok += hex(b, kMsgSize) == v.hex;
  }
  return ok;
}
