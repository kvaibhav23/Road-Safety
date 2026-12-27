# Deviations: what differs from the brief, and why

Simple rule: if something could not be done exactly as written, the closest honest version is here.

## Numbers and rules the pack did not give

These are in `firmware/core/tuning.h` (firmware) and `struct Model` in `firmware/targets/sim/world.h` (simulator).

| Choice | Value | Why |
|---|---|---|
| STOPPED goes back to SLOW | Two GPS readings above 3 km/h | The state table has no such step. Without it the lamps would blink while creeping forward, which the spec forbids |
| Alert ends if the vehicle ahead is gone | 30 s without a message, or two readings off its path | The spec only says "passed it" |
| GPS lost during an alert | Carry on from the last speed for 10 s, then stop. A new alert needs a GPS fix under 3 s old | Not in the spec, but a test for it is |
| Trail shorter than 900 m | Under 100 m: five zeros. Otherwise the last known direction is continued straight | The spec only covers "no trail" |
| 20-minute lamp limit on two-wheelers | Counted from the moment it stopped, so 1,190 s of blinking | Keeps S09 inside its 1,210 s limit |
| Hard braking | Lamps blink at once under 20 km/h, even if still rolling, for at most 5 s | The spec says "at once" and also "never while moving slowly" |
| Safe place edge | Leaves SAFE only 20 m beyond the 60 m circle | Stops GPS drift from switching it on and off |
| ALERTING messages | Never silence a queue | A fast car behind would otherwise silence the stopped vehicle it is alerting about |
| Battery wire cut | Under 6 V for two readings in a row | Engine cranking dips to about 7 to 8 V |
| `Hal::radioOk()` | One extra function in the interface | The self-test needs to know that the radio chip answered |
| NMEA parser | Our own, 100 lines, tested | TinyGPSPlus calls the Arduino clock, and the core must not call a clock |
| Simulated drivers | Slow to 30 km/h, then stop 10 m behind. Lamps that blink are seen from 3 times further away. Night sight 80 m | The spec gives only reaction time and braking |

## Two changes to the firmware rules, made after the first full version

- **Radio time: at most 1 % of each hour, not 2.5 %.** The data allows 2.5 %. India's 2021 rules for 865 to 868 MHz (G.S.R. 853(E)) are reported to allow 25 mW and 1 % for general devices, and 2.5 % only for tracking and data devices ([source](https://www.autoabode.com/blog/lora-frequency-bands-india-wpc-rules-eta-compliance), one company's article; the official page did not open for us). So the box follows the stricter limit. The first 100 messages in any hour go every 3 s, about 5 minutes. After that they are spread out, about 8 s apart, so the box never falls silent. **Price:** after those 5 minutes, warnings through trucks come late more often (`evidence/long-stop.csv`). If the authority confirms the 2.5 % class, change one number: `kDutyLimit` in `firmware/core/tuning.h`, and raise `kFastSends` with it. Ask the authority before any radio test.
- **Hard braking is told at once.** The state table waits for "under 20 km/h for 2 s" before the first message. After braking harder than 5 m/s2 from highway speed, the box now sends "slow" messages straight away. With a truck braking hard 120 m ahead, the first voice comes at about 96 m instead of 19 m. That is still too late to stop at that gap, but a car 240 m behind now always stops (`evidence/hard-brake.csv`).

## How some checks are measured

- **S01 second voice.** A driver who brakes after the first voice is already slow at 222 m, so the louder voice never plays. The test runs S01 twice with the same seed: once with a driver who brakes (first voice, slowing down) and once with one who keeps the speed (where the louder voice starts).
- **S05 "last vehicle heard".** Share of the last vehicle's messages received while the arriving car is within 500 m of it.
- **S11** is recorded, not judged, as the pack asks.
- **"Warned in time"** in the batch means: first voice at or before the stopping distance (2 s reaction, 3 m/s2 braking).

## Results that differ from the pack

- **Vehicle parked 18 m beside the road: 85 % wrong warnings, not about 65 %.** 65 % is the chance that one single GPS error of 5 m brings the distance under 20 m. The real firmware checks again at every GPS reading and every message, and the parked vehicle's trail is itself rounded to 8 m steps, so it gets more chances to be wrong. This is the true behaviour of this firmware and a real weakness.
  We measured whether a tighter side limit would help (`evidence/side-limit.csv`). At 15 m instead of 20 m the wrong warnings fall from 85 % to 52 %, but the box then misses 4.5 % of trucks standing 10 m to the side, for example on the shoulder while the car is in the fast lane. At 20 m it misses 0.6 %. A missed truck is worse than a wrong voice, so the limit stays at 20 m. Marked safe places (dhabas, pumps) stay silent.
