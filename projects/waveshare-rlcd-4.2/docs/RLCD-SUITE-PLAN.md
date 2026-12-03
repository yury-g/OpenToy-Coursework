# Waveshare RLCD 4.2 Optional App Suite (`RlcdSuite`) — Design & Integration Plan

Created: `2026-12-03`. Target: `Waveshare ESP32-S3-RLCD-4.2` (`400 × 300` 1-bit reflective `ST7305` LCD + SparkFun Qwiic Joystick `0x20` + Adafruit Mini I2C Gamepad `#5743` at `0x50` + ES8311 DAC `0x18`).

> [!NOTE]
> **Status & ownership boundary:** `firmware/RlcdSuite` (`0.1.0`) is an **optional, un-installed host-verified & compiled candidate** providing a single-image switcher for `RoadChase` (`0.2.1`) and `Eyes 1` (`0.2.1`). Standalone [`firmware/RoadChase`](../firmware/RoadChase/README.md) (`0.2.1`, last verified install source `2bd93bd`) and [`firmware/RlcdEyes`](../firmware/RlcdEyes/) sources remain unmodified. Unavailable apps (`SketchToy`, music players) are not exposed as selectable suite entries. Physical device installation of `RlcdSuite` is not part of this offline build.

---

## 1. Dependency Inspection & Reuse Boundaries

Inspected existing sources under `projects/waveshare-rlcd-4.2/` and `projects/animatronic-eyes/`:

- **RoadChase (`firmware/RoadChase/`):**
  - `core/RoadChaseScheduler.h` + `RoadChaseCore.h` + `RoadChaseTypes.h`: zero-allocation `10 ms` game engine and `40 ms` deadline tracker (`takeSnapshot()`, `completeDisplayFrame()`, `fillAudioSync()`, `setAudioStats()`).
  - `renderer/RoadChaseRenderer.h` + `RoadChaseSprites.h`: draws full-canvas `400 × 300` `DisplayFrame` (MSB-safe LSB-first row bitmap, `bit 1 = white reflective`, `bit 0 = dark ink`) with post-scene `TinyFont3x5` haloed `APP-STATUS-BAR.md` overlays.
  - `panel/PanelPacking.h` + `ST7305_U8g2.{h,cpp}`: Apache-2.0 vendor `ST7305` `U8G2_R1` (`15,200`-byte, `304`-stride) SPI transfer driver.
  - `controls/RoadChaseControllers.h`: `I2cBus` + debounced `0x20` joystick + `0x50` Seesaw gamepad adapter (`10 ms` poll, `72` deadzone, `>= 25 ms` button debounce, `1000 ms` reconnect backoff, boot/reconnect held-button latching).
  - `audio/RoadChaseAudio.h` + `audio/RcldEs8311Audio.h`: `16 kHz` stereo A-Dorian synth + SFX ring (`2/10` default volume, linear headroom mix) + ES8311 output-only DAC (`0x18`, `BCLK=9, LRCLK=45, DOUT=8, DIN=-1, MCLK=16`, `GPIO 46` PA gated on 2 zero-silence blocks and task startup, 4-short-write shutdown, no ES7210 mic init).
- **RlcdEyes (`firmware/RlcdEyes/` & `projects/animatronic-eyes/`):**
  - `feather_face::Companion` (`Companion.h`, `Controls.h`, `Personality.h`) + `Idle.h`, `Presentation.h`, `TouchReaction.h`: canonical idle gaze/blinks, reactions, personalities (`CURIOUS`, `DREAMY`, `CHEEKY`), and manual expressions.
  - `rlcd_eyes::NativeEyes.h`: analytic 1-bit contour evaluator (`renderNative(pose, nowMs, eyesBuf, header)`) writing `15,000`-byte ST7305 column-pair buffer (`0` = black background, `1` = white eyes/dark pupils).
  - `Board.cpp` and `Rlcd.cpp` own competing `setup()`/`loop()`, SPI bus (`SPIClass(FSPI)`), and Wire instances, so `RlcdSuite` **does not compile or call them**; it reuses only `NativeEyes.h`, `Display.h`, `Metadata.h`, and the staged `Companion` headers.

