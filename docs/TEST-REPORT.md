# SANKET test report

Made by `tools/gen_report.py` from the files in `evidence/`. Run `make evidence` to do every test again.

**In short:** the program and its logic work in simulation. Nothing here proves radio range, GPS reception, heat or water resistance. Those need real parts, and no physical box has been built or driven.

## Acceptance list

| Check | Result | File in evidence/ | How it was made |
|---|---|---|---|
| One set of alert code | ALL OK, one set of alert code | one-core.txt | code search |
| Changing one number changes the web app | 401 m at 15 s, 260 m at 10 s, average of 100 | change-one-number.txt | simulation, real firmware |
| Test vectors, byte for byte | laptop, WebAssembly and chip emulator: 3 of 3 each | host-tests.txt, wasm-tests.txt, chip-emulator.txt | tests and chip emulator |
| S01 to S15, five seeds | pass, S11 recorded | scenarios.csv | simulation, real firmware |
| Batch within 3 points of the study | largest difference 2.3 points | batch.csv | simulation, real firmware |
| Oncoming vehicles | 0 wrong in 1000 | oncoming.csv | simulation, real firmware |
| Duty limit 2.5 % | busiest hour 2.499 % | host-tests.txt | laptop test of the firmware |
| Device tab, wiring tab, fault buttons, vehicle cards, offline | ALL OK (30 of 30) | studio-tests.txt | simulation, real firmware |
| CAD opens and sizes match | ALL OK with OpenCascade and ezdxf. Not opened in FreeCAD, Fusion or AutoCAD | cad-checks.txt | CAD check |
| Drawings match the netlist | ALL OK | drawing-checks.txt | data check |
| Honest limits shown | in the app ("What is real here?"), the README and this report | README.md | by reading |

## Firmware tests on the laptop

36 of 36 tests pass, 3558 checks, with memory and undefined-behaviour checks switched on.

## Scenarios

| Scenario | Seeds 1 to 5 | Seeds 101 to 200 |
|---|---|---|
| S01: Truck breaks down, car behind at 100 | 5 of 5 pass | 89 of 100 |
| S02: Same, on a bend of 800 m radius | 5 of 5 pass | 99 of 100 |
| S03: Oncoming car stays silent | 5 of 5 pass | 100 of 100 |
| S04: Car on a service road 32 m away stays silent | 5 of 5 pass | 97 of 100 |
| S05: Jam of 20 vehicles, one fast car arrives | 5 of 5 pass | 95 of 100 |
| S06: Slow tractor at 18 km/h at night | 5 of 5 pass | 100 of 100 |
| S07: Truck parks at a marked dhaba | 5 of 5 pass | 100 of 100 |
| S08: Motorcycle rider warned by buzzer | 5 of 5 pass | 99 of 100 |
| S09: Broken-down scooter warns a car | 5 of 5 pass | not run |
| S10: Only the truck has a box | 5 of 5 pass | 100 of 100 |
| S11: Too close: truck brakes hard 120 m ahead | Recorded, a known limit | not run |
| S12: Fake message is rejected | 5 of 5 pass | 100 of 100 |
| S13: Power wire cut | 5 of 5 pass | not run |
| S14: Truck battery runs low while blinking | 5 of 5 pass | not run |
| S15: Slow traffic inside a town | 5 of 5 pass | not run |

The second column uses seeds chosen before looking. Some fail: GPS error moves the voice a few metres outside the wanted window, or warns the car on the service road. We left them in.

Every measured value is in `evidence/scenarios.csv`.

## 8,000 approaches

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

![First voice against stopping distance](../evidence/batch-chart.png)

## ESP32-C3 build

- pass core/ compiles for the chip with all warnings treated as errors (13 files)
- pass sanket: program 862 KB of a 1408 KB slot, memory 62 KB of 320 KB
- pass laptop: program 834 KB of a 1408 KB slot, memory 62 KB of 320 KB
- pass testprogram: program 302 KB of a 1408 KB slot, memory 15 KB of 320 KB
- pass emulator: program 288 KB of a 1408 KB slot, memory 24 KB of 320 KB
- pass flash plan ends at 3.73 MB of 4 MB: 2 x 1.38 MB programs, 0.63 MB voices, 0.20 MB safe places, 0.10 MB log

## Chip emulator (Espressif QEMU, no radio, not real hardware)

