// SPDX-License-Identifier: MIT
#include "../firmware/RlcdSuite/SuiteMetadata.h"
#include "../firmware/RlcdSuite/SuiteRouter.h"
#include "../firmware/RlcdSuite/SuiteAudioGate.h"
#include "../firmware/RoadChase/panel/PanelPacking.h"

#include <array>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

namespace {
using namespace rlcd_suite;
using namespace road_chase;

class SuiteMockI2c final : public I2cBus {
 public:
  bool stickOnline = true;
  uint16_t rawX = 512;
  uint16_t rawY = 512;
  bool clickDown = false;

  bool padOnline = true;
  uint32_t padDownMask = 0;
  uint16_t padRawX = 512;
  uint16_t padRawY = 512;

  bool write(uint8_t addr, const uint8_t*, size_t) override {
    return addr == kPadAddr && padOnline;
  }

  bool writeRead(uint8_t addr,
                 const uint8_t* tx,
                 size_t txLen,
                 uint8_t* rx,
                 size_t rxLen,
                 uint32_t) override {
    if (addr == kStickAddr && stickOnline && txLen == 1 && tx[0] == 0x00 && rxLen == 8) {
      rx[0] = kStickExpectedId;
      rx[1] = 2;
      rx[2] = 6;
      rx[3] = uint8_t((rawX << 6) >> 8);
      rx[4] = uint8_t((rawX << 6) & 0xC0);
      rx[5] = uint8_t((rawY << 6) >> 8);
      rx[6] = uint8_t((rawY << 6) & 0xC0);
      rx[7] = clickDown ? 0x00 : 0x01;
      return true;
    }
    if (addr == kPadAddr && padOnline && txLen == 2) {
      if (tx[0] == 0x00 && tx[1] == 0x02 && rxLen == 4) {
        rx[0] = uint8_t(kPadExpectedProduct >> 8);
        rx[1] = uint8_t(kPadExpectedProduct & 0xFF);
        rx[2] = 0x20;
        rx[3] = 0x26;
        return true;
      }
      if (tx[0] == 0x01 && tx[1] == 0x04 && rxLen == 4) {
        const uint32_t levels = ~padDownMask;
        rx[0] = uint8_t((levels >> 24) & 0xFF);
        rx[1] = uint8_t((levels >> 16) & 0xFF);
        rx[2] = uint8_t((levels >> 8) & 0xFF);
        rx[3] = uint8_t(levels & 0xFF);
        return true;
      }
      if (tx[0] == kSeesawAdcBase &&
          tx[1] == uint8_t(kSeesawAdcChannelOffset + kSeesawAdcPinX) && rxLen == 2) {
        rx[0] = uint8_t(padRawX >> 8);
        rx[1] = uint8_t(padRawX & 0xFF);
        return true;
      }
      if (tx[0] == kSeesawAdcBase &&
          tx[1] == uint8_t(kSeesawAdcChannelOffset + kSeesawAdcPinY) && rxLen == 2) {
        rx[0] = uint8_t(padRawY >> 8);
        rx[1] = uint8_t(padRawY & 0xFF);
        return true;
      }
    }
    return false;
  }

