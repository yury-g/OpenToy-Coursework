# Waveshare ESP32-S3-RLCD-4.2

**Current installation (December 3, 2026):** four-app Suite 0.2.4 (`4f13675`) with Gallery 0.1.3 speed/zoom, RoadChase 0.2.1, Eyes 1 0.2.1 and Vibes 0.1.0. [Current USB acceptance and timing](../dither-gallery/VERIFICATION.md). Earlier version records below are historical; optical/physical/acoustic acceptance remains separate.


Dedicated OpenToy target for the rectangular reflective LCD. Follows the [family strategy](../../docs/DEVICE-FAMILY-ARCHITECTURE.md) and [status-bar standard](../../docs/APP-STATUS-BAR.md).

**Historical Eyes 1 v0.2.0**, created 2026-11-17, adds native contours and the requested black background; the installed revision and live results are in the verification record. Owner confirms the v0.2.0 label and cleaner appearance. Live checks pass; physical KEY/menu confirmation is tracked separately. See [verification](VERIFICATION.md) for the actual installed/tested boundary and the [per-app compatibility matrix](COMPATIBILITY.md). This does not include a universal app launcher.

**[RoadChase v0.2.1](firmware/RoadChase/README.md)**, created December 3, was last verified installed from source `2bd93bd` with all 6 areas and a complete AUTO lap verified in live telemetry before hardware ownership transitioned to the separate Dither Gallery port (current device slot state requires fresh verification). It upgrades `MODE_AUTO` to invincible endless sightseeing across 6 distinct 1-bit terrains (`HIGHWAY`, `LAKESIDE`, `RIVER BRIDGE`, `CANYON PASS`, `SNOW PASS`, `DOWNTOWN`) with `SCENE_LEN = 120`, `ROUTE COMPLETE!` lap chimes, and refreshed local preview media.

[Accessory candidate and simulated Sensors page](docs/ACCESSORIES.md).

**Current installed experimental suite:** [`RlcdSuite 0.2.6`](firmware/RlcdSuite/README.md), source `34a19ea-O3`, with RoadChase 0.2.1, Eyes 1 0.2.1, Gallery 0.1.5 and Vibes 0.1.2. It retains joystick speed/zoom and adds readable menus, honest battery-node voltage and an always-visible actual/30 FPS gauge. [Live measurements](docs/RENDER-PERFORMANCE.md) show gains but several modes still miss the 12 FPS floor; optical/physical acceptance remains pending.

**Candidate accessory integration (`RlcdSuite 0.2.9`, source / host-tested / compiled ONLY):** Updates `DA7280` waveform-memory/configuration sequencing (`STANDBY_EN` non-driving wakeup during `SNP_MEM` upload per Dialog `da7280.c` + Datasheet Section 5.6.4 order, reserved-bit-preserving read-modify-write, and I²C Repeated START on `0x4A`) and adds bounded first-failure diagnostics (`fk`/`fs`/`fr`/`fe`/`fm`/`fa` in `SENSORS` and Page 0) while leaving all four app render cores (`0.2.1`/`0.2.1`/`0.1.5`/`0.1.2`) untouched. On live `0.2.8` (`ccc09e2-O3`), sensor discovery and 60 s stationary tilt passed while opt-in `DA7280` `haptic low` configuration rejected before output (`cfg=0 err=1`); `0.2.9` is an uninstalled source candidate.

## Hardware and presentation

