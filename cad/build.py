"""Builds both SANKET boxes and the prototype box from data/parts3d.json and cad/extra_dims.json.
Run: python cad/build.py [SANKET-4 SANKET-2 prototype]     Writes cad/out/. Stops with an error if any check fails."""
import json, math, os, struct, sys
import cadquery as cq
import ezdxf
from cadquery import exporters, importers
from ezdxf.enums import TextEntityAlignment
from OCP.BRepAdaptor import BRepAdaptor_Curve
from OCP.BRepLib import BRepLib
from OCP.GCPnts import GCPnts_QuasiUniformDeflection
from OCP.gp import gp_Ax2, gp_Dir, gp_Pnt
from OCP.HLRAlgo import HLRAlgo_Projector
from OCP.HLRBRep import HLRBRep_Algo, HLRBRep_HLRToShape

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "out")
D = json.load(open(os.path.join(HERE, "..", "data", "parts3d.json"), encoding="utf-8"))
X = json.load(open(os.path.join(HERE, "extra_dims.json"), encoding="utf-8"))
PW, PH, PT = D["pcb"]["size"]
WIRE = {"RED": "#d62828", "BLACK": "#222222", "YELLOW": "#f2c200", "GREEN": "#2a9d4a", "BLUE": "#2563c9", "WHITE": "#f5f5f5", "WHITE_BLACK": "#cfcfcf", "GREY": "#9a9a9a", "GREY_BLACK": "#6b6b6b", "SEAL_LOOP": "#7a4a24"}
METAL = {"BRACKET", "STRAP_PLATE", "BOLT1", "BOLT2", "BOLT1_HEX", "BOLT2_HEX", "NUT1", "NUT2", "MIRROR_WASHER"}
problems = []


def ok(c, msg):
    print(("  ok    " if c else "  FAIL  ") + msg)
    if not c: problems.append(msg)


def box(x, y, z, w, h, t, r=0):
    b = cq.Workplane("XY", origin=(x + w / 2, y + h / 2, z)).box(w, h, t, centered=(True, True, False))
    return b.edges("|Z").fillet(r) if r else b


cyl = lambda x, y, z, d, h: cq.Workplane("XY", origin=(x, y, z)).circle(d / 2).extrude(h)
cyly = lambda x, y, z, d, h: cq.Workplane("XZ", origin=(x, y, z)).circle(d / 2).extrude(-h)      # along +y
hexa = lambda x, y, z, af, h: cq.Workplane("XY", origin=(x, y, z)).polygon(6, af / math.cos(math.pi / 6)).extrude(h)


def tube(points, d):                                                            # round wire along straight pieces
    s = None
    for a, b in zip(points, points[1:]):
        v = cq.Vector(*b) - cq.Vector(*a)
        c = cq.Workplane(cq.Plane(origin=a, normal=v.toTuple())).circle(d / 2).extrude(v.Length)
        s = c if s is None else s.union(c)
    for p in points[1:-1]: s = s.union(cq.Workplane("XY", origin=p).sphere(d / 2))
    return s