## 2. Shared Hardware Ownership & Framebuffer Polarity Mapping

To avoid duplicate SPI/I2C/task ownership and Arduino sketch-preprocessor recursion:

1. **Single entrypoints (`RlcdSuite.ino` / `RlcdSuiteMain.cpp`):** `RlcdSuite.ino` contains no `setup()`/`loop()`. All FreeRTOS initialization and loop handling live in `RlcdSuiteMain.cpp`.
2. **Single display (`ST7305_U8g2`):** Initialized once in `setup()`, written only from `displayTask` (Core 1) using `packToU8g2R1(frame, buf, kSt7305BufferBytes)` with `40 ms` pacing (`25 Hz` target cadence). Display changes are hash-skipped when identical to the last presented frame.
3. **Single I2C controller poll (`inputTask`, Core 0):** Polls `0x50` and `0x20` every `10 ms` outside `stateMutex`, updates `RoadChaseControllers` diagnostics, and feeds `SuiteRouter::onInputPoll(nowMs, stick, pad)` inside `stateMutex`. Physical `BOOT` (`GPIO 0`) and `RESET` are never sampled.
4. **Single audio task (`audioTask`, Core 0):** Runs `AudioSessionManager` + `RoadChaseSynth` into `RcldEs8311Port`. Whenever active route is `ROUTE_MENU` or `ROUTE_EYES1`, `SuiteRouter::fillAudioSync()` forces `settings.muted = true`, `musicShouldPlay = false`, `engineShouldPlay = false`, and drops queued SFX events (`newEventCount = 0`) while keeping `lastAudioSeq` synchronized so RoadChase SFX/music never bleed into Menu/Eyes and old queued bursts never replay when resuming RoadChase.
5. **Exact `Eyes 1` coordinate/polarity mapping:** `EyesAdapter` invokes `rlcd_eyes::renderNative(pose, virtualMs, eyesBuf, /*header=*/false)` so pupils and eye envelopes remain vertically centered (`cy = 150.f`) regardless of overlay visibility per `APP-STATUS-BAR.md`. Each `(x, y)` in `400 × 300` decodes the exact `rlcd_eyes` bit (`(eyesBuf[(x >> 1) * 75 + ((299 - y) >> 2)] & (128u >> (((299 - y) & 3) * 2 + (x & 1)))) != 0`) into `road_chase::DisplayFrame` (`bit 1 = white`, `bit 0 = black`), then draws post-scene `TinyFont3x5` dark-haloed white status text (`EYES 1 V0.2.1 2026-11-17`, `BAT --`, personality, `SEL+STR 0.8S:MENU`) when `overlayVisible` is enabled.

## 3. Navigation, Hold-Chord Disambiguation, Latching & Suspend/Resume

- **Boot state:** Opens `SuiteMenu` showing two selectable cards: **`ROADCHASE`** (`0.2.1`) and **`EYES 1`** (`0.2.1`), with `RLCD SUITE V0.1.0 2026-12-03` + `BAT --` overlay.
- **Menu navigation:** Either stick Up/Down (`|vy| > 0.45f`, edge + `0.25 s` bounded repeat) selects between apps; `A`, `START`, or Right Stick Click launches the selected app; `B` returns to the active app if one was already launched (`hasReturnApp == true`), or stays safely in Menu on cold boot; `Y` toggles session `overlayVisible` in Menu and both apps without changing physics, idle timers, or `Eyes 1` expression.
- **`SELECT+START` ~0.8 s menu chord:**
  - Trigger condition inside an active app: both `kPinSelect` and `kPinStart` held continuously (`uint32_t(nowMs - chordStartMs) >= 800`, `uint32_t` rollover-safe) while both sticks remain centered (`|sx| <= 0.25f && |sy| <= 0.25f`).
  - **Edge disambiguation (`<= 150 ms` stagger window):** When sticks are centered and either `SELECT` or `START` presses alone, `SuiteRouter` holds that solo edge for `150 ms` (or until release / non-chord button press like `X`/`Y` for Eyes pokes). If the partner button also presses before `150 ms`, the solo edge is discarded so neither RoadChase `ST_PAUSE`/gadget-cycle nor Eyes controls fire spuriously while the user engages `SELECT+START`.
  - **Release latching & disconnect safety:** Cold-boot held buttons are masked out by `RoadChaseControllers` (`padBootHeldMask_`) and `SuiteRouter` release latch (`waitReleaseMask_`) until released. Leaving an app via chord or returning from Menu clears active button edges/latches until release, and controller disconnect/reconnect neutralizes app inputs and cancels any partial chord hold.
