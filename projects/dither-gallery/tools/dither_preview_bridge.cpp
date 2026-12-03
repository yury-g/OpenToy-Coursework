// SPDX-License-Identifier: MIT
#include "../engine/DitherEngine.h"
#include "../engine/DitherGalleryUI.h"
#include "../engine/DitherMetadata.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace {
using namespace dither_gallery;

struct PreviewSim {
  DitherEngine engine{};
  DitherGalleryApp app{};
  GallerySnapshot snap{};
  DisplayFrame frame{};
  uint32_t nowMs = 0;
  uint32_t lastEffectEpoch = 0;
  uint32_t lastReinitEpoch = 0;

  void reset(uint32_t seed = 0xD174E201u) {
    nowMs = 0;
    lastEffectEpoch = 0;
    lastReinitEpoch = 0;
    engine.init(kWidth, kHeight, seed);
    app.reset(0, seed);
    // Release boot latches cleanly.
    StickSample s{};
    s.online = true;
    PadEvents p{};
    p.online = true;
    for (int i = 0; i < 3; ++i) {
      nowMs += 15;
      app.onInputPoll(nowMs, s, p, false, engine);
    }
    app.takeSnapshot(nowMs, snap);
    renderGalleryFrame(snap, engine, frame);
  }

  void tick(uint32_t dtMs) {
    const uint32_t stepMs = std::max<uint32_t>(10u, dtMs);
    StickSample s{};
    s.online = true;
    PadEvents p{};
    p.online = true;
    nowMs += stepMs;
    app.onInputPoll(nowMs, s, p, false, engine);
    app.takeSnapshot(nowMs, snap);
    DitherGalleryApp::syncEngine(snap, engine, &lastEffectEpoch, &lastReinitEpoch);
    if (!snap.menuOpen && snap.isPlaying) {
      engine.step(stepMs);
    }
    renderGalleryFrame(snap, engine, frame);
  }

  void sendPadAction(uint32_t downMask, float padVx, float padVy, float stkVx, float stkVy,
                     bool stkClick, bool keyDown, uint32_t holdMs) {
    StickSample s{};
    s.online = true;
    s.vx = stkVx;
    s.vy = stkVy;
    s.buttonDown = stkClick;
    PadEvents p{};
    p.online = true;
    p.downMask = downMask;
    p.vx = padVx;
    p.vy = padVy;
    const uint32_t steps = std::max<uint32_t>(1u, holdMs / 20u);
    for (uint32_t i = 0; i < steps; ++i) {
      nowMs += 20;
      app.onInputPoll(nowMs, s, p, keyDown, engine);
    }
    // Release inputs cleanly.
    StickSample sRel{};
    sRel.online = true;
    PadEvents pRel{};
    pRel.online = true;
    for (int i = 0; i < 3; ++i) {
      nowMs += 20;
      app.onInputPoll(nowMs, sRel, pRel, false, engine);
    }
    app.takeSnapshot(nowMs, snap);
    DitherGalleryApp::syncEngine(snap, engine, &lastEffectEpoch, &lastReinitEpoch);
    renderGalleryFrame(snap, engine, frame);
  }
};

}  // namespace

