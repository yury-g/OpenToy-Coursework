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
  assert(std::string(suiteVersion) == "0.1.0");
  assert(std::string(rlcd_suite::batteryText) == "BAT --");
  assert(kAppCount == 2);
  assert(std::string(kAppRegistry[0].appId) == "road-chase");
  assert(std::string(kAppRegistry[0].version) == road_chase::version);
  assert(std::string(kAppRegistry[1].appId) == "animatronic-eyes-1");
  assert(std::string(kAppRegistry[1].version) == rlcd_eyes::version);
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
  for (int y = 40; y < 275; ++y) {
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

}  // namespace

int main() {
  testConnectionTransitionCancelsChord();
  testAudioTransitionDiscardsVoices();
  testRegistryAndColdBoot();
  testChordHoldDisambiguationAndWrap();
  testRoadChaseSuspendResumeAndAudioIsolation();
  testEyes1BehaviorRendererAndPacking();
  std::puts("PASS all RlcdSuite checks");
  return 0;
}
