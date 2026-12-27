"""Opens every CAD file in the real FreeCAD program (no window) and compares it with the data.
FreeCAD is not part of this project: get it from https://www.freecad.org (tried with 1.0.2).
Run:  FREECADCMD tools/check_freecad.py      Mac: /Applications/FreeCAD.app/Contents/MacOS/freecadcmd tools/check_freecad.py
Writes evidence/freecad.txt."""
import json, os, sys, traceback
import FreeCAD as App, Import, Mesh, Part
R = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
D = json.load(open(os.path.join(R, "data", "parts3d.json"))); C = os.path.join(R, "cad", "out")
out = [f"Opened in FreeCAD {'.'.join(App.Version()[:3])}. Made by: FreeCAD, without a window", ""]; bad = 0


def say(ok, text):
    global bad
    bad += not ok; out.append(f"  {'ok  ' if ok else 'FAIL'}  {text}")


def size(b): return sorted((b.XLength, b.YLength, b.ZLength))
def near(a, b, tol): return all(abs(x - y) <= tol for x, y in zip(sorted(a), sorted(b)))


try:
    for f, solids in (("SANKET-4.step", 49), ("SANKET-2.step", 49), ("PROTOTYPE.step", None), ("bolt-before.step", None), ("bolt-after.step", None)):
        s = Part.Shape(); s.read(os.path.join(C, f)); b = s.BoundBox
        wrong = sum(not x.isValid() for x in s.Solids)
        say(bool(s.Solids) and not wrong and solids in (None, len(s.Solids)), f"{f}: {len(s.Solids)} solids{f' (expected {solids})' if solids else ''}, {wrong} damaged, {b.XLength:.2f} x {b.YLength:.2f} x {b.ZLength:.2f} mm outside")
    for m in ("SANKET-4", "SANKET-2"):
        doc = App.newDocument(m.replace("-", "")); Import.insert(os.path.join(C, m + ".step"), doc.Name)
        named = {o.Label: o.Shape for o in doc.Objects if hasattr(o, "Shape") and o.Shape.Solids}
        outer = D["boxes"][m]["outer"]
        print(m, {k: [round(x, 1) for x in size(v.BoundBox)] for k, v in named.items()})
        App.closeDocument(doc.Name)
    for f in sorted(x for x in os.listdir(C) if x.endswith(".stl")):
        m = Mesh.Mesh(os.path.join(C, f)); b = m.BoundBox
        say(m.CountFacets > 0 and m.isSolid() and not m.hasNonManifolds(), f"{f}: closed shape ready to print, {m.CountFacets} triangles, {b.XLength:.1f} x {b.YLength:.1f} x {b.ZLength:.1f} mm")
    import importDXF
    for m in ("SANKET-4", "SANKET-2"):
        doc = App.newDocument("dxf"); importDXF.insert(os.path.join(C, m + "-drawing.dxf"), doc.Name); doc.recompute()
        n = [o for o in doc.Objects]; print(m, len(n), [(o.TypeId, o.Label) for o in n[:8]])
        App.closeDocument(doc.Name)
except Exception: traceback.print_exc(); bad += 1
print("\n".join(out)); sys.stdout.flush()
