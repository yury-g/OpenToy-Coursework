# RoadChase Grand Tour · Waveshare 7″

**[Play Grand Tour in your browser](https://yury-g.github.io/OpenToy-Coursework/waveshare-7-suite/tour.html)** · [Device guide](../README.md) · [Source credits](firmware/Ws7AppSuite/THIRD-PARTY.md)

![An amber coupe on a coastal highway with the pilot and speed assists active](previews/gt-highway.png)

App Suite **0.4.0** · [Hardware and performance results](BENCH.md)

The car leaves the coast, crosses a bridge and becomes a boat at the lake. Grand Tour draws the route at **800 × 480** on the Waveshare ESP32-S3-Touch-LCD-7 V1.2, SKU 27078. It opens in self-play. Take over with one finger at any point, or let the driver finish all **24 stages in 30 minutes**.

[![Game-rendered highlights with steering, a launch ramp, a boat and a cockpit](previews/gt-reel.gif)](https://yury-g.github.io/OpenToy-Coursework/waveshare-7-suite/tour.html)

*Twenty seconds of cuts from the host renderer. Playback at 12.5 frames/s is an export setting. For the physical board results see the [bench record](BENCH.md).*

## Drive from the cockpit

| Cockpit | Mixed eras |
| --- | --- |
| ![Driver's view of the coast with a rearview mirror](previews/gt-cab.png) | ![A modern cockpit on an eighties highway](previews/gt-remix.png) |

**VIEW** switches between the overhead chase and a driver's view. The camera looks down the same bends with the same traffic, ramps and collisions. The mirror shows pursuers, the left dial shows speed, and the right dial shows the target. In self-play the camera changes on selected legs until you choose a view. Start a new tour to restore automatic camera changes.

**ERA** cycles Auto → 1980s → 1990s → 2000s → 2020s → Remix → Auto. Each period changes the palette and vehicles. In Auto, stages 4, 9, 14, 19 and 24 pair different eras. The first date on the REMIX button is the scenery and the second is your vehicle. Pick Remix manually for a modern vehicle against a neon road. Changing either setting keeps your progress.

## Play on glass

- **Steer** by dragging left or right anywhere on the road or water. Aim with the horizontal position of your finger. You can hold above the car so you can still see it. Tap a lane for a brief move. The arrow buttons also steer.
- **Switch gear** by tapping the button above FIRE. BURST fires down the lane, ROCKET travels straight and SEEKER steers toward a rival ahead. TACKS slow a pursuer and SLICK sends it sliding to the side. Tap **FIRE** or **DROP** with a second finger. Hold to repeat.
- **Pass or bump.** A faster nose contact can shove traffic aside. Pull alongside at higher speed to use the car's wheel spikes automatically. A cleared rival is worth 200 points. Clearing ordinary traffic earns zero and costs zero. Passing cleanly earns 50 points for ordinary traffic or 120 for a rival.
- **Line up for a ramp.** Aim for the marked center at the end of a road or water leg for a 450-point bonus. The vehicle transforms at the stage boundary even if you miss the center, so the trip continues.
- **PILOT** switches automatic steering on and off. With PILOT on, touching the playfield overrides the driver until about 0.92 seconds after your last touch. The driver looks for an open path and can clear rivals after passing one of that type. A bump slows you down briefly and the trip continues.
- **SPEED** is separate. Leave it on for help slowing down into bends and traffic while you steer. Turn it off to set your own pace with **SPD−** and **SPD+**.
- **PAUSE** freezes the trip. **APPS** opens the five-app picker and holds the game clock. **HUD** toggles diagnostics. **CLASSIC** switches to the original monochrome RoadChase. Cycle its **MODE** button through Normal and Auto to return to Grand Tour.

## Optional Arduino Modulino Knob

DIAL starts **OFF**. Before connecting an ABX00107, power down and check [H2 and the H1 adapter](../README.md#external-modulino-knob-abx00107-wiring-requirement). The board must supply **3.3 V**. Match VCC, ground, SDA and SCL by signal. H1 pins 1 and 2 have the opposite supply order from Qwiic. See the [Waveshare schematic](https://files.waveshare.com/wiki/ESP32-S3-Touch-LCD-7/ESP32-S3-Touch-LCD-7-Sch.pdf) and [Arduino schematic](https://docs.arduino.cc/resources/schematics/ABX00107-schematics.pdf).

1. With the verified knob connected, power up and tap **DIAL** once in Grand Tour. Wait for **ON**. **LOOKING** means no valid packet yet.
2. Turn counterclockwise to steer left or clockwise to steer right. A turn takes priority over a still finger. Moving your finger again reclaims steering. With PILOT active the driver resumes about 2.4 seconds after the last turn.
3. Press once to fire. Holding down the knob produces one click. The cooldown is 280 ms for a burst, 600 ms for a rocket and 760 ms for a rear drop. Tap DIAL again to disable it.

The [tracker](firmware/Ws7AppSuite/Ws7Dial.h) validates the four-byte report, handles signed counter wrap and reseeds on reconnect. The firmware only requests data at 7-bit addresses 0x3A and 0x3B during opt-in play. These addresses overlap onboard CH422G write commands. Avoid write probes, resets and address changes on this bus. **The bench knob did not work.** Both addresses returned malformed reports. [Read the captured bytes and remaining test](BENCH.md#physical-encoder-status). Use the touch controls or the browser wheel for now.

## The route

| Lap 1 | Lap 2 | Lap 3 |
| --- | --- | --- |
| 01 Coastal Highway | 09 Cinder Flats | 17 Riviera Autostrada |
| 02 Twin River Bridge | 10 High Gorge Span | 18 Mirror Glacier Lake · boat |
| 03 Emerald Lake Run · boat | 11 Regatta Lake · boat | 19 Crimson Switchback |
| 04 Red Mesa Canyon | 12 Glacier Ridge | 20 Golden Arch Bridge |
| 05 Marina Downtown | 13 Neon Midtown | 21 Starlight Ice Pass |
| 06 Alpine Snow Pass | 14 Cedar Run | 22 Metropolis Finale |
| 07 Azure Sea Channel · boat | 15 Coral Reef Strait · boat | 23 Spy Island Lagoon · boat |
| 08 Sunset Expressway | 16 Bay Viaduct | 24 Victory Promenade |

| Bridge | Lake |
| --- | --- |
| ![Bridge race](previews/gt-river_bridge.png) | ![Speedboat wake](previews/gt-lake.png) |
| **Canyon** | **Downtown** |
| ![Canyon](previews/gt-canyon.png) | ![Downtown](previews/gt-downtown.png) |
| **Snow pass** | **Channel** |
| ![Snow](previews/gt-snow.png) | ![Sea channel](previews/gt-harbor_channel.png) |
| **Desert** | **Forest** |
| ![Desert in a mixed-era cockpit](previews/gt-desert.png) | ![Forest](previews/gt-forest.png) |

Each stage lasts 75 seconds. Victory requires all nine terrain types, all eight encounter classes and six completed boat stages. The [bench test](BENCH.md) additionally checks that the driver passes each traffic type cleanly at least once and scores hits on all four rival types. Choose **NEW GRAND TOUR** after the finish to go again.

## The other apps

| APPS picker | RoadChase Classic |
| --- | --- |
| ![Picker](previews/ws7-suite-picker.png) | ![Monochrome Classic with touch controls](previews/ws7-suite-roadchase.png) |
| **Eyes 1** · drag to aim, tap to poke, use PERS for personality | **Dither Gallery** · left for algorithm, right for scene, center to pause |
| ![Eyes](previews/ws7-suite-eyes1.png) | ![Gallery](previews/ws7-suite-dither.png) |
| **Vibes** · same scene and algorithm controls | **Delsarte Giant Eye** · touch to aim, hold 1.2 s for provenance |
| ![Vibes](previews/ws7-suite-vibes.png) | ![Eye](previews/ws7-suite-delsarte.png) |

Classic keeps its 640 × 480 playfield, side controls, modes and auto-fire switch. This build uses the LCD and touch controller. Camera, audio, tilt, haptics, SD playback, Wi-Fi and OTA are outside this build. The images here come from the C++ compositor on a host computer. They show the artwork without measuring the physical panel.

## Play and build

The [browser edition](https://yury-g.github.io/OpenToy-Coursework/waveshare-7-suite/tour.html) runs the same C++ game, app router and renderer through WebAssembly. Drag, use the arrow keys, or press **C** to switch views, **E** for the era, **G** for gear, **F** to use it, **P** for pilot, **S** for speed assist and **Space** to pause. Enable DIAL for mouse-wheel steering and middle-click fire. Pick a stage to practice. The browser runs earlier stages at high speed to reach the selected point. The [earlier layout study](https://yury-g.github.io/OpenToy-Coursework/waveshare-7-suite/) uses a separate JavaScript simulation.

From the repository root, with Emscripten active when rebuilding the web edition, run the following. The target build uses the board-specific Arduino toolchain described in [the build script](tools/build_ws7_suite.py). It compiles locally with no upload.

```sh
suite=projects/waveshare-7/app-suite
python3 "$suite/tools/build_tour_web.py"
python3 -m unittest discover -s tests -p 'ws7_app_suite_test.py' -v
python3 "$suite/tools/build_ws7_suite.py" --build-path /tmp/ws7-suite-build
python3 tools/build_interactive_viewers.py --output "$(mktemp -d)"
```

[Chapter data](firmware/Ws7AppSuite/Ws7GrandTourTypes.h) · [Physics and driver](firmware/Ws7AppSuite/Ws7GrandTourEngine.h) · [Renderer](firmware/Ws7AppSuite/Ws7GrandTourRenderer.h) · [Host tests](tests/test_ws7_grand_tour.cpp) · [Graphics generator](tools/render_ws7_grand_tour_previews.cpp) · [WASM inputs and hashes](viewer/tour-build.json)

### Rebuild the highlight reel

This optional output uses the host compiler and FFmpeg. The renderer simulates one run and selects 248 frames. The opening uses a cockpit override, then switches back to the regular camera sequence.

```sh
suite=projects/waveshare-7/app-suite
temp=$(mktemp -d)
c++ -O3 -std=c++17 "$suite/tools/render_ws7_grand_tour_previews.cpp" -o "$temp/render"
"$temp/render" "$temp" --reel
ffmpeg -framerate 25/2 -i "$temp/frame-%04d.ppm" -filter_complex \
  'scale=400:240:flags=area,split[x][y];[x]palettegen=max_colors=128[p];[y][p]paletteuse=dither=none' \
  -loop 0 "$temp/gt-reel.gif"
```
