# 1. Product and models

## One brain, two boxes, six fitting kits

Cars, trucks, bikes and scooters differ in three ways: voltage, water, and whether they have speakers. We do not need a new product for each. We need **one circuit board and one firmware**, put into **two boxes**, with a **kit of wires and brackets** for each vehicle type.

| | SANKET-4 | SANKET-2 |
|---|---|---|
| For | Cars, vans, trucks, buses | Motorcycles, scooters, auto-rickshaws, e-rickshaws, tractors |
| Why separate | Hidden in a dry cabin, uses the stereo speakers | Out in rain and mud, no speakers |
| Box | 62 x 50 x 22 mm | 68 x 56 x 28 mm, filled with resin, IP67 target |
| Driver hears | Voice from the vehicle's own speakers | Buzzer patterns, 95 dB |
| Driver sees | Small light pod near the odometer | Light pod on the handlebar or mirror stem |
| Fuse | 15 A | 7.5 A (15 A on tractors) |
| Parts, prototype | Rs 1,406 | Rs 1,356 |
| Same in both | Board, chip, GPS, radio, lamp switches, firmware, message | |

Why a buzzer on two-wheelers: a scooter or bike has no speakers, and the ESP32-C3 has Bluetooth Low Energy only, so it cannot play sound in a normal Bluetooth helmet headset.

The box learns what it is at fitting time. The fitter picks the vehicle type on the phone page, and that loads a profile from `data/vehicles.yaml`: voltage, lamp mode, sound type, low-battery limit, blink time.

## Kits

| Kit | Vehicles | What is different |
|---|---|---|
| K1 | Cars, SUVs, vans, pickups | Stereo lead, 15 A fuse |
| K2 | Trucks, buses | 24 V, longer loom, stereo lead |
| K3 | Tractors | Plastic cover, trailer socket tap |
| K4 | Motorcycles | Handlebar clamp, thin loom, 7.5 A fuse |
| K5 | Scooters, mopeds | Mirror-stem mount, 7.5 A fuse |
| K6 | Electric scooters, auto-rickshaws, e-rickshaws | Tap on the 12 V converter output |

## Not supported

- Vehicles with no battery or a 6 V system
- Bicycles and carts
- Any connection to the 48 to 72 V main battery of an electric vehicle

## Two builds: do not mix them up

| | Prototype (P) | Product (M) |
|---|---|---|
| Purpose | Prove it on a table and in one vehicle | What the CAD files and the pitch show |
| Parts | Ready-made modules joined by wires | One 56 x 44 mm circuit board |
| Box | About 130 x 90 x 40 mm | 62 x 50 x 22 or 68 x 56 x 28 mm |
| Lamp switches | Two relay boards | Two electronic switches |

A box made from shop modules will be bigger than the drawings. Say this in the README.

## Sounds

| Clip | When | Words (SANKET-4) | Buzzer (SANKET-2) |
|---|---|---|---|
| READY | Start, all fine | "Sanket chalu hai" | 1 short beep |
| STOPPED_AHEAD | First warning, stopped vehicle | "Aage gaadi khadi hai, dheere chalein" | 3 beeps, pause, repeat |
| SLOW_AHEAD | First warning, slow vehicle | "Aage dheemi gaadi hai" | 2 beeps, pause, repeat |
| BRAKE_NOW | 8 s or less | "Dheere chalein!" with beeps | Fast beeps |
| BEHIND | I am stopped and someone is coming fast | "Peeche se tez gaadi aa rahi hai" | Long beeps |
| LONG_STOP | Still there after 10 minutes | "Madad ke liye 1033 par call karein" | none |
| FAULT_GPS | No satellites for 10 minutes with the engine running | "GPS nahi mil raha" | 4 slow beeps |
| FAULT_LAMP | Indicator wire open | "Indicator kharab hai" | 4 slow beeps |

How BEHIND works without extra messages: a box that has just started its own alert at the 8 s level sends one ordinary message with state `ALERTING` (value 4). The stopped box plays BEHIND when it hears that from someone on its own trail.
