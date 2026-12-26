#include "alert.h"
#include <cmath>
#include "geo.h"
namespace sanket {
namespace {
bool still(uint8_t s) { return s == uint8_t(MsgState::STOPPED) || s == uint8_t(MsgState::POSSIBLE_BREAKDOWN); }
double ageSeconds(uint32_t mine, uint32_t theirs) {        // across midnight
  int32_t d = int32_t(mine % 86400) - int32_t(theirs % 86400);
  if (d > 43200) d -= 86400;
  if (d < -43200) d += 86400;
  return d;
}
}  // namespace

double stoppingDistanceM(double kmh) {
  const double v = kmh / 3.6;
  return v * k::stopping_distance::reaction_s + v * v / (2 * k::stopping_distance::braking_ms2);
}

int alertLevel(double d, double myKmh, double otherKmh) {
  if (myKmh < k::alert::min_own_speed_kmh || myKmh - otherKmh < k::alert::min_closing_kmh) return 0;
  const double t = d / (myKmh / 3.6);
  if (t <= k::alert::second_voice_s) return 2;
  return t <= k::alert::first_voice_s || d <= stoppingDistanceM(myKmh) + k::alert::min_margin_m ? 1 : 0;
}

Reject Alert::receive(const uint8_t* p, size_t n, int rssi, uint32_t now, const uint8_t key[32], uint32_t myId, const Own& me, bool meStopped,
                      const Trail& trail, bool& fromBehind) {
  fromBehind = false;
  Message m;
  if (!decode(p, n, key, m)) return Reject::BAD_CODE;
  if (m.version != 1) return Reject::BAD_VERSION;
  if (m.id == myId) return Reject::OWN;
  const double age = me.known ? ageSeconds(me.utcOfDay, m.utcOfDay) : 1e9;       // without a clock nothing can be trusted
  if (age > k::alert::max_message_age_s || age < -4) return Reject::TOO_OLD;
  if (dist({0, 0}, toLocal(m.lat, m.lon, me.lat, me.lon)) > tune::kNearM) return Reject::IMPOSSIBLE;

  Peer* slot = nullptr;
  for (Peer& q : peers_) if (q.used && q.m.id == m.id) slot = &q;
  if (slot && still(slot->m.state) && still(m.state) && dist({0, 0}, toLocal(slot->m.lat, slot->m.lon, m.lat, m.lon)) > tune::kJumpM) return Reject::IMPOSSIBLE;
  if (!slot) {
    slot = &peers_[0];
    for (Peer& q : peers_) {
      if (!q.used) { slot = &q; break; }
      if (now - q.rxMs > now - slot->rxMs) slot = &q;                              // full: replace the one silent longest
    }
    *slot = Peer{};
  }
  slot->used = true; slot->m = m; slot->rxMs = now; slot->ageS = age; slot->rssi = rssi;

  if (m.state == uint8_t(MsgState::ALERTING) && meStopped && (!slot->warnedBehind || now - slot->behindMs > tune::kBehindRepeatMs)) {
    Point mine[kTrailPoints];
    if (trail.points(me.lat, me.lon, mine) && pathCheck(mine, toLocal(me.lat, me.lon, m.lat, m.lon), m.headingDeg).onPath) {
      slot->warnedBehind = true; slot->behindMs = now; fromBehind = true;
    }
  }
  return Reject::NONE;
}

View Alert::look(const Peer& p, uint32_t now, const Own& me) const {
  View v;
  v.has = true; v.id = p.m.id; v.state = p.m.state; v.vclass = p.m.vclass;
  const Point rel = toLocal(p.m.lat, p.m.lon, me.lat, me.lon);
  const PathResult r = p.m.hasTrail() ? pathCheck(p.m.trail, rel, me.headingDeg) : straightCheck(rel, me.headingDeg, p.m.headingDeg);
  v.distanceM = r.distanceM; v.lateralM = r.lateralM; v.headingDiffDeg = r.headingDiffDeg; v.passed = r.passed;
  v.closingKmh = me.speedKmh - p.m.speedKmh;
  v.timeLeftS = me.speedKmh > 1 ? r.distanceM / (me.speedKmh / 3.6) : 999;
  v.stoppingM = stoppingDistanceM(me.speedKmh);
  v.ageS = p.ageS + (now - p.rxMs) / 1000.0;
  v.checks[CHECK_GENUINE] = {true, p.ageS, double(k::alert::max_message_age_s)};                    // refused messages never get this far
  v.checks[CHECK_POSSIBLE] = {true, dist({0, 0}, rel), tune::kNearM};
  v.checks[CHECK_PATH] = {r.onPath, r.lateralM, double(k::alert::lateral_limit_m)};
  v.checks[CHECK_SPEED] = {me.speedKmh >= k::alert::min_own_speed_kmh && v.closingKmh >= k::alert::min_closing_kmh, v.closingKmh, double(k::alert::min_closing_kmh)};
  const int lvl = alertLevel(r.distanceM, me.speedKmh, p.m.speedKmh);
  v.checks[CHECK_TIME] = {v.timeLeftS <= k::alert::first_voice_s || r.distanceM <= v.stoppingM + k::alert::min_margin_m, v.timeLeftS, double(k::alert::first_voice_s)};
  v.level = r.onPath ? lvl : 0;
  return v;
}

void Alert::raise(int level, uint32_t now) {
  if (level >= 2 && level_ < 2) loud_ = true;
  active_ = true; level_ = level; voice_ = true; voiceMs_ = now;
}

void Alert::clear() { active_ = false; voice_ = false; level_ = 0; misses_ = 0; target_ = 0; }

void Alert::update(uint32_t now, const Own& me) {
  View best, shown;
  bool targetOk = false;
  double bestScore = -1e18;
  for (Peer& p : peers_) {
    if (p.used && now - p.rxMs > tune::kPeerKeepMs) p.used = false;
    if (!p.used) continue;
    const View v = look(p, now, me);
    if (v.level > 0 && (!best.has || v.timeLeftS < best.timeLeftS)) best = v;
    if (active_ && v.id == target_ && v.checks[CHECK_PATH].ok && v.closingKmh > 0) targetOk = true;
    double score = -v.timeLeftS;                                   // for the screen: the most relevant vehicle
    for (const Check& c : v.checks) score += c.ok ? 1000 : 0;
    if (v.state == uint8_t(MsgState::ALERTING)) score -= 2000;
    if (active_ && v.id == target_) score += 1e6;
    if (score > bestScore) { bestScore = score; shown = v; }
  }
  view_ = best.has ? best : shown;

  if (active_ && me.speedKmh < k::alert::clear_speed_kmh) { clear(); return; }
  if (best.has && (active_ || now - me.fixMs <= tune::kFixFreshMs)) {      // a new alert needs a fresh position
    target_ = best.id;
    slowTarget_ = !still(best.state);
    misses_ = 0;
    if (!active_ || best.level > level_) raise(best.level, now);
  } else if (active_) {
    misses_ = targetOk ? 0 : misses_ + 1;
    if (misses_ >= 2) clear();                                     // passed it, or it has gone
  }
}

void Alert::tick(uint32_t now, const Own& me) {
  if (!active_) return;
  const uint32_t blind = now - me.fixMs;
  if (blind > tune::kFixFreshMs) {                                 // GPS lost: carry on from the last distance and speed
    const double left = view_.distanceM - me.speedKmh / 3.6 * (blind / 1000.0);
    if (left <= 0 || blind > tune::kBlindMs) { clear(); return; }
    const int lvl = alertLevel(left, me.speedKmh, me.speedKmh - view_.closingKmh);
    if (lvl > level_) raise(lvl, now);
  }
  if (now - voiceMs_ >= uint32_t(k::alert::repeat_s) * 1000) { voice_ = true; voiceMs_ = now; }
}

bool Alert::queueQuiet(uint32_t now, const Own& me, const Trail& trail) const {
  Point mine[kTrailPoints];
  bool have = false, tried = false;
  for (const Peer& p : peers_) {
    if (!p.used || now - p.rxMs > uint32_t(k::radio::queue_silence_s) * 1000 || p.m.state == uint8_t(MsgState::ALERTING)) continue;
    if (!tried) { have = trail.points(me.lat, me.lon, mine); tried = true; }
    const Point rel = toLocal(me.lat, me.lon, p.m.lat, p.m.lon);
    const PathResult r = have ? pathCheck(mine, rel, p.m.headingDeg) : straightCheck(rel, p.m.headingDeg, me.headingDeg);
    if (r.onPath && r.distanceM <= k::radio::queue_distance_m) return true;
  }
  return false;
}

int Alert::peers(uint32_t now) const {
  int n = 0;
  for (const Peer& p : peers_) if (p.used && now - p.rxMs <= tune::kPeerKeepMs) n++;
  return n;
}
}  // namespace sanket
