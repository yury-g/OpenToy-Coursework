// SPDX-License-Identifier: MIT
// UI, controls, Common Menu, chord disambiguation, overlay toggle, wraparound, and adapter checks.
#include "../engine/DitherEngine.h"
#include "../engine/DitherGalleryAdapter.h"
#include "../engine/DitherGalleryUI.h"
#include "../firmware/DitherGallery/Controllers.h"

#include <cassert>
#include <cstdint>
#include <cstdio>

namespace {
using namespace dither_gallery;

PadEvents makePad(bool online = true, uint32_t downMask = 0, float vx = 0.0f, float vy = 0.0f) {
  PadEvents p{};
  p.online = online;
  p.downMask = downMask;
  p.vx = vx;
  p.vy = vy;
  return p;
}

StickSample makeStick(bool online = true, bool btn = false, float vx = 0.0f, float vy = 0.0f) {
  StickSample s{};
  s.online = online;
  s.buttonDown = btn;
  s.vx = vx;
  s.vy = vy;
  return s;
}

void feed(DitherGalleryApp& app, DitherEngine& eng, uint32_t& nowMs, uint32_t stepMs, int count,
          const StickSample& s, const PadEvents& p) {
  for (int i = 0; i < count; ++i) {
    nowMs += stepMs;
    app.onInputPoll(nowMs, s, p, false, eng);
  }
}

void testPlayNavigationAndBoundedRepeats() {
  DitherEngine eng;
  assert(eng.init(kWidth, kHeight, 0x1111u));
  DitherGalleryApp app;
  app.reset(100);
  uint32_t now = 100;

  // Release boot latches
  feed(app, eng, now, 10, 2, makeStick(), makePad());

  // Default effect = Plasma (1), overlay = true, autoplay = false, playing = true
  assert(eng.effect() == EffectId::Plasma);
  assert(eng.isPlaying());
  assert(app.overlayVisible());
  assert(!app.autoplay());

  // Left stick Right -> Next effect (Noise), bounded repeat
  feed(app, eng, now, 10, 1, makeStick(), makePad(true, 0, +0.9f, 0.0f));
  assert(eng.effect() == EffectId::Noise);
  // Hold for 100 ms (< repeat window) -> stays Noise
  feed(app, eng, now, 10, 10, makeStick(), makePad(true, 0, +0.9f, 0.0f));
  assert(eng.effect() == EffectId::Noise);
  // Hold past repeat window (260ms total) -> advances to Rain
  feed(app, eng, now, 10, 20, makeStick(), makePad(true, 0, +0.9f, 0.0f));
  assert(eng.effect() == EffectId::Rain);
  // Return stick to neutral, then Left -> back to Noise
  feed(app, eng, now, 10, 2, makeStick(), makePad());
  feed(app, eng, now, 10, 1, makeStick(), makePad(true, 0, -0.9f, 0.0f));
  assert(eng.effect() == EffectId::Noise);

  // Left stick Up/Down -> Algorithm switching
  const AlgorithmId startAlgo = eng.algorithm();
  feed(app, eng, now, 10, 2, makeStick(), makePad());
  feed(app, eng, now, 10, 1, makeStick(), makePad(true, 0, 0.0f, -0.9f));  // Down -> next algo
  assert(int(eng.algorithm()) == (int(startAlgo) + 1) % int(AlgorithmId::Count));
  feed(app, eng, now, 10, 2, makeStick(), makePad());
  feed(app, eng, now, 10, 1, makeStick(), makePad(true, 0, 0.0f, +0.9f));  // Up -> back
  assert(eng.algorithm() == startAlgo);

  // Default Right stick (0x20 Qwiic Joystick): L/R adjusts speed (Noise: Flicker), U/D adjusts zoom 1x..4x.
  // First verify Noise L/R -> FLICKER [1..50], U/D -> Zoom 1.0x..4.0x!
  feed(app, eng, now, 10, 2, makeStick(), makePad());
  assert(eng.effect() == EffectId::Noise);
  assert(speedParamIndex(EffectId::Noise) == 1);
  assert(!app.advancedParamMode());
  assert(std::fabs(app.zoom() - 1.0f) < 1e-5f);
  const int beforeFlicker = eng.getParam(1);
  feed(app, eng, now, 10, 1, makeStick(true, false, +0.9f, 0.0f), makePad());
  assert(eng.getParam(1) == beforeFlicker + 1);
  feed(app, eng, now, 10, 2, makeStick(), makePad());
  feed(app, eng, now, 10, 1, makeStick(true, false, 0.0f, +0.9f), makePad());  // Up -> Zoom In 1.25x
  assert(std::fabs(app.zoom() - 1.25f) < 1e-5f);
  feed(app, eng, now, 10, 2, makeStick(), makePad());
  feed(app, eng, now, 10, 1, makeStick(true, false, 0.0f, -0.9f), makePad());  // Down -> Zoom Out 1.00x
  assert(std::fabs(app.zoom() - 1.00f) < 1e-5f);

  // Diagonal Right Stick (Up-Right) adjusts BOTH Speed/Flicker AND Zoom simultaneously, then R-Click resets both!
  const int flickerBeforeDiag = eng.getParam(1);
  feed(app, eng, now, 10, 2, makeStick(), makePad());
  feed(app, eng, now, 10, 1, makeStick(true, false, +0.9f, +0.9f), makePad());
  assert(eng.getParam(1) > flickerBeforeDiag);
  assert(std::fabs(app.zoom() - 1.25f) < 1e-5f);
  feed(app, eng, now, 10, 2, makeStick(), makePad());
  feed(app, eng, now, 10, 1, makeStick(true, true, 0.0f, 0.0f), makePad());  // R-Click reset
  assert(eng.getParam(1) == effectDescriptor(EffectId::Noise).params[1].defaultVal);
  assert(std::fabs(app.zoom() - 1.0f) < 1e-5f);

  // A toggles play/pause; B randomizes + resumes; X toggles autoplay; Y toggles overlay
  feed(app, eng, now, 10, 2, makeStick(), makePad());
  feed(app, eng, now, 10, 1, makeStick(), makePad(true, 1u << kPinA));
  assert(!eng.isPlaying());
  feed(app, eng, now, 10, 2, makeStick(), makePad());
  feed(app, eng, now, 10, 1, makeStick(), makePad(true, 1u << kPinB));
  assert(eng.isPlaying());
  feed(app, eng, now, 10, 2, makeStick(), makePad());
  feed(app, eng, now, 10, 1, makeStick(), makePad(true, 1u << kPinX));
  assert(app.autoplay());
  feed(app, eng, now, 10, 2, makeStick(), makePad());
  feed(app, eng, now, 10, 1, makeStick(), makePad(true, 1u << kPinY));
  assert(!app.overlayVisible());
  // Y again restores overlay
  feed(app, eng, now, 10, 2, makeStick(), makePad());
  feed(app, eng, now, 10, 1, makeStick(), makePad(true, 1u << kPinY));
  assert(app.overlayVisible());

  eng.release();
}

void testChordEdgeConsumptionDisconnectAndWrap() {
  DitherEngine eng;
  assert(eng.init(kWidth, kHeight, 0x2222u));
  DitherGalleryApp app;
  // Test near uint32_t wraparound!
  uint32_t now = 0xFFFFFCE0u;
  app.reset(now);
  feed(app, eng, now, 10, 2, makeStick(), makePad());

  constexpr uint32_t kChord = (1u << kPinSelect) | (1u << kPinStart);

  // 1. Deflected stick must block Select+Start chord even past 800ms
  feed(app, eng, now, 50, 20, makeStick(true, false, 0.8f, 0.0f), makePad(true, kChord));
  assert(!app.menuOpen());
  feed(app, eng, now, 10, 2, makeStick(), makePad());

  // 2. Controller disconnect mid-hold cancels chord (hold 500ms -> stick offline -> hold 500ms)
  feed(app, eng, now, 50, 10, makeStick(), makePad(true, kChord));
  assert(!app.menuOpen());
  feed(app, eng, now, 50, 1, makeStick(false), makePad(true, kChord));
  feed(app, eng, now, 50, 10, makeStick(true), makePad(true, kChord));
  assert(!app.menuOpen());  // Latched/canceled until full release!
  feed(app, eng, now, 10, 2, makeStick(), makePad());

  // 3. Valid neutral hold 0.8s across uint32_t wraparound opens Menu & restores overlays if hidden
  feed(app, eng, now, 10, 1, makeStick(), makePad(true, 1u << kPinY));
  feed(app, eng, now, 10, 2, makeStick(), makePad());
  assert(!app.overlayVisible());
  feed(app, eng, now, 50, 17, makeStick(), makePad(true, kChord));
  assert(app.menuOpen());
  assert(app.overlayVisible());

  // Buttons still held on transition must NOT immediately close or activate Menu!
  assert(app.menuPage() == MenuPage::Root);
  assert(app.menuCursor() == 0);  // Initial focus: Return to play

  // Release and navigate Common Menu canonical order (Return to play, Apps, Personality, Sound, Display, Controls, About)
  feed(app, eng, now, 10, 2, makeStick(), makePad());
  // Move down to Apps (index 1), open it
  feed(app, eng, now, 10, 1, makeStick(), makePad(true, 0, 0.0f, -0.9f));
  assert(app.menuCursor() == 1);
  feed(app, eng, now, 10, 2, makeStick(), makePad());
  feed(app, eng, now, 10, 1, makeStick(), makePad(true, 1u << kPinA));
  assert(app.menuPage() == MenuPage::Apps);
  // B returns to Root
  feed(app, eng, now, 10, 2, makeStick(), makePad());
  feed(app, eng, now, 10, 1, makeStick(), makePad(true, 1u << kPinB));
  assert(app.menuPage() == MenuPage::Root);

  // Move to Display (index 4), toggle Performance mode
  for (int step = 0; step < 3; ++step) {
    feed(app, eng, now, 10, 2, makeStick(), makePad());
    feed(app, eng, now, 10, 1, makeStick(), makePad(true, 0, 0.0f, -0.9f));
  }
  assert(app.menuCursor() == 4);
  feed(app, eng, now, 10, 2, makeStick(), makePad());
  feed(app, eng, now, 10, 1, makeStick(), makePad(true, 1u << kPinA));
  assert(app.menuPage() == MenuPage::Display);
  feed(app, eng, now, 10, 2, makeStick(), makePad());
  feed(app, eng, now, 10, 1, makeStick(), makePad(true, 1u << kPinA));
  assert(!app.overlayVisible());
  assert(!app.menuOpen());  // Entering Performance hides overlays and returns to play!

  eng.release();
}

void testSuiteAdapterHook() {
  DitherGalleryAdapter adapter;
  assert(adapter.reset(0, 0x9999u));
  adapter.enter(100);
  adapter.setOverlayVisible(true);
  DisplayFrame frame;
  adapter.renderToDisplayFrame(140, true, frame);
  const uint32_t h1 = frame.fnv1aHash();
  adapter.suspend(200);
  adapter.renderToDisplayFrame(5000, true, frame);
  const uint32_t h2 = frame.fnv1aHash();
  assert(h1 == h2);  // Frozen while suspended!
  adapter.release();
}

void testKeyAutoplayAndControllers() {
  DitherEngine eng;
  assert(eng.init(kWidth, kHeight, 0x4444u));
  DitherGalleryApp app;
  app.reset(0);
  uint32_t now = 0;

  // Release boot KEY latch
  for (int i = 0; i < 4; ++i) {
    now += 15;
    app.onInputPoll(now, makeStick(), makePad(), false, eng);
  }
  assert(eng.effect() == EffectId::Plasma);

  // Short KEY press (>=30ms debounce, released <800ms) -> advances effect to Noise
  for (int i = 0; i < 4; ++i) {
    now += 20;
    app.onInputPoll(now, makeStick(), makePad(), true, eng);
  }
  for (int i = 0; i < 4; ++i) {
    now += 20;
    app.onInputPoll(now, makeStick(), makePad(), false, eng);
  }
  assert(eng.effect() == EffectId::Noise);
  assert(!app.menuOpen());

  // Right stick click resets params to default
  eng.setParam(0, 222);
  app.onInputPoll(now + 10, makeStick(true, false, 0, 0), makePad(), false, eng);
  now += 20;
  app.onInputPoll(now, makeStick(true, true, 0, 0), makePad(), false, eng);
  assert(eng.getParam(0) == effectDescriptor(EffectId::Noise).params[0].defaultVal);
  now += 20;
  app.onInputPoll(now, makeStick(true, false, 0, 0), makePad(), false, eng);

  // KEY hold 0.8s opens Menu
  for (int i = 0; i < 46; ++i) {
    now += 20;
    app.onInputPoll(now, makeStick(), makePad(), true, eng);
  }
  assert(app.menuOpen());
  for (int i = 0; i < 4; ++i) {
    now += 20;
    app.onInputPoll(now, makeStick(), makePad(), false, eng);
  }

  // B closes Menu back to Play
  now += 20;
  app.onInputPoll(now, makeStick(), makePad(true, 1u << kPinB), false, eng);
  assert(!app.menuOpen());
  now += 20;
  app.onInputPoll(now, makeStick(), makePad(), false, eng);

  // Enable Autoplay (X) and verify effect advances after 8 seconds
  now += 20;
  app.onInputPoll(now, makeStick(), makePad(true, 1u << kPinX), false, eng);
  assert(app.autoplay());
  const EffectId beforeAuto = eng.effect();
  for (int i = 0; i < 100; ++i) {
    now += 85;
    app.onInputPoll(now, makeStick(), makePad(), false, eng);
  }
  assert(eng.effect() != beforeAuto);

  // GalleryControllers deadzone check
  assert(GalleryControllers::decodeAxis(512) == 0.0f);
  assert(GalleryControllers::decodeAxis(512 + 72) == 0.0f);
  assert(GalleryControllers::decodeAxis(1023) == 1.0f);
  assert(GalleryControllers::decodeAxis(0) == -1.0f);

  eng.release();
}

}  // namespace

