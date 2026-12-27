#include "world.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include "constants.h"
#include "geo.h"
#include "scenarios_gen.h"
#include "vectors_gen.h"
namespace sim {
using namespace sanket;
namespace {
constexpr double kDt = Model::kStepMs / 1000.0;
double rad(double d) { return d * kPi / 180; }
bool isWarning(Clip c) { return c == Clip::STOPPED_AHEAD || c == Clip::SLOW_AHEAD || c == Clip::BRAKE_NOW; }
}  // namespace

uint64_t Rng::next() {
  uint64_t z = (s += 0x9E3779B97F4A7C15ull);
  z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
  z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
  return z ^ (z >> 31);
}
double Rng::gauss() { return std::sqrt(-2 * std::log(1 - uni())) * std::cos(2 * kPi * uni()); }

int profileIndex(const std::string& id) {
  for (int i = 0; i < kProfileCount; i++) if (id == kProfiles[i].id) return i;
  return 0;
}

// ------------------------------------------------------------------------------------------------ road
void Road::at(double x, double left, double& e, double& n, double& h) const {
  double ce, cn;
  if (kind == POLYLINE && pts.size() > 1) {
    const double s = origin + x;
    size_t i = size_t(std::upper_bound(along.begin(), along.end(), s) - along.begin());
    i = std::min(std::max<size_t>(i, 1), pts.size() - 1);
    const double L = along[i] - along[i - 1], f = L > 0 ? (s - along[i - 1]) / L : 0;
    const Point a = pts[i - 1], b = pts[i];
    ce = a.e + (b.e - a.e) * f; cn = a.n + (b.n - a.n) * f;
    h = std::atan2(b.e - a.e, b.n - a.n) * 180 / kPi;
  } else if (kind == CURVE) {                                   // right bend from 1300 m before the hazard to 300 m after it
    const double x0 = -1300, x1 = 300, h1 = rad(bearing), c = std::min(std::max(x, x0), x1);
    auto arc = [&](double q, double& ae, double& an) {          // bearing is the direction at x = 0
      const double t0 = h1, t1 = h1 + q / radius;
      ae = radius * (std::cos(t0) - std::cos(t1)); an = radius * (std::sin(t1) - std::sin(t0));
    };
    arc(c, ce, cn);
    const double hr = h1 + c / radius;
    ce += (x - c) * std::sin(hr); cn += (x - c) * std::cos(hr);
    h = hr * 180 / kPi;
  } else { ce = x * std::sin(rad(bearing)); cn = x * std::cos(rad(bearing)); h = bearing; }
  e = ce - left * std::cos(rad(h)); n = cn + left * std::sin(rad(h));
  h = std::fmod(h + 720, 360);
}

void Road::setPolyline(const std::vector<std::pair<double, double>>& ll, double frac) {
  kind = POLYLINE; pts.clear(); along.clear();
  if (ll.size() < 2) { kind = STRAIGHT; return; }
  lat0 = ll[ll.size() / 2].first; lon0 = ll[ll.size() / 2].second;
  for (auto& p : ll) {
    const Point q = toLocal(lat0, lon0, p.first, p.second);
    if (!pts.empty() && dist(pts.back(), q) < 0.5) continue;
    along.push_back(pts.empty() ? 0 : along.back() + dist(pts.back(), q));
    pts.push_back(q);
  }
  origin = along.back() * frac;
}

// ------------------------------------------------------------------------------------------------ one vehicle
std::string nmeaSentences(double lat, double lon, double kmh, double heading, bool hasHeading, uint32_t utc, int sats, bool valid) {
  const uint32_t d = utc % 86400;
  int64_t z = int64_t(utc / 86400) + 719468;                    // civil date from days
  const int64_t era = z / 146097, doe = z - era * 146097, yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  const int64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153;
  const int day = int(doy - (153 * mp + 2) / 5 + 1), mon = int(mp < 10 ? mp + 3 : mp - 9), yr = int(yoe + era * 400 + (mon <= 2));
  auto ang = [](double v, int w, char pos, char neg) {
    const char h = v < 0 ? neg : pos;
    const int64_t m5 = std::llround(std::fabs(v) * 60 * 1e5);   // minutes x 10^5
    char b[32];
    snprintf(b, sizeof b, "%0*d%02d.%05d,%c", w, int(m5 / 6000000), int(m5 % 6000000 / 100000), int(m5 % 100000), h);
    return std::string(b);
  };
  char hms[24], crs[16] = "", body[160];
  snprintf(hms, sizeof hms, "%02u%02u%02u.00", d / 3600, d / 60 % 60, d % 60);
  if (hasHeading) snprintf(crs, sizeof crs, "%.2f", heading);
  std::string out;
  auto put = [&](const char* s) {
    uint8_t c = 0;
    for (const char* p = s; *p; p++) c ^= uint8_t(*p);
    char tail[8];
    snprintf(tail, sizeof tail, "*%02X\r\n", c);
    out += std::string("$") + s + tail;
  };
  const std::string la = valid ? ang(lat, 2, 'N', 'S') : ",", lo = valid ? ang(lon, 3, 'E', 'W') : ",";
  snprintf(body, sizeof body, "GPRMC,%s,%c,%s,%s,%.2f,%s,%02d%02d%02d,,,%c", hms, valid ? 'A' : 'V', la.c_str(), lo.c_str(), kmh / 1.852, crs, day, mon, yr % 100, valid ? 'A' : 'N');
  put(body);
  snprintf(body, sizeof body, "GPGGA,%s,%s,%s,%d,%02d,0.9,110.0,M,-55.0,M,,", hms, la.c_str(), lo.c_str(), valid ? 1 : 0, valid ? sats : 0);
  put(body);
  return out;
}

double Vehicle::volts() const {
  const double k = prof().volts / 12.0;
  if (engine) return 14.1 * k - ampNow * 0.01;
  return (11.7 + 1.1 * soc) * k - ampNow * 0.02 * k;           // lead-acid: 12.8 V full, 11.7 V empty, small sag under load
}
bool Vehicle::hazardBlinkOn() const { return hazSwitch && ((w->t - hazMs) % 700) < 350; }

void Vehicle::boot() {
  bootMs = w->t;
  flashView.clear();
  for (int i = 0; i < flash.count(); i++) flashView.push_back(flash.at(i));
  fw = std::make_unique<Sanket>(*this);
  seenWarnings = 0; inbox.clear(); dead = false; buzz = lampL = lampR = false;
  fw->begin();
}
uint32_t Vehicle::millis() { return uint32_t(w->t - bootMs + 200); }
int Vehicle::gpsRead() {                                        // 9600 baud: 0.96 bytes per ms
  if (gpsUnplugged || uartPos >= uart.size()) return -1;
  if (double(uartPos + 1) > double(w->t - uartMs) * (k::gps::baud / 10000.0)) return -1;
  return uint8_t(uart[uartPos++]);
}
bool Vehicle::radioBusy() {
  if (txEnd > w->t) return true;
  for (const auto& a : w->air_) {
    if (a.end <= w->t || a.start >= w->t || a.from == index) continue;      // started in this same instant: cannot be heard yet
    const Vehicle& o = *w->cars[size_t(a.from)];
    if (w->heardProbability(std::hypot(o.e - e, o.n - n)) > 0.35) return true;
  }
  return false;
}
void Vehicle::radioSend(const uint8_t* p, size_t len) { if (len == kMsgSize) { sent++; w->transmit(index, p, false); } }
int Vehicle::radioReceive(uint8_t* p, size_t max, int* rssi) {
  if (inbox.empty()) return 0;
  const size_t len = std::min(max, inbox.front().size());
  memcpy(p, inbox.front().data(), len);
  if (rssi) *rssi = -90;
  inbox.erase(inbox.begin());
  return int(len);
}
float Vehicle::batteryVolts() { return wireCut ? 0.0f : float(volts()); }
LampSense Vehicle::lampSense() {
  LampSense s;
  const bool on = hazardBlinkOn();
  s.left = cutL ? SideSense::OPEN : (lampL || on) ? SideSense::ON : SideSense::OK;
  s.right = cutR ? SideSense::OPEN : (lampR || on) ? SideSense::ON : SideSense::OK;
  return s;
}
void Vehicle::hazardPulse() { hazSwitch = !hazSwitch; hazMs = w->t; }
void Vehicle::playClip(Clip c, uint8_t vol) { clips++; lastClip = c; clipMs = w->t; w->event(index, EV_CLIP, int(c), vol); }
void Vehicle::buzzer(bool on) { if (on && !buzz) { buzzes++; buzzRose = true; } buzz = on; }
void Vehicle::logWrite(const LogEntry& en) { flash.add(en); w->event(index, EV_LOG, int(en.code), en.volts, en.hasPosition); }
bool Vehicle::loadConfig(Config& c) {
  const Profile& p = prof();
  c.vclass = p.vclass; c.lampMode = p.lampMode; c.sound = p.sound;
  memcpy(c.key, w->key(), 32);
  for (uint8_t& b : c.entropy) b = uint8_t(misc.next());
  c.safePlaces = w->safePlaces.data(); c.safePlaceCount = w->safePlaces.size();
  c.storedLog = flashView.data(); c.storedLogCount = flashView.size();
  return true;
}

// ------------------------------------------------------------------------------------------------ the world
const uint8_t* World::key() const { return reinterpret_cast<const uint8_t*>(kVectorKey); }
void World::event(int v, int kind, int code, double a, double b) { events.push_back({t, v, kind, code, a, b}); }

int World::add(const std::string& id, const std::string& type, const std::string& lane, double x, double kmh, Plan plan, int64_t spawn) {
  auto c = std::make_unique<Vehicle>();
  c->w = this; c->index = int(cars.size()); c->id = id; c->profile = profileIndex(type); c->plan = plan; c->lane = lane;
  c->dir = lane == "-1" ? -1 : 1;
  c->left = lane == "-1" ? -Model::kLaneRight : lane == "service" ? Model::kServiceLeft : lane.rfind("beside", 0) == 0 ? std::atof(lane.c_str() + 6) : 0;
  c->x = x; c->cruise = c->v = kmh / 3.6; c->spawnMs = spawn;
  const uint64_t h = seed * 1000003ull + uint64_t(c->index) * 7919ull;
  c->gpsRng = Rng(h + 11); c->misc = Rng(h + 23);
  c->ge = c->gpsRng.gauss() * Model::kGpsSigmaM; c->gn = c->gpsRng.gauss() * Model::kGpsSigmaM;
  c->nextFixMs = spawn + int64_t(c->gpsRng.uni() * 1000);
  const VClass vc = c->prof().vclass;
  c->batteryAh = vc == VClass::HEAVY ? 120 : vc == VClass::TWO_WHEELER ? 5 : vc == VClass::THREE_WHEELER ? 32 : vc == VClass::TRACTOR ? 75 : 45;
  cars.push_back(std::move(c));
  return cars.back()->index;
}

double World::heardProbability(double d) const {
  const double* p = trucksBetween ? kHeard_trucks_between : kHeard_clear;
  return p[0] / (1 + std::exp((d - p[1]) / p[2]));
}

int World::ahead(const Vehicle& me, double* gap) const {
  int best = -1;
  double g = 1e9;
  for (const auto& o : cars) {
    if (o->index == me.index || o->lane != me.lane || o->plan == Plan::ATTACKER || t < o->spawnMs) continue;
    const double d = (o->x - me.x) * me.dir;
    if (d > 0 && d < g) { g = d; best = o->index; }
  }
  if (gap) *gap = g;
  return best;
}

void World::transmit(int from, const uint8_t* p, bool attack) {
  Air a;
  a.from = from; a.start = t; a.end = t + int64_t(std::ceil(k::radio::airtime_ms)); a.rec = radio.size(); a.attack = attack;
  memcpy(a.bytes, p, kMsgSize);
  air_.push_back(a);
  cars[size_t(from)]->txStart = t; cars[size_t(from)]->txEnd = a.end;
  RadioRecord r;
  r.t = t; r.from = from; r.attack = attack;
  memcpy(r.bytes, p, kMsgSize);
  if (!keepRadio) radio.clear(), air_.back().rec = 0;
  radio.push_back(r);
  txCount++;
  if (t >= 0 && !attack) messages++;
}

void World::deliver() {
  for (size_t i = 0; i < air_.size(); i++) {
    Air& a = air_[i];
    if (a.end > t || a.end <= t - Model::kStepMs) continue;                // finishes in this step
    const Vehicle& s = *cars[size_t(a.from)];
    RadioRecord& rec = radio[a.rec];
    const bool tail = a.from == lastInQueue && watch >= 0 && std::fabs(cars[size_t(watch)]->x - s.x) < 500 && a.start >= 0;
    if (tail) tailSent++;
    for (auto& r : cars) {
      if (r->index == a.from || !r->fw || r->dead || t < r->spawnMs) continue;
      bool clash = r->txStart < a.end && r->txEnd > a.start;               // half duplex: I was talking
      for (const Air& o : air_) {
        if (&o == &a || o.from == r->index || o.start >= a.end || o.end <= a.start) continue;
        const Vehicle& q = *cars[size_t(o.from)];
        if (std::hypot(q.e - r->e, q.n - r->n) < Model::kCollisionRangeM) clash = true;
      }
      Rng dice(seed * 31 + uint64_t(a.start + 1000000) * 131 + uint64_t(a.from) * 17 + uint64_t(r->index));       // same luck with and without a box
      const bool heard = dice.uni() < heardProbability(std::hypot(s.e - r->e, s.n - r->n));
      if (clash) { rec.collided++; continue; }
      if (!heard) { rec.lost++; continue; }
      r->inbox.emplace_back(a.bytes, a.bytes + kMsgSize);
      rec.heardBy += (rec.heardBy.empty() ? "" : " ") + r->id;
      if (tail && r->index == watch) tailHeard++;
    }
  }
  air_.erase(std::remove_if(air_.begin(), air_.end(), [&](const Air& a) { return a.end < t - 200; }), air_.end());
}

void World::attacker(Vehicle& c) {                                         // S12: wrong key, then an old recording with the right key
  if (t < 0 || t % 1500 != 0) return;
  Message m;
  m.state = uint8_t(MsgState::STOPPED); m.vclass = 1; m.id = 0xBAD000 + uint32_t(t / 1500 % 2);
  const double c0 = std::cos(rad(road.lat0));
  m.lat = road.lat0 + c.n / kMetresPerDeg; m.lon = road.lon0 + c.e / (kMetresPerDeg * c0); m.headingDeg = c.heading;
  for (int i = 0; i < kTrailPoints; i++) {
    double e, n, h;
    road.at(c.x - k::trail::distances_m[i], c.left, e, n, h);
    m.trail[i] = {e - c.e, n - c.n};
  }
  uint8_t bad[32], out[kMsgSize];
  memcpy(bad, key(), 32);
  const bool replay = (t / 1500) % 2;
  if (!replay) bad[0] ^= 0x55;
  m.utcOfDay = (utc() - (replay ? 120 : 0)) % 86400;
  encode(m, bad, out);
  transmit(c.index, out, true);
}

void World::move(Vehicle& c) {
  if (c.plan == Plan::ATTACKER || c.plan == Plan::PARKED) { c.v = 0; road.at(c.x, c.left, c.e, c.n, c.heading); return; }
  const double before = c.v, ts = seconds();
  auto toward = [&](double target, double rate) { if (c.v > target) c.v = std::max(target, c.v - rate * kDt); else c.v = std::min(target, c.v + rate * kDt); };
  if (c.plan == Plan::REPLAY) {
    size_t i = size_t(std::upper_bound(c.trackT.begin(), c.trackT.end(), ts) - c.trackT.begin());
    i = std::min(std::max<size_t>(i, 1), c.trackT.size() - 1);
    const double dt = c.trackT[i] - c.trackT[i - 1], f = std::min(1.0, std::max(0.0, dt > 0 ? (ts - c.trackT[i - 1]) / dt : 0));
    const double nx = c.trackX[i - 1] + (c.trackX[i] - c.trackX[i - 1]) * f;
    const double inst = dt > 0 && ts < c.trackT.back() ? (c.trackX[i] - c.trackX[i - 1]) / dt : 0;
    toward(std::max(0.0, inst), 4.0);
    c.x = nx;
  } else {
    if (c.released) toward(c.cruise, 1.2);
    else if (c.plan == Plan::STOP) {
      // follows the exact curve that ends at rest at x = its stop point at stopAtS
      const double left = c.stopAtS - ts, tb = c.cruise / Model::kNormalStop;
      c.v = left <= 0 ? 0 : left < tb ? left * Model::kNormalStop : c.cruise;
    } else if (c.plan == Plan::HARD_BRAKE) { if (ts >= c.stopAtS) toward(0, Model::kHardBrake); }
    else if (c.plan == Plan::TOWN) {
      if (t >= c.townMs) { c.townMs = t + int64_t(c.misc.range(8, 40) * 1000); c.townTarget = c.misc.uni() < 0.3 ? 0 : c.misc.range(5, c.townMax) / 3.6; }
      toward(c.townTarget, 1.5);
    } else if (c.driver == Driver::OBEY) {
      double gap;
      const int f = ahead(c, &gap);
      const double fv = f >= 0 ? cars[size_t(f)]->v : 0;
      if (f >= 0 && !c.hit) {
        const Vehicle& h = *cars[size_t(f)];
        const double see = h.lampL || h.lampR || h.blinkingNow ? std::max(sightM, std::min(sightM * 3, 400.0)) : sightM;       // blinking lamps are seen from further away
        if (gap < see && c.v > fv + 2 && c.reactMs < 0) c.reactMs = t + int64_t(k::stopping_distance::reaction_s * 1000);
        if (c.reactMs >= 0 && t >= c.reactMs) {
          if (!c.braking) { c.braking = true; event(c.index, EV_BRAKE, 0, gap, c.kmh()); }
          const double brake = k::stopping_distance::braking_ms2, room = gap - Model::kStopGapM;
          const double need = std::max(0.0, (c.v * c.v - fv * fv) / (2 * brake));
          const double creep = std::max(fv, Model::kCreepKmh / 3.6);
          if (room <= need) toward(fv, brake); else if (c.v > creep) toward(creep, brake);
        }
        if (gap < 2 + c.v * kDt && c.v > fv + 0.3) { c.hit = true; c.hitKmh = (c.v - fv) * 3.6; c.v = fv; event(c.index, EV_HIT, 0, c.hitKmh); }
      } else if (c.hit) c.v = fv;
    }
    c.x += c.dir * (before + c.v) / 2 * kDt;
  }
  c.a = (c.v - before) / kDt;
  if (c.v > 1) c.moved = true;
  if (c.v < 0.01 && c.moved && c.restMs < 0) { c.restMs = t; if (c.breakdown) c.engine = false; event(c.index, EV_STOPPED); }
  if (c.v > 1) c.restMs = -1;
  road.at(c.x, c.left, c.e, c.n, c.heading);
  if (c.dir < 0) c.heading = std::fmod(c.heading + 180, 360);
}

void World::gps(Vehicle& c) {
  if (t < c.nextFixMs) return;
  c.nextFixMs += 1000;
  if (c.dead) return;                                                      // the GPS module has no power either
  const double f = std::exp(-1.0 / Model::kGpsDriftS), g = Model::kGpsSigmaM * std::sqrt(1 - f * f);
  c.ge = c.ge * f + g * c.gpsRng.gauss(); c.gn = c.gn * f + g * c.gpsRng.gauss();
  const double sp = std::fabs(c.v + c.gpsRng.gauss() * Model::kGpsSpeedNoise), hd = c.heading + c.gpsRng.gauss() * std::min(20.0, 3.0 / std::max(0.2, c.v));
  const double lat = road.lat0 + (c.n + c.gn) / kMetresPerDeg, lon = road.lon0 + (c.e + c.ge) / (kMetresPerDeg * std::cos(rad(road.lat0)));
  c.uart = nmeaSentences(lat, lon, sp * 3.6, std::fmod(hd + 360, 360), c.v > 0.5, utc(), 9, true);
  c.uartPos = 0; c.uartMs = t + Model::kGpsDelayMs;
}

void World::power(Vehicle& c) {
  const Profile& p = c.prof();
  const bool lit = c.lampL || c.lampR || c.hazardBlinkOn();
  const double both = c.lampL && c.lampR ? 1 : c.hazardBlinkOn() ? 1 : lit ? 0.5 : 0;
  const double lampA = p.lampCount * p.lampWatt / p.volts * both;
  c.ampNow = lampA + (c.fw && !c.dead ? 0.5 / p.volts : 0);
  if (!c.engine) c.soc = std::max(0.0, c.soc - c.ampNow * kDt / 3600 / c.batteryAh);
  c.blinkAh += lampA * kDt / 3600;
}

void World::powerCut(int i) { Vehicle& c = *cars[size_t(i)]; if (!c.wireCut) { c.wireCut = true; c.cutMs = t; event(i, EV_POWER_OFF); } }
void World::powerReturn(int i, double after) {
  Vehicle& c = *cars[size_t(i)];
  if (after > 0) { jumpMs += int64_t(after * 1000); }
  c.wireCut = false;
  event(i, EV_POWER_ON);
  if (c.dead || !c.fw) c.boot();
}

void World::step() {
  t += Model::kStepMs;
  for (auto& c : cars) if (t >= c->spawnMs) { move(*c); gps(*c); power(*c); if (c->plan == Plan::ATTACKER) attacker(*c); }
  deliver();
  for (auto& p : cars) {
    Vehicle& c = *p;
    if (!c.box || t < c.spawnMs || c.plan == Plan::ATTACKER) continue;
    if (!c.fw && !c.dead) c.boot();
    if (c.wireCut && !c.dead) {                                            // 940 uF feeds the 5 V converter for a moment: C (V1^2 - 7^2) / 2 / 0.5 W
      const double v0 = c.volts(), hold = 940e-6 * (v0 * v0 - 49) / 2 / 0.5 * 1000;
      if (double(t - c.cutMs) > hold) { c.dead = true; c.fw.reset(); c.uart.clear(); c.uartPos = 0; c.lampL = c.lampR = c.buzz = false; c.blinkingNow = false; }
    }
    if (c.dead) continue;
    c.buzzRose = false;
    const int clipsBefore = c.clips;
    c.fw->tick();
    const Status& s = c.fw->status();
    if (s.warnings != c.seenWarnings && (c.clips != clipsBefore || c.buzzRose)) {      // something really came out of the speaker or buzzer
      c.seenWarnings = s.warnings;
      double gap;
      const int f = ahead(c, &gap);
      if (isWarning(s.lastWarning)) {
        c.voices++;
        if (c.firstVoiceMs < 0) { c.firstVoiceMs = t; c.firstVoiceM = f >= 0 ? gap : -1; c.firstClip = int(s.lastWarning); }
        if (s.lastWarning == Clip::BRAKE_NOW && c.secondVoiceM < 0 && f >= 0) c.secondVoiceM = gap;
        if (c.reactMs < 0 || c.reactMs > t + int64_t(k::stopping_distance::reaction_s * 1000)) c.reactMs = t + int64_t(k::stopping_distance::reaction_s * 1000);
        event(c.index, EV_VOICE, int(s.lastWarning), f >= 0 ? gap : -1, c.kmh());
      }
    }
    if (s.blinking != c.blinkingNow) {
      c.blinkingNow = s.blinking;
      if (s.blinking) { if (c.lampsOnMs < 0) c.lampsOnMs = t; event(c.index, EV_LAMPS_ON, 0, s.volts); }
      else { c.lampsLastMs = t; c.lampsOffV = s.volts; event(c.index, EV_LAMPS_OFF, 0, s.volts); }
    }
    if (c.firstVoiceMs >= 0) c.minSpeed = std::min(c.minSpeed, c.kmh());
  }
}
}  // namespace sim
