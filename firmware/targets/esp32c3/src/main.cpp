// SANKET box program. All decisions are in firmware/core.
#include <Arduino.h>
#include <esp_sleep.h>
#include <esp_task_wdt.h>
#include "chip_hal.h"
#include "page.h"
#include "sanket.h"
#include "storage.h"
#include "vector_check.h"
static ChipHal chip;
static sanket::Sanket box(chip);
static bool asleep = false;
static uint32_t shown = 0;

void setup() {
  const bool radio = chip.start();            // first of all: every output off
  Serial.begin(115200);
  storage::begin();
  Serial.printf("SANKET %s  radio %s  message vectors %d of %d  last reset %d\n", sanket::kFirmwareVersion, radio ? "OK" : "NOT FOUND", vectorsMatch(), kVectorCount, int(esp_reset_reason()));
  box.begin();
  esp_task_wdt_init(2, true);                 // hangs for 2 s: reset, and reset turns every output off
  esp_task_wdt_add(nullptr);
#if !LAPTOP_GPS
  if (!storage::settings().fitted) page::open(box, chip);
#endif
}

#if !LAPTOP_GPS
static void command(const String& c) {         // USB cable = authorised fitter
  if (c == "wifi") page::open(box, chip);
  else if (c == "test") { chip.calibrateLamps(); box.startSelfTest(); }
}
#endif

void loop() {
  esp_task_wdt_reset();
  box.tick();
  const sanket::Status& s = box.status();
  chip.service(s.outputs);
  page::serve();
#if !LAPTOP_GPS
  static String line;
  while (Serial.available()) { const char c = char(Serial.read()); if (c == '\n' || c == '\r') { command(line); line = ""; } else if (line.length() < 20) line += c; }
#endif
  if (millis() - shown >= 1000) {
    shown = millis();
    Serial.printf("ST %lu state=%d fix=%d v=%.1f alert=%d dist=%.0f sent=%lu heard=%lu blink=%d volts=%.1f health=%d\n", (unsigned long)shown, int(s.state), s.hasFix, s.speedKmh, s.alertLevel,
                  s.alert.distanceM, (unsigned long)s.n.sent, (unsigned long)s.n.accepted, s.blinking, s.volts, int(s.pod.health));
  }
  const bool sleepy = s.state == sanket::State::SLEEP && !page::isOpen();
  if (sleepy != asleep) { asleep = sleepy; chip.sleepRadio(sleepy); }
  if (sleepy && !(s.outputs & 64)) { esp_sleep_enable_timer_wakeup(500000); esp_light_sleep_start(); }
  else delay(5);
}
