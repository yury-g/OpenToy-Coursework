# Waveshare RLCD 4.2 App Suite (`RlcdSuite`) — Design & Integration Plan

Current checkpoint: Gallery `0.1.2` / Suite `0.2.2` installed and USB verified from `d554f55`; **`RlcdSuite v0.2.4` (`Dither Gallery v0.1.3`)** candidate updates Qwiic right-stick controls (`X` speed/`Noise` `FLICKER`, `Y` pre-dither `1.0x..4.0x` zoom, `START` Advanced Params Mode, click reset, `dither zoom`, host-verified & target-compiled). [Completed `0.1.2`/`0.2.2` acceptance record](../../dither-gallery/VERIFICATION.md); optical and physical-control checks remain pending. The implementation plan below records its development stages.

Created: `2026-12-03`. Target: `Waveshare ESP32-S3-RLCD-4.2` (`400 × 300` 1-bit reflective `ST7305` LCD + SparkFun Qwiic Joystick `0x20` + Adafruit Mini I2C Gamepad `#5743` at `0x50` + exposed `KEY` `GPIO 18` + ES8311 DAC `0x18`).

> [!NOTE]
> **Status & ownership boundary:** `firmware/RlcdSuite` (`0.2.4`, `2026-12-03`) is a **host-verified & target-compiled** 3-app candidate combining real **`RoadChase` (`0.2.1`)**, **`Eyes 1` (`0.2.1`)**, and **`Dither Gallery` (`0.1.3`)**. Prior `0.2.2` (`d554f55`) installed and passed USB checks (`v0.2.4` not yet installed). Standalone [`firmware/RoadChase`](../firmware/RoadChase/README.md) (`0.2.1`), [`firmware/RlcdEyes`](../firmware/RlcdEyes/), and [`projects/dither-gallery/`](../../dither-gallery/README.md) remain intact.

---

## 1. Dependency Inspection & Reuse Boundaries

Inspected existing sources under `projects/waveshare-rlcd-4.2/`, `projects/animatronic-eyes/`, and `projects/dither-gallery/`:

- **RoadChase (`firmware/RoadChase/`):**
  - `core/RoadChaseScheduler.h` + `RoadChaseCore.h` + `RoadChaseTypes.h`: zero-allocation `10 ms` game engine and `40 ms` deadline tracker (`takeSnapshot()`, `completeDisplayFrame()`, `fillAudioSync()`, `setAudioStats()`).
  - `renderer/RoadChaseRenderer.h` + `RoadChaseSprites.h`: draws full-canvas `400 × 300` `DisplayFrame` (`bit 1 = white reflective`, `bit 0 = dark ink`) with post-scene `TinyFont3x5` haloed `APP-STATUS-BAR.md` overlays.
  - `panel/PanelPacking.h` + `ST7305_U8g2.{h,cpp}`: Apache-2.0 vendor `ST7305` `U8G2_R1` (`15,200`-byte, `304`-stride) SPI transfer driver.
  - `controls/RoadChaseControllers.h`: `I2cBus` + debounced `0x20` joystick + `0x50` Seesaw gamepad adapter (`10 ms` poll, `72` deadzone, `>= 25 ms` button debounce, `1000 ms` reconnect backoff, boot/reconnect held-button latching).
  - `audio/RoadChaseAudio.h` + `audio/RcldEs8311Audio.h`: `16 kHz` stereo A-Dorian synth + SFX ring (`2/10` default volume, linear headroom mix) + ES8311 output-only DAC (`0x18`, `BCLK=9, LRCLK=45, DOUT=8, DIN=-1, MCLK=16`, `GPIO 46` PA gated on 2 zero-silence blocks and task startup, 4-short-write shutdown, no ES7210 mic init).
- **RlcdEyes (`firmware/RlcdEyes/` & `projects/animatronic-eyes/`):**
  - `feather_face::Companion` (`Companion.h`, `Controls.h`, `Personality.h`) + `Idle.h`, `Presentation.h`, `TouchReaction.h`: canonical idle gaze/blinks, reactions, personalities (`CURIOUS`, `DREAMY`, `CHEEKY`), and manual expressions.
  - `rlcd_eyes::NativeEyes.h`: analytic 1-bit contour evaluator (`renderNative(pose, nowMs, eyesBuf, header)`) writing `15,000`-byte ST7305 column-pair buffer (`0` = black background, `1` = white eyes/dark pupils).
  - `Board.cpp` and `Rlcd.cpp` own competing `setup()`/`loop()`, SPI bus (`SPIClass(FSPI)`), and Wire instances, so `RlcdSuite` reuses only `NativeEyes.h`, `Display.h`, `Metadata.h`, and the staged `Companion` headers.
- **Dither Gallery (`projects/dither-gallery/engine/`):**
  - Portable C++14 engine (`DitherMetadata.h`, `DitherAlgorithms.h`, `DitherEffects.h`, `DitherEngine.h`, `DitherGalleryUI.h`, `DitherGalleryAdapter.h`) with injectable `AllocFn` / `FreeFn` for OPI PSRAM placement, `128 × 64` parity mode + native `400 × 300` evaluation, 8 procedural effects × 9 native 1-px dither algorithms, `DitherGalleryApp` controller, and Common Menu with dynamic suite `Apps` submenu.

