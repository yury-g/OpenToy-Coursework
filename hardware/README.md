# Manufacturer hardware gallery

[← OpenToy](../README.md) · [App and firmware projects](../projects/README.md) · [OpenToy 3D printed designs](../projects/3d-printed-designs/README.md) · [Cables & I2C pinouts](CABLES.md) · [Hardware-to-mockup guide](../docs/HARDWARE-TO-MOCKUP.md)

Find manufacturer models, board designs, schematics, I2C bus maps, connector pinouts, and dimension drawings for the OpenToy device family. Each device page starts with a resource coverage matrix, I2C connection summary, connector/cable table, and links to a timestamped `sources.json` manifest. Checked **2026-12-03**.

## Browse the designs

| Reverse TFT Feather | Nesso N1 | Tab5 |
| --- | --- | --- |
| [<img src="feather/previews/feather-model-thumb.png" alt="Reverse TFT Feather manufacturer model" width="250">](feather/README.md) | [<img src="nesso-n1/previews/nesso-model.png" alt="Nesso N1 manufacturer enclosure model" width="250">](nesso-n1/README.md) | [<img src="tab5/previews/Tab5-front.png" alt="Tab5 manufacturer enclosure parts" height="190">](tab5/README.md) |
| **[Reverse TFT Feather (#5691)](feather/README.md)** | **[Nesso N1 (TPX00227)](nesso-n1/README.md)** | **[Tab5 (C145 / K145)](tab5/README.md)** |

| UNO Q base board | XIAO ESP32-S3 | XIAO Sense |
| --- | --- | --- |
| [<img src="uno-q/previews/uno-model.png" alt="UNO Q manufacturer simplified STEP model" width="250">](uno-q/README.md) | [<img src="xiao/previews/base-model-thumb.png" alt="XIAO ESP32-S3 manufacturer STEP model" width="250">](xiao/README.md) | [<img src="xiao/previews/sense-model-thumb.png" alt="XIAO Sense manufacturer STEP model" width="250">](xiao/README.md) |
| **[UNO Q — shield not identified](uno-q/README.md)** | **[XIAO base board](xiao/README.md)** | **[XIAO Sense & Expansion Base](xiao/README.md)** |

| Round 1.85C BOX V2 | Waveshare 1.69 Touch | Waveshare 1.47B |
| --- | --- | --- |
| [<img src="https://www.waveshare.net/photo/development-board/ESP32-S3-Touch-LCD-1.85C/ESP32-S3-Touch-LCD-1.85C-details-size-2.jpg?v=260212" alt="Waveshare round speaker box dimension views" width="250">](waveshare-round/README.md) | [<img src="waveshare-1.69/previews/product.jpg" alt="Waveshare 1.69 touch product photograph" width="250">](waveshare-1.69/README.md) | [<img src="waveshare-1.47b/previews/product.jpg" alt="Waveshare 1.47B product photograph" width="250">](waveshare-1.47b/README.md) |
| **[Round 1.85C BOX V2](waveshare-round/README.md)** | **[Waveshare 1.69 Touch](waveshare-1.69/README.md)** | **[Waveshare 1.47B](waveshare-1.47b/README.md)** |

| Reflective LCD 4.2 | CrowPanel P4 9-inch V1.0 | CYD dual-USB (CYD tri-fold) |
| --- | --- | --- |
| [<img src="waveshare-rlcd/previews/product.webp" alt="Waveshare reflective LCD manufacturer photograph" width="250">](waveshare-rlcd/README.md) | [<img src="https://github.com/user-attachments/assets/5ad7ebe3-a61a-4cc0-80e8-25f7fbd75b5b" alt="Elecrow 9-inch CrowPanel manufacturer photograph" width="250">](crowpanel/README.md) | [<img src="../docs/images/projects/cyd-ports.svg" alt="Dual-port CYD connector diagram" width="250">](cyd/README.md) |
| **[RLCD 4.2 — V1/V2 archives](waveshare-rlcd/README.md)** | **[CrowPanel — exact V1.0 links](crowpanel/README.md)** | **[ESP32-2432S028 CYD](cyd/README.md)** |

| Qwiic OLED, Mux & QT add-ons | StickS3 (Battery Faces) | Hosyond 0.91-inch OLED |
| --- | --- | --- |
| [<img src="qwiic-oled/previews/5743-gamepad-model.png" alt="Adafruit Mini I2C Gamepad #5743 CAD render" width="250">](qwiic-oled/README.md) | [<img src="sticks3/previews/sticks3-model.png" alt="M5Stack StickS3 enclosure STL render" width="250">](sticks3/README.md) | [<img src="https://hosyond.com/wp-content/uploads/2022/10/200px-0.91-oled-1-1.jpg?w=200" width="250" alt="Hosyond 0.91-inch OLED product photograph">](hosyond-oled-0.91/README.md) |
| **[Qwiic SH1106, TCA9548A & QT](qwiic-oled/README.md)** | **[M5Stack StickS3 (K150)](sticks3/README.md)** | **[Hosyond SSD1306 mouths](hosyond-oled-0.91/README.md)** |

Model colors are for presentation. CAD images show source geometry; vendor photographs show manufacturer products, not OpenToy’s installed devices. Each device page includes its schematic sheets, datasheets, and license details.

## Choose a platform

| Platform | Hardware assets and revision notes |
| --- | --- |
| [Adafruit Reverse TFT Feather ESP32-S3](feather/README.md) | Native STEP, STL, EAGLE `.sch`/`.brd`, and pinout PDFs; distinguish Reverse TFT `#5691` from other Feather variants. |
| [Arduino Nesso N1](nesso-n1/README.md) | M5Stack MIT enclosure STL, Arduino `TPX00227` schematic PDF/PNG, and PCB fabrication archive (`CC BY-SA 4.0`). |
| [Waveshare round 1.85C BOX](waveshare-round/README.md) | **OpenToy target: BOX V2.** V2/V1 schematics, DXF, and dimension PDF (`Apache-2.0`); no BOX V2 full enclosure STEP/STL upstream. |
| [Waveshare ESP32-S3-Touch-LCD-1.69](waveshare-1.69/README.md) | Rectangular `240 × 280` touch + QMI8658 (`Apache-2.0` V1/V2.1 schematics, pinout, size drawing); upstream STEP ZIP linked-only. Distinct from non-touch `1.69`, `1.47B`, and `1.85C`. |
| [Waveshare ESP32-S3-LCD-1.47B](waveshare-1.47b/README.md) | **B variant only:** `172 × 320` ST7789 + QMI8658, no touchscreen, `BOOT` (`GPIO 0`) owner exception; V1.2 schematic mirrored (`Apache-2.0`); STEP/DWG ZIP linked-only. Distinct from non-B `1.47`, `Touch-LCD-1.47`, and `1.69`. |
| [Waveshare ESP32-S3-Touch-LCD-7](waveshare-7/README.md) | **SKU 27078 (`V1.2`):** `800 × 480` 16-bit RGB (`ST7262`) + `GT911` touch + `CH422G`; V1.2 schematic & dimension PDF mirrored (`Apache-2.0`); `.stp`/`.dwg` & datasheets linked-only; external `H1` `HY2.0` swaps `VCC`/`GND` relative to Qwiic (`H2` `3V3`/`5V`). Distinct from `7B` (`1024 × 600`) and `7C-BOX`. |
| [Waveshare ESP32-S3-RLCD-4.2](waveshare-rlcd/README.md) | Mirrored V1 (`.rar`, `13.50 mm`) and V2 (`.zip`, `14.10 mm`) mechanical archives (`Apache-2.0`); schematic PDF linked-only. Distinct from `RLCD-4.2B`. |
| [Elecrow CrowPanel P4, 9-inch](crowpanel/README.md) | **OpenToy target: V1.0.** V1.0 EAGLE/STEP files remain linked-only (no top-level repo redistribution license); V1.1/V1.2 pin differences noted. |
| [M5Stack Tab5](tab5/README.md) | Original `Tab5.stl` (`MIT`), neutral Blender mesh renders, and linked B08 schematic/block/dimension sheets (CDN). |
| [Arduino UNO Q](uno-q/README.md) | UNO Q `ABX00162` STEP, schematic PDF, and 49 PNG sheets (`CC BY-SA 4.0`). **The attached 2.8-inch TFT shield is unidentified**; no shield model or pinout is implied. |
| [Seeed XIAO ESP32-S3 / Sense](xiao/README.md) | Base `v3` and Sense STEP models, KiCad `v1.3` / `v1.51` schematics (`CC BY-SA 4.0`), plus linked Expansion Base resources (`ditherCam` / `xiao-qwiic-oled`). |
| [ESP32-2432S028 CYD (dual-USB)](cyd/README.md) | MIT community pin/CYD2USB display definitions (`witnessmenow`), linked vendor PDFs, and `cyd-trifold` A6 CAD envelope (`50 × 86 × 1.5 mm`); generic SKU unverified. |
| [Qwiic SH1106 OLED, TCA9548A & QT](qwiic-oled/README.md) | SparkFun `BOB-16784` Mux & `Qwiic Button` EAGLE (`CC BY-SA 4.0`), linked `DA7280` Haptic (`ROB-17590`), Adafruit `#5743` STEP/STL/EAGLE, `#4503` IMU & `#4830` touch EAGLE; 1.30-inch SH1106 OLED SKU/CAD unverified. |
| [Hosyond 0.91-inch white OLED](hosyond-oled-0.91/README.md) | One SSD1306 `128×32` model; two mouth displays on XIAO mux ch4/ch2. Vendor dimensions, pinout and schematic links; mounting unqualified. |
| [M5Stack StickS3](sticks3/README.md) | Related Battery Faces companion: `StickS3.stl` (`MIT`), Blender preview, and linked M5Stack schematic/M5PM1 datasheet. |

[Global file index (`inventory.json`)](inventory.json), per-device `sources.json` manifests (UTC `retrieved_at` / `checked_at` snapshots, HTTP headers, SHA-256), and [Cables & I2C connector reference](CABLES.md) are checked by `python3 tools/check_hardware_inventory.py` (`--refresh` updates local checksums without restamping upstream check dates).

## How to use the collection

- **Originals** are manufacturer files retained in their supplied formats where clear applicable licenses permit it. Each device records provenance, pinned upstream commit/URL, revision evidence, and licenses. OpenToy’s root license does not replace upstream hardware licenses, and GitHub code licenses do not cover separate vendor file servers.
- **Derived meshes and previews** are documented separately from originals. Read [Hardware-to-mockup workflow](../docs/HARDWARE-TO-MOCKUP.md) for how OpenToy converts STEP -> STL/dimensions -> Blender PNG/GLB and firmware framebuffers into browser viewers.
- **Linked-only assets** stay on the manufacturer’s site when redistribution rights are unclear or missing. Each affected page gives the exact URL, format, and reason. External links can change.
- **Unknown or missing assets** are stated explicitly. Do not substitute a nearby product, display size, or PCB revision without checking the actual board and enclosure.

This collection documents hardware sources. It does not change firmware, resume development, or establish which software is installed. Use the [project directory](../projects/README.md) for those records.