[Official board documentation](https://docs.waveshare.com/ESP32-S3-RLCD-4.2) and pinned [vendor source](https://github.com/waveshareteam/ESP32-S3-RLCD-4.2/tree/9e754fdf431ef4fce21e4e8b19bd4079ba043e86) describe an ESP32-S3-WROOM-1-N16R8, 16 MB flash, 8 MB PSRAM and 300 × 400 ST7305 reflective LCD. This port uses landscape **400 × 300**, one bit per pixel, black background and light eye shapes with dark large pupils, drawn as native analytic curves. No backlight exists. Physical V1/V2 QC revision remains unconfirmed; the vendor describes their change as mechanical spacer thickness, with the electronics unchanged.

The existing Curious, Dreamy and Cheeky behavior is reused directly: distinct idle pacing/blinks, independent anger, trembling and recovery. Curious is the boot default. The header displays app, installed version, fixed version creation date and local measured voltage (or `--`), with the personality on the second row. It makes no battery percentage, presence or charging assertion. ADC calibration is not an independent battery-capacity test.

The hardware adapter owns SPI pins SCK11/MOSI12/DC5/CS40/RST41; its initialization comes from the exact vendor example. The 15,000-byte panel buffer uses the vendor's interleaved landscape packing. The native renderer evaluates each contour at physical pixel centers instead of enlarging a small bitmap; the 1-bit panel retains single-pixel edges and ambient-light-dependent contrast. [Source comparisons and rendering/battery details](docs/NATIVE-RENDERING.md). Behavior advances between frames; rendering is scheduled at 20 Hz with unchanged transfers skipped. The panel remains in vendor high-power display mode; skipping transfers is not a measured battery-runtime improvement or a low-power panel mode. Display RAM is not assumed to persist with power removed.

## Controls

The v0.2.0 KEY profile follows the [family controls standard](../../docs/CONTROLS.md). Vendor factory button source identifies exposed KEY as active-low GPIO18, separate from BOOT GPIO0. BOOT, RESET and PWR have no normal app mappings.

| Action | Result |
| --- | --- |
| Short press KEY during play | Brief reaction in both eyes |
| Hold KEY for 0.8 seconds | Open Menu; restore the header if in performance mode |
| Short press KEY in Menu | Next item |
| Hold KEY in Menu | Select; a hold never also triggers a short press |
| Menu → Apps | Explicit Poke left / Poke right; current EYES1 only, more apps require installation |
| Menu → Personality | Curious, Dreamy or Cheeky |
| Menu → Display → Performance | Read the restore gesture, then explicitly enter performance |
| Back / Return to play | Exit a submenu / return to eyes |
| Serial `?` / `H` | Bounded diagnostics / session header toggle |
| Serial `1`, `2`, `3` / `L`, `R` | Personality selection / explicitly synthetic 300 ms eye pokes |
| Serial `k`, `K` | Explicitly synthetic short/hold KEY events for menu tests |

Normal boot restores the visible header. Performance hides the header/menu until a deliberate hold of KEY restores them. Physical button use is separately confirmed by the owner; synthetic events are not physical verification. Previous v0.1.1 BOOT-poke and two-button header chord are replaced. The app never samples BOOT. PWR retains hardware power behavior.

This target has no implemented touchscreen or automatic motion orientation. Audio and radio are off; the amplifier stays disabled. Sound explains this limitation rather than exposing working-looking controls. About reports honest battery-node volts; no percentage, charging or battery-presence inference.

## Build and recovery

Arduino-ESP32 **3.3.10**, Adafruit GFX **1.12.6**, BusIO **1.17.4**. The helper stages existing OpenToy behavior/renderer/telemetry headers into an external temporary sketch and builds only. No generic Arduino Upload.

```sh
python3 projects/waveshare-rlcd-4.2/tools/check.py
python3 projects/waveshare-rlcd-4.2/tools/build.py --build-path /private/path/rlcd-build --revision SOURCE-REVISION
```

Set `CXX` to a working C++14 compiler. On this Mac the CommandLineTools compiler requires an explicit `-isysroot` to its installed MacOSX SDK. Builds, keys, identities, logs and backups stay outside Git.

Before installation, verify native USB mapping and ROM chip/MAC, security and flash capacity. Preserve two full matching reads with a hardware digest, inspect the actual partition table and boot selection, and verify the image fits the selected original slot. Write only that bounded app range, verify its digest and every byte outside the sector-aligned write range before reboot. Do not overwrite bootloader, partition table, OTA selection, NVS or assets. Vendor downloadable factory firmware is not a substitute for the unit's own original backup. Current original firmware already contains an RLCD-specific board label; it is not claimed to be factory firmware.

[Implementation plan](PLAN.md) · [Licenses/provenance](firmware/RlcdEyes/THIRD-PARTY.md) · [Dither Gallery (`0.1.5` installed experimental)](../dither-gallery/README.md) · [Modular accessory mounts (`v0.1` coupons)](../3d-printed-designs/modular-accessory-mounts/README.md) · [Retro Mini enclosure, `v0.1` modular faceplates & I2C layout](../3d-printed-designs/retro-mini/README.md)

**Retro Mini enclosure & internal accessories (`2026-12-03`, CAD-only successor parts):** Frozen reference STEP geometry for the owner's `2026-12-02` printed `07` rounded unibody (`08` one-piece cover incomplete seating and flush/tool-only `#5743` buttons reported `2026-12-03`), reviewed **CAD-only / unprinted** interchangeable [`modular-covers-v0.1`](../3d-printed-designs/retro-mini/modular-covers-v0.1/README.md) (`Screen-Cover-v0.1` + enlarged-cutout `Lower-Control-Cover-v0.1` preserving right-edge microSD/USB-C service), and the integration-gated [`accessories-v0.1`](../3d-printed-designs/retro-mini/proposals/accessories-v0.1/README.md) rear-bay candidate layout live under [`projects/3d-printed-designs/retro-mini/`](../3d-printed-designs/retro-mini/README.md).

## RlcdSuite (`v0.2.6` installed experimental) & RoadChase (`2bd93bd` last verified standalone install)

![RLCD Suite 1-bit app switcher preview](docs/images/rlcd-suite-menu.png) ![RoadChase 1-bit top-down LAKESIDE preview](docs/images/roadchase-preview.png)

*Native C++ core and 1-bit renderer previews (`400 × 300`, host/synthetic simulation), not camera footage from the physical RLCD.*

- **App manifest & provenance:** [`apps-manifest.json`](apps-manifest.json) · [`firmware/RlcdSuite/`](firmware/RlcdSuite/README.md) · [`firmware/RoadChase/`](firmware/RoadChase/README.md) · [`dither-gallery/`](../dither-gallery/README.md) · [Suite integration plan](docs/RLCD-SUITE-PLAN.md) (`AGENT RUN` MIT `Copyright (c) 2026 William Morgan` + OpenToy `Companion`/`NativeEyes`/`DitherEngine` MIT + Waveshare `ST7305_U8g2` Apache-2.0 + attribution to Yury Gitman's *OLED Dither Browser*, Feb 2026).
- **Controls & display:** Standalone `RoadChase v0.2.1` (`2bd93bd`), standalone `Dither Gallery v0.1.3`, and `RlcdSuite v0.2.4` share `U8G2_R1` (`15,200` B, `304`-stride), ES8311 DAC (`0x18`, muted outside `RoadChase`) + `ESP_I2S` (`BCLK 9`, `LRCLK 45`, `DOUT 8`, `DIN -1`, `MCLK 16`, PA `GPIO 46`), `100 kHz` I2C (`0x20` + `0x50`), and `KEY` (`GPIO 18`). In `RlcdSuite`, hold centered `SELECT+START` `~0.8 s` (or `KEY` `0.8 s`) to open the 3-app menu without losing paused `RoadChase` progress, `Dither Gallery` scene parameters, or firing stale audio.
- **Host checks, isolated previews, and external target builds** (Arduino-ESP32 `3.3.10`, U8g2 `2.35.30`):

```sh
python3 projects/waveshare-rlcd-4.2/tools/check.py
python3 projects/waveshare-rlcd-4.2/tools/roadchase_preview_server.py --self-test --capture-media ../previews --build-dir ../build/roadchase-preview
python3 projects/waveshare-rlcd-4.2/tools/rlcd_suite_preview.py --self-test --capture-media ../previews-suite --build-dir ../build/suite-preview
python3 projects/waveshare-rlcd-4.2/tools/build_roadchase.py --build-path ../build/roadchase --opt O2 --revision local
python3 projects/waveshare-rlcd-4.2/tools/build_rlcd_suite.py --build-path ../build/suite-lut --opt O2 --revision local
```
