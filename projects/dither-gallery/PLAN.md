# Dither Gallery — Architecture & Integration Plan

Created: `2026-12-03` (`Dither Gallery v0.1.0`, `RlcdSuite v0.2.0` on Waveshare ESP32-S3-RLCD-4.2).

## Scope & Provenance

- **Original reference:** Yury Gitman's *OLED Dither Browser* / *V6 Dither Contact Sheet* (`February 2026`, `https://b.parsons.edu/~gitmany/lab/dither-contact-v6/`), preserved unmodified in `reference/index.html` (`sha256: 1e784e051cbd844fbd18848cde05702201b870caeb4cae14afa7858988763635`). No explicit upstream license notice exists in the original HTML; this owner-directed port preserves attribution without inventing a license.
- **Target hardware:** Waveshare ESP32-S3-RLCD-4.2 (`ST7305` `400 × 300` 1-bit reflective LCD, `15,200` B / `304`-stride hardware layout or `400 × 300` row-major display adapter), dual `100 kHz` I2C controllers (Adafruit Mini I2C Gamepad `#5743` at `0x50`, SparkFun Qwiic Joystick at `0x20`), hardware `KEY` button (`GPIO 18`), speaker PA `GPIO 46` off / audio muted outside `RoadChase`, no microphone recording.

## Portable Engine & Native Resolution Policy

- **Portable C++14 core (`projects/dither-gallery/engine/`):** Zero Arduino dependencies so the identical engine compiles in target firmware, ASan/UBSan host unit tests, the standalone preview bridge (`--port 8773`), the `RlcdSuite` host preview bridge, and downstream projects (see [`INTEGRATION-NOTES.md`](INTEGRATION-NOTES.md)).
- **Native `400 × 300` evaluation:** All eight procedural effects (`ocean`, `plasma`, `noise`, `rain`, `stars`, `spiral`, `life`, `waveform`) evaluate across native `400 × 300` pixels with deliberate normalized/aspect-aware coordinates rather than scaling a finished `128 × 64` 1-bit buffer. All nine dither kernels (`bayer2`, `bayer4`, `bayer8`, `floyd`, `atkinson`, `stochastic`, `bluenoise`, `halftone`, `threshold`) run at native `1 px` pitch.
- **Preserved original quirks & parity:**
  - `bluenoise` preserves the original duplicate value `4` in the 8×8 matrix; original parameter defaults, bounds, and peculiar endpoints are preserved verbatim.
  - Ordered dither and rolling error diffusion (`floyd`, `atkinson`) compute weighted products and additions in `double` before storing back into `float` error rows, matching ECMAScript `Float32Array +=` IEEE-754 rounding semantics verified against JavaScriptCore (`jsc --useJIT=false`) on `128 × 64` fixtures and random-gray oracles.

## Memory, Threading & Suspend Ownership

- **Single hardware owner in `RlcdSuite` (`v0.2.0`):** `inputTask` polls dual I2C controllers + `KEY` (`GPIO 18`), serial commands enter `handleSerial` (bounded to `48` bytes/tick and max line length `63` bytes via `SuiteSerialFramer`), and state updates happen under short `stateMutex` locks (~100 B snapshots).
- **PSRAM scratch off stack and mutex:** `SuiteRenderScratch` (display-task-owned in `RlcdSuiteMain.cpp`, and `DisplayScratch` in standalone firmware) allocates the ~`1.08 MB` `ditherEngine` buffer once via `suitePsramAlloc` outside `stateMutex`, never per frame and never on task stacks. Failed allocation surfaces an explicit `MEM ALLOC FAILED` banner instead of a silent blank screen.
- **Pause, suspend & no catchup:** Both standalone pause and `RlcdSuite` route switching use a virtual simulation clock: time accumulated while paused or inside the suite menu / another app is discarded on resume (`onSuiteSuspend` / `onSuiteEnter`) so animations resume cleanly without catchup jumps.

## Control Mapping & Status Overlay Contract

- **Dual-stick controls:** Left stick `0x50` L/R selects effect, U/D selects algorithm; `A` toggles play/pause; `B` randomizes parameters; `X` toggles autoplay (default off); Right stick `0x20` selects and adjusts active effect parameters with bounded repeat rates.
- **Standalone vs `RlcdSuite` menu & `Y` handling:**
  - **Standalone (`v0.1.0`):** Centered `SELECT+START` held `0.8 s` (or `KEY` `GPIO 18` hold `0.8 s`) opens Dither Gallery's 7-item Common Menu (`Return to play · Apps · Personality · Sound · Display · Controls · About`); `KEY` short tap advances the next effect; `Y` toggles the metadata overlay.
  - **`RlcdSuite` (`v0.2.0`):** `SuiteRouter` owns `SELECT+START` `0.8 s` (and `KEY` `GPIO 18` hold `0.8 s`) to open the 3-app picker (`ROUTE_MENU`: `RoadChase`, `Eyes 1`, `Dither Gallery`) and owns global `Y` HUD toggling (suppressing `Y` from `appPad` so apps never double-toggle). Solo `SELECT` tap (after chord disambiguation) opens Dither Gallery's internal Common Menu, whose `Apps` submenu switches directly to `ROADCHASE`, `EYES 1`, or `DITHER`; short `KEY` tap advances the next effect in `DITHER` or next app in `ROUTE_MENU`.
- **Full-canvas status overlay:** Scenes render edge to edge across `400 × 300`; the compact haloed status overlay (`app · version · date · BAT --`) draws after scene rendering without reserved opaque bars. Battery remains truthfully `--` until a qualified measurement source exists.

## Bounded Serial Developer Hooks (`RlcdSuite`)

- `SuiteSerialCmd.h` implements non-blocking `SuiteSerialFramer` (`kMaxLineLen = 63`, full-line overflow discard returning `ERR overflow` without prefix execution) and strict parser validation with deterministic `ACK` / `ERR` replies across `?`, `status`, `H`, `overlay`, `menu`, `app`, and `dither {effect, algo, param, play, pause, autoplay, randomize, status}`. All serial inputs are treated strictly as synthetic USB test hooks.