def build(model):
    B, P = D["boxes"][model], []                                                # P: name, solid, colour, layer
    W, H, Z = B["outer"]; t = B["wall"]; lug = B["lugs"]["size"]
    x0, y0 = (PW - W) / 2, (PH - H) / 2
    z0 = -PT - D["clearance_below_pcb"] - t; ztop = z0 + Z; zin = ztop - t      # zin: underside of the lid
    add = lambda n, s, c, layer: P.append((n, s, c, layer))
    b, g, S = X["bolt"], X["gland"], X["seal"]

    # base: tray, posts with pins for the board, two lugs, hole for the wires
    base = box(x0, y0, z0, W, H, zin - z0, B["corner_radius"]).cut(box(x0 + t, y0 + t, z0 + t, W - 2 * t, H - 2 * t, Z, max(0.5, B["corner_radius"] - t)))
    for hx, hy in D["pcb"]["holes_mm"]:
        base = base.union(cyl(hx, hy, z0 + t, X["post"]["d"], D["clearance_below_pcb"])).union(cyl(hx, hy, z0 + t, X["post"]["pin_d"], D["clearance_below_pcb"] + PT))
    by = y0 + H / 2; bolts = [(x0 - lug[0] / 2 - b["outward"], by), (x0 + W + lug[0] / 2 + b["outward"], by)]
    for lx in (x0 - lug[0], x0 + W): base = base.union(box(lx, by - lug[1] / 2, z0, lug[0], lug[1], lug[2]))
    for bx, _ in bolts: base = base.cut(cyl(bx, by, z0 - 1, b["hole"], lug[2] + 2))
    sx, sy = bolts[1][0], by + (b["hole"] + S["notch_d"]) / 2 - 0.4             # seal wire goes down a notch beside the second bolt
    notch = cyl(sx, sy, z0 - 10, S["notch_d"], 10 + lug[2] + 1)
    groove = box(sx - S["groove_w"] / 2, sy, z0 + lug[2] - S["groove_h"], S["groove_w"], lug[1], 5)
    base = base.cut(notch).cut(groove)
    J = next(p for p in D["parts"] if p["ref"] == "J1"); gx = J["at"][0] + J["size"][0] / 2; gz = g["centre_z"]; ywall = y0 + H
    base = base.cut(cyly(gx, ywall - t - 1, gz, g["hole_d"], t + 2))
    add("BASE", base, "#3d4852", "base")

    L = X["lid_lip"]
    ring = box(x0 + t + L["gap"], y0 + t + L["gap"], zin - L["height"], W - 2 * t - 2 * L["gap"], H - 2 * t - 2 * L["gap"], L["height"], max(0.5, B["corner_radius"] - t)).cut(
        box(x0 + t + L["gap"] + L["thickness"], y0 + t + L["gap"] + L["thickness"], zin - L["height"], W - 2 * (t + L["gap"] + L["thickness"]), H - 2 * (t + L["gap"] + L["thickness"]), L["height"], 0.3))
    add("LID", box(x0, y0, zin, W, H, t, B["corner_radius"]).union(ring), "#52606d", "lid")

    pcb = box(0, 0, -PT, PW, PH, PT, D["pcb"]["corner_radius"])
    for hx, hy in D["pcb"]["holes_mm"]: pcb = pcb.cut(cyl(hx, hy, -PT - 1, D["pcb"]["hole_d"], PT + 2))
    add("PCB", pcb, "#14532d", "pcb")
    for p in D["parts"]:
        if p.get("only", model) != model: continue
        (px, py), (w, h, z) = p["at"], p["size"]
        pz = {"top": 0, "bottom": -PT - z, "lid": zin - z}[p["side"]]
        s = cq.Workplane("YZ", origin=(px, py + h / 2, pz + z / 2)).circle(z / 2).extrude(w) if p.get("shape") == "cylinder-x" else box(px, py, pz, w, h, z)
        add(p["ref"], s, p["color"], "AE2" if p["side"] == "lid" else p["side"] + " parts")

    # bracket, break-off bolts, nuts, seal loop
    bt, bw = X["bracket"]["thickness"], X["bracket"]["width"]; zb = z0 - bt
    br = box(x0 - lug[0], by - bw / 2, zb, W + 2 * lug[0], bw, bt).cut(notch)
    for bx, _ in bolts: br = br.cut(cyl(bx, by, zb - 1, b["hole"], bt + 2))
    add("BRACKET", br, "#8a94a0", "bracket and bolts")
    zl = z0 + lug[2]
    for i, (bx, _) in enumerate(bolts, 1):
        body = cyl(bx, by, zl, b["round_head_d"], b["round_head_h"]).union(cyl(bx, by, zb - b["nut_h"] - 1, b["d"], zl - zb + b["nut_h"] + 1))
        if i == 2: body = body.cut(box(bx - S["groove_w"] / 2, by + b["d"] / 2 + 0.1, zl, S["groove_w"], 5, S["groove_h"]))       # the seal wire leaves under the head
        head = cyl(bx, by, zl + b["round_head_h"], b["neck_d"], b["neck_h"]).union(hexa(bx, by, zl + b["round_head_h"] + b["neck_h"], b["hex_af"], b["hex_h"]))
        add(f"BOLT{i}", body, "#b8c0c8", "bracket and bolts")
        add(f"BOLT{i}_HEX", head, "#d9a441", "bracket and bolts")
        add(f"NUT{i}", hexa(bx, by, zb - b["nut_h"], b["nut_af"], b["nut_h"]).cut(cyl(bx, by, zb - b["nut_h"], b["d"] + 0.1, b["nut_h"])), "#9aa3ad", "bracket and bolts")

    # wires: straight, about 80 mm outside the box
    y1, y2 = J["at"][1] + J["size"][1], ywall + g["length"] + X["wire_length_outside"]
    add("GLAND", cyly(gx, ywall, gz, g["outer_d"], g["length"]).cut(cyly(gx, ywall, gz, g["hole_d"], g["length"])), "#1f2933", "harness")
    slots = {"RED": (-1.7, -2.8, 2.9), "BLACK": (1.7, -2.8, 2.9), "YELLOW": (-3.5, -0.4, 1.3), "GREEN": (-2.1, -0.4, 1.3), "BLUE": (-0.7, -0.4, 1.3), "WHITE": (0.7, -0.4, 1.3), "WHITE_BLACK": (2.1, -0.4, 1.3),
             "GREY": (3.5, -0.4, 1.3), "GREY_BLACK": (-3.1, 1.3, 1.3)}
    for n, (dx, dz, d) in slots.items():
        if model == "SANKET-2" and n in ("BLUE", "WHITE", "WHITE_BLACK", "GREY", "GREY_BLACK"): continue
        add("WIRE_" + n, cyly(gx + dx, y1, gz + dz, d, y2 - y1), WIRE[n], "harness")
    sw = S["wire_d"]; zs = zl - S["groove_h"] / 2
    loop = tube([(gx + 3.1, y1, gz + 1.3), (gx + 3.1, ywall + g["length"] + 3, gz + 1.3), (sx, ywall + g["length"] + 3, gz + 1.3), (sx, ywall + g["length"] + 3, zs), (sx, sy, zs), (sx, sy, zb + 0.1)], sw)                                # ends on the bracket, which is earth
    add("WIRE_SEAL_LOOP", loop, WIRE["SEAL_LOOP"], "harness")
    add("POD_CABLE", cyly(gx, y1, gz + 2.2, 2.6, y2 - y1), "#30363d", "harness")

    # light pod at the end of its cable, front face up
    q = X["pod"]; name = "POD-B" if model == "SANKET-2" else "POD-L"; w, h, d = D["pods"][name]["outer"]; pw = q["wall"]
    ox, oy, oz = gx - w / 2, y2, gz + 2.2 - d / 2 - 1
    shell = box(ox, oy, oz + q["back"], w, h, d - q["back"], 3).cut(box(ox + pw, oy + pw, oz + q["back"], w - 2 * pw, h - 2 * pw, d - q["back"] - pw, 1))
    side = q["triangle_side"]; tx, ty = ox + q["triangle_at"][0], oy + q["triangle_at"][1]
    tri = lambda s, z, th: cq.Workplane("XY", origin=(tx, ty, z)).polyline([(-s / 2, -s * 0.2887), (s / 2, -s * 0.2887), (0, s * 0.5774)]).close().extrude(th)
    zf = oz + d; hx, hy = ox + q["health_at"][0], oy + q["health_at"][1]
    shell = shell.cut(tri(side, zf - pw, pw)).cut(cyl(hx, hy, zf - pw, q["health_d"], pw))
    zc = zf - pw - q["board_drop"]
    shell = shell.cut(cyly(gx, oy - 0.1, gz + 2.2, 2.8, pw + 0.2))
    if name == "POD-B":
        cx, cy = ox + q["buzzer_at"][0], oy + q["buzzer_at"][1]
        for k in range(5):
            a = k * 2 * math.pi / 5
            shell = shell.cut(cyl(cx + 3 * math.cos(a), cy + 3 * math.sin(a), zf - pw, q["buzzer_hole_d"], pw))
        add("POD_BUZZER", cyl(cx, cy, zc - q["buzzer_h"] + 1.5, q["buzzer_d"], q["buzzer_h"]), "#111111", "pod")
    add("POD_SHELL", shell, "#2d3640", "pod")
    add("POD_BACK", box(ox, oy, oz, w, h, q["back"], 3), "#3d4852", "pod")
    add("POD_WINDOW", tri(side, zf - pw, pw), "#ff5a3c", "pod")
    add("POD_HEALTH", cyl(hx, hy, zf - pw, q["health_d"], pw), "#3ddc84", "pod")
    lb = box(tx - side / 2 + 0.5, ty - side * 0.2887, zc - q["board_t"], side - 1, side * 0.866, q["board_t"])
    add("POD_BOARD", lb, "#14532d", "pod")
    lw, lh, lt = q["led"]; r = side * 0.19
    pts = [(-r * 1.6, -r), (0, -r), (r * 1.6, -r), (-r * 0.8, r * 0.35), (r * 0.8, r * 0.35), (0, r * 1.7), (0, r * 0.35)]
    pts[6] = (0, -r * 0.33 + 0.2)
    leds = None
    for ax, ay in pts:
        k = box(tx + ax * 0.95 - lw / 2, ty + ay * 1.0 - lh / 2, zc, lw, lh, lt)
        leds = k if leds is None else leds.union(k)
    add("POD_LEDS", leds, "#ffd9c9", "pod")

    if model == "SANKET-2":
        c = X["clamp"]; R = c["bore"] / 2 + c["wall"]; cx, cyy = gx, oy + h / 2; zc0 = oz - R; wd = c["width"]; f = R + c["ear"]
        def half(up):
            s = cq.Workplane("XZ", origin=(cx, cyy + wd / 2, zc0)).circle(R).extrude(wd)
            s = s.union(box(cx - f, cyy - wd / 2, zc0 - 5, 2 * f, wd, 10))
            if up: s = s.union(box(cx - 9, cyy - wd / 2, zc0, 18, wd, R))
            s = s.cut(cq.Workplane("XZ", origin=(cx, cyy + wd, zc0)).circle(c["bore"] / 2).extrude(2 * wd))
            for e in (-1, 1): s = s.cut(cyl(cx + e * (R + c["ear"] / 2), cyy, zc0 - 20, c["bolt_hole"], 40))
            return s.intersect(box(cx - 60, cyy - 60, zc0 + c["gap"] / 2 if up else zc0 - 60, 120, 120, 60 - c["gap"] / 2))
        add("CLAMP_TOP", half(True), "#4a5568", "pod"); add("CLAMP_BOTTOM", half(False), "#4a5568", "pod")
        add("CLAMP_SLEEVE", cq.Workplane("XZ", origin=(cx, cyy + wd / 2, zc0)).circle(c["bore"] / 2).circle(c["sleeve_bore"] / 2).extrude(wd), "#1a1a1a", "pod")
        m = X["mirror_washer"]; mx = ox - 30
        add("MIRROR_WASHER", cyl(mx, cyy, oz, m["outer_d"], m["thickness"]).union(box(mx - m["tab"][0] / 2, cyy, oz, m["tab"][0], m["outer_d"] / 2 + m["tab"][1], m["thickness"])).cut(cyl(mx, cyy, oz - 1, m["hole_d"], 9)), "#8a94a0", "pod")
        s = X["strap_plate"]; pl = box(PW / 2 - s["length"] / 2, by - s["width"] / 2, zb - s["thickness"], s["length"], s["width"], s["thickness"], 2)
        for bx, _ in bolts: pl = pl.cut(cyl(bx, by, zb - 9, s["nut_hole"], 12))
        for e in (-1, 1): pl = pl.cut(box(PW / 2 + e * (s["length"] / 2 - 5) - s["slot"][0] / 2, by - s["slot"][1] / 2, zb - 9, s["slot"][0], s["slot"][1], 12))
        add("STRAP_PLATE", pl, "#8a94a0", "bracket and bolts")
        cav = box(x0 + t, y0 + t, z0 + t, W - 2 * t, H - 2 * t, zin - z0 - t, max(0.5, B["corner_radius"] - t))
        for n, s_, _, layer in P:
            if s_.val().BoundingBox().zmin < zin and layer not in ("pod", "bracket and bolts") and n != "GLAND": cav = cav.cut(s_)
        big = max(cav.solids().vals(), key=lambda v: v.Volume())
        add("RESIN", cq.Workplane(obj=big), "#c9a227", "base")
    return P, dict(x0=x0, y0=y0, z0=z0, zin=zin, ztop=ztop, W=W, H=H, Z=Z, t=t, lug=lug)


