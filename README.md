# SANKET

A small hidden box for vehicles. When a vehicle stops or crawls on a highway, the box blinks its hazard lights and sends a radio message. Boxes in the vehicles behind it, on the same path, warn their drivers. No button, no app, no internet.

**What exists today:** the full firmware, a simulator that runs that same firmware, 3D and wiring designs, and a build manual. **What does not exist yet:** a physical box. Nothing has been built, fitted or driven.

## 1. Theme and problem

Theme 01, Safer Speeds on Rural Roads and Highways.

In 2025, 48,830 people died in crashes into the back of a vehicle or into a parked one (MoRTH, Road Accidents in India 2025, Table 1.5). At 100 km/h a car needs about 184 m to stop. At night a driver may see a dark, stopped truck only from much closer.

## 2. Solution overview

One circuit board and one program, in two boxes:

| | SANKET-4 | SANKET-2 |
|---|---|---|
| For | Cars, vans, trucks, buses | Motorcycles, scooters, rickshaws, tractors |
| Size | 62 x 50 x 22 mm | 68 x 56 x 28 mm, waterproof design |
| Warns with | Voice through the vehicle's own speakers, and a light | Loud buzzer and a light |
| Parts for one prototype | Rs 1,406 | Rs 1,356 |

Who uses it: highway drivers, truck and bus fleets, farmers and riders. Six wiring kits cover 13 vehicle types. A driver without a box should gain too, because the stopped vehicle blinks its hazards by itself.

## 3. How it works

```
GPS -> stopped or slow on a highway? -> blink hazards + send a 30-byte message every 3 s (*)
                                                    |  868 MHz radio, no internet
Box behind: message arrives -> five checks -> all five met -> voice and amber light, 15 s before
                                           -> any one not met -> silence
```

(*) After about 5 minutes the messages come about 8 s apart, so the radio is on for at most 1 % of any hour. After hard braking on a highway the first message goes out at once.

**The five checks.** All must be met for 2 s.

| Check | Limit |
|---|---|
| Genuine and fresh | Security code is right, under 10 s old |
| Possible place | Under 3 km away |
| Same path | Under 20 m to the side of the path the other vehicle drove, same direction |
| Closing speed | Own speed above 50 km/h, closing at 30 km/h or more |
| Time left | 15 s or less, or close to the stopping distance |

**The message, 30 bytes:** state and vehicle class (1), temporary ID (3), position (8), heading (1), speed (1), the last 900 m of its path (10), time (2), security code (4).

![Exploded view](cad/out/exploded.svg)

![Wiring](drawings/schematic.svg)

**Why this is a real test and not an animation.** The rules are written once, in C++, in `firmware/core`. The same files are compiled for the ESP32-C3 chip, for the laptop tests and for the web app. Try it: `make prove` changes one number, rebuilds in a separate copy, and shows the web app change.

## 4. Setup and run

You need a Mac or Linux computer, Python 3.10 to 3.12, Node 20 or newer, git, a C++ compiler and about 6 GB of free space. Chrome is needed for `studio-test` and `sop`.

```
tools/setup.sh        # first time only. Puts all tools inside this folder

make check            # the data agrees with itself
make test             # firmware tests on the laptop
make scenarios        # S01 to S15, writes evidence/scenarios.csv
make batch            # 8,000 approaches, writes evidence/batch.csv and the chart
make firmware         # ESP32-C3 programs in firmware/bin
make cad              # STEP, STL, DXF, GLB in cad/out
make drawings         # schematic and harness drawings
make studio           # opens the web app
make emulator         # one chip, then two chips that hear each other (first: tools/setup_qemu.sh)
make limits           # measures the known weak spots
```

**Only want to see the app? Double-click `SANKET-Studio.html`.** It needs no installation, no server and no internet.

More: `make prove`, `make one-core`, `make studio-test`, `make sop`, `make rehearse`, `make evidence` (everything again), `make zip`. To start again from nothing, delete the `build` folder by hand.

**Windows:** the simplest way is WSL (`wsl --install`, then the same commands inside Ubuntu). Without WSL, `powershell -ExecutionPolicy Bypass -File tools\windows.ps1 setup`, then `check`, `studio`, `cad`, `drawings` or `firmware`. We have only run SANKET on a Mac, so please tell us what breaks on Linux and Windows.

**Build the hardware:** follow [docs/SANKET-SOP.pdf](docs/SANKET-SOP.pdf) or the [web page](docs/SANKET-SOP.html). A prototype from shop modules is bigger than the final box, about 130 x 90 x 40 mm.

## 5. Data and components

