// SANKET firmware core. One object = one box. No heap, no clock, no hardware: everything comes through Hal.
#pragma once
#include "alert.h"
#include "faults.h"
#include "sanket_hal.h"
#include "lamps.h"
#include "nmea.h"
#include "sender.h"
#include "sound.h"
#include "state.h"
#include "trail.h"
namespace sanket {
constexpr const char* kFirmwareVersion = "1.0.0";

struct Counters {
  uint32_t sent = 0, accepted = 0, badCode = 0, badVersion = 0, tooOld = 0, own = 0, impossible = 0;
  uint32_t busyWaits = 0, dutyBlocked = 0, quietSkips = 0, behind = 0;
  uint32_t rejected() const { return badCode + badVersion + tooOld + impossible; }
};
enum SelfTestBit : uint8_t { TEST_LEFT = 1, TEST_RIGHT = 2, TEST_SOUND = 4, TEST_GPS = 8, TEST_RADIO = 16, TEST_ALL = 31 };

struct Status {                               // everything a screen needs to show what the box is doing and why
  State state = State::DRIVING;
  bool hasFix = false, engineRunning = false, is24v = false, queueQuiet = false;
  double lat = 0, lon = 0, speedKmh = 0, headingDeg = 0, trailM = 0;
  uint32_t fixMs = 0, utc = 0, tempId = 0;
  int satellites = 0, peers = 0;
  float volts = 0;
  View alert;                                 // the five checks for the most relevant vehicle
  bool alertActive = false;
  int alertLevel = 0;
  Reject lastReject = Reject::NONE;
  Clip clip = Clip::NONE, lastWarning = Clip::NONE;
  uint32_t warnings = 0;
  bool blinking = false, lampLeft = false, lampRight = false, buzzer = false, lowBattery = false;
  bool faultGps = false, faultLampL = false, faultLampR = false, sealOpen = false, powerCut = false, powerHistoryBad = false;
  PodState pod;
  uint8_t outputs = 0;                        // 74HC595 byte, Q0 = bit 0
  double dutyUsed = 0;
  Counters n;
  uint8_t lastTx[kMsgSize] = {0}, lastRx[kMsgSize] = {0};
  uint32_t lastTxMs = 0, lastRxMs = 0;
  bool selfTestRunning = false;
  uint8_t selfTestPassed = 0;                 // SelfTestBit
};

class Sanket {
 public:
  explicit Sanket(Hal& hal) : hal_(hal) {}
  void begin();
  void tick();                                // at least every 20 ms
  const Status& status() const { return st_; }
  void startSelfTest();
  const Config& config() const { return cfg_; }

 private:
  void onFix(uint32_t now);
  void receive(uint32_t now);
  void send(uint32_t now);
  void transmit(uint32_t now, MsgState s);
  void newId(uint32_t now);
  void selfTest(uint32_t now);
  void log(LogCode c, uint32_t now);
  uint32_t utcNow(uint32_t now) const { return timeKnown_ ? epoch_ + (now - epochMs_) / 1000 : 0; }
  Own own(uint32_t now) const;
  void lights(uint32_t now);

  Hal& hal_;
  Config cfg_;
  Status st_;
  Nmea gps_;
  Trail trail_;
  VehicleState veh_;
  Sender tx_;
  Alert alert_;
  Sound sound_;
  Lamps lamps_;
  Faults faults_;
  bool timeKnown_ = false, haveHeading_ = false, longStopSaid_ = false, readySaid_ = false, voltsKnown_ = false, wasFaultGps_ = false, wasFaultLamp_ = false;
  bool fixEver_ = false, badLogged_ = false;
  uint32_t epoch_ = 0, epochMs_ = 0, idMs_ = 0, idCount_ = 0, badLogMs_ = 0, testMs_ = 0, slowTickMs_ = 0, voltsMs_ = 0, bootMs_ = 0;
  int testStep_ = 0;
};
}  // namespace sanket