def bb(s): return s.val().BoundingBox() if len(s.vals()) == 1 else cq.Compound.makeCompound(s.vals()).BoundingBox()


def true_size(shapes):                                                          # from a fine mesh: exact for curved parts, where OpenCascade's own box is loose
    v = [q for s in shapes for q in s.tessellate(0.01, 0.1)[0]]
    return [max(getattr(q, k) for q in v) - min(getattr(q, k) for q in v) for k in "xyz"]


def check(model, P, G):
    boxes = [(n, s, bb(s)) for n, s, _, _ in P]
    clash = []
    for i, (n, s, a) in enumerate(boxes):
        for m, r, b in boxes[i + 1:]:
            if a.xmax <= b.xmin or b.xmax <= a.xmin or a.ymax <= b.ymin or b.ymax <= a.ymin or a.zmax <= b.zmin or b.zmax <= a.zmin: continue
            v = sum(q.Volume() for q in s.intersect(r).solids().vals())
            if v > 0.01: clash.append(f"{n} and {m} {v:.3f} mm3")
    ok(not clash, f"{model}: no two of {len(P)} parts overlap by more than 0.01 mm3 {clash[:6]}")
    by = {n: b for n, _, b in boxes}
    inside = (G["x0"] + G["t"], G["y0"] + G["t"], G["x0"] + G["W"] - G["t"], G["y0"] + G["H"] - G["t"]); p = by["PCB"]
    gap = min(p.xmin - inside[0], p.ymin - inside[1], inside[2] - p.xmax, inside[3] - p.ymax)
    ok(gap >= 0.8, f"{model}: board has {gap:.2f} mm free on every side (at least 0.8)")
    tall = max(by[q["ref"]].zmax for q in D["parts"] if q["ref"] in by and q["side"] == "top")
    ok(tall < G["zin"], f"{model}: tallest part is {G['zin'] - tall:.1f} mm below the lid")
    a = by["AE2"]; under = [n for n, _, b in boxes if n not in ("AE2", "LID", "BASE", "RESIN") and b.xmin < a.xmax and a.xmin < b.xmax and b.ymin < a.ymax and a.ymin < b.ymax]
    room = min(a.zmin - by[n].zmax for n in under if by[n].zmin < a.zmin)
    ok(room > 0, f"{model}: GPS antenna is {room:.1f} mm above the parts under it")
    ok(not [n for n in under if n in METAL | {q["ref"] for q in D["parts"]} and by[n].zmin >= a.zmin], f"{model}: no metal above the GPS antenna")
    for q in D["parts"]:
        if q["ref"] in by:
            b = by[q["ref"]]; got = (b.xlen, b.ylen, b.zlen)
            if any(abs(u - v) > 0.01 for u, v in zip(got, q["size"])): ok(False, f"{model}: {q['ref']} is {got}, data says {q['size']}")
    shell = cq.Compound.makeCompound([s.val() for n, s, _, _ in P if n in ("BASE", "LID")]).BoundingBox()
    want = (G["W"] + 2 * G["lug"][0], G["H"], G["Z"])
    ok(all(abs(u - v) < 0.01 for u, v in zip((shell.xlen, shell.ylen, shell.zlen), want)), f"{model}: box is {shell.xlen - 2 * G['lug'][0]:.1f} x {shell.ylen:.1f} x {shell.zlen:.1f} mm plus lugs, all part sizes equal the data")


