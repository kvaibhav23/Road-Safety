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
| Radio on for at most 1 % of an hour (the data allows 2.5 %) | busiest hour 0.999 % | host-tests.txt | laptop test of the firmware |
| Device tab, wiring tab, fault buttons, vehicle cards, offline | ALL OK (33 of 33) | studio-tests.txt | simulation, real firmware |
| CAD opens and sizes match | ALL OK in FreeCAD 1.0.2. Not opened in Fusion or AutoCAD | freecad.txt, cad-checks.txt | CAD check |
| Drawings match the netlist | ALL OK | drawing-checks.txt | data check |
| Honest limits shown | in the app ("What is real here?"), the README and this report | README.md | by reading |

## Firmware tests on the laptop

37 of 37 tests pass, 3568 checks, with memory and undefined-behaviour checks switched on.

## Scenarios

| Scenario | Seeds 1 to 5 | Seeds 101 to 200 |
|---|---|---|
| S01: Truck breaks down, car behind at 100 | 5 of 5 pass | 89 of 100 |
| S02: Same, on a bend of 800 m radius | 5 of 5 pass | 99 of 100 |
| S03: Oncoming car stays silent | 5 of 5 pass | 100 of 100 |
| S04: Car on a service road 32 m away stays silent | 5 of 5 pass | 97 of 100 |
| S05: Jam of 20 vehicles, one fast car arrives | 5 of 5 pass | 97 of 100 |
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
- pass sanket: program 862 KB of a 1408 KB slot, memory 59 KB of 320 KB
- pass laptop: program 834 KB of a 1408 KB slot, memory 59 KB of 320 KB
- pass testprogram: program 302 KB of a 1408 KB slot, memory 15 KB of 320 KB
- pass emulator: program 314 KB of a 1408 KB slot, memory 22 KB of 320 KB
- pass flash plan ends at 3.73 MB of 4 MB: 2 x 1.38 MB programs, 0.63 MB voices, 0.20 MB safe places, 0.10 MB log

## Chip emulator (Espressif QEMU, no radio, not real hardware)

- pass message vectors match on the chip
- pass the chip reads GPS text and sends signed 30-byte messages
- pass messages say heavy vehicle, slow then stopped, right place
- pass both lamp outputs blink

Two chips that hear each other:

- pass all four chips start
- pass warning case: the car's chip heard 12 of the 12 messages the truck's chip sent
- pass warning case: the car's chip says STOPPED_AHEAD at 394 m (15 s at 100 km/h is 417 m)
- pass warning case: then BRAKE_NOW closer in
- pass warning case: the truck's chip hears the car's answer and tells its driver BEHIND
- pass oncoming case: the car's chip heard 12 of 12 messages and passed the truck
- pass oncoming case: no warning at all (0 wrong)

## CAD files in FreeCAD

- ok SANKET-4.step: 49 solids (expected 49), 0 damaged, 81.42 x 166.00 x 29.00 mm outside
- ok SANKET-2.step: 49 solids (expected 49), 0 damaged, 104.00 x 193.00 x 61.50 mm outside
- ok PROTOTYPE.step: 11 solids, 0 damaged, 130.00 x 90.00 x 40.00 mm outside
- ok bolt-before.step: 1 solids, 0 damaged, 9.24 x 9.00 x 17.50 mm outside
- ok bolt-after.step: 1 solids, 0 damaged, 9.00 x 9.00 x 12.50 mm outside
- ok SANKET-4.step: 43 of 43 parts found by name with the right size
- ok SANKET-4: lid is 62.0 x 50.0 mm, the data says 62 x 50
- ok SANKET-2.step: 43 of 43 parts found by name with the right size
- ok SANKET-2: lid is 68.0 x 56.0 mm, the data says 68 x 56
- ok base.stl: closed shape ready to print, 6980 triangles, 80.0 x 50.0 x 20.0 mm
- ok clamp-bottom.stl: closed shape ready to print, 764 triangles, 58.0 x 19.0 x 16.0 mm
- ok clamp.stl: closed shape ready to print, 740 triangles, 58.0 x 19.0 x 16.0 mm
- ok lid.stl: closed shape ready to print, 812 triangles, 62.0 x 50.0 x 3.6 mm
- ok pod.stl: closed shape ready to print, 1068 triangles, 40.0 x 28.0 x 12.5 mm
- ok prototype-base.stl: closed shape ready to print, 1244 triangles, 130.0 x 90.0 x 37.0 mm
- ok prototype-lid.stl: closed shape ready to print, 1068 triangles, 130.0 x 90.0 x 5.0 mm
- ok sanket2-base.stl: closed shape ready to print, 6980 triangles, 86.0 x 56.0 x 25.0 mm
- ok sanket2-lid.stl: closed shape ready to print, 812 triangles, 68.0 x 56.0 x 4.6 mm
- ok sanket2-pod.stl: closed shape ready to print, 2348 triangles, 40.0 x 28.0 x 12.5 mm
- ok SANKET-4-drawing.dxf: opens, lines per layer {'OUTLINE': 718, 'BOARD': 145}
- ok SANKET-2-drawing.dxf: opens, lines per layer {'BOARD': 141, 'OUTLINE': 677}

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
- PASS 5.5 GPX replay warns (made-up track, only to test the loader): first voice 319 m at 505 s of 858 s
- PASS 5.6 a bad GPX file gives a clear message
- PASS 5.7 message log has version and commit: # 1.0.0+2097330, commit 2097330 with local changes, simulation with real firmware, GPX replay, seed 1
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
- PASS 16 40 vehicles at normal speed: 42 vehicles, 1.4 ms of work per frame (60 frames per second leaves 16.7 ms). Shown: 60 frames per second; an empty page gets 61 on this computer right now
- PASS 17 guided demo runs to the end: 86 s, ends with: without "Crash: hits the vehicle ahead at 91 km/h", with "Speed 30 km/h, 121 m to go. First voice at 414 m"
- PASS 18 opens with a double-click: 3D model, firmware and road test work from one file: 43 parts, first voice 414 m
- PASS 18 the recorded Hindi line plays: clips played with length in seconds: 2:2.32
- PASS 18 double-click: nothing else is loaded, no errors

## Known limits

- **Trucks block the radio.** At 120 km/h with trucks between, only 86.9 % are warned in time.
- **Long stops behind trucks.** To stay under 1 % radio time, messages come about 8 s apart after 5 minutes. At 100 km/h with trucks between, 95.7 % are warned in time at first, and only 68.5 % after 20 minutes. On a clear road it stays at 99.5 %.
- **Following too close (S11).** A truck brakes hard 120 m ahead of a car at 100 km/h. The box now tells the car at once: the first voice comes at 96 m, before this change at 19 m. The car still hits, at about 81 km/h, because it needs 184 m to stop. From 240 m behind, 100 % stop in time.
- **Parked vehicle 18 m beside the road.** 85 % of passing cars are warned wrongly. The pack's earlier study expected about 65 %. GPS cannot tell 18 m from the road well enough. A side limit of 15 m would cut this to 52 %, but then 4.5 % of trucks standing 10 m to the side would be missed, instead of 0.6 %.
- **Service road 32 m away (S04).** 3 of 100 extra seeds gave a wrong warning.
- **Not tested at all:** real radio range, GPS under a dashboard, heat, water, and the phone page and fitting steps with real fitters.

## Next levels of proof

- **Two real boards on a table:** ready to run, `tools/bench_test.py`. Not done yet.
- **Two vehicles on an empty private road:** plan in `docs/FIELD-TEST-PLAN.md`. Not done yet.
