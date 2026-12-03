# From manufacturer hardware to CAD, screen mockups, and browser viewers

[← OpenToy](../README.md) · [Manufacturer hardware gallery](../hardware/README.md) · [Cables & I2C pinouts](../hardware/CABLES.md) · [Interactive viewers](INTERACTIVE-VIEWERS.md) · [3D printed designs](../projects/3d-printed-designs/README.md)

OpenToy turns unmodified manufacturer CAD, schematics, and C++ firmware renderers into derived meshes, screen mockups, static renders, and offline-capable Three.js browser viewers using headless CLI tools (`FreeCAD`, `OpenSCAD`, `Blender`, `Python 3`, `clang++`). All commands below assume the repository root as the working directory and use portable relative paths.

## Quickstart (commands from repo root)

```sh
# 1. Verify hardware manifests, timestamped sources.json, and relative links offline
python3 tools/check_hardware_inventory.py

# 2. Run the headless STEP -> STL -> Blender PNG/GLB + OpenSCAD demo into a temp folder
DEMO_DIR=$(mktemp -d)
python3 tools/step_inspect.py --input hardware/qwiic-oled/source/5743-mini-gamepad-qt.step --out-dir "$DEMO_DIR"
blender --background --python tools/blender_mesh_export.py -- \
  --input "$DEMO_DIR/5743-mini-gamepad-qt.stl" --unit mm \
  --png "$DEMO_DIR/5743-gamepad.png" --glb "$DEMO_DIR/5743-gamepad.glb"
openscad -o "$DEMO_DIR/plant-joint.stl" -D 'part="joint"' mechanical/plant-v02/plant-v02.scad
```

![OpenToy hardware-to-mockup workflow diagram](images/hardware-to-mockup-workflow.svg)

| Real repo outputs | | |
| --- | --- | --- |
| [<img src="../projects/3d-printed-designs/orange-face/images/02-Electronics-Held-in-Faceplate.png" width="270" alt="Orange Face FreeCAD assembly rendered in Blender">](../projects/3d-printed-designs/orange-face/README.md) | [<img src="../projects/3d-printed-designs/ditherCam/images/ditherCam-hero.png" width="270" alt="ditherCam OpenSCAD enclosure and firmware UI rendered in Blender">](../projects/3d-printed-designs/ditherCam/README.md) | [<img src="../projects/3d-printed-designs/cyd-trifold/preview.png" width="270" alt="CYD tri-fold A6 Three.js browser viewer">](../projects/3d-printed-designs/cyd-trifold/README.md) |
| **FreeCAD + Blender:** Orange Face (`design.py` -> `render.py`) | **OpenSCAD + C++ UI + Blender:** ditherCam (`Camera.scad` + `render_dithercam.py`) | **OpenSCAD + Three.js:** CYD tri-fold A6 (`One-piece A trifold.scad` -> HTML viewer) |

---

## 1. Provenance levels & timestamp schema

| Level | What it is | Examples in this repository | Rules |
| --- | --- | --- | --- |
| **1. Original** | Unmodified vendor CAD, schematic, PCB, or datasheet | [`hardware/feather/source/5691-reverse-tft-feather.step`](../hardware/feather/source/5691-reverse-tft-feather.step), [`hardware/tab5/originals/Tab5.stl`](../hardware/tab5/originals/Tab5.stl), [`hardware/xiao/source/base-v1.3/`](../hardware/xiao/source/base-v1.3) | Keep byte-for-byte intact; record exact URL, living landing page, commit/revision, SHA-256, and license in `sources.json`. Never overwrite originals with conversions. |
| **2. Derived mesh / geometry** | Tessellated STL/GLB, OpenSCAD enclosure STL, 3MF plate, or extracted bounds JSON | [`projects/3d-printed-designs/orange-face/print/Orange-Face-One-Piece.stl`](../projects/3d-printed-designs/orange-face/print/Orange-Face-One-Piece.stl), [`projects/3d-printed-designs/ditherCam/cad/body.stl`](../projects/3d-printed-designs/ditherCam/cad/body.stl) | Record source file, assumed units (`mm`), and tessellation/export flags. Standard STL carries no unit header; check bounds against the STEP or dimension drawing. |
| **3. Preview / mockup** | Blender PNG/GIF, OpenSCAD `--camera` PNG, C++ framebuffer PNG/GIF, or Three.js scene | [`hardware/tab5/previews/Tab5-front.png`](../hardware/tab5/previews/Tab5-front.png), [`docs/images/v2-face-tour.gif`](images/v2-face-tour.gif), [`projects/waveshare-1.69/previews/water-fullscreen.png`](../projects/waveshare-1.69/previews/water-fullscreen.png) | Presentation colors, lighting, and synthetic telemetry (`BAT 100%`, `BAT --`, scripted poses) are illustrative. Label simulations clearly. |
| **4. Physical validation** | Measurements and tests on real boards, prints, and displays | [`projects/ditherCam/docs/VERIFICATION.md`](../projects/ditherCam/docs/VERIFICATION.md), [`projects/xiao-qwiic-oled/RESULT.md`](../projects/xiao-qwiic-oled/RESULT.md) | Host geometry checks (`check_geometry.py`, watertight/interference checks) and browser renders never substitute for printed fit, button feel, or live electrical/display tests. |

