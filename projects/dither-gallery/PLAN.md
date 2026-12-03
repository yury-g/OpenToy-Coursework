# Dither Gallery — Architecture & Integration Plan

Current checkpoint: Gallery 0.1.2 / Suite 0.2.2 installed and USB verified from `d554f55`. [Completed acceptance record](VERIFICATION.md); optical and physical-control checks remain pending. The implementation plan below records its development stages.

Created: `2026-12-03` (`Dither Gallery v0.1.2`, `RlcdSuite v0.2.2` candidate on Waveshare ESP32-S3-RLCD-4.2; `0.1.1`/`0.2.1` commit `399a91e` physically installed & guard bottleneck found, `0.1.2`/`0.2.2` not yet installed).

## Scope & Provenance

- **Original reference:** Yury Gitman's *OLED Dither Browser* / *V6 Dither Contact Sheet* (`February 2026`, `https://b.parsons.edu/~gitmany/lab/dither-contact-v6/`), preserved unmodified in `reference/index.html` (`sha256: 1e784e051cbd844fbd18848cde05702201b870caeb4cae14afa7858988763635`). No explicit upstream license notice exists in the original HTML; this owner-directed port preserves attribution without inventing a license.
- **Target hardware:** Waveshare ESP32-S3-RLCD-4.2 (`ST7305` `400 × 300` 1-bit reflective LCD, `15,200` B / `304`-stride hardware layout or `400 × 300` row-major display adapter), dual `100 kHz` I2C controllers (Adafruit Mini I2C Gamepad `#5743` at `0x50`, SparkFun Qwiic Joystick at `0x20`), hardware `KEY` button (`GPIO 18`), speaker PA `GPIO 46` off / audio muted outside `RoadChase`, no microphone recording.

## Portable Engine & Native Resolution Policy

- **Portable C++14 core (`projects/dither-gallery/engine/`):** Zero Arduino dependencies so the identical engine compiles in target firmware, ASan/UBSan host unit tests, the standalone preview bridge (`--port 8773`), the `RlcdSuite` host preview bridge, and downstream projects (see [`INTEGRATION-NOTES.md`](INTEGRATION-NOTES.md)).
- **Native `400 × 300` evaluation:** All eight procedural effects (`ocean`, `plasma`, `noise`, `rain`, `stars`, `spiral`, `life`, `waveform`) evaluate across native `400 × 300` pixels with deliberate normalized/aspect-aware coordinates rather than scaling a finished `128 × 64` 1-bit buffer. All nine dither kernels (`bayer2`, `bayer4`, `bayer8`, `floyd`, `atkinson`, `stochastic`, `bluenoise`, `halftone`, `threshold`) run at native `1 px` pitch.
- **Preserved original quirks, dual precision mode & native error bounds:**
  - `bluenoise` preserves the original duplicate value `4` in the 8×8 matrix; original parameter defaults, bounds, ordered strict `>` (`255` -> `0` at `m == mVal`), and error-diffusion semantics are preserved verbatim.
  - **`128 × 64` parity mode:** Ordered dither and rolling error diffusion (`floyd`, `atkinson`) preserve exact `double`-intermediate arithmetic (`Float32Array +=`), verified bit-exact (`0` diffs) against JavaScriptCore (`jsc --useJIT=false`) on `128 × 64` fixtures and 5-trial random-gray oracles.
  - **Native `400 × 300` optimization & error bounds (`v0.1.1`):** ESP32-S3 has a single-precision hardware FPU (software-emulated `double`), so running `120,000` pixels/frame through `double std::sin`/`sqrt`/`atan2` caused ~`10–13.5 s` frames on `630c5f2`. `v0.1.1` uses:
    1. Separable 1D trig precomputation (`Ocean`, `Plasma` `v1`/`v2` + angle-addition `v3`), PSRAM-cached static radial distances (`Plasma` `r` and `Spiral` polar phase `a*turns + dist/width` in idle `stateBuf_`), hoisted `sinLut_` pointer (`1024`-entry `sin` LUT resolved once in `init()`, with `DITHER_FORCEINLINE` guard-free `fastSinCycWithLut`/`fastSinRadWithLut` in pixel loops), and octant minimax `fastAtan2f` (`< 3e-5 rad`). Native grayscale error vs an independent pure-`double` `400 × 300` oracle stays `< 0.08` out of `255` (`mean < 0.01`).
    2. Ordered dither precomputes exact `std::nextafter`-adjusted `float32` threshold tables (`thr[Dim][Dim]`, 0 divisions; mathematically bit-exact with `(double(g)/255.0) > (double(m)/double(mVal))` for all finite `float32` inputs). Native `Floyd` and `Atkinson` use hardware `std::fmaf` (`madd.s` on ESP32-S3, `0` double rounding in multiplications, while double-rounding tie edge cases vs 53-bit `double` are explicitly bounded rather than claimed bit-exact on all arbitrary floats). Paused/menu `Stochastic` rendering caches `binaryBuf_` by `(contentEpoch, algo)` so redraws and `Y`/menu toggles do not advance RNG grain.
    3. Row-major PSRAM shifts/expansions (`Rain`, `Life`) avoiding 1,600-byte PSRAM cache misses, direct `stateBuf_` gray output for stateful effects (`Noise`, `Rain`, `Stars`, `Life`, `Waveform`, skipping `480 KB` trailing `memcpy`), `BoundedTelemetry<2048>` status buffer (preserving trailing `AUDIO` line at max field widths), and internal SRAM placement (`<= 16 KB` scratch via `heap_caps_malloc(..., MALLOC_CAP_INTERNAL)`).

