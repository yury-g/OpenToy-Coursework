# Heartbeat Up · Nesso N1

Feel one heartbeat across two motors. The SparkFun haptic starts the beat and the Modulino Vibro follows a quarter second later at the default speed. Press **A or B** to pause and wake the screen. Swipe up or down on a number, then **tap the hearts** to play again.

**Version 1.2.0 · December 15, 2026** · Installed over USB and verified by full application readback. Both motors were felt during the paired bench test. The installed loop then confirmed both hit counters, a serial pause, touchscreen identification and playback resumption. Front button behavior, favorite persistence and battery-only runtime still need hands-on checks.

![Renderer simulation with the Hub disconnected](preview.png)

*Earlier 1.1.0 host simulation of the direct layout. In paired mode the display is available while paused.*

## Tune and save

With the screen awake, tap a number to select it or drag vertically to change it. An optional direct knob changes the selected number. Press its shaft to cycle through speed, intensity and fade.

| Control | Effect | Initial setting |
| --- | --- | --- |
| Speed | 40–160 BPM, in steps of 2 | 72 BPM or 1.20 beats/s |
| Intensity | 0–100%, in steps of 5. Zero silences both motors | 65% |
| Fade | 40–500 ms, in steps of 20 | 180 ms |
| Paired playback | A or B pauses. Tap the hearts to resume | Playing after startup |
| Direct playback | Tap the hearts to pause or resume | Playing |
| Yellow front button A with screen awake | Click to save one favorite. Hold for 0.9 s to recall it. Startup loads that favorite | No preset required |
| Tap the header or click B with screen awake | Open the battery page. Tap again to return | Main view |
| Hold B for 0.9 s | Hide or restore the status header for this session | Visible |

At 72 BPM each cycle lasts about 833 ms. The first hit starts at 0 ms and the second at 250 ms. Each pulse rises over 20 ms and decays in steps. The first pulse ends at least 45 ms before the second begins. At high speeds the engine shortens long fades to preserve a quiet interval. The numbers show the requested settings. Intensity describes a control level and does not measure force.

## Two motors on a SparkFun Qwiic Mux

Power down before changing cables. Connect the Nesso to a main socket on the mux at 0x70. Use these two numbered outputs.

| Port | Module | Address | Role |
| --- | --- | --- | --- |
| 7 | [SparkFun Qwiic Haptic Driver](https://learn.sparkfun.com/tutorials/qwiic-haptic-driver-da7280-hookup-guide/all) with its stock actuator | 0x4A | First hit |
| 0 | Modulino Vibro | 0x38 | Second hit |

The touchscreen and Vibro both answer at 0x38. The mux can disconnect the Vibro, but the touchscreen stays upstream. **The screen goes dark during paired playback** because the app holds the display and touch controller in reset. Before each Vibro command the app checks for silence at 0x38 with the mux closed and reads the Vibro identifier on port 0. It makes no address changes.

On pause the app stops the [DA7280](https://www.renesas.com/en/document/dst/da7280-datasheet), restores its configuration, closes the mux and restarts the display through a software reset. The three settings carry over. Wait for the screen before tuning. If the app reports a mux error, check the two ports with power off. Stop playback before disconnecting the mux or uploading firmware. The DA7280 holds its drive level until stopped.

USB serial at 115200 accepts newline-terminated `status`, `pause` and `play`. Use `scan` while paused. Paired `lub` and `dub` count acknowledged pulse starts. Fault codes 1–4 indicate setup, button read, output and shutdown failures respectively.

## One motor with a separate address

Power down to rewire. Connect **Nesso Qwiic → Modulino Knob → Modulino Vibro** using the spare Qwiic socket on the knob. No Hub is needed. Use one knob at 0x3A or 0x3B.

**Check motor addresses before use.** The [Nesso touchscreen](https://docs.arduino.cc/resources/datasheets/TPX00227-datasheet.pdf#page=20) is upstream at 7-bit address 0x38. [Arduino’s AddressChanger](https://github.com/arduino-libraries/Arduino_Modulino/blob/main/examples/Utilities/AddressChanger/AddressChanger.ino) lists the Vibro at that address too. A Hub downstream of the Nesso cannot isolate its touchscreen from a selected channel.

- On a separate, conflict-free 3.3 V I²C controller, verify the Vibro alone. If needed, use Arduino’s AddressChanger there to assign 0x30, then power-cycle and verify. Leave the Nesso disconnected during address changes.
- Direct mode checks for Vibro pinstrap 0x70 at 0x30, 0x31 and 0x1D. Direct mode never sends motor commands to 0x38. A failed touchscreen ID check disables touch input and shows a warning.
- Direct mode retries discovery and counts acknowledged nonzero commands for each part of the beat. Confirm by feel before treating either as a working motor.

## Power experiment

Tap the battery. On USB the display reports signed battery current and the magnitude of power passing through the cell. Positive current charges the cell. The USB supply can also run the electronics directly. A USB power meter is needed to measure total input.

Unplug USB and leave the settings unchanged for at least 20 seconds. Pause and tap the battery. In paired mode the “Last play” line shows the previous playback sample or its estimated remaining time. The large numbers describe the awake screen. The first estimate appears after ten discharge samples. Power in mW equals volts times absolute current in mA. Approximate hours left equal nominal capacity in mAh times estimated charge fraction divided by rolling mean discharge in mA.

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
