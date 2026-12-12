# Folding command deck · R4 hinge lab

[**Open the interactive comparison**](https://yury-g.github.io/OpenToy-Coursework/hinge-lab/) · [Common design brief](BRIEF.md) · [R3 stand](../revisions/r3-stand/README.md) · [R2 folding case](../revisions/r2-folding/README.md)

[![Both folding decks with the same seven-inch artwork, three knobs and a gamepad](images/comparison.png)](https://yury-g.github.io/OpenToy-Coursework/hinge-lab/)

**[Inspect Saddle with eight connected leads](https://yury-g.github.io/OpenToy-Coursework/hinge-lab/ports.html)** · [Port dimensions, test method and fit limits](CABLES.md). The modeled plugs clear the shell, but the rear spine crowds both USB-C grips and UART2. Check real cables before committing to this holder.

**Start with Saddle plate 1 if you have a usable SH1 R3.** This prints the full control base and both working-size joints in one job. The old screen holder drops into the two wide cups. Bicone is the alternative if you want to swap control boards without screws. The snap arms are the main fit risk.

Both designs use **two separate short hinge modules**. Each module prints with two captive moving bodies and mounts to the shell afterwards. Neither needs an inserted axle. Each complete console has four printed pieces including its two hinges. The preview colors distinguish parts. The supplied jobs use one material.

In the viewer, drag either deck or unlink its camera. Try **Hinge** and drag the slider, then **As printed** for an actual upright joint STL on a 5 mm grid. **Remove all** and **Install all** animate the modeled installation paths. Toggle one board for a closer look. The folding comparison omits fasteners, cables and elastic deformation. The separate cable viewer checks the open position. The joystick switch shows reserved space. The fold stops give a travel pose and a laptop pose. Intermediate angles are inspection views.

## One brief, two builds

OpenAI Codex developed [Saddle](codex/parts.scad). Antigravity ran Gemini 4 Hydrogen High (`gemini-4-hydrogen-high`) independently for [Bicone](hydrogen/README.md). Both began with the [same design brief](BRIEF.md) and [same repository revision](https://github.com/yury-g/OpenToy-Coursework/tree/b657b11fb4fb30fb59e47773859905d64a4c0f82). The second run also received file, coordinate and scope instructions so both exports would work in one viewer. Codex integrated, checked and sliced both, including a refined motion path for Bicone's gamepad. These are two individual prototypes, not a model benchmark.

| Production geometry | A · Saddle | B · Bicone |
|---|---|---|
| Tray | 238 × 172 mm, front rests and hollow arched towers | 246 × 182 mm, flex tabs and rear hinge seats |
| Holder | Existing SH1 R3 slides out of two rotating saddles | New top-loading frame bolted to moving leaves |
| Joint in slicer | Vertical axis, 98° between leaves, 22 mm tall | Vertical axis, 55° between leaves, 24 mm tall |
| Nominal radial / axial allowance | 0.45 / 0.60 mm | 0.35 / 0.50 mm |
| Tightest estimated same-layer wall gap | 0.435 mm at Z 19.4 | 0.331 mm at Z 14.4 |
| Cover glass | 0.50 mm per side, 0.20 mm front gap | 0.50 mm per side, 0.20 mm front gap |
| Board mounting | Integrated supports and screw pilots | Snap-in controls with optional screw pilots |
| Full PLA / slicer time | **192.87 g · 6h 48m 36s** | **202.32 g · 6h 55m 59s** |
| Physical status | Unprinted R4, retention and stability untested | Unprinted R4, tab release and fatigue untested |

![Both assemblies in the travel pose](images/closed.png)

## Snapmaker U1 downloads

Generic PLA, 0.4 mm nozzle, 0.20 mm first and subsequent layers, 3 walls, 15% infill, textured PEI, supports and brim off. Each row has the geometry for re-slicing and the checked U1 toolpath. Use **one design**. Preserve orientation and part spacing. Do not split hinge shells, auto-orient them or grow supports into the bearings. Confirm printer, profile, PLA and plate before running any file.

| Plate | Geometry | Saved U1 slice | PLA | Time | Actual layers |
|---|---|---|---:|---:|---|
| A1 · complete base and both hinges | [3MF](codex/print/codex-plate-1.3mf) | [U1](codex/print/codex-plate-1.gcode.3mf) | 133.84 g | 4h 27m 58s | [View](codex/codex-plate-1.png) |
| A2 · skip if reusing SH1 | [3MF](codex/print/codex-plate-2.3mf) | [U1](codex/print/codex-plate-2.gcode.3mf) | 59.03 g | 2h 20m 38s | [View](codex/codex-plate-2.png) |
| B1 · complete base | [3MF](hydrogen/print/hydrogen-plate-1.3mf) | [U1](hydrogen/print/hydrogen-plate-1.gcode.3mf) | 117.20 g | 3h 32m 03s | [View](hydrogen/hydrogen-plate-1.png) |
| B2 · lid and both hinges | [3MF](hydrogen/print/hydrogen-plate-2.3mf) | [U1](hydrogen/print/hydrogen-plate-2.gcode.3mf) | 85.12 g | 3h 23m 56s | [View](hydrogen/hydrogen-plate-2.png) |

The layer sheets show first, middle and final layers. Orange marks overhang and bridge paths. The two hinge close-ups below use different colors for the outer paths of the two bodies at the first, tightest and middle Z heights.

| Saddle | Bicone |
|---|---|
| [![Saddle joint wall paths](codex/hinge-walls.png)](codex/walls.json) | [![Bicone joint wall paths](hydrogen/hinge-walls.png)](hydrogen/walls.json) |

## Assembly and first fit

1. Cool completely. Look for strings across the gaps and curled corners. Try each unloaded hinge separately with finger pressure. Stop if it binds, cracks or whitens. Keep electronics out until both dry assemblies fold freely.
2. **Saddle** — face the outer fences away from each other. Set the hinges open and lower each into its rear tower. One M3 × 8 mm screw per tower goes down through the flange. The 22 mm foot has 0.35 mm per side in the tower. Lower the SH1 foot evenly into the two 25.30 mm mouths. Its 24.4 mm depth leaves 0.45 mm per face. The outer fences give 0.60 mm per side. Slide the unpowered display into the holder from above or install it before seating the holder. Use the [SH1 mounting sequence](../revisions/r3-stand/README.md) and four M3 × 8 mm screws into factory standoffs. Lower the three knobs and pad onto the pilots. Try two opposite holes per board first. The four-hole pattern accepts up to twelve M3 × 6 mm screws across the knobs and four M2.5 × 6 mm screws for the gamepad. Side guides leave 0.40 mm per side. The gamepad has an open center cable exit.
3. **Bicone** — use the [Bicone sequence](hydrogen/README.md) with four M3 × 8 mm screws at the base, four at the lid and four for the screen. Seat knob PCBs from above. For the gamepad, tuck its front edge under the lips at about 14° and lower its rear past the tabs. For removal, hold the tabs clear, raise the rear, slide 0.9 mm back and lift. Do not force a board past a rigid catch.
4. Check actual screw head, thread engagement and depth before tightening. Stop at any glass pressure or board bow. Check the 110° stop and cable sweep first with a dummy load. Check real knob caps and closed clearance with a paper witness before folding with electronics. Recheck after ten gentle cycles. Record any sticking, lid movement, board looseness, tab whitening and solder-joint contact.
5. Neither design has a travel latch. Remove the lift-out SH1 or secure the shell externally before carrying it. Tip resistance during touch, cable flex and strain relief, PLA wear, creep, screw retention and actual joystick height all need bench tests. The base openings leave electronics exposed. This is a mechanical study. Verify supply, wiring and address isolation separately before powering multiple knobs.

## What was checked

- [Shared sweep](verify.py) uses placed meshes and a 0.001 mm³ volume threshold. Each design cleared 56 sampled fold angles at 2° spacing from 0 to 110°. Both produced interference at 113° as a stop control. [Service checks](service.py) found translation blockers in ±X, ±Y and ±Z for both joint designs. Saddle also passed 51 vertical hinge positions per side, a 7 mm driver shaft check and 46 lift positions for the loaded SH1. These are discrete checks, not a continuous proof.
- For each design, five groups × 96 installation positions include extra samples near the seat. The non-solid #5743 mesh uses individual component bounding boxes in collision checks. Both designs clear at rest. Saddle has no detected rigid insertion conflicts. Bicone has expected contact at each knob's two retaining teeth in 12 samples and at the rear gamepad tabs in 29. The tabs must yield. The assumed deflection and cantilever calculations do not establish actual insertion force or durability. See [A results](codex/checks.json), [B results](hydrogen/checks.json) and [Hydrogen author checks](hydrogen/verification/verification.json).
- [Common slice pipeline](slice.py) checks neutral and sliced geometry, plate bounds, the resolved printer profile, G-code digest and support/brim paths. Saved file hashes and results are in [A slices](codex/slices.json) and [B slices](hydrogen/slices.json).
- [Layer analysis](layers.py) assigns outer and overhang segments to the closest body contour at layer mid-height. It takes the shortest distance between the two sets of centerlines and subtracts nominal line width (0.50 mm on layer one, then 0.42 mm). All 460 joint layers were sampled. Values describe the in-plane toolpaths. They exclude extrusion variation, layer-to-layer sag, sloped face normal distance and cooling shrinkage. The sensitivity control subtracts a hypothetical total allowance loss once.

## Reproduce

Use a checkout with OpenSCAD (Manifold backend), the [R3 Snapmaker Orca profiles and environment](../revisions/r3-stand/README.md) and uv. From this directory, the following commands regenerate the artifacts. Binary hashes may change with tool versions and archive timestamps.

```sh
deck_python() {
  uv run --with numpy --with scipy --with trimesh --with manifold3d --with pillow --with shapely --with rtree --with networkx python "$@"
}
deck_python codex/build.py
deck_python hydrogen/source/build_and_verify.py
deck_python verify.py
deck_python service.py
deck_python ports.py
deck_python slice.py
deck_python layers.py
```

From the repo root run `python3 tools/build_interactive_viewers.py --output /tmp/opentoy-lab-site` with an empty destination, then `python3 -m http.server 8080 --bind 127.0.0.1 --directory /tmp/opentoy-lab-site`. Visit `http://127.0.0.1:8080/hinge-lab/`. With Playwright Chromium installed or CHROME set to your Chrome executable, run `uv run --with playwright python projects/3d-printed-designs/retro-command-deck/hinge-lab/browser_smoke.py http://127.0.0.1:8080/hinge-lab/`.

**Sources.** [Waveshare V1.2 hardware](../../../../hardware/waveshare-7/README.md), [controls and reference geometry](../README.md), [Adafruit #5743 CAD license](../../../../hardware/qwiic-oled/licenses/Adafruit-CAD-MIT.txt), [Delsarte artwork](../../../waveshare-7/delsarte-loop/README.md), [Three.js](../viewer/vendor/THREE-LICENSE.txt), [R2 bearing lineage](../revisions/r2-folding/README.md). Manufacturer geometry and simplified envelopes are visual references. The eye is a preview of the existing device artwork.