- Parts, prices and where each price came from: [data/bom.csv](data/bom.csv). Shop prices are listings for one piece. Items marked "estimate" are our own guess. Fitting work is not included.
- Wiring: [data/netlist.csv](data/netlist.csv). Vehicles and kits: [data/vehicles.yaml](data/vehicles.yaml). All rule numbers: [data/constants.yaml](data/constants.yaml).
- Road shape of NH-19 near Fatehpur: © OpenStreetMap contributors, under the Open Database License (openstreetmap.org/copyright).
- Open software used: Arduino-ESP32, RadioLib, Adafruit NeoPixel, Emscripten, React, three.js, CadQuery, WireViz, Graphviz, doctest, Overpass font.

## 6. Results

<!-- results: filled by tools/gen_report.py -->
All of this is **simulation with the real firmware**, unless a line says otherwise. No physical box was built or driven.

| Between the vehicles | Speed | Warned in time | First voice, average | Stopping distance |
|---|---|---|---|---|
| Clear road | 60 km/h | 100.0 % | 239 m | 80 m |
| Clear road | 80 km/h | 100.0 % | 319 m | 127 m |
| Clear road | 100 km/h | 100.0 % | 400 m | 184 m |
| Clear road | 120 km/h | 100.0 % | 479 m | 252 m |
| Trucks | 60 km/h | 99.8 % | 239 m | 80 m |
| Trucks | 80 km/h | 99.5 % | 310 m | 127 m |
| Trucks | 100 km/h | 96.1 % | 357 m | 184 m |
| Trucks | 120 km/h | 86.9 % | 375 m | 252 m |

Conditions: 2 s driver reaction, 3 m/s2 braking, GPS error of about 5 m between two boxes, radio loss as in `data/scenarios.json`. 1,000 approaches per row. "In time" means the first voice came at or before the stopping distance.

![First voice against stopping distance](evidence/batch-chart.png)

- **Scenarios:** S01 to S15 meet their targets with five seeds each. S11 is only recorded, because it is a known limit.
- **Oncoming vehicles:** 0 wrong warnings in 1,000 passes.
- **One example, S01 at night with the same seed:** without SANKET the car hits the truck at 91 km/h. With SANKET it hears the first voice at 414 m and does not crash.
- **Change one number:** with `first_voice_s` at 15 the first voice comes at 401 m on average. At 10 it comes at 260 m.
- **Chip emulator:** the compiled ESP32-C3 program boots, reads GPS text, sends signed 30-byte messages and blinks both lamps in Espressif QEMU.
- **Two emulated chips together:** the car chip hears the truck chip and warns at 394 m. An oncoming car chip hears the same messages and stays silent. A script carries the messages, because the emulator has no radio.
- **CAD:** opened in FreeCAD 1.0.2: ALL OK.

### Where it fails

- **Trucks block the radio.** At 120 km/h with trucks between, only 86.9 % are warned in time.
- **Long stops behind trucks.** To stay under 1 % radio time, messages come about 8 s apart after 5 minutes. At 100 km/h with trucks between, 95.7 % are warned in time at first, and only 68.5 % after 20 minutes. On a clear road it stays at 99.5 %.
- **Following too close (S11).** A truck brakes hard 120 m ahead of a car at 100 km/h. The box now tells the car at once: the first voice comes at 96 m, before this change at 19 m. The car still hits, at about 81 km/h, because it needs 184 m to stop. From 240 m behind, 100 % stop in time.
- **Parked vehicle 18 m beside the road.** 85 % of passing cars are warned wrongly. The pack's earlier study expected about 65 %. GPS cannot tell 18 m from the road well enough. A side limit of 15 m would cut this to 52 %, but then 4.5 % of trucks standing 10 m to the side would be missed, instead of 0.6 %.
- **Service road 32 m away (S04).** 3 of 100 extra seeds gave a wrong warning.
- **Not tested at all:** real radio range, GPS under a dashboard, heat, water, and the phone page and fitting steps with real fitters.
<!-- end of results -->

Full numbers: [docs/TEST-REPORT.md](docs/TEST-REPORT.md). Where we did not follow the plan exactly: [docs/deviations.md](docs/deviations.md). Security, and what is weak: [docs/security.md](docs/security.md).

## 7. Demo and pitch links

- Video, 2 minutes: _to be added by the team_
- Pitch deck: _to be added by the team_
- The app has a button, "Play 90-second demo", made for recording the video.

## 8. Team

Team kvaibhav23, IIT Kanpur.

- Who built what: _to be filled in by the team_
- AI help: Claude Code (Anthropic) wrote the firmware, simulator, web app, CAD scripts, drawings and documents in this repository from the team's written specification.
