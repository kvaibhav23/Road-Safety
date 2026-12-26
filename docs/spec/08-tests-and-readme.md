# 8. Tests, acceptance list and README

## Commands that must work from a clean copy

```
python tools/check_pack.py       # data agrees with itself
make test                        # firmware tests on the laptop
make scenarios                   # S01 to S15, writes evidence/scenarios.csv
make batch                       # 8,000 approaches, writes evidence/batch.csv and charts
make firmware                    # ESP32-C3 program
make cad                         # STEP, STL, DXF, GLB
make drawings                    # schematic and harness drawings
make studio                      # opens the web app
```

Give Windows instructions too. Batch or PowerShell scripts are fine if `make` is missing.

## Acceptance list

| # | Check | Pass when |
|---|---|---|
| 1 | One set of alert code | A search finds the alert rule only in `firmware/core` and `reference/` |
| 2 | Proof it is wired to the firmware | Changing `alert.first_voice_s` to 10 and rebuilding moves the first voice at 100 km/h to about 278 m in the web app |
| 3 | Test vectors | All match byte for byte in the host, WebAssembly and chip builds |
| 4 | Scenarios | S01 to S15 meet `expect` for five different seeds |
| 5 | Batch | Within 3 points of the table in `data/scenarios.json`. If not, explain why before changing anything |
| 6 | Oncoming vehicles | No warnings in 1,000 passes |
| 7 | Duty limit | Never above 2.5 % over one hour for one box |
| 8 | Device tab | Every part in `parts3d.json` can be clicked, and the exploded view works for both models |
| 9 | Wiring tab | Every row in `netlist.csv` is visible, and nothing extra |
| 10 | Fault buttons | Each causes the right log code and light, by the firmware |
| 11 | CAD | STEP and DXF open in FreeCAD, sizes match |
| 12 | Vehicle fit | 13 vehicle cards, each with a drawing and a printable page |
| 13 | Offline | The built app works with the network off |
| 14 | Honesty | "What is real here?" is visible, and known limits are in the README |

Test 2 matters most. It shows a judge, in one minute, that the simulation is the real program and not an animation.

## README: the hackathon asks for these eight sections, in this order

1. **Theme and problem.** Theme 01, Safer Speeds on Rural Roads and Highways. In 2025, 48,830 people died in crashes into the back of a vehicle or into a parked one (MoRTH, Road Accidents in India 2025, Table 1.5).
2. **Solution overview.** What it does, who uses it, the two models.
3. **How it works.** Block diagram, message table, five checks, exploded view, wiring drawing.
4. **Setup and run.** The commands above, then "build the hardware" with a link to the SOP.
5. **Data or components.** Parts list with cost, sources, vehicle data, OpenStreetMap credit.
6. **Results.** Tables from `evidence/`, test conditions, and **where it fails**: trucks blocking the radio, following too close, parked vehicles 18 m beside the road, phone-page fitting not yet tried by fitters.
7. **Demo and pitch links.** Video (2 minutes at most) and deck.
8. **Team.** Team kvaibhav23, IIT Kanpur. Who built what, and which AI tools helped.

## Demo video, 2 minutes

| Time | Show |
|---|---|
| 0:00 to 0:20 | The problem: compare view without SANKET |
| 0:20 to 0:50 | Same event with SANKET. The voice, then the car slows |
| 0:50 to 1:10 | Why panel, then the oncoming car staying silent |
| 1:10 to 1:30 | Exploded device, live wiring, car and scooter fitting |
| 1:30 to 2:00 | Results, impact, next step |

## Submission ZIP

Source, `data/`, `cad/` exports, `drawings/`, compiled firmware `.bin`, built web app, `docs/`, `evidence/`, README. Leave out `node_modules`, build caches and secrets. Test by unzipping on another laptop.
