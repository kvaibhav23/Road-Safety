// The virtual world around the firmware: road, vehicles, drivers, GPS receivers, radio channel, batteries.
// It moves things and makes errors. It never decides when to warn: every box runs the real firmware core.
#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>
#include "profiles_gen.h"
#include "sanket.h"
namespace sim {

// Everything here is a model choice, shown in the app under "What is real here?" and in docs/deviations.md
struct Model {
  static constexpr int kStepMs = 20;
  static constexpr double kGpsSigmaM = 3.5;          // spec/05: each box, per axis, so 5 m between two
  static constexpr double kGpsDriftS = 200;          // how slowly the error wanders
  static constexpr double kGpsSpeedNoise = 0.1;      // m/s
  static constexpr int kGpsDelayMs = 60;             // receiver thinks before it talks
  static constexpr double kCollisionRangeM = 1000;   // another message closer than this destroys reception
  static constexpr double kLaneRight = 3.5;          // oncoming lane, two-lane road, metres to the right
  static constexpr double kServiceLeft = 32;         // service road
  static constexpr double kCreepKmh = 30;            // a warned driver slows to this, then rolls up and stops behind
  static constexpr double kStopGapM = 10;
  static constexpr double kNormalStop = 2.0;         // m/s2, a vehicle that breaks down rolls to a stop
  static constexpr double kHardBrake = 7.0;          // m/s2, S11
  static constexpr double kNightSightM = 80;         // unlit vehicle in dipped headlights
};

struct Rng {                                          // splitmix64: same numbers on every machine
  uint64_t s;
  explicit Rng(uint64_t seed = 1) : s(seed * 0x9E3779B97F4A7C15ull + 0x1234567) {}
  uint64_t next();
  double uni() { return double(next() >> 11) / 9007199254740992.0; }
  double gauss();
  double range(double a, double b) { return a + (b - a) * uni(); }
};

struct Road {
  enum Kind { STRAIGHT, CURVE, POLYLINE } kind = STRAIGHT;
  double radius = 800, bearing = 112.5, lat0 = 25.93, lon0 = 80.8;
  std::vector<sanket::Point> pts;                     // POLYLINE, metres from lat0, lon0
  std::vector<double> along;
  double origin = 0;                                  // POLYLINE: distance along it where x = 0
  void at(double x, double left, double& e, double& n, double& headingDeg) const;   // x grows in the driving direction of lane 1
  void setPolyline(const std::vector<std::pair<double, double>>& latlon, double hazardFraction);
};

enum class Plan { CRUISE, STOP, HARD_BRAKE, TOWN, PARKED, REPLAY, ATTACKER };
enum class Driver { OBEY, IGNORE };                   // IGNORE: keeps its speed, used to measure where both voices start

struct Event { int64_t t; int vehicle; int kind; int code; double a, b; };
enum EventKind { EV_VOICE = 1, EV_CLIP, EV_LAMPS_ON, EV_LAMPS_OFF, EV_LOG, EV_HIT, EV_STOPPED, EV_POWER_OFF, EV_POWER_ON, EV_BRAKE };

struct RadioRecord { int64_t t; int from; uint8_t bytes[sanket::kMsgSize]; std::string heardBy; int lost = 0, collided = 0; bool attack = false; };

class World;

struct Vehicle : sanket::Hal {
  World* w = nullptr;
  int index = 0;
  std::string id;
  int profile = 0;
  bool box = true;
  Plan plan = Plan::CRUISE;
  Driver driver = Driver::OBEY;
  // motion: x along the road, dir +1 with lane 1, -1 oncoming
  int dir = 1;
  std::string lane = "1";
  double left = 0, x = 0, v = 0, a = 0, cruise = 0, stopAtS = 0, e = 0, n = 0, heading = 0;
  int64_t spawnMs = 0, reactMs = -1, townMs = 0, restMs = -1;
  double townTarget = 0, townMax = 0, minSpeed = 1e9;
  bool braking = false, released = false, hit = false, moved = false;
  double hitKmh = 0;
  std::vector<double> trackT, trackX;
  // GPS receiver
  Rng gpsRng, misc;
  double ge = 0, gn = 0;
  int64_t nextFixMs = 0, uartMs = 0;
  std::string uart;
  size_t uartPos = 0;
  bool gpsUnplugged = false;
  double lastV = 0;
  // radio
  std::vector<std::vector<uint8_t>> inbox;
  int64_t txStart = -(int64_t(1) << 60), txEnd = txStart;      // never sent anything yet
  // power
  double batteryAh = 60, soc = 1.0, ampNow = 0, blinkAh = 0;
  bool engine = true, breakdown = false, wireCut = false, dead = false, sealBroken = false, cutL = false, cutR = false;
  int64_t cutMs = 0;
  // lamps and sound as the vehicle's own parts see them
  bool lampL = false, lampR = false, buzz = false, hazSwitch = false, buzzRose = false;
  int64_t hazMs = 0;
  // firmware
  std::unique_ptr<sanket::Sanket> fw;
  int64_t bootMs = 0;
  sanket::LogRing<sanket::kLogKeep> flash;                // the saved log survives a power cut
  std::vector<sanket::LogEntry> flashView;
  // measured from the outside
  uint32_t seenWarnings = 0;
  int voices = 0, clips = 0, buzzes = 0, sent = 0;
  double firstVoiceM = -1, secondVoiceM = -1;
  int firstClip = 0;
  int64_t firstVoiceMs = -1, lampsOnMs = -1, lampsLastMs = -1;
  double lampsOffV = -1;
  bool blinkingNow = false;
  sanket::Clip lastClip = sanket::Clip::NONE;
  int64_t clipMs = -100000;

