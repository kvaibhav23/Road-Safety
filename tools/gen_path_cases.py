"""1,000 random path checks answered by the Python reference. The C++ core must give the same answers.
Run: python tools/gen_path_cases.py OUT.txt     line: ten trail numbers, my east, north, heading, expected distance or 'none'"""
import math, os, random, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "reference"))
import sanket_ref as S
rnd = random.Random(20250101)
with open(sys.argv[1], "w") as f:
    for i in range(1000):
        R = rnd.choice([1, -1]) * rnd.choice([1e9, 3000, 1500, 800, 500, 300])      # straight to sharp bend, left and right
        h0 = rnd.uniform(0, 360)
        def at(s, side=0.0):                                                       # s metres behind the vehicle, along the road
            a = math.radians(h0) - s / R
            e = R * (math.cos(a) - math.cos(math.radians(h0))) * 1 if abs(R) < 1e8 else -s * math.sin(math.radians(h0))
            n = -R * (math.sin(a) - math.sin(math.radians(h0))) * -1 if abs(R) < 1e8 else -s * math.cos(math.radians(h0))
            e = -e if abs(R) < 1e8 else e
            return e + side * math.cos(a), n - side * math.sin(a), math.degrees(a) % 360
        tr = [tuple(round((c + rnd.gauss(0, 3)) / 8) * 8 for c in at(d)[:2]) for d in S.TRAIL_M]
        kind = i % 5
        side = rnd.gauss(0, 5) if kind < 3 else rnd.uniform(-45, 45)
        e, n, hd = at(rnd.uniform(-60, 1000), side)
        hd += rnd.gauss(0, 6) if kind != 4 else rnd.uniform(0, 360)
        d = S.path_check(tr, (e, n), hd % 360)
        f.write(" ".join(repr(float(x)) for p in tr for x in p) + f" {e!r} {n!r} {hd % 360!r} {'none' if d is None else repr(d)}\n")
