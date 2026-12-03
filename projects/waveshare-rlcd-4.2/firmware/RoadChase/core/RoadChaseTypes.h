// SPDX-License-Identifier: MIT
#pragma once

#include "../Metadata.h"
#include "../audio/RoadChaseAudio.h"
#include <cstdint>

namespace road_chase {

enum Deco : uint8_t { D_TREES = 0, D_LAKE, D_BRIDGE, D_DESERT, D_SNOW, D_CITY };

enum EType : uint8_t {
  E_NONE = 0,
  E_CIV,
  E_RAMMER,
  E_GUNNER,
  E_VAN,
  E_OIL,
  E_SMOKE,
  E_BULLET,
  E_EBULLET,
  E_MISSILE,
  E_EXPL
};

enum Special : uint8_t { SP_NONE = 0, SP_OIL, SP_SMOKE, SP_MISSILE };

enum PlayMode : uint8_t { MODE_CREATIVE = 0, MODE_AUTO = 1, MODE_NORMAL = 2 };

enum GState : uint8_t { ST_TITLE = 0, ST_HELP, ST_PLAY, ST_PAUSE, ST_OVER };

struct InState {
  float sx = 0.0f;
  float sy = 0.0f;
  float rawSy = 0.0f;  // Pure stick vertical axis without B-button override (for Pause volume).
  bool fire = false;
  bool brake = false;
  bool fireEdge = false;
  bool brakeEdge = false;
  bool specialEdge = false;
  bool startEdge = false;
  bool selEdge = false;
  bool hudEdge = false;
};

struct Ent {
  EType t = E_NONE;
  float a = 0.0f;
  float b = 0.0f;
  float va = 0.0f;
  float vb = 0.0f;
  float timer = 0.0f;
  float spin = 0.0f;
  uint8_t style = 0;
  int8_t hp = 0;
};

struct Player {
  float a = 0.0f;
  float b = 0.1f;
  float speed = 5.0f;
  float vb = 0.0f;
  float spin = 0.0f;
  float invuln = 0.0f;
  float dead = 0.0f;
  float fireCd = 0.0f;
  float specialCd = 0.0f;
  float hitCd = 0.0f;
  Special sp = SP_SMOKE;
  int ammo = 3;
  int8_t hull = 3;
};

struct TelemetrySnapshot {
  uint32_t fps = 0;
  uint32_t lastRenderMs = 0;
  uint32_t maxRenderMs = 0;
  uint32_t displayLastGapMs = 0;
  uint32_t displayMaxGapMs = 0;
  uint32_t transferLastGapMs = 0;
  uint32_t transferMaxGapMs = 0;
  uint32_t inputMaxGapMs = 0;
  uint32_t lastOldestLatencyMs = 0;
  uint32_t lastLatestLatencyMs = 0;
  uint32_t maxInputLatencyMs = 0;
  uint32_t transfers = 0;
  uint32_t skipped = 0;
  uint32_t inputSamples = 0;
  uint32_t coalescedInputs = 0;
  bool hasLatency = false;
  bool hasTransferGap = false;
};

struct RoadChaseSnapshot {
  static constexpr int kMaxEnt = 40;
  GState state = ST_TITLE;
  PlayMode mode = MODE_CREATIVE;
  Player pl{};
  Ent ents[kMaxEnt]{};
  float camA = 0.0f;
  double baseWorldA = 0.0;
  double baseTimeSec = 0.0;
  float fuel = 100.0f;
  float banner = 0.0f;
  float noScoreT = 0.0f;
  float idleSec = 0.0f;
  float tGame = 0.0f;
  uint32_t score = 0;
  uint32_t hiScore = 0;
  uint32_t distanceMeters = 0;
  uint32_t creativeBestScore = 0;
  uint32_t creativeBestDistM = 0;
  uint32_t autoBestScore = 0;
  uint32_t autoBestDistM = 0;
  int lives = 3;
  int sceneIdx = 0;
  uint32_t routeLaps = 0;
  int difficultyTier = 1;
  bool newHi = false;
  bool overlayVisible = true;
  char bannerText[32]{};
  AudioSettings audio{};
  AudioStats audioStats{};
  bool musicShouldPlay = true;
  bool engineShouldPlay = false;
  float engineSpeedNorm = 0.0f;

  bool stickOnline = false;
  bool stickButtonDown = false;
  uint16_t stickRawX = 512;
  uint16_t stickRawY = 512;
  bool padOnline = false;
  uint16_t padRawX = 512;
  uint16_t padRawY = 512;
  uint32_t padDownMask = 0;

  uint32_t snapshotTimeMs = 0;
  bool hasPendingMeaningful = false;
  uint32_t oldestMeaningfulMs = 0;
  uint32_t latestMeaningfulMs = 0;
  TelemetrySnapshot telemetry{};
  char batteryOverride[12]{};
  bool suiteHosted = false;
};

inline const char* specialName(Special sp) {
  static const char* const kNames[] = {"MG", "OIL", "SMOKE", "MISSILE"};
  return (uint8_t(sp) < 4u) ? kNames[uint8_t(sp)] : "MG";
}

inline const char* playModeName(PlayMode m) {
  switch (m) {
    case MODE_CREATIVE: return "CREATIVE";
    case MODE_AUTO: return "AUTO";
    case MODE_NORMAL: return "NORMAL";
  }
  return "CREATIVE";
}

inline const char* stateName(GState st) {
  switch (st) {
    case ST_TITLE: return "TITLE";
    case ST_HELP: return "HELP";
    case ST_PLAY: return "PLAY";
    case ST_PAUSE: return "PAUSE";
    case ST_OVER: return "OVER";
  }
  return "TITLE";
}

}  // namespace road_chase
