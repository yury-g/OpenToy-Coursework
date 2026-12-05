# OpenToy family roadmap

[December 3 round checkpoint: installed build, published CAD, tests and remaining work](CHECKPOINT-2026-12-03.md). Dated entries below retain earlier milestones; the linked device acceptance record identifies the latest installed build.

## December 3 — offline rendering candidate

The [bounded offline study](../projects/waveshare-rlcd-4.2/docs/performance/OFFLINE-RENDER-030.md) addresses measured Plasma/Spiral and dithering costs at native resolution. Host checks and target compilation pass; independent core and browser checks passed. Host speedups do not establish hardware FPS, optical stability or runtime memory headroom. No device access or installation occurred; Suite 0.2.9 remains installed.

## December 3 — RLCD sensors, tilt and bounded haptics

[Suite 0.2.9 acceptance](../projects/waveshare-rlcd-4.2/docs/ACCESSORIES.md): installed and USB-tested BMP390/compatible ST IMU/DA7280 discovery, readable Sensors pages, optional gravity tilt with joystick priority, and one bounded haptic sequence. Physical controls, tactile/optical/acoustic behavior, module revisions and mounting axes remain pending. Gallery Plasma still misses 12 FPS; prioritize the existing performance and gradient/flicker work. Other device ports and battery charge/percentage sensing remain unqualified.

## December 3 — personal educational meme studies

Two planned cultural-reference studies for a personal, one-off art/educational build, not a product for sale:

| Study | Intended playback | Original reference |
| --- | --- | --- |
| Rickroll | Rick Astley's **Never Gonna Give You Up**, converted to black-and-white dithered motion with synchronized original audio | [Official Rick Astley video](https://www.youtube.com/watch?v=dQw4w9WgXcQ) |
| Comic-book breakout | A selected rotoscoped/frame-breakout scene from a-ha's **Take On Me**, with synchronized original music; exact excerpt still to select | [Official a-ha video](https://www.youtube.com/watch?v=djV11Xbc914) |

Use these to explore monochrome motion, temporal dithering, rotoscoping, framing and audiovisual timing. Start with a local-media player and a short selected excerpt; reuse the [optional SD content-pack plan](LOCAL-STORAGE.md). Keep media files local and separate from the public code, sample packs and firmware releases; public documentation links to the originals and records source/credits and excerpt timing. Use permitted local source files, with synthetic or openly licensed fixtures for public playback tests.

**Pending:** choose excerpts, prepare offline frame/audio assets, qualify storage throughput and audio/video sync on one device, and compare dither modes for unintended shimmer. Include play/pause/restart, volume/mute, actual-versus-target FPS and measured drift/underruns. Evaluate a 24–30 fps target and the 12 fps moving-visual floor without claiming achieved playback; record source cadence separately. Current RLCD performance/hardening work comes first. No clip downloaded, media published or player installed by this roadmap entry. Official reference links checked 2026-12-03.

## December 3 — optional SD cards and local-first storage

[Offline storage plan and worked capacity examples](LOCAL-STORAGE.md): keep apps usable without a card; add removable photo albums, visual/sound packs, input replays and opt-in sensor recordings. First qualify a read-only content pack after the current rendering fix, then bounded logging that preserves responsive animation. Audit sockets, buses and card/filesystem support per device; test full/absent/removed cards and recovery before claiming support. Preserve card access in the modular enclosures.

Later: an **offline SD firmware installer**, using the [update/recovery qualification](OTA-READINESS.md), copies a validated board-specific program into internal flash; it is distinct from running content off a card. Also add a **Raspberry Pi platform candidate**, pending the owner's exact model, screen and boot-media details. Its whole-system boot path is a separate qualification track. No new SD capability, Pi port or hardware test is claimed here.

## December 3 — modular mounts: Retro Mini + ditherCam

