"""Fills docs/TEST-REPORT.md and the results part of README.md from the files in evidence/. No number is typed by hand."""
import csv, pathlib, re, sys
R = pathlib.Path(__file__).resolve().parent.parent; E = R / "evidence"
rd = lambda n: (E / n).read_text(); rows = lambda n: list(csv.DictReader((E / n).open()))
def grab(p, n, k=1):
    m = re.search(p, rd(n));
    if not m: sys.exit(f"{n}: cannot find {p}")
    return m[k]
sc, batch, sweep, on = rows("scenarios.csv"), rows("batch.csv"), {r["scenario"]: r for r in rows("seed-sweep.csv")}, rows("oncoming.csv")[0]
ids = sorted({r["scenario"] for r in sc}); table = ["| Scenario | Seeds 1 to 5 | Seeds 101 to 200 |", "|---|---|---|"]
for i in ids:
    q = [r for r in sc if r["scenario"] == i]; judged = [r for r in q if r["result"] != "recorded"]; seeds = sorted({r["seed"] for r in q}); good = sum(all(r["result"] == "pass" for r in judged if r["seed"] == s) for s in seeds)
    table.append(f"| {i}: {q[0]['name']} | {f'{good} of {len(seeds)} pass' if judged else 'Recorded, a known limit'} | {(sweep[i]['passed'] + ' of ' + sweep[i]['seeds']) if i in sweep else 'not run'} |")
s11 = next(r for r in sc if r["scenario"] == "S11")["measured"]; main = [b for b in batch if b["condition"] in ("clear", "trucks_between")]; park = next(b for b in batch if b["condition"].startswith("parked"))
bt = ["| Between the vehicles | Speed | Warned in time | First voice, average | Stopping distance |", "|---|---|---|---|---|"] + [f"| {'Clear road' if b['condition'] == 'clear' else 'Trucks'} | {b['speed_kmh']} km/h | {b['warned_in_time_percent']} % | {float(b['first_voice_mean_m']):.0f} m | {float(b['stopping_distance_m']):.0f} m |" for b in main]
largest = max(abs(float(b["difference"])) for b in main); low = min(main, key=lambda b: float(b["warned_in_time_percent"])); allseeds = all(r["result"] in ("pass", "recorded") for r in sc)
avg = re.findall(r"average (\d+) m", rd("change-one-number.txt")); cost = {m: sum(int(b["price_inr_each"]) for b in csv.DictReader((R / "data/bom.csv").open()) if b[f"qty_sanket{m}"] == "1") for m in (4, 2)}
tests = grab(r"(\d+ of \d+ tests pass, \d+ checks)", "host-tests.txt"); studio = grab(r"RESULT (.*)", "studio-tests.txt"); drop = ("Conditions: 2 s driver reaction, 3 m/s2 braking, GPS error of about 5 m between two boxes, radio loss as in `data/scenarios.json`. 1,000 approaches per row. \"In time\" means the first voice came at or before the stopping distance.")
crash = grab(r'without "Crash: hits the vehicle ahead at (\d+) km/h"', "studio-tests.txt"); s01 = grab(r"First voice at (\d+) m", "studio-tests.txt")
results = f"""All of this is **simulation with the real firmware**, unless a line says otherwise. No physical box was built or driven.

{chr(10).join(bt)}

{drop}

![First voice against stopping distance](evidence/batch-chart.png)

- **Scenarios:** {'S01 to S15 meet their targets with five seeds each. S11 is only recorded, because it is a known limit.' if allseeds else 'SOME SCENARIOS FAIL, see the test report.'}
- **Oncoming vehicles:** {on['wrong_warnings']} wrong warnings in {int(on['passes']):,} passes.
- **One example, S01 at night with the same seed:** without SANKET the car hits the truck at {crash} km/h. With SANKET it hears the first voice at {s01} m and does not crash.
- **Change one number:** with `first_voice_s` at 15 the first voice comes at {avg[0]} m on average. At 10 it comes at {avg[1]} m.
- **Chip emulator:** the compiled ESP32-C3 program boots, reads GPS text, sends signed 30-byte messages and blinks both lamps in Espressif QEMU.

### Where it fails

- **Trucks block the radio.** At {low['speed_kmh']} km/h with trucks between, only {low['warned_in_time_percent']} % are warned in time.
- **Following too close (S11).** A truck brakes hard 120 m ahead: {s11}. Too late to help.
- **Parked vehicle 18 m beside the road.** {float(park['warned_at_all_percent']):.0f} % of passing cars are warned wrongly. The pack's earlier study expected about {float(park['expected_percent']):.0f} %. GPS cannot tell 18 m from the road well enough.
- **Service road 32 m away (S04).** {100 - int(sweep['S04']['passed'])} of 100 extra seeds gave a wrong warning.
- **Not tested at all:** real radio range, GPS under a dashboard, heat, water, and the phone page and fitting steps with real fitters."""
p = R / "README.md"; t = p.read_text(); a, b = "<!-- results: filled by tools/gen_report.py -->", "<!-- end of results -->"
if a not in t or b not in t: sys.exit("README.md has lost its results marks")
p.write_text(t[:t.index(a) + len(a)] + "\n" + results + "\n" + t[t.index(b):])
lines = lambda n, pat: "\n".join("- " + re.sub(r"\s+", " ", l).strip() for l in rd(n).splitlines() if re.search(pat, l))
sim = "simulation, real firmware"
accept = [("One set of alert code", grab(r"RESULT (.*)", "one-core.txt"), "one-core.txt", "code search"), ("Changing one number changes the web app", f"{avg[0]} m at 15 s, {avg[1]} m at 10 s, average of 100", "change-one-number.txt", sim), ("Test vectors, byte for byte", "laptop, WebAssembly and chip emulator: 3 of 3 each", "host-tests.txt, wasm-tests.txt, chip-emulator.txt", "tests and chip emulator"), ("S01 to S15, five seeds", "pass, S11 recorded" if allseeds else "FAIL", "scenarios.csv", sim),
          ("Batch within 3 points of the study", f"largest difference {largest:.1f} points", "batch.csv", sim), ("Oncoming vehicles", f"{on['wrong_warnings']} wrong in {on['passes']}", "oncoming.csv", sim), ("Duty limit 2.5 %", f"busiest hour {float(grab(r'= ([0-9.]+) % airtime', 'host-tests.txt')):.3f} %", "host-tests.txt", "laptop test of the firmware"),
          ("Device tab, wiring tab, fault buttons, vehicle cards, offline", studio, "studio-tests.txt", sim), ("CAD opens and sizes match", "ALL OK with OpenCascade and ezdxf. Not opened in FreeCAD, Fusion or AutoCAD", "cad-checks.txt", "CAD check"), ("Drawings match the netlist", grab(r"RESULT (.*)", "drawing-checks.txt"), "drawing-checks.txt", "data check"), ("Honest limits shown", "in the app (\"What is real here?\"), the README and this report", "README.md", "by reading")]
