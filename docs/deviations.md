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

## How some checks are measured

- **S01 second voice.** A driver who brakes after the first voice is already slow at 222 m, so the louder voice never plays. The test runs S01 twice with the same seed: once with a driver who brakes (first voice, slowing down) and once with one who keeps the speed (where the louder voice starts).
- **S05 "last vehicle heard".** Share of the last vehicle's messages received while the arriving car is within 500 m of it.
- **S11** is recorded, not judged, as the pack asks.
- **"Warned in time"** in the batch means: first voice at or before the stopping distance (2 s reaction, 3 m/s2 braking).

## Results that differ from the pack

- **Vehicle parked 18 m beside the road: 85 % wrong warnings, not about 65 %.** 65 % is the chance that one single GPS error of 5 m brings the distance under 20 m. The real firmware checks again at every GPS reading and every message, and the parked vehicle's trail is itself rounded to 8 m steps, so it gets more chances to be wrong. This is the true behaviour of this firmware and a real weakness.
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
- **Voice.** The Hindi lines are not recorded. The app uses the browser's Hindi voice, and a tone where there is none. The box plays a tone until you record the lines and run `tools/make_voices.py`. We looked at the free Piper Hindi voices: two forbid commercial use, and the licence page of the third could not be opened, so none is included.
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

- **Chip emulator.** There is no Wokwi licence on the build machine, so the Wokwi project in `firmware/wokwi` is ready but was not run. Instead the compiled ESP32-C3 program ran in Espressif's own QEMU emulator: `evidence/chip-emulator.txt`. That build prints its radio messages, because QEMU has no radio. QEMU is also not a stopwatch, so its "PATHCHECK ms" is not the speed of a real chip.
- **STEP and DXF.** AutoCAD, Fusion 360 and FreeCAD are not on the build machine. The STEP files were opened again with OpenCascade, the engine inside FreeCAD, and the DXF files with ezdxf. Please open one of each in your own CAD program.
- **Seal wire.** It ends on the steel bracket inside the bolt hole, because `data/netlist.csv` says the return leg goes to earth there. The hole has a small notch for the wire.
- **SANKET-4 has no solid resin block** in the CAD, only SANKET-2, because the data says "resin-coated board" for the first and "fully potted" for the second.
- **LLCC68 radio.** `data/bom.csv` allows an LLCC68 for the product, but that chip needs two more wires (BUSY and DIO1) and all 13 pins are used. The pin map only fits the SX1276 family (RFM95W).
