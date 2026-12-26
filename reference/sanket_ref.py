"""SANKET reference logic in plain Python (no libraries).
The C++ firmware core must give the same answers. data/test-vectors.json is made from this file.
"""
import hashlib, hmac, math, struct

TRAIL_M = (100, 220, 380, 600, 900)
UNIT_M = 8
STATE = {"SLOW": 1, "STOPPED": 2, "POSSIBLE_BREAKDOWN": 3, "ALERTING": 4}
VCLASS = {"CAR": 0, "HEAVY": 1, "TRACTOR": 2, "TWO_WHEELER": 3, "THREE_WHEELER": 4}
M_PER_DEG = 111319.49


def to_local(lat0, lon0, lat, lon):
    """East, north in metres from (lat0, lon0). Good to a few cm within 2 km."""
    return ((lon - lon0) * M_PER_DEG * math.cos(math.radians(lat0)), (lat - lat0) * M_PER_DEG)


def to_geo(lat0, lon0, e, n):
    return (lat0 + n / M_PER_DEG, lon0 + e / (M_PER_DEG * math.cos(math.radians(lat0))))


# ---------------------------------------------------------------- message: 30 bytes, big-endian
def encode(state, vclass, temp_id, lat, lon, heading_deg, speed_kmh, trail_en, utc_s, key):
    """trail_en: five (east, north) offsets in metres from the vehicle to points it has already passed."""
    head = (1 << 6) | (state << 3) | vclass                       # version 1 | state | vehicle class
    b = struct.pack(">B", head) + temp_id.to_bytes(3, "big")
    b += struct.pack(">ii", round(lat * 1e7), round(lon * 1e7))
    b += struct.pack(">BB", round(heading_deg / 360 * 256) % 256, min(255, round(speed_kmh * 2)))
    for e, n in trail_en:
        b += struct.pack(">bb", max(-127, min(127, round(e / UNIT_M))), max(-127, min(127, round(n / UNIT_M))))
    b += struct.pack(">H", int(utc_s % 86400) // 2)
    return b + hmac.new(key, b, hashlib.sha256).digest()[:4]


def decode(b, key):
    if len(b) != 30 or not hmac.compare_digest(hmac.new(key, b[:26], hashlib.sha256).digest()[:4], b[26:]):
        return None
    lat, lon = struct.unpack(">ii", b[4:12])
    t = struct.unpack(">10b", b[14:24])
    return dict(version=b[0] >> 6, state=(b[0] >> 3) & 7, vclass=b[0] & 7, temp_id=int.from_bytes(b[1:4], "big"),
                lat=lat / 1e7, lon=lon / 1e7, heading_deg=b[12] * 360 / 256, speed_kmh=b[13] / 2,
                trail=[(t[i] * UNIT_M, t[i + 1] * UNIT_M) for i in range(0, 10, 2)],
                utc_s=struct.unpack(">H", b[24:26])[0] * 2)


# ---------------------------------------------------------------- is that vehicle ahead of me, on my path?
def smooth_path(pts, step=5.0):
    """Catmull-Rom curve through the points, knots by chord length. Returns [(e, n, distance_from_vehicle)]."""
    P = [(2 * pts[0][0] - pts[1][0], 2 * pts[0][1] - pts[1][1])] + list(pts)
    a, b, c = pts[-3], pts[-2], pts[-1]
    h1, h2 = math.dist(a, b), math.dist(b, c)                     # continue the bend past the last point
    turn = math.atan2(c[1] - b[1], c[0] - b[0]) - math.atan2(b[1] - a[1], b[0] - a[0])
    turn = (turn + math.pi) % (2 * math.pi) - math.pi
    ang = math.atan2(c[1] - b[1], c[0] - b[0]) + turn * h2 / max(1e-6, (h1 + h2) / 2)
    P.append((c[0] + h2 * math.cos(ang), c[1] + h2 * math.sin(ang)))
    T = [0.0]
    for p, q in zip(P, P[1:]):
        T.append(T[-1] + max(1e-6, math.dist(p, q)))
    out, dist = [], 0.0
    for i in range(1, len(P) - 2):
        n = max(1, int((T[i + 1] - T[i]) / step))
        for k in range(n + (i == len(P) - 3)):
            t = T[i] + (T[i + 1] - T[i]) * k / n
            lerp = lambda p, q, t0, t1: tuple((u * (t1 - t) + v * (t - t0)) / (t1 - t0) for u, v in zip(p, q))
            A = [lerp(P[i + j - 1], P[i + j], T[i + j - 1], T[i + j]) for j in range(3)]
            B = [lerp(A[j], A[j + 1], T[i + j - 1], T[i + j + 1]) for j in range(2)]
            p = lerp(B[0], B[1], T[i], T[i + 1])
            if out:
                dist += math.dist(p, out[-1][:2])
            out.append((p[0], p[1], dist))
    return out


def path_check(trail, me_en, my_heading_deg, lateral_limit=20, heading_limit=35):
    """me_en: my position in metres from the other vehicle. Returns distance to it along the path, or None."""
    c = smooth_path([(0.0, 0.0)] + list(trail))
    i = min(range(len(c)), key=lambda j: (c[j][0] - me_en[0]) ** 2 + (c[j][1] - me_en[1]) ** 2)
    if i == 0 or i == len(c) - 1 or math.dist(c[i][:2], me_en) > lateral_limit:
        return None
    a, b = c[max(0, i - 1)], c[min(len(c) - 1, i + 1)]
    road = math.degrees(math.atan2(a[0] - b[0], a[1] - b[1]))      # compass direction of travel on that path
    if abs((road - my_heading_deg + 180) % 360 - 180) > heading_limit:
        return None
    return c[i][2]


def stopping_distance(v_kmh, reaction=2.0, braking=3.0):
    v = v_kmh / 3.6
    return v * reaction + v * v / (2 * braking)


def alert_level(distance_m, my_kmh, other_kmh=0.0):
    """0 = silent, 1 = first voice, 2 = louder."""
    if distance_m is None or my_kmh < 50 or my_kmh - other_kmh < 30:
        return 0
    t = distance_m / (my_kmh / 3.6)
    if t <= 8:
        return 2
    return 1 if t <= 15 or distance_m <= stopping_distance(my_kmh) + 40 else 0


def airtime_ms(n=30, sf=7, bw=125e3, cr=1, pre=8):
    ts = 2 ** sf / bw
    s = 8 + max(math.ceil((8 * n - 4 * sf + 28 + 16) / (4 * sf)) * (cr + 4), 0)
    return (pre + 4.25 + s) * ts * 1000
