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
  static const uint8_t kQuestion[5] = {7, 1, 2, 0, 2};
  switch (c) {
    case '!': return kBang;
    case '+': return kPlus;
    case '<': return kLt;
    case '>': return kGt;
    case '|': return kPipe;
    case '?': return kQuestion;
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

// Draws a crisp battery outline containing '?' (honest unknown SOC/charging) + voltage text.
inline void drawBatteryUnknownBadge(DisplayFrame& frame,
                                    int rightX,
                                    int y,
                                    const char* voltText,
                                    int textScale = 2,
                                    bool whiteInk = false) {
  const char* label = (voltText && voltText[0]) ? voltText : "--";
  const int tw = textWidth(label, textScale);
  constexpr int kIconW = 22;
  constexpr int kIconH = 14;
  constexpr int kGap = 5;
  const int textY = y;
  const int iconY = (textScale >= 3) ? (y + 1) : (y - 2);
  const int totalW = kIconW + kGap + tw;
  const int iconX = rightX - totalW;
  const bool haloWhite = !whiteInk;

  // Solid contrast backing + 1-px halo behind battery shell so '?' stays crisp over noisy scenes.
  sprites::fillRect(frame, iconX - 1, iconY - 1, kIconW + 2, kIconH + 2, haloWhite);
  sprites::drawRectOutline(frame, iconX, iconY, 20, kIconH, whiteInk, 1);
  sprites::fillRect(frame, iconX + 20, iconY + 4, 2, 6, whiteInk);
  // Center 6x10 '?' glyph cleanly inside the 18x12 interior.
  const uint8_t* qg = glyph3x5Ext('?');
  for (int r = 0; r < 5; ++r) {
    for (int c = 0; c < 3; ++c) {
      if (!(qg[r] & (4u >> c))) continue;
      sprites::fillRect(frame, iconX + 7 + c * 2, iconY + 2 + r * 2, 2, 2, whiteInk);
    }
  }

  // Draw contrasting halo around voltage string, then foreground glyphs.
  const int pad = (textScale >= 2) ? 2 : 1;
  int curX = iconX + kIconW + kGap;
  for (size_t i = 0; label[i] != '\0'; ++i) {
    const uint8_t* g = glyph3x5Ext(label[i]);
    for (int r = 0; r < 5; ++r) {
      const uint8_t bits = g[r];
      for (int c = 0; c < 3; ++c) {
        if (!(bits & (4u >> c))) continue;
        const int x0 = curX + c * textScale;
        const int y0 = textY + r * textScale;
        sprites::fillRect(frame, x0 - pad, y0 - pad, textScale + 2 * pad, textScale + 2 * pad, haloWhite);
      }
    }
    curX += 4 * textScale;
  }
  drawTextRaw(frame, iconX + kIconW + kGap, textY, label, whiteInk, textScale);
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

inline int worldToScreenCenterX(float worldA,
                                float centerB,
                                double totalElapsedSec,
                                double baseWorldA = 0.0) {
  const int roadCx = RoadChaseGame::roadCenterScreenX(worldA, totalElapsedSec, baseWorldA);
  const float relB = centerB - RoadChaseGame::kRoadMidB;
  return roadCx + int(std::lround(relB * RoadChaseGame::kPxPerUnitB));
}

inline void drawHighwayWorld(const RoadChaseSnapshot& snap, DisplayFrame& out) {
  out.clearWhite();
  constexpr int kRoadHalfPx = int(3.5f * RoadChaseGame::kPxPerUnitB);  // 98 px -> 196 px road
  constexpr int kCurbW = 6;
  const Deco deco = RoadChaseGame::sceneDeco(snap.sceneIdx);
  const double totalSec = snap.baseTimeSec + double(snap.tGame);

  for (int y = 0; y < kHeight; ++y) {
    const float worldA =
        snap.camA + float(RoadChaseGame::kCamScreenY - y) / RoadChaseGame::kPxPerUnitA;
    const int cx = RoadChaseGame::roadCenterScreenX(worldA, totalSec, snap.baseWorldA);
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

    // Distinct world-anchored monochrome off-road terrain backdrops (no pixel-dither flicker!)
    if (deco == D_LAKE) {
      // LAKESIDE: grassy left embankment + sinuous right shoreline opening onto lake ripples
      const int grassPhase = int(std::floor(worldA * 0.7f));
      if ((grassPhase & 3) == 0 && (y % 3 == 0) && roadL - 24 > 6) {
        sprites::fillRect(out, 10, y, 6, 1, false);
      }
      const int shoreOff = int(std::lround(7.0f * detail::sinLut(worldA * 0.35f)));
      const int shoreX = std::min(kWidth - 28, roadR + 14 + shoreOff);
      sprites::fillRect(out, shoreX, y, 2, 1, false);
      // Sparse chunky horizontal water waves on right lake ONLY (worldA-anchored + subtle flow)
      const int waveBand = int(std::floor(worldA * 1.15f));
      if ((waveBand % 5 == 0) && (y % 2 == 0)) {
        const int flowShift = int(totalSec * 9.0) & 15;
        const int wx0 = shoreX + 8 + ((waveBand * 13 + flowShift) % 34);
        if (wx0 + 12 < kWidth - 4) sprites::fillRect(out, wx0, y, 12, 1, false);
        const int wx1 = wx0 + 26;
        if (wx1 + 10 < kWidth - 4) sprites::fillRect(out, wx1, y, 10, 1, false);
      }
    } else if (deco == D_BRIDGE) {
      // RIVER BRIDGE: concrete bridge parapet guardrails & cross ribs + twin-side river currents
      sprites::fillRect(out, roadL - 13, y, 3, 1, false);
      sprites::fillRect(out, roadR + 11, y, 3, 1, false);
      if (int(std::floor(worldA * 0.6f)) % 6 == 0 && (y & 1) == 0) {
        sprites::fillRect(out, roadL - 12, y, 4, 1, false);
        sprites::fillRect(out, roadR + 9, y, 4, 1, false);
      }
      const int rivBand = int(std::floor(worldA * 1.3f));
      if ((rivBand & 3) == 0 && (y % 2 == 0)) {
        const int drift = int(totalSec * 14.0) % 20;
        const int lx = 8 + ((rivBand * 7 + drift) % std::max(12, roadL - 34));
        if (lx + 11 < roadL - 15) sprites::fillRect(out, lx, y, 11, 1, false);
        const int rx = roadR + 18 + ((rivBand * 11 + drift) % std::max(12, (kWidth - 18) - (roadR + 28)));
        if (rx + 11 < kWidth - 4) sprites::fillRect(out, rx, y, 11, 1, false);
      }
    } else if (deco == D_DESERT) {
      // CANYON PASS: chunky stepped canyon mesa rim lines along outer edges
      const int mesaStep = int(std::floor(worldA * 0.45f));
      const int rimOff = ((mesaStep * 5) & 7);
      if ((y % 4) == 0) {
        if (roadL - 36 > 4) sprites::fillRect(out, 4, y, 6 + rimOff, 1, false);
        if (roadR + 36 < kWidth - 4) sprites::fillRect(out, kWidth - 10 - rimOff, y, 6 + rimOff, 1, false);
      }
    } else if (deco == D_SNOW) {
      // SNOW PASS: smooth curved snowdrift contours outside shoulders
      const int driftPhase = int(std::floor(worldA * 0.6f));
      if ((driftPhase % 4) == 0 && (y % 3) == 0) {
        if (roadL - 28 > 8) sprites::fillRect(out, roadL - 28, y, 10, 1, false);
        if (roadR + 28 < kWidth - 8) sprites::fillRect(out, roadR + 19, y, 10, 1, false);
      }
    } else if (deco == D_CITY) {
      // DOWNTOWN: crisp outer avenue sidewalk blocks
      const int blkPhase = int(std::floor(worldA * 0.9f));
      if ((blkPhase & 1) == 0) {
        if (roadL - 16 > 4) sprites::fillRect(out, roadL - 16, y, 2, 1, false);
        if (roadR + 15 < kWidth - 4) sprites::fillRect(out, roadR + 15, y, 2, 1, false);
      }
    } else {
      // HIGHWAY: sparse grassy verge ticks
      const int vergePhase = int(std::floor(worldA * 0.7f));
      if ((vergePhase & 3) == 0 && (y % 3 == 0)) {
        if (roadL - 24 > 6) sprites::fillRect(out, 10, y, 6, 1, false);
        if (roadR + 24 < kWidth - 6) sprites::fillRect(out, kWidth - 16, y, 6, 1, false);
      }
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
    const int cx = RoadChaseGame::roadCenterScreenX(float(ai), totalSec, snap.baseWorldA);
    const int hashA = ai + int(std::llround(snap.baseWorldA));
    if (RoadChaseGame::hash2(hashA, -1, seed) % 100u < 42u) {
      const int lx = (deco == D_BRIDGE) ? (cx - kRoadHalfPx - 20) : (cx - kRoadHalfPx - 24);
      if (lx >= 12) sprites::drawRoadsideDeco(out, lx, sy, deco);
    }
    if (deco != D_LAKE && RoadChaseGame::hash2(hashA, 1, seed) % 100u < 42u) {
      const int rx = (deco == D_BRIDGE) ? (cx + kRoadHalfPx + 20) : (cx + kRoadHalfPx + 24);
      if (rx <= kWidth - 12) sprites::drawRoadsideDeco(out, rx, sy, deco);
    }
  }

  // Pass 1: Ground-level hazards (Oil & Smoke)
  for (const auto& e : snap.ents) {
    if (e.t != E_OIL && e.t != E_SMOKE) continue;
    const int cx = worldToScreenCenterX(e.a + 0.6f, e.b + 0.55f, totalSec, snap.baseWorldA);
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
    const int cx = worldToScreenCenterX(e.a + lenA * 0.5f, e.b + halfW, totalSec, snap.baseWorldA);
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
      const int px = worldToScreenCenterX(snap.pl.a + 0.8f, snap.pl.b + 0.4f, totalSec, snap.baseWorldA);
      const int pyTop = worldToScreenY(snap.pl.a + 1.6f, snap.camA);
      sprites::drawPlayerCar(out, px, pyTop);
    }
  }

  // Pass 4: Projectiles & Explosions
  for (const auto& e : snap.ents) {
    if (e.t == E_BULLET || e.t == E_MISSILE) {
      const int cx = worldToScreenCenterX(e.a, e.b, totalSec, snap.baseWorldA);
      const int cy = worldToScreenY(e.a, snap.camA);
      sprites::drawPlayerBullet(out, cx, cy, e.t == E_MISSILE);
    } else if (e.t == E_EBULLET) {
      const int cx = worldToScreenCenterX(e.a, e.b, totalSec, snap.baseWorldA);
      const int cy = worldToScreenY(e.a, snap.camA);
      sprites::drawEnemyBullet(out, cx, cy);
    } else if (e.t == E_EXPL) {
      const int cx = worldToScreenCenterX(e.a, e.b, totalSec, snap.baseWorldA);
      const int cy = worldToScreenY(e.a, snap.camA);
      sprites::drawExplosion(out, cx, cy, e.timer);
    }
  }
}

inline void drawGameplayHud(const RoadChaseSnapshot& snap, DisplayFrame& out) {
  if (snap.state == ST_TITLE || snap.state == ST_HELP) return;

  const bool creative = (snap.mode == MODE_CREATIVE);
  const bool autoMode = (snap.mode == MODE_AUTO);
  const int areaNum = (snap.sceneIdx % RoadChaseGame::kSceneCount) + 1;

  char leftRow[40];
  if (autoMode) {
    std::snprintf(leftRow, sizeof(leftRow), "AUTO %06lu %lu.%luKM",
                  static_cast<unsigned long>(snap.score),
                  static_cast<unsigned long>(snap.distanceMeters / 1000u),
                  static_cast<unsigned long>((snap.distanceMeters % 1000u) / 100u));
  } else {
    std::snprintf(leftRow, sizeof(leftRow), "SCR:%06lu %lu.%luKM",
                  static_cast<unsigned long>(snap.score),
                  static_cast<unsigned long>(snap.distanceMeters / 1000u),
                  static_cast<unsigned long>((snap.distanceMeters % 1000u) / 100u));
  }
  drawHaloText(out, 8, 20, leftRow, 2);

  if (creative) {
    drawHaloText(out, kWidth - 8 - textWidth("CREATIVE FUEL:INF", 2), 20, "CREATIVE FUEL:INF", 2);

    char bestRow[40];
    std::snprintf(bestRow, sizeof(bestRow), "A%d/6 L%lu BEST:%06lu",
                  areaNum, static_cast<unsigned long>(snap.routeLaps),
                  static_cast<unsigned long>(snap.creativeBestScore));
    drawHaloText(out, 8, 34, bestRow, 1);

    char wpnRow[32];
    std::snprintf(wpnRow, sizeof(wpnRow), "%s:INF SEL:NEXT",
                  specialName(snap.pl.sp == SP_NONE ? SP_SMOKE : snap.pl.sp));
    drawHaloText(out, kWidth - 8 - textWidth(wpnRow, 2), 34, wpnRow, 2);
  } else if (autoMode) {
    char rightRow[40];
    std::snprintf(rightRow, sizeof(rightRow), "TOUR %d/6 FUEL:INF", areaNum);
    drawHaloText(out, kWidth - 8 - textWidth(rightRow, 2), 20, rightRow, 2);

    char bestRow[48];
    std::snprintf(bestRow, sizeof(bestRow), "INVINCIBLE L%lu A:%05lu C:%05lu",
                  static_cast<unsigned long>(snap.routeLaps),
                  static_cast<unsigned long>(snap.autoBestScore),
                  static_cast<unsigned long>(snap.creativeBestScore));
    drawHaloText(out, 8, 36, bestRow, 1);

    char wpnRow[32];
    std::snprintf(wpnRow, sizeof(wpnRow), "%s:INF",
                  specialName(snap.pl.sp == SP_NONE ? SP_SMOKE : snap.pl.sp));
    drawHaloText(out, kWidth - 8 - textWidth(wpnRow, 2), 34, wpnRow, 2);
  } else {
    const int fuelPct =
        (snap.fuel <= 0.0f) ? 0 : std::min(100, std::max(1, int(snap.fuel + 0.5f)));
    const bool lowFuel = (snap.fuel <= 25.0f);

    char rightRow[40];
    std::snprintf(rightRow, sizeof(rightRow),
                  lowFuel ? "LV:%d HP:%d !FUEL:%d%%" : "LV:%d HP:%d FUEL:%d%%",
                  snap.lives, int(snap.pl.hull), fuelPct);
    const int rw = textWidth(rightRow, 2);
    drawHaloText(out, kWidth - 8 - rw, 20, rightRow, 2);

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
  }

  if (snap.state == ST_PLAY && snap.banner > 0.0f && snap.bannerText[0] != '\0') {
    drawCenteredHaloText(out, 48, snap.bannerText, 2);
  }
}

inline void drawStateModal(const RoadChaseSnapshot& snap, DisplayFrame& out) {
  if (snap.state == ST_TITLE) {
    drawCardBox(out, 36, 52, 328, 196);
    drawCenteredHaloText(out, 62, "ROADCHASE", 4);
    drawCenteredHaloText(out, 92, "CREATIVE PLAY + AUTO DRIVER", 1);

    char hiBuf[48];
    std::snprintf(hiBuf, sizeof(hiBuf), "CREATIVE:%06lu  AUTO:%06lu",
                  static_cast<unsigned long>(snap.creativeBestScore),
                  static_cast<unsigned long>(snap.autoBestScore));
    drawCenteredHaloText(out, 112, hiBuf, 2);

    drawCenteredHaloText(out, 138, "STICKS: STEER/SPEED  A/CLK: FIRE", 1);
    drawCenteredHaloText(out, 150, "X: USE GADGET  SELECT: CYCLE WPN", 1);
    drawCenteredHaloText(out, 172, "> START / A: CREATIVE PLAY <", 2);
    drawCenteredHaloText(out, 196, "SELECT: INSTRUCTIONS   Y: HUD", 1);
    const int autoIn = std::max(0, int(RoadChaseGame::kIdleToAutoSec - snap.idleSec + 0.99f));
    std::snprintf(hiBuf, sizeof(hiBuf), "INVINCIBLE HUMAN PLAY - AUTO IN %dS", autoIn);
    drawCenteredHaloText(out, 214, hiBuf, 1);
  } else if (snap.state == ST_HELP) {
    drawCardBox(out, 22, 42, 356, 218);
    drawCenteredHaloText(out, 50, "HOW TO PLAY", 3);
    drawHaloText(out, 36, 78, "LEFT/RIGHT STICKS: STEER + SPEED", 1);
    drawHaloText(out, 36, 92, "A OR RIGHT CLICK: FORWARD CANNONS", 1);
    drawHaloText(out, 36, 106, "X: DEPLOY GADGET (UNLIMITED IN CREATIVE)", 1);
    drawHaloText(out, 36, 120, "SELECT (IN PLAY): CYCLE SMOKE/OIL/MISSILE", 1);
    drawHaloText(out, 36, 134, "START: PAUSE / VOL + MUTE + MUSIC CONTROLS", 1);
    drawHaloText(out, 36, 148, "B: BRAKE   Y: TOGGLE HUD", 1);
    drawHaloText(out, 36, 166, "CREATIVE & AUTO TOUR: INVINCIBLE + INF", 1);
    drawHaloText(out, 36, 180, "WHITE CARS: CIVILIANS  BLACK: ENEMIES", 1);
    drawHaloText(out, 36, 194, "6-AREA ENDLESS ROUTE (~2M LOOP)", 1);
    drawCenteredHaloText(out, 218, "START / A: CREATIVE PLAY", 2);
    drawCenteredHaloText(out, 238, "SELECT / B: BACK TO TITLE", 1);
  } else if (snap.state == ST_PAUSE) {
    drawCardBox(out, 48, 66, 304, 174);
    drawCenteredHaloText(out, 78, "PAUSED", 3);
    char audioRow[40];
    if (snap.audio.isEffectivelyMuted()) {
      std::snprintf(audioRow, sizeof(audioRow), "VOL:MUTE   MUS:%s",
                    snap.audio.musicEnabled ? "ON" : "OFF");
    } else {
      std::snprintf(audioRow, sizeof(audioRow), "VOL:%02u/10  MUS:%s",
                    unsigned(snap.audio.volume),
                    snap.audio.musicEnabled ? "ON" : "OFF");
    }
    drawCenteredHaloText(out, 112, audioRow, 2);
    drawCenteredHaloText(out, 136, "STK UP/DN:VOL  B:MUTE  X:MUSIC", 1);
    drawCenteredHaloText(out, 158, "START: RESUME CHASE", 2);
    drawCenteredHaloText(out, 182, "SELECT: RESTART RUN", 2);
    drawCenteredHaloText(out, 210, "Y: HUD   IDLE 30S: AUTO", 1);
  } else if (snap.state == ST_OVER) {
    drawCardBox(out, 52, 64, 296, 174);
    drawCenteredHaloText(out, 76, snap.mode == MODE_AUTO ? "AUTO RUN OVER" : "GAME OVER", 3);
    char line[48];
    std::snprintf(line, sizeof(line), "SCORE: %06lu  DST: %luM",
                  static_cast<unsigned long>(snap.score),
                  static_cast<unsigned long>(snap.distanceMeters));
    drawCenteredHaloText(out, 110, line, 2);
    if (snap.mode == MODE_AUTO) {
      std::snprintf(line, sizeof(line), "AUTO BEST: %06lu  HUMAN: %06lu",
                    static_cast<unsigned long>(snap.autoBestScore),
                    static_cast<unsigned long>(snap.creativeBestScore));
      drawCenteredHaloText(out, 132, line, 1);
      drawCenteredHaloText(out, 162, "AUTO RESTARTING...", 2);
      drawCenteredHaloText(out, 192, "ANY STICK / BUTTON: CREATIVE PLAY", 1);
    } else {
      std::snprintf(line, sizeof(line), "BEST:  %06lu",
                    static_cast<unsigned long>(std::max(snap.score, snap.hiScore)));
      drawCenteredHaloText(out, 132, line, 2);
      if (snap.newHi) {
        drawCenteredHaloText(out, 154, "NEW HIGH SCORE!", 2);
      }
      drawCenteredHaloText(out, 182, "START / A: PLAY AGAIN", 2);
      drawCenteredHaloText(out, 206, "SELECT: TITLE   Y: HUD", 1);
    }
  }
}

// APP-STATUS-BAR.md v1.1 overlay drawn AFTER the full-canvas road scene using a 1-px white halo.
inline void drawAppStatusOverlay(const RoadChaseSnapshot& snap, DisplayFrame& out) {
  char row1Left[48];
  std::snprintf(row1Left, sizeof(row1Left), "%s V%s %s", appName, version, created);
  drawHaloText(out, 8, 6, row1Left, 2);

  if (snap.batteryOverride[0] != '\0') {
    drawBatteryUnknownBadge(out, kWidth - 8, 6, snap.batteryOverride, 2, false);
  } else {
    const int batW = opentoy_tiny_ui::textWidth3x5(batteryText, 2);
    drawHaloText(out, kWidth - 8 - batW, 6, batteryText, 2);
  }

  char bottomLeft[48];
  std::snprintf(bottomLeft, sizeof(bottomLeft), "PAD:%s STK:%s %s T%d Y:HUD",
                snap.padOnline ? "ON" : "OFF",
                snap.stickOnline ? "ON" : "OFF",
                playModeName(snap.mode),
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
