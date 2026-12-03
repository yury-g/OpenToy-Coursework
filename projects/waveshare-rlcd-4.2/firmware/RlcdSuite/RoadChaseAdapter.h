// SPDX-License-Identifier: MIT
#pragma once

#if __has_include("rc/core/RoadChaseScheduler.h")
#include "rc/core/RoadChaseScheduler.h"
#include "rc/renderer/RoadChaseRenderer.h"
#else
#include "../RoadChase/core/RoadChaseScheduler.h"
#include "../RoadChase/renderer/RoadChaseRenderer.h"
#endif

#include <cstdint>

namespace rlcd_suite {

// Non-invasive lifecycle adapter hosting RoadChaseScheduler + renderDisplayFrame
// with frozen virtual clock while suspended so idle/spawn/latency timers never jump.
class RoadChaseAdapter {
 public:
  void reset(uint32_t nowMs, uint32_t seed) {
    seed_ = seed ? seed : 0x1234567u;
    scheduler_.reset(nowMs, seed_);
    suspended_ = false;
    suspendStartMs_ = nowMs;
    suspendedOffsetMs_ = 0u;
    initialized_ = true;
  }

  void enter(uint32_t nowMs, bool overlayVisible) {
    if (!initialized_) {
      reset(nowMs, seed_);
    } else if (suspended_) {
      suspendedOffsetMs_ += uint32_t(nowMs - suspendStartMs_);
      suspended_ = false;
    }
    scheduler_.game.setOverlayVisible(overlayVisible);
  }

  void suspend(uint32_t nowMs) {
    if (!initialized_ || suspended_) return;
    // Freeze active human play cleanly into ST_PAUSE without advancing timers or resetting score.
    if (scheduler_.game.state == road_chase::ST_PLAY &&
        scheduler_.game.mode == road_chase::MODE_CREATIVE) {
      const uint32_t vNow = virtualNow(nowMs);
      road_chase::StickSample neutralStick{};
      neutralStick.online = true;
      road_chase::PadEvents pausePress{};
      pausePress.online = true;
      pausePress.start = true;
      pausePress.downMask = (1u << road_chase::kPinStart);
      scheduler_.onInputPoll(vNow, neutralStick, pausePress);

      road_chase::PadEvents pauseRel{};
      pauseRel.online = true;
      scheduler_.onInputPoll(vNow, neutralStick, pauseRel);
    }
    suspendStartMs_ = nowMs;
    suspended_ = true;
  }

  void setOverlayVisible(bool visible) { scheduler_.game.setOverlayVisible(visible); }

  void onInputPoll(uint32_t nowMs,
                   const road_chase::StickSample& stick,
                   const road_chase::PadEvents& pad) {
    if (!initialized_ || suspended_) return;
    scheduler_.onInputPoll(virtualNow(nowMs), stick, pad);
  }

  bool shouldRunDisplay(uint32_t nowMs) const {
    return initialized_ && !suspended_ && scheduler_.shouldRunDisplay(virtualNow(nowMs));
  }

  void takeSnapshot(uint32_t nowMs, road_chase::RoadChaseSnapshot& out) {
    if (!initialized_) return;
    scheduler_.takeSnapshot(suspended_ ? suspendStartMs_ : virtualNow(nowMs), out);
    out.suiteHosted = true;
  }

  void completeDisplayFrame(uint32_t doneMs,
                            uint32_t renderDurationMs,
                            bool transferred,
                            const road_chase::RoadChaseSnapshot& snap) {
    if (!initialized_ || suspended_) return;
    scheduler_.completeDisplayFrame(virtualNow(doneMs), renderDurationMs, transferred, snap);
  }

  void fillAudioSync(uint32_t& lastSeq, road_chase::AudioSyncSnapshot& out) const {
    scheduler_.fillAudioSync(lastSeq, out);
  }

  void setAudioStats(const road_chase::AudioStats& stats) { scheduler_.setAudioStats(stats); }

  road_chase::RoadChaseGame& game() { return scheduler_.game; }
  const road_chase::RoadChaseGame& game() const { return scheduler_.game; }
  road_chase::RoadChaseScheduler& scheduler() { return scheduler_; }
  const road_chase::RoadChaseScheduler& scheduler() const { return scheduler_; }
  uint32_t virtualNow(uint32_t nowMs) const { return uint32_t(nowMs - suspendedOffsetMs_); }
  bool isSuspended() const { return suspended_; }

 private:
  road_chase::RoadChaseScheduler scheduler_{};
  uint32_t seed_ = 0x1234567u;
  uint32_t suspendStartMs_ = 0;
  uint32_t suspendedOffsetMs_ = 0;
  bool initialized_ = false;
  bool suspended_ = false;
};

}  // namespace rlcd_suite
