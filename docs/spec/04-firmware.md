# 4. Firmware

## Shape

`firmware/core` is pure C++17: no Arduino, no heap after start-up, no exceptions, no clock calls. Everything outside comes through `Hal`.

```cpp
struct Hal {
  virtual uint32_t millis() = 0;
  virtual int   gpsRead() = 0;                                   // next NMEA byte, or -1
  virtual bool  radioBusy() = 0;                                 // listen before talk
  virtual void  radioSend(const uint8_t* p, size_t n) = 0;
  virtual int   radioReceive(uint8_t* p, size_t max, int* rssi) = 0;  // 0 if nothing
  virtual float batteryVolts() = 0;
  virtual bool  sealClosed() = 0;
  virtual LampSense lampSense() = 0;                             // open, ok, on for each side
  virtual void  lamps(bool left, bool right) = 0;
  virtual void  hazardPulse() = 0;
  virtual void  playClip(Clip c, uint8_t volume) = 0;
  virtual void  buzzer(bool on) = 0;
  virtual void  pod(PodState s) = 0;                             // triangle colour, health light
  virtual void  logWrite(const LogEntry& e) = 0;
  virtual bool  loadConfig(Config& c) = 0;
  virtual ~Hal() = default;
};
class Sanket { public: explicit Sanket(Hal&); void begin(); void tick(); const Status& status() const; };
```

`tick()` is called at least every 20 ms. `Status` exposes state, last fix, last alert reason, counters and pin outputs, so the Studio can show why a decision was made.

## Modules

| File | Job |
|---|---|
| `nmea.*` | RMC and GGA to position, speed, heading, time. Use TinyGPSPlus if it compiles in all three targets, else a small parser with tests |
| `trail.*` | Last 1 km driven: one point every 10 m of travel. Gives five points at the distances in the data |
| `message.*` | 30-byte encode, decode, security code |
| `path.*` | Curve through the five points, nearest point, distance along it. Must match `reference/sanket_ref.py` |
| `state.*` | Vehicle states |
| `sender.*` | When to transmit, queue rule, jitter |
| `alert.*` | Which vehicle matters most, first and second voice, clear |
| `lamps.*` | Flash timing, two modes, battery cut-off |
| `faults.*` | GPS, lamp wire, seal, power cut, log |

## Message: 30 bytes, big-endian

| Bytes | Content |
|---|---|
| 0 | bits 7-6 version (1), bits 5-3 state, bits 2-0 vehicle class |
| 1-3 | Temporary ID. New random value every 10 minutes and at each start, but never during an active stop |
| 4-7, 8-11 | Latitude, longitude, int32, degrees x 10^7 |
| 12 | Heading, 256 steps for 360 degrees |
| 13 | Speed, 0.5 km/h steps |
| 14-23 | Five trail points, each (east, north) as int8 in 8 m steps from the vehicle |
| 24-25 | UTC seconds of the day / 2 |
| 26-29 | First 4 bytes of HMAC-SHA256 over bytes 0-25 |

States: 1 slow, 2 stopped, 3 possible breakdown, 4 alerting. Classes: 0 car, 1 heavy, 2 tractor, 3 two-wheeler, 4 three-wheeler. Test bytes are in `data/test-vectors.json`.

## States

| From | To | When |
|---|---|---|
| DRIVING | SLOW | Under 20 km/h for 2 s, and above 40 km/h in the last 5 min |
| SLOW | STOPPED | Under 3 km/h |
| STOPPED | POSSIBLE_BREAKDOWN | 10 min without moving |
| any of these | DRIVING | Above 25 km/h for 3 s |
| any | SAFE | Within 60 m of a stored safe place: no messages, no lamps |
| SAFE, engine off 5 min | SLEEP | Wake on voltage rise or every 60 s |

**Slow vehicles are special.** Tractors and three-wheelers never reach 40 km/h, so the highway test is skipped for classes in `detect.slow_classes`. They send whenever they are slow or stopped outside a safe place. This is harmless in towns, because receivers only warn drivers above 50 km/h on the same path.

Engine off on the road does not stop the warning. Only a safe place or moving off does.

## Sending

1. Start with three messages 0.7 s apart, then every 3 s with 10 % jitter.
2. Listen first. If the channel is busy, wait a random 20 to 120 ms.
3. Queue rule: if a vehicle behind me, on my own trail and within 200 m, was heard in the last 10 s, stay quiet. The last vehicle in the queue speaks for all.
4. Never exceed the duty limit over the window in `radio.duty_window_s`. Count airtime, start-up burst included.

Lamps: blink after 10 s stopped, or at once after braking harder than 5 m/s2 to below 20 km/h. Never blink while moving slowly, because that hides turn signals.

## Receiving: warn only if all are true

1. Security code is right, version is known, message is at most 10 s old, and it is not my own.
2. The claimed position is possible: under 3 km away, and no jump over 100 m between two messages from a stopped vehicle.
3. `path_check` gives a distance: within 20 m of that vehicle's trail and within 35 degrees of its direction.
4. I am above 50 km/h and closing by more than 30 km/h.
5. Time left is 15 s or less, or the distance is under my stopping distance plus 40 m.

If the sender has no trail yet (just powered up), all five points are zero. Then use the simple rule: it is ahead of me, within 20 m sideways, and its heading is within 35 degrees of mine.

Pick the vehicle with the least time left. First voice at 15 s, louder at 8 s. Repeat every 4 s. Clear when I am below 40 km/h or I have passed it. Between messages, keep the other vehicle's last position and update my own distance from GPS every second.

## Faults and records

Log entry: time, code, position only for POWER_CUT and SEAL_OPEN, voltage. Keep the last 500. Codes: START, POWER_CUT, SEAL_OPEN, GPS_LOST, LAMP_L_OPEN, LAMP_R_OPEN, LOW_BATTERY, BAD_MESSAGE, SELF_TEST_OK. No trip history anywhere.

Health light: green = working. Red = fault, seal open, or a power cut over 24 h or more than 3 in a week.

## ESP32-C3 target

- Tasks: core tick, radio interrupt, audio by PWM with DMA or LEDC. Watchdog 2 s.
- Flash plan, 4 MB: two 1.4 MB program slots, 0.6 MB voices, 0.2 MB safe places, 0.1 MB log and settings.
- Phone page: the box opens its own Wi-Fi for 10 minutes after first power-up or after an authorised request. Page sets vehicle type, number, language, and runs the self-test. No cloud.
- Secure boot, flash encryption and one key per box are for the product. Leave them **off** in the prototype (they are permanent) and describe the steps in `docs/security.md`.
- Laptop link mode (`LAPTOP_GPS=1`): takes NMEA from USB instead of the GPS module. This lets two real boards run the road test on a table, with real radio between them.

## Tests that must exist

Message vectors, 1,000 random path checks against the Python reference, every state change, duty limit under stress, queue rule with 2 to 40 vehicles, midnight time rollover, GPS loss during an alert, a corrupted message, and a sender with an empty trail.