**Stage 1 `v0.2` (`R2`) CAD, mesh, character-toolpath & dual-printer (`Snapmaker U1` + `Bambu Lab A1 mini`) CLI slicer checks pass; physical PLA fit, printed text legibility, retention cycling, Retro Mini `07` attachment, and candidate breakout SKUs remain unproven.** [`ModMount v0.2` guide](../projects/3d-printed-designs/modular-accessory-mounts/README.md) · [`v0.2` (`R2`) release & part-ID manifest](../projects/3d-printed-designs/modular-accessory-mounts/revisions/v0.2/README.md) · [Interactive `/modmount/` 3D fit dashboard](https://yury-g.github.io/OpenToy-Coursework/modmount/) · [Interface spec](../projects/3d-printed-designs/modular-accessory-mounts/SPEC.md) · [System comparison](../projects/3d-printed-designs/modular-accessory-mounts/COMPARISON.md) · [Physical acceptance sheet](../projects/3d-printed-designs/modular-accessory-mounts/ACCEPTANCE.md) · [Retro Mini enclosure & `v0.1` covers](../projects/3d-printed-designs/retro-mini/README.md).

- Compares [`cfinke/LEGO.scad`](https://github.com/cfinke/LEGO.scad/tree/d717ca8e29dbb62f271bf351b35179060eaa744e) (`brand="duplo"`), Gridfinity (`42 mm`), Multiboard license terms, and `OpenToy ModMount` (`opentoy-modmount-v0.1` interface: `8.0 mm` minor / `16.0 mm` major grid, replaceable `±X` pinch-release `V`-detent clip) against actual Retro Mini crossbar/keepout ceilings and `ditherCam`'s `28.35 mm` vertical-print rear sole.
- Releases [`first-print-coupons-v02.3mf`](../projects/3d-printed-designs/modular-accessory-mounts/revisions/v0.2/print/first-print-coupons-v02.3mf) (`R2` physically identified parts fitting both `180 × 180 mm` A1 mini and `270 × 270 mm` U1; `v0.1` assets preserved) plus the offline/Pages `/modmount/` Three.js fit-test dashboard (`Not tested` default, per-specimen/material local JSON export).
- Evaluates horizontal Retro Mini `RMS R2` (`0` floor holes in `07` — loose tray attachment unqualified) and supportless vertical `ditherCam` `DCS R2` rear-sole section coupons alongside candidate `#4503` `IMU R2`, `ROB-17590` `HAP R2` (`G1040003D` factory LRA), and open `BLK R2` (`Suite 0.2.9` detected `BMP390` `0x60` at `0x77`, breakout SKU/holes/vent still unknown) carriers while preserving per-socket MicroSD access ([local storage plan](LOCAL-STORAGE.md)) and `ditherCam`'s captive cone hinge.
- Retro Mini's split Screen and Lower Control covers (`v0.1`) live in [`projects/3d-printed-designs/retro-mini/modular-covers-v0.1/`](../projects/3d-printed-designs/retro-mini/modular-covers-v0.1/README.md) with baseline `07`/`08` preserved. Two-platform physical print and hardware acceptance remain pending.

**Staged hardware follow-up:** Keep ditherCam disconnected while the current Retro Mini performance fix is tested. CAD and source work can proceed independently. After that checkpoint, enroll ditherCam's actual boards and preserve their installed firmware/photos before any authorized change; assess reusable rendering improvements without replacing its camera firmware with the Retro Mini suite. Test the camera's own live viewfinder, capture, flip modes and applicable battery/controls separately. One operator per physical device. The later USB session is a planned follow-up, not evidence that testing has happened.

## December 3 — Retro Mini modular faceplates & internal I2C accessory layout (CAD-only)

[Retro Mini enclosure](../projects/3d-printed-designs/retro-mini/README.md) preserves the owner's `2026-12-02` printed `07` rounded unibody and historical `08` cover as frozen STEP geometry, records the `2026-12-03` owner physical report on `08` (incomplete seating, flush `X/Y/A/B`, and tool-only small buttons; connector/body interference suspected, not confirmed), and adds two **CAD-only / unprinted** `v0.1` tracks:

- **[Modular Faceplates `v0.1`](../projects/3d-printed-designs/retro-mini/modular-covers-v0.1/README.md) ([interface spec](../projects/3d-printed-designs/retro-mini/modular-covers-v0.1/INTERFACE.md)):** Two independent, interchangeable cover candidates (`Screen-Cover-v0.1` and `Lower-Control-Cover-v0.1`, plus an unlabeled `Dev-Blank` variant) designed for the unchanged `07` base. Opens the entire `#5743` gamepad footprint and `CONN3` JST-SH connector/bend alcove, preserves the `84.8 × 63.6 mm` active RLCD area and right-edge microSD/USB-C corridors, and adds single-color procedural console arrows and verified `#5743` silkscreen labels (`≥ 0.96 mm` stroke, `3 × 0.20 mm` layers; multi-color inlays remain a future roadmap option). Next: physical print qualification of seating, screen-hook and lower friction-fit retention/fatigue, all-button finger travel, and microSD/plug service on `07`.
- **[Internal I2C Accessories Proposal `v0.1`](../projects/3d-printed-designs/retro-mini/proposals/accessories-v0.1/README.md):** Source-backed EAGLE geometry extraction and reference/candidate Zone R clearance study (candidate `#4503` IMU, candidate `ROB-17590` haptic board with owner-confirmed factory-attached `G1040003D` LRA, and a `NOT-TO-SCALE` placeholder for the unidentified `"BMP3090"` pressure board) plus the measured `Z = 4.20 mm` (`90.0 mm` span) rear-floor datum. Next: owner hardware SKU/axis/cable verification and reusable pop-in grid/carrier/coupon qualification (`16 mm` vs `8 mm` across Retro Mini and `ditherCam`) in the dedicated mount-system track.

## December 3 — Visual Techniques Library & *The Vibes Are People* standalone app

Historical initial source checkpoint; [current installed acceptance](../projects/waveshare-rlcd-4.2/docs/ACCESSORIES.md) supersedes the installation-pending statement below.

[Visual Techniques Library](../library/visual-techniques/README.md) + [standalone Vibes app](../projects/vibes/README.md) (`0.1.0`, `2026-12-03`, host-tested WASM + compiled RLCD `400 × 300` candidate, install pending) reuse `projects/dither-gallery/engine/` directly (`d554f55`), add 4 grounded Vibes studies (`Moiré`, `Wave Interference`, `Lissajous`, conceptual `Lenticular`), deterministic C++ offline attribution/source pagination, six-session [class outline](../library/visual-techniques/CLASS.md), and 10-device capability roadmap ([`devices.json`](../library/visual-techniques/devices.json)). Browser checks cover all 108 scene/dither combinations. Next: reviewed four-app RLCD installation and acceptance via the sole operator, and secondary Feather `#5691` (`240 × 135`, `D1`/`D2`) port.

**Simulator follow-up (proposed):** Add a Three.js device model around the live Vibes framebuffer, reusing the [existing device viewer](../devices/README.md). Local development and GitHub Pages hosting; [scope and acceptance](../library/visual-techniques/PORTING-ROADMAP.md#device-shaped-browser-simulator--proposed).

## December 3 — Dither Gallery on Waveshare RLCD 4.2

[Dither Gallery](../projects/dither-gallery/README.md) 0.1.2 and [Suite 0.2.2](../projects/waveshare-rlcd-4.2/firmware/RlcdSuite/README.md) are installed and USB verified. All 72 combinations, pause/overlay restoration, autoplay and three-app switching pass. [Measured timing and evidence](../projects/dither-gallery/VERIFICATION.md) are recorded separately from pending optical/physical acceptance. The reviewed portable engine is available to the Vibes app.
## December 3 — reliable OTA updates

Owner priority: faster wireless iteration, followed by real hardware recovery testing and hardening. [OTA preparation and qualification](OTA-READINESS.md) records existing BLE evidence, a proposed Wi-Fi pilot, per-device readiness and fault tests. The [bench record template](OTA-BENCH-RECORD.md) is ready to copy. **Preparation only: no new updater installed and no new device qualified.**

Next: audit one ESP32-S3 pilot's actual partitions and rollback bootloader, prepare authenticated updates with credentials separate from public application images, then coordinate USB enrollment and hardware tests. Prove interrupted-transfer rejection, wrong-image rejection, failed-boot/watchdog rollback and USB recovery before expanding across the family. Keep existing apps/recovery images, record versions and failures, and enable wireless only during update mode where practical. Device owners retain exclusive hardware access; parked boards remain parked.

## December 2–3 — Waveshare RLCD RoadChase

[RoadChase](../projects/waveshare-rlcd-4.2/firmware/RoadChase/README.md) 0.2.1 remains available in installed Suite 0.2.2 alongside Eyes 1 and Dither Gallery. Prior standalone source `2bd93bd` and recovery artifacts are preserved. Remaining: physical controls/audio/optical checks, future SketchToy/music suite ports and battery qualification.

## December 2 — Waveshare ESP32-S3-LCD-1.47B

[Waveshare 1.47B app suite](../projects/waveshare-1.47b/README.md) `0.1.0` implements the native `320×172` full-color 6-app suite (`Eyes 1`, `Eyes 2`, `Gravity Water`, `Orange Face`, `Nesso Face`, `Hello / Diag`) with QMI8658 IMU, 2-row haloed status overlay (`BAT --`), and single-button Common Menu using `BOOT` (`GPIO 0`, owner exception for this board only). Host tests, target build, native renderer previews, app-only installation, and live USB/IMU checks pass. Synthetic button navigation passes separately from physical controls. Next: owner panel/offset/button/tilt confirmation and battery ADC qualification.

## December 1–5 — XIAO Qwiic OLED family

[XIAO Qwiic OLED app system](../projects/xiao-qwiic-oled/README.md) `0.6.0` is installed: five eyes and two Hosyond SSD1306 `128×32` mouths on ch4/ch2, sharing a nine-second Smile/Frown/Confused loop with a 3.1-second offset. Host/build, app-only flash, and live checks pass for all seven displays. [Verification](../projects/xiao-qwiic-oled/MOUTH-RESULT.md). Next: owner appearance/orientation confirmation; gamepad and IMU are absent on the current wiring. Mouth mounting remains unqualified; other parked devices are untouched.

## November 27 — full-screen apps

Gravity Water uses the full native canvas under overlaid status text on Waveshare 1.69, Feather and Nesso. The 1.69 Eyes app does too. All three target builds and host regressions passed; Rainbow 1.69 `0.2.2-dev` is installed and USB-checked. Other boards remain untouched. Next: physical screen/touch/tilt acceptance and the remaining apps in the [status overlay migration table](APP-STATUS-BAR.md#adoption-and-compatibility-tracking). No parked device work resumes automatically.


Updated 2026-11-17. These are planned capabilities, not claims of installed or tested features. Follow the [device-family strategy](DEVICE-FAMILY-ARCHITECTURE.md), [status-bar standard](APP-STATUS-BAR.md) and each device's dated verification record.

## Unfinished work at the November 17 stopping point

The UNO Q now displays Eyes and the Tab5 photographed it after installation. The UNO Q and round Waveshare are off the active bench list. Tab5 is also parked with 0.2.0 installed. The local 0.2.1 display changes are unfinished source. Restore a visible viewfinder from cold boot, then verify Copy-Face gaze and qualify real mouth expression on that screen. See the [seed and build index](FIRMWARE-BUILDS.md). [Checkpoint](CHECKPOINT-2026-11-17.md) distinguishes installed firmware from candidates and prototypes.

| Priority / track | Next concrete result | Remaining acceptance / blocker |
| --- | --- | --- |
| 1 — Tab5 camera, display & multi-mode (`0.2.0`) | **`0.2.0` installed & live-qualified**: `720x1280` `ST7123` MIPI-DSI + `0x55` touch, `1280x720` `SC202CS` `OTCAM1` (`age_ms=188`), 3 modes (`CAMEYE`, `COPYFACE`, `EYES1`), `HumanFaceDetect` `0.5.2` gaze tracking, `INA226` `BAT --`, `ES7210` opt-in volatile mic | A cable reconnect restored remote snapshots. The capture sequence later stalled. Verify stable capture and use mirror evidence to check the physical boot-time viewfinder, header, camera indicator and battery status. Physical touch, speaker and dense lip checks remain. |
| 2 — Vibe Coding Camera Eye | Implemented `core/EvidenceGrade.h`, `camera_eye_eval.py`, tests; verified on Tab5 `0.1.1` & `0.2.0` against UNO Q TFT and Round `1.1.0`/`1.1.1` | Add target OCR/version auto-extraction if desired; raw footage remains local only |
| Parked — UNO Q TFT Eyes | Color pattern and Eyes 0.1.0 installed on UNO Q with a write-only ILI9341-compatible driver. Byte-for-byte readback and a native Tab5 photo confirm the displayed app, eyes and header | Qualify touch separately. Document exact shield markings if they become available. |
| Parked — round Waveshare | Integrated, built, bounded-installed **`1.1.1`**, verified `?` telemetry and live Tab5 `0.1.1`/`0.2.0` Camera Eye captures | Owner physical fingertip tap feel & `TOUCH` release trace (`lifts`, `lift0`, `rel`) + audible loudness check |
| Copy-Face (`feature/copy-face` + Tab5) | Added `LipLandmarkAdapter.h` (`adaptFaceMesh468`, `adaptIbug68`, `applyFivePointOnly`) + `LIP-MODEL-FEASIBILITY.md`; live 5-pt gaze follow active on Tab5 `0.2.0` | CrowPanel lacks fitted camera; export Apache-2.0 MediaPipe FaceMesh / PFLD crop to `.espdl` via `esp-ppq` for dense lip copying |
| CrowPanel standalone Eyes | Deploy/verify shared Menu 0.3.0 when that app is selected again | Built only; physical menu/performance/multi-touch acceptance and adapter follow-ups remain |
| RLCD Eyes | Confirm physical KEY menu/performance behavior | Native smooth 0.2.0 installed and appearance accepted; no need to repeat the completed contour port |
| RLCD + CrowPanel battery UI | Replaced `LV_SYMBOL_BATTERY_EMPTY` / hollow battery rectangles with neutral `BAT --` / `BAT X.XXV` in source candidates (`feature/copy-face`, `RLCD 0.2.1`) | Parked hardware untouched; target builds, bounded installs, live ADC/charging checks and physical acceptance pending |
| Feather + Nesso (`1.4.0` candidates) | Implemented `shared/SoundWake.h`, `FeatherMenu.h` (`D1`/`D2`, `D0` BOOT excluded, `Select+Start` disambiguated), and `NessoMenu.h` (360°-rotated header + Menu); all 16 host suites + target ESP32-S3/C6 `arduino-cli` builds **PASS** | Bench hardware (`1.3.0` / `1.3.2`) untouched; bounded install, physical acceptance, and Feather measured battery runtime remain |
| All device apps | Per-app build/install/live matrix, revision records and labelled animated documentation | No universal launcher/all-project port established; other catalogue apps require separate capability assessment |
| Audio + power | Delivered portable volatile `SoundWake.h` (adaptive floor, debounce, persona timing, speaker echo holdoff) and live-verified `ES7210` volatile loudness on Tab5 `0.2.0` | Qualify remaining board mics/speakers and whole-device sleep/runtime current before making battery claims |
| Deployment tooling | Qualify each real device adapter independently | Runner/offline tests do not prove live flashing; preserve original images, bounded writes and explicit device ownership |

The shared status row, exposed-button/touch language, native smooth rendering and distinct personalities remain requirements for maintained ports. BOOT/RESET are recovery only. Unavailable hardware must remain explicit. Keep camera media and private recovery data out of public documentation.

## Sound wakes the character and shapes its expressions

Shared controls are also a current family migration: see the [button and touch standard](CONTROLS.md) and [current/target matrices](../README.md). Replace BOOT-based play gestures, unify Menu/Back/Performance roles and preserve each app's direct interactions through versioned, tested updates.

Owner request: all devices should have a path to waking on sound and making expressive eyes in response to microphone input, with speaker reactions where supported.

1. **Qualify audio per board.** Identify the actual microphone, codec, speaker/amplifier and input/output wiring. Record absent hardware and required add-ons. Test capture and playback separately before combining them.
2. **Wake from quiet idle.** Detect a meaningful rise above background noise, with adjustable sensitivity, debounce and a cooldown. The eyes become alert, then settle gradually when the room becomes quiet. Preserve the owner's always-visible, dim/less-active preference on current Eyes builds; sound wake initially means waking the character from quiet idle, not blanking the screen.
3. **Expressive listening.** Map measured loudness, onset and rhythm to smooth eye opening, blinks, pupil movement and expression intensity. Keep each personality's timing distinct. A sudden sound can produce surprise; sustained sound can hold an attentive expression. These are character responses, not claims about a speaker's identity or emotional state.
4. **Quiet optional replies.** Add short, volume-limited speaker reactions and a mute control. Prevent the toy's own speaker from repeatedly triggering its microphone reaction through suitable suppression/echo handling and cooldowns. Preserve responsive touch, camera tracking and animation.
5. **Low-power acoustic wake.** Separately investigate whether each board can capture/detect sound while the main processor sleeps. Only enable supported wake paths; measure whole-device current, wake latency, missed triggers and false wakes before making runtime claims. An active microphone/codec can offset sleep savings.

Process sound locally without recording or uploading it by default. Sound direction requires suitable microphone geometry and a tested algorithm; never invent a direction from loudness alone. Speech recognition and wake words are separate optional future work.

## Coverage and first checks

| Device/project | Roadmap obligation |
| --- | --- |
| CrowPanel P4 | Qualify onboard audio capture/playback and interaction with display/camera; integrate sound with Eyes and later Copy-Face. |
| Waveshare 4.2 RLCD | Qualify microphone/codec/speaker path and reflective-display power tradeoffs; add expressive listening without assuming backlight controls. |
| Waveshare 1.85C touch/speaker | Preserve existing quiet reaction-sound work; qualify microphone input and speaker feedback suppression separately. |
| Feather family, including Curious/Dreamy/Cheeky | Audit the actual assembly; document microphone/speaker add-ons where needed. Keep current controller behavior and distinct personalities. |
| Nesso N1 | Audit audio hardware and driver availability; implement only verified capabilities or document add-ons. |
| Copy-Face | Combine camera-derived gaze/mouth with sound-triggered alertness; define priorities so audio does not overwrite mouth copying or cause jitter. |
| Future devices | Include audio presence, capture/playback status and possible wake mechanisms in enrollment. |

Each device tracks **hardware available → driver tested → behavior built → installed/live checks → owner observation** independently. Audio absence must not break other app features. Device chats retain exclusive hardware ownership; roadmap work does not interrupt a firmware write or override a pending hardware handoff.

## Battery indication — current follow-up

The owner reports batteries newly connected to CrowPanel and RLCD on 2026-11-17. Their device owners must verify live battery sensing, not infer it from physical connection. Use gauge percentage if genuinely supported, measured voltage otherwise, or `--` if unavailable. Report charging only from a verified hardware signal. Distinguish board battery from any companion's battery. Keep the default-visible header and performance-mode rules.

Compare readings before/after a safe USB-power transition when practical, and check stale/failed readings without blocking animation. A physical battery is not evidence that a gauge or a usable ADC measurement circuit exists. Any missing sensing hardware is a documented limitation, not a fabricated percentage.

## Revision history

- 2026-11-17: added the full unfinished-work backlog, Tab5, UNO Q TFT and Camera Eye stopping priorities; separated installed features from pending qualification.

- 2026-11-17: added family-wide sound wake, expressive microphone response, optional quiet playback, measured low-power investigation, device coverage, and battery-indicator verification follow-up.

- 2026-12-03: added Retro Mini frozen `07`/`08` STEP baseline, dated `2026-12-03` owner seating/button report on `08`, CAD-only interchangeable `modular-covers-v0.1` exports, and integration-gated `accessories-v0.1` Zone R layout/datum.