extern "C" {

void* dg_sim_create() {
  auto* sim = new PreviewSim();
  sim->reset();
  return sim;
}

void dg_sim_destroy(void* ptr) {
  delete static_cast<PreviewSim*>(ptr);
}

void dg_sim_reset(void* ptr, uint32_t seed) {
  static_cast<PreviewSim*>(ptr)->reset(seed);
}

void dg_sim_tick(void* ptr, uint32_t dtMs) {
  static_cast<PreviewSim*>(ptr)->tick(dtMs);
}

void dg_sim_select_effect(void* ptr, int effIdx) {
  auto* sim = static_cast<PreviewSim*>(ptr);
  const int target = ((effIdx % int(EffectId::Count)) + int(EffectId::Count)) % int(EffectId::Count);
  while (int(sim->app.effect()) != target) {
    sim->sendPadAction(0, +0.9f, 0.0f, 0.0f, 0.0f, false, false, 20);
  }
}

void dg_sim_select_algo(void* ptr, int algoIdx) {
  auto* sim = static_cast<PreviewSim*>(ptr);
  const int target = ((algoIdx % int(AlgorithmId::Count)) + int(AlgorithmId::Count)) % int(AlgorithmId::Count);
  while (int(sim->app.algorithm()) != target) {
    sim->sendPadAction(0, 0.0f, -0.9f, 0.0f, 0.0f, false, false, 20);
  }
}

void dg_sim_set_param(void* ptr, int paramIdx, int value) {
  auto* sim = static_cast<PreviewSim*>(ptr);
  if (paramIdx < 0 || paramIdx >= 3) return;
  const bool wasAdv = sim->app.advancedParamMode();
  if (!wasAdv) {
    sim->sendPadAction(1u << kPinStart, 0, 0, 0, 0, false, false, 40);
  }
  // Navigate via right-stick U/D then L/R so host UI uses the exact controller state machine!
  for (int guard = 0; guard < 4 && int(sim->app.selectedParam()) != paramIdx; ++guard) {
    sim->sendPadAction(0, 0.0f, 0.0f, 0.0f, -0.9f, false, false, 20);
  }
  const int cur = sim->snap.params[paramIdx];
  const int diff = value - cur;
  if (diff != 0) {
    const float dir = (diff > 0) ? +0.9f : -0.9f;
    const int steps = std::abs(diff);
    for (int i = 0; i < steps && sim->snap.params[paramIdx] != value; ++i) {
      sim->sendPadAction(0, 0.0f, 0.0f, dir, 0.0f, false, false, 20);
    }
  }
  if (!wasAdv && sim->app.advancedParamMode()) {
    sim->sendPadAction(1u << kPinStart, 0, 0, 0, 0, false, false, 40);
  }
}

void dg_sim_set_zoom(void* ptr, float zoom) {
  auto* sim = static_cast<PreviewSim*>(ptr);
  if (sim->app.setZoom(zoom)) {
    sim->app.takeSnapshot(sim->nowMs, sim->snap);
    DitherGalleryApp::syncEngine(
        sim->snap, sim->engine, &sim->lastEffectEpoch, &sim->lastReinitEpoch);
    renderGalleryFrame(sim->snap, sim->engine, sim->frame);
  }
}

// Actions:
// 1=A(Play/Pause/Select), 2=B(Randomize/Back), 3=X(Autoplay), 4=Y(Overlay),
// 5=Sel+Str 0.85s(Menu), 6=L-Stick Left, 7=L-Stick Right, 8=L-Stick Up, 9=L-Stick Down,
// 10=R-Stick Up(Zoom+/Param), 11=R-Stick Down(Zoom-/Param), 12=R-Stick Left(-), 13=R-Stick Right(+),
// 14=R-Click(Reset+1x), 15=KEY Short, 16=KEY Hold, 17=START Tap(Adv Params Mode)
void dg_sim_action(void* ptr, int action) {
  auto* sim = static_cast<PreviewSim*>(ptr);
  switch (action) {
    case 1: sim->sendPadAction(1u << kPinA, 0, 0, 0, 0, false, false, 40); break;
    case 2: sim->sendPadAction(1u << kPinB, 0, 0, 0, 0, false, false, 40); break;
    case 3: sim->sendPadAction(1u << kPinX, 0, 0, 0, 0, false, false, 40); break;
    case 4: sim->sendPadAction(1u << kPinY, 0, 0, 0, 0, false, false, 40); break;
    case 5: sim->sendPadAction((1u << kPinSelect) | (1u << kPinStart), 0, 0, 0, 0, false, false, 860); break;
    case 6: sim->sendPadAction(0, -0.9f, 0, 0, 0, false, false, 20); break;
    case 7: sim->sendPadAction(0, +0.9f, 0, 0, 0, false, false, 20); break;
    case 8: sim->sendPadAction(0, 0, +0.9f, 0, 0, false, false, 20); break;
    case 9: sim->sendPadAction(0, 0, -0.9f, 0, 0, false, false, 20); break;
    case 10: sim->sendPadAction(0, 0, 0, 0, +0.9f, false, false, 20); break;
    case 11: sim->sendPadAction(0, 0, 0, 0, -0.9f, false, false, 20); break;
    case 12: sim->sendPadAction(0, 0, 0, -0.9f, 0, false, false, 20); break;
    case 13: sim->sendPadAction(0, 0, 0, +0.9f, 0, false, false, 20); break;
    case 14: sim->sendPadAction(0, 0, 0, 0, 0, true, false, 20); break;
    case 15: sim->sendPadAction(0, 0, 0, 0, 0, false, true, 60); break;
    case 16: sim->sendPadAction(0, 0, 0, 0, 0, false, true, 860); break;
    case 17: sim->sendPadAction(1u << kPinStart, 0, 0, 0, 0, false, false, 40); break;
    default: break;
  }
}

void dg_sim_copy_pixels(void* ptr, uint8_t* outGray, int outLen) {
  auto* sim = static_cast<PreviewSim*>(ptr);
  if (!outGray || outLen < kWidth * kHeight) return;
  for (int y = 0; y < kHeight; ++y) {
    for (int x = 0; x < kWidth; ++x) {
      // Reflective LCD palette: bright background 242, dark ink 18.
      outGray[y * kWidth + x] = sim->frame.isWhite(x, y) ? 242u : 18u;
    }
  }
}

int dg_sim_get_stats(void* ptr, char* outJson, int cap) {
  auto* sim = static_cast<PreviewSim*>(ptr);
  const auto& ed = effectDescriptor(sim->snap.effect);
  const auto& ad = algorithmDescriptor(sim->snap.algorithm);
  char paramsJson[320] = "";
  int pos = 0;
  for (uint8_t i = 0; i < ed.paramCount; ++i) {
    const auto& pd = ed.params[i];
    pos += std::snprintf(
        paramsJson + pos, sizeof(paramsJson) - size_t(pos),
        "%s{\"id\":\"%s\",\"label\":\"%s\",\"min\":%d,\"max\":%d,\"default\":%d,\"val\":%d}",
        (i > 0) ? "," : "", pd.id, pd.label, pd.minVal, pd.maxVal, pd.defaultVal,
        sim->snap.params[i]);
  }
  const int n = std::snprintf(
      outJson, size_t(cap),
      "{\"appId\":\"%s\",\"version\":\"%s\",\"created\":\"%s\",\"battery\":\"%s\","
      "\"effectIndex\":%d,\"effectId\":\"%s\",\"effectName\":\"%s\","
      "\"algoIndex\":%d,\"algoId\":\"%s\",\"algoName\":\"%s\","
      "\"selectedParam\":%u,\"zoom\":%.2f,\"advancedParamMode\":%s,\"isPlaying\":%s,\"autoplay\":%s,"
      "\"overlayVisible\":%s,\"menuOpen\":%s,\"menuPage\":%u,\"menuCursor\":%u,"
      "\"frameHash\":\"%08x\",\"params\":[%s]}",
      appId, version, created, batteryText,
      int(sim->snap.effect), ed.idStr, ed.name,
      int(sim->snap.algorithm), ad.idStr, ad.name,
      unsigned(sim->snap.selectedParam),
      double(sim->snap.zoom),
      sim->snap.advancedParamMode ? "true" : "false",
      sim->snap.isPlaying ? "true" : "false",
      sim->snap.autoplay ? "true" : "false",
      sim->snap.overlayVisible ? "true" : "false",
      sim->snap.menuOpen ? "true" : "false",
      unsigned(sim->snap.menuPage),
      unsigned(sim->snap.menuCursor),
      sim->frame.fnv1aHash(),
      paramsJson);
  return std::min(n, cap - 1);
}

}  // extern "C"
