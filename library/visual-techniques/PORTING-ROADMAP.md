# Device Porting Roadmap & RLCD Handoff

[← Library Index](README.md) · [Device Capability Matrix (`devices.json`)](devices.json) · [Standalone Vibes App](../../projects/vibes/README.md) · [RLCD Verification](../../projects/waveshare-rlcd-4.2/VERIFICATION.md)

## 1. Incremental RLCD `400×300` Handoff (Zero Duplication of Dither Gallery)

- **Shared Core Reused Directly:** `projects/vibes` includes `projects/dither-gallery/engine/{DitherMetadata,DitherAlgorithms,DitherEffects,DitherEngine,DitherGalleryUI}.h` directly (committed at `d554f55`, Dither Gallery `0.1.2` / `RlcdSuite v0.2.2` guard-free `sinLut_` + `contentEpoch_` binary caching).
- **Standalone Build:** `projects/vibes/firmware/VibesRlcd/` compiles as a standalone `400×300` RLCD firmware (`VIBES V0.1.0 2026-12-03`, `BAT --`, `KEY GPIO 18`, dual I2C `0x20`/`0x50`, `GPIO 46` speaker PA held `LOW`, `BOOT GPIO 0` unused) without modifying or replacing `projects/dither-gallery/` or `projects/waveshare-rlcd-4.2/firmware/RoadChase/`.
- **Four-app suite:** `VibesSuiteAdapter.h` registers Vibes in `RlcdSuite 0.2.4` alongside RoadChase, Eyes 1 and Dither Gallery. Installation/readback and all 108 Vibes combinations passed USB-driven acceptance; see [Vibes verification](../../projects/vibes/VERIFICATION.md) for measurements and optical/physical-control limits. `VibesRlcd` remains an optional standalone build, not the planned replacement for the existing suite.

- **Measured follow-up:** Optimize the four added studies without lowering native resolution or changing their tested behavior. Current render samples span 115.2–450.6 ms; largest sampled Vibes command response was 747.20 ms. Repeat host/WASM parity and target timing before promoting performance claims. Sensor/tilt/haptic adapters are a separate operator-owned follow-up, absent from suite 0.2.4; reuse qualified adapters after handoff.

## 2. Secondary Target: Adafruit Reverse TFT Feather ESP32-S3 (`#5691`)

`feather` (`240×135` RGB565 ST7789) is **currently `proposed`** (`projects/vibes` builds and runs on host and RLCD `400×300` first per owner priority). The concrete source-backed Feather port path reuses `projects/gravity-water/tools/build_feather.py` and `projects/animatronic-eyes/shared/FeatherMenu.h`:

| Aspect | Verified Feather `#5691` Source Contract |
| --- | --- |
| **Board FQBN** | `esp32:esp32:adafruit_feather_esp32s3_reversetft:PartitionScheme=tinyuf2` (`projects/gravity-water/tools/build_feather.py`) |
| **Native Display** | `240×135` RGB565 ST7789 (TFT backlight pin `TFT_BACKLITE`, no 128×64 scaling; instantiate `VibesEngine` at `240×135`, ~`250 KB` buffer footprint) |
| **User Inputs** | Exposed **`D1`** (Primary: short Next/Play-Pause, `0.8 s` hold Menu/Performance restore) and **`D2`** (Secondary: short Cycle/Page, `0.8 s` hold Back/Info); optional Adafruit Mini I2C Gamepad `#5743` (`0x50`). **`D0 / BOOT` and `RESET` excluded.** |
| **Status Bar** | Two-row 1-px haloed overlay (`VIBES V0.1.0` + `BAT XX%` / `BAT --` on row 1, `2026-12-03` + technique short name on row 2), consuming zero reserved pixels (`docs/APP-STATUS-BAR.md`). |
| **Paginated Info** | `VibesApp` text wrapper already enforces line-width and page-count limits (`4` lines/page at `135 px` height) so contributor names, roles, and short source IDs/URLs paginate cleanly without truncation. |
| **Battery** | Read MAX17048 gauge via I2C when present; report `BAT --` whenever absent or unqualified (`projects/gravity-water/firmware/GravityWaterFeather/Feather.cpp`). |

## 3. Remaining OpenToy Family Targets (Honest Capability Status)

All 10 profiles live in [`devices.json`](devices.json) with exact verified display dimensions:

| Device | Verified Native Pixels | Input & Display Notes | Status |
| --- | --- | --- | --- |
| **Waveshare RLCD 4.2** | `400×300` mono (`ST7305`) | Reflective no backlight; `KEY GPIO 18` + `0x50`/`0x20` | **`installed_usb_verified`** (optical/physical controls pending) |
| **Reverse TFT Feather `#5691`** | `240×135` RGB565 | `D1`/`D2` + optional `0x50` QT gamepad; `D0` excluded | **`proposed`** (next secondary port) |
| **Arduino Nesso N1** | `135×240` RGB565 touch | Portrait `135 px` width requires 2-row header + touch controls | **`proposed`** |
| **Waveshare 1.47B** | `320×172` RGB565 (`172×320` native) | Single `BOOT GPIO 0` exception; tap/hold browse & info paging | **`proposed`** |
| **Waveshare 1.69 Touch** | `240×280` RGB565 touch | Direct touch sliders + swiped info pages | **`proposed`** |
| **Waveshare 1.85C BOX V2** | `360×360` round touch | Circular safe-arc header + `254×254` inscribed card bounds | **`proposed`** |
| **XIAO + Qwiic SH1106** | `128×64` mono (`1–3x`) | Fits `~80 KB` in 128×64 parity mode; 4-line info pagination | **`proposed`** |
| **M5Stack Tab5** | `720×1280` `ST7123` touch | Parked `0.2.0`; requires render budget benchmark at `720×1280` | **`proposed`** |
| **CrowPanel P4 9-inch V1.0** | `1024×600` IPS touch | Requires native-budget benchmark or tile step before port | **`proposed`** |
| **UNO Q + 2.8" TFT Shield** | `320×240` write-only TFT | Shield touch/buttons unqualified for interactive browsing | **`unsupported`** |

## Device-shaped browser simulator — proposed

The existing [browser app](https://yury-g.github.io/OpenToy-Coursework/vibes/) runs the shared rendering core and is the first simulator. A Three.js device model is a follow-up requested December 3: reuse the [OpenToy device viewer](../../devices/README.md), attach the live Vibes framebuffer as its screen texture, and map visible virtual buttons/joysticks to app controls. Include browse, parameters, credits, return and performance mode. Use reviewed device dimensions and CAD references; label any missing geometry.

Serve locally for development and publish through the existing static GitHub Pages viewer pipeline. This is a proposed interface around the running algorithms; it does not establish physical display appearance, control feel or device compatibility. No new homepage or hosted database is needed.
