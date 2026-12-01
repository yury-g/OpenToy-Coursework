# XIAO app system and motion input

Owner request: add the pictured LSM6DS3TR-C board, bring over the OpenToy app system, and navigate it with the attached QT gamepad. Existing two-OLED Eyes layout remains one eye per screen.

## Design and scope

Use the existing shared menu order and gamepad proposal: stationary Select+Start held 800 ms opens Menu; stick selects rows, A activates, B goes back. A short chord blinks on release. Consume the opening chord and require release before menu/app actions; BOOT/RESET are never controls. Performance hides overlays only and the same hold restores Menu. Menus mirror across the two 128x64 screens, with scrolling and readable text.

Launch compatible local apps using their existing behavior/renderers: Animatronic Eyes 1 (Curious/Dreamy/Cheeky), Animatronic Eyes 2, Gravity Water, Orange Face, and Nesso Face where its existing portable implementation permits. Other app catalog entries explain missing prerequisites (camera, paired peer, gauge), rather than pretending a port exists. Non-Eyes-1 apps render a complete monochrome scene on each OLED; Orange/Nesso touch reactions use explicitly documented gamepad button substitutes. Color, touch, audio, gauge and wireless capabilities must remain honest.

Discover and qualify the LSM6DS3TR-C via WHO_AM_I before configuration, at root or an isolated mux channel, addresses 0x6A/0x6B. Keep mux/display/gamepad/IMU operations serialized. Read coherent checked acceleration/gyro bursts with data-ready and stale-data handling, bounded retries and diagnostics. Wire through free numbered mux port; location is discovered, not assumed. Motion drives existing Water/face behavior. Provide a sensible axis mapping and an orientation adjustment if needed; do not invent measured orientation or battery data.

## Implementation plan

1. Add tested injectable IMU driver and live diagnostics using official Adafruit/ST protocol, retaining existing device drivers and failure isolation.
2. Add tested common menu/input controller and app registry; test debounce, stationary chord vs blink, held-input release, all Back paths, Performance recovery and wraparound.
3. Stage existing app dependencies without modifying historical originals, adapt mono rendering/inputs, keep app/physics state independent of overlay geometry, and test app switching and missing IMU behavior.
4. Build Hello and app-system targets outside Git; run XIAO and affected canonical checks. Render host previews of menus and apps. Record exact supported/adapted/unavailable apps and controls, version 0.3.0 dated 2026-12-01.
5. Codex independently reviews, installs only on the enrolled XIAO through its bounded private installer, verifies live hardware/menu/app/IMU telemetry, requests physical play feedback, then publishes reviewed source/docs through a PR. No other device work is resumed.

Review focus: no menu gestures leaking into play, no stale motion injected as real gravity, no colliding mux endpoints, no split-eye regression, no unavailable app presented as working. Physical screen/gesture and IMU mounting acceptance remain distinct from host/USB tests.
