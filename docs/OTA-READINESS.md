# OTA updates — preparation and hardware qualification

Prepared **2026-12-03**. Status: **roadmap and bench procedure ready; new family-wide OTA implementation and hardware qualification pending**. This page does not enable a radio, change a partition table, or authorize a flash.

Goal: iterate without swapping USB cables, while keeping a recoverable working build. Start with one ESP32-S3 board, prove recovery, then qualify each device separately.

## What already exists

| Evidence | What it establishes | What it does not establish |
| --- | --- | --- |
| [October 1 bench record](TEST-RESULTS.md) | Complete authenticated BLE updates and deliberately unconfirmed-boot rollback on two historical ESP32-S3 boards; measured transfer/reconnect roughly 65–230 seconds, excluding compilation | Readiness of today's Feather, Nesso, RLCD, 1.47B, or other builds |
| [Protocol 1](PROTOCOL.md#update-protocol1) | Nonce/HMAC authentication, size/hash and image-bounds checks, inactive-slot staging, explicit reboot, deferred validation; disconnect restarts from byte zero | Wi-Fi transport, signed public release images, resume across disconnect, or secure boot |
| [Recovery guide](RECOVERY.md) | Historical two-slot layout and preserved USB recovery procedures | A partition layout safe to copy to another board |
| [1.47B suite](../projects/waveshare-1.47b/README.md) and [installation record](../projects/waveshare-1.47b/RESULT.md) | Current suite has wireless disabled; installation preserved the existing bootloader and partition table | OTA support merely because a build-menu partition option mentions OTA |

The historical updater embeds a device-specific shared secret in its image. **Do not publish those binaries.** Preserve its source and negative-test cases as references. Public release design must separate per-device credentials from reproducible application images, with a reviewed provisioning and authentication method.

## Proposed first implementation

Use Wi-Fi for local development transfers, with update mode explicitly enabled and wireless disabled again when leaving it. Keep the existing BLE route as a historical reference, not a second simultaneous implementation. Transport speed and battery cost remain measurements to collect.

```mermaid
flowchart LR
  A[Identify board and current build] --> B[Authenticate and validate target]
  B --> C[Write inactive application slot]
  C --> D[Verify complete image]
  D --> E[Boot pending candidate]
  E --> F{Startup checks pass?}
  F -->|Yes| G[Confirm new build]
  F -->|No| H[Rollback to last valid build]
```

- Bind updates to the exact board/revision, flash layout, application compatibility and image digest. Reject wrong targets, oversized or malformed images and unauthorized requests before activation. Hashes detect corruption; authentication must establish who may update.
- Require two sufficiently large application slots and OTA metadata, with rollback actually enabled in the installed bootloader. Verify installed configuration rather than inferring it from source or Arduino menu settings.
- Keep normal updates application-only. Any initial bootloader/partition migration is a separate USB enrollment step with a verified backup and device-specific procedure. Do not automatically migrate partitions over OTA.
- Confirm a candidate only after bounded startup checks for its display, app loop, required peripherals and update/recovery interface. A watchdog must reset a stuck pending candidate; a timeout in a blocked loop is not enough. Define optional-peripheral failures separately so an unplugged optional controller does not reject every update.
- Show the selected target, current/new version, transfer state, reboot/reconnect, and confirmed or rolled-back result. Loss of the connection is never success. Confirm with the device's running build/hash after reconnect.
- Use transient update mode, a bounded timeout, and an app-independent entry path available in every participating suite build. Network credentials, keys, raw identifiers and recovery images stay private. Do not enable irreversible eFuse/security changes as incidental setup.
- First implementation restarts interrupted transfers from zero. Add resumable transfers only if measurements justify the extra state and tests.

## Device qualification queue

No row below is newly OTA-qualified. A controller/screen simulator cannot prove bootloader recovery.

| Target | Preparation / next check | Hardware state for this track |
| --- | --- | --- |
| Waveshare 1.47B — proposed pilot | Audit actual flash map and bootloader; integrate update mode without breaking six-app navigation or the board-specific BOOT exception | Pending; no OTA install requested |
| Waveshare 4.2 RLCD / Retro Mini | Audit current app and partitions with its exclusive device owner; preserve RoadChase, SketchToy and other app recovery paths; verify controllers/display/audio after an update | Pending; coordinate with active app work |
| Feather / XIAO ESP32-S3 | Distinguish historical BLE builds from current app suites; check flash capacity and spare-slot image budget per board | Pending per build/device |
| Nesso ESP32-C6 | Qualify its own core, bootloader, partition layout and drivers; do not transplant S3 images | Pending |
| Waveshare 1.69 / 1.85C | Qualify each exact panel/board revision and current firmware separately | Pending; parked devices stay parked |
| CrowPanel / Tab5 ESP32-P4 | Establish each board's Wi-Fi companion/transport and recovery path; do not assume an S3 updater applies | Pending; parked devices stay parked |
| UNO Q | Separate Linux/MCU update architecture and recovery assessment | Separate track; not an ESP32 OTA target |

## Bench checklist

Copy [OTA-BENCH-RECORD.md](OTA-BENCH-RECORD.md) into a dated private session record before hardware work. Publish a sanitized summary afterward. Never fill a pass from source inspection alone.

| Test | Required result / evidence |
| --- | --- |
| Enrollment and USB recovery | Exact board identity; flash/partition dump and bootloader settings checked; private backup/hash; matching known-good firmware restored by USB and booted before fault injection |
| Normal A → B → A | Both slots exercised; device confirms expected build/hash after each reboot; persistent settings preserved |
| Wrong board, oversized image, wrong authentication | Rejected; current application remains selected and responsive |
| Corrupted, truncated and structurally invalid image | Rejected without hanging; no candidate activation |
| Wi-Fi loss / sender crash / timeout | Incomplete image never activated; running app survives; fresh authenticated retry succeeds |
| Controlled power loss | On a recoverable bench device, test interruption during transfer and activation metadata writes; reboot selects a complete valid image; preserve evidence of the exact interruption point |
| Deliberately failing candidate | Startup failure and watchdog hang cases return to the last valid application; uploader reports rollback, not success |
| Good candidate confirmed | Further cold boots retain it; verify that confirmation is not issued before startup checks |
| Settings and saved data | Compatible settings survive; any migration remains readable by the rollback build or is deferred until confirmation |
| Update-mode lifecycle | Entry/exit/timeout work from every app; radio shuts down as intended; credentials are absent from public images/logs |
| App regression | Correct display/overlays; app switching; required controls/sensors; audio if supported. Record optical/physical checks separately from serial telemetry |
| Repeatability | Proposed pilot gate: 10 consecutive successful updates across both slots, then fault cases and a final normal update. Record all attempts/failures, timing and recovery actions; this is a bench gate, not a reliability guarantee |

Do not perform interruption tests until USB recovery has been demonstrated and the device owner has released the board. App-only rollback does not undo incompatible filesystem/NVS changes or repair a broken bootloader.

## Work packages and acceptance

1. **Ready now:** source-linked current-state audit, this procedure and a reusable evidence record. No device changes.
2. **Implementation pending:** pilot-specific partition/bootloader audit, credential-free release format and authenticated Wi-Fi updater, startup health policy, uploader status and host fault tests. Review before enrollment.
3. **Hardware pending:** coordinate one pilot board; USB enrollment if needed; execute every applicable test above; record failures and fix them before calling it qualified.
4. **Expansion pending:** repeat qualification for each board/build family. An app with larger image size or different startup dependencies can require requalification even on the same board.

## Upstream references

Planning reference checked **2026-12-03**: [Espressif ESP32-S3 OTA documentation](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/system/ota.html). The stable URL can change. During implementation record the exact ESP-IDF/Arduino-core version and matching versioned documentation, installed rollback configuration, slot sizes and actual image size. Upstream API support is not evidence that our installed bootloader has the option enabled.