def printable(name, s, up=1):
    """No overhang over 45 degrees, except bridges under 10 mm. up = -1: printed upside down."""
    verts, tris = s.val().tessellate(0.05, 0.2)
    z = [v.z * up for v in verts]; bed = min(z); parent = {}
    def find(a):
        while parent[a] != a: parent[a] = parent[parent[a]]; a = parent[a]
        return a
    key = lambda v: (round(v.x, 2), round(v.y, 2), round(v.z, 2)); groups = {}; bad = []
    for t in tris:
        a, b, c = (verts[i] for i in t); n = (b - a).cross(c - a)
        if n.Length < 1e-9 or n.z * up / n.Length > -math.cos(math.radians(44.5)) or max(z[i] for i in t) < bed + 0.05: continue
        ks = [key(v) for v in (a, b, c)]
        for k in ks: parent.setdefault(k, k)
        for k in ks[1:]: parent[find(ks[0])] = find(k)
        bad.append(ks)
    for ks in bad: groups.setdefault(find(ks[0]), []).extend(ks)
    spans = [min(max(k[0] for k in g) - min(k[0] for k in g), max(k[1] for k in g) - min(k[1] for k in g)) for g in groups.values()]
    worst = max(spans, default=0)
    ok(worst < 10, f"{name}: prints without support (longest bridge {worst:.1f} mm)")


