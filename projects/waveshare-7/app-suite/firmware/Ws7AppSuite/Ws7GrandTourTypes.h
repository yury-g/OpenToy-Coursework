// SPDX-License-Identifier: MIT
#pragma once

#include <cstddef>
#include <cstdint>

namespace ws7_suite {

enum class RoadChaseEngineMode : uint8_t {
  GrandTour = 0,  // Default at boot: native 800x480 RGB565 RoadChase Grand Tour
  Classic = 1,    // Retained 640x480 RLCD-adapted classic RoadChase
};

enum GrandTourState : uint8_t {
  TOUR_STATE_PLAY = 0,
  TOUR_STATE_PAUSED = 1,
  TOUR_STATE_VICTORY = 2,
};

enum GrandTourTerrain : uint8_t {
  TOUR_TERRAIN_HIGHWAY = 0,
  TOUR_TERRAIN_LAKE = 1,            // Playable speedboat chapter
  TOUR_TERRAIN_RIVER_BRIDGE = 2,
  TOUR_TERRAIN_CANYON = 3,
  TOUR_TERRAIN_DESERT = 7,
  TOUR_TERRAIN_FOREST = 8,
  TOUR_TERRAIN_SNOW = 4,
  TOUR_TERRAIN_DOWNTOWN = 5,
  TOUR_TERRAIN_HARBOR_CHANNEL = 6,  // Playable speedboat chapter
};

inline constexpr uint8_t kGrandTourTerrainCount = 9U;
inline constexpr uint16_t kGrandTourAllTerrainsMask = (1U << kGrandTourTerrainCount) - 1U;

enum GrandTourVehicle : uint8_t {
  TOUR_VEHICLE_CAR = 0,
  TOUR_VEHICLE_BOAT = 1,
};

enum GrandTourLighting : uint8_t {
  TOUR_LIGHT_MORNING = 0,
  TOUR_LIGHT_DAY = 1,
  TOUR_LIGHT_GOLDEN = 2,
  TOUR_LIGHT_TWILIGHT = 3,
};

enum GrandTourEncounterBit : uint8_t {
  TOUR_ENC_CIVILIAN_CAR = 0,
  TOUR_ENC_CARGO_VAN = 1,
  TOUR_ENC_INTERCEPTOR = 2,
  TOUR_ENC_SWEEPER_SUV = 3,
  TOUR_ENC_GADGET_CAR = 4,
  TOUR_ENC_PATROL_BOAT = 5,
  TOUR_ENC_WATER_CRAFT = 6,
  TOUR_ENC_HAZARD = 7,
};

inline constexpr uint8_t kGrandTourAllRivalsMask =
    static_cast<uint8_t>((1U << TOUR_ENC_INTERCEPTOR) | (1U << TOUR_ENC_SWEEPER_SUV) |
                         (1U << TOUR_ENC_GADGET_CAR) | (1U << TOUR_ENC_PATROL_BOAT));
inline constexpr uint8_t kGrandTourAllEncountersMask = 0xFFU;

inline constexpr uint32_t kGrandTourDurationMs = 1800000U;  // Exact 1800 seconds (30 minutes)
inline constexpr uint8_t kGrandTourChapterCount = 24U;
inline constexpr uint8_t kGrandTourLapCount = 3U;
inline constexpr uint32_t kGrandTourChapterMs = kGrandTourDurationMs / kGrandTourChapterCount;  // 75,000 ms

struct TourRect {
  int x = 0;
  int y = 0;
  int w = 0;
  int h = 0;

