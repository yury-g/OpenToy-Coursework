# OpenToy Visual Techniques Library

[← OpenToy](../../README.md) · [Standalone Vibes App](../../projects/vibes/README.md) · [Interactive Browser Viewer](https://yury-g.github.io/OpenToy-Coursework/vibes/) · [Class Outline](CLASS.md) · [Maintainer Guide](MAINTAINER.md) · [Porting Roadmap](PORTING-ROADMAP.md)

The Visual Techniques Library connects **The Vibes Are People** (human history, technique taxonomy, provenance, and teaching studies at <https://thevibesarepeople.com/>) to **OpenToy** (portable C++14/17 engines, WebAssembly browser previews, and reproducible device builds).

## Contents

| File | Purpose |
| --- | --- |
| [`catalog.json`](catalog.json) | Versioned catalog (`opentoy.visual-techniques/v1`): 12 scenes (8 *OLED Dither Browser* scenes + Moiré, Wave Interference, Lissajous, Lenticular view model) and 9 native 1-px dither/halftone kernels with typed parameter bounds, separated provenance roles, primary source IDs/URLs, exercises, and honest device status. |
| [`devices.json`](devices.json) | Source-backed family capability matrix across 10 OpenToy devices (`Waveshare RLCD 4.2`, `Reverse TFT Feather #5691`, `Nesso N1`, `Waveshare 1.47B`, `Waveshare 1.69`, `Waveshare 1.85C`, `XIAO SH1106`, `M5Stack Tab5`, `UNO Q + TFT`, `CrowPanel P4`). |
| [`schema.json`](schema.json) | JSON schema for catalog records, typed bounds, provenance separation, and device states. |
| [`tools/validate_catalog.py`](tools/validate_catalog.py) | Verifies unique IDs, valid Vibes deep links, parameter ranges, source SHA-256 inventory, zero private host paths, no unverified `physically_observed` claims, and deterministic C++ metadata sync. |
| [`tools/generate_metadata.py`](tools/generate_metadata.py) | Deterministically generates [`projects/vibes/engine/VibesCatalogGenerated.h`](../../projects/vibes/engine/VibesCatalogGenerated.h) from `catalog.json`. |
| [`CLASS.md`](CLASS.md) | Six-session studio/workshop progression grounded in real source/code reuse and observable outcomes. |
| [`MAINTAINER.md`](MAINTAINER.md) | Maintainer workflow, licensing boundaries, reproducible tests/builds, and promotion stages. |
| [`PORTING-ROADMAP.md`](PORTING-ROADMAP.md) | Incremental RLCD handoff, Reverse TFT Feather `#5691` port specification, and remaining family ports. |

## Verification

```sh
python3 library/visual-techniques/tools/generate_metadata.py --check
python3 library/visual-techniques/tools/validate_catalog.py
```
