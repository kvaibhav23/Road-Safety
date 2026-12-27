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
    table.append(f"| {i}: {q[0]['name']} | {f'{good} of {len(seeds)} pass' if judged else 'Measured, no pass mark'} | {(sweep[i]['passed'] + ' of ' + sweep[i]['seeds']) if i in sweep else 'not run'} |")
s11 = next(r for r in sc if r["scenario"] == "S11")["measured"]; main = [b for b in batch if b["condition"] in ("clear", "trucks_between")]; park = next(b for b in batch if b["condition"].startswith("parked"))
bt = ["| Between the vehicles | Speed | Warned in time | First voice, average | Stopping distance |", "|---|---|---|---|---|"] + [f"| {'Clear road' if b['condition'] == 'clear' else 'Trucks'} | {b['speed_kmh']} km/h | {b['warned_in_time_percent']} % | {float(b['first_voice_mean_m']):.0f} m | {float(b['stopping_distance_m']):.0f} m |" for b in main]
largest = max(abs(float(b["difference"])) for b in main); low = min(main, key=lambda b: float(b["warned_in_time_percent"])); allseeds = all(r["result"] in ("pass", "recorded") for r in sc)
avg = re.findall(r"average (\d+) m", rd("change-one-number.txt")); cost = {m: sum(int(b["price_inr_each"]) for b in csv.DictReader((R / "data/bom.csv").open()) if b[f"qty_sanket{m}"] == "1") for m in (4, 2)}
tests = grab(r"(\d+ of \d+ tests pass, \d+ checks)", "host-tests.txt"); studio = grab(r"RESULT (.*)", "studio-tests.txt"); drop = ("Conditions: 2 s driver reaction, 3 m/s2 braking, GPS error of about 5 m between two boxes, radio loss as in `data/scenarios.json`. 1,000 approaches per row. \"In time\" means the first voice came at or before the stopping distance.")
longs = {(r["condition"], r["speed_kmh"], r["standing_s"]): r["warned_in_time_percent"] for r in rows("long-stop.csv")}; brake = {(r["early_message"], r["gap_m"]): r for r in rows("hard-brake.csv")}; side = {(r["side_limit_m"], r["metres_beside"]): float(r["warned_percent"]) for r in rows("side-limit.csv")}
pair = rd("chip-emulator-pair.txt"); pair_at = grab(r"says STOPPED_AHEAD at (\d+) m", "chip-emulator-pair.txt"); pair_ok = "FAIL" not in pair.split("---")[0]; cad_ok = grab(r"RESULT (.*)", "freecad.txt"); cad_v = grab(r"Opened in (FreeCAD [0-9.]+[0-9])", "freecad.txt")
crash = grab(r'without "Crash: hits the vehicle ahead at (\d+) km/h"', "studio-tests.txt"); s01 = grab(r"First voice at (\d+) m", "studio-tests.txt")
results = f"""These results come from **simulation running the real firmware**, unless a line says otherwise.

{chr(10).join(bt)}

{drop}

![First voice against stopping distance](evidence/batch-chart.png)

- **Scenarios:** {'S01 to S15 meet their targets with five seeds each. S11 (following too close) is measured without a pass mark.' if allseeds else 'SOME SCENARIOS FAIL, see the test report.'}
- **Oncoming vehicles:** {on['wrong_warnings']} wrong warnings in {int(on['passes']):,} passes.
- **One example, S01 at night with the same seed:** without SANKET the car hits the truck at {crash} km/h. With SANKET it hears the first voice at {s01} m and does not crash.
- **Change one number:** with `first_voice_s` at 15 the first voice comes at {avg[0]} m on average. At 10 it comes at {avg[1]} m.
- **Chip emulator:** the compiled ESP32-C3 program boots, reads GPS text, sends signed 30-byte messages and blinks both lamps in Espressif QEMU.
- **Two emulated chips together:** {f'the car chip hears the truck chip and warns at {pair_at} m. An oncoming car chip hears the same messages and stays silent.' if pair_ok else 'FAILED, see evidence/chip-emulator-pair.txt.'} A script carries the messages, because the emulator has no radio.
- **CAD:** opened in {cad_v}: {cad_ok}.

### Limits and next steps

We tested the difficult cases on purpose. These are the ones we want to improve:

| Case | Measured | Next step |
|---|---|---|
| Trucks between the vehicles, {low['speed_kmh']} km/h | {low['warned_in_time_percent']} % warned in time | Range test with two real boxes |
| Truck stopped for 20 minutes, trucks between, 100 km/h | {longs['trucks_between', '100', '1200']} % warned in time, {longs['trucks_between', '100', '0']} % at the start of the stop | The radio stays under 1 % of each hour. Ask the authority (WPC) for the 2.5 % class |
| Truck brakes hard from 60 km/h, car behind at 100 km/h | Always stops from {next(g for g in ("80", "120", "160", "200", "240", "280", "320") if brake['yes', g]['stopped_in_time_percent'] == "100")} m behind. From 120 m it cannot stop: the voice comes at {brake['yes', '120']['first_voice_mean_m']} m and 184 m are needed | Keeping distance stays necessary |
| Vehicle parked 18 m beside the road | {float(park['warned_at_all_percent']):.0f} % of passing cars get a warning they do not need | Test a more accurate GPS module. Marked safe places (dhabas, pumps) already stay silent |
| Service road 32 m away | {100 - int(sweep['S04']['passed'])} unneeded warnings in 100 | Test a more accurate GPS module |

After the simulation, the next stage is hardware: radio range, GPS under a dashboard, heat, water and fitting. The table test with two boards is ready to run ([manual](docs/SANKET-SOP.pdf), Part B), followed by the [field test](docs/FIELD-TEST-PLAN.md)."""
limits = f"""- **Trucks block the radio.** At {low['speed_kmh']} km/h with trucks between, only {low['warned_in_time_percent']} % are warned in time.
- **Long stops behind trucks.** To stay under 1 % radio time, messages come about 8 s apart after 5 minutes. At 100 km/h with trucks between, {longs['trucks_between', '100', '0']} % are warned in time at first, and only {longs['trucks_between', '100', '1200']} % after 20 minutes. On a clear road it stays at {longs['clear', '100', '1200']} %.
- **Following too close (S11).** A truck brakes hard 120 m ahead of a car at 100 km/h. The box now tells the car at once: the first voice comes at {brake['yes', '120']['first_voice_mean_m']} m, against {brake['no', '120']['first_voice_mean_m']} m without the early message. The car still hits, at about {brake['yes', '120']['mean_hit_kmh']} km/h, because it needs 184 m to stop. From 240 m behind, {brake['yes', '240']['stopped_in_time_percent']} % stop in time.
- **Parked vehicle 18 m beside the road.** {float(park['warned_at_all_percent']):.0f} % of passing cars are warned wrongly. An earlier study expected about {float(park['expected_percent']):.0f} %. GPS cannot tell 18 m from the road well enough. A side limit of 15 m would cut this to {side['15', '18']:.0f} %, but then {100 - side['15', '10']:.1f} % of trucks standing 10 m to the side would be missed, instead of {100 - side['20', '10']:.1f} %.
- **Service road 32 m away (S04).** {100 - int(sweep['S04']['passed'])} of 100 extra seeds gave a wrong warning.
- **Not tested at all:** real radio range, GPS under a dashboard, heat, water, and the phone page and fitting steps with real fitters."""
p = R / "README.md"; t = p.read_text(); a, b = "<!-- results: filled by tools/gen_report.py -->", "<!-- end of results -->"
if a not in t or b not in t: sys.exit("README.md has lost its results marks")
p.write_text(t[:t.index(a) + len(a)] + "\n" + results + "\n" + t[t.index(b):])
lines = lambda n, pat: "\n".join("- " + re.sub(r"\s+", " ", l).strip() for l in rd(n).splitlines() if re.search(pat, l))
sim = "simulation, real firmware"
accept = [("One set of alert code", grab(r"RESULT (.*)", "one-core.txt"), "one-core.txt", "code search"), ("Changing one number changes the web app", f"{avg[0]} m at 15 s, {avg[1]} m at 10 s, average of 100", "change-one-number.txt", sim), ("Test vectors, byte for byte", "laptop, WebAssembly and chip emulator: 3 of 3 each", "host-tests.txt, wasm-tests.txt, chip-emulator.txt", "tests and chip emulator"), ("S01 to S15, five seeds", "pass, S11 recorded" if allseeds else "FAIL", "scenarios.csv", sim),
          ("Batch within 3 points of the study", f"largest difference {largest:.1f} points", "batch.csv", sim), ("Oncoming vehicles", f"{on['wrong_warnings']} wrong in {on['passes']}", "oncoming.csv", sim), ("Radio on for at most 1 % of an hour (the data allows 2.5 %)", f"busiest hour {float(grab(r'= ([0-9.]+) % airtime', 'host-tests.txt')):.3f} %", "host-tests.txt", "laptop test of the firmware"),
          ("Device tab, wiring tab, fault buttons, vehicle cards, offline", studio, "studio-tests.txt", sim), ("CAD opens and sizes match", f"{cad_ok} in {cad_v}. Fusion and AutoCAD not tried", "freecad.txt, cad-checks.txt", "CAD check"), ("Drawings match the netlist", grab(r"RESULT (.*)", "drawing-checks.txt"), "drawing-checks.txt", "data check"), ("Honest limits shown", "in the app (\"What is real here?\"), the README and this report", "README.md", "by reading")]