## 2. Shared Hardware Ownership, PSRAM & Thread Model

1. **Single entrypoints (`RlcdSuite.ino` / `RlcdSuiteMain.cpp`):** `RlcdSuite.ino` is minimal; FreeRTOS setup and loop handling live in `RlcdSuiteMain.cpp`.
2. **Single display (`ST7305_U8g2`) & `SuiteRenderScratch`:** Initialized once in `setup()`, written only from `displayTask` (**Core 1, priority `1`**, matching Arduino `loopTask` so serial `handleSerial()` and `telemetry.pump()` never starve during rendering, with throttled `4 ms` cooperative `vTaskDelay(1)` yield inside heavy `400 × 300` loops). Uses `packToU8g2R1(frame, buf, kSt7305BufferBytes)` at `40 ms` cadence and reports `render_us`, `pack_send_us`, total `frames` (`xfers + skip`), and completed-frame epoch/IDs (`done_route`, `done_eff`, `done_alg`, `done_ep`). Display-task-owned `SuiteRenderScratch` keeps large `~1.08 MB` arrays in OPI PSRAM and `<= 16 KB` scratch buffers in internal SRAM via `suitePsramAlloc` outside `stateMutex` (explicit `MEM ALLOC FAILED` fallback on OOM).
3. **Single input owner (`inputTask`, Core 0):** Polls `0x50` and `0x20` every `10 ms` plus active-low `KEY` (`GPIO 18`, `30 ms` debounce, never `BOOT GPIO 0` or `RESET`) outside `stateMutex`, then calls `SuiteRouter::onInputPoll(...)` under short `stateMutex`.
4. **Single audio task (`audioTask`, Core 0):** Runs `SuiteAudioGate` + `RoadChaseSynth` into `RcldEs8311Port`. Whenever `route != ROUTE_ROADCHASE` (Menu, `EYES 1`, or `DITHER`), `SuiteRouter::fillAudioSync()` forces `settings.muted = true`, clears synth queues/active voices via `audioGeneration_`, and mutes ES8311 while keeping `RoadChase` volume/music settings intact for re-entry.
5. **Bounded serial & status buffer (`SuiteSerialCmd.h`):** Drains at most `48` bytes/loop into `SuiteSerialFramer` (`63`-byte limit; full-line discard `ERR overflow`), applies validated commands inside `stateMutex`, and writes status responses through `BoundedTelemetry<2048>` (without changing shared `Telemetry.h`) so max-field `SUITE+DISPLAY+APPS+CONTROLS+AUDIO` bursts never drop the trailing `AUDIO` line.

## 3. Navigation, Hold-Chord Disambiguation, Latching & Suspend/Resume

- **Boot state:** Opens `ROUTE_MENU` showing 3 cards: **`ROADCHASE`** (`0.2.1`), **`EYES 1`** (`0.2.1`), and **`DITHER`** (`0.1.2`), with `RLCD SUITE V0.2.2 2026-12-03` + `BAT --` overlay.
- **Suite menu & global controls:** Either stick Up/Down (`|vy| > 0.45f`, `240 ms` repeat) or short `KEY` tap selects apps; `A`, `START`, `KEY 0.8 s` hold, or Right Stick Click launches the selected app; `B` returns to `hasReturnApp`; global `Y` toggles `overlayVisible` in Menu and all 3 apps without mutating app state or double-toggling (`appPad.y = false`).
- **Chord disambiguation (`SELECT+START` ~`0.8 s`, centered sticks, or `KEY 0.8 s`):** `SuiteRouter` delays solo `SELECT` / `START` edges `150 ms` when sticks are centered, suppresses both edges on chord completion across `uint32_t` rollover, cancels on stick deflection or disconnect, and release-latches buttons (plus Dither's deflected sticks via `latchedAxisUntilNeutral_`) across every transition.
- **`Dither Gallery` integration & exit paths:** Inside `ROUTE_DITHER`, left/right sticks control effects/algorithms/params cleanly; solo `SELECT` tap opens Dither Gallery's in-app Common Menu whose `Apps` submenu switches directly to `ROADCHASE`, `EYES 1`, or `DITHER` (`consumeSuiteAppSwitch()` -> `launchApp`), matching suite-level `SELECT+START` switching. Suspends freeze Dither's virtual clock with zero catchup and preserve effect/algorithm/parameters/playing state.

## 4. External Build Staging, Preview & Manifest

- **Target build (`tools/build_rlcd_suite.py`):** Stages `firmware/RlcdSuite`, read-only `RoadChase`, `RlcdEyes`, `animatronic-eyes`, and `projects/dither-gallery/engine/` (`dg/*.h`) into an external temporary sketch directory alongside `--build-path` and compiles with `Arduino-ESP32 3.3.10` + `U8g2 2.35.30` (`PSRAM=opi`).
- **3-App Suite Preview (`tools/rlcd_suite_preview.py` + `rlcd_suite_bridge.cpp`):** Standalone `--self-test` & capture suite exercising Menu, `RoadChase`, `Eyes 1`, `Dither Gallery` effect/algo/parameter controls, pause/randomize, `Y` HUD toggle, Dither `Apps` submenu switch to `RoadChase`, and muted audio checks (leaving standalone Dither preview `8773` and `8769`/`8771` untouched).
