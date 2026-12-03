# Retro Mini accessory integration

December 3, 2026: **Suite 0.2.9 is installed and USB-tested**, source `057a8a2-O3`. Optional tilt and haptics default off. Sensor readings, stationary tilt and one bounded haptic sequence passed electronic checks. Physical control feel, optical quality and tactile strength remain unobserved. Several animation modes still miss the [12 FPS minimum](RENDER-PERFORMANCE.md).

| Sensors page — host simulation | Controls page — host simulation |
|---|---|
| ![Host simulation of sensor diagnostics](images/accessory-sensors-0.png) | ![Host simulation of optional tilt and haptic controls](images/accessory-sensors-1.png) |

These native 400×300 renders use absent/mock devices; they are not photographs or live readings. From the suite menu, X opens Sensors/Controls/About. Left/right changes page, up/down selects a control, A sets it, and B/X returns. The right joystick retains left/right speed and up/down pre-dither zoom in Gallery; the other joystick selects examples and algorithms.

## Installed identity and live readings

The serialized I²C bus uses GPIO 13 SDA / GPIO 14 SCL at 100 kHz; both existing controllers remain sampled. The host Qwiic path is specified for 3.3 V logic/power. An independent rail measurement has not been made. Discovery uses documented ID reads, with no broad register scan or unknown-chip configuration.

| Device | Read-ID / configuration evidence | Final-build samples |
|---|---|---|
| ST IMU compatible with guide LSM6DS3TR-C | Address `0x6A`, WHO_AM_I `0x6A`; configured | Motion age 0–20 ms, zero reported errors; die temperature 21.9–22.1°C, explicitly unavailable in 4/134 snapshots |
| Bosch BMP390 | Address `0x77`, CHIP_ID `0x60`; configured | 1018.3–1018.4 hPa, die temperature 24.6–24.7°C; age 10–190 ms, zero reported errors |
| DA7280 haptic driver | Address `0x4A`, CHIP_REV `0xBA`; configuration/readback accepted | One requested 20/127, 60 ms finite sequence counted; inactive afterward, no pending stop, reported fault or error |

Electronic IDs establish chip compatibility, not a visually verified breakout SKU/revision. The owner confirms the factory-attached SparkFun motor. Exact board revisions, connector placement and mounting axes remain unverified. Sensor-die temperatures are not calibrated ambient air readings; altitude is not inferred. Battery-node voltage is displayed when valid; battery presence, percentage and charging/discharging state remain explicitly unknown.

## Controls and bounded output

Tilt uses a stable gravity reference, filtering, hysteresis and explicit recenter/orientation. A moved physical stick wins per axis; release is debounced. Absolute eye gaze blends during handoff. Gallery speed/zoom and Vibes continuous parameters retain their values at neutral. Menu/browse selection and discrete Lenticular MODE do not use tilt. Physical selection polls suppress synthetic edits until the selected parameter is known. Missing/stale IMU data becomes neutral.

Haptics use a readback-verified finite waveform-memory sequence, conservative drive settings, cooldown, vibration masking and stop/fault handling. Default off performs passive ID/status reads only. Optional Low feedback is connected to menu selection, Gallery/Vibes actions, Eyes reactions and selected RoadChase events. These event hooks passed host tests; their physical feel has not been observed. Configuration preserves reserved bits, uses non-driving standby while loading memory and repeated START for DA7280 reads. Failed configuration remains a hard output gate with the first failed register shown in diagnostics. See [commands, thresholds and rated settings](../firmware/RlcdSuite/README.md).

## Acceptance and limits

The [sanitized final-build measurements](accessories/057a8a2-o3-summary.json) separate installation, live electronic checks and unresolved physical checks:

- Exact app image: 755,424 bytes, SHA-256 `777cdff600ac9754f6347a06142c034523f74962bc64b7d4fe14fee115df48a9`. App readback, sector padding and every byte outside the written sectors passed. Previous apps and original recovery remain preserved privately.
- Sixty seconds of resting tilt produced no Gallery parameter drift or axis activation. All 134 final-build health snapshots passed motion/pressure freshness, both controllers, audio readiness and internal-render-buffer checks. Three Sensors modal pages completed transfers, and all four apps switched successfully through synthetic commands.
- The first qualified haptic test requested one short sequence. USB status confirmed one pulse count, inactive output, no pending stop/fault/error, and no later retrigger or parameter drift. Output was returned off. This is not an oscilloscope measurement or tactile observation.
- Host ASan/UBSan tests cover wrong-ID zero writes, compensation, stale/disconnect/reconnect, per-axis handoff, same-poll selection isolation, actual eye-position continuity, pulse bounds with polling stopped, memory/configuration faults, diagnostics capacity, sparse app events, transition stop and Off suppression. Deliberate physical tilt/stick handoff and physical unplug/replug remain untested.
- Gallery/Vibes renderer and WASM dependencies are unchanged; the existing browser gate remains applicable. Native preview checks passed separately. No panel-facing camera evidence was available.

Approximately 12-second, low-query windows measured completed changed-content submissions. Sensors were polled in both columns; the comparison isolates optional tilt processing. Small differences are not a proven speed gain.

| Scene / state | Tilt off | Tilt on |
|---|---:|---:|
| Gallery Plasma / Bayer4 / 1× | 10.62 FPS | 10.65 FPS |
| Vibes Lissajous / Bayer4 / Live | 12.13 FPS | 12.15 FPS |
| RoadChase title screen | 24.95 FPS | 25.05 FPS |

Plasma remains below 12; Lissajous only narrowly meets it in these windows. The RoadChase title result does not qualify every gameplay scene. The maximum reported input-poll gap was 19 ms; this is not input-to-photon latency. These counters do not establish optical cadence or eliminate the owner's gradient/dither flicker observation.

## Reproduction and history

Check out source `057a8a2eaa59d3dcc290d064d63e5d1e9d165dfb`, run `python3 projects/waveshare-rlcd-4.2/tools/check.py` and the accessory/suite sanitizer tests, then build with `tools/build_rlcd_suite.py --opt O3 --revision 057a8a2-O3 --build-path <outside-checkout>`. Use the qualified app-only USB procedure in the [device guide](../README.md#build-and-recovery); there is no generic board-flashing or OTA qualification. Build images contain private enrollment material and are not distributed here. After installation, use `status`, `sensors`, `modal sensors 0..2`, `tilt on/recenter/off` and the bounded haptic commands documented in the suite guide. Commission with output off, validate IDs/configuration, then request a single conservative pulse only after the factory actuator/rating gate.

Suite 0.2.7 was discovery-only with tilt off. Independent review found a same-poll Vibes parameter-selection leak (6/60 trials); 0.2.8 reduced the unchanged reproducer to 0/60 and passed stationary tilt. Its haptic configuration was rejected before any pulse; [that failure and its measurements are retained](accessories/ccc09e2-o3-summary.json). Configuration now passes after protocol alignment, but the original failing register and single causal change were not established. Source attribution, primary datasheets and the retained Bosch BSD notice are in [THIRD-PARTY.md](../firmware/RlcdSuite/THIRD-PARTY.md).

Remaining work: meet 12 FPS across continuous studies, pursue 24–30 where feasible, qualify physical gradient/flicker behavior, confirm physical controls/mount axes/connector fit and tactile/acoustic behavior, and qualify battery state sensing. Other device families are not claimed updated by this RLCD stage.