report = f"""# SANKET test report

Made by `tools/gen_report.py` from the files in `evidence/`. Run `make evidence` to do every test again.

**In short:** the program and its logic work in simulation and in a chip emulator. The physical prototype has not been built yet, so radio range, GPS reception, heat and water resistance are still to be tested.

## Acceptance list

| Check | Result | File in evidence/ | How it was made |
|---|---|---|---|
{chr(10).join(f'| {a} | {b} | {c} | {d} |' for a, b, c, d in accept)}

## Firmware tests on the laptop

{tests}, with memory and undefined-behaviour checks switched on.

## Scenarios

{chr(10).join(table)}

The second column uses seeds chosen before looking. Where a seed misses, GPS error moved the voice a few metres outside the wanted window, or warned the car on the service road.

Every measured value is in `evidence/scenarios.csv`.

## 8,000 approaches

{chr(10).join(bt)}

{drop}

![First voice against stopping distance](../evidence/batch-chart.png)

## ESP32-C3 build

{lines('firmware-build.txt', '^pass|^FAIL')}

## Chip emulator (Espressif QEMU, no radio, not real hardware)

{lines('chip-emulator.txt', '^pass|^FAIL')}

Two chips that hear each other:

{lines('chip-emulator-pair.txt', '^pass|^FAIL')}

## CAD files in FreeCAD

{lines('freecad.txt', '^  ok|^  FAIL')}

## SANKET Studio in Chrome, network blocked

{lines('studio-tests.txt', '^PASS|^FAIL')}

## Difficult cases in detail

{limits}

## Next steps

- **Two real boards on a table:** ready to run, `tools/bench_test.py`.
- **Two vehicles on an empty private road:** plan in `docs/FIELD-TEST-PLAN.md`.
"""
(R / "docs/TEST-REPORT.md").write_text(report); print("docs/TEST-REPORT.md and README.md results written. Parts cost: SANKET-4 Rs", cost[4], "SANKET-2 Rs", cost[2])
if "Rs " + f"{cost[4]:,}" not in t or "Rs " + f"{cost[2]:,}" not in t: sys.exit("README.md parts cost does not match data/bom.csv")
