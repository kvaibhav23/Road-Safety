// Turns a clip into speech (SANKET-4) or a buzzer pattern (SANKET-2). Warnings always win over information.
#pragma once
#include "sanket_hal.h"
#include "types.h"
namespace sanket {
class Sound {
 public:
  void warn(Clip c, uint8_t volume, uint32_t now, Hal& hal, SoundType type);    // starts at once
  void info(Clip c);                                                            // waits its turn
  void stopWarning(Hal& hal);
  void tick(uint32_t now, Hal& hal, SoundType type, bool alertActive);
  Clip current() const { return now_; }
  bool buzzerOn() const { return on_; }
  bool speaking() const { return now_ != Clip::NONE && !buzzing_; }
  uint32_t warnings = 0;            // how many times the driver was warned about a vehicle ahead
  Clip lastWarning = Clip::NONE;
  uint32_t firstWarningMs = 0;
 private:
  void start(Clip c, uint8_t volume, uint32_t now, Hal& hal, SoundType type);
  void setBuzzer(bool on, Hal& hal);
  Clip now_ = Clip::NONE, queue_[4] = {};
  bool buzzing_ = false, on_ = false, isWarning_ = false;
  uint32_t startMs_ = 0;
};
}  // namespace sanket
