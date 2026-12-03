// SPDX-License-Identifier: MIT
#pragma once

#include "RoadChaseCore.h"
#include <algorithm>
#include <cstdint>
#include <cstring>

namespace road_chase {

// Coordinates independent 10 ms input sampling + RoadChaseGame simulation with
// periodic 40 ms display deadlines, catch-up without burst, and rollover-safe
// sample-to-transfer-completion latency accounting.
class RoadChaseScheduler {
 public:
  RoadChaseGame game;

  void reset(uint32_t startMs = 0, uint32_t seed = 0x1234567u) {
    game.reset(startMs, seed);
    lastInputPollMs_ = startMs;
    hasInputPoll_ = false;
    nextDisplayDeadlineMs_ = startMs;
    scheduledDeadlineMs_ = startMs;
    lastStartMs_ = uint32_t(startMs - kDisplayPeriodMs);
    lastDisplayCycleMs_ = startMs;
    hasDisplayCycle_ = false;
    lastTransferMs_ = startMs;
    hasTransfer_ = false;
    fpsWindowStartMs_ = startMs;
    fpsWindowTransfers_ = 0;

    stickOnline_ = false;
    stickButtonDown_ = false;
    stickRawX_ = 512;
    stickRawY_ = 512;
    padOnline_ = false;
    padRawX_ = 512;
    padRawY_ = 512;
    padDownMask_ = 0;

    pendingHasMeaningful_ = false;
    oldestMeaningfulMs_ = 0;
    latestMeaningfulMs_ = 0;
    telemetry_ = TelemetrySnapshot{};
  }

  void onInputPoll(uint32_t nowMs, const StickSample& stick, const PadEvents& pad) {
    ++telemetry_.inputSamples;
    if (hasInputPoll_) {
      const uint32_t gap = uint32_t(nowMs - lastInputPollMs_);
      if (gap > telemetry_.inputMaxGapMs) {
        telemetry_.inputMaxGapMs = gap;
      }
    }
    hasInputPoll_ = true;
    lastInputPollMs_ = nowMs;

    const bool stickActive =
        stick.online && (stick.vx != 0.0f || stick.vy != 0.0f || stick.buttonDown || stick.clickEdge);
    const bool padActive =
        pad.online && (pad.vx != 0.0f || pad.vy != 0.0f || pad.downMask != 0u ||
                       pad.a || pad.b || pad.x || pad.y || pad.select || pad.start);
    const bool connChanged = (stick.online != stickOnline_) || (pad.online != padOnline_) ||
                             (pad.downMask != padDownMask_) || (stick.buttonDown != stickButtonDown_);

    stickOnline_ = stick.online;
    stickButtonDown_ = stick.online && stick.buttonDown;
    stickRawX_ = stick.online ? stick.rawX : 512;
    stickRawY_ = stick.online ? stick.rawY : 512;
    padOnline_ = pad.online;
    padRawX_ = pad.online ? pad.rawX : 512;
    padRawY_ = pad.online ? pad.rawY : 512;
    padDownMask_ = pad.online ? pad.downMask : 0u;

    const GState prevState = game.state;
    const bool prevOverlay = game.overlayVisible;
    game.step(nowMs, stick, pad);

    const bool meaningful = stickActive || padActive || connChanged ||
                            (game.state != prevState) || (game.overlayVisible != prevOverlay);
    if (meaningful) {
      if (!pendingHasMeaningful_) {
        pendingHasMeaningful_ = true;
        oldestMeaningfulMs_ = nowMs;
      } else {
        ++telemetry_.coalescedInputs;
      }
      latestMeaningfulMs_ = nowMs;
    }
  }

  bool shouldRunDisplay(uint32_t nowMs) const {
    return int32_t(nowMs - nextDisplayDeadlineMs_) >= 0;
  }

  uint32_t nextDisplayDeadlineMs() const { return nextDisplayDeadlineMs_; }

  void takeSnapshot(uint32_t snapNowMs, RoadChaseSnapshot& out) {
    out.state = game.state;
    out.mode = game.mode;
    out.pl = game.pl;
    std::memcpy(out.ents, game.ents, sizeof(out.ents));
    out.camA = game.camA;
    out.baseWorldA = game.baseWorldA;
    out.baseTimeSec = game.baseTimeSec;
    out.fuel = game.fuel;
    out.banner = game.banner;
    out.noScoreT = game.noScoreT;
    out.idleSec = game.idleSec;
    out.tGame = game.tGame;
    out.score = game.score;
    out.hiScore = game.hiScore;
    out.distanceMeters = game.distanceMeters();
    out.creativeBestScore = game.creativeBestScore;
    out.creativeBestDistM = game.creativeBestDistM;
    out.autoBestScore = game.autoBestScore;
    out.autoBestDistM = game.autoBestDistM;
    out.lives = game.lives;
    out.sceneIdx = game.sceneIdx;
    out.routeLaps = game.routeLaps;
    out.difficultyTier = game.difficultyTier();
    out.newHi = game.newHi;
    out.overlayVisible = game.overlayVisible;
    std::memcpy(out.bannerText, game.bannerText, sizeof(out.bannerText));
    out.audio = game.audio;
    out.audioStats = audioStats_;
    out.musicShouldPlay = game.musicShouldPlayNow();
    out.engineShouldPlay = (game.state == ST_PLAY) && (game.pl.dead <= 0.0f);
    out.engineSpeedNorm =
        RoadChaseGame::clampf((game.pl.speed - RoadChaseGame::kMinSpeed) /
                                  (RoadChaseGame::kMaxSpeed - RoadChaseGame::kMinSpeed),
                              0.0f, 1.0f);

    out.stickOnline = stickOnline_;
    out.stickButtonDown = stickButtonDown_;
    out.stickRawX = stickRawX_;
    out.stickRawY = stickRawY_;
    out.padOnline = padOnline_;
    out.padRawX = padRawX_;
    out.padRawY = padRawY_;
    out.padDownMask = padDownMask_;

    out.snapshotTimeMs = snapNowMs;
    out.hasPendingMeaningful = pendingHasMeaningful_;
    out.oldestMeaningfulMs = oldestMeaningfulMs_;
    out.latestMeaningfulMs = latestMeaningfulMs_;
    out.telemetry = telemetry_;

    pendingHasMeaningful_ = false;

    const uint32_t lag = uint32_t(snapNowMs - nextDisplayDeadlineMs_);
    if (int32_t(lag) < 0 || lag > 1000u) {
      scheduledDeadlineMs_ = snapNowMs;
    } else {
      scheduledDeadlineMs_ = nextDisplayDeadlineMs_;
    }
    lastStartMs_ = snapNowMs;
  }

