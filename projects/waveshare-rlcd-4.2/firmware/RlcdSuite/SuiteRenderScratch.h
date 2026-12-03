// SPDX-License-Identifier: MIT
#pragma once

#if __has_include("eyes/NativeEyes.h")
#include "eyes/NativeEyes.h"
#else
#include "../RlcdEyes/NativeEyes.h"
#endif

#if __has_include("dg/DitherEngine.h")
#include "dg/DitherEngine.h"
#include "dg/DitherGalleryUI.h"
#else
#include "../../../dither-gallery/engine/DitherEngine.h"
#include "../../../dither-gallery/engine/DitherGalleryUI.h"
#endif

#if __has_include("vibes/VibesEngine.h")
#include "vibes/VibesEngine.h"
#include "vibes/VibesApp.h"
#else
#include "../../../vibes/engine/VibesEngine.h"
#include "../../../vibes/engine/VibesApp.h"
#endif

#include <cstdint>

namespace rlcd_suite {

// Display-task-owned scratch & PSRAM-backed shared dither engine.
// Kept outside task stacks and outside stateMutex snapshots to prevent 15KB/1MB stack or mutex bloat.
struct SuiteRenderScratch {
  uint8_t eyes[rlcd_eyes::frameBytes]{};
  dither_gallery::DisplayFrame ditherFrame{};
  dither_gallery::DitherEngine ditherEngine{};
  vibes_app::VibesEngine vibesEngine{};
  uint32_t ditherLastEffectEpoch = 0;
  uint32_t ditherLastReinitEpoch = 0;
  uint32_t ditherLastVirtualMs = 0;
  uint32_t vibesLastSceneEpoch = 0;
  uint32_t vibesLastReinitEpoch = 0;
  uint32_t vibesLastVirtualMs = 0;
  uint8_t lastActiveRenderer = 0;  // 0=none, 1=dither, 2=vibes (shared ditherEngine handoff guard)
  bool ditherInitAttempted = false;
  bool ditherAllocOk = false;
  bool vibesInitAttempted = false;
  bool vibesAllocOk = false;
  dither_gallery::ClockUsFn clockFn = nullptr;
  void* clockCtx = nullptr;
  dither_gallery::RenderPhaseTimingsUs lastFrameTimings{};

  SuiteRenderScratch() = default;
  SuiteRenderScratch(const SuiteRenderScratch&) = delete;
  SuiteRenderScratch& operator=(const SuiteRenderScratch&) = delete;

  bool ensureDitherInitialized(
      dither_gallery::DitherEffectEngine::AllocFn allocFn =
          dither_gallery::DitherEffectEngine::defaultAlloc,
      dither_gallery::DitherEffectEngine::FreeFn freeFn =
          dither_gallery::DitherEffectEngine::defaultFree,
      uint32_t seed = 0xD174E201u,
      dither_gallery::YieldFn yieldFn = nullptr,
      void* yieldCtx = nullptr,
      dither_gallery::ClockUsFn clockFnArg = nullptr,
      void* clockCtxArg = nullptr,
      dither_gallery::DitherEffectEngine::AllocFn smallAllocFn = nullptr,
      dither_gallery::DitherEffectEngine::FreeFn smallFreeFn = nullptr) {
    if (clockFnArg) {
      clockFn = clockFnArg;
      clockCtx = clockCtxArg;
    }
    if (ditherInitAttempted) {
      if (ditherAllocOk && clockFnArg) ditherEngine.setClockCallback(clockFnArg, clockCtxArg);
      return ditherAllocOk;
    }
    ditherInitAttempted = true;
    ditherAllocOk = ditherEngine.init(dither_gallery::kWidth,
                                      dither_gallery::kHeight,
                                      seed,
                                      allocFn,
                                      freeFn,
                                      yieldFn,
                                      yieldCtx,
                                      smallAllocFn,
                                      smallFreeFn);
    if (ditherAllocOk && clockFn) {
      ditherEngine.setClockCallback(clockFn, clockCtx);
    }
    return ditherAllocOk;
  }

  bool ensureVibesInitialized(
      dither_gallery::DitherEffectEngine::AllocFn allocFn =
          dither_gallery::DitherEffectEngine::defaultAlloc,
      dither_gallery::DitherEffectEngine::FreeFn freeFn =
          dither_gallery::DitherEffectEngine::defaultFree,
      uint32_t seed = 0x561B3501u,
      dither_gallery::YieldFn yieldFn = nullptr,
      void* yieldCtx = nullptr,
      dither_gallery::ClockUsFn clockFnArg = nullptr,
      void* clockCtxArg = nullptr,
      dither_gallery::DitherEffectEngine::AllocFn smallAllocFn = nullptr,
      dither_gallery::DitherEffectEngine::FreeFn smallFreeFn = nullptr) {
    if (clockFnArg) {
      clockFn = clockFnArg;
      clockCtx = clockCtxArg;
    }
    if (vibesInitAttempted) {
      if (vibesAllocOk && clockFnArg) vibesEngine.setClockCallback(clockFnArg, clockCtxArg);
      return vibesAllocOk;
    }
    if (!ensureDitherInitialized(allocFn,
                                 freeFn,
                                 0xD174E201u,
                                 yieldFn,
                                 yieldCtx,
                                 clockFn,
                                 clockCtx,
                                 smallAllocFn,
                                 smallFreeFn)) {
      vibesInitAttempted = true;
      vibesAllocOk = false;
      return false;
    }
    vibesInitAttempted = true;
    vibesAllocOk = vibesEngine.init(dither_gallery::kWidth,
                                    dither_gallery::kHeight,
                                    seed,
                                    allocFn,
                                    freeFn,
                                    yieldFn,
                                    yieldCtx,
                                    &ditherEngine,
                                    smallAllocFn,
                                    smallFreeFn);
    if (vibesAllocOk && clockFn) {
      vibesEngine.setClockCallback(clockFn, clockCtx);
    }
    return vibesAllocOk;
  }
};

}  // namespace rlcd_suite
