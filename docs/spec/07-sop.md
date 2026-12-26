# 7. SOP: how to build and fit SANKET

SOP means Standard Operating Procedure: a step-by-step manual that anyone can follow. The agent turns this file into `docs/SANKET-SOP.pdf` and a web page, adds a picture to each step from the CAD model or drawings, and leaves a box for a real photo.

## Safety first

- Work with the battery minus terminal removed.
- Never touch orange cables or the main battery of an electric vehicle.
- Fuse first. Do not connect red without a fuse.
- Test on a 12 V bench supply with a 1 A limit before any vehicle.
- Do not test on a public road. Use an empty private road, low speed, and a second person.
- Selling or widely using the radio needs Indian equipment approval.

## Part A: build one prototype

**Tools:** soldering iron, wire stripper, multimeter, hot glue, screwdriver, 12 V bench supply, laptop, USB-C cable.

| Step | Do this | Check before moving on |
|---|---|---|
| A1 | Lay out all parts from `data/bom.csv` | Nothing missing |
| A2 | Set the converter to 5.0 V with nothing connected | Meter reads 4.95 to 5.05 V at 12 V **and** at 24 V input |
| A3 | Load the test program on the ESP32-C3 by USB | Serial text shows `SANKET TEST` |
| A4 | Wire the GPS: 3.3 V, ground, TX to GPIO20 | Near a window, position appears within 5 minutes |
| A5 | Solder the 82 mm antenna wire to the radio, **then** wire it: 3.3 V, ground, GPIO 2, 4, 5, 6, 7 | Test program prints `RADIO OK`. Never transmit without an antenna |
| A6 | Wire the 74HC595: GPIO 4, 6, 9, 10. Add 10k pull-ups on GPIO 2, 8, 9, 10 | All outputs stay off during reset |
| A7 | Connect two relay boards to outputs Q0 and Q1. Join two 12 V bulbs | Left blinks, then right, then both |
| A8 | SANKET-4: wire the amplifier and speaker relay. SANKET-2: wire the buzzer | Voice or beep is heard. Stereo sound returns afterwards |
| A9 | Wire the light pod and the seal loop | Green light. Cutting the loop turns it red |
| A10 | Load the real firmware. Leave on for 1 hour | No reset in the log, nothing hot to touch |
| A11 | Put it in the box, label side up, glue the wires | Self-test passes again with the lid closed |

Make two boxes. One box alone cannot show the main feature.

## Part B: table test with two boxes

1. Put the boxes 2 m apart, both on USB, in laptop link mode.
2. Run `tools/bench_test.py S01`. The laptop feeds each box its GPS text.
3. Box 1 "stops". Its bulbs blink within 12 s.
4. Box 2 "drives" at 100 km/h. It speaks at about 400 m and gets louder at about 220 m.
5. Run S03. Box 2 stays silent.
6. Save both logs to `evidence/bench/`.

## Part C: fit in a vehicle

**Common steps**

| Step | Do this |
|---|---|
| C1 | Choose the kit with the chart in `spec/06`. Read the caution on that vehicle's card |
| C2 | Hold the box in place with tape. Wait for a GPS fix. If none in 5 minutes, move it |
| C3 | Remove the battery minus terminal |
| C4 | Bolt the bracket and box. Tighten until the bolt heads snap off |
| C5 | Red to battery plus through the fuse. Black to bare body metal |
| C6 | Find the indicator wires with a test lamp: they pulse with the turn signal. Join yellow to left, green to right |
| C7 | Sound: plug in the stereo lead, or nothing for SANKET-2 |
| C8 | Fix the pod where the driver sees it without looking down |
| C9 | Pass the seal loop through the bolt hole. Glue the wire sleeve shut |
| C10 | Refit the battery. Open the box's Wi-Fi page. Enter vehicle type, number, language |
| C11 | Follow the self-test: left lamp, right lamp, sound, GPS, radio. It cannot be sealed until all pass |
| C12 | Check the vehicle's own turn signals, hazard switch, horn and stereo still work |

**Then use the card for the vehicle.** Generate one card per entry in `data/vehicles.yaml`, with where the battery usually is, where the box and pod go, the lamp mode, sound type, time and caution.

## Part D: remove or repair

Authorised fitter only: open the panel, drill the two bolts, cut the sleeve, note the box number and reason, fit new bolts and a new seal, run the self-test, record the change.

## Problems and answers

| Problem | Likely cause | Fix |
|---|---|---|
| No GPS | Metal above the box | Move it under plastic |
| Red light at start | Seal loop open or lamp wire open | Read the fault on the Wi-Fi page |
| Both sides blink on a normal turn | Yellow and green are touching | Separate them |
| Car shows a lamp warning | Lamps are computer controlled | Use the blue wire mode |
| Stereo silent | Speaker relay wired backwards | Stereo must be on the resting side |
| Box works, but no warning at the other one | Antenna missing or wrong frequency | Check the antenna and 866 MHz setting |
