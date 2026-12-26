#include "sound.h"
#include "constants.h"
#include "tuning.h"
namespace sanket {
namespace {
struct Pattern { int beeps, onMs, offMs, pauseMs, repeats; };
Pattern pattern(Clip c) {                                      // table in spec/01
  switch (c) {
    case Clip::READY: return {1, 120, 80, 0, 1};
    case Clip::STOPPED_AHEAD: return {3, 200, 150, 700, 2};    // 3 beeps, pause, repeat
    case Clip::SLOW_AHEAD: return {2, 200, 150, 700, 2};       // 2 beeps, pause, repeat
    case Clip::BRAKE_NOW: return {24, 80, 80, 0, 1};           // fast beeps
    case Clip::BEHIND: return {3, 700, 300, 0, 1};             // long beeps
    case Clip::FAULT_GPS:
    case Clip::FAULT_LAMP: return {4, 400, 600, 0, 1};         // 4 slow beeps
    default: return {0, 0, 0, 0, 0};                           // LONG_STOP: none
  }
}
}  // namespace

void Sound::setBuzzer(bool on, Hal& hal) { if (on != on_) { on_ = on; hal.buzzer(on); } }

void Sound::start(Clip c, uint8_t volume, uint32_t now, Hal& hal, SoundType type) {
  now_ = c; startMs_ = now; buzzing_ = type == SoundType::BUZZER;
  if (!buzzing_) { hal.playClip(c, volume); return; }
  if (pattern(c).beeps) setBuzzer(true, hal); else now_ = Clip::NONE;
}

void Sound::warn(Clip c, uint8_t volume, uint32_t now, Hal& hal, SoundType type) {
  setBuzzer(false, hal);
  isWarning_ = c != Clip::BEHIND;                              // BEHIND is played once and always finishes
  if (c != Clip::BEHIND) { if (!warnings) firstWarningMs = now; warnings++; lastWarning = c; }
  start(c, volume, now, hal, type);
}

void Sound::info(Clip c) {
  for (Clip& q : queue_) { if (q == c) return; if (q == Clip::NONE) { q = c; return; } }
}

void Sound::stopWarning(Hal& hal) {
  if (isWarning_ && buzzing_) { setBuzzer(false, hal); now_ = Clip::NONE; }     // speech is allowed to finish its sentence
  isWarning_ = false;
}

void Sound::tick(uint32_t now, Hal& hal, SoundType type, bool alertActive) {
  if (now_ != Clip::NONE) {
    const uint32_t t = now - startMs_;
    if (!buzzing_) { if (t >= uint32_t(k::audio::clip_max_s * 1000)) now_ = Clip::NONE; }
    else {
      const Pattern p = pattern(now_);
      const uint32_t beep = uint32_t(p.onMs + p.offMs), group = beep * uint32_t(p.beeps) + uint32_t(p.pauseMs);
      if (t >= group * uint32_t(p.repeats)) { setBuzzer(false, hal); now_ = Clip::NONE; }
      else { const uint32_t g = t % group; setBuzzer(g < beep * uint32_t(p.beeps) && g % beep < uint32_t(p.onMs), hal); }
    }
  }
  if (now_ == Clip::NONE && !alertActive && queue_[0] != Clip::NONE) {
    const Clip c = queue_[0];
    for (int i = 0; i < 3; i++) queue_[i] = queue_[i + 1];
    queue_[3] = Clip::NONE;
    isWarning_ = false;
    start(c, tune::kVolumeInfo, now, hal, type);
  }
}
}  // namespace sanket