  const sanket::Profile& prof() const { return sanket::kProfiles[profile]; }
  double kmh() const { return v * 3.6; }
  double volts() const;
  bool hazardBlinkOn() const;                                // the car's own flasher
  void boot();
  // Hal
  uint32_t millis() override;
  int gpsRead() override;
  bool radioBusy() override;
  void radioSend(const uint8_t* p, size_t n) override;
  int radioReceive(uint8_t* p, size_t max, int* rssi) override;
  float batteryVolts() override;
  bool sealClosed() override { return !sealBroken; }
  sanket::LampSense lampSense() override;
  void lamps(bool l, bool r) override { lampL = l; lampR = r; }
  void hazardPulse() override;
  void playClip(sanket::Clip c, uint8_t volume) override;
  void buzzer(bool on) override;
  void pod(sanket::PodState) override {}
  void logWrite(const sanket::LogEntry& e) override;
  bool loadConfig(sanket::Config& c) override;
};

struct Options {
  std::string scenario = "S01";
  uint64_t seed = 1;
  bool trucksBetween = false;
  double sightM = Model::kNightSightM;
  std::string frontType, rearType;                          // empty = as in the scenario
  double rearGapM = 0;                                      // 0 = as in the scenario
  double rearKmh = 0;                                       // 0 = as in the scenario
  int frontBox = -1, rearBox = -1;                          // -1 = as in the scenario
  Driver driver = Driver::OBEY;
};

class World {
 public:
  explicit World(uint64_t seed = 1) : seed(seed), rng(seed) {}
  World(const World&) = delete;
  int add(const std::string& id, const std::string& type, const std::string& lane, double x, double kmh, Plan plan, int64_t spawn);
  void step();                                              // 20 ms
  void run(double toSeconds) { while (t < int64_t(toSeconds * 1000)) step(); }
  double seconds() const { return double(t) / 1000; }
  uint32_t utc() const { return uint32_t(utc0 + (t + jumpMs + 100000000) / 1000 - 100000); }
  int ahead(const Vehicle& me, double* gap) const;          // nearest vehicle in front in the same lane
  void event(int vehicle, int kind, int code = 0, double a = 0, double b = 0);
  void transmit(int from, const uint8_t* p, bool attack);
  double heardProbability(double d) const;
  void powerCut(int i);
  void powerReturn(int i, double afterSeconds);             // clock jumps, as if the wire was off that long
  const uint8_t* key() const;

  uint64_t seed;
  Rng rng;
  int64_t t = 0;                                            // ms, 0 = the scenario's zero
  int64_t jumpMs = 0;
  uint32_t utc0 = 1768458600;                               // 2026-01-15 06:30:00 UTC, noon in India
  Road road;
  bool trucksBetween = false;
  double sightM = Model::kNightSightM;
  std::vector<std::unique_ptr<Vehicle>> cars;
  std::vector<sanket::SafePlace> safePlaces;
  std::vector<Event> events;
  std::vector<RadioRecord> radio;
  bool keepRadio = true;
  int hazard = -1, watch = -1, lastInQueue = -1;            // roles used by the measurements
  // S05 measurements
  int messages = 0, tailSent = 0, tailHeard = 0;
  int64_t txCount = 0;

 private:
  struct Air { int from; int64_t start, end; size_t rec; uint8_t bytes[sanket::kMsgSize]; bool attack; };
  std::vector<Air> air_;                                    // recent transmissions, for overlap checks
  void move(Vehicle& c);
  void gps(Vehicle& c);
  void power(Vehicle& c);
  void deliver();
  void attacker(Vehicle& c);
  friend struct Vehicle;
};

int profileIndex(const std::string& id);
std::string nmeaSentences(double lat, double lon, double kmh, double headingDeg, bool hasHeading, uint32_t utc, int sats, bool valid);
}  // namespace sim