- **RoadChase leave/re-enter policy (Resume & Pause without catch-up):**
  - Leaving `RoadChase` records `suspendStartMs = nowMs` and freezes `RoadChaseAdapter`'s virtual clock (`virtualMs = nowMs - suspendedAccumMs_`) across `uint32_t` wrap so `30 s` idle-to-AUTO timers, spawn timers, and scheduler gap metrics do not jump while in Menu or `Eyes 1`.
  - If `RoadChase` was actively driving (`MODE_CREATIVE` + `ST_PLAY`), suspending injects a clean internal Pause transition (`ST_PAUSE`) so scores, distance, `routeLaps`, lives, `creativeBest`/`autoBest`, and audio volume/mute/music settings are preserved intact and traffic awaits explicit `START` resume upon re-entry (requiring fresh release of chord buttons). If suspended from `MODE_AUTO`, `ST_TITLE`, `ST_HELP`, `ST_PAUSE`, or `ST_OVER`, that state remains frozen until re-entry.

## 4. External Build Staging, Preview, Manifest & Constraints

- **Target build (`tools/build_rlcd_suite.py`):** Stages `firmware/RlcdSuite`, read-only headers from `firmware/RoadChase/{audio,controls,core,panel,renderer,Metadata.h,ST7305_U8g2.{h,cpp}}`, read-only `firmware/RlcdEyes/{Display.h,NativeEyes.h,Metadata.h}`, and shared `animatronic-eyes` headers into an ephemeral directory beside `--build-path` (strictly outside Git, e.g., `../build/suite`), compiles with pinned `Arduino-ESP32` `3.3.10` / `U8g2` `2.35.30`, and never uploads.
- **Isolated suite preview (`tools/rlcd_suite_preview.py` + `rlcd_suite_bridge.cpp`):** Separate from standalone `roadchase_preview_server.py` (port `8771` untouched), exercises `SuiteRouter` + real `RoadChase` + real `Eyes 1` navigation, `SELECT+START` chord hold, suspend/resume, audio muting, `--self-test`, PNG screenshots, and animated GIF under `../previews-suite`.
- **Catalog manifest (`projects/waveshare-rlcd-4.2/apps-manifest.json`):** Concise machine-readable manifest recording `400 × 300` monochrome target, controller/audio requirements, upstream MIT/Apache-2.0 provenance, `HOST_SIMULATED` PNG/GIF previews, standalone vs candidate status, validated by `tools/check_rlcd_manifest.py`.

The suite browser page is a **navigation preview**, not the full game-control UI. For playable keyboard/stick controls, use the standalone [RoadChase preview guide](../firmware/RoadChase/README.md).

## Final review corrections

Eyes rendering uses a caller-owned `SuiteRenderScratch`: persistent storage owned only by the display task (or each host simulator), never a 15 KB task-local array or part of the locked app snapshot. `SuiteAudioGate` runs only in the audio consumer and resets active voices on a route-generation change, including a menu round trip between two audio blocks. Event batches crossing that boundary are discarded; app volume/mute/music preferences remain intact. Either controller connection transition cancels and release-latches the menu chord. Telemetry copies every mutable app value before releasing the state mutex.