### Timestamp fields in `hardware/<device>/sources.json` & `hardware/inventory.json`

Every device directory stores [`sources.json`](../hardware/feather/sources.json) alongside its README so future contributors can tell *when* OpenToy captured an asset vs *when* upstream changed it:

- **`retrieved_at`** — recorded capture time in ISO8601 UTC (`YYYY-MM-DDTHH:MM:SSZ`). Read `retrieved_at_precision`: this import records batch download file times, not a separately logged HTTP completion time for each file. `body_sha256_verified_at` records the later live download whose hash matched the archived bytes. Pre-existing legacy artifacts from base commit `fcdaca4` whose exact fetch hour/second was not logged carry `"retrieved_at": null` plus `"retrieved_date_legacy"` (never fabricated).
- **`checked_at`** — time of the last live HTTP check. Read `http_status` and `http_error` alongside it: an attempted check is not necessarily a successful one. For example, Printables blocked the automated XIAO source check with HTTP 403; the existing local file remains available.
- **`source_published_at` / `source_commit`** — upstream git commit SHA or manufacturer document date when present (`null` when omitted by vendor).
- **`http_last_modified` / `http_etag`** — server HTTP response metadata if returned on `HEAD` check (useful change signal, not a manufacturer publication guarantee).
- **`inventory_generated_at`** (in `hardware/inventory.json` and `checksums.json`) — local SHA-256 index timestamp updated by `python3 tools/check_hardware_inventory.py --refresh`. `--refresh` **never** restamps `retrieved_at`, `checked_at`, or `sources.json`.

Verify online vs cached upstream before updating a mirrored asset: compare the remote file SHA-256/revision against `sources.json` first, and keep older hardware revisions side-by-side (`V1` beside `V2`) whenever pins or enclosure dimensions differ.

---

## 2. Headless CAD and rendering pipelines in this repo

Ensure tools are on `PATH` (or invoke the standard binary location inside OS bundles on macOS such as `/Applications/Blender.app/Contents/MacOS/blender`, `/Applications/OpenSCAD.app/Contents/MacOS/OpenSCAD`, or `/Applications/FreeCAD.app/Contents/Resources/bin/freecadcmd`).

### A. Headless FreeCAD: STEP solid -> dimensions, derived STL, and assembly

