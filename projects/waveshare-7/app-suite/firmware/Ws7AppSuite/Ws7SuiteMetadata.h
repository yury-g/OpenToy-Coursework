// SPDX-License-Identifier: MIT
#pragma once

#include <cstddef>
#include <cstdint>

namespace ws7_suite {

constexpr char SUITE_APP_ID[] = "ws7-app-suite";
constexpr char SUITE_NAME[] = "OPENTOY 7";
constexpr char SUITE_VERSION[] = "0.1.0";
constexpr char SUITE_CREATED[] = "2026-12-11";
constexpr char SUITE_TARGET[] = "waveshare-esp32-s3-touch-lcd-7-v1.2";
constexpr char SUITE_BATTERY_TEXT[] = "BAT --";

constexpr int SCREEN_W = 800;
constexpr int SCREEN_H = 480;
constexpr int VIEWPORT_X0 = 80;
constexpr int VIEWPORT_W = 640;
constexpr int VIEWPORT_H = 480;
constexpr int RAIL_W = 80;

enum Ws7AppId : uint8_t {
  WS7_APP_ROADCHASE = 0,
  WS7_APP_EYES1 = 1,
  WS7_APP_DITHER = 2,
  WS7_APP_VIBES = 3,
  WS7_APP_DELSARTE = 4,
};

constexpr size_t kWs7AppCount = 5;

struct Ws7AppInfo {
  Ws7AppId id;
  const char* appId;
  const char* label;
  const char* subtitle;
  const char* statusNote;
};

constexpr Ws7AppInfo kWs7Apps[kWs7AppCount] = {
    {WS7_APP_ROADCHASE, "road-chase", "ROADCHASE", "640X480 TOP-DOWN CHASE", "PLAYABLE TOUCH + AF ASSIST (NO AUDIO)"},
    {WS7_APP_EYES1, "rlcd-eyes", "EYES 1", "ANIMATRONIC COMPANION", "TOUCH GAZE + POKE + PERSONALITY"},
    {WS7_APP_DITHER, "dither-gallery", "DITHER", "ORDERED & ERR-DIFFUSE", "LEFT/RIGHT SCENE + TAP PLAY/PAUSE"},
    {WS7_APP_VIBES, "vibes", "VIBES", "PROCEDURAL DITHER LAB", "LEFT/RIGHT SCENE + TAP PLAY/PAUSE"},
    {WS7_APP_DELSARTE, "ws7-delsarte", "DELSARTE", "NATIVE 800X480 PLATE", "3X3 TOUCH GAZE + 1.2S PROVENANCE"},
};

}  // namespace ws7_suite
