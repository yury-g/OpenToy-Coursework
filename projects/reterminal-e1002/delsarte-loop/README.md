# Seeed Studio reTerminal E1002 — Delsarte Clockwise Nine-Gaze Giant Eye (`v2.1.0`)

[← Delsarte Giant Eye family hub](../../delsarte-eye/README.md) · [Interactive Browser Timeline Viewer](https://yury-g.github.io/OpenToy-Coursework/delsarte-eye/) · [Offline Viewer HTML](viewer/index.html)

Offline native `800 × 480` Spectra 6 (`ED2208`) e-paper artwork for the **Seeed Studio reTerminal E1002** (`ESP32-S3`, `8 MB` OPI PSRAM): **one giant stationary 1886 eyeball** filling the display rim-to-rim (`~96%` width) across **9 unique gaze images** (`3 × 3` Chart VIII attitudes) played on a **10-entry clockwise timeline**.

## Device-Framed Screen Previews

*Manufacturer-proportioned mockups (`176 × 120 mm` front enclosure per [Seeed reTerminal E1002 Hardware Overview](https://wiki.seeedstudio.com/getting_started_with_reterminal_e1002/#hardware-overview)) framing the exact installed `800 × 480` Spectra 6 framebuffers — not hardware photographs or real-time camera recordings.*

| Default Artwork (`Center`, Step 1/10) | Provenance Overlay (`GPIO3` Green Button) |
| --- | --- |
| [<img src="previews/e1002-device-framed-center.png" alt="Dimension-based E1002 mockup showing exact 800x480 Center Delsarte eye framebuffer" width="420">](previews/e1002-device-framed-center.png) | [<img src="previews/e1002-device-framed-provenance.png" alt="Dimension-based E1002 mockup showing exact 800x480 Provenance card framebuffer" width="420">](previews/e1002-device-framed-provenance.png) |

<details>
<summary>Animated accelerated discrete playback &amp; 3×3 contact sheet (expand)</summary>

![Accelerated discrete clockwise simulation in E1002 device frame](previews/e1002-device-framed-discrete.gif)

*Accelerated discrete simulation of the 10-step clockwise cadence (`~700 ms/frame` GIF preview). Physical E1002 hardware executes full `ED2208` e-paper refreshes (`15–20 s` documented typical; `~22.1 s` measured `BUSY`) followed by a `60 s` deep-sleep hold per image.*

![3x3 Chart VIII native contact sheet](previews/delsarte-nine-gaze-3x3-sheet.png)

</details>

---

## Architecture & Controls

- **Stationary registration guarantee:** Eyelids, brow crease, caruncle, outer lash tail, background, scale, and framing are mathematically verified bit-for-bit identical across all 9 unique gaze images (`outside_mask_diff_pixels == 0` on both native renders and round-trip unpacked firmware frames). Only the isolated 1886 iris/pupil moves inside the fixed sclera aperture.
- **Canonical 10-step clockwise timeline over 9 unique images:** `Center → Top → Top-Right → Right → Bottom-Right → Bottom → Bottom-Left → Left → Top-Left → Top → (wrap to Center)` (row-major asset indices `[4, 1, 2, 5, 8, 7, 6, 3, 0, 1]`). `Top` bridges into and out of `Center`; every adjacent step moves at most 1 grid cell per axis with no duplicated terminal center.
- **Artwork only by default:** Zero captions, counters, borders, or overlays during playback; cold boot starts on step `1/10` (`Center`, `Normo-normal`).
- **Physical top buttons (active-LOW, right-of-center cluster):**
  - **White-L (`GPIO4`):** Pauses/resumes automatic advance without redundant e-paper refresh.
  - **White-R (`GPIO5`):** Steps to the next clockwise gaze (`mod 10`).
  - **Green (`GPIO3`, right of the pair):** Toggles the Provenance modal (title, 1886 Edgar S. Werner imprint, uncertain illustrator status, reconstruction disclosure, controls), preserving the exact timeline cursor (`1..10`) on return (`60 s` auto-return or button press).
- **E-paper safety:** Native `800 × 480` `ED2208` existing manufacturer full-refresh waveform only (`~22.1 s` measured `BUSY`), retaining a **`60 s` deep-sleep hold after refresh**. 100% offline; no camera or tracking.

## Deliverables, Bench Evidence & Reproducible Build

- Shared registered master & canonical timeline: [`tools/delsarte_giant_eye_master.py`](tools/delsarte_giant_eye_master.py) and [`tools/build_delsarte_loop.py`](tools/build_delsarte_loop.py)
- Portable clockwise manifest (`9` unique gazes, `10` steps): [`manifest.json`](manifest.json)
- 3×3 contact sheet & diff audit: [`previews/delsarte-nine-gaze-3x3-sheet.png`](previews/delsarte-nine-gaze-3x3-sheet.png), [`previews/delsarte-diff-audit-800x480.png`](previews/delsarte-diff-audit-800x480.png)
- Editable layered SVG master (`RECONSTRUCTED LAYERED MASTER`): [`artwork/delsarte-peeking-master-reconstruction.svg`](artwork/delsarte-peeking-master-reconstruction.svg)
- Source attribution: *Chart VIII: Attitudes of the Eyeball*, Genevieve Stebbins, *Delsarte System of Dramatic Expression* (1886, printed p. 142) — [`SOURCES.md`](artwork/SOURCES.md), [1886 PDF p. 162 (printed p. 142)](https://www.actingarchives.it/catalogo_files/Delsarte%20System%20of%20Dramatic%20Expression%20-%201886.pdf#page=162), [Internet Archive p. 142](https://archive.org/details/delsartesystemof00stebuoft/page/142/mode/2up).
- Interactive 10-step browser viewer/editor: [`viewer/index.html`](viewer/index.html) ([hosted online](https://yury-g.github.io/OpenToy-Coursework/delsarte-eye/))
- Shared portable GIF/PNG exports in [`previews/`](previews/): `delsarte-peeking-loop-640x384.gif`, `delsarte-signature-280x168.gif`, `delsarte-signature-280x168.png`

```bash
uv run --with pillow python3 projects/reterminal-e1002/delsarte-loop/tools/build_delsarte_loop.py
clang++ -std=c++17 -Wall -Wextra -Werror projects/reterminal-e1002/delsarte-loop/tests/test_delsarte_loop.cpp -lz -o /tmp/test_e1002
/tmp/test_e1002
arduino-cli compile --fqbn "esp32:esp32:XIAO_ESP32S3:PSRAM=opi,CDCOnBoot=cdc,FlashMode=qio" --build-path /tmp/e1002-v21 projects/reterminal-e1002/delsarte-loop/firmware/ReTerminalE1002DelsarteLoop
```

**Verification summary:** Automated host C++ suite (`outside_mask_diff_pixels == 0`), `XIAO_ESP32S3` target build, app-slot flash + full readback digest (`v2.1.0`), and live `CENTER → TOP` timer wake telemetry passed on the bench. On December 10, 2026 (America/New_York), the owner also reported generally that the installed devices work great; per-button interactions were not individually logged during that hands-on check.