- pass message vectors match on the chip
- pass the chip reads GPS text and sends signed 30-byte messages
- pass messages say heavy vehicle, slow then stopped, right place
- pass both lamp outputs blink

## SANKET Studio in Chrome, network blocked

- PASS 0 no errors in the browser console
- PASS 2 first voice at 100 km/h follows alert.first_voice_s (15 s): 414.1 m, 15 s of driving is 417 m
- PASS 2 first voice at 100 km/h, 100 other approaches: average 401 m, from 382 to 422 m
- PASS 3 test vectors match in the browser
- PASS 4 Run again now, seed 1: Pass Pass Pass Pass Pass Pass Pass Pass Pass Pass Recorded Pass Pass Pass Pass
- PASS 5.1 Why panel shows the five checks with numbers: Same path: 3.9 m to the side, limit 20 m. OK
- PASS 5.2 compare: same seed, without and with: without "Crash: hits the vehicle ahead at 91 km/h" with "No crash: stopped 10 m before the vehicle ahead. First voice at 414 m"
- PASS 5.3 same seed gives the same run
- PASS 5.4 real NH-19 road: warns: first voice 414 m
- PASS 5.5 GPX replay warns (made-up track, only to test the loader): first voice 328 m at 500 s of 858 s
- PASS 5.6 a bad GPX file gives a clear message
- PASS 5.7 message log has version and commit: # 1.0.0+826f165, commit 63e7520, simulation with real firmware, GPX replay, seed 1
- PASS 8 every part in parts3d.json can be picked, both models: 28 of 28
- PASS 8 clicking in the 3D view picks parts: 17 different parts hit by a grid of clicks
- PASS 9 every netlist row is drawn, nothing extra: 63 of 63
- PASS 9 kit filter hides unused wires: {"K1":62,"K2":61,"K3":49,"K4":49,"K5":49,"K6":49}
- PASS 10 Cut left lamp wire: LAMP_L_OPEN: log "LAMP_L_OPEN 14.1 VSTART 14.1 V", health light red
- PASS 10 Cut right lamp wire: LAMP_R_OPEN: log "LAMP_R_OPEN 14.1 VSTART 14.1 V", health light red
- PASS 10 Break the seal: SEAL_OPEN: log "SEAL_OPEN 14.1 VSTART 14.1 V", health light red
- PASS 10 Unplug GPS: GPS_LOST: log "GPS_LOST 14.1 VSTART 14.1 V", health light red
- PASS 10 Low battery: LOW_BATTERY: log "LOW_BATTERY 11.8 VSTART 14.1 V", health light green
- PASS 10 Cut battery wire: POWER_CUT: log "POWER_CUT 0.0 VSTART 14.1 V", health light dark, no power
- PASS 10 after the power returns the box starts again
- PASS 12 13 vehicle cards with a drawing: 13
- PASS 12 each card prints on one page: 13 of 13
- PASS 12 Test this vehicle opens the road test
- PASS 13 works with the network off: no outside requests
- PASS 15 no text under 14 px and no sideways scroll at 1366 x 768
- PASS 16 40 vehicles at normal speed: 42 vehicles, 2.3 ms of work per frame (60 frames per second leaves 16.7 ms). Shown: 30 frames per second; an empty page gets 30 on this computer right now
- PASS 17 guided demo runs to the end: 86 s, ends with: without "Crash: hits the vehicle ahead at 91 km/h", with "Speed 30 km/h, 121 m to go. First voice at 414 m"

## Known limits

- **Trucks block the radio.** At 120 km/h with trucks between, only 86.9 % are warned in time.
- **Following too close (S11).** A truck brakes hard 120 m ahead: first voice at 12 m, 4.6 s after the truck braked; reaches the truck at 91 km/h. Too late to help.
- **Parked vehicle 18 m beside the road.** 85 % of passing cars are warned wrongly. The pack's earlier study expected about 65 %. GPS cannot tell 18 m from the road well enough.
- **Service road 32 m away (S04).** 3 of 100 extra seeds gave a wrong warning.
- **Not tested at all:** real radio range, GPS under a dashboard, heat, water, and the phone page and fitting steps with real fitters.

## Next levels of proof

- **Two real boards on a table:** ready to run, `tools/bench_test.py`. Not done yet.
- **Two vehicles on an empty private road:** plan in `docs/FIELD-TEST-PLAN.md`. Not done yet.