void testQwiicZoomSpeedSpiralReverseAndAdvancedStartMode() {
  DitherEngine eng;
  assert(eng.init(kWidth, kHeight, 0x3333u));
  DitherGalleryApp app;
  uint32_t now = 1000;
  app.reset(now);
  feed(app, eng, now, 10, 2, makeStick(), makePad());

  // 1. Zoom bounds: repeat Up to 4.00x cap, Down back to 1.00x floor.
  feed(app, eng, now, 20, 160, makeStick(true, false, 0.0f, +0.9f), makePad());
  assert(std::fabs(app.zoom() - 4.0f) < 1e-5f);
  assert(std::fabs(eng.zoom() - 4.0f) < 1e-5f);
  feed(app, eng, now, 10, 2, makeStick(), makePad());
  feed(app, eng, now, 20, 160, makeStick(true, false, 0.0f, -0.9f), makePad());
  assert(std::fabs(app.zoom() - 1.0f) < 1e-5f);

  // 2. Rain uses params[1] (SPEED) for horizontal joystick, Spiral reverses cleanly across 0 into [-10..10]!
  app.setEffectIndex(int(EffectId::Rain));
  feed(app, eng, now, 10, 2, makeStick(), makePad());
  const int rainSpd0 = eng.getParam(1);
  feed(app, eng, now, 10, 1, makeStick(true, false, +0.9f, 0.0f), makePad());
  assert(eng.getParam(1) == rainSpd0 + 1);

  app.setEffectIndex(int(EffectId::Spiral));
  feed(app, eng, now, 10, 2, makeStick(), makePad());
  assert(eng.getParam(0) == 2);  // Spiral default speed +2
  feed(app, eng, now, 20, 45, makeStick(true, false, -0.9f, 0.0f), makePad());
  assert(eng.getParam(0) < 0);  // Reversed direction natively!

  // 3. Staggered SELECT+START 0.8s Menu chord MUST NOT spuriously toggle Advanced Param Mode!
  assert(!app.advancedParamMode());
  feed(app, eng, now, 10, 1, makeStick(), makePad(true, 1u << kPinStart));
  feed(app, eng, now, 10, 2, makeStick(), makePad(true, (1u << kPinStart) | (1u << kPinSelect)));
  assert(!app.advancedParamMode());  // Select arriving within 150ms cancels solo START!
  feed(app, eng, now, 50, 17, makeStick(), makePad(true, (1u << kPinStart) | (1u << kPinSelect)));
  assert(app.menuOpen());
  assert(!app.advancedParamMode());
  // Close menu with B and release
  feed(app, eng, now, 10, 2, makeStick(), makePad());
  feed(app, eng, now, 10, 1, makeStick(), makePad(true, 1u << kPinB));
  assert(!app.menuOpen());
  feed(app, eng, now, 10, 2, makeStick(), makePad());

  // 4. Solo START tap toggles Advanced Param Mode so ALL original params remain reachable (e.g. Spiral TURNS/WIDTH)!
  feed(app, eng, now, 10, 2, makeStick(), makePad(true, 1u << kPinStart));
  feed(app, eng, now, 10, 1, makeStick(), makePad());  // Release completes solo START tap
  assert(app.advancedParamMode());
  const uint8_t p0Sel = app.selectedParam();
  feed(app, eng, now, 10, 1, makeStick(true, false, 0.0f, -0.9f), makePad());  // Down -> next param (TURNS)
  assert(app.selectedParam() == (p0Sel + 1) % 3);
  const int beforeTurns = eng.getParam(1);
  feed(app, eng, now, 10, 2, makeStick(), makePad());
  feed(app, eng, now, 10, 1, makeStick(true, false, +0.9f, 0.0f), makePad());
  assert(eng.getParam(1) == beforeTurns + 1);
  feed(app, eng, now, 10, 1, makeStick(), makePad());

  // Solo START again exits Advanced mode back to Speed + Zoom!
  feed(app, eng, now, 10, 2, makeStick(), makePad(true, 1u << kPinStart));
  feed(app, eng, now, 10, 1, makeStick(), makePad());
  assert(!app.advancedParamMode());

  // 5. Reconnect while Right stick deflected MUST latch until neutral!
  feed(app, eng, now, 10, 1, makeStick(false), makePad());
  StickSample rec = makeStick(true, false, +0.95f, +0.95f);
  rec.justConnected = true;
  app.onInputPoll(now + 10, rec, makePad(), false, eng);
  now += 10;
  assert(std::fabs(app.zoom() - 1.0f) < 1e-5f);
  eng.release();
}

int main() {
  testPlayNavigationAndBoundedRepeats();
  testChordEdgeConsumptionDisconnectAndWrap();
  testSuiteAdapterHook();
  testKeyAutoplayAndControllers();
  testQwiicZoomSpeedSpiralReverseAndAdvancedStartMode();
  std::printf("PASS all Dither Gallery UI, Common Menu, chord, and adapter checks\n");
  return 0;
}
