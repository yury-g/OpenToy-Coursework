# Optional SD storage — offline content, recordings and app delivery

Planned **2026-12-03**. No new SD driver, recorder or card updater has been installed or qualified. Apps must still start and play without a card. Keep small settings and built-in examples on the device; a card adds removable capacity and portability, not extra RAM or faster rendering.

## What a card could unlock

| Question | Possible OpenToy feature |
| --- | --- |
| Can the camera keep a whole day's pictures? | A removable ditherCam album, time-lapse stills, and export to a computer without an account. Preserve today's internal-flash photo path. |
| Can one toy carry a whole visual reference library? | Image collections, provenance, palettes, fonts and locally browsable technique examples. Procedural effects keep their algorithms; only larger assets need a card. |
| Can a gesture become something to replay? | Timestamped joystick/IMU recordings, game input replays and motion-driven animation. Store app version, seed, units and dropped-sample counts so replay is interpretable. |
| What happened over a day rather than a few seconds? | Opt-in temperature/pressure trends, battery/runtime experiments and motion sessions. Summaries stay small; raw traces are optional. |
| Can sounds travel with the toy? | Local sound packs and, on separately qualified microphone devices, explicit user-started audio recording. No automatic microphone or camera recording. |
| Can the card act like a cartridge? | A browsable content pack first; later, a board-matched offline firmware installer. These are different mechanisms, described below. |

Local-first means no account or internet required, no automatic upload, clear recording indicators, and ordinary exportable files. Offer start/stop, available space, export/delete and safe-eject controls. A removable card is not inherently encrypted or private from someone who can read it.

## Worked storage examples

These are **arithmetic scenarios, not device measurements or achieved sampling rates**. Decimal MB/GB; no filesystem/container overhead or compression. Formula: bytes per record × records per second × duration. Actual formats, sensor rates and sustained writes must be measured.

| Hypothetical recording | Assumption | Storage |
| --- | --- | --- |
| Environmental trend | 32-byte record at 1 Hz | 2.76 MB/day |
| Six-axis motion | 24-byte record including timestamp/flags at 200 Hz | 17.28 MB/hour |
| Mono audio | 16,000 samples/s × 16 bits | 115.2 MB/hour |
| Camera time-lapse | One uncompressed 600 × 450 8-bit still/minute | 388.8 MB/day; JPEG size depends on the scene/encoder |
| Native RLCD frame recording | 400 × 300 packed 1-bit frames at 30 fps | 1.62 GB/hour; a capacity illustration, not a promised video feature |

The contrast matters: daily sensor summaries need little space; long raw motion/audio/image sessions quickly exceed a small internal-flash allocation. Recording inputs/seeds can be far smaller than saving every rendered frame. SD capacity does not establish sampling accuracy, write latency, CPU headroom or attainable camera/display frame rate.

## Content card versus program card

1. **Content pack:** The existing OpenToy app reads images, sounds and data from the card. Provide a manifest with format version, app compatibility, credits and checksums. Validate file bounds and fall back to built-in content if the card is absent, wrong or unreadable. This is the first pilot.
2. **Offline firmware install:** An already installed ESP32 updater reads a matching application image from SD, validates it, writes internal application flash and reboots. This is not ordinary native execution of arbitrary firmware straight from SD. Show the target/version and require an explicit install choice; insertion alone should not overwrite firmware. Reuse the validation, inactive-slot, recovery and rollback qualification in [OTA readiness](OTA-READINESS.md); SD is a different transport, not permission to skip those checks. Credentials/private images stay out of public packs.
3. **Whole-system boot on a future Raspberry Pi:** A separate platform track. The owner has a Pi to identify; exact model, screen interface, boot media and existing card contents are pending. Check the model's supported boot path before preparing an OS/app image, preserve its existing data, then qualify a local OpenToy launcher. Do not assume a bare ESP32 and a Linux Pi use the same installer or binary.

Espressif supplies an [SD update example](https://github.com/espressif/arduino-esp32/blob/master/libraries/Update/examples/SD_Update/SD_Update.ino); its [ESP32-S3 startup documentation](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-guides/startup.html) explains the internal-flash application boot process. These establish upstream mechanisms, not readiness of any installed OpenToy build. A script/interpreter-based cartridge would be another future runtime, not an existing feature.

The [browser content-pack pilot](LOCAL-CONTENT-PACK-PILOT.md) is a proposed off-hardware precursor: bounded user-selected grayscale stills and provenance, no upload, no card driver. Its implementation waits for the active performance review and shared-worker release.

## Qualification and work order

- **Inventory first:** Record actual board revision, which physical socket is used, card-detect support, bus/pins/conflicts, driver/filesystem, supported card types and tested card. The [RLCD](../hardware/waveshare-rlcd/README.md) and [XIAO/Sense/Expansion Base](../hardware/xiao/README.md) references document slots; ditherCam has multiple boards, so a slot is not automatically shared storage. Audit remaining [family devices](../hardware/README.md) individually; physical presence does not prove firmware support.
- **Protect animation:** Bounded buffers, batched background writes, explicit overflow policy and dropped-sample counters. Measure worst write stalls while display/input/audio run. Logging must not introduce flicker or undermine the 12 fps moving-visual floor / 24–30 fps target. If storage cannot keep up, reduce recording or stop it visibly rather than silently stall play.
- **Failure tests:** No card, unsupported/full/read-only card, corrupt file, removal, interrupted writes and restart recovery. Never silently format a card. Close/flush and provide safe removal; no claim of lossless power-fail recording without measured recovery tests. Pin actual filesystem/card support per target rather than promising universal FAT/exFAT compatibility.
- **First pilot after the active rendering fix:** Read-only Dither Gallery content pack on one enrolled RLCD, then an opt-in sensor log with measured sustained throughput. Later ditherCam album/time-lapse work follows its separate USB enrollment. Card-updater qualification and Raspberry Pi enrollment remain later tracks.
- **Enclosure dependency:** Preserve card insertion/ejection and finger access, with accessible cable routes and covers. Include socket/card protrusion in modular mount keepouts; no carrier should trap a card or require pulling a live board out to eject it.

Manufacturer references checked **2026-12-03**: [Waveshare RLCD documentation](https://docs.waveshare.com/ESP32-S3-RLCD-4.2) and [Seeed Sense microSD guide](https://wiki.seeedstudio.com/xiao_esp32s3_sense_filesystem/). Preserve dated source links and refresh them when enrolling hardware. This roadmap does not format cards, enable recording, flash firmware or resume parked devices.
