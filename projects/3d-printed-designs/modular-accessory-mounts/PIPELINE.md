# ModMount development and print pipeline

[Project home](README.md) · [R2 release](revisions/v0.2/README.md) · [OpenToy pipeline index](../../../docs/PIPELINE.md) · [Visual development history](../DEVELOPMENT.md)

Choose the stage you need. Downloading the print files does not require running CAD, Python, or the website build. No stage below sends a job to a printer or accesses electronics.

| Start here | Inputs and action | Reviewable output / boundary |
| --- | --- | --- |
| **Print the first fit study** | Download [first-print-coupons-v02.3mf](revisions/v0.2/print/first-print-coupons-v02.3mf?raw=true), select your own printer and PLA profile, inspect the slice | Geometry-only plate for U1 or A1 mini. Print and physical fit are **Not tested**. |
| **Edit the design** | [Parametric OpenSCAD](revisions/v0.2/cad/modmount_v02.scad), [parameter record](revisions/v0.2/cad/parameters_v02.json), [interface spec](SPEC.md) | SCAD is the geometry source. The JSON is a matching parameter record, not an automatic SCAD input. Keep the Python label metadata consistent when changing lettering. |
| **Generate and check geometry** | Run `build_and_verify_v02.py` below | [12 STLs and helper poses](revisions/v0.2/print/), [mesh/mating/keepout report](revisions/v0.2/verification/geometry-verification.json), [part codes and hashes](revisions/v0.2/part-ids.json). Includes original-file preservation, protected mating/flex surfaces, cross-revision checks, and the 16 mm Retro removal route. These are CAD checks. |
| **Slice and inspect IDs** | Run `slice_verify_v02.py` | [Three neutral plates](revisions/v0.2/print/), [both printer profiles and metrics](revisions/v0.2/verification/slicer-verification.json), [per-character paths](revisions/v0.2/verification/text-legibility-and-toolpaths.json), [U1 preview](revisions/v0.2/verification/glyph-toolpaths-snapmaker_u1.png), [A1 mini preview](revisions/v0.2/verification/glyph-toolpaths-bambu_a1_mini.png). No print launch. |
| **Render the design** | Run `render_previews_v02.py` | [Four annotated assembly/removal views](revisions/v0.2/README.md#visual-overview-v02--r2-meshes). Renders use the exported meshes; they are not photographs. |
| **Run the bench guide** | Open the [Three.js fit dashboard](https://yury-g.github.io/OpenToy-Coursework/modmount/) or inspect [viewer source](viewer/) | Select matching codes/variants, inspect contact and release surfaces, follow one test at a time. Modeled poses do not establish retention force or physical success. |
| **Build/publish the viewer** | Run tests and `tools/build_interactive_viewers.py`; submit a reviewed PR | The existing [Pages workflow](../../../.github/workflows/publish-viewers.yml) publishes `/modmount/` after merge to `main`. A PR build alone is not a live deployment or browser acceptance. |
| **Record physical evidence** | Follow [ACCEPTANCE](ACCEPTANCE.md); use a unique print-batch/copy label, printer profile, material/lot, result and notes | Save locally and export specimen JSON. All results begin **Not tested**; a pass applies only to that specimen/setup/part hash. No account or upload. |

## Reproduce R2

Run from the repository root. The scripts currently discover installed macOS applications at the paths listed in their source; adjust those paths deliberately on other systems. `--offline` uses cached Python packages. For a first setup, install the listed tools and remove `--offline` to let `uv` obtain these packages. This does not download/install the CAD or slicer applications.

```sh
# macOS command-line toolchain selection, where required
export DEVELOPER_DIR=/Library/Developer/CommandLineTools

# Geometry and interference checks
uv run --offline --with trimesh==5.2.2 --with scipy==1.18.1 \
  --with manifold3d==3.5.5 --with numpy==2.5.5 \
  python3 projects/3d-printed-designs/modular-accessory-mounts/revisions/v0.2/source/build_and_verify_v02.py

# U1 and A1 mini slices, plates, and actual glyph toolpath previews
uv run --offline --with trimesh==5.2.2 --with scipy==1.18.1 \
  --with numpy==2.5.5 --with pillow==13.0.0 \
  python3 projects/3d-printed-designs/modular-accessory-mounts/revisions/v0.2/source/slice_verify_v02.py

# Refresh provenance after every regenerated print asset
python3 projects/3d-printed-designs/modular-accessory-mounts/revisions/v0.2/source/sync_viewer_provenance.py

# Source-derived renders
uv run --offline --with pillow==13.0.0 \
  python3 projects/3d-printed-designs/modular-accessory-mounts/revisions/v0.2/source/render_previews_v02.py

# Dashboard logic, source hashes, baseline preservation, and export checks
python3 -B -m unittest discover -s tests -p 'modmount_dashboard_test.py'
python3 -B tools/check_hardware_inventory.py
python3 tools/build_interactive_viewers.py --output /tmp/opentoy-modmount-pages
```

Use a fresh/empty output directory for the Pages exporter. The test runner uses working Node.js or macOS JavaScriptCore for offline module tests. Hands-on browser checks remain a separate gate from these tests.

Versions used for this release: Python **3.13.9**, OpenSCAD **2026.03.16**, FreeCAD **1.1.1**, Blender **5.1.1**, Snapmaker Orca **01.10.01.50**, Bambu Studio **02.08.02.61**, Three.js **0.185.1**. Python package versions are pinned in the commands above; slicer profile inheritance hashes and overrides are in the slicer report. Both slices use a **0.4 mm nozzle, 0.20 mm layers, four walls, 20% infill, no supports and no brim**. A geometry-only 3MF does not install those settings in your slicer.

## Revision and acceptance rules

Preserve the archived [v0.1 sources](cad/) and [print files](print/). R2 is a new **part revision**, while compatible attachment geometry remains `opentoy-modmount-v0.1`. For a new published part change, increment its revision and regenerate meshes, labels, manifests, slices and evidence together. Change the interface version if compatibility changes. Unpublished review corrections do not create a second public R2 release.

The R2 DUPLO base code is recessed on its **underside**; the entire mating deck is protected by the geometry check. The viewer shows **pinch-assisted insertion**, then release at the seated datum; it does not simulate contact force or PLA elasticity. Stroke reports distinguish nominal bars from conservative diagonal-stroke bounds, with actual slice paths available for inspection.

Before electronics, inspect IDs and first layers, compare T1/T2/T3 seating, check key rejection, pinch/release, and test inversion using an **insulated dummy mass over a soft surface**. Extended cycling, 24-hour dwell, case attachment, sensor axes/vents and motor coupling remain separate physical tests. The loose Retro Mini insert has no qualified attachment to the existing 07 floor. BMP390 electronic identification still does not identify its breakout geometry.
