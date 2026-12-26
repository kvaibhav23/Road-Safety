"""Makes drawings/: schematic, one harness per kit K1 to K6, and the "how it connects" page. Then checks them.
Everything comes from data/netlist.csv and data/vehicles.yaml. Wire lengths other than the 150 mm fuse rule and the
5 m truck loom are our proposal, and the drawings say so."""
import collections, concurrent.futures as cf, csv, html, os, pathlib, re, subprocess, sys
import yaml

R = pathlib.Path(__file__).resolve().parent.parent
D = R / "drawings"; W = R / "build/harness"; D.mkdir(exist_ok=True); W.mkdir(parents=True, exist_ok=True)
rows = list(csv.DictReader((R / "data/netlist.csv").open()))
veh = yaml.safe_load((R / "data/vehicles.yaml").read_text())
NET = {f: next(c for c in rows[0] if c.lower() == f) for f in ("net", "from", "to")}
env = dict(os.environ, PATH=f"{R / '.toolchains/bin'}{os.pathsep}{os.environ['PATH']}")
shim = R / ".toolchains/bin"; shim.mkdir(parents=True, exist_ok=True)
(shim / "dot").write_text(f'#!/bin/sh\nexec node "{R / "tools/dot.mjs"}" "$@"\n'); (shim / "dot").chmod(0o755)
(shim / "dot.bat").write_text(f'@node "{R / "tools/dot.mjs"}" %*\n')

# harness wire -> (WireViz colour, netlist pin, where it goes)
WIRES = {"RED": ("RD", "Battery +, after the fuse"), "BLACK": ("BK", "Vehicle body earth"), "YELLOW": ("YE", "Left indicator wire"), "GREEN": ("GN", "Right indicator wire"), "BLUE": ("BU", "Hazard button signal"),
         "SPEAKER_P": ("WH", "Speaker +"), "SPEAKER_N": ("WHBK", "Speaker -"), "STEREO_P": ("GY", "Stereo +"), "STEREO_N": ("GYBK", "Stereo -"), "SEAL_LOOP": ("BN", "Bracket bolt hole")}
LENGTH = {"K1": 1.5, "K2": 5, "K3": 1.5, "K4": 1.2, "K5": 1.2, "K6": 1.5}
POD = {"K1": 1.5, "K2": 2, "K3": 1.2, "K4": 1.2, "K5": 1.0, "K6": 1.2}