## Memory, Threading, Cooperative Yield & Diagnostics

- **Single hardware owner in `RlcdSuite` (`v0.2.1`):** `inputTask` (Core 0 prio `3`) polls dual I2C controllers + `KEY` (`GPIO 18`); `audioTask` (Core 0 prio `2`) drives ES8311 DAC (muted outside `RoadChase`); `displayTask` runs on Core 1 at **priority `1`** (matching Arduino `loopTask` so serial ACKs and `telemetry.pump()` are never starved during first-frame regeneration) with a throttled `4 ms` cooperative `vTaskDelay(1)` yield (`YieldFn`) every `64` rows.
- **Completed-frame telemetry & stick diagnostics:** Status output separates `render_us` and `pack_send_us`, counts total display cycles (`frames = xfers + skip`), exposes completed-frame epoch/IDs (`done_route`, `done_eff`, `done_alg`, `done_ep` vs pending `dg_ep`), and reports read-only raw + normalized controller sticks (`stick_raw`, `stick_n`, `pad_raw`, `pad_n`).
- **PSRAM scratch off stack and mutex:** `SuiteRenderScratch` (display-task-owned in `RlcdSuiteMain.cpp`, and `DisplayScratch` in standalone firmware) allocates the ~`1.08 MB` large arrays once in OPI PSRAM (and `<= 16 KB` scratch in internal SRAM) outside `stateMutex`, never per frame and never on task stacks. Failed allocation surfaces an explicit `MEM ALLOC FAILED` banner instead of a silent blank screen.
- **Pause, suspend & no catchup:** Both standalone pause and `RlcdSuite` route switching use a virtual simulation clock: time accumulated while paused or inside the suite menu / another app is discarded on resume (`onSuiteSuspend` / `onSuiteEnter`) so animations resume cleanly without catchup jumps.

## Control Mapping & Status Overlay Contract

- **Dual-stick controls:** Left stick `0x50` L/R selects effect, U/D selects algorithm; `A` toggles play/pause; `B` randomizes parameters; `X` toggles autoplay (default off); Right stick `0x20` selects and adjusts active effect parameters with bounded repeat rates.
- **Standalone vs `RlcdSuite` menu & `Y` handling:**
  - **Standalone (`v0.1.0`):** Centered `SELECT+START` held `0.8 s` (or `KEY` `GPIO 18` hold `0.8 s`) opens Dither Gallery's 7-item Common Menu (`Return to play · Apps · Personality · Sound · Display · Controls · About`); `KEY` short tap advances the next effect; `Y` toggles the metadata overlay.
  - **`RlcdSuite` (`v0.2.0`):** `SuiteRouter` owns `SELECT+START` `0.8 s` (and `KEY` `GPIO 18` hold `0.8 s`) to open the 3-app picker (`ROUTE_MENU`: `RoadChase`, `Eyes 1`, `Dither Gallery`) and owns global `Y` HUD toggling (suppressing `Y` from `appPad` so apps never double-toggle). Solo `SELECT` tap (after chord disambiguation) opens Dither Gallery's internal Common Menu, whose `Apps` submenu switches directly to `ROADCHASE`, `EYES 1`, or `DITHER`; short `KEY` tap advances the next effect in `DITHER` or next app in `ROUTE_MENU`.
- **Full-canvas status overlay:** Scenes render edge to edge across `400 × 300`; the compact haloed status overlay (`app · version · date · BAT --`) draws after scene rendering without reserved opaque bars. Battery remains truthfully `--` until a qualified measurement source exists.

## Bounded Serial Developer Hooks (`RlcdSuite`)

- **Bounded Serial Developer Hooks (`SuiteSerialCmd.h`):** Strictly synthetic USB test hooks (`<= 63` B line limit, `errno = ERANGE` huge-int overflow rejection, `<= 48` B/tick non-blocking drain) routed under `stateMutex`. Supports `?`, `status`, `H`, `overlay`, `menu`, `app`, and `dither {effect, algo, param, play, pause, autoplay, randomize, status}`.
