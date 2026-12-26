// Plain types shared by the firmware core and everything around it.
#pragma once
#include <cstddef>
#include <cstdint>
namespace sanket {

enum class VClass : uint8_t { CAR = 0, HEAVY = 1, TRACTOR = 2, TWO_WHEELER = 3, THREE_WHEELER = 4 };
enum class MsgState : uint8_t { NONE = 0, SLOW = 1, STOPPED = 2, POSSIBLE_BREAKDOWN = 3, ALERTING = 4 };
enum class State : uint8_t { DRIVING = 0, SLOW = 1, STOPPED = 2, POSSIBLE_BREAKDOWN = 3, SAFE = 4, SLEEP = 5 };
enum class LampMode : uint8_t { DIRECT = 0, HAZ_PULSE = 1 };
enum class SoundType : uint8_t { SPEAKER = 0, BUZZER = 1 };
enum class Clip : uint8_t { NONE = 0, READY, STOPPED_AHEAD, SLOW_AHEAD, BRAKE_NOW, BEHIND, LONG_STOP, FAULT_GPS, FAULT_LAMP };
enum class LogCode : uint8_t { NONE = 0, START, POWER_CUT, SEAL_OPEN, GPS_LOST, LAMP_L_OPEN, LAMP_R_OPEN, LOW_BATTERY, BAD_MESSAGE, SELF_TEST_OK };
enum class SideSense : uint8_t { OPEN = 0, OK = 1, ON = 2 };
enum class Light : uint8_t { OFF = 0, GREEN = 1, AMBER = 2, RED = 3 };

struct LampSense { SideSense left = SideSense::OK; SideSense right = SideSense::OK; };
struct PodState { Light triangle = Light::OFF; Light health = Light::OFF; };

struct LogEntry {
  uint32_t utc = 0;        // seconds since 1970, 0 if the time is not known yet
  LogCode code = LogCode::NONE;
  float volts = 0;
  bool hasPosition = false;  // only POWER_CUT and SEAL_OPEN carry a position
  int32_t lat7 = 0, lon7 = 0;
};

struct SafePlace { int32_t lat7, lon7; };

struct Config {
  VClass vclass = VClass::CAR;
  LampMode lampMode = LampMode::DIRECT;
  SoundType sound = SoundType::SPEAKER;
  uint8_t key[32] = {0};
  uint8_t entropy[16] = {0};             // fresh random bytes at every start
  const SafePlace* safePlaces = nullptr;
  size_t safePlaceCount = 0;
  const LogEntry* storedLog = nullptr;   // the saved log, oldest first
  size_t storedLogCount = 0;
};

struct Point { double e = 0, n = 0; };   // east, north, metres

}  // namespace sanket
