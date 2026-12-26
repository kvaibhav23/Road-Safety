# 3. Mechanical design and CAD files

This is the "AutoCAD-type file". The correct names are **3D CAD assembly** (all parts in place), **exploded view** (parts pulled apart) and **2D drawing** (flat drawing with sizes).

## Write one parametric script

`cad/build.py`, CadQuery or build123d, reading `data/parts3d.json`. No sizes typed in the script.

Build two assemblies, `SANKET-4` and `SANKET-2`, each with these named parts:

1. Base and lid (outer size, wall and corner radius from the data)
2. Circuit board with holes, and every part as a simple solid in its own colour and at its own place
3. GPS patch antenna under the lid, facing up
4. Bracket with two M5 break-off bolts: a bolt with a thin neck below the hex head, so the head snaps off when tight. Show both states: before and after
5. Seal loop wire through one bolt hole
6. Wire exit with cable gland and the coloured wires, about 80 mm long
7. Light pod: triangle window, health light, cable. Buzzer holes on POD-B
8. SANKET-2 only: handlebar clamp for 22 to 32 mm bars, mirror-stem washer, strap plate

## Files to export

| File | Opens in | Use |
|---|---|---|
| `SANKET-4.step`, `SANKET-2.step` | Fusion 360, FreeCAD, SolidWorks, AutoCAD | Full 3D assembly |
| `*-drawing.dxf`, `*-drawing.pdf` | AutoCAD, any viewer | Three views with sizes in mm, title block, scale |
| `base.stl`, `lid.stl`, `pod.stl`, `clamp.stl` | 3D printer | Printing |
| `SANKET-4.glb`, `SANKET-2.glb` | Web app | One named node per part, same names as `ref` in the data |
| `exploded.svg` | README, SOP | Exploded view with numbered parts |

DWG is a closed format. Give DXF; AutoCAD opens it directly.

## Checks (script must fail if any is false)

- No two solids overlap by more than 0.01 mm3
- Board sits inside the box with at least 0.8 mm gap on every side
- Tallest part is below the lid; antenna does not touch the parts under it
- No metal part sits above the GPS antenna
- Base and lid print without support: no overhang over 45 degrees except bridges under 10 mm
- STEP, re-imported, has the same number of solids and the same outer size

## Also model the prototype box

A simple 130 x 90 x 40 mm box with slots for the shop modules, so the team can 3D print it now. Module sizes to use, in mm: ESP32-C3 SuperMini 23 x 18 x 5; NEO-6M 36 x 26 x 6 plus antenna 25 x 25 x 8; RFM95W 16 x 16 x 3; XL7015 board 46 x 22 x 14; PAM8403 21 x 18 x 4; relay board 50 x 26 x 19 (three of them). Measure the real modules before printing.