  void completeDisplayFrame(uint32_t doneMs,
                            uint32_t renderDurationMs,
                            bool transferred,
                            const RoadChaseSnapshot& snap) {
    if (hasDisplayCycle_) {
      const uint32_t gap = uint32_t(doneMs - lastDisplayCycleMs_);
      telemetry_.displayLastGapMs = gap;
      if (gap > telemetry_.displayMaxGapMs) {
        telemetry_.displayMaxGapMs = gap;
      }
    }
    hasDisplayCycle_ = true;
    lastDisplayCycleMs_ = doneMs;

    const uint32_t gridNext = uint32_t(scheduledDeadlineMs_ + kDisplayPeriodMs);
    if (int32_t(doneMs - gridNext) < 0) {
      nextDisplayDeadlineMs_ = gridNext;
    } else {
      const uint32_t minPeriodNext = uint32_t(lastStartMs_ + kDisplayPeriodMs);
      const uint32_t minDoneNext = uint32_t(doneMs + 1u);
      nextDisplayDeadlineMs_ =
          (int32_t(minPeriodNext - minDoneNext) > 0) ? minPeriodNext : minDoneNext;
    }

    if (transferred) {
      if (hasTransfer_) {
        const uint32_t xferGap = uint32_t(doneMs - lastTransferMs_);
        telemetry_.transferLastGapMs = xferGap;
        if (xferGap > telemetry_.transferMaxGapMs) {
          telemetry_.transferMaxGapMs = xferGap;
        }
        telemetry_.hasTransferGap = true;
      }
      hasTransfer_ = true;
      lastTransferMs_ = doneMs;
      ++telemetry_.transfers;
      ++fpsWindowTransfers_;
      telemetry_.lastRenderMs = renderDurationMs;
      if (renderDurationMs > telemetry_.maxRenderMs) {
        telemetry_.maxRenderMs = renderDurationMs;
      }
      if (snap.hasPendingMeaningful) {
        const uint32_t oldestAge = uint32_t(doneMs - snap.oldestMeaningfulMs);
        const uint32_t latestAge = uint32_t(doneMs - snap.latestMeaningfulMs);
        telemetry_.lastOldestLatencyMs = oldestAge;
        telemetry_.lastLatestLatencyMs = latestAge;
        if (oldestAge > telemetry_.maxInputLatencyMs) {
          telemetry_.maxInputLatencyMs = oldestAge;
        }
        telemetry_.hasLatency = true;
      }
    } else {
      ++telemetry_.skipped;
    }

    const uint32_t fpsElapsed = uint32_t(doneMs - fpsWindowStartMs_);
    if (fpsElapsed >= 1000u) {
      telemetry_.fps = (fpsWindowTransfers_ * 1000u + fpsElapsed / 2u) / fpsElapsed;
      fpsWindowStartMs_ = doneMs;
      fpsWindowTransfers_ = 0;
    } else if (telemetry_.transfers > 0 && telemetry_.fps == 0 && fpsElapsed >= 200u) {
      telemetry_.fps = (fpsWindowTransfers_ * 1000u + fpsElapsed / 2u) / fpsElapsed;
    }
  }

  void fillAudioSync(uint32_t& lastSeq, AudioSyncSnapshot& out) const {
    game.fillAudioSync(lastSeq, out);
  }

  void setAudioStats(const AudioStats& s) { audioStats_ = s; }
  const AudioStats& audioStats() const { return audioStats_; }
  const TelemetrySnapshot& telemetry() const { return telemetry_; }

 private:
  AudioStats audioStats_{};
  uint32_t lastInputPollMs_ = 0;
  bool hasInputPoll_ = false;
  uint32_t nextDisplayDeadlineMs_ = 0;
  uint32_t scheduledDeadlineMs_ = 0;
  uint32_t lastStartMs_ = 0;
  uint32_t lastDisplayCycleMs_ = 0;
  bool hasDisplayCycle_ = false;
  uint32_t lastTransferMs_ = 0;
  bool hasTransfer_ = false;
  uint32_t fpsWindowStartMs_ = 0;
  uint32_t fpsWindowTransfers_ = 0;

  bool stickOnline_ = false;
  bool stickButtonDown_ = false;
  uint16_t stickRawX_ = 512;
  uint16_t stickRawY_ = 512;
  bool padOnline_ = false;
  uint16_t padRawX_ = 512;
  uint16_t padRawY_ = 512;
  uint32_t padDownMask_ = 0;

  bool pendingHasMeaningful_ = false;
  uint32_t oldestMeaningfulMs_ = 0;
  uint32_t latestMeaningfulMs_ = 0;
  TelemetrySnapshot telemetry_{};
};

}  // namespace road_chase
