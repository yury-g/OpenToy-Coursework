// SPDX-License-Identifier: MIT
#pragma once

#include "../Metadata.h"
#include "../core/RoadChaseCore.h"
#include "RoadChaseSprites.h"

#if __has_include("TinyFont3x5.h")
#include "TinyFont3x5.h"
#else
#include "../../../../animatronic-eyes/shared/TinyFont3x5.h"
#endif

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace road_chase {

namespace render_detail {

// Delegates all standard chars directly to shared TinyFont3x5 and adds ! + < > | glyphs.
inline const uint8_t* glyph3x5Ext(char c) {
  static const uint8_t kBang[5] = {2, 2, 2, 0, 2};
  static const uint8_t kPlus[5] = {0, 2, 7, 2, 0};
  static const uint8_t kLt[5] = {1, 2, 4, 2, 1};
  static const uint8_t kGt[5] = {4, 2, 1, 2, 4};
  static const uint8_t kPipe[5] = {2, 2, 2, 2, 2};
  switch (c) {
    case '!': return kBang;
    case '+': return kPlus;
    case '<': return kLt;
    case '>': return kGt;
    case '|': return kPipe;
    default: return opentoy_tiny_ui::glyph3x5(c);
  }
}

inline int textWidth(const char* text, int scale = 1) {
  if (!text || !text[0]) return 0;
  return int(std::strlen(text)) * 4 * scale - scale;
}

inline void drawTextRaw(DisplayFrame& frame,
                        int x,
                        int y,
                        const char* text,
                        bool white,
                        int scale = 1) {
  if (!text || scale < 1) return;
  int curX = x;
  for (size_t i = 0; text[i] != '\0'; ++i) {
    const uint8_t* g = glyph3x5Ext(text[i]);
    for (int r = 0; r < 5; ++r) {
      const uint8_t bits = g[r];
      for (int c = 0; c < 3; ++c) {
        if (!(bits & (4u >> c))) continue;
        for (int sy = 0; sy < scale; ++sy) {
          for (int sx = 0; sx < scale; ++sx) {
            frame.setWhite(curX + c * scale + sx, y + r * scale + sy, white);
          }
        }
      }
    }
    curX += 4 * scale;
  }
}

// Contrast halo around dark glyphs (APP-STATUS-BAR.md compliant, no opaque bar).
inline void drawHaloText(DisplayFrame& frame,
                         int x,
                         int y,
                         const char* text,
                         int scale = 2) {
  if (!text || scale < 1) return;
  const int pad = (scale >= 2) ? 2 : 1;
  int curX = x;
  for (size_t i = 0; text[i] != '\0'; ++i) {
    const uint8_t* g = glyph3x5Ext(text[i]);
    for (int r = 0; r < 5; ++r) {
      const uint8_t bits = g[r];
      for (int c = 0; c < 3; ++c) {
        if (!(bits & (4u >> c))) continue;
        const int x0 = curX + c * scale;
        const int y0 = y + r * scale;
        for (int py = y0 - pad; py < y0 + scale + pad; ++py) {
          for (int px = x0 - pad; px < x0 + scale + pad; ++px) {
            frame.setWhite(px, py, true);
          }
        }
      }
    }
    curX += 4 * scale;
  }
  drawTextRaw(frame, x, y, text, false, scale);
}

inline void drawCenteredHaloText(DisplayFrame& frame, int y, const char* text, int scale = 2) {
  const int w = textWidth(text, scale);
  drawHaloText(frame, (kWidth - w) / 2, y, text, scale);
}

inline void drawCardBox(DisplayFrame& f, int x, int y, int w, int h) {
  sprites::fillRect(f, x - 2, y - 2, w + 4, h + 4, true);
  sprites::drawRectOutline(f, x, y, w, h, false, 2);
  sprites::fillRect(f, x + 2, y + 2, w - 4, h - 4, true);
  sprites::drawRectOutline(f, x + 4, y + 4, w - 8, h - 8, false, 1);
}

inline int worldToScreenY(float worldA, float camA) {
  const float ra = worldA - camA;
  return RoadChaseGame::kCamScreenY - int(std::lround(ra * RoadChaseGame::kPxPerUnitA));
}

inline int worldToScreenCenterX(float worldA, float centerB, float tGame) {
  const int roadCx = RoadChaseGame::roadCenterScreenX(worldA, tGame);
  const float relB = centerB - RoadChaseGame::kRoadMidB;
  return roadCx + int(std::lround(relB * RoadChaseGame::kPxPerUnitB));
}

inline void drawHighwayWorld(const RoadChaseSnapshot& snap, DisplayFrame& out) {
  out.clearWhite();
  constexpr int kRoadHalfPx = int(3.5f * RoadChaseGame::kPxPerUnitB);  // 98 px -> 196 px road
  constexpr int kCurbW = 6;
  const Deco deco = RoadChaseGame::sceneDeco(snap.sceneIdx);

  for (int y = 0; y < kHeight; ++y) {
    const float worldA =
        snap.camA + float(RoadChaseGame::kCamScreenY - y) / RoadChaseGame::kPxPerUnitA;
    const int cx = RoadChaseGame::roadCenterScreenX(worldA, snap.tGame);
    const int roadL = cx - kRoadHalfPx;
    const int roadR = cx + kRoadHalfPx;

    // Inner solid road edge lines (2 px)
    sprites::fillRect(out, roadL - 2, y, 2, 1, false);
    sprites::fillRect(out, roadR + 1, y, 2, 1, false);

    // Chunky alternating 12 px rumble curb blocks (no 1-px dither shimmer!)
    const int curbPhase = int(std::floor(worldA * 1.4f));
    if ((curbPhase & 1) == 0) {
      sprites::fillRect(out, roadL - 2 - kCurbW, y, kCurbW, 1, false);
      sprites::fillRect(out, roadR + 3, y, kCurbW, 1, false);
    }

    // 3 dashed highway lane dividers (4 lanes across ROAD_L..ROAD_R)
    const int dashPhase = int(std::floor(worldA * 0.85f));
    if ((dashPhase & 1) == 0) {
      for (int laneDiv = -1; laneDiv <= 1; ++laneDiv) {
        const int lx = cx + laneDiv * 49;
        sprites::fillRect(out, lx - 1, y, 3, 1, false);
      }
    }

    // Sparse chunky turf/water motion ticks in off-road verges
    const int vergePhase = int(std::floor(worldA * 0.7f));
    if ((vergePhase & 3) == 0 && (y % 3 == 0)) {
      if (roadL - 24 > 6) sprites::fillRect(out, 10, y, 6, 1, false);
      if (roadR + 24 < kWidth - 6) sprites::fillRect(out, kWidth - 16, y, 6, 1, false);
    }
  }

  // Deterministic chunky roadside landmarks scrolling along left/right verges
  const int aStart = int(std::floor(snap.camA)) - 9;
  const int aEnd = int(std::floor(snap.camA)) + 12;
  const uint32_t seed = uint32_t(snap.sceneIdx * 77 + 3);
  for (int ai = aStart; ai <= aEnd; ++ai) {
    if ((ai & 1) != 0) continue;
    const int sy = worldToScreenY(float(ai), snap.camA);
    if (sy < -12 || sy >= kHeight + 12) continue;
    const int cx = RoadChaseGame::roadCenterScreenX(float(ai), snap.tGame);
    if (RoadChaseGame::hash2(ai, -1, seed) % 100u < 42u) {
      const int lx = cx - kRoadHalfPx - 24;
      if (lx >= 12) sprites::drawRoadsideDeco(out, lx, sy, deco);
    }
    if (RoadChaseGame::hash2(ai, 1, seed) % 100u < 42u) {
      const int rx = cx + kRoadHalfPx + 24;
      if (rx <= kWidth - 12) sprites::drawRoadsideDeco(out, rx, sy, deco);
    }
  }

  // Pass 1: Ground-level hazards (Oil & Smoke)
  for (const auto& e : snap.ents) {
    if (e.t != E_OIL && e.t != E_SMOKE) continue;
    const int cx = worldToScreenCenterX(e.a + 0.6f, e.b + 0.55f, snap.tGame);
    const int cy = worldToScreenY(e.a + 0.6f, snap.camA);
    if (cy < -24 || cy > kHeight + 24) continue;
    if (e.t == E_OIL) {
      sprites::drawOilSlick(out, cx, cy);
    } else {
      sprites::drawSmokeCloud(out, cx, cy, e.timer);
    }
  }

  // Pass 2: Traffic, Enemies & Allied Weapon Van
  for (const auto& e : snap.ents) {
    if (e.t != E_CIV && e.t != E_RAMMER && e.t != E_GUNNER && e.t != E_VAN) continue;
    const float halfW = (e.t == E_VAN) ? 0.55f : 0.4f;
    const float lenA = (e.t == E_VAN) ? 2.55f : 1.6f;
    const int cx = worldToScreenCenterX(e.a + lenA * 0.5f, e.b + halfW, snap.tGame);
    const int yTop = worldToScreenY(e.a + lenA, snap.camA);
    if (yTop < -50 || yTop > kHeight + 10) continue;
    switch (e.t) {
      case E_CIV: sprites::drawCivilianCar(out, cx, yTop, e.style); break;
      case E_RAMMER: sprites::drawEnemyRammer(out, cx, yTop); break;
      case E_GUNNER: sprites::drawEnemyGunner(out, cx, yTop); break;
      case E_VAN: sprites::drawWeaponVan(out, cx, yTop); break;
      default: break;
    }
  }

  // Pass 3: Player Spy Car (flashes cleanly during post-hit invulnerability)
  if (snap.state != ST_OVER && snap.pl.dead <= 0.0f) {
    const bool blinkHide = (snap.pl.invuln > 0.0f) && ((int(snap.pl.invuln * 10.0f) & 1) != 0);
    if (!blinkHide) {
      const int px = worldToScreenCenterX(snap.pl.a + 0.8f, snap.pl.b + 0.4f, snap.tGame);
      const int pyTop = worldToScreenY(snap.pl.a + 1.6f, snap.camA);
      sprites::drawPlayerCar(out, px, pyTop);
    }
  }

  // Pass 4: Projectiles & Explosions
  for (const auto& e : snap.ents) {
    if (e.t == E_BULLET || e.t == E_MISSILE) {
      const int cx = worldToScreenCenterX(e.a, e.b, snap.tGame);
      const int cy = worldToScreenY(e.a, snap.camA);
      sprites::drawPlayerBullet(out, cx, cy, e.t == E_MISSILE);
    } else if (e.t == E_EBULLET) {
      const int cx = worldToScreenCenterX(e.a, e.b, snap.tGame);
      const int cy = worldToScreenY(e.a, snap.camA);
      sprites::drawEnemyBullet(out, cx, cy);
    } else if (e.t == E_EXPL) {
      const int cx = worldToScreenCenterX(e.a, e.b, snap.tGame);
      const int cy = worldToScreenY(e.a, snap.camA);
      sprites::drawExplosion(out, cx, cy, e.timer);
    }
  }
}

inline void drawGameplayHud(const RoadChaseSnapshot& snap, DisplayFrame& out) {
  if (snap.state == ST_TITLE || snap.state == ST_HELP) return;

  char leftRow[40];
  std::snprintf(leftRow, sizeof(leftRow), "SCR:%06lu %lu.%luKM",
                static_cast<unsigned long>(snap.score),
                static_cast<unsigned long>(snap.distanceMeters / 1000u),
                static_cast<unsigned long>((snap.distanceMeters % 1000u) / 100u));
  drawHaloText(out, 8, 20, leftRow, 2);

  // Fuel is always readable alongside lives/hull even when gadget ammo is active.
  const int fuelPct =
      (snap.fuel <= 0.0f) ? 0 : std::min(100, std::max(1, int(snap.fuel + 0.5f)));
  const bool lowFuel = (snap.fuel <= 25.0f);

  char rightRow[40];
  std::snprintf(rightRow, sizeof(rightRow),
                lowFuel ? "LV:%d HP:%d !FUEL:%d%%" : "LV:%d HP:%d FUEL:%d%%",
                snap.lives, int(snap.pl.hull), fuelPct);
  const int rw = textWidth(rightRow, 2);
  drawHaloText(out, kWidth - 8 - rw, 20, rightRow, 2);

  // Compact third HUD row: weapon/gadget readout on right + non-color inverted low-fuel badge on left.
  char wpnRow[32];
  if (snap.pl.sp != SP_NONE && snap.pl.ammo > 0) {
    std::snprintf(wpnRow, sizeof(wpnRow), "%s:%d", specialName(snap.pl.sp), snap.pl.ammo);
  } else {
    std::snprintf(wpnRow, sizeof(wpnRow), "WPN:MG");
  }
  const int ww = textWidth(wpnRow, 2);
  drawHaloText(out, kWidth - 8 - ww, 34, wpnRow, 2);

  if (lowFuel) {
    // High-contrast 1-bit inverted badge (does not rely on color or blink phase).
    sprites::fillRect(out, 6, 32, 92, 15, true);
    sprites::fillRect(out, 8, 34, 88, 11, false);
    sprites::drawRectOutline(out, 9, 35, 86, 9, true, 1);
    sprites::fillRect(out, 11, 36, 82, 7, false);
    drawTextRaw(out, 14, 37, "! LOW FUEL !", true, 1);
  }

  if (snap.state == ST_PLAY && snap.banner > 0.0f && snap.bannerText[0] != '\0') {
    drawCenteredHaloText(out, 48, snap.bannerText, 2);
  }
}

inline void drawStateModal(const RoadChaseSnapshot& snap, DisplayFrame& out) {
  if (snap.state == ST_TITLE) {
    drawCardBox(out, 46, 56, 308, 188);
    drawCenteredHaloText(out, 68, "ROADCHASE", 4);
    drawCenteredHaloText(out, 98, "1-BIT ADAPTATION OF AGENT RUN", 1);

    char hiBuf[32];
    std::snprintf(hiBuf, sizeof(hiBuf), "BEST SCORE: %06lu", static_cast<unsigned long>(snap.hiScore));
    drawCenteredHaloText(out, 118, hiBuf, 2);

    drawCenteredHaloText(out, 144, "STICKS: STEER + THROTTLE/BRAKE", 1);
    drawCenteredHaloText(out, 156, "A / R-CLICK: FIRE   X: SMOKE   B: BRAKE", 1);
    drawCenteredHaloText(out, 178, "> START / A: PLAY <", 2);
    drawCenteredHaloText(out, 202, "SELECT: INSTRUCTIONS   Y: HUD", 1);
    drawCenteredHaloText(out, 218, "AVOID WHITE TRAFFIC - BLAST BLACK FOES", 1);
  } else if (snap.state == ST_HELP) {
    drawCardBox(out, 30, 48, 340, 206);
    drawCenteredHaloText(out, 58, "HOW TO PLAY", 3);
    drawHaloText(out, 46, 86, "LEFT/RIGHT STICKS: STEER + SPEED", 1);
    drawHaloText(out, 46, 100, "A OR RIGHT CLICK: FORWARD CANNONS", 1);
    drawHaloText(out, 46, 114, "X BUTTON: DEPLOY SMOKE / OIL / MISSILE", 1);
    drawHaloText(out, 46, 128, "B BUTTON: HARD BRAKE   START: PAUSE", 1);
    drawHaloText(out, 46, 142, "Y BUTTON: HIDE/RESTORE STATUS OVERLAY", 1);
    drawHaloText(out, 46, 162, "WHITE CARS: CIVILIANS - DO NOT SHOOT!", 1);
    drawHaloText(out, 46, 176, "BLACK CARS: RAMMERS + GUNNERS - BLAST!", 1);
    drawHaloText(out, 46, 190, "W CARGO VAN: DOCK REAR FOR AMMO + FUEL", 1);
    drawCenteredHaloText(out, 214, "START / A: PLAY", 2);
    drawCenteredHaloText(out, 234, "SELECT / B: BACK TO TITLE", 1);
  } else if (snap.state == ST_PAUSE) {
    drawCardBox(out, 84, 92, 232, 118);
    drawCenteredHaloText(out, 106, "PAUSED", 3);
    drawCenteredHaloText(out, 140, "START: RESUME CHASE", 2);
    drawCenteredHaloText(out, 164, "SELECT: RESTART RUN", 2);
    drawCenteredHaloText(out, 188, "Y: TOGGLE STATUS OVERLAY", 1);
  } else if (snap.state == ST_OVER) {
    drawCardBox(out, 58, 66, 284, 170);
    drawCenteredHaloText(out, 78, "GAME OVER", 3);
    char line[40];
    std::snprintf(line, sizeof(line), "SCORE: %06lu", static_cast<unsigned long>(snap.score));
    drawCenteredHaloText(out, 112, line, 2);
    std::snprintf(line, sizeof(line), "BEST:  %06lu  DST: %luM",
                  static_cast<unsigned long>(std::max(snap.score, snap.hiScore)),
                  static_cast<unsigned long>(snap.distanceMeters));
    drawCenteredHaloText(out, 132, line, 2);
    if (snap.newHi) {
      drawCenteredHaloText(out, 154, "NEW HIGH SCORE!", 2);
    }
    drawCenteredHaloText(out, 182, "START / A: PLAY AGAIN", 2);
    drawCenteredHaloText(out, 206, "SELECT: TITLE   Y: HUD", 1);
  }
}

// APP-STATUS-BAR.md v1.1 overlay drawn AFTER the full-canvas road scene using a 1-px white halo.
inline void drawAppStatusOverlay(const RoadChaseSnapshot& snap, DisplayFrame& out) {
  char row1Left[48];
  std::snprintf(row1Left, sizeof(row1Left), "%s V%s %s", appName, version, created);
  drawHaloText(out, 8, 6, row1Left, 2);

  const int batW = opentoy_tiny_ui::textWidth3x5(batteryText, 2);
  drawHaloText(out, kWidth - 8 - batW, 6, batteryText, 2);

  char bottomLeft[48];
  std::snprintf(bottomLeft, sizeof(bottomLeft), "PAD:%s STK:%s T%d Y:HUD",
                snap.padOnline ? "ON" : "OFF",
                snap.stickOnline ? "ON" : "OFF",
                snap.difficultyTier);
  drawHaloText(out, 8, 289, bottomLeft, 1);

  char bottomRight[32];
  std::snprintf(bottomRight, sizeof(bottomRight), "%luFPS R:%luMS",
                static_cast<unsigned long>(snap.telemetry.fps),
                static_cast<unsigned long>(snap.telemetry.lastRenderMs));
  const int brW = textWidth(bottomRight, 1);
  drawHaloText(out, kWidth - 8 - brW, 289, bottomRight, 1);
}

}  // namespace render_detail

inline void renderDisplayFrame(const RoadChaseSnapshot& snap, DisplayFrame& out) {
  render_detail::drawHighwayWorld(snap, out);
  render_detail::drawGameplayHud(snap, out);
  render_detail::drawStateModal(snap, out);
  if (snap.overlayVisible) {
    render_detail::drawAppStatusOverlay(snap, out);
  }
}

}  // namespace road_chase
