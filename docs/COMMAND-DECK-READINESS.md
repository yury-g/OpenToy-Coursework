# Waveshare 7" Retro Command Deck — Interface, Bus & Power Readiness

**Primary Display Target:** Waveshare `ESP32-S3-Touch-LCD-7` PCB `VER1.2` (`SKU 27078`, `800×480` `ST7262` + `GT911`) · [Hardware guide](../hardware/waveshare-7/README.md) · [Schematic PDF](../hardware/waveshare-7/source/ESP32-S3-Touch-LCD-7-Sch.pdf)

> **Status:** Off-device interface architecture and portable [`CommandDeckInput.h`](../shared/opentoy_deck/CommandDeckInput.h) abstraction are host-verified. Enclosure geometry belongs to the mechanical CAD track ([`retro-command-deck`](../projects/3d-printed-designs/retro-command-deck/README.md) once published); physical accessory wiring, servo supply selection, and 3-knob bus assembly remain pending hardware qualification.

---

## 1. Verified Component Envelopes & Interfaces

| Subsystem | Manufacturer Ref | Verified Envelope / Mounting | Electrical Interface & Pull-Ups | Address Notes |
| --- | --- | --- | --- | --- |
| **Main Display (`VER1.2`, SKU `27078`)** | [Waveshare Dimensions](https://docs.waveshare.com/ESP32-S3-Touch-LCD-7#dimensions) & CAD STEP measurement (`ESP32-S3-touch-lcd-7.stp`) | Cover glass `192.96 × 110.76 mm` (`4× R7.89`), VA `154.88 × 86.72 mm`; `TP+LCD 5.00 mm`; **measured STEP total depth `18.40 mm`** (`Y_stp ∈ [-17.60, +0.80]`, driven by vertical rear `HY2.0` headers `H1`, `H3`, `J6`, `J7`, `J8` at `17.60 mm` behind datum — supersedes the schematic-summary `8.50 mm` PDF value); asymmetric rear `4× M3` standoffs (`126.20 × 65.65 mm` span around `106.02 × 73.02 mm` rear PCB) | `Type_C1` (`UART1`), `Type_C2` (`USB`), `SW1`, `K1 RESET`, `K2 BOOT`, `SD1`, `H1 HY2.0-4P` (`1=VCC, 2=GND, 3=D_SDA, 4=D_SCL`), `H2` (`1-2=3V3` / `2-3=5V`) | Onboard `CH422G` (`0x24`, `0x38..0x3B` write space), `GT911` (`0x5D` / `0x14`) |
| **3× Modulino Knob (`ABX00107`)** | [Datasheet p. 9](https://docs.arduino.cc/resources/datasheets/ABX00107-datasheet.pdf#page=9), [Firmware](https://github.com/arduino/node_modulino_firmware) | `41.0 × 25.36 × 1.6 mm` PCB, `4× Ø3.2 mm` mounting holes (`32 × 16 mm` centers) | `JST-SH 1.0 mm` Qwiic **`1=GND, 2=3V3, 3=SDA, 4=SCL`** (`2.0–3.6 V`; strictly `3.3 V`, **swapped power pins vs `H1`**). No I²C pull-ups populated by default | Default 7-bit `0x3B` (`0x76` pinstrap) / `0x3A` (`0x74`), software-readdressable over I²C |
| **Adafruit Mini I²C Gamepad QT (`#5743`)** | [Gamepad QT Downloads](https://learn.adafruit.com/gamepad-qt/downloads) | `50.8 × 22.8 × 14.5 mm` (`2.0" × 0.9" × 0.6"`, CAD STEP `50.80 × 22.86 × 13.07 mm`), `2.5 mm` mounting holes | `STEMMA QT` / `JST-SH` `3.3 V` Qwiic order; onboard **`10 kΩ`** SDA/SCL pull-ups (`seesaw`) | Default `0x50`, solder jumpers `0x50..0x53` |
| **Reserved: SparkFun Qwiic Joystick (`COM-15168`)** | [SparkFun Eagle `.brd` (`192ada42`)](https://github.com/sparkfun/Qwiic_Joystick/blob/master/Hardware/Qwiic%20Joystick_Eagle/Qwiic%20Joystick.brd) | **Full elongated PCB `25.4 × 50.8 mm`** (`1.0" × 2.0"`), **six `Ø3.302 mm` mounting holes** at `x = 2.54 or 22.86 mm`, `y = 2.54, 27.94, or 48.26 mm` in native drawing; joystick `S1` at `(12.70, 12.70)`, dual `±X` Qwiic ports `J1`/`J4` at `y = 38.10 mm` (reserve full board, thumbstick sweep, and plug clearance) | `JST-SH 1.0 mm` `3.3 V` Qwiic order; onboard **`2.2 kΩ`** SDA/SCL pull-ups (cuttable `JP7` jumper is a **future test candidate only**) | Default `0x20` (ATtiny85 EEPROM configurable) |

---

## 2. `H1` / `H2`, `CH422G` Overlap & 3-Knob Topology Comparison

1. **Mandatory `H1 ↔ Qwiic` Polarity Rule (`H2 = 3V3`):**
   - `H1` (`HY2.0-4P`) carries **`1=VCC, 2=GND, 3=D_SDA, 4=D_SCL`**, whereas Qwiic (`JST-SH`) carries **`1=GND, 2=3V3, 3=SDA, 4=SCL`**.
   - Any cable between `H1` and a 3.3 V Qwiic/Modulino chain requires `H2` physically verified on `1–2` (`3V3`) **and** a continuity-verified power-pair crossover adapter (`H1:1 → Qwiic:2`, `H1:2 → Qwiic:1`, `H1:3 → Qwiic:3`, `H1:4 → Qwiic:4`).

2. **Why `TCA9548A` on `H1` Does NOT Isolate `CH422G`:**
   - Per [`CH422DS1_EN.pdf`](https://files.waveshare.com/wiki/common/CH422DS1_EN.pdf), `CH422G` interprets `WR-IO` commands across 7-bit **`0x38–0x3B`** (including default Modulino Knob `0x3A` and `0x3B`).
   - Placing a TI [`TCA9548A`](https://www.ti.com/product/TCA9548A) downstream of `H1` isolates the 3 identical knobs from **each other** (one downstream channel selected at a time), **but its pass-gate FETs (`R_ON ≈ 20 Ω`) connect the selected branch directly back to upstream `GPIO8`/`GPIO9`**. Upstream `CH422G` (`0x38` LCD/touch/USB control) still shares address space with `0x3A`/`0x3B` whenever a channel is open.
   - **Never** run `Modulino.begin()` or address reprogramming over `H1`'s shared `CH422G` bus.

3. **Recommended Clean Isolations (Choose One Before Physical Deck Assembly):**
   - **Option A (Preferred — Dedicated Isolated 3.3 V Accessory Controller / Bus + Optional `TCA9548A`):** Keep `GPIO8`/`GPIO9` dedicated exclusively to onboard `CH422G` + `GT911`, and run all external deck controls (`3× ABX00107`, `#5743`, future `COM-15168`) off a separate verified 3.3 V accessory controller / I²C bus (with an 8-channel switch such as `TCA9548A` if keeping default addresses on the 3 knobs).
   - **Option B (Pre-Configured Non-Conflicting Address Set on Isolated Fixture):** Readdress each `ABX00107` individually on an electrically isolated 3.3 V fixture (never on the Waveshare 7" bus) to a reviewed non-conflicting address set outside `{0x14, 0x20, 0x24, 0x26, 0x38..0x3B, 0x50..0x53, 0x5D}` (e.g., `0x40, 0x41, 0x42`), and still isolate or budget pull-ups per segment before physical hookup.

---

## 3. Pull-Up Approximation & Power / Servo Isolation Boundary

- **I²C Pull-Up Calculation (Approximation Only Across Level Shifter):**
  - Waveshare V1.2 populates `4.7 kΩ` (`R109`/`R110`) on internal `GPIO8`/`GPIO9` to `3V3` **and** `4.7 kΩ` (`R108`/`R111`) on `H1` after the `M1` (`NDC7002N`) MOSFET level shifter to `I2C_VCC`, alongside external pull-ups (`10 kΩ` on `#5743`, `2.2 kΩ` on `COM-15168`, unpopulated on `ABX00107`).
  - Treating the internal bus, `M1` pass path, and external pull-ups as a single parallel resistance (`~2.35 kΩ` unloaded; `~1.90 kΩ` adding `#5743`; `~1.02 kΩ` adding both `#5743` and uncut `COM-15168`) is an **approximation only** — actual static low-level sink current through a MOSFET level shifter depends on `(V_DD − V_OL) / R_segment`, pass-FET impedance, and device `V_IL`/`V_OL` thresholds, and **must be measured for actual signal margin** on the physical bus. Any pull-up or jumper change (`JP7`) is strictly a future candidate test, not a present hardware action.
- **No Assumed `H1` Current Budget & Separate Servo Power:**
  - `U5` (`SGM2212-3.3XKC3G/TR`) carries an `800 mA` component datasheet rating, which **does NOT establish an allowed `H1` accessory current budget** on the shared board rail (also supplying ESP32-S3-WROOM-1, OPI PSRAM, microSD, `GT911`, `CH422G`, and transceivers). Do **not** assume an unmeasured `H1` accessory budget; qualify external accessory rail capacity cleanly.
  - Keep **zero servo/motor current** on `H1`, `3V3`, or any Qwiic rail. Torso/3× SG90 servo power supply and actuator controller remain deliberately unselected and electrically isolated (`CommandDeckInput::actuationArmed` stays `false` until both `hardwareActuationQualified` and fresh inputs hold within timeout).