def hlr(shape, origin, normal, xdir):
    """Visible edges seen from 'normal', as lists of 2D points."""
    a = HLRBRep_Algo(); a.Add(shape.wrapped)
    a.Projector(HLRAlgo_Projector(gp_Ax2(gp_Pnt(*origin), gp_Dir(*normal), gp_Dir(*xdir)))); a.Update(); a.Hide()
    h = HLRBRep_HLRToShape(a); out = []
    for c in (h.VCompound(), h.OutLineVCompound(), h.Rg1LineVCompound()):
        if c.IsNull(): continue
        BRepLib.BuildCurves3d_s(c)
        for e in cq.Shape.cast(c).Edges():
            g = GCPnts_QuasiUniformDeflection(BRepAdaptor_Curve(e.wrapped), 0.05)
            pts = [(g.Value(i + 1).X(), g.Value(i + 1).Y()) for i in range(g.NbPoints())]
            if len(pts) > 1: out.append(pts)
    return out


def drawing(model, P, G):
    names = {"BASE", "LID", "BRACKET", "BOLT1", "BOLT2", "BOLT1_HEX", "BOLT2_HEX", "NUT1", "NUT2", "GLAND"}
    shape = cq.Compound.makeCompound([s.val() for n, s, _, _ in P if n in names]); pcb = cq.Compound.makeCompound([s.val() for n, s, _, l in P if l in ("pcb", "top parts") or n == "AE2"])
    doc = ezdxf.new("R2010", setup=True); doc.units = ezdxf.units.MM; m = doc.modelspace()
    for n, c, lt in (("OUTLINE", 7, "Continuous"), ("DIM", 1, "Continuous"), ("TEXT", 3, "Continuous"), ("BOARD", 5, "Continuous")): doc.layers.add(n, color=c, linetype=lt)
    L = G["lug"][0]; W, H, Z = G["W"], G["H"], G["Z"]
    c = (PW / 2, PH / 2, G["z0"] + Z / 2)
    def view(s, normal, xd, at, layer="OUTLINE"):
        for p in hlr(s, c, normal, xd): m.add_lwpolyline([(x + at[0], y + at[1]) for x, y in p], dxfattribs={"layer": layer})
    top, front, side, board = (90, 190), (90, 95), (210, 95), (300, 190)
    view(shape, (0, 0, 1), (1, 0, 0), top); view(shape, (0, -1, 0), (1, 0, 0), front); view(shape, (1, 0, 0), (0, 1, 0), side); view(pcb, (0, 0, 1), (1, 0, 0), board, "BOARD")
    def dim(p1, p2, off, ang=0):
        base = (p1[0], p1[1] + off) if ang == 0 else (p1[0] + off, p1[1])
        m.add_linear_dim(base=base, p1=p1, p2=p2, angle=ang, dimstyle="EZDXF", override={"dimtxt": 3, "dimasz": 2.5, "dimlfac": 1, "dimdec": 1, "dimexe": 1, "dimexo": 1, "dimclrd": 1, "dimclrt": 1, "dimtad": 1, "dimscale": 1}, dxfattribs={"layer": "DIM"}).render()
    dim((top[0] - W / 2, top[1] - H / 2), (top[0] + W / 2, top[1] - H / 2), -14); dim((top[0] - W / 2 - L, top[1] - H / 2), (top[0] + W / 2 + L, top[1] - H / 2), -24)
    dim((top[0] - W / 2, top[1] - H / 2), (top[0] - W / 2, top[1] + H / 2), -18, 90)
    po = X["bolt"]["outward"]; dim((top[0] - W / 2 - L / 2 - po, top[1] + H / 2), (top[0] + W / 2 + L / 2 + po, top[1] + H / 2), 24)
    dim((front[0] - W / 2, front[1] - Z / 2), (front[0] - W / 2, front[1] + Z / 2), -20, 90)
    dim((side[0] - H / 2, side[1] - Z / 2), (side[0] + H / 2, side[1] - Z / 2), -18)
    dim((board[0] - PW / 2, board[1] - PH / 2), (board[0] + PW / 2, board[1] - PH / 2), -12); dim((board[0] - PW / 2, board[1] - PH / 2), (board[0] - PW / 2, board[1] + PH / 2), -12, 90)
    txt = lambda s, x, y, h=3.5: m.add_text(s, height=h, dxfattribs={"layer": "TEXT"}).set_placement((x, y), align=TextEntityAlignment.LEFT)
    txt("TOP (label side, faces the sky)", 50, 256); txt("FRONT", 80, 60); txt("SIDE", 200, 60); txt("BOARD WITH PARTS, FROM ABOVE", 268, 225)
    for a, b in (((10, 10), (410, 10)), ((410, 10), (410, 287)), ((410, 287), (10, 287)), ((10, 287), (10, 10)), ((250, 10), (250, 46)), ((250, 46), (410, 46)), ((250, 34), (410, 34)), ((250, 22), (410, 22))): m.add_line(a, b, dxfattribs={"layer": "OUTLINE"})
    txt(f"{model}  box, bracket and board", 254, 37.5, 5); txt("Scale 1:1 on A3   Sizes in mm   Design only, not yet built", 254, 26.5, 3)
    txt(f"Wall {G['t']} mm   Lugs {G['lug'][0]} x {G['lug'][1]} x {G['lug'][2]} mm, {D['boxes'][model]['lugs']['bolt']}   Made by cad/build.py", 254, 14.5, 3)
    f = os.path.join(OUT, f"{model}-drawing"); doc.saveas(f + ".dxf")
    import matplotlib; matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    from ezdxf.addons.drawing import Frontend, RenderContext
    from ezdxf.addons.drawing.config import BackgroundPolicy, ColorPolicy, Configuration
    from ezdxf.addons.drawing.matplotlib import MatplotlibBackend
    fig = plt.figure(figsize=(420 / 25.4, 297 / 25.4)); ax = fig.add_axes([0, 0, 1, 1])
    Frontend(RenderContext(doc), MatplotlibBackend(ax), config=Configuration(background_policy=BackgroundPolicy.WHITE, color_policy=ColorPolicy.BLACK, lineweight_scaling=0.45)).draw_layout(m)
    ax.set_xlim(0, 420); ax.set_ylim(0, 297); fig.savefig(f + ".pdf"); plt.close(fig)
    e = ezdxf.readfile(f + ".dxf"); n = len(e.modelspace()); ok(not e.audit().has_errors and n > 50, f"{model}: DXF opens again without errors ({n} objects)")


