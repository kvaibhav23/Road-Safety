# 5. SANKET Studio: device viewer, live wiring and road test

One web app that runs on a laptop without internet. Everything on screen is driven by the firmware running inside it.

## Tab 1: Device

- 3D model from `SANKET-4.glb` and `SANKET-2.glb`, with a switch between them.
- Slider: closed to fully exploded, in the order of `layers_for_exploded_view`.
- Click a part: name, job in one line, size, price, pins it uses, and its wires light up.
- Toggles: lid, resin, wires, sizes in mm, bolt before and after snapping.
- Side list of all parts with cost and the total, from `data/bom.csv`.
- **Live mode:** while a road test runs, the lamps outputs, light pod, radio and speaker glow when the firmware switches them.
- Buttons to download STEP, DXF and STL.

## Tab 2: Wiring

- Drawing generated from `data/netlist.csv`. Hover a wire to see its net name, colour, voltage and note.
- Live values from the running firmware: battery volts, pin states, the last 30-byte message in hex and in plain words.
- Filter by kit K1 to K6. Shows only the wires that kit uses.
- Fault buttons: cut battery wire, cut left lamp wire, break seal, unplug GPS, low battery. Each goes through the HAL, and the firmware must react by itself.

## Tab 3: Road test

**View:** a top view of the road plus a driver's view from the approaching vehicle. Speed, distance and stopping distance are shown on the road.

**What runs**

| Part | Real or modelled |
|---|---|
| Alert, sending, lamps, faults | **Real firmware**, one instance per vehicle, compiled to WebAssembly |
| GPS text | Real NMEA sentences, fed byte by byte at 9600 baud speed |
| Messages | Real 30 bytes. Can be saved and decoded |
| Radio | Modelled: 71.9 ms airtime, collisions, half duplex, chance of hearing from `data/scenarios.json` |
| GPS error | Modelled: slow drift, 3.5 m each box, so 5 m between two |
| Vehicles | Modelled: driver reacts in 2 s and brakes at 3 m/s2 after the voice. A driver with no box brakes only when the hazard is in sight |
| Battery | Modelled: size, lamp load, voltage drop |

Show this table inside the app under "What is real here?". Judges will ask.

**Controls:** scenario list S01 to S15; vehicle types for the front and rear vehicle; speed 40 to 120 km/h; clear or trucks between; sight distance (day, night, fog); box fitted yes or no for each vehicle; time x1, x4, x16; pause and step.

**Why panel:** for the selected vehicle, show the five checks live with a tick or cross and the number behind each. Example: "Same path: 3.1 m, limit 20 m. OK".

**Compare button:** runs the same event twice, side by side, without and with SANKET, with the same random seed. Show the speed on reaching the hazard in both.

**Real road:** include one real stretch of NH-19 near Fatehpur as saved coordinates from OpenStreetMap, with credit. Also allow a GPX file from a phone: one real drive replayed through the firmware. This is the strongest proof possible without hardware.

**Sound:** play the clip the firmware asks for. Record the lines, or use the browser's Hindi voice.

## Tab 4: Vehicle fit

- Cards for all 13 vehicle types in `data/vehicles.yaml`.
- Each opens a simple cutaway drawing (generic shapes, no brand names or logos) with the box, pod, battery, fuse and wire route marked.
- Shows model, kit, wires, tools, time, cautions in red, and a printable one-page card.
- Buttons: "Show wiring for this vehicle" (Tab 2) and "Test this vehicle" (Tab 3).

## Tab 5: Evidence

- Results of the last headless run: pass or fail for S01 to S15, and the batch table for 60, 80, 100 and 120 km/h, clear and with trucks between.
- Chart: distance at first voice against stopping distance.
- "Run again now" with a chosen seed. Same seed must give the same result.
- Download the CSV and the message log. Show firmware version and commit on every export.

## Four levels of proof

| Level | What runs | Needs | Must do? |
|---|---|---|---|
| 1 | Real firmware in the simulator | Laptop | Yes |
| 2 | The compiled ESP32-C3 program in a chip emulator (Wokwi): boots, reads GPS text, sends the right bytes, blinks two LEDs | Free Wokwi licence | Yes if the licence is available |
| 3 | Two real ESP32-C3 boards with radios on a table. The laptop feeds GPS text by USB; messages go through the air | About Rs 1,400 of boards and radios for two | Ready to run |
| 4 | Two boxes in two vehicles on an empty private road, with a passenger watching the laptop, never the driver | Finished prototypes | Written plan only |

## Quality bar

- 40 firmware instances at 60 frames per second on an ordinary laptop, or at x1 speed with a lower frame rate and a note.
- Works in Chrome and Edge, from 1366 x 768 up. Keyboard usable. No text under 14 px.
- Plain look: white or dark road theme, green for working, amber for first warning, red for danger. Colour never the only signal.
- A 90-second guided demo button that plays S01, S03, S10 and the compare view, for the demo video.
