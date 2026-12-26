# 2. Electronics

Source files: `data/netlist.csv` (every connection), `data/bom.csv` (parts and prices), `data/parts3d.json` (sizes).

## Blocks

```
Vehicle battery -> fuse -> surge guard -> 5 V converter -> ESP32-C3 (makes 3.3 V)
GPS -> brain            radio <-> brain
brain -> 74HC595 -> lamp switches -> indicator wires
                 -> speaker relay, amplifier on/off, buzzer, hazard-button pulse
brain -> audio filter -> amplifier -> relay -> car speaker
brain -> light pod      seal loop -> brain
```

## Pin map, ESP32-C3 SuperMini (all 13 pins used)

| GPIO | Job | Boot note |
|---|---|---|
| 0 | Battery voltage, divider 150k / 10k | |
| 1 | Seal loop | |
| 2 | Radio chip select | Boot pin: 10k pull-up |
| 3 | Lamp wire check | |
| 4, 5, 6 | SPI clock, in, out. Shared by radio and 74HC595 | |
| 7 | Radio interrupt | |
| 8 | Light pod data | Boot pin: 10k pull-up |
| 9 | 74HC595 latch | Boot pin: 10k pull-up |
| 10 | 74HC595 output enable, active low | 10k pull-up: **everything off until the firmware runs** |
| 20 | GPS text in | |
| 21 | Audio out | Prints boot text; keep the amplifier off until ready |

**Change from the earlier device PDF:** a 74HC595 output expander is added. The earlier pin list had no pin left for the speaker changeover relay, the buzzer or the hazard-button pulse. The expander costs about Rs 10 and also makes start-up safe.

Because SPI is shared, the driver must reload the full output byte before every latch pulse, and must hold a lock so radio traffic and output updates never mix.

## Lamp switches: two modes

| Mode | Use | How |
|---|---|---|
| DIRECT | Vehicles with a normal indicator relay, all two- and three-wheelers, trucks, tractors | Q1 and Q2 feed battery voltage to the left and right indicator wires, 75 flashes a minute |
| HAZ_PULSE | New cars whose lamps are run by a body computer, and electric cars | A short ground pulse on the hazard button wire, same as a finger press. The box reads the lamp wires to confirm they are blinking, and pulses again to stop |

Why two modes: pushing power into a computer-controlled lamp wire can set a fault code.

Two separate lamp outputs are needed. Joining left and right would make a normal turn signal blink both sides.

## Protection

| Risk | Protection |
|---|---|
| Short circuit | Fuse within 150 mm of the battery: 15 A, or 7.5 A on two- and three-wheelers |
| Truck voltage spikes | SMCJ33A surge guard. Clamps near 53 V; lamp switches are rated 55 V, converter 80 V |
| Reverse battery | Series diode in the converter path; label and colour code on the loom |
| Firmware hangs | Watchdog reset within 2 s. Reset turns every output off |
| Flat battery | Lamps stop at 11.8 V, 12.0 V (two-wheelers) or 23.6 V |
| Stereo damage | Relay rests on the stereo side. Speaker minus is never joined to earth |
| Power cut | Two 470 uF capacitors give time to save one log line |

## Power sums (the Studio must recompute these live)

| Vehicle | Lamp load | Average current while blinking | Blinking time |
|---|---|---|---|
| Truck, 24 V, 6 x 21 W | 126 W | 2.6 A | 21 Ah in 8 h |
| Car or tractor, 12 V, 4 x 21 W | 84 W | 3.5 A | 28 Ah in 8 h |
| Motorcycle, 12 V, 4 x 10 W | 40 W | 1.7 A | 0.6 Ah in the 20-minute limit |
| Electric scooter, 12 V, 4 x 3 W LED | 12 W | 0.5 A | 0.2 Ah in 20 minutes |

The box itself uses about 0.5 W while listening. In a parked, safe place it sleeps; target under 5 mA from the battery.

A typical bike battery is only 4 to 5 Ah. That is why blinking stops after 20 minutes on two-wheelers, while the radio keeps warning.

## Drawings to generate

1. `drawings/schematic.svg` and `.pdf` from the netlist: grouped into power, brain, GPS, radio, outputs, audio, pod.
2. One WireViz harness per kit (K1 to K6): wire colour, size, length, fuse, plugs.
3. A one-page "how it connects" picture for non-engineers.

A check in `tools/` must fail if any net has only one end, or if a drawing shows a connection that is not in the netlist.

## Known electrical questions for a real build

- With a blown fuse, turning on an indicator could feed the box backwards through a lamp switch. Test it; add a series diode or a second switch if needed.
- Lamp switch heating: about 0.6 W each at 5 A during the on time. Check inside a sealed box at 60 C.
- LED indicator lamps may glow faintly from the lamp check current. Keep it under 0.2 mA.
- Radio approval class. See `radio.fallback_period_s`.
