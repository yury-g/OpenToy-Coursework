# Heartbeat Up · Nesso N1

Tune a two-part vibration with three knobs or the touchscreen. The first heart pulses on A. The second answers on B at lower power. Both hearts animate even without motors.

**Version 1.0.0 · December 15, 2026** — Installed on a Nesso N1 over USB. USB telemetry confirmed startup, frame updates, a touchscreen pause and battery readings. The physical Hub did not respond on that run. Knob movement, vibration, touch adjustment, favorite recall and battery-only runtime still need a bench check.

![Renderer simulation with the Hub disconnected](preview.png)

*Host simulation at the initial settings. The small bars beneath A and B show commanded output only when the app recognizes a motor.*

## Tune and save

| Control | Effect | Initial setting |
| --- | --- | --- |
| First knob or swipe vertically from the BPM number | 40–160 BPM, in steps of 2 | 72 BPM or 1.20 beats/s |
| Second knob or swipe from intensity | 0–100%, in steps of 5. Zero silences both motors | 65% |
| Third knob or swipe from fade | 40–500 ms, in steps of 20 | 180 ms |
| Tap the hearts | Pause or resume both pulses | Playing |
| Yellow front button A | Click to save one favorite. Hold for 0.9 s to recall it. Startup loads that favorite | No preset required |
| Tap the header or click B | Open the battery page. Tap again to return | Main view |
| Hold B for 0.9 s | Hide or restore the status header for this session | Visible |

At 72 BPM each cycle lasts about 833 ms. A starts at 0 ms and B at 250 ms. Each pulse rises over 20 ms and decays in steps. B has a shorter tail. At high speeds the engine shortens long fades to preserve a quiet interval. The numbers show the requested settings. Intensity describes a control level and does not measure force.

## Connections

Power down to rewire. Connect the Nesso **Qwiic** socket to an unnumbered socket centered on a short edge of the [Modulino Hub](https://docs.arduino.cc/resources/datasheets/ABX00100-datasheet.pdf#page=8). The Hub contains the multiplexer. Give each accessory its own numbered port. The app assigns roles in ascending port order within each type. For example, use 0, 1, 2 for speed, intensity and fade, then 3 and 4 for A and B.

**Check motor addresses before use.** The [Nesso touchscreen](https://docs.arduino.cc/resources/datasheets/TPX00227-datasheet.pdf#page=20) is upstream at 7-bit address 0x38. [Arduino’s AddressChanger](https://github.com/arduino-libraries/Arduino_Modulino/blob/main/examples/Utilities/AddressChanger/AddressChanger.ino) lists the Vibro at that address too. The Hub isolates downstream devices from one another but cannot isolate the touchscreen from a selected channel.

- On a separate, conflict-free 3.3 V I²C controller, verify each Vibro separately. If needed, use Arduino’s AddressChanger there to assign 0x30 and 0x31, then power-cycle and verify. Leave the Nesso disconnected during address changes.
- The app checks for Vibro pinstrap 0x70 at 0x30, 0x31 and 0x1D. It never sends motor commands to 0x38. Knobs use 0x3A or 0x3B. Use a single Hub in the range 0x70–0x77.
- Missing hardware triggers automatic retries. Serial at 115200 accepts **status** and **scan** with a newline. A and B count acknowledged nonzero motor commands. Confirm by feel before treating either as a working motor.

## Power experiment

Tap the battery. On USB the display reports signed battery current and the magnitude of power passing through the cell. Positive current charges the cell. The USB supply can also run the electronics directly. A USB power meter is needed to measure total input.

Unplug USB and leave the settings unchanged for at least 20 seconds. Compare running and paused values. The first estimate appears after ten discharge samples. Power in mW equals volts times absolute current in mA. Approximate hours left equal nominal capacity in mAh times estimated charge fraction divided by rolling mean discharge in mA.

The [Nesso specification](https://docs.arduino.cc/resources/datasheets/TPX00227-datasheet.pdf#page=7) gives 250 mAh. The bench [BQ27220](https://www.ti.com/lit/ug/sluubd4a/sluubd4a.pdf) reported a 3,000 mAh design capacity. The app reads voltage and current, uses the M5Unified voltage-based approximation for percentage and ignores the inconsistent capacity. Load sag, cell age and charging affect the estimate.

## Build and test

From this directory with Arduino-ESP32 3.3.10, M5Unified 0.2.18 and M5GFX 0.2.25 installed, run the following commands.

```sh
arduino-cli compile --fqbn esp32:esp32:arduino_nesso_n1:PartitionScheme=app3M_fat9M_16MB firmware/HeartbeatUp
for f in tests/*.cpp; do
  c++ -std=c++14 -O2 -Wall -Wextra -Werror "$f" -o /tmp/heartbeat-test && /tmp/heartbeat-test || exit 1
done
```

See the [Nesso guide](../README.md#build-and-load) for device identification and backup. This is a standalone USB app without OTA. The host tests cover timing, simulated bus routing, disconnects and battery calculations.
