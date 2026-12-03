# RlcdSuite — Waveshare RLCD 4.2 App Switcher (`v0.2.6` candidate; `v0.2.4` installed)

**Installed baseline:** **Suite `0.2.5`** (`e60b53d-O3`, December 3, 2026) with RoadChase 0.2.1, Eyes 1 0.2.1, Dither Gallery 0.1.4 and Vibes 0.1.1 is USB verified. **`RlcdSuite v0.2.6` (`Gallery v0.1.5`, `Vibes v0.1.2`)** is a host-verified & target-compiled candidate (not yet installed) adding no-skip `DisplayCadenceTracker`, internal-SRAM small-table placement (`smallAllocFn` / `esp_ptr_internal`), row-cached `sampleCenteredViewport`, Lenticular Mode 1 static lock (`step(0)` included), ONE persistent bottom-right measured content-FPS/state gauge (`actual/30 FPS`, `HOLD actual/30`, `PAUSED`/`STATIC`/`IDLE`, `12` floor tick & `30` target marker — kept visible in `Y` Performance mode), audio startup stage diagnostics + 3-attempt bounded retry, and default-off `diag` test patterns. Optical, physical-control and acoustic acceptance remain separate. Previous `0.2.4` / `0.2.2` / `O2` / `Os` recoveries are preserved; SketchToy and music remain preserved standalone projects.

See [measured baseline, fidelity differences, readable UI and battery limits](../../docs/RENDER-PERFORMANCE.md). The battery badge shows calibrated node voltage when valid, with an explicit unknown level/charging state.

This four-app suite also includes The Vibes Are People `0.1.2`, sharing the same renderer buffers.

## Hosted apps

