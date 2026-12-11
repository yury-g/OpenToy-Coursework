# Waveshare ESP32-S3-Touch-LCD-7 VER1.2 — OpenToy App Suite (`v0.1.0`)

[← Waveshare 7-inch device track](../README.md) · [Interactive browser simulation preview](https://yury-g.github.io/OpenToy-Coursework/waveshare-7-suite/) · [Hardware reference & schematic](../../../hardware/waveshare-7/README.md) · [Third-party MIT attribution](firmware/Ws7AppSuite/THIRD-PARTY.md)

Touch-first `800×480` OpenToy multi-app suite for the **`ESP32-S3-Touch-LCD-7` · SKU `27078` · V1.2** (`ST7262` 16-bit RGB LCD + `GT911` `0x814F` multi-touch + `CH422G` `0x24`/`0x38` I/O expander), booting directly into playable **RoadChase** first and providing a discoverable **APPS** picker across five adapted OpenToy modes.

## Build, Simulation & Hardware Status (Verified Truthfully)

- **Target firmware (`Ws7AppSuite` `v0.1.0`) compiled cleanly:** `1,650,592 B` (`52.5%` of `3,145,728 B` stock `huge_app` `app0` slot at `0x10000`), `50,224 B` (`15%`) global dynamic RAM, OPI PSRAM runtime buffers, image header `e906024f`, SHA-256 `ed9000e2d3fb58628541b057c4a6b05dee826a1c86c15a87fe8807e71f179adf`.
- **Host C++17 & browser simulation suites passed:** C++17 `test_ws7_suite.cpp` (`ALL_WS7_SUITE_HOST_TESTS_PASSED`, including separate `400×300` source vs `800×480` framebuffer hash domains, unchanged-frame duplicate skip, failed `draw_bitmap` retry tracking, and default `HUD OFF` clean art entry), upstream `roadchase_test.cpp` (`PASS all 2287815 RoadChase host checks`), native `800×480` PNG previews verified, and headless Chrome browser smoke test (`PASS_WS7_SUITE_BROWSER_SMOKE`).
- **Browser preview vs framebuffer telemetry boundaries:** The interactive [GitHub Pages viewer](https://yury-g.github.io/OpenToy-Coursework/waveshare-7-suite/) runs a **browser JavaScript/Canvas simulation preview** (`BROWSER SIMULATION PREVIEW · NOT ESP32-S3 HARDWARE TELEMETRY`). In firmware, `esp_lcd_panel_draw_bitmap` return timing measures PSRAM **framebuffer updates** (`fb_updates`, `fb_skipped_unchanged`, `fb_write_failures`, `compose_us`, `draw_bitmap_us`, `input_to_fb_ms`); because the panel scans out from a single PSRAM framebuffer concurrently, `draw_bitmap` return does not establish electrical scanout, tear-free display, or finger-to-photon latency. Actual on-device frame rates remain unmeasured pending installation.
- **Hardware installation status (`2026-12-11`):** **Not flashed onto hardware** (existing installed `v1.0.1` Delsarte Giant Eye and all stock partitions verified unchanged via 8-region read-only digest check). Read-only ROM `GPIO_IN_REG` (`0x6000403C`) read `GPIO8/SDA = 0` low (`GPIO0 = 1`, `GPIO9/SCL = 1`), matching the prior electrical block while unqualified wiring remains attached to `H1`. **Single physical unblock step:** power off the board completely, remove the external accessory from `H1`, and reconnect the display alone over USB so `GPIO8/SDA` returns high before performing the bounded `0x10000` app-only install.

---

## Native `800×480` Previews (Host C++17 Compositor Output)

> These PNGs are rendered offline at native `800×480` RGB565 resolution by [`render_ws7_previews.cpp`](tools/render_ws7_previews.cpp) directly from [`Ws7SuiteCompositor.h`](firmware/Ws7AppSuite/Ws7SuiteCompositor.h) and [`Ws7SuiteRouter.h`](firmware/Ws7AppSuite/Ws7SuiteRouter.h) with developer overlays off by default (`HUD OFF`) and zero synthetic FPS estimates. They verify clean default artwork framing, gameplay HUD/rails, and touch rail geometry; they are not physical camera captures of the panel.

| RoadChase Playable First (`640×480` + Rails) | Discoverable Apps Picker |
| --- | --- |
| ![RoadChase 800x480 preview](previews/ws7-suite-roadchase.png) | ![Apps Picker 800x480 preview](previews/ws7-suite-picker.png) |

| Eyes 1 (`NativeEyes` Touch + Personality) | Dither Gallery (`ALG` / `NEXT SCENE`) |
| --- | --- |
| ![Eyes 1 800x480 preview](previews/ws7-suite-eyes1.png) | ![Dither Gallery 800x480 preview](previews/ws7-suite-dither.png) |

| Vibes (`PSRAM` Procedural Live Mode) | Delsarte Giant Eye (`800×480` Plate + `1.2 s` Provenance) |
| --- | --- |
| ![Vibes 800x480 preview](previews/ws7-suite-vibes.png) | ![Delsarte 800x480 preview](previews/ws7-suite-delsarte.png) |

---

## Integrated OpenToy Apps (`5`) & Touch Controls

All integrated modes require **no external knob, gamepad, Wi-Fi, BLE, audio hardware, or camera**. Top-left `APPS` (`0..79 px`) opens the full-screen switcher and freezes background simulation clocks until resumed. Diagnostic/performance overlays (`HUD` + version/date/`BAT --` + `FB/S` framebuffer-update gauge) start **OFF** (`HUD OFF`) by default so non-game art opens clean with only a small top-left `APPS` affordance and RoadChase preserves its pure gameplay HUD; users can opt into the diagnostic overlay from RoadChase's `HUD` rail button or the Apps Picker `HUD` button without resetting game physics.

1. **RoadChase (`v0.2.1` gameplay core adapted from MIT [`AGENT RUN`](firmware/Ws7AppSuite/LICENSE.agent-run))** — Boots directly into active `CREATIVE` play inside a crisp `640×480` (`4:3`) center viewport framed by two `80 px` thumb-friendly touch rails:
   - **Left rail:** `APPS`, `PAUSE`/`PLAY`, `SPD+/STEER/BRK-` analog drag zone, `<< LEFT`, `>> RIGHT`.
   - **Center viewport:** Direct touch drag-to-steer and tap-to-resume when paused/title/game-over.
   - **Right rail:** `HUD`, `MODE` (`CRTV` / `AUTO` / `NORM`), `AF` (auto-fire assist toggle, ON by default for single-thumb touch play), `WPN` (`OIL` / `SMOKE` / `MISSILE`), `SPEC GO`, `FIRE MG`.
   - *Device limitation:* Audio synthesis (`ES8311`) is omitted because SKU `27078` Rev1.2 has no audio codec/speaker.
2. **Eyes 1 (`NativeEyes` companion)** — `640×480` crisp dark-bg animatronic eyes with touch gaze tracking, center poke reaction, and bottom-right `PERS` personality cycler.
3. **Dither Gallery** — Left rail cycles dithering algorithms (`ALG MODE`), right rail advances scenes (`NEXT SCENE`), center tap toggles play/pause.
4. **Vibes** — Allocates its procedural dither scratch pool cleanly in OPI PSRAM during `setup()` and opens straight into Live wave/plasma animation; left/right/center touch controls match Dither Gallery.
5. **Delsarte Giant Eye (`800×480` registered plate)** — Edge-to-edge engraved eye with `3×3` capacitive touch saccades (`120 ms`), calm clockwise idle loop (`480 ms`), `1.2 s` stationary long-press Provenance modal, and external Modulino Knob bus traffic **disabled** (`knob_policy=zero_external_i2c`).

---

## Other OpenToy Apps & Truthful Rev1.2 Hardware Limitations

| OpenToy App / Track | Included? | Why / Hardware Limitation on `ESP32-S3-Touch-LCD-7 VER1.2` (`SKU 27078`) |
| --- | --- | --- |
| **`RoadChase` (`RLCD` v0.2.1)** | **Yes (first app)** | Full gameplay + touch rails + `AF` assist; runs silently (no onboard audio codec/DAC/speaker). |
| **`Eyes 1` (`RlcdEyes`)** | **Yes** | Touch gaze + poke + personality cycler via `NativeEyes`; optional external encoder omitted. |
| **`Dither Gallery`** | **Yes** | Emulated on `ST7262` RGB565 LCD rather than monochrome reflective RLCD or e-paper. |
| **`Vibes`** | **Yes** | Uses 8 MiB OPI PSRAM scratch pool; audio/haptic actuators not present on Rev1.2. |
| **`Delsarte Giant Eye`** | **Yes** | Native `800×480` touch plate + Provenance; external `H1` Modulino I²C left strictly disabled (`0` probes). |
| **`DitherCam`** | No | Rev1.2 board has no OV2640/camera connector or camera sensor. |
| **Audio / ES8311 Synth (`RlcdSuite`, Nesso, CrowPanel)** | No | No ES8311/I²S DAC or speaker amplifier populated on SKU `27078` Rev1.2. |
| **IMU Tilt / Water-Tilt** | No | No QMI8658 / LSM6DS 6-axis IMU populated on SKU `27078` Rev1.2. |
| **Hardware RTC / SD Media Gallery** | No | No PCF85063 RTC on Rev1.2; microSD (`CH422G EXIO4`) is left deselected/unused. |
| **Spectra-6 E1002 Palette (`INK`)** | Emulated | Rev1.2 renders on backlit transmissive `ST7262` RGB565 LCD (`800×480`), not 6-color e-paper. |

---

## Reproducible Commands (Run From Repository Root)

```sh
# 1. Host C++17 suite, RoadChase regressions, staging check, PNG check, and headless Chrome browser smoke
python3 -m unittest tests/ws7_app_suite_test.py -v

# 2. Render raw native 800x480 PPM previews from C++17 compositor
clang++ -std=c++17 -O2 -Wall -Wextra -Werror \
  projects/waveshare-7/app-suite/tools/render_ws7_previews.cpp -o /tmp/render_ws7_previews
/tmp/render_ws7_previews /tmp/ws7_ppm

# 3. Stage & compile exact Waveshare 7 VER1.2 huge_app binary (offline build, zero upload)
python3 projects/waveshare-7/app-suite/tools/build_ws7_suite.py --build-path /tmp/ws7-suite-build

# 4. Export full GitHub Pages interactive viewers bundle locally
python3 tools/build_interactive_viewers.py --output /tmp/opentoy-pages-preview
```

> **Note:** On macOS with Command Line Tools only (without full Xcode license), prefix `clang++` or `unittest` commands with `DEVELOPER_DIR=/Library/Developer/CommandLineTools SDKROOT=/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk`.