def harness(kit):
    k = veh["kits"][kit]; closed = kit in ("K1", "K2"); model = "SANKET-4" if closed else "SANKET-2"
    power = ["RED", "BLACK", "YELLOW", "GREEN"]
    sound = ["SPEAKER_P", "SPEAKER_N", "STEREO_P", "STEREO_N"] if closed else []
    signal = (["BLUE"] if kit == "K1" else [])
    pod = ["SEAL", "5V", "GND", "DIN"] + ([] if closed else ["BUZZER"])
    mm = k["wire_mm2"]; blk = lambda title, labels, **x: dict(type=title, pinlabels=labels, **x)
    who = ", ".join(v["name"].split(",")[0].split(" (")[0] for v in veh["vehicles"] if v["kit"] == kit)
    y = {"metadata": {"title": f"SANKET harness {kit}: {k['name']}"}, "options": {"fontname": "Helvetica", "bgcolor": "white"}, "connectors": {
        "BOX": blk(f"{model} box", power + signal + sound + ["SEAL_LOOP"], subtype="wires leave through the gland, no plug", notes="Name on each wire end = pin HARNESS.* in data/netlist.csv", hide_disconnected_pins=True),
        "BOX_POD": blk(f"{model} box", pod, subtype="pod cable"), "POD": blk("Light pod " + ("POD-L" if closed else "POD-B, with buzzer"), pod),
        "FUSE": blk(f"Fuse {k['fuse_a']} A", ["OUT", "IN"], subtype="blade holder, within 150 mm of the battery tap"), "BATTERY": blk(f"Battery + {k['voltage']} V", ["PLUS"], subtype="ring or tap" if kit != "K6" else "12 V converter output, never the main battery"),
        "BODY": blk("Vehicle body", ["EARTH"], subtype="M6 ring on bare metal"), "LEFT": blk("Left indicator wire", ["LEFT"], subtype="solder and glued sleeve"), "RIGHT": blk("Right indicator wire", ["RIGHT"], subtype="solder and glued sleeve"),
        "BOLT": blk("Bracket bolt hole", ["LOOP"], subtype="passes through, ends on the bracket")},
        "cables": {"W1": dict(wirecount=4 + len(signal), gauge=f"{mm} mm2", length=LENGTH[kit], colors=[WIRES[w][0] for w in power + signal], wirelabels=power + signal, notes=("5 m loom from data/vehicles.yaml" if kit == "K2" else "Proposed length, measure on the vehicle")),
                   "W2": dict(wirecount=1, gauge=f"{mm} mm2", length=0.15, colors=["RD"], notes="150 mm at most"), "W3": dict(wirecount=1, gauge="0.22 mm2", length=0.3, colors=["BN"], wirelabels=["SEAL_LOOP"], notes="Glue it. Cutting it is recorded"),
                   "W4": dict(wirecount=len(pod), gauge="0.22 mm2", length=POD[kit], colors=["BN", "RD", "BK", "WH", "VT"][:len(pod)], wirelabels=pod, category="bundle", notes="Pod cable. Proposed length")},
        "connections": [[{"BOX": ["RED"]}, {"W1": [1]}, {"FUSE": ["OUT"]}], [{"FUSE": ["IN"]}, {"W2": [1]}, {"BATTERY": ["PLUS"]}], [{"BOX": ["BLACK"]}, {"W1": [2]}, {"BODY": ["EARTH"]}], [{"BOX": ["YELLOW"]}, {"W1": [3]}, {"LEFT": ["LEFT"]}], [{"BOX": ["GREEN"]}, {"W1": [4]}, {"RIGHT": ["RIGHT"]}],
                        [{"BOX": ["SEAL_LOOP"]}, {"W3": [1]}, {"BOLT": ["LOOP"]}], [{"BOX_POD": pod}, {"W4": list(range(1, len(pod) + 1))}, {"POD": pod}]]}
    if signal: y["connectors"]["HAZARD"] = blk("Hazard button signal", ["BUTTON"], subtype="only cars with computer-controlled lamps"); y["connections"].append([{"BOX": ["BLUE"]}, {"W1": [5]}, {"HAZARD": ["BUTTON"]}]); y["cables"]["W1"]["notes"] += ". Cars using BLUE: yellow and green only listen"
    if sound:
        y["connectors"]["SPEAKER"] = blk("Driver-side front speaker", ["SPEAKER_P", "SPEAKER_N"]); y["connectors"]["STEREO"] = blk("Stereo", ["STEREO_P", "STEREO_N"], subtype=k["extra"].split(", 5 m")[0])
        y["cables"]["W5"] = dict(wirecount=4, gauge="0.5 mm2", length=LENGTH[kit] if kit == "K2" else 1, colors=[WIRES[w][0] for w in sound], wirelabels=sound, notes="Never join speaker - or stereo - to earth. Proposed size")
        y["connections"] += [[{"BOX": sound[:2]}, {"W5": [1, 2]}, {"SPEAKER": sound[:2]}], [{"BOX": sound[2:]}, {"W5": [3, 4]}, {"STEREO": sound[2:]}]]
    f = W / f"harness-{kit}.yml"; f.write_text(f"# Made by tools/gen_drawings.py. For: {who}\n" + yaml.safe_dump(y, sort_keys=False, allow_unicode=True))
    r = subprocess.run([sys.executable, "-m", "wireviz.wv_cli", "-f", "s", "-o", str(D), str(f)], env=env, capture_output=True, text=True)
    if r.returncode or not (D / f"harness-{kit}.svg").exists(): raise SystemExit(f"{kit}: {r.stdout[-600:]}{r.stderr[-1200:]}")
    (D / f"harness-{kit}.yml").write_text(f.read_text())
    return kit


