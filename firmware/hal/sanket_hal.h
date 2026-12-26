// The only door between the firmware core and the world. The chip, the laptop tests and the web app each provide one.
#pragma once
#include "types.h"
namespace sanket {
struct Hal {
  virtual uint32_t millis() = 0;
  virtual int gpsRead() = 0;                                          // next NMEA byte, or -1
  virtual bool radioBusy() = 0;                                       // listen before talk
  virtual void radioSend(const uint8_t* p, size_t n) = 0;
  virtual int radioReceive(uint8_t* p, size_t max, int* rssi) = 0;    // 0 if nothing
  virtual float batteryVolts() = 0;
  virtual bool sealClosed() = 0;
  virtual LampSense lampSense() = 0;                                  // open, ok, on for each side
  virtual void lamps(bool left, bool right) = 0;
  virtual void hazardPulse() = 0;
  virtual void playClip(Clip c, uint8_t volume) = 0;
  virtual void buzzer(bool on) = 0;
  virtual void pod(PodState s) = 0;                                   // triangle colour, health light
  virtual void logWrite(const LogEntry& e) = 0;
  virtual bool loadConfig(Config& c) = 0;
  virtual bool radioOk() { return true; }                             // added: the self-test needs to know the chip answered
  virtual ~Hal() = default;
};
}  // namespace sanket
