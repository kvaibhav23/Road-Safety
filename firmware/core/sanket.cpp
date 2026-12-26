#include "sanket.h"
#include <cstring>
#include "constants.h"
#include "sha256.h"
namespace sanket {

void Sanket::begin() {
  hal_.lamps(false, false);
  hal_.buzzer(false);
  hal_.loadConfig(cfg_);
  const uint32_t now = hal_.millis();
  bootMs_ = now;
  uint32_t s = 0;
  for (int i = 0; i < 16; i++) s = s * 31 + cfg_.entropy[i];
  tx_.seed(s);
  newId(now);
  faults_.begin(now, cfg_);
  st_.volts = hal_.batteryVolts();
  hal_.pod({Light::OFF, Light::GREEN});
}

void Sanket::newId(uint32_t now) {             // unpredictable: HMAC of a counter with this start's random bytes
  uint8_t c[4] = {uint8_t(idCount_ >> 24), uint8_t(idCount_ >> 16), uint8_t(idCount_ >> 8), uint8_t(idCount_)}, mac[32];
  hmacSha256(cfg_.entropy, sizeof cfg_.entropy, c, 4, mac);
  idCount_++;
  idMs_ = now;
  st_.tempId = uint32_t(mac[0]) << 16 | uint32_t(mac[1]) << 8 | mac[2];
}

void Sanket::log(LogCode c, uint32_t now) {
  LogEntry e;
  e.utc = utcNow(now); e.code = c; e.volts = st_.volts;
  if ((c == LogCode::POWER_CUT || c == LogCode::SEAL_OPEN) && fixEver_) { e.hasPosition = true; e.lat7 = int32_t(st_.lat * 1e7); e.lon7 = int32_t(st_.lon * 1e7); }
  hal_.logWrite(e);
}

Own Sanket::own(uint32_t now) const {
  Own o;
  o.known = fixEver_ && haveHeading_ && timeKnown_;
  o.lat = st_.lat; o.lon = st_.lon; o.speedKmh = st_.speedKmh; o.headingDeg = st_.headingDeg; o.fixMs = st_.fixMs;
  o.utcOfDay = utcNow(now) % 86400;
  return o;
}

void Sanket::onFix(uint32_t now) {
  const Fix& f = gps_.fix();
  if (f.timeValid) {
    epoch_ = f.epoch; epochMs_ = f.ms;
    if (!timeKnown_) { timeKnown_ = true; faults_.onTimeKnown(epoch_ - (f.ms - bootMs_) / 1000); }
  }
  st_.satellites = gps_.satellites();
  if (!f.valid || !veh_.gpsAwake()) return;
  st_.lat = f.lat; st_.lon = f.lon; st_.speedKmh = f.speedKmh; st_.fixMs = f.ms;
  fixEver_ = true;
  if (f.hasHeading && f.speedKmh >= 5) { st_.headingDeg = f.headingDeg; haveHeading_ = true; }     // course is noise when standing
  trail_.add(f.lat, f.lon, f.speedKmh >= k::detect::stopped_speed_kmh);
  veh_.onFix(f, cfg_);
  alert_.update(now, own(now));
}

void Sanket::receive(uint32_t now) {
  uint8_t buf[64];
  int rssi = 0;
  for (int i = 0; i < 4; i++) {
    const int n = hal_.radioReceive(buf, sizeof buf, &rssi);
    if (n <= 0) return;
    if (size_t(n) == kMsgSize) { memcpy(st_.lastRx, buf, kMsgSize); st_.lastRxMs = now; }
    bool behind = false;
    const Own me = own(now);
    st_.lastReject = alert_.receive(buf, size_t(n), rssi, now, cfg_.key, st_.tempId, me, veh_.stopped(), trail_, behind);
    switch (st_.lastReject) {
      case Reject::NONE: st_.n.accepted++; alert_.update(now, me); break;
      case Reject::BAD_CODE: st_.n.badCode++; break;
      case Reject::BAD_VERSION: st_.n.badVersion++; break;
      case Reject::TOO_OLD: st_.n.tooOld++; break;
      case Reject::OWN: st_.n.own++; break;
      case Reject::IMPOSSIBLE: st_.n.impossible++; break;
    }
    if (st_.lastReject != Reject::NONE && st_.lastReject != Reject::OWN && (!badLogged_ || now - badLogMs_ > 60000)) {
      badLogged_ = true; badLogMs_ = now;                      // at most one line a minute, to save the flash memory
      log(LogCode::BAD_MESSAGE, now);
    }
    if (behind) { st_.n.behind++; sound_.warn(Clip::BEHIND, tune::kVolumeLoud, now, hal_, cfg_.sound); }
  }
}

void Sanket::transmit(uint32_t now, MsgState s) {
  Message m;
  m.state = uint8_t(s); m.vclass = uint8_t(cfg_.vclass); m.id = st_.tempId;
  m.lat = st_.lat; m.lon = st_.lon; m.headingDeg = st_.headingDeg; m.speedKmh = st_.speedKmh;
  trail_.points(st_.lat, st_.lon, m.trail);
  m.utcOfDay = utcNow(now) % 86400;
  encode(m, cfg_.key, st_.lastTx);
  hal_.radioSend(st_.lastTx, kMsgSize);
  tx_.sent(now);
  st_.lastTxMs = now;
  st_.n.sent++;
}

void Sanket::send(uint32_t now) {
  MsgState s = veh_.msgState();
  const bool fresh = fixEver_ && now - st_.fixMs < tune::kBlindMs;
  if (!own(now).known || (s == MsgState::SLOW && !fresh)) s = MsgState::NONE;      // moving and blind: my position would be wrong
  tx_.setActive(s != MsgState::NONE, now);
  if (s == MsgState::NONE && now - idMs_ >= tune::kIdLifeMs) newId(now);            // never during an active stop
  auto busy = [](void* h) { return static_cast<Hal*>(h)->radioBusy(); };
  if (s == MsgState::NONE) st_.queueQuiet = false;
  else if (tx_.due(now)) st_.queueQuiet = alert_.queueQuiet(now, own(now), trail_);      // heavy for the chip, so only when a message is due
  switch (tx_.poll(now, st_.queueQuiet, busy, &hal_)) {
    case Sender::Go::NO: break;
    case Sender::Go::PERIODIC: transmit(now, s); break;
    case Sender::Go::EXTRA: if (fresh) transmit(now, MsgState::ALERTING); else tx_.sent(now); break;
  }
  st_.n.busyWaits = tx_.busyWaits; st_.n.dutyBlocked = tx_.dutyBlocked; st_.n.quietSkips = tx_.quietSkips;
}

void Sanket::startSelfTest() { if (!testStep_) { testStep_ = 1; testMs_ = hal_.millis(); st_.selfTestPassed = 0; st_.selfTestRunning = true; } }

void Sanket::selfTest(uint32_t now) {          // left lamp, right lamp, sound, GPS, radio
  const uint32_t t = now - testMs_;
  auto next = [&] { testStep_++; testMs_ = now; };
  const LampSense s = hal_.lampSense();
  const bool haz = cfg_.lampMode == LampMode::HAZ_PULSE;
  switch (testStep_) {
    case 1:
      if (haz) { if (t == 0) hal_.hazardPulse(); } else lamps_.direct(true, false, hal_);
      if (t > 300 && s.left == SideSense::ON) st_.selfTestPassed |= TEST_LEFT;
      if (haz && t > 300 && s.right == SideSense::ON) st_.selfTestPassed |= TEST_RIGHT;
      if (t >= 1500) { if (haz) hal_.hazardPulse(); else lamps_.direct(false, false, hal_); next(); }
      break;
    case 2:
      if (!haz) { lamps_.direct(false, true, hal_); if (t > 300 && s.right == SideSense::ON) st_.selfTestPassed |= TEST_RIGHT; }
      if (t >= 1500) { if (!haz) lamps_.direct(false, false, hal_); sound_.info(Clip::READY); next(); }
      break;
    case 3:                                    // the fitter listens; the chip can only say that it played
      if (sound_.current() == Clip::READY) st_.selfTestPassed |= TEST_SOUND;
      if (t >= 2500) next();
      break;
    case 4:
      if (fixEver_ && now - st_.fixMs < tune::kFixFreshMs) { st_.selfTestPassed |= TEST_GPS; next(); }
      else if (t >= 10000) next();
      break;
    case 5:
      if (hal_.radioOk()) st_.selfTestPassed |= TEST_RADIO;
      if (st_.selfTestPassed == TEST_ALL) { faults_.selfTestPassed(); log(LogCode::SELF_TEST_OK, now); }
      testStep_ = 0; st_.selfTestRunning = false;
      break;
  }
}

void Sanket::lights(uint32_t now) {
  PodState p;
  if (alert_.active()) p.triangle = alert_.level() >= 2 ? Light::RED : Light::AMBER;
  const uint32_t utc = utcNow(now);
  if (veh_.state() != State::SLEEP) p.health = faults_.any(utc) ? Light::RED : Light::GREEN;
  if (p.triangle != st_.pod.triangle || p.health != st_.pod.health) { st_.pod = p; hal_.pod(p); }
}

void Sanket::tick() {
  const uint32_t now = hal_.millis();
  for (int i = 0; i < 256; i++) {
    const int c = hal_.gpsRead();
    if (c < 0) break;
    if (gps_.feed(char(c), now)) onFix(now);
  }

  const float v = hal_.batteryVolts();
  if (!voltsKnown_) { st_.volts = v; voltsKnown_ = true; voltsMs_ = now; }
  else {                                        // smooth over about two seconds, but see a cut wire at once
    const float a = float(now - voltsMs_) / 2000.0f;
    st_.volts = v < tune::kPowerCutV || st_.volts < tune::kPowerCutV ? v : st_.volts + (v - st_.volts) * (a > 1 ? 1 : a);
    voltsMs_ = now;
  }
  if (v > k::battery::detect_24v_above_v) st_.is24v = true;
  st_.engineRunning = st_.volts > (st_.is24v ? k::battery::engine_running_24v : k::battery::engine_running_12v);
  veh_.tick(now, st_.engineRunning, cfg_);

  receive(now);
  alert_.tick(now, own(now));
  if (alert_.takeLoud()) tx_.requestExtra(now);
  if (alert_.takeVoice()) sound_.warn(alert_.clip(), alert_.level() >= 2 ? tune::kVolumeLoud : tune::kVolumeFirst, now, hal_, cfg_.sound);
  if (!alert_.active()) sound_.stopWarning(hal_);
  send(now);

  const bool stopLamps = veh_.stopped() && now - veh_.stoppedMs() >= uint32_t(k::detect::lamps_after_stopped_s) * 1000;
  const bool dead = v < tune::kPowerCutV;
  if (testStep_) selfTest(now);
  else if (dead) lamps_.allOff(hal_);
  else lamps_.tick(now, (stopLamps || veh_.hardBrake()) && !veh_.parkedQuiet() && veh_.state() != State::SAFE && veh_.state() != State::SLEEP,
                   veh_.stopped() ? veh_.stoppedMs() : now, st_.volts, st_.engineRunning, st_.is24v, hal_, cfg_);
  if (lamps_.takeLowEvent()) log(LogCode::LOW_BATTERY, now);

  const bool fresh = fixEver_ && now - st_.fixMs < tune::kFixFreshMs;
  faults_.tick(now, utcNow(now), fresh || veh_.state() == State::SLEEP, st_.engineRunning, v, !lamps_.left() && !lamps_.right() && !testStep_, hal_);
  for (LogCode c = faults_.take(); c != LogCode::NONE; c = faults_.take()) log(c, now);

  // Spoken information
  if (!readySaid_ && fresh) { readySaid_ = true; if (!faults_.any(utcNow(now))) sound_.info(Clip::READY); }
  if (veh_.state() == State::POSSIBLE_BREAKDOWN) { if (!longStopSaid_) { longStopSaid_ = true; sound_.info(Clip::LONG_STOP); } }
  else longStopSaid_ = false;
  if (faults_.gps() && !wasFaultGps_) sound_.info(Clip::FAULT_GPS);
  const bool lampFault = faults_.lampLeft() || faults_.lampRight();
  if (lampFault && !wasFaultLamp_) sound_.info(Clip::FAULT_LAMP);
  wasFaultGps_ = faults_.gps(); wasFaultLamp_ = lampFault;
  sound_.tick(now, hal_, cfg_.sound, alert_.active());
  lights(now);

  st_.state = veh_.state(); st_.hasFix = fresh;
  st_.utc = utcNow(now);
  st_.alert = alert_.view(); st_.alertActive = alert_.active(); st_.alertLevel = alert_.level();
  st_.clip = sound_.current(); st_.lastWarning = sound_.lastWarning; st_.warnings = sound_.warnings;
  st_.blinking = lamps_.blinking(); st_.lampLeft = lamps_.left(); st_.lampRight = lamps_.right(); st_.lowBattery = lamps_.lowBattery();
  st_.buzzer = sound_.buzzerOn();
  st_.faultGps = faults_.gps(); st_.faultLampL = faults_.lampLeft(); st_.faultLampR = faults_.lampRight();
  st_.sealOpen = faults_.sealOpen(); st_.powerCut = faults_.powerCut(); st_.powerHistoryBad = faults_.powerHistoryBad(st_.utc);
  const bool direct = cfg_.lampMode == LampMode::DIRECT;
  st_.outputs = uint8_t((direct && st_.lampLeft ? 1 : 0) | (direct && st_.lampRight ? 2 : 0) | (sound_.speaking() ? 4 | 16 : 0) | (st_.buzzer ? 8 : 0) | 32 |
                        (veh_.gpsAwake() ? 64 : 0));
  if (now - slowTickMs_ >= 1000) { slowTickMs_ = now; st_.dutyUsed = tx_.dutyUsed(now); st_.trailM = trail_.lengthM(); st_.peers = alert_.peers(now); }
}
}  // namespace sanket
