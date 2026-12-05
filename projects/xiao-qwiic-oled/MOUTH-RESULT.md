# XIAO Qwiic OLED — 0.6.0 Two-Mouth Verification

**0.6.0 · 2026-12-05 (installed; host/build and live USB/I2C checks passed; physical appearance pending).**

Build ID: `xiao-qwiic-oled-0.6.0`, version `0.6.0`, created `2026-12-05`. Extends `XiaoQwiicOled` from the installed five-eye `0.5.0` release to support up to **seven OLEDs** on TCA9548A mux `0x70` (`0x3C`): the five existing `128×64` eyes (`ch0` LEFT, `ch5` RIGHT, `ch7` THIRD Dreamy, `ch1` FOURTH Cheeky, `ch6` FIFTH Classic) plus two native `128×32` white mouths (`ch4` `MOUTH1`, `ch2` `MOUTH2`).

## Display qualification

- **Mouth modules (vendor-qualified controller & geometry):** two Hosyond 0.91-inch white I2C OLED modules ([Amazon `B09MZ8DW4R`](https://www.amazon.com/dp/B09MZ8DW4R)). Hosyond's homepage (`https://hosyond.com/`) links its 0.91-inch OLED tutorial to [LCDWiki `0.91inch_IIC_OLED_Module_SSD1306_SKU:MC091GX`](https://www.lcdwiki.com/0.91inch_IIC_OLED_Module_SSD1306_SKU:MC091GX), specifying **SSD1306 `128×32`**, white SKU `MC091GW`, module size `12×38 mm`, `colOffset = 0`, 4 pages / 512 bytes.
- **Controller init (`I2cMuxOled.h`):** `128×32` SSD1306 uses `0xA8 0x1F` (32 MUX) and `0xDA 0x02` (sequential COM pins) with `0x8D 0x14` charge pump and `0x20 0x02` page mode; existing `128×64` SH1106 (`colOffset = 2`) and `128×64` GME12864-11 SSD1306 (`0xA8 0x3F`, `0xDA 0x12`, `colOffset = 0`) init sequences remain unchanged.

## Seven-display discovery, roles, and mouth behavior

- **Supported 6/7-display mux `0x70` (`0x3C`) layouts:**
  - `five + ch4` (`HexaOled`, 6 displays): `{0, 5, 7, 1, 6}` + `ch4` (`Mouth1`).
  - `five + ch2` (`HexaOled`, 6 displays): `{0, 5, 7, 1, 6}` + `ch2` (`Mouth2`, preserving `Mouth2` role and `+3100 ms` phase offset when `Mouth1` is absent).
  - `five + both` (`HeptaOled`, 7 displays): `{0, 5, 7, 1, 6}` + `ch4` (`Mouth1`, slot 5) + `ch2` (`Mouth2`, slot 6).
  - Preserves existing `1..5` display mappings (`UniqueOled`, `DualOled`, `TripleOled`, `QuadOled`, `PentaOled`) and rejects `8+` or unknown 6/7-display layouts as `AmbiguousOled`.
- **Mouth animation (`Mouth.h`, `Scene.h`):** both `Mouth1` and `Mouth2` run the same deterministic `9000 ms` loop (`Smile -> Frown -> Confused -> Smile`: `1800 ms` holds, `1200 ms` smoothstep blends, visibly asymmetric/wavy `Confused`), with `Mouth2` leading by `+3100 ms` via `uint32_t`-wrap-safe unsigned delta math. Both mouths stay independent of gamepad inputs, `Swap Eyes`, personality selection, and app switches, continue looping across ordinary play (`EYES1`, `EYES2`, `WATER`, `ORANGE`, `NESSO`) and Common Menu (showing `M1 MENU`/`M2 MENU` without cropping `128×64` scenes), and render a native `128×32` screen in `HELLO`. Compact 2-row haloed overlays render in `y = 0..12` above the mouth curve (`y >= 13`), with fixed geometry when Performance mode hides overlays.
- **Paged telemetry (`SerialControl.h`):** adds `displays` (`disp`) and `mouth` serial pages alongside `?`/`status`, `imu`, `gamepad`, `apps`, and `hw`/`diag`; all existing serial aliases remain unchanged, and worst-case 7-slot reports with `UINT32_MAX` counters fit strictly `< 1024` bytes with zero silent truncation.

## Host checks & target builds (`0.6.0`)

- **`python3 projects/xiao-qwiic-oled/tools/check.py` (ASan + UBSan, `-Wall -Wextra -Werror`):** all 5 suites PASS:
  - `mux_discovery_test`: `HeptaOled` (`0/5/7/1/6/4/2`), `HexaOled` (`five+ch4`, `five+ch2` preserving `Mouth2`), preserved `1..5` fallbacks, `AmbiguousOled` refusal on unknown 6/7/8+ layouts, exact `SH1106` / `SSD1306-64` / `SSD1306-32` (`A8=1F`, `DA=02`) init bytes, `512`-byte guarded `4`-page `col=0` transfers, `Swap` stability on slots `2..6`, and per-slot fault isolation/recovery on `Mouth1`/`Mouth2`.
  - `gamepad_seesaw_test`: PASS.
  - `imu_lsm6ds3trc_test`: PASS.
  - `app_menu_test`: `HEXA`/`HEPTA` vs `PENTA` `About` OLED tags and Common Menu bounds PASS.
  - `scene_overlay_test`: `512`-byte guarded mouth buffer bounds under ASan, distinct `Smile`/`Frown`/`Confused` shapes and blends, `Mouth2` `+3100 ms` phase offset and `uint32_t` wraparound (`0xFFFFF800 -> 0x00003C80`), independence from gamepad/Swap/personality/apps, bitwise-identical eye slots `0..4` vs `PentaOled` across all 6 apps + Menu, Performance overlay invariance (`y >= 13`), native `128×32` `Hello`, `displays`/`mouth` command parsing, and `< 1024`-byte worst-case 7-slot telemetry (`status`, `displays`, `mouth`, `hw` with `UINT32_MAX` counters).
- **Affected canonical checks PASS:** `python3 projects/animatronic-eyes/tools/check.py` (all 16 suites + unchanged upstream renderer/telemetry digests; canonical files untouched).
- **Target builds (`esp32:esp32:XIAO_ESP32S3:USBMode=hwcdc,CDCOnBoot=default,PartitionScheme=default_8MB`, Arduino ESP32 core `3.3.10`, GNU C++17):**
  - `hello`: `../xiao-mouth-build/hello/XiaoQwiicOled.ino.bin` (`362,368` bytes; Arduino reports `362,227` bytes program storage, `38,020` bytes global RAM; SHA-256 `fff3c4445c8f3990014d2b9f43de1d6900bdb0efe4d8547b3ba942e41e97ee52`).
  - `curious`: `../xiao-mouth-build/curious/XiaoQwiicOled.ino.bin` (`362,368` bytes; Arduino reports `362,227` bytes program storage, `38,020` bytes global RAM; SHA-256 `e0c34e07b99f4362ed5daa379120c48c56f782f4a86b119c9abd5360dd302421`).
- **Host-rendered previews:** external `../xiao-mouth-previews/{mouth-loop-contact,seven-display-eyes1,seven-display-hello,seven-display-menu}.png` and repo preview [seven-display-mouths-preview.png](previews/seven-display-mouths-preview.png) inspected; confirm curved `Smile`/`Frown`/asymmetric-wavy `Confused`, `+3.1 s` `Mouth2` offset, clear `y = 0..12` overlay separation, native `128×32` `Hello`, and `M1 MENU`/`M2 MENU` indicators.

## Installation and live acceptance — 2026-12-05

- Confirmed the enrolled XIAO USB/ROM identity and unchanged partition/OTA selection. Preserved the original full-flash backup, verified the previous 0.5.0 application against the chip, and saved the affected previous sectors privately.
- Installed only the `362,368`-byte Curious/application image at existing app offset `0x10000`. Device digest matches the SHA-256-listed build above; all flash outside the written sectors remained unchanged. No bootloader, partition, filesystem or full-chip erase.
- Live discovery reports `hepta_oled`, seven initialized displays, ready mask `0x7f`. All seven endpoints reached **269/269 acknowledged frames with zero I2C transfer errors** in the final common snapshot: eyes ch0/5/7/1/6 (`128×64`, 8 pages/1024 bytes), mouths ch4/ch2 (`128×32`, 4 pages/512 bytes).
- Both mouth telemetry streams visited smile, frown and confused, maintaining exactly `3100 ms` separation modulo the `9000 ms` cycle. All six apps, serial Common Menu/Back, Performance hide/restore, and Swap Eyes passed live checks. Swap was restored and changed only the main eye pair; autonomous eye/mouth roles remained fixed.
- All seven displays kept advancing during a five-second interval without reading USB output. Finished on Curious Eyes 1, normal overlays, Swap off, both mouths looping.
- Gamepad and IMU reported absent both before and after this update. Their host regression suites pass, but physical gamepad controls and motion were not tested on the current wiring.
- The host serial checker waits for complete diagnostic pages: seven-display transfers can make a short fixed read window incomplete. This required only a reader adjustment, not firmware changes.

## Remaining physical acceptance

I2C acknowledgements confirm transfers, not visible pixels. Owner confirmation of all five eye images, both mouth shapes/orientation, and physical gamepad controls remains open. No claim of measured module dimensions or tested mouth mounting; see the [hardware-family guide](../../hardware/hosyond-oled-0.91/README.md). The original five-eye faceplate and parked round SPI work are separate.