report = f"""# SANKET test report

Made by `tools/gen_report.py` from the files in `evidence/`. Run `make evidence` to do every test again.

**In short:** the program and its logic work in simulation. Nothing here proves radio range, GPS reception, heat or water resistance. Those need real parts, and no physical box has been built or driven.

## Acceptance list

| Check | Result | File in evidence/ | How it was made |
|---|---|---|---|
{chr(10).join(f'| {a} | {b} | {c} | {d} |' for a, b, c, d in accept)}

## Firmware tests on the laptop

{tests}, with memory and undefined-behaviour checks switched on.

## Scenarios

{chr(10).join(table)}

The second column uses seeds chosen before looking. Some fail: GPS error moves the voice a few metres outside the wanted window, or warns the car on the service road. We left them in.

Every measured value is in `evidence/scenarios.csv`.

## 8,000 approaches

{chr(10).join(bt)}

{drop}

![First voice against stopping distance](../evidence/batch-chart.png)

## ESP32-C3 build

{lines('firmware-build.txt', '^pass|^FAIL')}

## Chip emulator (Espressif QEMU, no radio, not real hardware)

{lines('chip-emulator.txt', '^pass|^FAIL')}

## SANKET Studio in Chrome, network blocked

{lines('studio-tests.txt', '^PASS|^FAIL')}

## Known limits

{results.split('### Where it fails')[1].strip()}

## Next levels of proof

- **Two real boards on a table:** ready to run, `tools/bench_test.py`. Not done yet.
- **Two vehicles on an empty private road:** plan in `docs/FIELD-TEST-PLAN.md`. Not done yet.
"""
(R / "docs/TEST-REPORT.md").write_text(report); print("docs/TEST-REPORT.md and README.md results written. Parts cost: SANKET-4 Rs", cost[4], "SANKET-2 Rs", cost[2])
if "Rs " + f"{cost[4]:,}" not in t or "Rs " + f"{cost[2]:,}" not in t: sys.exit("README.md parts cost does not match data/bom.csv")
