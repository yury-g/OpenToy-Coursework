# Retro Mini accessory integration

December 3, 2026: Suite **0.2.9 candidate** (uninstalled source/host-tested/target-compiled candidate superseding `0.2.8` `ccc09e2-O3`, where live IMU/BMP390 discovery and 60 s stationary tilt passed while opt-in `DA7280` `haptic low` configuration rejected before output with `cfg=0 err=1`). Coordinator records actual installed state separately; the verified performance baseline remains experimental Suite 0.2.6. This stage does not complete the [remaining animation performance work](RENDER-PERFORMANCE.md).

| Sensors page — host simulation | Controls page — host simulation |
|---|---|
| ![Host simulation of sensor diagnostics](images/accessory-sensors-0.png) | ![Host simulation of optional tilt and haptic controls](images/accessory-sensors-1.png) |

These native 400×300 renders use absent/mock devices; they are not photographs or live readings. From the suite menu, X opens the three-page Sensors/Controls/About view. Left/right changes page, up/down selects a control, A sets it, and B/X returns. Tilt and haptics default off.

## Identification and wiring boundary

The existing serialized I²C bus uses GPIO 13 SDA / GPIO 14 SCL at 100 kHz, with bounded transactions and both controllers still sampled. The Qwiic accessories require 3.3 V logic/power; no physical rail measurement is claimed. No broad register scan, arbitrary writes or bus reset is used.

| Candidate | Documented ID check | Current physical evidence |
|---|---|---|
| Adafruit #4503 LSM6DS3TR-C | 0x6A/0x6B, WHO_AM_I 0x0F=0x6A | Purchasing-guide candidate; live ID and installed PCB revision pending |
| Bosch BMP390 / BMP388 | 0x77/0x76, CHIP_ID 0x00=0x60/0x50 | Pressure module identity unresolved; unknown IDs remain unconfigured |
| SparkFun ROB-17590 DA7280 | 0x4A, CHIP_REV 0x00=0xBA | Owner confirms factory-attached SparkFun motor; live electronic ID pending |

An electronic ID plus the guide supports a compatible-chip identification, not an independently observed breakout SKU/revision. Unknown or stale data is explicit. Pressure is hPa, temperatures are sensor-die °C, acceleration is g and gyro rate is degrees/s; altitude and calibrated room temperature are not inferred. Battery presence, charge state and percentage remain unknown.

## Controls and bounded output

Tilt uses a stable gravity reference, filtering, hysteresis and explicit recenter/orientation. A moved physical stick wins per axis; release is debounced. Absolute eye gaze blends during handoff; Gallery speed/zoom and Vibes parameters retain their values at neutral. Menu and browse selection do not use tilt. Missing/stale IMU data becomes neutral. See the [suite controls and commissioning protocol](../firmware/RlcdSuite/README.md) for supported app modes and exact commands.

Haptics use a readback-verified finite waveform-memory sequence, with autonomous completion, conservative drive settings, cooldown and explicit stop/fault handling. Unbounded direct-register continuous drive is not used. Default off performs passive ID/status reads only. Live output remains gated on actual identification and the documented factory-motor configuration; a passed host model is not tactile or electrical bench evidence.

## Reproduction and evidence

Run `python3 projects/waveshare-rlcd-4.2/tools/check.py`, the accessory/suite sanitizer tests, and the native suite preview self-test before building through `tools/build_rlcd_suite.py --opt O3 --revision <source>-O3`. Keep build output and device recovery outside Git. Original renderer/core/WASM dependencies are unchanged. The [source/license record](../firmware/RlcdSuite/THIRD-PARTY.md) links primary chip/motor datasheets and the immutable Bosch compensation source with its retained BSD notice.

Host tests cover wrong-ID zero writes, short reads/backoff/stale/reconnect, compensation, per-axis handoff and actual eye-position continuity, stationary noise, vibration masking, finite pulse decoding with host polling stopped, configuration/memory readback faults, passive partial-read errors and worst-case telemetry capacity. The ordinary O3 target builds. Actual IDs, readings, stationary tilt drift, peripheral/display overhead, physical controls, optical quality and tactile behavior remain separate commissioning gates.