def connects():
    """One page for people who are not engineers"""
    t = lambda x, y, s, size=17, w="normal", c="#17231e", a="start": f'<text x="{x}" y="{y}" font-size="{size}" font-weight="{w}" fill="{c}" text-anchor="{a}">{html.escape(s)}</text>'
    o = ['<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1120 720" width="1120" height="720" font-family="Helvetica"><rect width="1120" height="720" fill="#fff"/>', t(40, 48, "How SANKET connects to a vehicle", 28, "bold"), t(40, 78, "The same few connections, whatever the vehicle.")]
    o.append('<rect x="440" y="250" width="240" height="170" rx="10" fill="#00593a"/>' + t(560, 318, "SANKET box", 26, "bold", "#fff", "middle") + t(560, 348, "hidden, label side up", 17, "normal", "#fff", "middle") + t(560, 374, "bolted to metal", 17, "normal", "#fff", "middle"))
    def item(x, y, w, title, lines, colours, path, tag):
        s = f'<path d="{path}" fill="none" stroke="#9aa8a2" stroke-width="{9 + 6 * (len(colours) - 1)}"/>'
        for i, c in enumerate(colours): s += f'<g transform="translate({(i - (len(colours) - 1) / 2) * tag[0]},{(i - (len(colours) - 1) / 2) * tag[1]})"><path d="{path}" fill="none" stroke="{c}" stroke-width="5"/></g>'
        s += f'<rect x="{x}" y="{y}" width="{w}" height="{42 + 23 * len(lines)}" rx="6" fill="#fff" stroke="#17231e" stroke-width="2"/>' + t(x + 14, y + 27, title, 18, "bold")
        return s + "".join(t(x + 14, y + 50 + 23 * i, l, 16) for i, l in enumerate(lines))
    o.append(item(40, 130, 300, "1. Power", ["Red: battery +, through a fuse", "Black: bare metal of the body"], ["#d62828", "#222222"], "M340 175H500V250", (0, 7)).replace('translate(-0.0,-3.5)', 'translate(3.5,-3.5)'))
    o.append(item(40, 290, 300, "2. Indicator lamps", ["Yellow: left. Green: right", "Newer cars: blue to the hazard", "button instead"], ["#e0a800", "#2a9d4a"], "M340 335H440", (0, 8)))
    o.append(item(780, 130, 300, "3. Sound", ["Car, truck, bus: white and grey pairs,", "to the speaker and the stereo", "Open vehicles: buzzer in the pod"], ["#c9cfcc", "#7c8683"], "M780 185H620V250", (0, 7)))
    o.append(item(780, 290, 300, "4. Light pod", ["Triangle: amber, then red", "Health light: green is good", "The only part the driver sees"], ["#23282b"], "M780 335H680", (0, 0)))
    o.append(item(400, 500, 320, "5. Seal", ["Thin brown wire through the bolt hole.", "Cutting it is recorded in the box"], ["#8a5a2b"], "M560 420V500", (0, 0)))
    o.append(t(40, 640, "Work with the battery minus terminal removed. Fuse first. Never touch orange cables in an electric vehicle.", 18, "bold", "#a30f22") + t(40, 672, "The radio and GPS antennas are inside the box. Nothing else is needed: no phone, no internet, no button.", 17) + t(40, 700, "Made from data/vehicles.yaml. Design drawing, not a photo of a fitted unit.", 15, "normal", "#5a6a64") + "</svg>")
    (D / "how-it-connects.svg").write_text("".join(o))