- **Other seeds.** Seeds 1 to 5 all pass. With seeds 101 to 200, S01 passes 89 times, S05 95, S04 97, S02 and S08 99, the rest 100. GPS error sometimes moves the voice a few metres outside the wanted window, and in 3 of 100 runs the car on the service road was warned wrongly. See `evidence/seed-sweep.csv`.

## Mismatches found inside the pack

The data files were followed.

- `spec/08` says the first voice moves to about 278 m with a 10 s limit, `START-HERE.md` says about 270 m. Both are right: 278 m is the limit, and one GPS reading per second makes the real voice start 0 to 28 m later.
- `data/bom.csv` counts 7 LEDs in the light pod. `data/parts3d.json` has a 7 LED triangle plus a health LED, which is 8.
- In `data/netlist.csv` the net `LAMP_SENSE` is used for two separate wires (left and right lamp). Read literally it would join both indicators. They are drawn as two wires.
- `K1.COIL_N` is on both `GND` and `SPK_SEL`. This is the transistor Q3, which has no row of its own.
- The lamp wire check has no source of current: a cut wire and a good lamp both read 0 V while the lamp is off. The chip firmware switches on the weak pull-up inside GPIO3 to make a difference of a few hundredths of a volt. **This has not been tried on real parts.**

## SANKET Studio

- **3D library.** Plain three.js instead of react-three-fiber. Fewer packages, same result.
- **Voice.** The eight Hindi lines are clips made with an open computer voice (Kokoro-82M, voice hf_alpha, Apache 2.0 licence). The app and the box use the same files: `voices/1.wav` to `8.wav`, packed in `firmware/bin/voices.bin`. A speech recognition program (Whisper small) wrote down words that sound the same for all eight lines, with loose spelling. It heard line 1, "Sanket", least clearly. Nobody has heard them through a vehicle speaker yet, and a Hindi speaker should listen to them once. To use a person's voice, replace the WAV files and run `tools/make_voices.py voices`.
- **One file.** `SANKET-Studio.html` holds the whole app, because browsers do not load separate script files from disk. It opens with a double-click.
- **GPX replay** was tested only with a made-up track along NH-19. No real drive has been replayed yet. The broken-down truck in a replay is virtual.
- **Low battery** is written in the log, but the health light stays green, because `spec/04` does not list it as a fault. A lost GPS turns the light red after 10 minutes with the engine on.
- **Top view** is straightened, and the width of the road is drawn larger than its length. The driver's view keeps the real curve.
- **40 vehicles at 60 frames per second** was tried on one Apple laptop only. It showed 60 in normal mode and 30 in battery saving mode, where even an empty page gets 30. So the check compares with an empty page and also records the work per frame.
- **First voice with the limit at 10 s** is about 260 m on average, not 278 m. The same gap of about 17 m exists at 15 s (401 m against 417 m): the box must wait for the next GPS reading and message.

## Drawings and manual

- The schematic is an SVG made from the netlist, not a KiCad project, because KiCad is not on the build machine and its rule check could not be run.
- WireViz runs with Graphviz compiled to WebAssembly (`tools/dot.mjs`), so Graphviz does not have to be installed.
- Wire lengths other than the 150 mm fuse rule and the 5 m truck loom, and the size of the thin wires, are our proposal.
- The SOP has no real photos. Its steps and times have not been tried by a fitter.
- `tools/bench_test.py` was checked with the real firmware core on the laptop, not with real boards.
- `tools/windows.ps1` was written but not run on Windows.

## Tools

- **Chip emulator.** There is no Wokwi licence on the build machine, so the Wokwi project in `firmware/wokwi` is ready but was not run. Instead the compiled ESP32-C3 program ran in Espressif's own QEMU emulator: one chip alone (`evidence/chip-emulator.txt`), and two chips that hear each other, for the warning and the oncoming case (`evidence/chip-emulator-pair.txt`). QEMU has no radio, so a script carries each message from one chip to the other, and nothing is lost on the way. QEMU is also not a stopwatch, so its "PATHCHECK ms" is not the speed of a real chip.
- **STEP, STL and DXF** were opened in FreeCAD 1.0.2, without its window: `evidence/freecad.txt`. This found tiny cracks in the two prototype STL files that our own check had missed. They are fixed. AutoCAD and Fusion 360 have not been tried.
- **A mistake in the simulator, found and fixed.** Every radio counted as busy until 1 s before time zero, so a vehicle that had stopped long before was silent. Only runs with an earlier stop were affected (S05). All results were made again.
- **Seal wire.** It ends on the steel bracket inside the bolt hole, because `data/netlist.csv` says the return leg goes to earth there. The hole has a small notch for the wire.
- **SANKET-4 has no solid resin block** in the CAD, only SANKET-2, because the data says "resin-coated board" for the first and "fully potted" for the second.
- **LLCC68 radio.** `data/bom.csv` allows an LLCC68 for the product, but that chip needs two more wires (BUSY and DIO1) and all 13 pins are used. The pin map only fits the SX1276 family (RFM95W).
