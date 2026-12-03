// SPDX-License-Identifier: MIT
#include "../firmware/RlcdSuite/SuiteMetadata.h"
#include "../firmware/RlcdSuite/SuiteRouter.h"
#include "../firmware/RlcdSuite/SuiteAudioGate.h"
#include "../firmware/RoadChase/panel/PanelPacking.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

namespace {
using namespace rlcd_suite;
using namespace road_chase;

class SuiteSimI2c final : public I2cBus {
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

struct SuiteSimulator {
  SuiteSimI2c bus;
  RoadChaseControllers ctrl;
  AccessoryManager accessories;
  SuiteRouter router;
  RoadChaseSynth synth;
  SuiteAudioGate audioGate;
  SuiteRenderScratch renderScratch;
  uint32_t lastAudioSeq = 0;
  int16_t lastAudioPeak = 0;
  bool lastAudioMutedBySuite = true;
  SuiteSnapshot snap{};
  DisplayFrame rendered{};
  DisplayFrame presented{};
  uint32_t lastHash = 0;
  bool havePresented = false;
  uint32_t nowMs = 0;
  uint32_t nextAudioMs = 0;
  int16_t pcm[kAudioBlockFrames * 2]{};
  uint8_t u8buf[kSt7305BufferBytes]{};

  uint16_t userRawX = 512;
  uint16_t userRawY = 512;
  bool userClick = false;
  bool userStickOnline = true;
  uint32_t userPadMask = 0;
  uint16_t userPadRawX = 512;
  uint16_t userPadRawY = 512;
  bool userPadOnline = true;

  void reset(uint32_t seed = 0x1234567u) {
    nowMs = 0;
    nextAudioMs = 0;
    lastAudioSeq = 0;
    lastAudioPeak = 0;
    lastAudioMutedBySuite = true;
    havePresented = false;
    lastHash = 0;
    bus = SuiteSimI2c{};
    ctrl = RoadChaseControllers{};
    accessories.reset();
    renderScratch.ensureDitherInitialized();
    router.reset(nowMs, seed);
    synth.reset(0x9E3779B9u);
    audioGate = SuiteAudioGate{};

    StickSample stick{};
    PadEvents pad{};
    if (ctrl.poll(nowMs, bus, stick, pad)) {
      router.stepWithAccessories(nowMs, stick, pad, false, accessories, bus);
    }
    presentIfDue();
  }

  void presentIfDue() {
    if (!router.shouldRunDisplay(nowMs)) return;
    router.takeSnapshot(nowMs, snap);
    uint32_t contentHash = 0u;
    renderSuiteFrameWithContentHash(snap, rendered, renderScratch, &contentHash);
    const uint32_t h = rendered.fnv1aHash();
    bool xfer = false;
    if (!havePresented || h != lastHash || snap.diagResend) {
      std::memset(u8buf, 0xFF, sizeof(u8buf));
      packToU8g2R1(rendered, u8buf, sizeof(u8buf));
      presented = rendered;
      lastHash = h;
      havePresented = true;
      xfer = true;
    }
    router.completeDisplayFrame(nowMs, 1, xfer, snap, 0u, 0u, nullptr, contentHash, true);
  }

  void stepOne10Ms(uint16_t rawX,
                   uint16_t rawY,
                   bool clickDown,
                   bool stickOn,
                   uint16_t pRawX,
                   uint16_t pRawY,
                   uint32_t pMask,
                   bool padOn) {
    nowMs += 10;
    bus.rawX = rawX;
    bus.rawY = rawY;
    bus.clickDown = clickDown;
    bus.stickOnline = stickOn;
    bus.padRawX = pRawX;
    bus.padRawY = pRawY;
    bus.padDownMask = pMask;
    bus.padOnline = padOn;

    StickSample stick{};
    PadEvents pad{};
    if (ctrl.poll(nowMs, bus, stick, pad)) {
      router.stepWithAccessories(nowMs, stick, pad, false, accessories, bus);
    }
    presentIfDue();

    if (int32_t(nowMs - nextAudioMs) >= 0) {
      nextAudioMs += 16;
      AudioSyncSnapshot syn{};
      router.fillAudioSync(lastAudioSeq, syn);
      audioGate.prepare(synth, router.audioGeneration(), syn);
      lastAudioMutedBySuite = syn.settings.muted;
      synth.applySync(syn);
      synth.renderBlock(syn, pcm, kAudioBlockFrames);
      lastAudioPeak = synth.lastPeakAbs();
    }
  }