def pdf(name):
    from reportlab.graphics import renderPDF
    from reportlab.lib.pagesizes import A3, A4, landscape
    from reportlab.pdfgen import canvas
    from svglib.svglib import svg2rlg
    g = svg2rlg(str(D / f"{name}.svg")); page = landscape(A3 if name != "how-it-connects" else A4); m = 28
    top = 34 if name.startswith('harness') else 0; s = min((page[0] - 2 * m) / g.width, (page[1] - 2 * m - top) / g.height); g.scale(s, s)
    c = canvas.Canvas(str(D / f"{name}.pdf"), pagesize=page, invariant=1); c.setTitle(f"SANKET {name}"); renderPDF.draw(g, c, (page[0] - g.width * s) / 2, (page[1] - top - g.height * s) / 2)
    if top: k = name[-2:]; c.setFont('Helvetica-Bold', 18); c.drawString(m, page[1] - m - 14, f"SANKET harness {k}: {veh['kits'][k]['name']}")
    c.save()


def check():
    bad = []; nets = collections.defaultdict(set); want = collections.Counter()
    for r in rows: nets[r[NET["net"]]] |= {r[NET["from"]], r[NET["to"]]}; want[(r[NET["net"]], r[NET["from"]], r[NET["to"]])] += 1
    pins = collections.Counter(p for n in nets.values() for p in n)
    bad += [f"net {n} has only one end" for n, p in nets.items() if len(p) < 2]
    svg = (D / "schematic.svg").read_text(); got = collections.Counter(re.findall(r'data-net="([^"]*)" data-from="([^"]*)" data-to="([^"]*)"', svg))
    bad += [f"schematic shows {k}, not in the netlist" for k in got - want] + [f"schematic misses {k}" for k in want - got]
    harness_pins = {p.split(".")[1] for p in pins if p.startswith("HARNESS.")}; pod_pins = {p.split(".")[1] for p in pins if p.startswith("POD.")} ; used = set()
    for kit in veh["kits"]:
        y = yaml.safe_load((D / f"harness-{kit}.yml").read_text())
        for conn in y["connections"]:
            ends = [(k, v) for part in conn for k, v in part.items()]
            if len(ends) != 3 or len({len(v) for _, v in ends}) != 1: bad.append(f"{kit}: loose end in {conn}")
            for block, known in (("BOX", harness_pins), ("BOX_POD", pod_pins), ("POD", pod_pins)):
                for k, v in ends:
                    if k == block:
                        bad += [f"{kit}: {block}.{p} is not in the netlist" for p in v if p not in known]
                        if block == "BOX": used |= set(v)
        text = html.unescape((D / f"harness-{kit}.svg").read_text())
        bad += [f"{kit}: {w} is missing in the picture" for c in y["connections"] for part in c for k, v in part.items() if k == "BOX" for w in v if w not in text]
    bad += [f"harness wire {p} is in the netlist but in no kit" for p in harness_pins - used]
    lines = [f"{len(rows)} connections in {len(nets)} nets, {len(pins)} pins. No net with only one end: {'no' if any('only one end' in b for b in bad) else 'ok'}", f"schematic.svg: {sum(got.values())} connections drawn, {sum((got & want).values())} match the netlist", f"harness K1 to K6: every box wire is in the netlist, no loose ends, {len(used)} of {len(harness_pins)} harness wires used",
             *bad, "RESULT " + ("FAIL" if bad else "ALL OK")]
    print("\n".join(lines)); (R / "evidence/drawing-checks.txt").write_text("\n".join(lines) + "\n"); return not bad


if __name__ == "__main__":
    if "--check" not in sys.argv:
        with cf.ThreadPoolExecutor(4) as ex:
            jobs = [ex.submit(harness, k) for k in veh["kits"]] + [ex.submit(subprocess.run, ["node", str(R / "tools/schematic.mjs"), str(D / "schematic.svg")], check=True)]
            for j in jobs: j.result()
        connects()
        for f in sorted(D.glob("*.svg")): pdf(f.stem)
    sys.exit(0 if check() else 1)
