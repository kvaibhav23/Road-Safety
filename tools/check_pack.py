"""Checks that the data in this pack agrees with itself. Run: python tools/check_pack.py
It also writes data/test-vectors.json for the firmware tests."""
import csv, json, math, os, re, sys
R = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
sys.path.insert(0, os.path.join(R, "reference"))
import sanket_ref as S
bad = []
def ok(c, msg):
    print(("ok    " if c else "FAIL  ") + msg)
    if not c: bad.append(msg)
rd = lambda f: list(csv.DictReader(open(os.path.join(R, "data", f), encoding="utf-8")))

# wiring
nets = rd("netlist.csv"); gpio = {}
for n in nets:
    for e in (n["from"], n["to"]):
        if e.startswith("U1.GPIO"): gpio.setdefault(e, set()).add(n["net"])
ok(len(gpio) == 13, f"all 13 free ESP32-C3 SuperMini pins are assigned ({len(gpio)})")
ok(all(len(v) == 1 for v in gpio.values()), "no pin carries two different signals")
q = [e for n in nets for e in (n["from"], n["to"]) if e.startswith("U6.Q")]
ok(sorted(set(q)) == [f"U6.Q{i}" for i in range(8)] and len(q) == 8, "all 8 expander outputs used once each")

# boards and boxes
g = json.load(open(os.path.join(R, "data", "parts3d.json"))); W, H, T = g["pcb"]["size"]
P = g["parts"]
for p in P:
    x, y = p["at"]; w, h, z = p["size"]
    ok(x >= 0 and y >= 0 and x + w <= W and y + h <= H, f"{p['ref']} is inside the board")
for i, a in enumerate(P):
    for b in P[i + 1:]:
        if a["side"] == b["side"] and all(a["at"][k] < b["at"][k] + b["size"][k] and b["at"][k] < a["at"][k] + a["size"][k] for k in (0, 1)):
            ok(False, f"{a['ref']} overlaps {b['ref']}")
for name, b in g["boxes"].items():
    ix, iy, iz = (b["outer"][k] - 2 * b["wall"] for k in range(3))
    top = iz - T - g["clearance_below_pcb"]
    ok(W <= ix and H <= iy, f"{name}: board {W}x{H} fits inside {ix}x{iy}")
    ok(max(p["size"][2] for p in P if p["side"] == "top") <= top, f"{name}: tallest part fits under the lid ({top:.1f} mm free)")
    lid = next(p for p in P if p["side"] == "lid")
    under = [p for p in P if p["side"] == "top" and all(p["at"][k] < lid["at"][k] + lid["size"][k] and lid["at"][k] < p["at"][k] + p["size"][k] for k in (0, 1))]
    ok(max([p["size"][2] for p in under] + [0]) + lid["size"][2] <= top, f"{name}: GPS antenna clears the parts below it")
ok(max(p["size"][2] for p in P if p["side"] == "bottom") <= g["clearance_below_pcb"], "bottom parts fit under the board")

# cost
for c, col in (("SANKET-4", "qty_sanket4"), ("SANKET-2", "qty_sanket2")):
    print(f"      parts cost {c}: Rs {sum(int(r[col]) * int(r['price_inr_each']) for r in rd('bom.csv')):,}")

# numbers
ok(abs(S.airtime_ms() - 71.9) < .1, f"30-byte message lasts {S.airtime_ms():.1f} ms")
ok(S.airtime_ms() / 3000 < .025, f"airtime use {S.airtime_ms() / 30:.2f} % is under 2.5 %")
print("      stopping distance m:", {v: round(S.stopping_distance(v)) for v in (60, 80, 100, 120)})

# path check on straight and curved roads (road drives north, bends right with radius R)
def road(R_):
    f = lambda s: (0.0, s) if R_ is None else (R_ - R_ * math.cos(s / R_), R_ * math.sin(s / R_))
    return f, (lambda s: 0.0 if R_ is None else math.degrees(s / R_))
for R_ in (None, 2000, 800, 500):
    f, hd = road(R_); tr = [f(-d) for d in S.TRAIL_M]
    tr = [(round(e / 8) * 8, round(n / 8) * 8) for e, n in tr]
    err = [(S.path_check(tr, f(-d), hd(-d)), d) for d in range(30, 850, 10)]
    miss = [d for a, d in err if a is None]
    ok(not miss, f"road radius {R_}: vehicle on the path is always found, 30 to 840 m (missed {miss[:4]})")
    ok(max(abs(a - d) for a, d in err if a is not None) < 15, f"road radius {R_}: distance error {max(abs(a - d) for a, d in err if a is not None):.1f} m")
    ok(all(S.path_check(tr, f(-d), hd(-d) + 180) is None for d in range(30, 850, 40)), f"road radius {R_}: oncoming vehicle is ignored")
ok(S.path_check([(0, -d) for d in S.TRAIL_M], (32, -300), 0) is None, "vehicle on a service road 32 m away is ignored")
ok([S.alert_level(d, 100) for d in (420, 416, 223, 222)] == [0, 1, 1, 2], "voice starts at 417 m and gets louder at 222 m, at 100 km/h")

# message test vectors
key = b"SANKET-TEST-KEY-NOT-FOR-PRODUCTS"
cases = [dict(state=2, vclass=1, temp_id=0x12AB34, lat=25.93, lon=80.8, heading_deg=112.5, speed_kmh=0, utc_s=45296,
              trail_en=[(-d * math.sin(math.radians(112.5)), -d * math.cos(math.radians(112.5))) for d in S.TRAIL_M]),
         dict(state=1, vclass=2, temp_id=7, lat=26.4499, lon=80.3319, heading_deg=0, speed_kmh=18, utc_s=0, trail_en=[(0, -d) for d in S.TRAIL_M]),
         dict(state=3, vclass=3, temp_id=0xFFFFFF, lat=-0.0000001, lon=179.9999999, heading_deg=359.9, speed_kmh=200, utc_s=86399, trail_en=[(d, 0) for d in S.TRAIL_M])]
vec = []
for c in cases:
    b = S.encode(key=key, **c); d = S.decode(b, key)
    ok(len(b) == 30 and d and d["temp_id"] == c["temp_id"] and abs(d["lat"] - c["lat"]) < 1e-6, f"message round trip: {b.hex()}")
    ok(S.decode(b[:5] + bytes([b[5] ^ 1]) + b[6:], key) is None, "changed message is rejected")
    vec.append(dict(input={k: (v if k != "trail_en" else [[round(x, 3) for x in p] for p in v]) for k, v in c.items()}, hex=b.hex(), decoded=d))
json.dump(dict(key_ascii=key.decode(), airtime_ms=round(S.airtime_ms(), 3), messages=vec,
               stopping_distance_m={v: round(S.stopping_distance(v), 1) for v in (60, 80, 100, 120)}), open(os.path.join(R, "data", "test-vectors.json"), "w"), indent=1)
print("\nRESULT:", "ALL OK" if not bad else f"{len(bad)} PROBLEMS"); sys.exit(bool(bad))