def explode_offsets(P):
    """The same rule as the web app: layers apart along z in the order of the data file."""
    order = D["layers_for_exploded_view"]; mid = order.index("pcb"); step = 24
    return {n: {"harness": (0, 0, 0), "pod": (0, 0, 0)}.get(layer, (0, 0, (mid - order.index(layer)) * step)) for n, _, _, layer in P}


def exploded(path, models):
    """Isometric picture with numbers, drawn as shaded triangles sorted from back to front."""
    out, width, legend = [], 0, []
    d = (0.55, -0.62, 0.56); ln = math.sqrt(sum(q * q for q in d)); d = tuple(q / ln for q in d)
    r = (-d[1], d[0], 0); rl = math.hypot(*r[:2]); r = (r[0] / rl, r[1] / rl, 0); u = (d[1] * r[2] - d[2] * r[1], d[2] * r[0] - d[0] * r[2], d[0] * r[1] - d[1] * r[0])
    dot = lambda a, b: sum(p * q for p, q in zip(a, b))
    for model, P in models:
        off = explode_offsets(P); T, marks, zpos = [], [], []
        for i, (n, s, col, layer) in enumerate([p for p in P if p[0] != "RESIN"], 1):
            verts, tris = cq.Compound.makeCompound(s.vals()).tessellate(0.4, 0.6); o = off[n]
            v3 = [(v.x + o[0], v.y + o[1], v.z + o[2]) for v in verts]
            rgb = [int(col[k:k + 2], 16) for k in (1, 3, 5)]
            for t in tris:
                a, b, c = (v3[k] for k in t); e1 = [b[k] - a[k] for k in range(3)]; e2 = [c[k] - a[k] for k in range(3)]
                nn = (e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0]); q = math.sqrt(dot(nn, nn))
                if q < 1e-9 or dot(nn, d) <= 0: continue
                sh = 0.55 + 0.45 * max(0, (nn[2] * 0.8 + nn[1] * -0.3 + nn[0] * 0.5) / q)
                T.append((o[2] * 1000 + dot([sum(p[k] for p in (a, b, c)) / 3 for k in range(3)], d), [(dot(p, r), -dot(p, u)) for p in (a, b, c)], "#%02x%02x%02x" % tuple(min(255, int(k * sh + 12)) for k in rgb)))
            ctr = [sum(p[k] for p in v3) / len(v3) for k in range(3)]; marks.append((i, n, dot(ctr, r), -dot(ctr, u)))
        T.sort(key=lambda q: q[0]); xs = [p[0] for t in T for p in t[1]]; ys = [p[1] for t in T for p in t[1]]
        sx, sy = width - min(xs) + 14, -min(ys) + 24
        out.append(f'<text x="{width + 14}" y="12" font-size="8" font-weight="bold">{model}, exploded</text>')
        out += [f'<path d="M{" ".join(f"{x + sx:.1f},{y + sy:.1f}" for x, y in t[1])}Z" fill="{t[2]}" stroke="{t[2]}" stroke-width=".15"/>' for t in T]
        right = sorted(marks, key=lambda q: q[3]); ex = sx + max(xs) + 8; top = 24; stepy = max(6.4, (max(ys) - min(ys)) / len(right))
        for k, (i, n, x, y) in enumerate(right):
            ty = top + k * stepy
            out.append(f'<path d="M{x + sx:.1f},{y + sy:.1f}L{ex - 2:.1f},{ty:.1f}" stroke="#94a3b8" stroke-width=".3" fill="none"/><circle cx="{x + sx:.1f}" cy="{y + sy:.1f}" r=".8" fill="#0f172a"/><circle cx="{ex + 2:.1f}" cy="{ty:.1f}" r="3" fill="#0f172a"/>'
                       f'<text x="{ex + 2:.1f}" y="{ty + 1.3:.1f}" font-size="3.6" text-anchor="middle" fill="#fff">{i}</text><text x="{ex + 6.5:.1f}" y="{ty + 1.4:.1f}" font-size="4">{LABEL(n)}</text>')
        width = ex + 92; legend.append(max(max(ys) - min(ys) + 34, top + len(right) * stepy))
    hgt = max(legend)
    open(path, "w").write(f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {width:.0f} {hgt:.0f}" font-family="Helvetica,Arial,sans-serif"><rect width="100%" height="100%" fill="#fff"/>{"".join(out)}</svg>')


NAMES = {"BASE": "Box base", "LID": "Lid, label side", "PCB": "Circuit board", "BRACKET": "Steel bracket", "GLAND": "Cable gland", "POD_CABLE": "Pod cable", "WIRE_SEAL_LOOP": "Seal loop wire", "POD_SHELL": "Pod shell", "POD_BACK": "Pod back", "POD_WINDOW": "Triangle light window", "POD_HEALTH": "Health light",
         "POD_BOARD": "Pod LED board", "POD_LEDS": "7 LEDs", "POD_BUZZER": "95 dB buzzer", "CLAMP_TOP": "Handlebar clamp, top", "CLAMP_BOTTOM": "Handlebar clamp, bottom", "CLAMP_SLEEVE": "Rubber sleeve for 22 mm bars", "MIRROR_WASHER": "Mirror-stem washer", "STRAP_PLATE": "Strap plate"}
def LABEL(n):
    if n in NAMES: return NAMES[n]
    if n.startswith("WIRE_"): return n[5:].replace("_", "/").capitalize() + " wire"
    if n.startswith("BOLT"): return ("Hex head that snaps off, bolt " if n.endswith("HEX") else "Break-off bolt ") + n[4]
    if n.startswith("NUT"): return "Nut " + n[3]
    return next((p["name"] for p in D["parts"] if p["ref"] == n), n)


def export(model, P, G):
    a = cq.Assembly(name=model)
    for n, s, col, _ in P: a.add(s, name=n, color=cq.Color(*[(int(col[k:k + 2], 16) / 255) ** 2.2 for k in (1, 3, 5)], 1))
    f = os.path.join(OUT, model + ".step"); a.save(f, exportType="STEP"); a.save(os.path.join(OUT, model + ".glb"), tolerance=0.08, angularTolerance=0.3)
    back = importers.importStep(f); n1 = sum(len(s.solids().vals()) for _, s, _, _ in P); n2 = len(back.solids().vals())
    b1, b2 = true_size([v for _, s, _, _ in P for v in s.vals()]), true_size(back.vals())
    ok(n1 == n2 and all(abs(u - v) < 0.05 for u, v in zip(b1, b2)), f"{model}: STEP opens again with {n2} of {n1} solids, {b2[0]:.2f} x {b2[1]:.2f} x {b2[2]:.2f} mm outside, same as made")
    by = {n: s for n, s, _, _ in P}; pre = "" if model == "SANKET-4" else "sanket2-"
    stl = lambda s, n: (exporters.export(s, os.path.join(OUT, n + ".stl"), tolerance=0.05, angularTolerance=0.2), closed(n + ".stl"))
    printable(f"{model} base", by["BASE"]); printable(f"{model} lid (printed upside down)", by["LID"], -1); printable(f"{model} pod shell (printed face down)", by["POD_SHELL"], -1)
    stl(by["BASE"], pre + "base"); stl(by["LID"].rotate((0, 0, 0), (1, 0, 0), 180), pre + "lid"); stl(by["POD_SHELL"].rotate((0, 0, 0), (1, 0, 0), 180), pre + "pod")
    if model == "SANKET-2": stl(by["CLAMP_TOP"].rotate((0, 0, 0), (1, 0, 0), 90), "clamp"); stl(by["CLAMP_BOTTOM"].rotate((0, 0, 0), (1, 0, 0), 90), "clamp-bottom")
    else:
        before = by["BOLT1"].union(by["BOLT1_HEX"]); cq.Assembly().add(before, name="bolt_before").save(os.path.join(OUT, "bolt-before.step"), exportType="STEP"); cq.Assembly().add(by["BOLT1"], name="bolt_after").save(os.path.join(OUT, "bolt-after.step"), exportType="STEP")
    info = []
    for n, s, col, layer in P:
        q = bb(s); info.append(dict(name=n, label=LABEL(n), layer=layer, color=col, size=[round(v, 2) for v in (q.xlen, q.ylen, q.zlen)], center=[round(v, 2) for v in (q.center.x, q.center.y, q.center.z)]))
    json.dump(info, open(os.path.join(OUT, model + "-parts.json"), "w"), indent=1)


def closed(name):
    """Every edge of an STL must belong to exactly two triangles, compared bit for bit: FreeCAD and slicers do the same"""
    b = open(os.path.join(OUT, name), "rb").read(); n = struct.unpack_from("<I", b, 80)[0]; use = {}
    for i in range(n):
        p = [b[96 + 50 * i + 12 * k:108 + 50 * i + 12 * k] for k in range(3)]
        for j in range(3): e = (min(p[j], p[j - 1]), max(p[j], p[j - 1])); use[e] = use.get(e, 0) + 1
    ok(n > 0 and all(v == 2 for v in use.values()), f"{name}: closed shape, {sum(v != 2 for v in use.values())} open edges in {n} triangles")


def stl(shape, name):
    """Exports and then welds corner points that lie within 0.0001 mm: neighbouring faces of the kernel do not always give the same last digit"""
    f = os.path.join(OUT, name); exporters.export(shape, f); b = open(f, "rb").read(); n = struct.unpack_from("<I", b, 80)[0]; tri = []
    for i in range(n):
        v = struct.unpack_from("<12f", b, 84 + 50 * i); p = [tuple(round(x, 4) + 0.0 for x in v[k:k + 3]) for k in (3, 6, 9)]
        if len(set(p)) == 3: tri.append(struct.pack("<12fH", *v[:3], *p[0], *p[1], *p[2], 0))
    open(f, "wb").write(b[:80] + struct.pack("<I", len(tri)) + b"".join(tri)); closed(name)


def prototype():
    q = X["prototype"]; W, H, Z = q["outer"]; t = q["wall"]; base = box(0, 0, 0, W, H, Z - t, q["corner_radius"]).cut(box(t, t, t, W - 2 * t, H - 2 * t, Z, 1)); mods = []; cl, rt = q["clearance"], q["rib_t"]
    inner = box(t, t, 0, W - 2 * t, H - 2 * t, Z)
    for m in q["modules"]:
        (x, y), (w, h, z) = m["at"], m["size"]; x += t; y += t
        rib = box(x - cl - rt, y - cl - rt, t, w + 2 * (cl + rt), h + 2 * (cl + rt), q["rib_h"]).cut(box(x - cl, y - cl, t, w + 2 * cl, h + 2 * cl, 9))
        rib = rib.cut(box(x + w * 0.3, y - 9, t, w * 0.4, h + 18, 9)); base = base.union(rib.intersect(inner)); mods.append((m["name"], box(x, y, t, w, h, z)))
    for m in q["modules"]:
        (x, y), (w, h, z) = m["at"], m["size"]; base = base.cut(box(x + t - cl, y + t - cl, t, w + 2 * cl, h + 2 * cl, 9))
    base = base.cut(cyly(W - 20, H - t - 1, Z / 2, 10, t + 2)); lid = box(0, 0, Z - t, W, H, t, q["corner_radius"]).union(box(t + 0.2, t + 0.2, Z - t - 2, W - 2 * t - 0.4, H - 2 * t - 0.4, 2, 0.8).cut(box(t + 1.7, t + 1.7, Z - t - 2, W - 2 * t - 3.4, H - 2 * t - 3.4, 2)))
    an = q["antenna"]; (x, y), (w, h, z) = an["at"], an["size"]; mods.append((an["name"], box(x + t, y + t, Z - t - z, w, h, z)))
    P = [("BASE", base, "", ""), ("LID", lid, "", "")] + [(n, s, "", "") for n, s in mods]; clash = []
    for i, (n, s, *_ ) in enumerate(P):
        for m, r, *_ in P[i + 1:]:
            v = sum(k.Volume() for k in s.intersect(r).solids().vals())
            if v > 0.01: clash.append((n, m, round(v, 2)))
    ok(not clash, f"prototype box: {len(mods)} shop modules fit without touching {clash[:4]}")
    a = cq.Assembly(name="PROTOTYPE")
    for n, s, *_ in P: a.add(s, name=n.replace(" ", "_").replace(",", ""))
    a.save(os.path.join(OUT, "PROTOTYPE.step"), exportType="STEP"); printable("prototype base", base); printable("prototype lid (printed upside down)", lid, -1)
    stl(base, "prototype-base.stl"); stl(lid.rotate((0, 0, 0), (1, 0, 0), 180), "prototype-lid.stl")


if __name__ == "__main__":
    want = sys.argv[1:] or ["SANKET-4", "SANKET-2", "prototype"]; os.makedirs(OUT, exist_ok=True)
    if "exploded" in want: exploded(os.path.join(OUT, "exploded.svg"), [(m, build(m)[0]) for m in ("SANKET-4", "SANKET-2")])
    for m in want:
        if m in D["boxes"]: P, G = build(m); check(m, P, G); export(m, P, G); drawing(m, P, G)
    if "prototype" in want: prototype()
    print("\nCAD RESULT:", "ALL OK" if not problems else f"{len(problems)} PROBLEMS"); sys.exit(bool(problems))
