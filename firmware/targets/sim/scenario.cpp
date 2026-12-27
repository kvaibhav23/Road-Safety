#include "scenario.h"
#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include "constants.h"
#include "geo.h"
#include "scenarios_gen.h"
namespace sim {
using namespace sanket;
namespace {
std::string fmt(const char* f, ...) {
  char b[200];
  va_list a;
  va_start(a, f); vsnprintf(b, sizeof b, f, a); va_end(a);
  return b;
}
double usualSpeed(const Profile& p) {                      // speed before a stop, when the scenario gives none
  if (!strcmp(p.id, "e_rickshaw")) return 24;
  switch (p.vclass) { case VClass::HEAVY: return 60; case VClass::TRACTOR: return 18; case VClass::THREE_WHEELER: return 38; case VClass::TWO_WHEELER: return 50; default: return 65; }
}
constexpr double kTrailWarmupM = 1050;                     // every vehicle drives this far first, so its trail is real
}  // namespace

int scenarioIndex(const std::string& id) { for (int i = 0; i < kScenarioCount; i++) if (id == kScenarios[i].id) return i; return -1; }

double scenarioSeconds(const std::string& id) {
  if (id == "S09") return 1225;
  if (id == "S14") return 6 * 3600;
  if (id == "S15") return 600;
  if (id == "S13") return 60;
  if (id == "S06") return 110;
  return 90;
}

std::unique_ptr<World> build(const Options& o) {
  const int si = scenarioIndex(o.scenario);
  if (si < 0) return nullptr;
  const SSpec& S = kScenarios[si];
  auto w = std::make_unique<World>(o.seed);
  w->trucksBetween = o.trucksBetween; w->sightM = o.sightM;
  if (!strncmp(S.road, "curve_", 6)) { w->road.kind = Road::CURVE; w->road.radius = atof(S.road + 6); }
  std::vector<int> any, noSlow;
  for (int i = 0; i < kProfileCount; i++) {
    any.push_back(i);
    if (kProfiles[i].vclass != VClass::TRACTOR && kProfiles[i].vclass != VClass::THREE_WHEELER) noSlow.push_back(i);
  }
  for (int vi = 0; vi < S.nv; vi++) {
    const VSpec& q = S.v[vi];
    const bool front = vi == 0;
    const std::string ev = q.event;
    std::string type = q.type;
    const bool mixed = type.rfind("mixed", 0) == 0, attack = type == "attacker";
    if (!mixed && !attack) { if (front && !o.frontType.empty()) type = o.frontType; if (!front && !o.rearType.empty()) type = o.rearType; }
    for (int k = 0; k < q.count; k++) {
      std::string ty = type;
      if (mixed) { const auto& pool = type == "mixed" ? any : noSlow; ty = kProfiles[pool[size_t(w->rng.next() % pool.size())]].id; }
      const Profile& p = kProfiles[profileIndex(ty)];
      const std::string id = q.count > 1 ? std::string(q.id) + std::to_string(k + 1) : q.id;
      double kmh = q.kmh > 0 ? q.kmh : usualSpeed(p);
      if (!front && o.rearKmh > 0) kmh = o.rearKmh;
      const double v = kmh / 3.6, x = -((!front && o.rearGapM > 0 ? o.rearGapM : q.s) + k * q.gapM);
      int i;
      if (attack) { i = w->add(id, "truck", q.lane, x, 0, Plan::ATTACKER, -2000); w->cars[size_t(i)]->box = false; }
      else if (ev == "stop" || ev == "stopped" || ev == "stop_in_safe_place") {
        const double rest = q.atS - (ev == "stopped" ? 2.0 * (q.count - 1 - k) : 0);          // a jam builds up from the front
        const double lead = kTrailWarmupM / v + v / Model::kNormalStop / 2;                      // seconds of driving before it is at rest
        i = w->add(id, ty, q.lane, x - kTrailWarmupM, kmh, Plan::STOP, int64_t((rest - lead) * 1000));
        Vehicle& c = *w->cars[size_t(i)];
        c.stopAtS = rest; c.breakdown = ev != "stopped";
        if (ev == "stop_in_safe_place") {
          double e, n, h;
          w->road.at(x, c.left, e, n, h);
          w->safePlaces.push_back({int32_t(std::lround((w->road.lat0 + n / kMetresPerDeg) * 1e7)),
                                   int32_t(std::lround((w->road.lon0 + e / (kMetresPerDeg * std::cos(w->road.lat0 * kPi / 180))) * 1e7))});
        }
      } else if (ev == "hard_brake") {
        i = w->add(id, ty, q.lane, x - kTrailWarmupM, kmh, Plan::HARD_BRAKE, int64_t(-kTrailWarmupM / v * 1000));
        w->cars[size_t(i)]->stopAtS = 0;
      } else if (ev == "cut_power") i = w->add(id, ty, q.lane, x, 0, Plan::PARKED, 0);
      else if (q.kmhMax > 0) {
        i = w->add(id, ty, q.lane, -k * 25.0, 0, Plan::TOWN, int64_t(k) * 100);
        w->cars[size_t(i)]->townMax = q.kmhMax;
      } else {
        const bool lead = front;                                                                  // S06: the tractor needs its own trail
        const double warm = lead ? kTrailWarmupM / v : 12;
        i = w->add(id, ty, q.lane, x - (q.s >= 0 ? 1 : -1) * v * warm, kmh, Plan::CRUISE, int64_t(-warm * 1000));
        if (!front) w->watch = i;
      }
      Vehicle& c = *w->cars[size_t(i)];
      c.box = c.box && q.box;
      if (front && o.frontBox >= 0 && !attack) c.box = o.frontBox;
      if (!front && o.rearBox >= 0) c.box = o.rearBox;
      if (q.batteryAh > 0) c.batteryAh = q.batteryAh;
      c.driver = o.driver;
      if (front) { w->hazard = i; if (q.count > 1 && ev == "stopped") w->lastInQueue = i; }
    }
  }
  w->t = 0;
  for (const auto& c : w->cars) w->t = std::min(w->t, c->spawnMs);
  w->t -= w->t % Model::kStepMs + Model::kStepMs;
  return w;
}

namespace {
Vehicle* find(World& w, const std::string& id) { for (auto& c : w.cars) if (c->id == id) return c.get(); return nullptr; }

bool logHas(const Vehicle& v, const char* name) {
  static const char* names[] = {"", "START", "POWER_CUT", "SEAL_OPEN", "GPS_LOST", "LAMP_L_OPEN", "LAMP_R_OPEN", "LOW_BATTERY", "BAD_MESSAGE", "SELF_TEST_OK"};
  for (int i = 0; i < v.flash.count(); i++) if (!strcmp(names[int(v.flash.at(i).code)], name)) return true;
  return false;
}

// S13: one short cut stays green, a cut over 24 h turns red, four cuts in a week turn red. The firmware decides each time.
bool powerCutLights(uint64_t seed, std::string& said) {
  auto after = [&](double offS, int cuts) {
    Options o; o.scenario = "S13"; o.seed = seed;
    auto w = build(o);
    w->run(20);
    for (int i = 0; i < cuts; i++) { w->powerCut(0); w->run(w->seconds() + 2); w->powerReturn(0, offS); w->run(w->seconds() + 10); }
    return w->cars[0]->fw->status().pod.health;
  };
  const Light a = after(30, 1), b = after(25 * 3600, 1), c = after(3600, 4);
  auto nm = [](Light l) { return l == Light::RED ? "red" : l == Light::GREEN ? "green" : "off"; };
  said = fmt("one 30 s cut: %s; one 25 h cut: %s; four cuts in a day: %s", nm(a), nm(b), nm(c));
  return a == Light::GREEN && b == Light::RED && c == Light::RED;
}
}  // namespace

Result runScenario(const std::string& id, uint64_t seed) {
  const SSpec& S = kScenarios[scenarioIndex(id)];
  Result r{id, S.name, seed, true, {}};
  Options o; o.scenario = id; o.seed = seed;
  auto w = build(o);
  const double end = scenarioSeconds(id);
  Vehicle& f = *w->cars[0];
  double offAt = -1;
  if (id == "S13") { w->run(20); w->powerCut(0); w->run(25); }
  else if (id == "S14") {
    while (w->seconds() < end && f.lampsLastMs < 0) w->step();
    offAt = w->seconds();
    const int before = f.sent;
    w->run(offAt + 120);
    offAt = f.blinkingNow ? -1 : double(f.sent - before);                       // messages after the lamps went off, lamps still off
  } else w->run(end);
  std::unique_ptr<World> steady;                                                // same event, driver keeps the speed: where does the second voice start?
  for (int i = 0; i < S.ne; i++) {
    const ESpec& e = S.e[i];
    const std::string key = e.key;
    CheckRow row{key, "", "", false, false};
    const size_t dot = key.find('.');
    Vehicle* v = dot == std::string::npos ? nullptr : find(*w, key.substr(0, dot));
    const std::string what = dot == std::string::npos ? key : key.substr(dot + 1);
    auto range = [&](double m) { row.expected = fmt("%.0f to %.0f m", e.a, e.b); row.measured = m < 0 ? "never" : fmt("%.1f m", m); row.pass = m >= e.a && m <= e.b; };
    int voices = 0;
    for (auto& c : w->cars) voices += c->voices;
    if (what == "first_voice_m") range(v->firstVoiceM);
    else if (what == "second_voice_m") {
      o.driver = Driver::IGNORE; steady = build(o); steady->run(end);
      range(find(*steady, v->id)->secondVoiceM);
      row.check += " (driver keeps speed)";
    } else if (what == "stops_or_slows_below_kmh") { row.expected = fmt("under %.0f km/h, no crash", e.a); row.measured = fmt("%.1f km/h%s", v->minSpeed, v->hit ? ", crash" : ""); row.pass = v->minSpeed < e.a && !v->hit; }
    else if (what == "lamps_on_within_s") { const double s = v->lampsOnMs < 0 ? -1 : double(v->lampsOnMs - v->restMs) / 1000; row.expected = fmt("within %.0f s of standing still", e.a); row.measured = v->lampsOnMs < 0 ? "never" : fmt("%.1f s", s); row.pass = v->lampsOnMs >= 0 && s <= e.a; }
    else if (what == "voices") { const int n = v ? v->voices : voices; row.expected = fmt("%.0f", e.a); row.measured = fmt("%d", n); row.pass = n == int(e.a); }
    else if (what == "voices_min") { row.expected = fmt("at least %.0f", e.a); row.measured = fmt("%d", v->voices); row.pass = v->voices >= int(e.a); }
    else if (what == "messages") { const int n = v ? v->sent : w->messages; row.expected = fmt("%.0f", e.a); row.measured = fmt("%d", n); row.pass = n == int(e.a); }
    else if (what == "messages_per_s_max") { const double m = w->messages / end; row.expected = fmt("at most %.1f per s", e.a); row.measured = fmt("%.2f per s", m); row.pass = m <= e.a; }
    else if (what == "last_vehicle_heard_min") { const double m = w->tailSent ? double(w->tailHeard) / w->tailSent : 0; row.expected = fmt("at least %.0f %%", e.a * 100); row.measured = fmt("%.0f %% (%d of %d)", m * 100, w->tailHeard, w->tailSent); row.pass = m >= e.a; }
    else if (what == "clip") { const char* n = v->firstClip == int(Clip::SLOW_AHEAD) ? "SLOW_AHEAD" : v->firstClip == int(Clip::STOPPED_AHEAD) ? "STOPPED_AHEAD" : v->firstClip == int(Clip::BRAKE_NOW) ? "BRAKE_NOW" : "none"; row.expected = e.text; row.measured = n; row.pass = row.expected == n; }
    else if (what == "lamps_on") { row.expected = e.a ? "yes" : "no"; row.measured = v->lampsOnMs >= 0 ? "yes" : "no"; row.pass = row.expected == row.measured; }
    else if (what == "sound") { row.expected = e.text; row.measured = v->buzzes && !v->clips ? "BUZZER" : v->clips ? "SPEAKER" : "none"; row.pass = row.expected == row.measured; }
    else if (what == "lamps_stop_by_s") { const double s = double(v->lampsLastMs - v->restMs) / 1000; row.expected = fmt("off by %.0f s", e.a); row.measured = v->lampsOnMs < 0 || v->blinkingNow ? "still on" : fmt("on at %.1f s, off at %.1f s", double(v->lampsOnMs - v->restMs) / 1000, s); row.pass = v->lampsOnMs >= 0 && !v->blinkingNow && s <= e.a; }
    else if (what == "rejected_min") { const Counters& n = v->fw->status().n; row.expected = fmt("at least %.0f", e.a); row.measured = fmt("%u (%u wrong key, %u too old)", n.rejected(), n.badCode, n.tooOld); row.pass = n.rejected() >= uint32_t(e.a) && n.badCode && n.tooOld; }
    else if (what == "log_contains") { row.expected = e.text; row.pass = logHas(*v, e.text); row.measured = row.pass ? e.text : "not in the log"; }
    else if (what == "health_light_after_return") { row.expected = "green after a short cut, red if long or repeated"; row.pass = powerCutLights(seed, row.measured); }
    else if (what == "lamps_off_below_v") { row.expected = fmt("off just under %.1f V", e.a); row.measured = v->lampsOffV < 0 ? "never" : fmt("%.2f V after %.1f h", v->lampsOffV, double(v->lampsLastMs) / 3.6e6); row.pass = v->lampsOffV > e.a - 0.3 && v->lampsOffV <= e.a; }
    else if (what == "radio_still_on") { row.expected = "yes"; row.measured = offAt > 0 ? fmt("yes, %.0f messages in the next 2 min", offAt) : "no"; row.pass = offAt > 0; }
    else if (what == "record_only") {
      Vehicle& c = *w->cars[size_t(w->watch)];
      row.recordOnly = row.pass = true; row.expected = "recorded, not judged";
      row.measured = c.firstVoiceM < 0 ? "no voice" : fmt("first voice at %.0f m, %.1f s after the truck braked; %s", c.firstVoiceM, double(c.firstVoiceMs) / 1000, c.hit ? fmt("reaches the truck at %.0f km/h", c.hitKmh).c_str() : "stops in time");
    } else row.measured = "unknown check";
    r.pass = r.pass && row.pass;
    r.rows.push_back(row);
  }
  return r;
}

Approach approach(double kmh, bool trucksBetween, uint64_t seed, const char* truckLane, const char* carLane, double stoodS) {
  World w(seed);
  w.keepRadio = false; w.trucksBetween = trucksBetween;
  const double v0 = 60 / 3.6, lead = kTrailWarmupM / v0 + v0 / Model::kNormalStop / 2;
  const int T = w.add("T", "truck", truckLane, -kTrailWarmupM, 60, Plan::STOP, int64_t(-(lead + stoodS) * 1000));
  w.cars[size_t(T)]->stopAtS = -stoodS;
  w.cars[size_t(T)]->breakdown = true;
  const double start = 1400 + w.rng.uni() * 150, v = kmh / 3.6, dir = strcmp(carLane, "-1") ? 1 : -1;
  const int C = w.add("C", "car_older", carLane, -dir * start, kmh, Plan::CRUISE, 0);
  w.cars[size_t(C)]->driver = Driver::IGNORE;
  w.watch = C; w.hazard = T;
  w.t = -int64_t(lead + stoodS) * 1000 - 1000;
  w.run(start / v + 3);
  const Vehicle& c = *w.cars[size_t(C)];
  // measured along the road to the truck, whatever lane it stands in
  double first = -1;
  for (const Event& e : w.events) if (e.vehicle == C && e.kind == EV_VOICE) { first = start - v * double(e.t) / 1000; break; }
  return {c.voices > 0, first >= stoppingDistanceM(kmh), first, c.voices};
}
}  // namespace sim
