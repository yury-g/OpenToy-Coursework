# Waveshare ESP32-S3-RLCD-4.2

Dedicated OpenToy target for the rectangular reflective LCD. Follows the [family strategy](../../docs/DEVICE-FAMILY-ARCHITECTURE.md) and [status-bar standard](../../docs/APP-STATUS-BAR.md).

**Historical Eyes 1 v0.2.0**, created 2026-11-17, adds native contours and the requested black background; the installed revision and live results are in the verification record. Owner confirms the v0.2.0 label and cleaner appearance. Live checks pass; physical KEY/menu confirmation is tracked separately. See [verification](VERIFICATION.md) for the actual installed/tested boundary and the [per-app compatibility matrix](COMPATIBILITY.md). This does not include a universal app launcher.

**[RoadChase v0.2.0](firmware/RoadChase/README.md)**, created December 3, is installed from source `1ca817e`. Candidate **`v0.2.1`** (`2026-12-03`, host-verified and built, pending install) upgrades `MODE_AUTO` to invincible endless sightseeing across 6 distinct 1-bit terrains (`HIGHWAY`, `LAKESIDE`, `RIVER BRIDGE`, `CANYON PASS`, `SNOW PASS`, `DOWNTOWN`) with `SCENE_LEN = 120`, `ROUTE COMPLETE!` lap chimes, and refreshed local preview media. It adapts MIT AGENT RUN to the 400 × 300 monochrome screen and dual I2C controls, with invincible Creative play, unlimited selectable gadgets, 30-second idle AUTO, and speaker music/effects with volume controls. Previous RoadChase, SketchToy and music sources/backups are preserved. See [verification](VERIFICATION.md) for installation evidence, candidate checks, and remaining physical acceptance checks.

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

[Implementation plan](PLAN.md) · [Licenses/provenance](firmware/RlcdEyes/THIRD-PARTY.md)

## RoadChase (`v0.2.0` installed `1ca817e`; `v0.2.1` candidate built)

![RoadChase 1-bit top-down LAKESIDE preview](docs/images/roadchase-preview.png)

*Native C++ core and 1-bit renderer preview (`400 × 300`, `LAKESIDE` terrain, host/synthetic timing), not camera footage from the physical RLCD.*

- **Source & license provenance:** [`firmware/RoadChase/`](firmware/RoadChase/README.md) · [Upstream survey & porting plan](docs/ROADCHASE-RESEARCH-AND-PLAN.md) · [RoadChase third-party licenses](firmware/RoadChase/THIRD-PARTY.md) (`AGENT RUN` MIT `Copyright (c) 2026 William Morgan` + Waveshare `ST7305_U8g2` Apache-2.0).
- **Controls & display (`v0.2.0` installed / `v0.2.1` candidate):** `U8G2_R1` (`15,200` bytes, `304`-byte stride); ES8311 DAC (`0x18`) + `ESP_I2S` (`BCLK 9`, `LRCLK 45`, `DOUT 8`, `DIN -1`, `MCLK 16`, PA `GPIO 46` kept `LOW` on init failure) with quiet default volume `2/10` and Music ON; `100 kHz` I2C (`GPIO 13`/`14`, `4 ms` timeout) polling `0x20` SparkFun Joystick (`vx = -axis(rawY)`, `vy = +axis(rawX)`, active-low `reg 7` click) and `0x50` Adafruit Gamepad `#5743` (`ADC 14`/`15`, `vx = -axis(raw14)`, `vy = +axis(raw15)`, `A` fire, `B` brake / Pause Mute, `X` deploy unlimited gadget / Pause Music, `SELECT` cycle `SMOKE`/`OIL`/`MISSILE` in Creative Play or Help/Restart elsewhere, `START` play/pause [Pause stick Up/Down adjusts volume `0..10`], `Y` session-only status overlay toggle); after `30 s` idle, `MODE_AUTO` drives autonomously (`0.2.1` candidate upgrades `AUTO` to invincible endless 6-terrain touring with `LAKESIDE` + `RIVER BRIDGE` + `ROUTE COMPLETE!` laps) while human stick/button input starts a fresh Creative run.
- **Host checks, localhost preview (`8771`), and external target build** (Arduino-ESP32 `3.3.10`, U8g2 `2.35.30`):

```sh
python3 projects/waveshare-rlcd-4.2/tools/check.py
python3 projects/waveshare-rlcd-4.2/tools/roadchase_preview_server.py --self-test --capture-media ../previews --build-dir ../build/roadchase-preview
python3 projects/waveshare-rlcd-4.2/tools/build_roadchase.py --build-path ../build/roadchase --revision local
```
