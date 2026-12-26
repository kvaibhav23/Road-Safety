#pragma once
#include "sanket_hal.h"
class ChipHal : public sanket::Hal {
 public:
  bool start();                               // pins first, so nothing switches on by itself. False if the radio does not answer
  void service(uint8_t coreOutputs);          // after every tick: sends the output byte, ends pulses, handles the radio
  void sleepRadio(bool on);
  void calibrateLamps();                      // good lamps, all off: remember the reading (self-test page)
  uint32_t millis() override;
  int gpsRead() override;
  bool radioBusy() override;
  void radioSend(const uint8_t* p, size_t n) override;
  int radioReceive(uint8_t* p, size_t max, int* rssi) override;
  float batteryVolts() override;
  bool sealClosed() override;
  sanket::LampSense lampSense() override;
  void lamps(bool l, bool r) override;
  void hazardPulse() override;
  void playClip(sanket::Clip c, uint8_t volume) override;
  void buzzer(bool on) override;
  void pod(sanket::PodState s) override;
  void logWrite(const sanket::LogEntry& e) override;
  bool loadConfig(sanket::Config& c) override;
  bool radioOk() override { return radioOk_; }
 private:
  void put(uint8_t v);
  void drawPod();
  uint16_t lampMv();
  uint8_t out_ = 0, extra_ = 0;
  bool radioOk_ = false, sending_ = false, latched_ = false;
  uint32_t hazUntil_ = 0, sentAt_ = 0, podMs_ = 0;
  sanket::PodState pod_;
};