Manufacturer board models arrive primarily as STEP assemblies (`.step` / `.stp`). FreeCAD runs headlessly via `freecadcmd` (`1.1.1` tested in this environment; [FreeCAD startup & CLI docs](https://github.com/FreeCAD/FreeCAD-documentation/blob/main/wiki/Start_up_and_Configuration.md)) using its `FreeCAD`, `Part`, `Import`, and `MeshPart` Python modules.

Checked-in scripts:
- [`tools/step_inspect.py`](../tools/step_inspect.py) — opens any `.step`/`.stp` file in headless FreeCAD, computes bounding extents (`mm` as parsed by FreeCAD's OCCT STEP reader), records the source SHA-256, and exports a tessellated `.stl` + `-dimensions.json` into a separate output directory (never overwriting the original STEP).
- [`projects/3d-printed-designs/orange-face/source/design.py`](../projects/3d-printed-designs/orange-face/source/design.py) + [`hookup.py`](../projects/3d-printed-designs/orange-face/source/hookup.py) — imports `Reference-Boards.FCStd` and `Feather-Switches.FCStd` (derived from Adafruit `#5691` STEP), transforms parts into faceplate coordinates (`mm`, exterior face at `Z = 0`), cuts/fuses the one-piece print solid, runs probe-cylinder and intersection checks, writes `Orange-Face-One-Piece.FCStd` / `.step` / `.stl`, and tessellates parts via `s.tessellate(.06)` into `assembly.json`.
- [`projects/orange-face/tools/build_hookup_cad.py`](../projects/orange-face/tools/build_hookup_cad.py) — constructs millimeter-scale board and cable geometry in FreeCAD.

> [!NOTE]
> As observed on **FreeCAD `1.1.1`**, `freecadcmd` executes passed `.py` files without setting `__name__ == "__main__"` and rejects unrecognized `--flags`. Either invoke a script via `freecadcmd -c "import runpy; runpy.run_path('...', run_name='__main__')"` or call [`tools/step_inspect.py`](../tools/step_inspect.py) through `python3`, which validates CLI arguments first and spawns `freecadcmd` cleanly.

### B. OpenSCAD: parametric enclosure -> STL and diagnostic PNGs

OpenSCAD (`openscad`, `2026.03.16` verified; [OpenSCAD CLI documentation](https://en.wikibooks.org/wiki/OpenSCAD_User_Manual/Using_OpenSCAD_in_a_command_line_environment)) compiles `.scad` CSG scripts into binary/ASCII STLs and camera PNGs without a GUI.

Checked-in scripts and models:
- [`companions/nearby-buddy/main/enclosure/tools/build.py`](../companions/nearby-buddy/main/enclosure/tools/build.py) — exports print parts (`--export-format binstl -D 'part="shell"'`) and eight diagnostic inspection PNGs (`--imgsize=1400,1050 --viewall --autocenter --camera=95,-80,95,30,8,15 --colorscheme=Tomorrow`) from [`cad/nearby-buddy.scad`](../companions/nearby-buddy/main/enclosure/cad/nearby-buddy.scad).
- [`mechanical/plant-v02/plant-v02.scad`](../mechanical/plant-v02/plant-v02.scad) — exports print subparts via `-D 'part="joint"'` (`--backend=CGAL` supported for manifold checks).
- [`projects/3d-printed-designs/ditherCam/cad/Camera.scad`](../projects/3d-printed-designs/ditherCam/cad/Camera.scad) + [`cad/parameters.json`](../projects/3d-printed-designs/ditherCam/cad/parameters.json) — parametric captive flip enclosure (`body.stl`, `pod.stl`, `hw_*.stl`), checked across `543` flip poses and `101` insertion steps by [`source/check_geometry.py`](../projects/3d-printed-designs/ditherCam/source/check_geometry.py) and [`source/check_insertion.py`](../projects/3d-printed-designs/ditherCam/source/check_insertion.py).
- [`projects/3d-printed-designs/cyd-trifold/CYD Trifold A6/One-piece A trifold.scad`](../projects/3d-printed-designs/cyd-trifold/CYD%20Trifold%20A6/One-piece%20A%20trifold.scad) + [`metadata.json`](../projects/3d-printed-designs/cyd-trifold/CYD%20Trifold%20A6/metadata.json) — parametric folding frame (`part="assembly"`, `"left"`, `"middle"`, `"right"`).

### C. Blender: mesh import units, materials, camera -> PNG, `.blend`, and GLB

Blender (`5.1.1` / `4.5 LTS`; [Blender CLI documentation](https://docs.blender.org/manual/en/latest/advanced/command_line/arguments.html)) uses **meters** internally (`1 BU = 1 m`), whereas OpenToy's FreeCAD STEP exports and OpenSCAD STLs are authored in **millimeters**. Because STL carries no embedded unit header, OpenToy follows a consistent **workflow convention (`MM = 0.001`)**: importing mm-authored STLs with `bpy.ops.wm.stl_import(..., global_scale=0.001)` (or multiplying vertices by `0.001`) while setting `scene.unit_settings.system = "METRIC"` and `length_unit = "MILLIMETERS"` for viewport readout. Always verify imported extents against the source drawing.

Checked-in scripts:
- [`tools/blender_mesh_export.py`](../tools/blender_mesh_export.py) — imports an STL with explicit `--unit` (`mm` -> `0.001`, `cm` -> `0.01`, `m` -> `1.0`), assigns a neutral `Principled BSDF` material, frames an `ORTHO` camera from the bounding box, renders a PNG, and/or exports binary glTF (`GLB`).
- [`projects/3d-printed-designs/orange-face/source/render.py`](../projects/3d-printed-designs/orange-face/source/render.py) — reads FreeCAD `assembly.json` (`vertices * MM`), builds sRGB-to-linear materials, packs bundled fonts, writes `.blend`, and renders PNGs.
- [`projects/3d-printed-designs/ditherCam/blender/render_dithercam.py`](../projects/3d-printed-designs/ditherCam/blender/render_dithercam.py) — imports `../cad/*.stl` in `mm * 0.001`, maps firmware-rendered PNGs onto RLCD (`400 × 300`) and OLED (`128 × 64`) faces with `tex.interpolation = "Closest"`, and renders flip keyframes assembled by `assemble_media.py`.
- [`companions/nearby-buddy/main/enclosure/tools/render_studio.py`](../companions/nearby-buddy/main/enclosure/tools/render_studio.py) — maps `240 × 135` firmware PNGs (`screen-blue.png` / `screen-green.png`) onto display-plane coordinates (`x = 12.336..37.246, y = 4.092..18.952 mm` at `z = 28.249 mm`).

### D. Native screen mockups: pixels, rotation, overlays, and physical mm

<details>
<summary>Expand checked-in C++ firmware-to-PNG mockup scripts and display coordinate tables</summary>

| Target | Firmware -> Host Bridge | Native Pixel Rect | Physical Active Area / Notes |
| --- | --- | --- | --- |
| **Face v2 (OLED)** | [`tools/animation_dump.cpp`](../tools/animation_dump.cpp) + [`tools/render_animation.py`](../tools/render_animation.py) | `128 × 64` (1-bit page-packed) | Decodes saved GIF back to 1-bit buffer and verifies FNV-1a hashes against [`doodle_frames.json`](../projects/xiao-class/tests/doodle_frames.json). |
| **ditherCam (RLCD + OLED)** | [`projects/ditherCam/tools/render_ui.cpp`](../projects/ditherCam/tools/render_ui.cpp) + [`generate_ui_previews.py`](../projects/ditherCam/tools/generate_ui_previews.py) | `400 × 300` + `128 × 64` | Mapped in CAD/Blender onto `84.8 × 63.6 mm` active RLCD and `21.74 × 10.86 mm` active OLED ([`parameters.json`](../projects/3d-printed-designs/ditherCam/cad/parameters.json)). |
| **Nearby Buddy (Feather)** | [`companions/nearby-buddy/main/enclosure/tools/prepare_studio.py`](../companions/nearby-buddy/main/enclosure/tools/prepare_studio.py) | `240 × 135` RGB565 | Mapped onto `24.91 × 14.86 mm` vendor display plane (`STUDIO.md`); pixels are not assumed physically square. |
| **Waveshare 1.47B** | [`projects/waveshare-1.47b/tools/preview_frames.cpp`](../projects/waveshare-1.47b/tools/preview_frames.cpp) + [`render_previews.py`](../projects/waveshare-1.47b/tools/render_previews.py) | `320 × 172` (`rotation(1)` over `172 × 320` ST7789) | Pure stdlib RGB565 -> PNG; writes outside repo when `--out-dir` is external. |
| **Waveshare 1.69** | [`projects/waveshare-1.69/tools/water_frames.cpp`](../projects/waveshare-1.69/tools/water_frames.cpp) + [`render_water.py`](../projects/waveshare-1.69/tools/render_water.py) | `240 × 280` RGB565 | Follows [APP-STATUS-BAR.md](APP-STATUS-BAR.md) v1.1: full native canvas drawn first, 2-row shadowed overlay drawn last, fixed physics/touch geometry in screen pixels. |
| **Tab5** | [`projects/tab5/tools/render_tab5_preview.py`](../projects/tab5/tools/render_tab5_preview.py) | `1280 × 720` (`Tab5Ui.h`) | Compiles embedded C++ harness against `Tab5Ui.h`, writes `docs/images/tab5-modes-preview.png`. |

**Physical mm vs pixel coordinates:** Firmware drawing and touch hit-testing use **logical display pixels** (`x ∈ [0, W)`, `y ∈ [0, H)` after panel rotation, e.g. `BoardAxes.h`), while CAD enclosures and screen texture quads use **physical millimeters** from the vendor STEP/DXF/dimension sheet. Never infer PCB dimensions from pixel counts, and never assume display pixels are square when placing UV planes in CAD.

</details>

---

## 3. Browser viewers, dashboards, and the static-hosting boundary

In OpenToy, **the browser is strictly a viewer and simulation surface**. All CAD booleans, tessellation, collision checks, C++ UI framebuffers, and Blender renders happen offline via Python/C++/FreeCAD/OpenSCAD/Blender.

**What static GitHub Pages can and cannot do:**
- **Can do:** serve self-contained HTML/JS/CSS (`Three.js 0.185.1` + `STLLoader` + `OrbitControls` or Canvas/DOM simulations) to orbit, explode, toggle parts, and inspect assemblies. Static sites over HTTPS can only open local serial connections in Chromium browsers if they explicitly implement **WebSerial / WebUSB** and the user grants per-device port access — OpenToy’s exported viewers do **not** implement WebSerial/WebUSB flashing.
- **Cannot do:** execute native `FreeCAD`, `OpenSCAD`, `Blender`, or `clang++`, write outputs back into Git, or access host filesystems automatically.

**Offline vs CDN packaging & local serving:**
- Reviewed OpenToy viewers embed the bundled Three.js runtime and base64 STL/PNG assets directly inside self-contained HTML ([`ditherCam/source/package_review.py`](../projects/3d-printed-designs/ditherCam/source/package_review.py), [`ditherCam/assembly/source/build.py`](../projects/3d-printed-designs/ditherCam/assembly/source/build.py), [`make_viewer.py`](../companions/nearby-buddy/main/enclosure/tools/make_viewer.py)) so they run offline with **zero runtime CDN calls**.
- [`tools/build_interactive_viewers.py`](../tools/build_interactive_viewers.py) collects reviewed interactive viewers into a standalone directory, rewrites relative links, checks for broken local references, writes `source.json` pinned to `git rev-parse HEAD`, and adds a redirect `index.html` back to the GitHub README (no separate homepage).

Worked viewer examples:
- **ditherCam:** [Flip viewer](https://yury-g.github.io/OpenToy-Coursework/dithercam/) ([local](../projects/3d-printed-designs/ditherCam/index.html)) · [Assembly guide](https://yury-g.github.io/OpenToy-Coursework/dithercam/assembly/) ([local](../projects/3d-printed-designs/ditherCam/assembly/index.html))
- **CYD tri-fold:** [A6 folding viewer](https://yury-g.github.io/OpenToy-Coursework/cyd-trifold/) · [Hinges](https://yury-g.github.io/OpenToy-Coursework/cyd-trifold/hinges.html) · [Notebooks](https://yury-g.github.io/OpenToy-Coursework/cyd-trifold/notebooks.html) ([guide](../projects/3d-printed-designs/cyd-trifold/README.md))
- **Animatronic Eyes 2:** [Doodle face controls](https://yury-g.github.io/OpenToy-Coursework/face-v2/) ([`docs/simulations/face-v2-fragment.html`](simulations/face-v2-fragment.html))
- **Nearby Buddy:** [Enclosure viewer](https://yury-g.github.io/OpenToy-Coursework/nearby-buddy/) ([`make_viewer.py`](../companions/nearby-buddy/main/enclosure/tools/make_viewer.py))

---

## 4. Complete runnable verification workflow (from repo root)

All temporary exports use non-destructive `mktemp -d` directories outside Git, bind localhost strictly to `127.0.0.1`, and run targeted helper/gallery/viewer checks without `python -O`:

```sh
# 1. Step -> STL + bounds -> Blender PNG/GLB -> OpenSCAD part STL (shown in Quickstart above)
# 2. Build interactive viewers in a fresh temp directory and serve strictly on loopback
VIEWERS_DIR=$(mktemp -d)
python3 tools/build_interactive_viewers.py --output "$VIEWERS_DIR"
python3 -m http.server 8768 --bind 127.0.0.1 --directory "$VIEWERS_DIR"
```

Open `http://127.0.0.1:8768/dithercam/assembly/` or `http://127.0.0.1:8768/cyd-trifold/`, then run the targeted repository checks:

```sh
python3 tools/check_hardware_inventory.py
python3 -m unittest discover -s tests -p '*test.py'
python3 tools/render_home_gallery.py --check
```

*Historical manual/external steps:* Early `CYD Trifold A..A6` `.html` prototypes were exported alongside standalone HTML templates rather than from a single unified Python generator script; `CYD Trifold A6` preserves its `.scad`, `.stl`, `.3mf`, `metadata.json`, and `Inspect trifold.html` under [`projects/3d-printed-designs/cyd-trifold/CYD Trifold A6/`](../projects/3d-printed-designs/cyd-trifold/CYD%20Trifold%20A6).

---

## 5. Adding a new device & maintenance checklist

1. Create `hardware/<device>/` with unmodified vendor files (`source/` or `originals/`), exact upstream license text (`licenses/`), and `sources.json` recording `retrieved_at` (UTC `YYYY-MM-DDTHH:MM:SSZ`), `checked_at`, `source_published_at` / `source_commit`, `original_url`, `landing_page`, `sha256`, `bytes`, and `license` (keep large/unlicensed files `linked_only` with reason).
2. Document the 5-category resource matrix, internal vs external **I2C buses & 7-bit addresses** (Observed vs Datasheet), and **connector/cable families, pitches, and pin orders** (link [`hardware/CABLES.md`](../hardware/CABLES.md)) in `hardware/<device>/README.md` + `hardware/README.md`.
3. Run `python3 tools/check_hardware_inventory.py --refresh` (which updates local `inventory.json` SHA-256 digests without altering upstream `sources.json` timestamps), then verify `python3 tools/check_hardware_inventory.py` and `python3 -m unittest discover -s tests -p '*test.py'` pass.

---

## 6. Practical tree & agent handoff template

<details>
<summary>Expand repository hardware/CAD directory tree and copy-paste YAML handoff template</summary>

```text
hardware/
  README.md                 # Family gallery & revision index
  CABLES.md                 # Connector families, pitches, Qwiic/Grove/battery pin orders
  inventory.json            # Machine-readable SHA-256 + role + inventory_generated_at index
  <device>/
    README.md               # Coverage matrix, I2C map, connectors, datasheet links
    sources.json            # Per-resource retrieved_at / checked_at / HTTP headers / hashes
    licenses/               # Exact upstream license files
    source/ or originals/   # Unmodified vendor STEP / STL / DXF / EAGLE / KiCad / PDF
    previews/               # Derived CAD renders and schematic PNG thumbnails
tools/
  check_hardware_inventory.py  # Offline checksum, sources.json, and link verifier
  step_inspect.py              # Headless FreeCAD STEP -> mm bounds JSON + STL
  blender_mesh_export.py       # Headless Blender STL (unit-scaled) -> PNG + GLB
  build_interactive_viewers.py # Exports GitHub Pages viewer bundle + source.json
```

```yaml
device_and_revision: "<exact board SKU + PCB/enclosure revision, e.g. ESP32-S3-RLCD-4.2 V2>"
source_provenance:
  url_or_path: "<pinned vendor URL or hardware/<device>/source/...>"
  landing_page: "<official Resources/Downloads URL>"
  upstream_commit: "<git commit SHA or release date>"
  retrieved_at: "<ISO8601 UTC YYYY-MM-DDTHH:MM:SSZ or null if legacy>"
  checked_at: "<ISO8601 UTC YYYY-MM-DDTHH:MM:SSZ>"
  sha256: "<64-hex digest>"
  license: "<exact license, e.g. MIT / Apache-2.0 / CC-BY-SA-4.0 / linked-only>"
units_and_axes:
  cad_units: "mm"
  blender_import_scale: 0.001
  orientation_note: "<e.g. front glass +Z, USB -X, or PCB rotation>"
screen_rect:
  pixels: "<W x H, rotation, e.g. 320x172 rotation(1)>"
  physical_mm: "<active area W x H mm + origin from vendor drawing/STEP>"
entry_command: "<single command runnable from repo root>"
outputs:
  - "<derived STL / PNG / GLB / viewer path outside originals/>"
verification:
  host_checks: "<commands run + exact scope (bounds, watertight, pixel hash, viewer links)>"
  physical_checks: "<observed on real hardware, or 'untested — pending physical fit/bench'>"
known_unknowns:
  - "<unverified revision, missing STEP, unverified pull-ups, unqualified battery ADC>"
device_owner: "<single named operator per physical board; do not flash concurrently>"
```

</details>
