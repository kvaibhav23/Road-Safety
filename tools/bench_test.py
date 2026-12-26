"""Table test with two real boxes (SOP Part B). The laptop gives each box its GPS text by USB. The radio is real.

  python tools/bench_test.py S01 PORT1 PORT2     box 1 stops, box 2 arrives at 100 km/h. Takes about 2.5 minutes
  python tools/bench_test.py S03 PORT1 PORT2     box 2 comes from the other side and must stay silent
  python tools/bench_test.py S01 --rehearse      no boxes: the same GPS text goes to the real firmware core on this laptop

Load firmware/bin/sanket-laptop.bin on both boxes first. Real runs are saved in evidence/bench/."""
import datetime, json, math, pathlib, re, subprocess, sys, threading, time

R = pathlib.Path(__file__).resolve().parent.parent
args = [a for a in sys.argv[1:] if not a.startswith("--")]; rehearse = "--rehearse" in sys.argv
if not args or args[0] not in ("S01", "S03") or (len(args) != 3 and not rehearse): sys.exit(__doc__)
name = args[0]; LAT, LON, M = 25.93, 80.8, 111320.0


def nmea(north, right, kmh, heading, utc):
    lat, lon = LAT + north / M, LON + right / (M * math.cos(math.radians(LAT)))
    ang = lambda v, w: f"{int(v):0{w}d}{(v - int(v)) * 60:08.5f}"
    now = datetime.datetime.fromtimestamp(utc, datetime.timezone.utc)
    body = f"GPRMC,{now:%H%M%S}.00,A,{ang(lat, 2)},N,{ang(lon, 3)},E,{kmh / 1.852:.2f},{f'{heading:.2f}' if kmh > 1 else ''},{now:%d%m%y},,,A"
    c = 0
    for ch in body: c ^= ord(ch)
    return f"${body}*{c:02X}"


STOP, END = 75, 142                                        # box 1 stands still at second 75
def one(t):                                                # metres before the stopping point, km/h
    brake = 60 / 3.6 / 3; s = STOP - t
    if s <= 0: return 0.0, 0.0
    return (1.5 * s * s, 3 * s * 3.6) if s < brake else (1.5 * brake * brake + (s - brake) * 60 / 3.6, 60.0)
def two(t): return 700 - (t - STOP - 35) * 100 / 3.6       # metres to go, 100 km/h all the time


class Boxes:
    def __init__(self):
        import serial
        self.p = [serial.Serial(q, 115200, timeout=0.2) for q in args[1:3]]; self.got = []
        for i, q in enumerate(self.p): threading.Thread(target=self.read, args=(i + 1, q), daemon=True).start()
        self.t0 = time.time() + 1
    def read(self, n, q):
        while True:
            l = q.readline().decode("utf-8", "replace").strip()
            if l: self.got.append((time.time() - self.t0, n, l))
    def second(self, t, a, b):
        time.sleep(max(0, self.t0 + t - time.time()))
        for q, s in zip(self.p, (a, b)): q.write((s + "\r\n").encode())


class Laptop:
    def __init__(self): self.p = subprocess.Popen([R / "build/feed"], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True); self.got = []
    def second(self, t, a, b):
        self.p.stdin.write(f"1 {a}\n2 {b}\nTICK\n"); self.p.stdin.flush()
        while (l := self.p.stdout.readline().strip()) != "OK":
            ms = re.search(r"(?:EVT|ST) (\d+)", l); self.got.append((t + (int(ms[1]) - 1000) / 1000 - t if ms else t, int(l[0]), l[2:]))


link = Laptop() if rehearse else Boxes(); utc = int(time.time()); fed = []
for t in range(END):
    g1, v1 = one(t); g2 = two(t); away = name == "S03"
    a = nmea(-g1, 0, v1, 0, utc + t); b = nmea(g2 if away else -g2, 3.5 if away else 0, 100, 180 if away else 0, utc + t)
    fed.append((t, a, b)); link.second(t, a, b)
    if not rehearse and t % 10 == 0: print(f"  {t} s: box 1 {v1:.0f} km/h, box 2 has {g2:.0f} m to go")
time.sleep(0 if rehearse else 1.5)
got = list(link.got); made = "laptop rehearsal, real firmware core, no radio" if rehearse else "real hardware, GPS text from the laptop"
folder = (R / "build/bench-rehearsal" if rehearse else R / "evidence/bench") / f"{datetime.datetime.now():%Y-%m-%d-%H%M%S}-{name}"; folder.mkdir(parents=True)
for n in (1, 2): (folder / f"box{n}.txt").write_text(f"{name}, box {n}. Made by: {made}\n" + "\n".join(f"{t:8.2f} {l}" for t, k, l in got if k == n) + "\n")
(folder / "gps-text.txt").write_text("\n".join(f"{t} | {a} | {b}" for t, a, b in fed) + "\n")

blink = next((t for t, n, l in got if n == 1 and l.startswith("ST") and "blink=1" in l), None)
before = max([t for t, n, l in got if n == 1 and l.startswith("ST") and "blink=0" in l and (blink is None or t < blink)] or [0])          # the box reports once a second, so the start lies between two reports
voices = [(t, int(m[1]), int(m[2])) for t, n, l in got if n == 2 and (m := re.search(r"CLIP (\d+) VOL (\d+)", l)) and m[1] in "234" and t > 5]
heard = max([int(m[1]) for t, n, l in got if n == 2 and (m := re.search(r"heard=(\d+)", l))] or [0])
rows = [("Box 1 starts blinking within 12 s of standing still", blink is not None and before - STOP <= 12, "never" if blink is None else f"between {before - STOP:.1f} and {blink - STOP:.1f} s"), ("Box 2 hears box 1", heard >= 3, f"{heard} messages")]
if name == "S01":
    want = next(s for s in json.loads((R / "data/scenarios.json").read_text())["scenarios"] if s["id"] == "S01")["expect"]
    rng = lambda key: next((v for k, v in want.items() if key in k and isinstance(v, list)), [0, 9999])
    first = two(voices[0][0]) if voices else None; loud = next((two(t) for t, c, v in voices if c == 4 or v > voices[0][2]), None)
    for text, d, (lo, hi) in (("First voice", first, rng("first_voice")), ("Second, louder voice", loud, rng("second_voice"))): rows.append((f"{text} between {lo} and {hi} m", d is not None and lo <= d <= hi, "none" if d is None else f"{d:.0f} m"))
else: rows.append(("Box 2 stays silent", not voices, f"{len(voices)} warnings"))
text = "\n".join([f"{name}. Made by: {made}"] + [f"{'pass' if ok else 'FAIL'}  {w}: {m}" for w, ok, m in rows]) + "\n"
(folder / "result.txt").write_text(text); print(text + f"Saved in {folder.relative_to(R)}"); sys.exit(not all(ok for _, ok, _ in rows))