1. **`ROADCHASE` (`0.2.1`, MIT / `AGENT RUN` MIT adaptation):** Hosted via `RoadChaseScheduler` (unchanged gameplay) + `renderDisplayFrame`. Default human `MODE_CREATIVE` + `30 s` idle protected 6-terrain `MODE_AUTO` tour + ES8311 DAC speaker music/SFX. Leaving `ROADCHASE` pauses active `MODE_CREATIVE` play (`ST_PAUSE`) and freezes `RoadChaseAdapter`'s virtual clock so timers/idle counters never jump while browsing Menu, `EYES 1`, or `DITHER`; returning via Menu `A`/`START` or `B` preserves paused score, distance, laps, and Pause audio settings without replaying stale voices/SFX.
2. **`EYES 1` (`0.2.1`, MIT OpenToy `Companion` + `NativeEyes`):** Hosted via `EyesAdapter` calling canonical `feather_face::Companion` and `rlcd_eyes::renderNative(..., header=false)` decoded pixel-for-pixel into display-owned `SuiteRenderScratch` (`black` background, `white` eyes / 2× pupils), keeping audio quiet in Menu and `EYES 1` and preserving unshifted eyes above `y = 275`.
3. **`DITHER` (`0.1.5`, OpenToy port of Yury Gitman's *OLED Dither Browser*, Feb 2026):** Hosted via `DitherSuiteAdapter` inside PSRAM/internal-SRAM hybrid `SuiteRenderScratch::ditherEngine`. Evaluates all 8 procedural effects across native `400 × 300` pixels with separable precomputation, cached `stateBuf_` radii/phases, internal-SRAM `sinLut_` / `errScratch_` / `lineScratch_` / `zoomScratch_`, row-cached `1.0x..4.0x` centered grayscale viewport zoom before 1-px dithering, `std::nextafter` ordered cutoffs + hardware `std::fmaf` diffusion (`128 × 64` JS exact parity untouched), paused `Stochastic` freeze, and speaker audio muted.

4. **`VIBES` (`0.1.2`, *The Vibes Are People* visual technique explorer):** Hosted via `VibesSuiteAdapter`, reusing the exact same PSRAM `SuiteRenderScratch::ditherEngine` (no duplicate `DitherEngine` buffer; adds PSRAM buffers cleanly for studies `8..11`, precomputed soft-disk/crescent `Lissajous`, static `Lenticular` Mode 1 lock, half-height radial `WaveInterf` phase cache, separable `Moire` row grating, and batched single-eval `syncEngine`) with Browse -> Live -> Parameter -> Offline Paginated Credits/Sources -> Return flow, per-technique/per-algorithm attribution offline, and speaker audio muted.

## Controls (`0x50` + `0x20` + `KEY` `GPIO 18`)

| Input | Suite Menu (`ROUTE_MENU`) | In `ROADCHASE` | In `EYES 1` | In `DITHER` (`Dither Gallery`) |
| --- | --- | --- | --- | --- |
| **Left Stick (`0x50`)** | Up/Down: select app (`240 ms` repeat) | Steer / accelerate | Look / pupil gaze | L/R: Effect (`8`), U/D: Algo (`9`) |
| **Right Stick (`0x20`)** | Up/Down: select app (`240 ms` repeat) | Aim / fire / look | Look / pupil gaze | L/R: Speed (`Noise`: `FLICKER`), U/D: Zoom `1.0x..4.0x` (or Param Select/Edit in `START` Adv Mode) · Click: Reset params + `1x` |
| **`A` / Right Click** | Launch highlighted app | Fire / Start / Retry | `A`: Happy · Click: Both-eye reaction | Play / Pause (or Activate inside Dither menu) |
| **`B`** | Return to active app (`hasReturnApp`) | Hard brake / Pause Mute | Both-eye poke reaction | Randomize current effect parameters (or Back in Dither menu) |
| **`X`** | — | Deploy gadget / Pause Music | Surprised mood (`SELECT+X`: wink) | Toggle Autoplay (default **OFF**) |
| **`START`** | Launch highlighted app | Play / Pause / Resume | Lid squint modifier | Solo tap: toggle Advanced Params Mode (reaches all original params; chord-safe) |
| **`SELECT`** | — | Help / Cycle gadget / Restart | Cycle personality (`CURIOUS`/`DREAMY`/`CHEEKY`) | Solo tap (centered sticks): open Dither Common Menu (`Apps` switches between `ROADCHASE`, `EYES 1`, `DITHER`, `VIBES`) |
| **`SELECT + START` (~`0.8 s`, centered)** | Return to active app (latched) | Open Suite Menu (consumes solo edges) | Open Suite Menu (consumes solo edges) | Open Suite Menu (consumes solo edges) |
| **`Y`** | Toggle suite metadata / battery badge HUD | Toggle RoadChase metadata / battery badge HUD | Toggle Eyes metadata / battery badge HUD | Toggle Gallery metadata / battery badge HUD (global; no double toggle) |
| **Onboard `KEY` (`GPIO 18`)** | Short press: Next app · `0.8 s` hold: Launch | `0.8 s` hold: Open Suite Menu | `0.8 s` hold: Open Suite Menu | Short press: Next Effect · `0.8 s` hold: Open Suite Menu |

- **Reserved recovery pins:** Hardware `BOOT` (`GPIO 0`) and `RESET` are never sampled. Seesaw `SELECT` (`kPinSelect = 0`) is on the I2C `0x50` expander, not MCU `GPIO 0`.
- **Cold-boot, wrap & disconnect safety:** Cold-boot held buttons, controller disconnects/reconnects, and menu/app transitions latch held buttons (and deflected Dither sticks on entry) until neutral/released and advance chord timers using modular `uint32_t` subtraction across `millis()` rollover.

## Bounded Serial Developer Protocol (`115200` baud)

These commands are **explicitly synthetic USB test hooks** (never physical controller evidence). Every command is newline-terminated, bounded (`<= 63` bytes via `SuiteSerialFramer`, max `48` bytes drained per loop), routed under `stateMutex`, and returns deterministic `ACK ...` or `ERR ...` (overlong lines discard the entire line with `ERR overflow` without prefix execution):

- **`?` / `status`** — emits single-line-per-section telemetry (`SUITE`, `DISPLAY` including `fps`, `frames` [`xfers+skip`], `render_us`, `max_ren_us`, `pack_send_us`, `max_tx_us`, completed `done_rt`/`done_eff`/`done_alg`/`done_ep`, `APPS`, `CONTROLS`, `PERF`, `BATTERY`, and final `AUDIO`).
- **`perf status` / `perf reset`** — read-only query of last + peak completed phase timings (`gray_us`, `zoom_us`, `dither_us`, `pack_us`, `spi_us`, `ren_us`, `yields`, `ygap_us`, `yslp_us`, `c_fps`, `c_cnt`, `c_int_ms`, `c_st`, `in_polls`, `in_max_ms`, `done_ms`, `tx_ms` matched to completed route/epochs) and bounded window peak reset.
- **`diag off` / `diag static <black|white|ramp|checker>` / `diag motion <binary|gradient>` / `diag resend <0|1>`** — default-off developer panel pattern isolator (`cleared` automatically on `menu`, `app` switch, or reboot; never alters panel registers or timing).
- **`errno`-guarded integer validation:** Negative/out-of-range/huge-int overflow tokens (`errno == ERANGE`) are rejected completely as `ERR` without integer clamping.
- `H` / `overlay [0|1|show|hide]` — toggles or sets global status/HUD overlay visibility.
- `menu` — opens `ROUTE_MENU` safely (suspending any active app cleanly).
- `app <roadchase|eyes1|dither|vibes>` — launches the named real app cleanly via `SuiteRouter`.
- `dither effect <0..7|name>` (`ocean`, `plasma`, `noise`, `rain`, `stars`, `spiral`, `life`, `waveform`) — switches effect.
- `dither algo <0..8|name>` (`bayer2`, `bayer4`, `bayer8`, `floyd`, `atkinson`, `stochastic`, `bluenoise`, `halftone`, `threshold`) — switches dither algorithm.
- `dither param <idx> <val>` — validates active parameter index and range `[min, max]`, returning `ERR range` if out of bounds.
- `dither zoom <1.0..4.0>` — sets centered pre-dither grayscale viewport zoom cleanly (rejecting NaN/Inf/out-of-range tokens as `ERR bad_zoom`).
- `dither play` / `dither pause` / `dither autoplay <0|1|on|off>` / `dither randomize` / `dither status` — controls or queries `Dither Gallery`.
- `vibes scene <0..11|id>` / `vibes algo <0..8|name>` / `vibes param <idx> <val>` / `vibes play` / `vibes pause` / `vibes browse|live|param|info` / `vibes infopage <next|prev|0..N>` / `vibes return` / `vibes status` — controls or queries `Vibes`, with atomic `ERR` rejection on out-of-range parameters/pages.

## External build & navigation preview (never upload / never commit binaries)

```sh
CXX="clang++ -isysroot $(xcrun --show-sdk-path)" python3 projects/waveshare-rlcd-4.2/tools/check.py
CXX="clang++ -isysroot $(xcrun --show-sdk-path)" python3 projects/waveshare-rlcd-4.2/tools/rlcd_suite_preview.py --self-test --capture-media ../previews-suite --build-dir ../build/suite-preview
python3 projects/waveshare-rlcd-4.2/tools/build_rlcd_suite.py --build-path ../build/suite-lut --opt O3 --revision local
```