  void tick(uint32_t dtMs) {
    const uint32_t steps = std::max<uint32_t>(1, dtMs / 10u);
    for (uint32_t i = 0; i < steps; ++i) {
      stepOne10Ms(userRawX, userRawY, userClick, userStickOnline,
                  userPadRawX, userPadRawY, userPadMask, userPadOnline);
    }
  }

  void holdMask(uint32_t mask, uint32_t holdMs, uint16_t rawX = 512, uint16_t pRawY = 512) {
    for (uint32_t t = 0; t < holdMs; t += 10) {
      stepOne10Ms(rawX, 512, false, true, 512, pRawY, mask, true);
    }
    for (int i = 0; i < 4; ++i) {
      stepOne10Ms(512, 512, false, true, 512, 512, 0, true);
    }
  }

  void triggerAction(int act) {
    switch (act) {
      case 1:  // Launch / Confirm A
        holdMask(1u << kPinA, 40);
        break;
      case 2:  // Menu Down / Next item
        for (int i = 0; i < 4; ++i) stepOne10Ms(512, 512, false, true, 512, 100, 0, true);
        for (int i = 0; i < 3; ++i) stepOne10Ms(512, 512, false, true, 512, 512, 0, true);
        break;
      case 3:  // Menu Up
        for (int i = 0; i < 4; ++i) stepOne10Ms(950, 512, false, true, 512, 512, 0, true);
        for (int i = 0; i < 3; ++i) stepOne10Ms(512, 512, false, true, 512, 512, 0, true);
        break;
      case 4:  // SELECT+START ~0.85s Menu chord
        holdMask((1u << kPinSelect) | (1u << kPinStart), 860);
        break;
      case 5:  // B Back
        holdMask(1u << kPinB, 40);
        break;
      case 6:  // Y Toggle HUD
        holdMask(1u << kPinY, 40);
        break;
      case 7:  // Solo SELECT (Eyes personality / RoadChase help-or-gadget)
        holdMask(1u << kPinSelect, 40);
        break;
      case 8:  // Solo START
        holdMask(1u << kPinStart, 40);
        break;
      case 9:  // Left stick Left (Dither prev effect)
        for (int i = 0; i < 4; ++i) stepOne10Ms(512, 512, false, true, 900, 512, 0, true);
        for (int i = 0; i < 3; ++i) stepOne10Ms(512, 512, false, true, 512, 512, 0, true);
        break;
      case 10:  // Left stick Right (Dither next effect)
        for (int i = 0; i < 4; ++i) stepOne10Ms(512, 512, false, true, 100, 512, 0, true);
        for (int i = 0; i < 3; ++i) stepOne10Ms(512, 512, false, true, 512, 512, 0, true);
        break;
      case 11:  // Right stick Down (Dither Zoom Out / Adv select next param)
        for (int i = 0; i < 4; ++i) stepOne10Ms(100, 512, false, true, 512, 512, 0, true);
        for (int i = 0; i < 3; ++i) stepOne10Ms(512, 512, false, true, 512, 512, 0, true);
        break;
      case 12:  // Right stick Right (Dither Speed + / Adv param +)
        for (int i = 0; i < 4; ++i) stepOne10Ms(512, 100, false, true, 512, 512, 0, true);
        for (int i = 0; i < 3; ++i) stepOne10Ms(512, 512, false, true, 512, 512, 0, true);
        break;
      case 13:  // Right stick Left (Dither Speed - / Adv param -)
        for (int i = 0; i < 4; ++i) stepOne10Ms(512, 900, false, true, 512, 512, 0, true);
        for (int i = 0; i < 3; ++i) stepOne10Ms(512, 512, false, true, 512, 512, 0, true);
        break;
      case 14:  // X (Autoplay / Gadget / Surprised)
        holdMask(1u << kPinX, 40);
        break;
      case 15:  // KEY short press
        for (int i = 0; i < 4; ++i) {
          nowMs += 10;
          StickSample s{}; s.online = true;
          PadEvents p{}; p.online = true;
          router.onInputPoll(nowMs, s, p, true);
          presentIfDue();
        }
        for (int i = 0; i < 4; ++i) {
          nowMs += 10;
          StickSample s{}; s.online = true;
          PadEvents p{}; p.online = true;
          router.onInputPoll(nowMs, s, p, false);
          presentIfDue();
        }
        break;
      case 16:  // Right stick Up (Dither Zoom In)
        for (int i = 0; i < 4; ++i) stepOne10Ms(924, 512, false, true, 512, 512, 0, true);
        for (int i = 0; i < 3; ++i) stepOne10Ms(512, 512, false, true, 512, 512, 0, true);
        break;
      case 17:  // Right Stick Click (Reset Dither params + zoom)
        for (int i = 0; i < 4; ++i) stepOne10Ms(512, 512, true, true, 512, 512, 0, true);
        for (int i = 0; i < 3; ++i) stepOne10Ms(512, 512, false, true, 512, 512, 0, true);
        break;
      default:
        break;
    }
  }
};

const char* routeStr(SuiteRoute r) {
  return SuiteRouter::routeLabel(r);
}

}  // namespace

extern "C" {

void* suite_sim_create() {
  auto* s = new SuiteSimulator();
  s->reset(0x1234567u);
  return s;
}

void suite_sim_destroy(void* ptr) {
  delete static_cast<SuiteSimulator*>(ptr);
}

void suite_sim_reset(void* ptr, uint32_t seed) {
  if (!ptr) return;
  static_cast<SuiteSimulator*>(ptr)->reset(seed ? seed : 0x1234567u);
}

void suite_sim_set_inputs(void* ptr,
                          int rawX,
                          int rawY,
                          int clickDown,
                          int stickOnline,
                          int padRawX,
                          int padRawY,
                          uint32_t padDownMask,
                          int padOnline) {
  if (!ptr) return;
  auto* s = static_cast<SuiteSimulator*>(ptr);
  s->userRawX = uint16_t(std::max(0, std::min(1023, rawX)));
  s->userRawY = uint16_t(std::max(0, std::min(1023, rawY)));
  s->userClick = clickDown != 0;
  s->userStickOnline = stickOnline != 0;
  s->userPadRawX = uint16_t(std::max(0, std::min(1023, padRawX)));
  s->userPadRawY = uint16_t(std::max(0, std::min(1023, padRawY)));
  s->userPadMask = padDownMask;
  s->userPadOnline = padOnline != 0;
}

void suite_sim_tick(void* ptr, uint32_t dtMs) {
  if (!ptr) return;
  static_cast<SuiteSimulator*>(ptr)->tick(dtMs);
}

void suite_sim_trigger_action(void* ptr, int act) {
  if (!ptr) return;
  static_cast<SuiteSimulator*>(ptr)->triggerAction(act);
}

int suite_sim_copy_pixels(void* ptr, uint8_t* out400x300, int len) {
  if (!ptr || !out400x300 || len < kWidth * kHeight) return 0;
  const auto* s = static_cast<const SuiteSimulator*>(ptr);
  for (int y = 0; y < kHeight; ++y) {
    for (int x = 0; x < kWidth; ++x) {
      out400x300[y * kWidth + x] = s->presented.isWhite(x, y) ? 245 : 18;
    }
  }
  return kWidth * kHeight;
}

int suite_sim_get_stats(void* ptr, char* buf, int maxLen) {
  if (!ptr || !buf || maxLen <= 0) return 0;
  const auto* s = static_cast<const SuiteSimulator*>(ptr);
  const auto& r = s->router;
  const auto& rc = r.roadChase().game();
  const auto& dg = r.dither().app();
  const auto dgEff = dg.effect();
  const auto dgAlg = dg.algorithm();
  const uint8_t pIdx = dg.selectedParam();
  dither_gallery::GallerySnapshot dgSnap{};
  uint32_t dgVms = 0;
  r.dither().app().syncSnapshotToRender(dgSnap);
  (void)dgVms;
  const auto& vb = r.vibes().app();
  return std::snprintf(
      buf, size_t(maxLen),
      "{\"simTimeMs\":%lu,\"route\":\"%s\",\"selected\":\"%s\",\"hasReturnApp\":%s,\"lastApp\":\"%s\","
      "\"overlayVisible\":%s,\"audioMutedBySuite\":%s,\"audioPeakAbs\":%d,"
      "\"rcState\":\"%s\",\"rcMode\":\"%s\",\"rcScore\":%lu,\"rcDistM\":%lu,\"rcScene\":\"%s\","
      "\"eyesPersona\":\"%s\",\"eyesPokes\":%lu,"
      "\"dgEffect\":\"%s\",\"dgAlgo\":\"%s\",\"dgPlaying\":%s,\"dgAutoplay\":%s,\"dgMenuOpen\":%s,"
      "\"dgZoom\":%.2f,\"dgAdvMode\":%s,\"dgSelectedParam\":%u,\"dgParamVal\":%d,"

      "\"vibesScene\":\"%s\",\"vibesAlgo\":\"%s\",\"vibesMode\":\"%s\",\"vibesPlaying\":%s,"
      "\"vibesInfoPage\":%u,\"vibesInfoPageCount\":%u,"
      "\"fps\":%lu,\"contentFps\":%u,\"contentState\":\"%s\","
      "\"changedContentCount\":%lu,\"contentHash\":%lu,"
      "\"diagMode\":\"%s\",\"diagResend\":%s,"
      "\"sensorsModal\":%s,\"sensorsPage\":%u,\"sensorsCursor\":%u,"
      "\"tiltEnabled\":%s,\"hapticMode\":\"%s\","
      "\"transfers\":%lu,\"skipped\":%lu}",
      static_cast<unsigned long>(s->nowMs),
      routeStr(r.route()),
      appShortLabel(r.selectedSlot()),
      r.hasReturnApp() ? "true" : "false",
      appShortLabel(r.lastApp()),
      r.overlayVisible() ? "true" : "false",
      s->lastAudioMutedBySuite ? "true" : "false",
      int(s->lastAudioPeak),
      stateName(rc.state),
      playModeName(rc.mode),
      static_cast<unsigned long>(rc.score),
      static_cast<unsigned long>(rc.distanceMeters()),
      RoadChaseGame::sceneName(rc.sceneIdx),
      r.eyes().personalityName(),
      static_cast<unsigned long>(r.eyes().pokes()),
      dither_gallery::effectDescriptor(dgEff).idStr,
      dither_gallery::algorithmDescriptor(dgAlg).idStr,
      dg.isPlaying() ? "true" : "false",
      dg.autoplay() ? "true" : "false",
      dg.menuOpen() ? "true" : "false",
      double(dg.zoom()),
      dg.advancedParamMode() ? "true" : "false",
      unsigned(pIdx),
      s->snap.dither.params[pIdx < 3 ? pIdx : 0],
      vibes_app::catalog::sceneMeta(vb.sceneIndex()).id,
      dither_gallery::algorithmDescriptor(dither_gallery::AlgorithmId(vb.algorithmIndex())).idStr,
      vibes_app::VibesApp::modeLabel(vb.mode()),
      vb.isPlaying() ? "true" : "false",
      unsigned(vb.infoPage() + 1),
      unsigned(vb.infoPageCount()),
      static_cast<unsigned long>(r.fps()),
      unsigned(r.contentFpsTracker().displayFps),
      dither_gallery::contentStateLabel(r.contentFpsTracker().displayState),
      static_cast<unsigned long>(r.contentFpsTracker().changedContentCount),
      static_cast<unsigned long>(r.contentFpsTracker().lastContentHash),
      diagModeName(r.diagMode()),
      r.diagResend() ? "true" : "false",
      r.sensorsModalOpen() ? "true" : "false",
      unsigned(r.sensorsModalPage()),
      unsigned(r.sensorsModalCursor()),
      r.tiltEnabled() ? "true" : "false",
      hapticModeLabel(r.hapticMode()),
      static_cast<unsigned long>(r.transfers()),
      static_cast<unsigned long>(r.skipped()));
}

}  // extern "C"