  constexpr bool contains(int px, int py) const {
    return px >= x && px < (x + w) && py >= y && py < (y + h);
  }
};

enum class Kit : uint8_t { Burst, Rocket, Seeker, Tacks, Slick };
inline constexpr const char* kKitLabel[] = {"BURST","ROCKET","SEEKER","TACKS","SLICK"};
namespace tour_ui {
inline constexpr TourRect kBtnView{8,110,138,60};
inline constexpr TourRect kBtnEra{8,178,138,62};
inline constexpr TourRect kBtnKit{654, 178, 138, 62};
inline constexpr TourRect kBtnFire{654, 248, 138, 58};
inline constexpr TourRect kBtnDial{8, 248, 138, 58};
// Top utility controls (non-overlapping with center stage ribbon)
inline constexpr TourRect kBtnApps{8, 8, 78, 38};
inline constexpr TourRect kBtnPause{94, 8, 84, 38};
inline constexpr TourRect kBtnClassic{186, 8, 74, 38};
inline constexpr TourRect kBtnHud{714, 8, 78, 38};

// Bottom-left pilot & manual steering controls
inline constexpr TourRect kBtnSteerLeft{8, 380, 66, 38};
inline constexpr TourRect kBtnSteerRight{80, 380, 66, 38};
inline constexpr TourRect kBtnAutoPilot{8, 426, 138, 46};

// Bottom-right speed & adaptive auto-speed controls
inline constexpr TourRect kBtnSpeedDown{654, 380, 66, 38};
inline constexpr TourRect kBtnSpeedUp{726, 380, 66, 38};
inline constexpr TourRect kBtnAutoSpeed{654, 426, 138, 46};

// Victory screen restart button
inline constexpr TourRect kBtnNewTour{280, 380, 240, 56};
}  // namespace tour_ui

struct GrandTourUiHighlight {
  bool apps = false;
  bool pause = false;
  bool classic = false;
  bool hud = false;
  bool steerLeft = false;
  bool steerRight = false;
  bool autoPilot = false;
  bool speedDown = false;
  bool speedUp = false;
  bool autoSpeed = false;
  bool newTour = false;
  bool kit = false, view = false, era = false;
  bool fire = false;
  bool dial = false;
  uint8_t dialState = 0;
};

struct GrandTourChapterSpec {
  GrandTourTerrain terrain;
  GrandTourVehicle vehicle;
  GrandTourLighting lighting;
  uint8_t lap;
  uint16_t baseCruiseKmh;
  uint16_t maxCruiseKmh;
  int16_t curveAmpPx;
  uint16_t curveFreqQ8;
  int16_t halfWidthPx;
  uint16_t spawnSpacingM;
  uint8_t rivalBiasPct;  // 0..100 probability bias for rival spy vehicles
  const char* title;
};

inline constexpr const char* grandTourTerrainId(uint8_t terrain) {
  switch (terrain) {
    case TOUR_TERRAIN_HIGHWAY: return "highway";
    case TOUR_TERRAIN_DESERT: return "desert";
    case TOUR_TERRAIN_FOREST: return "forest";
    case TOUR_TERRAIN_LAKE: return "lake";
    case TOUR_TERRAIN_RIVER_BRIDGE: return "river_bridge";
    case TOUR_TERRAIN_CANYON: return "canyon";
    case TOUR_TERRAIN_SNOW: return "snow";
    case TOUR_TERRAIN_DOWNTOWN: return "downtown";
    case TOUR_TERRAIN_HARBOR_CHANNEL: return "harbor_channel";
    default: return "highway";
  }
}

inline constexpr const char* grandTourTerrainLabel(uint8_t terrain) {
  switch (terrain) {
    case TOUR_TERRAIN_HIGHWAY: return "HIGHWAY";
    case TOUR_TERRAIN_DESERT: return "DESERT";
    case TOUR_TERRAIN_FOREST: return "FOREST";
    case TOUR_TERRAIN_LAKE: return "ALPINE LAKE";
    case TOUR_TERRAIN_RIVER_BRIDGE: return "RIVER BRIDGE";
    case TOUR_TERRAIN_CANYON: return "RED CANYON";
    case TOUR_TERRAIN_SNOW: return "SNOW PASS";
    case TOUR_TERRAIN_DOWNTOWN: return "DOWNTOWN";
    case TOUR_TERRAIN_HARBOR_CHANNEL: return "HARBOR SEA";
    default: return "HIGHWAY";
  }
}

inline constexpr const char* grandTourVehicleId(uint8_t vehicle) {
  return (vehicle == TOUR_VEHICLE_BOAT) ? "boat" : "car";
}

inline constexpr const char* grandTourStateId(uint8_t st) {
  switch (st) {
    case TOUR_STATE_PLAY: return "play";
    case TOUR_STATE_PAUSED: return "paused";
    case TOUR_STATE_VICTORY: return "victory";
    default: return "play";
  }
}

inline constexpr GrandTourChapterSpec kGrandTourChapters[kGrandTourChapterCount] = {
    // Lap 1 (0:00 - 10:00): Coastal Discovery
    {TOUR_TERRAIN_HIGHWAY, TOUR_VEHICLE_CAR, TOUR_LIGHT_MORNING, 1, 138, 178, 72, 160, 168, 52, 28, "COASTAL HIGHWAY"},
    {TOUR_TERRAIN_RIVER_BRIDGE, TOUR_VEHICLE_CAR, TOUR_LIGHT_DAY, 1, 132, 170, 56, 150, 144, 54, 34, "TWIN RIVER BRIDGE"},
    {TOUR_TERRAIN_LAKE, TOUR_VEHICLE_BOAT, TOUR_LIGHT_DAY, 1, 96, 128, 68, 135, 240, 56, 38, "EMERALD LAKE RUN"},
    {TOUR_TERRAIN_CANYON, TOUR_VEHICLE_CAR, TOUR_LIGHT_DAY, 1, 136, 178, 108, 195, 146, 50, 42, "RED MESA CANYON"},
    {TOUR_TERRAIN_DOWNTOWN, TOUR_VEHICLE_CAR, TOUR_LIGHT_GOLDEN, 1, 128, 166, 62, 155, 170, 48, 44, "MARINA DOWNTOWN"},
    {TOUR_TERRAIN_SNOW, TOUR_VEHICLE_CAR, TOUR_LIGHT_MORNING, 1, 124, 162, 92, 185, 152, 52, 42, "ALPINE SNOW PASS"},
    {TOUR_TERRAIN_HARBOR_CHANNEL, TOUR_VEHICLE_BOAT, TOUR_LIGHT_DAY, 1, 102, 136, 82, 155, 232, 54, 44, "AZURE SEA CHANNEL"},
    {TOUR_TERRAIN_HIGHWAY, TOUR_VEHICLE_CAR, TOUR_LIGHT_GOLDEN, 1, 148, 190, 88, 175, 168, 48, 46, "SUNSET EXPRESSWAY"},

    // Lap 2 (10:00 - 20:00): Continental Pursuit
    {TOUR_TERRAIN_DESERT, TOUR_VEHICLE_CAR, TOUR_LIGHT_GOLDEN, 2, 150, 194, 124, 215, 144, 46, 50, "CINDER FLATS"},
    {TOUR_TERRAIN_RIVER_BRIDGE, TOUR_VEHICLE_CAR, TOUR_LIGHT_DAY, 2, 144, 186, 74, 175, 140, 46, 52, "HIGH GORGE SPAN"},
    {TOUR_TERRAIN_LAKE, TOUR_VEHICLE_BOAT, TOUR_LIGHT_MORNING, 2, 108, 142, 86, 160, 236, 48, 50, "REGATTA LAKE"},
    {TOUR_TERRAIN_SNOW, TOUR_VEHICLE_CAR, TOUR_LIGHT_TWILIGHT, 2, 136, 176, 112, 205, 148, 48, 52, "GLACIER RIDGE"},
    {TOUR_TERRAIN_DOWNTOWN, TOUR_VEHICLE_CAR, TOUR_LIGHT_TWILIGHT, 2, 140, 182, 78, 180, 168, 44, 56, "NEON MIDTOWN"},
    {TOUR_TERRAIN_FOREST, TOUR_VEHICLE_CAR, TOUR_LIGHT_DAY, 2, 160, 204, 102, 195, 164, 45, 54, "CEDAR RUN"},
    {TOUR_TERRAIN_HARBOR_CHANNEL, TOUR_VEHICLE_BOAT, TOUR_LIGHT_GOLDEN, 2, 114, 148, 96, 175, 228, 46, 56, "CORAL REEF STRAIT"},
    {TOUR_TERRAIN_RIVER_BRIDGE, TOUR_VEHICLE_CAR, TOUR_LIGHT_TWILIGHT, 2, 152, 194, 82, 185, 140, 45, 56, "BAY VIADUCT"},

    // Lap 3 (20:00 - 30:00): Grand Finale Tour
    {TOUR_TERRAIN_HIGHWAY, TOUR_VEHICLE_CAR, TOUR_LIGHT_MORNING, 3, 168, 214, 110, 210, 164, 42, 60, "RIVIERA AUTOSTRADA"},
    {TOUR_TERRAIN_LAKE, TOUR_VEHICLE_BOAT, TOUR_LIGHT_DAY, 3, 116, 152, 98, 180, 232, 44, 60, "MIRROR GLACIER LAKE"},
    {TOUR_TERRAIN_CANYON, TOUR_VEHICLE_CAR, TOUR_LIGHT_DAY, 3, 162, 208, 134, 230, 142, 42, 62, "CRIMSON SWITCHBACK"},
    {TOUR_TERRAIN_RIVER_BRIDGE, TOUR_VEHICLE_CAR, TOUR_LIGHT_GOLDEN, 3, 158, 202, 88, 195, 138, 43, 62, "GOLDEN ARCH BRIDGE"},
    {TOUR_TERRAIN_SNOW, TOUR_VEHICLE_CAR, TOUR_LIGHT_TWILIGHT, 3, 146, 188, 122, 220, 146, 44, 62, "STARLIGHT ICE PASS"},
    {TOUR_TERRAIN_DOWNTOWN, TOUR_VEHICLE_CAR, TOUR_LIGHT_TWILIGHT, 3, 154, 198, 86, 195, 166, 41, 64, "METROPOLIS FINALE"},
    {TOUR_TERRAIN_HARBOR_CHANNEL, TOUR_VEHICLE_BOAT, TOUR_LIGHT_GOLDEN, 3, 122, 158, 108, 190, 224, 43, 64, "SPY ISLAND LAGOON"},
    {TOUR_TERRAIN_HIGHWAY, TOUR_VEHICLE_CAR, TOUR_LIGHT_GOLDEN, 3, 174, 222, 96, 190, 170, 44, 58, "VICTORY PROMENADE"},
};

struct GrandTourTelemetry {
  uint8_t state = TOUR_STATE_PLAY;
  uint8_t terrain = TOUR_TERRAIN_HIGHWAY;
  uint8_t vehicle = TOUR_VEHICLE_CAR;
  uint8_t chapterIndex = 0U;
  uint8_t chapterCount = kGrandTourChapterCount;
  uint8_t lap = 1U;
  uint8_t totalLaps = kGrandTourLapCount;
  bool autoPilot = true;
  bool autoSpeed = true;
  bool victory = false;
  uint32_t activeTimeMs = 0U;
  uint32_t targetDurationMs = kGrandTourDurationMs;
  uint32_t speedKmh = 0U;
  uint32_t targetSpeedKmh = 0U;
  uint32_t distanceMeters = 0U;
  uint32_t score = 0U;
  uint32_t bumps = 0U;
  uint8_t cleanMask = 0U;
  uint32_t overtakes = 0U;
  uint32_t autoSteerAdjusts = 0U;
  uint32_t autoSpeedAdjusts = 0U;
  uint32_t simTicks = 0U;
  uint16_t terrainsVisitedMask = 0U;
  uint8_t encountersSeenMask = 0U;
  uint8_t boatChaptersVisited = 0U;
  uint8_t boatChaptersCompleted = 0U;
  const char* terrainId = "highway";
  const char* terrainLabel = "HIGHWAY";
  const char* chapterLabel = "COASTAL HIGHWAY";
  const char* vehicleId = "car";
  const char* stateId = "play";
};

enum TourEntityKind : uint8_t {
  ENTITY_CIVILIAN_CAR = 0,
  ENTITY_CARGO_VAN = 1,
  ENTITY_RIVAL_INTERCEPTOR = 2,
  ENTITY_RIVAL_SWEEPER_SUV = 3,
  ENTITY_RIVAL_GADGET_CAR = 4,
  ENTITY_WATER_SAILBOAT = 5,
  ENTITY_WATER_CRUISER = 6,
  ENTITY_RIVAL_PATROL_BOAT = 7,
};

struct TourEntity {
  bool active = false;
  uint8_t kind = ENTITY_CIVILIAN_CAR;
  uint8_t variant = 0U;
  int8_t blinkerDir = 0;  // -1 left, 0 none, +1 right
  float screenY = 0.0f;   // Visual Y on 480px canvas (player is at kPlayerScreenY)
  float laneNorm = 0.0f;  // [-0.85 .. +0.85] relative to road half-width
  float targetLaneNorm = 0.0f;
  float speedKmh = 90.0f;
  float halfW = 16.0f;
  float halfH = 26.0f;
  uint16_t aiTimerMs = 0U;
  uint16_t gadgetTimerMs = 0U;
  bool seenCounted = false;
  bool tail = false;
  uint8_t slip = 0;
  bool passedByPlayer = false;
  bool bumped = false;
};

enum TourHazardKind : uint8_t {
  HAZARD_OIL_SLICK = 0,
  HAZARD_SMOKE_PUFF = 1,
  HAZARD_ROAD_CONES = 2,
  HAZARD_BUOY_RED = 3,
  HAZARD_BUOY_GREEN = 4,
  HAZARD_DRIFT_LOG = 5,
};

struct TourHazard {
  bool active = false;
  uint8_t kind = HAZARD_OIL_SLICK;
  float screenY = 0.0f;
  float laneNorm = 0.0f;
  float radiusPx = 14.0f;
  bool seenCounted = false;
  bool hitAlready = false;
};

enum TourParticleKind : uint8_t {
  PARTICLE_SPRAY = 0,
  PARTICLE_WAKE = 1,
  PARTICLE_SPARK = 2,
  PARTICLE_SMOKE = 3,
  PARTICLE_SPLASH = 4,
};

struct TourParticle {
  bool active = false;
  uint8_t kind = PARTICLE_SPRAY;
  float x = 0.0f;
  float y = 0.0f;
  float vx = 0.0f;
  float vy = 0.0f;
  uint16_t lifeMs = 0U;
  uint16_t maxLifeMs = 1U;
  uint8_t sizePx = 3U;
};

}  // namespace ws7_suite