  void delayUs(uint32_t) override {}
};

uint32_t padBit(uint8_t pin) { return 1u << pin; }

void stepTick(SuiteRouter& router,
              RoadChaseControllers& ctrl,
              SuiteMockI2c& bus,
              uint32_t nowMs) {
  StickSample stick;
  PadEvents pad;
  if (ctrl.poll(nowMs, bus, stick, pad)) {
    router.onInputPoll(nowMs, stick, pad);
  }
}

void tapButton(SuiteRouter& router,
               RoadChaseControllers& ctrl,
               SuiteMockI2c& bus,
               uint32_t& nowMs,
               uint32_t mask,
               uint32_t holdMs = 40) {
  bus.padDownMask = mask;
  for (uint32_t t = 0; t < holdMs; t += 10) {
    nowMs += 10;
    stepTick(router, ctrl, bus, nowMs);
  }
  bus.padDownMask = 0;
  for (int i = 0; i < 4; ++i) {
    nowMs += 10;
    stepTick(router, ctrl, bus, nowMs);
  }
}

void testRegistryAndColdBoot() {
  assert(std::string(suiteAppId) == "rlcd-suite");
  assert(std::string(suiteVersion) == "0.2.8");
  assert(std::string(dither_gallery::version) == "0.1.5");
  assert(std::string(vibes_app::version) == "0.1.2");
  assert(std::string(rlcd_suite::batteryText) == "BAT --");
  assert(kAppCount == 4);
  assert(std::string(kAppRegistry[0].appId) == "road-chase");
  assert(std::string(kAppRegistry[0].version) == road_chase::version);
  assert(std::string(kAppRegistry[1].appId) == "animatronic-eyes-1");
  assert(std::string(kAppRegistry[1].version) == rlcd_eyes::version);
  assert(std::string(kAppRegistry[2].appId) == "dither-gallery");
  assert(std::string(kAppRegistry[2].version) == dither_gallery::version);
  assert(std::string(kAppRegistry[3].appId) == "vibes-app");
  assert(std::string(kAppRegistry[3].version) == vibes_app::version);
  for (const auto& entry : kAppRegistry) {
    const std::string id(entry.appId);
    assert(id.find("sketch") == std::string::npos);
    assert(id.find("music") == std::string::npos);
  }

  SuiteMockI2c bus;
  RoadChaseControllers ctrl;
  SuiteRouter router;
  uint32_t nowMs = 1000;
  router.reset(nowMs, 0x1234567u);
  stepTick(router, ctrl, bus, nowMs);  // Initial clean online poll
  stepTick(router, ctrl, bus, nowMs);

  assert(router.route() == ROUTE_MENU);
  assert(router.selectedIndex() == 0);
  assert(!router.hasReturnApp());
  assert(router.overlayVisible());

  // B on cold boot must stay safely in menu because no app was launched yet.
  tapButton(router, ctrl, bus, nowMs, padBit(kPinB));
  assert(router.route() == ROUTE_MENU);
  assert(!router.hasReturnApp());

  // Stick Up/Down wraps/moves selection cleanly; deadzone noise ignored.
  bus.padRawY = 512 + 40;
  nowMs += 10;
  stepTick(router, ctrl, bus, nowMs);
  assert(router.selectedIndex() == 0);

  bus.padRawY = 100;  // Left gamepad Down -> next item (EYES 1)
  for (int i = 0; i < 4; ++i) {
    nowMs += 10;
    stepTick(router, ctrl, bus, nowMs);
  }
  assert(router.selectedIndex() == 1);

  bus.padRawY = 512;
  nowMs += 30;
  stepTick(router, ctrl, bus, nowMs);

  // Right stick Up selects ROADCHASE again.
  bus.rawX = 950;  // Right stick Up
  for (int i = 0; i < 4; ++i) {
    nowMs += 10;
    stepTick(router, ctrl, bus, nowMs);
  }
  assert(router.selectedIndex() == 0);
  bus.rawX = 512;
  nowMs += 30;
  stepTick(router, ctrl, bus, nowMs);

  std::puts("PASS registry, cold boot menu, and stick selection");
}

void testChordHoldDisambiguationAndWrap() {
  SuiteMockI2c bus;
  RoadChaseControllers ctrl;
  SuiteRouter router;

  // Test cold boot with SELECT+START already held: must NOT launch or trigger chord until released.
  uint32_t nowMs = 0xFFFFFF00u - 200u;
  bus.padDownMask = padBit(kPinSelect) | padBit(kPinStart);
  router.reset(nowMs, 0x1234567u);
  for (int i = 0; i < 120; ++i) {
    nowMs += 10;
    stepTick(router, ctrl, bus, nowMs);
  }
  assert(router.route() == ROUTE_MENU);
  bus.padDownMask = 0;
  for (int i = 0; i < 4; ++i) {
    nowMs += 10;
    stepTick(router, ctrl, bus, nowMs);
  }

  // Launch ROADCHASE (selectedIndex == 0) with A tap, then start PLAY with A tap.
  tapButton(router, ctrl, bus, nowMs, padBit(kPinA));
  assert(router.route() == ROUTE_ROADCHASE);
  assert(router.hasReturnApp());
  tapButton(router, ctrl, bus, nowMs, padBit(kPinA));
  assert(router.roadChase().game().state == ST_PLAY);
  const Special initialSp = router.roadChase().game().pl.sp;

  // Early release of chord (< 800 ms) must NOT open menu and must NOT pause/cycle gadget!
  bus.padDownMask = padBit(kPinSelect);
  nowMs += 10;
  stepTick(router, ctrl, bus, nowMs);
  nowMs += 30;
  bus.padDownMask = padBit(kPinSelect) | padBit(kPinStart);  // Staggered 30 ms
  for (uint32_t t = 0; t < 500; t += 10) {
    nowMs += 10;
    stepTick(router, ctrl, bus, nowMs);
  }
  assert(router.route() == ROUTE_ROADCHASE);
  bus.padDownMask = 0;
  for (int i = 0; i < 5; ++i) {
    nowMs += 10;
    stepTick(router, ctrl, bus, nowMs);
  }
  assert(router.roadChase().game().state == ST_PLAY);
  assert(router.roadChase().game().pl.sp == initialSp);

  // Non-centered stick blocks chord even when held >= 900 ms.
  bus.padRawX = 950;
  bus.padDownMask = padBit(kPinSelect) | padBit(kPinStart);
  for (uint32_t t = 0; t < 950; t += 10) {
    nowMs += 10;
    stepTick(router, ctrl, bus, nowMs);
  }
  assert(router.route() == ROUTE_ROADCHASE);
  bus.padRawX = 512;
  bus.padDownMask = 0;
  for (int i = 0; i < 5; ++i) {
    nowMs += 10;
    stepTick(router, ctrl, bus, nowMs);
  }

  // Disconnect mid-hold cancels chord cleanly and reconnection latches held buttons.
  bus.padDownMask = padBit(kPinSelect) | padBit(kPinStart);
  for (uint32_t t = 0; t < 500; t += 10) {
    nowMs += 10;
    stepTick(router, ctrl, bus, nowMs);
  }
  bus.padOnline = false;
  nowMs += 10;
  stepTick(router, ctrl, bus, nowMs);
  nowMs += 1020;  // retry window
  bus.padOnline = true;
  for (uint32_t t = 0; t < 900; t += 10) {
    nowMs += 10;
    stepTick(router, ctrl, bus, nowMs);
  }
  assert(router.route() == ROUTE_ROADCHASE);  // Must wait for release after reconnect!
  bus.padDownMask = 0;
  for (int i = 0; i < 5; ++i) {
    nowMs += 10;
    stepTick(router, ctrl, bus, nowMs);
  }

  // Wrap-safe SELECT+START centered-stick hold across uint32_t 0xFFFFFF00 -> +850 ms:
  // First stagger SELECT then START by 40 ms cleanly across rollover.
  RoadChaseControllers ctrlWrap;
  nowMs = 0xFFFFFF80u;
  router.reset(nowMs, 0x1234567u);
  stepTick(router, ctrlWrap, bus, nowMs);
  tapButton(router, ctrlWrap, bus, nowMs, padBit(kPinA));  // Launch ROADCHASE
  tapButton(router, ctrlWrap, bus, nowMs, padBit(kPinA));  // Start PLAY
  const Special spBefore = router.roadChase().game().pl.sp;

  nowMs = 0xFFFFFE00u;
  stepTick(router, ctrlWrap, bus, nowMs);
  bus.padDownMask = padBit(kPinSelect);
  nowMs += 10;
  stepTick(router, ctrlWrap, bus, nowMs);
  nowMs += 30;
  bus.padDownMask = padBit(kPinSelect) | padBit(kPinStart);
  bool opened = false;
  for (uint32_t t = 0; t < 900; t += 10) {
    nowMs += 10;
    stepTick(router, ctrlWrap, bus, nowMs);
    if (router.route() == ROUTE_MENU) {
      opened = true;
      break;
    }
  }
  assert(opened);
  // Edges must have been consumed: RoadChase was suspended to ST_PAUSE by the router, and sp unchanged!
  assert(router.roadChase().game().pl.sp == spBefore);

  // Holding chord even longer must NOT relaunch or flap!
  for (uint32_t t = 0; t < 1200; t += 10) {
    nowMs += 10;
    stepTick(router, ctrlWrap, bus, nowMs);
  }
  assert(router.route() == ROUTE_MENU);
  bus.padDownMask = 0;
  for (int i = 0; i < 5; ++i) {
    nowMs += 10;
    stepTick(router, ctrlWrap, bus, nowMs);
  }

  // B from menu returns cleanly to ROADCHASE (paused, same session)!
  tapButton(router, ctrlWrap, bus, nowMs, padBit(kPinB));
  assert(router.route() == ROUTE_ROADCHASE);
  assert(router.roadChase().game().state == ST_PAUSE);

  std::puts("PASS SELECT+START 0.8s chord, edge disambiguation, reconnect latch & millis wrap");
}

void testRoadChaseSuspendResumeAndAudioIsolation() {
  SuiteMockI2c bus;
  RoadChaseControllers ctrl;
  SuiteRouter router;
  RoadChaseSynth synth;
  synth.reset(0x9E3779B9u);

  uint32_t nowMs = 5000;
  router.reset(nowMs, 0xCAFE2026u);
  stepTick(router, ctrl, bus, nowMs);                     // Initial clean online poll
  tapButton(router, ctrl, bus, nowMs, padBit(kPinA));     // Enter ROADCHASE
  tapButton(router, ctrl, bus, nowMs, padBit(kPinA));     // Start CREATIVE PLAY
  assert(router.roadChase().game().state == ST_PLAY);

  // Drive + fire cannon + adjust volume + disable music OFF via Pause to test settings persistence.
  tapButton(router, ctrl, bus, nowMs, padBit(kPinStart));  // ST_PAUSE
  assert(router.roadChase().game().state == ST_PAUSE);
  bus.rawX = 100;  // Pause volume +1 steps at 10 ms ticks
  for (int i = 0; i < 65; ++i) {
    nowMs += 10;
    stepTick(router, ctrl, bus, nowMs);
  }
  bus.rawX = 512;
  nowMs += 10;
  stepTick(router, ctrl, bus, nowMs);
  tapButton(router, ctrl, bus, nowMs, padBit(kPinX));  // Toggle music OFF
  const uint8_t savedVol = router.roadChase().game().audio.volume;
  const bool savedMusic = router.roadChase().game().audio.musicEnabled;
  assert(savedVol > kAudioDefaultVolume);
  assert(!savedMusic);
  tapButton(router, ctrl, bus, nowMs, padBit(kPinStart));  // Resume ST_PLAY
  assert(router.roadChase().game().state == ST_PLAY);

  // Drive with throttle + fire cannon to accrue score, distance & audio event(s)
  bus.padDownMask = padBit(kPinA);
  bus.rawX = 900;
  for (int i = 0; i < 400; ++i) {
    nowMs += 10;
    stepTick(router, ctrl, bus, nowMs);
  }
  bus.padDownMask = 0;
  bus.rawX = 512;
  for (int i = 0; i < 4; ++i) {
    nowMs += 10;
    stepTick(router, ctrl, bus, nowMs);
  }

  uint32_t lastAudioSeq = 0;
  AudioSyncSnapshot sync{};
  router.fillAudioSync(lastAudioSeq, sync);
  int16_t pcm[kAudioBlockFrames * 2]{};
  synth.applySync(sync);
  synth.renderBlock(sync, pcm, kAudioBlockFrames);
  assert(router.roadChase().game().score > 0);
  assert(router.roadChase().game().distanceMeters() > 0);

  // Open menu via 0.8s SELECT+START hold -> pauses & suspends RoadChase cleanly
  bus.padDownMask = padBit(kPinSelect) | padBit(kPinStart);
  for (int i = 0; i < 86; ++i) {
    nowMs += 10;
    stepTick(router, ctrl, bus, nowMs);
  }
  assert(router.route() == ROUTE_MENU);
  const uint32_t savedScore = router.roadChase().game().score;
  const uint32_t savedDist = router.roadChase().game().distanceMeters();
  const int savedScene = router.roadChase().game().sceneIdx;
  bus.padDownMask = 0;
  for (int i = 0; i < 5; ++i) {
    nowMs += 10;
    stepTick(router, ctrl, bus, nowMs);
  }

  // Audio in MENU must mute and flush any pending SFX burst to exact silence.
  for (int b = 0; b < 30; ++b) {
    router.fillAudioSync(lastAudioSeq, sync);
    assert(sync.settings.muted);
    assert(!sync.musicShouldPlay);
    assert(!sync.engineShouldPlay);
    assert(sync.newEventCount == 0);
    synth.applySync(sync);
    synth.renderBlock(sync, pcm, kAudioBlockFrames);
  }
  assert(synth.lastPeakAbs() == 0);

  // Switch to EYES 1 for 45 seconds (> 30s idle AUTO threshold!): RoadChase state must stay frozen!
  bus.padRawY = 100;
  for (int i = 0; i < 4; ++i) {
    nowMs += 10;
    stepTick(router, ctrl, bus, nowMs);
  }
  bus.padRawY = 512;
  tapButton(router, ctrl, bus, nowMs, padBit(kPinA));
  assert(router.route() == ROUTE_EYES1);

  for (int i = 0; i < 4500; ++i) {
    nowMs += 10;
    stepTick(router, ctrl, bus, nowMs);
    if ((i % 40) == 0) {
      router.fillAudioSync(lastAudioSeq, sync);
      assert(sync.settings.muted && !sync.musicShouldPlay && !sync.engineShouldPlay && sync.newEventCount == 0);
      synth.applySync(sync);
      synth.renderBlock(sync, pcm, kAudioBlockFrames);
      assert(synth.lastPeakAbs() == 0);
    }
  }

  // Open Menu -> re-select ROADCHASE -> verify zero catchup, paused state, score & settings preserved!
  bus.padDownMask = padBit(kPinSelect) | padBit(kPinStart);
  for (int i = 0; i < 86; ++i) {
    nowMs += 10;
    stepTick(router, ctrl, bus, nowMs);
  }
  assert(router.route() == ROUTE_MENU);
  bus.padDownMask = 0;
  for (int i = 0; i < 5; ++i) {
    nowMs += 10;
    stepTick(router, ctrl, bus, nowMs);
  }

  bus.rawX = 950;  // Up to ROADCHASE
  for (int i = 0; i < 4; ++i) {
    nowMs += 10;
    stepTick(router, ctrl, bus, nowMs);
  }
  bus.rawX = 512;
  tapButton(router, ctrl, bus, nowMs, padBit(kPinA));
  assert(router.route() == ROUTE_ROADCHASE);
  assert(router.roadChase().game().state == ST_PAUSE);
  assert(router.roadChase().game().mode == MODE_CREATIVE);
  assert(router.roadChase().game().score == savedScore);
  assert(router.roadChase().game().distanceMeters() == savedDist);
  assert(router.roadChase().game().sceneIdx == savedScene);
  assert(router.roadChase().game().audio.volume == savedVol);
  assert(router.roadChase().game().audio.musicEnabled == savedMusic);
  assert(router.roadChase().scheduler().telemetry().inputMaxGapMs <= 20u);

  router.fillAudioSync(lastAudioSeq, sync);
  assert(sync.settings.volume == savedVol);
  assert(sync.settings.musicEnabled == savedMusic);
  assert(sync.newEventCount == 0);  // No stale SFX replay burst!

  std::puts("PASS RoadChase suspend/resume without time catchup and silent Menu/Eyes1 audio");
}

void testEyes1BehaviorRendererAndPacking() {
  SuiteRenderScratch scratch;
  SuiteMockI2c bus;
  RoadChaseControllers ctrl;
  SuiteRouter router;
  uint32_t nowMs = 1000;
  router.reset(nowMs, 0x1234567u);
  stepTick(router, ctrl, bus, nowMs);  // Initial clean online poll

  // Navigate to EYES 1 and launch
  bus.padRawY = 100;
  for (int i = 0; i < 4; ++i) {
    nowMs += 10;
    stepTick(router, ctrl, bus, nowMs);
  }
  bus.padRawY = 512;
  tapButton(router, ctrl, bus, nowMs, padBit(kPinA));
  assert(router.route() == ROUTE_EYES1);
  assert(router.eyes().personality() == 1);  // CURIOUS

  // Capture menu, RoadChase & Eyes1 frames and verify real Eyes renderer + U8G2_R1 packing
  SuiteSnapshot snap{};
  DisplayFrame eyesFrame;
  router.takeSnapshot(nowMs, snap);
  renderSuiteFrame(snap, eyesFrame, scratch);

  // Canonical black polarity: bottom corner must be dark (false); left eye white ring near (88,150) radius..
  // At center (88,150) pupil is dark (false), sclera at (120,150) is white (true)!
  assert(!eyesFrame.isWhite(0, 299));
  assert(!eyesFrame.isWhite(88, 150));
  assert(eyesFrame.isWhite(120, 150));
  assert(eyesFrame.isWhite(312 + 32, 150));  // right eye sclera (+8.125 logical px > pupil radius 8)

  // Compare pixel-for-pixel against direct rlcd_eyes::renderNative output!
  uint8_t nativeBuf[rlcd_eyes::frameBytes]{};
  rlcd_eyes::renderNative(snap.eyesPose, snap.eyesVirtualMs, nativeBuf, false);
  auto nativeLit = [&](int x, int y) {
    return (nativeBuf[(x >> 1) * 75 + ((299 - y) >> 2)] & (128u >> (((299 - y) & 3) * 2 + (x & 1)))) != 0;
  };
  for (int y = 40; y < 256; ++y) {
    for (int x = 0; x < 400; ++x) {
      assert(eyesFrame.isWhite(x, y) == nativeLit(x, y));
    }
  }

  // Toggle overlay with Y in EYES1: Eyes pixel positions and Companion mood must NOT shift!
  const int moodBefore0 = snap.eyesPose.mood[0];
  const int moodBefore1 = snap.eyesPose.mood[1];
  tapButton(router, ctrl, bus, nowMs, padBit(kPinY));
  assert(!router.overlayVisible());
  SuiteSnapshot snapNoHdr{};
  DisplayFrame eyesNoHdr;
  router.takeSnapshot(nowMs, snapNoHdr);
  renderSuiteFrame(snapNoHdr, eyesNoHdr, scratch);
  assert(snapNoHdr.eyesPose.mood[0] == moodBefore0);
  assert(snapNoHdr.eyesPose.mood[1] == moodBefore1);
  assert(eyesNoHdr.isWhite(120, 150));
  // Persistent bottom-right FPS gauge remains visible under Y Performance mode without moving Eyes above y=275.
  rlcd_eyes::renderNative(snapNoHdr.eyesPose, snapNoHdr.eyesVirtualMs, nativeBuf, false);
  for (int y = 0; y < 275; ++y) {
    for (int x = 0; x < 400; ++x) assert(eyesNoHdr.isWhite(x, y) == nativeLit(x, y));
  }
  for (int y = 275; y < 300; ++y) {
    for (int x = 0; x < 266; ++x) assert(eyesNoHdr.isWhite(x, y) == nativeLit(x, y));
  }
  int gaugeInkOnEyes = 0;
  for (int y = 275; y <= 298; ++y) {
    for (int x = 270; x <= 393; ++x) {
      if (eyesNoHdr.isWhite(x, y)) ++gaugeInkOnEyes;
    }
  }
  assert(gaugeInkOnEyes > 20);


  // Cycle personality with solo SELECT tap: 1 -> 2 -> 3 -> 1
  tapButton(router, ctrl, bus, nowMs, padBit(kPinSelect), 40);
  assert(router.eyes().personality() == 2);  // DREAMY
  tapButton(router, ctrl, bus, nowMs, padBit(kPinSelect), 40);
  assert(router.eyes().personality() == 3);  // CHEEKY
  tapButton(router, ctrl, bus, nowMs, padBit(kPinSelect), 40);
  assert(router.eyes().personality() == 1);  // CURIOUS

  // Pack all 3 routes cleanly into ST7305_U8g2 buffer with guard canaries
  std::array<uint8_t, size_t(kSt7305BufferBytes) + 2> guarded{};
  guarded.front() = 0xA5;
  guarded.back() = 0x5A;
  uint8_t* ubuf = guarded.data() + 1;
  std::memset(ubuf, 0xFF, size_t(kSt7305BufferBytes));
  packToU8g2R1(eyesFrame, ubuf, size_t(kSt7305BufferBytes));
  assert(guarded.front() == 0xA5 && guarded.back() == 0x5A);

  std::puts("PASS canonical Eyes1 behavior, pixel-exact NativeEyes decode, Y header invariance & U8G2 packing");
}

void testConnectionTransitionCancelsChord() {
  for (int lost = 0; lost < 2; ++lost) {
    for (uint32_t held : {500u, 790u}) {
      SuiteRouter router; router.reset(0);
      StickSample stick{}; stick.online = true;
      PadEvents pad{}; pad.online = true;
      uint32_t now = 0;
      auto tick = [&]() { now += 10; router.onInputPoll(now, stick, pad); };
      tick(); tick();
      pad.downMask = padBit(kPinA); tick();
      pad.downMask = 0; tick();
      assert(router.route() == ROUTE_ROADCHASE);
      pad.downMask = padBit(kPinSelect) | padBit(kPinStart);
      for (uint32_t t = 0; t < held; t += 10) tick();
      if (lost == 0) stick.online = false; else pad.online = false;
      for (int t = 0; t < 100; ++t) tick();
      assert(router.route() == ROUTE_ROADCHASE);
      stick.online = pad.online = true;
      if (lost == 0) stick.justConnected = true; else pad.justConnected = true;
      tick(); stick.justConnected = pad.justConnected = false;
      for (int t = 0; t < 100; ++t) tick();
      assert(router.route() == ROUTE_ROADCHASE);
      pad.downMask = 0; tick(); tick();
      pad.downMask = padBit(kPinSelect) | padBit(kPinStart);
      for (int t = 0; t < 82; ++t) tick();
      assert(router.route() == ROUTE_MENU);
    }
  }
  std::puts("PASS either controller loss/reconnect cancels chord until fresh release");
}

void testAudioTransitionDiscardsVoices() {
  RoadChaseSynth synth; SuiteAudioGate gate;
  AudioSyncSnapshot sync{}; sync.settings.volume = 10;
  sync.musicShouldPlay = sync.engineShouldPlay = false;
  int16_t pcm[kAudioBlockFrames * 2]{};
  gate.prepare(synth, 1, sync);
  synth.triggerSfx(SFX_GAME_OVER);
  synth.renderBlock(sync, pcm, kAudioBlockFrames);
  assert(synth.lastPeakAbs() > 0);
  sync.settings.muted = true;
  gate.prepare(synth, 2, sync);
  for (int i = 0; i < 7; ++i) {
    synth.renderBlock(sync, pcm, kAudioBlockFrames);
    assert(synth.lastPeakAbs() == 0);
  }
  sync.settings.muted = false;
  gate.prepare(synth, 3, sync);
  synth.renderBlock(sync, pcm, kAudioBlockFrames);
  assert(synth.lastPeakAbs() == 0);
  assert(sync.settings.volume == 10 && !sync.settings.muted);
  // Exit and re-enter between audio blocks: generation advances twice.
  synth.triggerSfx(SFX_GAME_OVER);
  synth.renderBlock(sync, pcm, kAudioBlockFrames);
  assert(synth.lastPeakAbs() > 0);
  sync.newEventCount = 1; sync.newEvents[0] = SFX_GAME_OVER;
  gate.prepare(synth, 5, sync);
  synth.applySync(sync); synth.renderBlock(sync, pcm, kAudioBlockFrames);
  assert(sync.newEventCount == 0 && synth.lastPeakAbs() == 0);
  // Real router increments on both boundaries, even if final route is unchanged.
  SuiteRouter router; router.reset(0);
  StickSample stick{}; stick.online = true;
  PadEvents pad{}; pad.online = true;
  router.onInputPoll(10, stick, pad);
  pad.downMask = padBit(kPinA); router.onInputPoll(20, stick, pad);
  const uint32_t first = router.audioGeneration();
  pad.downMask = 0; router.onInputPoll(30, stick, pad);
  pad.downMask = padBit(kPinSelect) | padBit(kPinStart);
  for (uint32_t now=40; now<=850; now+=10) router.onInputPoll(now, stick, pad);
  assert(router.route() == ROUTE_MENU && router.audioGeneration() == first+1);
  pad.downMask = 0; router.onInputPoll(860, stick, pad);
  pad.downMask = padBit(kPinB); router.onInputPoll(870, stick, pad);
  assert(router.route() == ROUTE_ROADCHASE && router.audioGeneration() == first+2);
  std::puts("PASS quick app switching clears old voices/events without changing audio settings");
}

void testDitherGallerySuiteIntegration() {
  SuiteRenderScratch scratch;
  assert(scratch.ensureDitherInitialized());
  SuiteMockI2c bus;
  RoadChaseControllers ctrl;
  SuiteRouter router;
  uint32_t nowMs = 2000;
  router.reset(nowMs, 0xABCD1234u);
  stepTick(router, ctrl, bus, nowMs);

  // Navigate Down twice -> DITHER (index 2), launch while stick slightly held right to test axis latch.
  bus.padRawY = 100;
  for (int i = 0; i < 4; ++i) { nowMs += 10; stepTick(router, ctrl, bus, nowMs); }
  bus.padRawY = 512;
  nowMs += 30;
  stepTick(router, ctrl, bus, nowMs);
  bus.padRawY = 100;
  for (int i = 0; i < 4; ++i) { nowMs += 10; stepTick(router, ctrl, bus, nowMs); }
  assert(router.selectedIndex() == 2);
  bus.padRawY = 512;
  bus.padRawX = 100;  // Held right on pad while launching A!
  tapButton(router, ctrl, bus, nowMs, padBit(kPinA));
  assert(router.route() == ROUTE_DITHER);
  // Held padRawX must NOT jump away from initial Plasma effect until stick returns to neutral!
  assert(router.dither().app().effect() == dither_gallery::EffectId::Plasma);
  bus.padRawX = 512;
  nowMs += 30;
  stepTick(router, ctrl, bus, nowMs);

  // Now centered -> move Left stick Right -> Noise; Left stick Down -> Floyd.
  bus.padRawX = 100;  // Pad vx = -decodeAxis(100) = +1 (Right)
  for (int i = 0; i < 4; ++i) { nowMs += 10; stepTick(router, ctrl, bus, nowMs); }
  assert(router.dither().app().effect() == dither_gallery::EffectId::Noise);
  bus.padRawX = 512;
  nowMs += 30;
  stepTick(router, ctrl, bus, nowMs);

  // Move Right stick Right -> Noise FLICKER (params[1] 10 -> 11), Up -> Zoom 1.0x -> 1.25x,
  // and verify solo START tap through SuiteRouter chord disambiguation enters Advanced Params Mode!
  dither_gallery::GallerySnapshot dgPlay{};
  uint32_t dgPlayVms = 0;
  router.dither().takeSnapshot(nowMs, true, dgPlay, dgPlayVms);
  const int flicker0 = dgPlay.params[1];
  bus.rawY = 100;  // Stick vx = -decodeAxis(100) = +1 (Right)
  for (int i = 0; i < 4; ++i) { nowMs += 10; stepTick(router, ctrl, bus, nowMs); }
  bus.rawY = 512;
  nowMs += 30;
  stepTick(router, ctrl, bus, nowMs);
  router.dither().takeSnapshot(nowMs, true, dgPlay, dgPlayVms);
  assert(dgPlay.params[1] == flicker0 + 1);

  bus.rawX = 924;  // Stick vy = +decodeAxis(924) = +1 (Up -> Zoom In)
  for (int i = 0; i < 4; ++i) { nowMs += 10; stepTick(router, ctrl, bus, nowMs); }
  bus.rawX = 512;
  nowMs += 30;
  stepTick(router, ctrl, bus, nowMs);
  assert(std::fabs(router.dither().app().zoom() - 1.25f) < 1e-5f);

  tapButton(router, ctrl, bus, nowMs, padBit(kPinStart), 40);
  for (int i = 0; i < 16; ++i) { nowMs += 10; stepTick(router, ctrl, bus, nowMs); }
  assert(router.dither().app().advancedParamMode());
  assert(router.route() == ROUTE_DITHER);  // Solo START did not open Suite Menu!
  tapButton(router, ctrl, bus, nowMs, padBit(kPinStart), 40);
  for (int i = 0; i < 16; ++i) { nowMs += 10; stepTick(router, ctrl, bus, nowMs); }
  assert(!router.dither().app().advancedParamMode());

  // Right Stick Click resets Noise params and zoom back to 1.00x cleanly.
  bus.clickDown = true;
  for (int i = 0; i < 4; ++i) { nowMs += 10; stepTick(router, ctrl, bus, nowMs); }
  bus.clickDown = false;
  for (int i = 0; i < 4; ++i) { nowMs += 10; stepTick(router, ctrl, bus, nowMs); }
  router.dither().takeSnapshot(nowMs, true, dgPlay, dgPlayVms);
  assert(dgPlay.params[1] == flicker0);
  assert(std::fabs(router.dither().app().zoom() - 1.0f) < 1e-5f);

  // Y toggles global overlay ONCE (no double toggle inside Dither!).
  assert(router.overlayVisible());
  tapButton(router, ctrl, bus, nowMs, padBit(kPinY));
  assert(!router.overlayVisible());
  tapButton(router, ctrl, bus, nowMs, padBit(kPinY));
  assert(router.overlayVisible());

  // Pause via A, render Dither frame into DisplayFrame and confirm audio is strictly muted.
  tapButton(router, ctrl, bus, nowMs, padBit(kPinA));
  assert(!router.dither().app().isPlaying());
  SuiteSnapshot snap{};
  DisplayFrame ditherFrame;
  router.takeSnapshot(nowMs, snap);
  renderSuiteFrame(snap, ditherFrame, scratch);
  const uint32_t h1 = ditherFrame.fnv1aHash();
  uint32_t seq = 0;
  AudioSyncSnapshot aud{};
  router.fillAudioSync(seq, aud);
  assert(aud.settings.muted && !aud.musicShouldPlay && aud.newEventCount == 0);

  const dither_gallery::EffectId savedEff = router.dither().app().effect();
  dither_gallery::GallerySnapshot dgSnapBefore{};
  uint32_t vmsBefore = 0;
  router.dither().takeSnapshot(nowMs, true, dgSnapBefore, vmsBefore);

  // Open Dither's in-app Common Menu via solo SELECT tap -> Apps -> select ROADCHASE (real switch!).
  tapButton(router, ctrl, bus, nowMs, padBit(kPinSelect), 40);
  //Wait 160ms for 150ms solo SELECT disambiguation timeout if needed
  for (int i = 0; i < 16; ++i) { nowMs += 10; stepTick(router, ctrl, bus, nowMs); }
  assert(router.dither().app().menuOpen());
  // Cursor 0=Return to play, 1=Apps
  bus.padRawY = 100;
  for (int i = 0; i < 4; ++i) { nowMs += 10; stepTick(router, ctrl, bus, nowMs); }
  bus.padRawY = 512;
  tapButton(router, ctrl, bus, nowMs, padBit(kPinA));  // Enter Apps submenu (cursor 0 = ROADCHASE)
  tapButton(router, ctrl, bus, nowMs, padBit(kPinA));  // Launch ROADCHASE directly from Dither Apps!
  assert(router.route() == ROUTE_ROADCHASE);

  // Spend 20s in RoadChase, then return to DITHER via Suite Menu -> preserved paused state & no catchup!
  for (int i = 0; i < 200; ++i) { nowMs += 100; stepTick(router, ctrl, bus, nowMs); }
  bus.padDownMask = padBit(kPinSelect) | padBit(kPinStart);
  for (int i = 0; i < 86; ++i) { nowMs += 10; stepTick(router, ctrl, bus, nowMs); }
  assert(router.route() == ROUTE_MENU);
  bus.padDownMask = 0;
  for (int i = 0; i < 4; ++i) { nowMs += 10; stepTick(router, ctrl, bus, nowMs); }
  // Select DITHER (Down twice from ROADCHASE)
  bus.padRawY = 100;
  for (int i = 0; i < 4; ++i) { nowMs += 10; stepTick(router, ctrl, bus, nowMs); }
  bus.padRawY = 512; nowMs += 30; stepTick(router, ctrl, bus, nowMs);
  bus.padRawY = 100;
  for (int i = 0; i < 4; ++i) { nowMs += 10; stepTick(router, ctrl, bus, nowMs); }
  bus.padRawY = 512;
  tapButton(router, ctrl, bus, nowMs, padBit(kPinA));
  assert(router.route() == ROUTE_DITHER);
  assert(router.dither().app().effect() == savedEff);
  assert(!router.dither().app().isPlaying());

  SuiteSnapshot snapAfter{};
  DisplayFrame ditherAfter;
  router.takeSnapshot(nowMs, snapAfter);
  renderSuiteFrame(snapAfter, ditherAfter, scratch);
  assert(ditherAfter.fnv1aHash() == h1);

  // KEY GPIO18 fallback: short press advances Effect, 0.8s hold opens Suite Menu.
  StickSample neutralStick{}; neutralStick.online = true;
  PadEvents neutralPad{}; neutralPad.online = true;
  for (int i = 0; i < 4; ++i) { nowMs += 20; router.onInputPoll(nowMs, neutralStick, neutralPad, false); }
  for (int i = 0; i < 4; ++i) { nowMs += 20; router.onInputPoll(nowMs, neutralStick, neutralPad, true); }
  for (int i = 0; i < 4; ++i) { nowMs += 20; router.onInputPoll(nowMs, neutralStick, neutralPad, false); }
  assert(router.dither().app().effect() == dither_gallery::EffectId::Rain);
  for (int i = 0; i < 46; ++i) { nowMs += 20; router.onInputPoll(nowMs, neutralStick, neutralPad, true); }
  assert(router.route() == ROUTE_MENU);

  // Suspended telemetry uses the same frozen virtual clock after repeated visits.
  DitherSuiteAdapter clockAdapter;
  clockAdapter.reset(100);
  clockAdapter.suspend(200);
  clockAdapter.enter(10200, true);
  clockAdapter.suspend(10300);
  dither_gallery::GallerySnapshot clockSnapshot{};
  uint32_t frozenMs = 0;
  clockAdapter.takeSnapshot(20000, true, clockSnapshot, frozenMs);
  assert(frozenMs == 300);
  clockAdapter.enter(20300, true);
  clockAdapter.takeSnapshot(20400, true, clockSnapshot, frozenMs);
  assert(frozenMs == 400);

  std::puts("PASS DitherGallery suite integration, Y/chord suppression, Apps transition, KEY fallback & no catchup");
}

void testVibesSuiteIntegration() {
  SuiteMockI2c bus;
  RoadChaseControllers ctrl;
  SuiteRouter router;
  uint32_t nowMs = 3000;
  router.reset(nowMs, 0x561B3501u);
  stepTick(router, ctrl, bus, nowMs);

  // Navigate Down 3 times -> VIBES (index 3), launch with A.
  for (int step = 0; step < 3; ++step) {
    bus.padRawY = 100;
    for (int i = 0; i < 4; ++i) { nowMs += 10; stepTick(router, ctrl, bus, nowMs); }
    bus.padRawY = 512;
    nowMs += 30;
    stepTick(router, ctrl, bus, nowMs);
  }
  assert(router.selectedIndex() == 3);
  tapButton(router, ctrl, bus, nowMs, padBit(kPinA));
  assert(router.route() == ROUTE_VIBES);
  assert(router.vibes().app().mode() == vibes_app::VibesMode::Browse);

  // Audio remains muted while running Vibes in RlcdSuite.
  RoadChaseSynth synth;
  SuiteAudioGate audioGate;
  synth.reset(0x9E3779B9u);
  uint32_t lastSeq = 0;
  AudioSyncSnapshot audSyn{};
  int16_t pcm[kAudioBlockFrames * 2]{};
  router.fillAudioSync(lastSeq, audSyn);
  audioGate.prepare(synth, router.audioGeneration(), audSyn);
  assert(audSyn.settings.muted);
  synth.applySync(audSyn);
  synth.renderBlock(audSyn, pcm, kAudioBlockFrames);
  assert(synth.lastPeakAbs() == 0);

  // Browse -> Live (A) -> select Lenticular -> Info (X) -> Page -> Return -> Y Performance HUD toggle.
  tapButton(router, ctrl, bus, nowMs, padBit(kPinA));
  assert(router.vibes().app().mode() == vibes_app::VibesMode::Live);
  assert(router.vibes().app().selectSceneIndex(11));  // Lenticular
  tapButton(router, ctrl, bus, nowMs, padBit(kPinX));
  assert(router.vibes().app().mode() == vibes_app::VibesMode::Info);
  assert(router.vibes().app().infoPageCount() >= 3);
  tapButton(router, ctrl, bus, nowMs, padBit(kPinA));
  assert(router.vibes().app().infoPage() == 1);
  tapButton(router, ctrl, bus, nowMs, padBit(kPinB));
  assert(router.vibes().app().mode() == vibes_app::VibesMode::Live);

  tapButton(router, ctrl, bus, nowMs, padBit(kPinY));
  assert(!router.overlayVisible());
  assert(!router.vibes().app().overlayVisible());
  tapButton(router, ctrl, bus, nowMs, padBit(kPinY));
  assert(router.overlayVisible());

  // Shared DitherEngine memory verification: one DitherEngine shared cleanly across DITHER & VIBES!
  SuiteRenderScratch scratch;
  assert(scratch.ensureVibesInitialized());
  assert(scratch.vibesEngine.usingExternalGallery());
  assert(&scratch.vibesEngine.galleryEngine() == &scratch.ditherEngine);
  DisplayFrame df1{}, df2{};
  SuiteSnapshot snapV{}, snapD{};
  router.takeSnapshot(nowMs, snapV);
  renderSuiteFrame(snapV, df1, scratch);
  router.completeDisplayFrame(nowMs, 2u, true, snapV);
  assert(router.completedRoute() == ROUTE_VIBES);
  assert(router.completedVibesScene() == 11);

  // Switch via Vibes Common Menu Apps -> DITHER -> render -> return to VIBES without corrupting state!
  tapButton(router, ctrl, bus, nowMs, padBit(kPinSelect), 40);
  for (int i = 0; i < 16; ++i) { nowMs += 10; stepTick(router, ctrl, bus, nowMs); }
  assert(router.vibes().app().menuOpen());
  bus.padRawY = 100;
  for (int i = 0; i < 4; ++i) { nowMs += 10; stepTick(router, ctrl, bus, nowMs); }
  bus.padRawY = 512;
  tapButton(router, ctrl, bus, nowMs, padBit(kPinA));  // Enter Apps submenu
  for (int step = 0; step < 2; ++step) {
    bus.padRawY = 100;
    for (int i = 0; i < 4; ++i) { nowMs += 10; stepTick(router, ctrl, bus, nowMs); }
    bus.padRawY = 512;
    nowMs += 30;
    stepTick(router, ctrl, bus, nowMs);
  }
  tapButton(router, ctrl, bus, nowMs, padBit(kPinA));  // Launch DITHER (slot 2)
  assert(router.route() == ROUTE_DITHER);
  assert(router.vibes().isSuspended());
  assert(router.dither().app().effect() == dither_gallery::EffectId::Plasma);
  nowMs += 40;
  router.dither().app().setZoom(2.0f);
  router.takeSnapshot(nowMs, snapD);
  renderSuiteFrame(snapD, df2, scratch);
  assert(scratch.lastActiveRenderer == 1u);
  assert(scratch.ditherEngine.zoom() == 2.0f);
  assert(df1.fnv1aHash() != df2.fnv1aHash());

  // Switch back to VIBES via Dither Common Menu (solo SELECT -> Down to Apps -> A -> Down 3 -> A)!
  tapButton(router, ctrl, bus, nowMs, padBit(kPinSelect), 40);
  for (int i = 0; i < 16; ++i) { nowMs += 10; stepTick(router, ctrl, bus, nowMs); }
  assert(router.dither().app().menuOpen());
  bus.padRawY = 100;
  for (int i = 0; i < 4; ++i) { nowMs += 10; stepTick(router, ctrl, bus, nowMs); }
  bus.padRawY = 512;
  tapButton(router, ctrl, bus, nowMs, padBit(kPinA));  // Enter Apps submenu
  for (int step = 0; step < 3; ++step) {
    bus.padRawY = 100;
    for (int i = 0; i < 4; ++i) { nowMs += 10; stepTick(router, ctrl, bus, nowMs); }
    bus.padRawY = 512;
    nowMs += 30;
    stepTick(router, ctrl, bus, nowMs);
  }
  tapButton(router, ctrl, bus, nowMs, padBit(kPinA));  // Launch VIBES (slot 3)
  assert(router.route() == ROUTE_VIBES);
  assert(router.vibes().app().sceneIndex() == 11);
  nowMs += 40;
  router.takeSnapshot(nowMs, snapV);
  renderSuiteFrame(snapV, df1, scratch);
  assert(scratch.lastActiveRenderer == 2u);
  assert(scratch.ditherEngine.zoom() == 1.0f);
  assert(router.dither().app().zoom() == 2.0f);

  std::puts("PASS Vibes 4th app integration, shared DitherEngine handoff, audio quiet, & navigation");
}

void testSerialDeveloperProtocol() {
  SuiteRouter router;
  uint32_t nowMs = 100;
  router.reset(nowMs, 0x5555u);
  SuiteSerialFramer framer;

  auto feedLine = [&](const std::string& s, char* reply, size_t cap, bool& wantStatus) -> bool {
    bool emitted = false;
    wantStatus = false;
    reply[0] = '\0';
    for (unsigned char c : s) {
      SuiteSerialCommand cmd{};
      if (framer.pushByte(c, cmd)) {
        emitted = true;
        nowMs += 10;
        router.applySerialCommand(nowMs, cmd, reply, cap, wantStatus);
      }
    }
    return emitted;
  };

  char reply[SuiteRouter::kReplyCapacity]{};
  bool wantStatus = false;

  // Reject overlong line completely without executing prefix ("app dither ...")!
  std::string overlong = "app dither " + std::string(70, 'x') + "\n";
  assert(feedLine(overlong, reply, sizeof(reply), wantStatus));
  assert(std::string(reply).find("ERR overflow") == 0);
  assert(router.route() == ROUTE_MENU);  // Prefix NOT executed!

  // Reject malformed/negative/out-of-range/arbitrary commands cleanly
  const char* badCmds[] = {
      "app sketch\n",
      "app roadchase extra\n",
      "dither effect -1\n",
      "dither effect 8\n",
      "dither effect 99999999999999999999\n",
      "dither effect -99999999999999999999\n",
      "dither effect unknown\n",
      "dither algo -1\n",
      "dither algo 9\n",
      "dither algo 99999999999999999999\n",
      "dither param -1 5\n",
      "dither param 99999999999999999999 5\n",
      "dither param 2 5\n",   // Plasma only has 2 params (0, 1)
      "dither param 0 999\n", // Out of bounds [1..10]
      "dither param 0 2147483648\n",
      "dither param 0 99999999999999999999\n",
      "dither param 0 -99999999999999999999\n",
      "dither param 0 abc\n",
      "dither zoom\n",
      "dither zoom 0.5\n",
      "dither zoom 4.5\n",
      "dither zoom nan\n",
      "dither zoom inf\n",
      "dither zoom 2x\n",
      "dither autoplay 2\n",
      "overlay 2\n",
      "memread 0x1000\n",
      "app vibes extra\n",
      "vibes scene -1\n",
      "vibes scene 12\n",
      "vibes scene 99999999999999999999\n",
      "vibes scene unknown\n",
      "vibes algo -1\n",
      "vibes algo 9\n",
      "vibes param -1 1\n",
      "vibes param 3 10\n",
      "vibes param 0 9999\n",
      "vibes param 0 2147483648\n",
      "vibes param 0 abc\n",
      "vibes infopage -1\n",
      "vibes infopage 99\n",
      "vibes bogus\n",
      "perf\n",
      "perf bogus\n",
      "perf status extra\n",
      "perf reset 1\n",
  };
  for (const char* bad : badCmds) {
    assert(feedLine(bad, reply, sizeof(reply), wantStatus));
    assert(std::string(reply).find("ERR ") == 0);
  }
  assert(router.route() == ROUTE_MENU);

  // Valid app switching, 8x9 gallery stepping, param setting, overlay, menu
  assert(feedLine("app dither\n", reply, sizeof(reply), wantStatus));
  assert(std::string(reply) == "ACK app=dither-gallery route=DITHER\n");
  assert(router.route() == ROUTE_DITHER);

  assert(feedLine("dither effect spiral\n", reply, sizeof(reply), wantStatus));
  assert(std::string(reply) == "ACK effect=spiral idx=5\n");
  assert(feedLine("dither algo atkinson\n", reply, sizeof(reply), wantStatus));
  assert(std::string(reply) == "ACK algo=atkinson idx=4\n");
  assert(feedLine("dither param 1 7\n", reply, sizeof(reply), wantStatus));
  assert(std::string(reply) == "ACK param=1 val=7\n");
  assert(feedLine("dither zoom 2.5\n", reply, sizeof(reply), wantStatus));
  assert(std::string(reply) == "ACK zoom=2.50\n");
  assert(std::fabs(router.dither().app().zoom() - 2.5f) < 1e-5f);
  assert(feedLine("dither status\n", reply, sizeof(reply), wantStatus));
  assert(std::string(reply).find("zoom=2.50 adv=0") != std::string::npos);
  assert(feedLine("dither zoom 1.0\n", reply, sizeof(reply), wantStatus));
  assert(std::string(reply) == "ACK zoom=1.00\n");
  assert(feedLine("dither pause\n", reply, sizeof(reply), wantStatus));
  assert(std::string(reply) == "ACK playing=0\n");
  assert(!router.dither().app().isPlaying());
  assert(feedLine("dither autoplay 1\n", reply, sizeof(reply), wantStatus));
  assert(std::string(reply) == "ACK autoplay=1\n");
  assert(feedLine("overlay 0\n", reply, sizeof(reply), wantStatus));
  assert(std::string(reply) == "ACK overlay=0\n");
  assert(!router.overlayVisible());
  assert(feedLine("overlay show\n", reply, sizeof(reply), wantStatus));
  assert(std::string(reply) == "ACK overlay=1\n");
  assert(feedLine("app roadchase\n", reply, sizeof(reply), wantStatus));
  assert(router.route() == ROUTE_ROADCHASE);
  assert(feedLine("app eyes1\n", reply, sizeof(reply), wantStatus));
  assert(router.route() == ROUTE_EYES1);
  assert(feedLine("menu\n", reply, sizeof(reply), wantStatus));
  assert(router.route() == ROUTE_MENU);
  assert(feedLine("app vibes\n", reply, sizeof(reply), wantStatus));
  assert(std::string(reply) == "ACK app=vibes-app route=VIBES\n");
  assert(router.route() == ROUTE_VIBES);
  assert(feedLine("vibes live\n", reply, sizeof(reply), wantStatus));
  assert(std::string(reply) == "ACK vibes_mode=live\n");
  assert(feedLine("vibes scene lenticular\n", reply, sizeof(reply), wantStatus));
  assert(router.vibes().app().sceneIndex() == 11);
  assert(feedLine("vibes algo floyd\n", reply, sizeof(reply), wantStatus));
  assert(router.vibes().app().algorithmIndex() == size_t(dither_gallery::AlgorithmId::Floyd));
  assert(feedLine("vibes param 0 18\n", reply, sizeof(reply), wantStatus));
  assert(std::string(reply) == "ACK vibes_param=0 val=18\n");
  // Error atomicity: invalid Vibes commands leave scene=11, algo=Floyd, p0=18 untouched!
  assert(feedLine("vibes param 0 999\n", reply, sizeof(reply), wantStatus));
  assert(std::string(reply) == "ERR range\n");
  vibes_app::VibesSnapshot atomCheck{};
  uint32_t atomVms = 0;
  router.vibes().takeSnapshot(nowMs, router.overlayVisible(), atomCheck, atomVms);
  assert(atomCheck.sceneIndex == 11 && atomCheck.algoIndex == size_t(dither_gallery::AlgorithmId::Floyd));
  assert(atomCheck.params[0] == 18);
  assert(feedLine("vibes pause\n", reply, sizeof(reply), wantStatus));
  assert(!router.vibes().app().isPlaying());
  assert(feedLine("vibes info\n", reply, sizeof(reply), wantStatus));
  assert(router.vibes().app().mode() == vibes_app::VibesMode::Info);
  assert(feedLine("vibes infopage next\n", reply, sizeof(reply), wantStatus));
  assert(router.vibes().app().infoPage() == 1);
  assert(feedLine("vibes status\n", reply, sizeof(reply), wantStatus));
  assert(std::string(reply).find("VIBES scene=lenticular algo=floyd mode=info page=2/") == 0);
  assert(feedLine("vibes return\n", reply, sizeof(reply), wantStatus));
  assert(router.vibes().app().mode() == vibes_app::VibesMode::Live);
  assert(feedLine("app dither\n", reply, sizeof(reply), wantStatus));
  assert(feedLine("dither play\n", reply, sizeof(reply), wantStatus));
  assert(router.route() == ROUTE_DITHER && router.dither().app().isPlaying());

  // Verify completed-frame snapshot distinguishes command ACK from actual completed display render.
  SuiteRenderScratch scratch;
  assert(scratch.ensureVibesInitialized());
  DisplayFrame df;
  assert(feedLine("dither effect ocean\n", reply, sizeof(reply), wantStatus));
  assert(feedLine("dither algo bayer2\n", reply, sizeof(reply), wantStatus));
  SuiteSnapshot snap0{};
  router.takeSnapshot(nowMs, snap0);
  renderSuiteFrame(snap0, df, scratch);
  router.completeDisplayFrame(nowMs, 5u, true, snap0, 4200u, 800u);
  assert(router.frames() == 1u && router.transfers() == 1u && router.skipped() == 0u);
  assert(router.completedRoute() == ROUTE_DITHER);
  assert(router.completedDitherEffect() == dither_gallery::EffectId::Ocean);
  assert(router.completedDitherAlgorithm() == dither_gallery::AlgorithmId::Bayer2);
  const uint32_t doneBeforeCmd = router.completedDitherStateEpoch();

  // Issue new effect+algo command; ACK is immediate, completedDither still reflects prior render!
  assert(feedLine("dither effect waveform\n", reply, sizeof(reply), wantStatus));
  assert(feedLine("dither algo floyd\n", reply, sizeof(reply), wantStatus));
  assert(router.completedDitherEffect() == dither_gallery::EffectId::Ocean);
  assert(router.completedDitherStateEpoch() == doneBeforeCmd);
  assert(router.dither().app().stateEpoch() > doneBeforeCmd);

  // After display loop renders new snapshot, completed fields advance cleanly.
  nowMs += 40;
  SuiteSnapshot snap1{};
  router.takeSnapshot(nowMs, snap1);
  renderSuiteFrame(snap1, df, scratch);
  router.completeDisplayFrame(nowMs, 6u, false, snap1, 5100u, 0u);
  assert(router.frames() == 2u && router.transfers() == 1u && router.skipped() == 1u);
  assert(router.lastRenderUs() == 5100u && router.maxRenderUs() == 5100u);
  assert(router.lastPackSendUs() == 0u && router.maxPackSendUs() == 800u);
  assert(router.completedDitherEffect() == dither_gallery::EffectId::Waveform);
  assert(router.completedDitherAlgorithm() == dither_gallery::AlgorithmId::Floyd);
  assert(router.completedDitherStateEpoch() >= router.dither().app().stateEpoch());

  // Verify paused Stochastic dither freezes frame hash across repeated renders and Y overlay toggles.
  assert(feedLine("dither algo stochastic\n", reply, sizeof(reply), wantStatus));
  assert(feedLine("dither play\n", reply, sizeof(reply), wantStatus));
  nowMs += 40;
  SuiteSnapshot stochPlay{};
  router.takeSnapshot(nowMs, stochPlay);
  renderSuiteFrame(stochPlay, df, scratch);
  assert(feedLine("dither pause\n", reply, sizeof(reply), wantStatus));
  SuiteSnapshot stochPaused{};
  router.takeSnapshot(nowMs + 40, stochPaused);
  renderSuiteFrame(stochPaused, df, scratch);
  const uint32_t frozenStochHash = df.fnv1aHash();
  assert(feedLine("overlay 0\n", reply, sizeof(reply), wantStatus));
  router.takeSnapshot(nowMs + 80, stochPaused);
  renderSuiteFrame(stochPaused, df, scratch);
  assert(feedLine("overlay 1\n", reply, sizeof(reply), wantStatus));
  router.takeSnapshot(nowMs + 120, stochPaused);
  renderSuiteFrame(stochPaused, df, scratch);
  assert(df.fnv1aHash() == frozenStochHash);

  // Verify phase-breakdown perf telemetry + input gap tracking + perf status / perf reset commands.
  {
    dither_gallery::RenderPhaseTimingsUs pt{};
    pt.grayUs = 12345u;
    pt.zoomUs = 2345u;
    pt.ditherUs = 3456u;
    pt.rasterPackUs = 456u;
    pt.spiSendUs = 7890u;
    pt.yields = 4u;
    pt.maxYieldGapUs = 3900u;
    SuiteSnapshot vibSnap{};
    assert(feedLine("app vibes\n", reply, sizeof(reply), wantStatus));
    assert(feedLine("vibes scene lissajous\n", reply, sizeof(reply), wantStatus));
    nowMs += 40;
    router.takeSnapshot(nowMs, vibSnap);
    renderSuiteFrame(vibSnap, df, scratch);
    const uint32_t completedAt = nowMs;
    router.completeDisplayFrame(nowMs, 27u, true, vibSnap, 18602u, 8346u, &pt);

    StickSample ps{}; ps.online = true;
    PadEvents pp{}; pp.online = true;
    router.onInputPoll(nowMs + 10, ps, pp, false);
    router.onInputPoll(nowMs + 28, ps, pp, false);
    assert(router.perf().inputPolls >= 2u);
    assert(router.perf().maxInputGapMs >= 18u);

    assert(feedLine("perf status\n", reply, sizeof(reply), wantStatus));
    const std::string pLine(reply);
    assert(pLine.find("PERF rt=VIBES") == 0);
    assert(pLine.find("gray_us=12345") != std::string::npos);
    assert(pLine.find("zoom_us=2345") != std::string::npos);
    assert(pLine.find("dither_us=3456") != std::string::npos);
    assert(pLine.find("pack_us=456") != std::string::npos);
    assert(pLine.find("spi_us=7890") != std::string::npos);
    assert(pLine.find("yields=4") != std::string::npos);
    assert(pLine.find("ygap_us=3900") != std::string::npos);
    assert(pLine.find("done_ms=" + std::to_string(completedAt)) != std::string::npos);
    assert(pLine.find("tx_ms=" + std::to_string(completedAt)) != std::string::npos);
    const uint32_t skippedAt = nowMs + 40;
    router.completeDisplayFrame(skippedAt, 27u, false, vibSnap, 18602u, 0u, &pt);
    assert(feedLine("perf status\n", reply, sizeof(reply), wantStatus));
    assert(std::string(reply).find("done_ms=" + std::to_string(skippedAt)) != std::string::npos);
    assert(std::string(reply).find("tx_ms=" + std::to_string(completedAt)) != std::string::npos);
    assert(feedLine("perf reset\n", reply, sizeof(reply), wantStatus));
    assert(std::string(reply) == "ACK perf_reset=1\n");
    assert(router.perf().maxGrayUs == 0u && router.perf().maxSpiSendUs == 0u && router.perf().maxInputGapMs == 0u);
    for (const SuiteRoute route : {ROUTE_MENU, ROUTE_ROADCHASE, ROUTE_EYES1}) {
      SuiteSnapshot other = vibSnap;
      other.route = route;
      scratch.lastFrameTimings = pt;
      renderSuiteFrame(other, df, scratch);
      assert(scratch.lastFrameTimings.grayUs == 0u);
      assert(scratch.lastFrameTimings.zoomUs == 0u);
      assert(scratch.lastFrameTimings.ditherUs == 0u);
    }
  }

  // Verify BoundedTelemetry<2048> holds the entire max-field status burst (PERF before BATTERY before AUDIO!)
  // AND actual SuiteRouter::applySerialCommand("perf status") with max uint32 fields never truncates.
  {
    dither_gallery::RenderPhaseTimingsUs maxPt{};
    maxPt.grayUs = maxPt.zoomUs = maxPt.ditherUs = maxPt.rasterPackUs = maxPt.spiSendUs =
        maxPt.yields = maxPt.maxYieldGapUs = maxPt.yieldSleepUs = 0xFFFFFFFFu;
    SuiteSnapshot maxSnap{};
    router.takeSnapshot(0xFFFFFFFFu, maxSnap);
    router.completeDisplayFrame(
        0xFFFFFFFFu, 0xFFFFFFFFu, true, maxSnap, 0xFFFFFFFFu, 0xFFFFFFFFu, &maxPt, 0x12345678u, true);
    char maxPerfReply[SuiteRouter::kReplyCapacity]{};
    bool maxWant = false;
    assert(router.applySerialCommand(
        0xFFFFFFFFu, serial_detail::parseLine("perf status"), maxPerfReply, sizeof(maxPerfReply), maxWant));
    const std::string mp(maxPerfReply);
    assert(mp.size() < SuiteRouter::kReplyCapacity - 1u);
    assert(!mp.empty() && mp.back() == '\n');
    assert(mp.find("frames=") != std::string::npos);
    assert(mp.find("xfers=") != std::string::npos);
    assert(mp.find("c_st=") != std::string::npos);
  }
  BoundedTelemetry<2048> tel;
  assert(tel.append(
      "SUITE id=%s version=%s created=%s revision=%s route=%s sel=%s last=%s return=%d bat=%s slot=0x%lx tasks_ok=%d ms=%lu\n",
      suiteAppId, suiteVersion, suiteCreated, "abcdef12", "ROADCHASE", "ROADCHASE", "ROADCHASE", 1,
      rlcd_suite::batteryText, 0x110000UL, 1, 4294967295UL));
  assert(tel.append(
      "DISPLAY ready=%d width=%d height=%d overlay=%d fps=%lu frames=%lu xfers=%lu skip=%lu render_us=%lu max_ren_us=%lu pack_send_us=%lu max_tx_us=%lu done_rt=%s done_eff=%s done_alg=%s done_ep=%lu,%lu hash=%08lx c_fps=%u c_st=%s c_cnt=%lu c_pres_hash=%08lx c_gen_hash=%08lx diag=%s:%d\n",
      1, 400, 300, 1, 30UL, 4294967295UL, 4294967295UL, 4294967295UL, 4294967295UL, 4294967295UL,
      4294967295UL, 4294967295UL, "ROADCHASE", "waveform", "stochastic", 4294967295UL, 4294967295UL,
      0x12345678UL, 30U, "paused", 4294967295UL, 0x87654321UL, 0xABCDEF01UL, "motion:gradient", 1));
  assert(tel.append(
      "APPS rc_state=%s rc_score=%lu rc_dist=%lu rc_laps=%lu eyes_persona=%s dg_eff=%s dg_alg=%s dg_ep=%lu,%lu dg_play=%d dg_auto=%d dg_zoom=%.2f dg_adv=%d dg_p0=%d dg_p1=%d dg_p2=%d dg_psram_ok=%d v_scene=%s v_alg=%s v_mode=%s v_ok=%d free_psram=%lu\n",
      "GAME OVER", 4294967295UL, 4294967295UL, 4294967295UL, "CURIOUS", "waveform", "stochastic",
      4294967295UL, 4294967295UL, 1, 1, 4.00, 1, 255, 100, 50, 1, "wave-interference", "stochastic", "browse", 1, 4294967295UL));
  assert(tel.append(
      "CONTROLS stick_on=%d pad_on=%d stick_raw=%u,%u stick_n=%.2f,%.2f pad_raw=%u,%u pad_n=%.2f,%.2f stick_err=%lu pad_err=%lu key=%d boot=res\n",
      1, 1, 1023U, 1023U, -1.00f, -1.00f, 1023U, 1023U, -1.00f, -1.00f, 4294967295UL,
      4294967295UL, 18));
  assert(tel.append(
      "PERF rt=%s ep=%lu,%lu gray_us=%lu zoom_us=%lu dither_us=%lu pack_us=%lu spi_us=%lu ren_us=%lu max_ren_us=%lu max_gray=%lu max_dith=%lu max_spi=%lu yields=%lu ygap_us=%lu max_ygap=%lu yslp_us=%lu max_yslp=%lu in_polls=%lu in_max_ms=%lu done_ms=%lu tx_ms=%lu frames=%lu xfers=%lu c_fps=%u c_cnt=%lu c_int_ms=%lu c_st=%s\n",
      "ROADCHASE", 4294967295UL, 4294967295UL, 4294967295UL, 4294967295UL, 4294967295UL,
      4294967295UL, 4294967295UL, 4294967295UL, 4294967295UL, 4294967295UL, 4294967295UL,
      4294967295UL, 4294967295UL, 4294967295UL, 4294967295UL, 4294967295UL, 4294967295UL,
      4294967295UL, 4294967295UL, 4294967295UL, 4294967295UL, 4294967295UL, 4294967295UL,
      30U, 4294967295UL, 4294967295UL, "paused"));
  assert(tel.append(
      "MEM free_int=%lu min_int=%lu min_psram=%lu int_tbl=%d,%d,%d,%d stk_w=%lu,%lu,%lu\n",
      4294967295UL, 4294967295UL, 4294967295UL, 1, 1, 1, 1, 8192UL, 4096UL, 4096UL));
  assert(tel.append(
      "BATTERY mv=%d pin_mv=%d cal=%d n=%lu err=%lu age_ms=%lu disp=%s soc=unknown charge=unknown presence=unknown src=gpio4_adc1_3to1\n",
      4120, 1373, 1, 4294967295UL, 0UL, 5000UL, "4.12V"));
  assert(tel.append(
      "AUDIO ready=%d pa=%d active_app=%s vol=%u mute=%d music=%d mic=off blocks=%lu short=%lu stg=%s f_stg=%s att=%u reg=0x%02x f_reg=0x%02x r_fail=%u z_wr=%u\n",
      1, 1, "QUIET", 10U, 1, 1, 4294967295UL, 4294967295UL, "silence_prime",
      "silence_prime", 3U, 0x32U, 0x32U, 30U, 2U));
  assert(!tel.overflowed());
  assert(tel.usedBytes() > 0 && tel.usedBytes() < BoundedTelemetry<2048>::kCapacity);
  const std::string telStr(tel.data());
  const size_t perfPos = telStr.find("\nPERF rt=");
  const size_t batPos = telStr.find("\nBATTERY mv=");
  const size_t audioPos = telStr.find("\nAUDIO ready=1 pa=1 active_app=QUIET");
  assert(perfPos != std::string::npos && batPos != std::string::npos &&
         audioPos != std::string::npos && perfPos < batPos && batPos < audioPos);

  // Confirm intentional overfill flags overflowed() cleanly without corrupting tail
  BoundedTelemetry<64> smallTel;
  assert(smallTel.append("OK 123\n"));
  assert(!smallTel.append("%s", std::string(100, 'x').c_str()));
  assert(smallTel.overflowed());

  std::puts("PASS bounded serial command protocol (ACK/ERR, overflow/malformed/hugeint rejection & switching)");
}

void testBatteryAndUiLayout() {
  // 1. Calibrated GPIO4 / ADC1_CH3 (3:1 divider) math, validation bounds, and 5s staleness.
  BatteryReading br{};
  char txt[12]{};
  formatBatteryVoltage(br, 1000, txt, sizeof(txt));
  assert(std::string(txt) == "--");  // No sample yet

  // 4 samples summing 5493 mV -> avg pin 1373 mV * 3 = 4119 mV -> "4.11V"
  applyBatteryRawSample(br, 2000, 5493, 4, true, true);
  assert(br.batteryMv == 4119);
  assert(br.pinMv == 1373);
  assert(br.errors == 0u);
  formatBatteryVoltage(br, 6999, txt, sizeof(txt));
  assert(std::string(txt) == "4.11V");  // 4999 ms age -> fresh
  formatBatteryVoltage(br, 7000, txt, sizeof(txt));
  assert(std::string(txt) == "4.11V");  // 5000 ms boundary -> fresh
  formatBatteryVoltage(br, 7001, txt, sizeof(txt));
  assert(std::string(txt) == "--");     // > 5000 ms -> stale "--"

  // Uncalibrated or out-of-range divider readings reject honestly to "--" and count errors.
  applyBatteryRawSample(br, 8000, 5493, 4, false, true);
  assert(br.batteryMv < 0 && br.errors == 1u);
  formatBatteryVoltage(br, 8010, txt, sizeof(txt));
  assert(std::string(txt) == "--");

  applyBatteryRawSample(br, 9000, 1000, 4, true, true);  // 750 mV < 2500 mV min
  assert(br.batteryMv < 0 && br.errors == 2u);
  formatBatteryVoltage(br, 9010, txt, sizeof(txt));
  assert(std::string(txt) == "--");

  applyBatteryRawSample(br, 10000, 6500, 4, true, true);  // 4875 mV > 4500 mV max
  assert(br.batteryMv < 0 && br.errors == 3u);
  formatBatteryVoltage(br, 10010, txt, sizeof(txt));
  assert(std::string(txt) == "--");

  // Restore valid reading and verify SuiteRouter propagation & 400x300 UI rendering bounds.
  applyBatteryRawSample(br, 12000, 5496, 4, true, true);  // 4122 mV -> "4.12V"
  SuiteRouter router;
  uint32_t nowMs = 12100;
  router.reset(nowMs, 0x12345u);
  router.setBatteryReading(br);

  SuiteSnapshot menuSnap{};
  router.takeSnapshot(nowMs, menuSnap);
  assert(std::string(menuSnap.batteryText) == "4.12V");
  assert(std::string(menuSnap.batteryText).find('%') == std::string::npos);

  DisplayFrame menuFrame{};
  SuiteRenderScratch scratch;
  renderSuiteFrame(menuSnap, menuFrame, scratch);
  // Check outer 1px border of SuiteMenu stays clean white (no clipped text or widgets).
  for (int x = 0; x < road_chase::kWidth; ++x) {
    assert(menuFrame.isWhite(x, 0));
    assert(menuFrame.isWhite(x, road_chase::kHeight - 1));
  }
  for (int y = 0; y < road_chase::kHeight; ++y) {
    assert(menuFrame.isWhite(0, y));
    assert(menuFrame.isWhite(road_chase::kWidth - 1, y));
  }
  // Check top-right battery icon outline pixel & '?' ink exist inside [300..392, 4..20].
  int batInk = 0;
  for (int y = 4; y <= 20; ++y) {
    for (int x = 300; x <= 392; ++x) {
      if (!menuFrame.isWhite(x, y)) ++batInk;
    }
  }
  assert(batInk > 40);

  // Verify Dither Gallery Common Menu pages + About battery unknown state render without clipping.
  dither_gallery::DisplayFrame dgMenu{};
  for (dither_gallery::MenuPage pg : {dither_gallery::MenuPage::Root,
                                      dither_gallery::MenuPage::Apps,
                                      dither_gallery::MenuPage::Personality,
                                      dither_gallery::MenuPage::Sound,
                                      dither_gallery::MenuPage::Display,
                                      dither_gallery::MenuPage::Controls,
                                      dither_gallery::MenuPage::About}) {
    dither_gallery::GallerySnapshot gs{};
    gs.menuOpen = true;
    gs.menuPage = pg;
    gs.suiteHosted = true;
    gs.suiteAppCount = 4;
    gs.suiteSelfIndex = 2;
    gs.suiteAppNames[0] = "ROADCHASE";
    gs.suiteAppNames[1] = "EYES 1";
    gs.suiteAppNames[2] = "DITHER";
    gs.suiteAppNames[3] = "VIBES";
    std::snprintf(gs.batteryVoltageText, sizeof(gs.batteryVoltageText), "4.12V");
    dgMenu.clearWhite();
    renderCommonMenu(gs, dgMenu);
    for (int x = 0; x < dither_gallery::kWidth; ++x) {
      assert(dgMenu.isWhite(x, 0));
      assert(dgMenu.isWhite(x, dither_gallery::kHeight - 1));
    }
  }

  // Verify DitherEngine 4x zoom sampleCenteredViewport optimization preserves exact output bounds.
  assert(scratch.ensureDitherInitialized());
  scratch.ditherEngine.selectEffect(dither_gallery::EffectId::Plasma, true);
  scratch.ditherEngine.setZoom(4.0f);
  std::vector<uint8_t> zoomBin(size_t(dither_gallery::kWidth) * size_t(dither_gallery::kHeight));
  scratch.ditherEngine.renderBinary(zoomBin.data());
  size_t zoomOnes = 0;
  for (uint8_t b : zoomBin) {
    assert(b == 0u || b == 1u);
    zoomOnes += b;
  }
  assert(zoomOnes > 1000u && zoomOnes < zoomBin.size() - 1000u);

  std::puts("PASS qualified GPIO4 battery divider/staleness/icon/? and 400x300 Suite/Menu layout checks");
}

void testSuiteSchedulerPersistentGaugeAndDiag() {
  SuiteRouter router;
  SuiteRenderScratch scratch;
  assert(scratch.ensureDitherInitialized());
  assert(scratch.ensureVibesInitialized());
  uint32_t nowMs = 1000u;
  router.reset(nowMs, 0x12345u);

  // 1. Late display completion at 1085 (started at 1000 -> scheduled+40=1040): no extra skip to 1120!
  SuiteSnapshot snap{};
  DisplayFrame df{};
  router.takeSnapshot(nowMs, snap);
  uint32_t cHash = 0u;
  renderSuiteFrameWithContentHash(snap, df, scratch, &cHash);
  router.completeDisplayFrame(1085u, 85u, true, snap, 85000u, 8000u, nullptr, cHash, true);
  assert(router.nextDisplayDeadlineMs() == 1085u);
  assert(router.shouldRunDisplay(1085u));

  // 2. Decoupled ContentFpsTracker: battery HUD changes + duplicate static frames never feed back.
  assert(router.route() == ROUTE_MENU);
  assert(router.contentFpsTracker().displayState == dither_gallery::ContentActivityState::Idle);
  assert(router.contentFpsTracker().changedContentCount == 1u);
  BatteryReading br1{};
  applyBatteryRawSample(br1, 1100u, 5496, 4, true, true);
  router.setBatteryReading(br1);
  SuiteSnapshot menuSnap2{};
  uint32_t cHash2 = 0u;
  router.takeSnapshot(1125u, menuSnap2);
  renderSuiteFrameWithContentHash(menuSnap2, df, scratch, &cHash2);
  assert(cHash2 == cHash);  // Battery HUD does NOT change content hash!
  router.completeDisplayFrame(1130u, 5u, true, menuSnap2, 4000u, 8000u, nullptr, cHash2, true);
  assert(router.contentFpsTracker().changedContentCount == 1u);

  // 3. Switch to Vibes Lenticular Mode 1: shows STATIC, never increments changedContentCount across steps!
  auto runSerial = [&](uint32_t tMs, const char* line, char* rpl, size_t cap) -> bool {
    const SuiteSerialCommand cmd = serial_detail::parseLine(line);
    bool wantStatus = false;
    return router.applySerialCommand(tMs, cmd, rpl, cap, wantStatus);
  };
  char rbuf[128]{};
  assert(runSerial(1200u, "app vibes", rbuf, sizeof(rbuf)));
  assert(runSerial(1210u, "vibes live", rbuf, sizeof(rbuf)));
  assert(runSerial(1220u, "vibes scene 11", rbuf, sizeof(rbuf)));
  assert(runSerial(1230u, "vibes param 2 1", rbuf, sizeof(rbuf)));
  assert(runSerial(1240u, "vibes algo 5", rbuf, sizeof(rbuf)));  // Stochastic
  assert(runSerial(1250u, "vibes play", rbuf, sizeof(rbuf)));
  router.takeSnapshot(1260u, snap);
  renderSuiteFrameWithContentHash(snap, df, scratch, &cHash);
  router.completeDisplayFrame(1265u, 5u, true, snap, 5000u, 8000u, nullptr, cHash, true);
  const uint32_t countAtLent1 = router.contentFpsTracker().changedContentCount;
  assert(router.contentFpsTracker().displayState == dither_gallery::ContentActivityState::Static);
  for (int i = 0; i < 6; ++i) {
    const uint32_t t = 1300u + uint32_t(i) * 40u;
    router.takeSnapshot(t, snap);
    uint32_t hNext = 0u;
    renderSuiteFrameWithContentHash(snap, df, scratch, &hNext);
    assert(hNext == cHash);
    router.completeDisplayFrame(t + 5u, 5u, false, snap, 2000u, 0u, nullptr, hNext, true);
  }
  assert(router.contentFpsTracker().changedContentCount == countAtLent1);

  // 4. Developer diag command patterns + resend isolation + automatic clear on diag off / menu switch.
  assert(runSerial(1600u, "diag static ramp", rbuf, sizeof(rbuf)));
  assert(runSerial(1610u, "diag resend 1", rbuf, sizeof(rbuf)));
  router.takeSnapshot(1620u, snap);
  assert(snap.diagMode == DIAG_STATIC_RAMP && snap.diagResend);
  uint32_t hRamp1 = 0u, hRamp2 = 0u;
  renderSuiteFrameWithContentHash(snap, df, scratch, &hRamp1);
  router.completeDisplayFrame(1625u, 5u, true, snap, 1000u, 7000u, nullptr, hRamp1, true);
  const uint32_t countAfterRamp1 = router.contentFpsTracker().changedContentCount;
  router.takeSnapshot(1660u, snap);
  renderSuiteFrameWithContentHash(snap, df, scratch, &hRamp2);
  assert(hRamp2 == hRamp1);
  router.completeDisplayFrame(1665u, 5u, true, snap, 1000u, 7000u, nullptr, hRamp2, true);
  // Even with diag resend 1 forcing SPI transfer, static ramp must not inflate changedContentCount!
  assert(router.contentFpsTracker().changedContentCount == countAfterRamp1);
  assert(router.contentFpsTracker().displayState == dither_gallery::ContentActivityState::Static);

  // Explicit diag off clears BOTH diagMode and diagResend!
  assert(runSerial(1680u, "diag off", rbuf, sizeof(rbuf)));
  assert(router.diagMode() == DIAG_OFF && !router.diagResend());

  // Menu command automatically clears diag mode & resend!
  assert(runSerial(1690u, "diag motion binary", rbuf, sizeof(rbuf)));
  assert(runSerial(1695u, "diag resend 1", rbuf, sizeof(rbuf)));
  assert(runSerial(1700u, "menu", rbuf, sizeof(rbuf)));
  assert(router.diagMode() == DIAG_OFF && !router.diagResend());
  assert(!runSerial(1710u, "diag static nope", rbuf, sizeof(rbuf)));  // bad diag token -> ERR

  // 5. Stale in-flight snapshot race guard: old Dither snapshot finishing after Menu switch must NOT corrupt MENU FPS/count.
  assert(runSerial(1800u, "app dither", rbuf, sizeof(rbuf)));
  SuiteSnapshot staleSnap{};
  router.takeSnapshot(1810u, staleSnap);
  renderSuiteFrameWithContentHash(staleSnap, df, scratch, &cHash);
  router.completeDisplayFrame(1820u, 10u, true, staleSnap, 9000u, 8000u, nullptr, cHash, true);
  assert(runSerial(1830u, "menu", rbuf, sizeof(rbuf)));
  SuiteSnapshot menuSnapCur{};
  router.takeSnapshot(1831u, menuSnapCur);
  const uint32_t countBeforeStale = router.contentFpsTracker().changedContentCount;
  const uint32_t xfersBeforeStale = router.transfers();
  router.completeDisplayFrame(1835u, 25u, true, staleSnap, 9000u, 8000u, nullptr, cHash ^ 0x1234u, true);
  assert(router.route() == ROUTE_MENU);
  assert(router.transfers() == xfersBeforeStale + 1u);  // Physical transfer still counted!
  assert(router.contentFpsTracker().displayState == dither_gallery::ContentActivityState::Idle);
  assert(router.contentFpsTracker().changedContentCount == countBeforeStale);

  // 6. Vibes Browse card is visible UI -> Idle; stationary Browse does not advance/count obscured art,
  //    while HUD toggle keeps visible card contentHash identical & gauge confined to [269..393, 275..298].
  assert(runSerial(1900u, "app vibes", rbuf, sizeof(rbuf)));
  assert(runSerial(1910u, "vibes browse", rbuf, sizeof(rbuf)));
  SuiteSnapshot vbBrowse{};
  router.takeSnapshot(1920u, vbBrowse);
  assert(SuiteRouter::snapshotActivity(vbBrowse) == dither_gallery::ContentActivityState::Idle);
  uint32_t bh0 = 0u, bh1 = 0u;
  renderSuiteFrameWithContentHash(vbBrowse, df, scratch, &bh0);
  router.takeSnapshot(1960u, vbBrowse);
  renderSuiteFrameWithContentHash(vbBrowse, df, scratch, &bh1);
  assert(bh0 == bh1);  // Background art does NOT tick under Browse card!
  // Leave-and-return to Dither must still reject pre-switch stale snapshot!
  assert(runSerial(1970u, "app dither", rbuf, sizeof(rbuf)));
  SuiteSnapshot oldDitherSnap{};
  router.takeSnapshot(1980u, oldDitherSnap);
  assert(runSerial(1990u, "menu", rbuf, sizeof(rbuf)));
  assert(runSerial(2000u, "app dither", rbuf, sizeof(rbuf)));
  const uint32_t cntReturn = router.contentFpsTracker().changedContentCount;
  router.completeDisplayFrame(2010u, 10u, true, oldDitherSnap, 5000u, 7000u, nullptr, 0xCAFEBABEu, true);
  assert(router.contentFpsTracker().changedContentCount == cntReturn);

  // 7. Lenticular Mode 0 intentional Hold vs Plasma Active; preserves truthful rolling window & presented vs generated hashes.
  assert(runSerial(2100u, "app vibes", rbuf, sizeof(rbuf)));
  assert(runSerial(2105u, "vibes scene lenticular", rbuf, sizeof(rbuf)));
  assert(runSerial(2110u, "vibes algo bayer4", rbuf, sizeof(rbuf)));
  assert(runSerial(2115u, "vibes live", rbuf, sizeof(rbuf)));
  assert(runSerial(2120u, "vibes param 2 0", rbuf, sizeof(rbuf)));
  assert(runSerial(2125u, "vibes play", rbuf, sizeof(rbuf)));
  SuiteSnapshot l0{};
  router.takeSnapshot(2160u, l0);
  uint32_t lh0 = 0u;
  renderSuiteFrameWithContentHash(l0, df, scratch, &lh0);
  router.completeDisplayFrame(2165u, 5u, true, l0, 3000u, 7000u, nullptr, lh0, true);
  assert(router.contentFpsTracker().displayState == dither_gallery::ContentActivityState::Active);
  // Intentional unchanged pair in Mode 0 transitions state to Hold without erasing stamps or forging FPS!
  router.completeDisplayFrame(2205u, 5u, true, l0, 3000u, 7000u, nullptr, lh0, true);
  assert(router.contentFpsTracker().displayState == dither_gallery::ContentActivityState::Hold);
  assert(router.contentFpsTracker().count == 1u);
  // Failed transfer updates lastGeneratedContentHash without overwriting lastPresentedContentHash!
  router.completeDisplayFrame(2245u, 5u, false, l0, 3000u, 0u, nullptr, lh0 ^ 0x99u, true);
  assert(router.contentFpsTracker().lastPresentedContentHash == lh0);
  assert(router.contentFpsTracker().lastGeneratedContentHash == (lh0 ^ 0x99u));

  // Verify PERF line includes yield sleep, total frames/xfers, and content FPS fields
  char perfLine[SuiteRouter::kReplyCapacity]{};
  router.formatPerfLine(perfLine, sizeof(perfLine));
  assert(std::strstr(perfLine, "yslp_us=") != nullptr);
  assert(std::strstr(perfLine, "frames=") != nullptr);
  assert(std::strstr(perfLine, "xfers=") != nullptr);
  assert(std::strstr(perfLine, "c_fps=") != nullptr);
  assert(std::strstr(perfLine, "c_cnt=") != nullptr);
  assert(std::strstr(perfLine, "c_st=") != nullptr);

  std::puts("PASS Suite cadence no-skip, decoupled persistent ContentFpsTracker & diag pattern lifecycle");
}

}  // namespace

int main() {
  testConnectionTransitionCancelsChord();
  testAudioTransitionDiscardsVoices();
  testRegistryAndColdBoot();
  testChordHoldDisambiguationAndWrap();
  testRoadChaseSuspendResumeAndAudioIsolation();
  testEyes1BehaviorRendererAndPacking();
  testDitherGallerySuiteIntegration();
  testVibesSuiteIntegration();
  testSerialDeveloperProtocol();
  testBatteryAndUiLayout();
  testSuiteSchedulerPersistentGaugeAndDiag();
  std::puts("PASS all RlcdSuite checks");
  return 0;
}
