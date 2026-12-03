# RlcdSuite — Optional RLCD App Switcher (`v0.1.0` candidate)

**`v0.1.0` optional host-verified & built source candidate (`2026-12-03`, not installed) · Combines real `RoadChase` (`v0.2.1`) and `Eyes 1` (`v0.2.1`) adapters behind one shared `ST7305` `400 × 300` display, dual-I2C controller bus (`0x20` + `0x50`), and ES8311 DAC audio lifecycle.**

> [!NOTE]
> **Status boundary:** Standalone [`RoadChase v0.2.1`](../RoadChase/README.md) (`2bd93bd`) was the last installation verified in this workflow before RLCD hardware ownership was released for Dither Gallery; `RlcdSuite v0.1.0` is an optional single-image suite candidate compiled and verified offline on host only, not flashed or hardware-verified. Unavailable targets (`SketchToy`, music players) are not exposed as selectable entries.

## Hosted apps

1. **`ROADCHASE` (`0.2.1`, MIT / `AGENT RUN` MIT adaptation):** Hosted via unchanged `RoadChaseScheduler` + `renderDisplayFrame`. Default human `MODE_CREATIVE` + `30 s` idle protected 6-terrain `MODE_AUTO` tour + ES8311 DAC speaker music/SFX. Leaving `ROADCHASE` pauses active `MODE_CREATIVE` play (`ST_PAUSE`) and freezes `RoadChaseAdapter`'s virtual clock so timers/idle counters never jump while browsing Menu or `EYES 1`; returning via Menu `A`/`START` or `B` preserves paused score, distance, laps, and Pause audio settings after fresh button release without replaying old SFX bursts.
2. **`EYES 1` (`0.2.1`, MIT OpenToy `Companion` + `NativeEyes`):** Hosted via `EyesAdapter` calling canonical `feather_face::Companion` and `rlcd_eyes::renderNative(..., header=false)` decoded pixel-for-pixel into `DisplayFrame` with black background and white eyes / 2x pupils, keeping audio quiet in Menu and `EYES 1`.

## Controls

| Input | Suite Menu (`SUITE_MENU`) | In `ROADCHASE` | In `EYES 1` |
| --- | --- | --- | --- |
| **Either Stick (`0x50` or `0x20`)** | Up/Down: select app (deadzone + `240 ms` repeat) | Standard RoadChase dual-stick control | Look / pupil gaze |
| **`A` (`GPIO 5`) / Right Stick Click (`0x20`)** | Launch highlighted app (`A` / Click) | Fire / Start / Retry | `A`: Happy mood · Click: Both-eye reaction |
| **`B` (`GPIO 1`)** | Return to active app (`hasReturnApp == true`; no-op on cold boot) | Hard brake / Pause Mute | Both-eye poke reaction |
| **`X` (`GPIO 6`)** | — | Deploy gadget / Pause Music | Surprised mood (`SELECT+X`: left-eye wink poke) |
| **`START` (`GPIO 16`)** | Launch highlighted app | Play / Pause / Resume | Lid squint modifier with stick |
| **`SELECT` (`GPIO 0`)** | — | Help / Cycle gadget / Restart | Cycle personality (`CURIOUS` → `DREAMY` → `CHEEKY`) |
| **`SELECT + START` (~`0.8 s`, centered sticks)** | Latched until released on entry/boot | Open Suite Menu (consumes solo edges) | Open Suite Menu (consumes solo edges) |
| **`Y` (`GPIO 2`)** | Toggle `RLCD SUITE V0.1.0` / `BAT --` overlay | Toggle `ROADCHASE V0.2.1` / `BAT --` overlay | Toggle `EYES 1 V0.2.1` / `BAT --` (pose unchanged) |

- **Reserved recovery pins:** Hardware `BOOT` (`GPIO 0`) and `RESET` are never sampled. Note that Seesaw `SELECT` (`kPinSelect = 0`) is on the I2C `0x50` expander, not MCU `GPIO 0`.
- **Cold-boot, wrap & disconnect safety:** Cold-boot held buttons, controller disconnects/reconnects, and menu transitions latch held buttons until released and advance chord timers using modular `uint32_t` subtraction across `millis()` rollover.

## External build & navigation preview (never upload / never commit binaries)

```sh
python3 projects/waveshare-rlcd-4.2/tools/check.py
python3 projects/waveshare-rlcd-4.2/tools/rlcd_suite_preview.py --self-test --capture-media ../previews-suite --build-dir ../build/suite-preview
python3 projects/waveshare-rlcd-4.2/tools/build_rlcd_suite.py --build-path ../build/suite --revision local
```

The suite browser page is a **navigation preview**, not the full game-control UI. For playable keyboard/stick controls, use the standalone [RoadChase preview guide](../RoadChase/README.md).
