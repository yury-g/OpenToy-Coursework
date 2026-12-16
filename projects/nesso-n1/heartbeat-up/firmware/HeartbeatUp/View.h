// SPDX-License-Identifier: MIT
#pragma once

#include <M5Unified.h>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>

#include "Beat.h"

namespace heartbeat_view {

constexpr int kWidth = 240;
constexpr int kHeight = 135;
constexpr const char *kAppTitle = "Heartbeat Up v1.2.0";
constexpr const char *kAppCreated = "2026-12-15";

inline int clampInt(int v, int lo, int hi) {
  return (v < lo) ? lo : ((v > hi) ? hi : v);
}

inline uint16_t lerpColor565(M5Canvas &canvas,
                             int r0, int g0, int b0,
                             int r1, int g1, int b1,
                             float t) {
  if (t < 0.0f) t = 0.0f;
  if (t > 1.0f) t = 1.0f;
  const int r = clampInt(static_cast<int>(r0 + (r1 - r0) * t + 0.5f), 0, 255);
  const int g = clampInt(static_cast<int>(g0 + (g1 - g0) * t + 0.5f), 0, 255);
  const int b = clampInt(static_cast<int>(b0 + (b1 - b0) * t + 0.5f), 0, 255);
  return canvas.color565(static_cast<uint8_t>(r),
                         static_cast<uint8_t>(g),
                         static_cast<uint8_t>(b));
}

inline int textWidthPx(const char *text, int scale) {
  return static_cast<int>(std::strlen(text)) * 6 * scale;
}

inline void drawHaloText(M5Canvas &canvas,
                         const char *text,
                         int x,
                         int y,
                         int scale,
                         uint16_t fg,
                         uint16_t halo) {
  canvas.setTextSize(scale);
  canvas.setTextColor(halo);
  canvas.setCursor(x - 1, y);
  canvas.print(text);
  canvas.setCursor(x + 1, y);
  canvas.print(text);
  canvas.setCursor(x, y - 1);
  canvas.print(text);
  canvas.setCursor(x, y + 1);
  canvas.print(text);
  canvas.setTextColor(fg);
  canvas.setCursor(x, y);
  canvas.print(text);
}

inline void drawHaloCentered(M5Canvas &canvas,
                             const char *text,
                             int cx,
                             int y,
                             int scale,
                             uint16_t fg,
                             uint16_t halo) {
  const int x = cx - textWidthPx(text, scale) / 2;
  drawHaloText(canvas, text, x, y, scale, fg, halo);
}

inline void drawHeartShape(M5Canvas &canvas, int cx, int cy, int r, uint16_t color) {
  if (r < 4) r = 4;
  const int dx = static_cast<int>(std::lround(r * 0.62));
  const int lobeY = cy - static_cast<int>(std::lround(r * 0.28));
  const int tx = static_cast<int>(std::lround(r * 1.30));
  const int ty = static_cast<int>(std::lround(r * 0.70));
  const int tipY = static_cast<int>(std::lround(r * 1.92));

  canvas.fillCircle(cx - dx, lobeY, r, color);
  canvas.fillCircle(cx + dx, lobeY, r, color);
  canvas.fillTriangle(cx - tx, lobeY + ty, cx + tx, lobeY + ty, cx, lobeY + tipY, color);
  canvas.fillTriangle(cx - dx, lobeY, cx + dx, lobeY, cx, lobeY + ty, color);
}

inline float powerEnergy(int p) {
  if (p <= 0) return 0.0f;
  // Map useful Modulino Vibro range [20..50] to lively visual energy [0.28..1.0].
  const float norm = static_cast<float>(clampInt(p, Beat::kMinPower, Beat::kMaxPower) - Beat::kMinPower) /
                     static_cast<float>(Beat::kMaxPower - Beat::kMinPower);
  return 0.28f + 0.72f * norm;
}

inline void drawPulseBaseline(M5Canvas &canvas, const Beat &beat, float energyA, float energyB) {
  const int baseY = 56;
  const uint16_t lineDim = canvas.color565(72, 24, 34);
  const uint16_t lineHot = canvas.color565(235, 68, 86);
  const float maxEnergy = (energyA > energyB) ? energyA : energyB;
  const bool live = !beat.paused && beat.intensity > 0;

  if (!live) {
    canvas.drawFastHLine(8, baseY, kWidth - 16, canvas.color565(58, 36, 44));
    return;
  }

  const float intenScale = static_cast<float>(clampInt(beat.intensity, 0, 100)) / 100.0f;
  const float amp = (8.0f + 12.0f * intenScale) * (0.55f + 0.45f * maxEnergy);
  const double ph = beat.phase();
  const int scanX = 12 + static_cast<int>(ph * (kWidth - 24));

  int prevX = 8;
  int prevY = baseY;
  for (int x = 10; x <= kWidth - 8; x += 2) {
    const double u = static_cast<double>(x - 12) / static_cast<double>(kWidth - 24);
    double yOff = 0.0;
    // Two physiological peaks aligned with Heart A (~0.30) and Heart B (~0.68).
    const double dA = (u - 0.28) * 14.0;
    const double dB = (u - 0.66) * 16.0;
    yOff -= amp * std::exp(-dA * dA) * (0.45 + 0.55 * energyA);
    yOff += amp * 0.35 * std::exp(-(dA - 1.1) * (dA - 1.1)) * (0.45 + 0.55 * energyA);
    yOff -= amp * 0.75 * std::exp(-dB * dB) * (0.45 + 0.55 * energyB);
    yOff += amp * 0.26 * std::exp(-(dB - 1.0) * (dB - 1.0)) * (0.45 + 0.55 * energyB);

    const int curY = clampInt(baseY + static_cast<int>(std::lround(yOff)), 26, 78);
    const int distScan = (x <= scanX) ? (scanX - x) : (scanX + (kWidth - 24) - x);
    const float trail = (distScan < 52) ? (1.0f - static_cast<float>(distScan) / 52.0f) : 0.0f;
    const uint16_t segCol = (trail > 0.05f)
                                ? lerpColor565(canvas, 72, 24, 34, 245, 76, 94, trail)
                                : lineDim;
    canvas.drawLine(prevX, prevY, x, curY, segCol);
    prevX = x;
    prevY = curY;
  }

  // Bright travelling pulse dot on the trace.
  canvas.fillCircle(clampInt(scanX, 10, kWidth - 10), baseY, 2, lineHot);
}

inline void drawMotorHeart(M5Canvas &canvas,
                           int cx,
                           int cy,
                           int baseRadius,
                           int maxBoost,
                           int powerVal,
                           bool isLub,
                           bool connected,
                           bool paused,
                           double ringProgress) {
  const float e = (!paused) ? powerEnergy(powerVal) : 0.0f;

  // Expanding concentric pulse wave rings while active or trailing.
  if (!paused && e > 0.0f) {
    const int rInner = baseRadius + maxBoost + 3 + static_cast<int>(ringProgress * 8.0);
    const int rOuter = rInner + 5;
    const uint16_t ring1 = lerpColor565(canvas, 96, 18, 30, 245, 84, 92, e * 0.85f);
    const uint16_t ring2 = lerpColor565(canvas, 48, 12, 20, 175, 42, 56, e * 0.55f);
    canvas.drawCircle(cx, cy + 1, rInner, ring1);
    canvas.drawCircle(cx, cy + 1, rOuter, ring2);
  }

  const int r = baseRadius + static_cast<int>(std::lround(e * maxBoost));

  uint16_t auraCol = 0;
  uint16_t bodyCol = 0;
  uint16_t hiCol = 0;
  if (!connected && paused) {
    auraCol = canvas.color565(36, 26, 30);
    bodyCol = canvas.color565(70, 50, 56);
    hiCol = canvas.color565(104, 82, 88);
  } else if (paused) {
    auraCol = canvas.color565(52, 24, 32);
    bodyCol = canvas.color565(116, 48, 60);
    hiCol = canvas.color565(164, 92, 102);
  } else if (isLub) {
    auraCol = lerpColor565(canvas, 68, 12, 22, 150, 20, 38, e);
    bodyCol = lerpColor565(canvas, 172, 24, 42, 255, 52, 68, e);
    hiCol = lerpColor565(canvas, 224, 96, 108, 255, 188, 176, e);
  } else {
    auraCol = lerpColor565(canvas, 64, 18, 24, 146, 34, 42, e);
    bodyCol = lerpColor565(canvas, 156, 36, 48, 248, 82, 74, e);
    hiCol = lerpColor565(canvas, 214, 108, 112, 255, 198, 178, e);
  }

  drawHeartShape(canvas, cx, cy, r + 2, auraCol);
  drawHeartShape(canvas, cx, cy, r, bodyCol);

  // Specular highlight on upper-left lobe.
  const int hiR = (r >= 13) ? 3 : 2;
  const int hiX = cx - static_cast<int>(std::lround(r * 0.72));
  const int hiY = cy - static_cast<int>(std::lround(r * 0.48));
  canvas.fillCircle(hiX, hiY, hiR, hiCol);

  // Compact motor power micro-bar directly under the heart (y = 77..79).
  const int barW = 34;
  const int barX = cx - barW / 2;
  const int barY = 77;
  canvas.fillRect(barX, barY, barW, 3, canvas.color565(42, 18, 24));
  if (!paused && powerVal > 0) {
    const int fillW = clampInt(static_cast<int>(std::lround(e * barW)), 2, barW);
    canvas.fillRect(barX, barY, fillW, 3, isLub ? canvas.color565(255, 76, 86) : canvas.color565(250, 116, 92));
  }

  // Crisp A/B tag next to the micro-bar.
  const uint16_t halo = canvas.color565(12, 4, 8);
  const uint16_t tagCol = connected ? canvas.color565(212, 170, 176) : canvas.color565(140, 112, 118);
  drawHaloText(canvas, isLub ? "LUB" : "DUB", barX - 22, barY - 2, 1, tagCol, halo);
}

inline void drawKnobColumn(M5Canvas &canvas,
                           int cx,
                           const char *valueStr,
                           const char *labelStr,
                           float frac,
                           float capFrac,
                           bool connected,
                           uint16_t accent) {
  const uint16_t halo = canvas.color565(10, 4, 8);
  const uint16_t valCol = canvas.color565(255, 242, 238);
  const uint16_t lblCol = connected ? canvas.color565(204, 152, 160) : canvas.color565(235, 185, 185);

  drawHaloCentered(canvas, valueStr, cx, 101, 2, valCol, halo);
  drawHaloCentered(canvas, labelStr, cx, 119, 1, lblCol, halo);

  // Slim 3-px progress bar aligned to physical knob position.
  const int barW = 60;
  const int barX = cx - barW / 2;
  const int barY = 129;
  canvas.fillRect(barX, barY, barW, 3, canvas.color565(44, 20, 28));
  if (frac < 0.0f) frac = 0.0f;
  if (frac > 1.0f) frac = 1.0f;
  const int fillW = static_cast<int>(std::lround(frac * barW));
  if (fillW > 0) {
    const uint16_t barCol = connected ? accent : canvas.color565(184, 83, 95);
    canvas.fillRect(barX, barY, fillW, 3, barCol);
  }
  // If fade is clamped by high BPM, show a subtle bright cap marker on the bar.
  if (capFrac >= 0.0f && capFrac < frac - 0.02f) {
    const int capX = barX + clampInt(static_cast<int>(std::lround(capFrac * barW)), 1, barW - 2);
    canvas.fillRect(capX, barY - 1, 2, 5, canvas.color565(255, 208, 96));
  }
}

inline void drawBatteryIcon(M5Canvas &canvas, int x, int y, int battery, uint16_t halo) {
  // 14x8 battery body + 2x4 positive terminal nub, with 1-px halo for legibility.
  const bool known = (battery >= 0);
  const int pct = known ? clampInt(battery, 0, 100) : 0;
  const uint16_t border = known ? canvas.color565(238, 232, 232) : canvas.color565(150, 134, 138);
  const uint16_t fill = (pct <= 20) ? canvas.color565(255, 86, 72) : canvas.color565(126, 232, 136);

  canvas.fillRect(x - 1, y - 1, 16, 10, halo);
  canvas.fillRect(x + 14, y + 1, 3, 6, halo);
  canvas.drawRect(x, y, 14, 8, border);
  canvas.fillRect(x + 14, y + 2, 2, 4, border);

  if (known && pct > 0) {
    const int fillW = clampInt((pct * 10 + 50) / 100, 1, 10);
    canvas.fillRect(x + 2, y + 2, fillW, 4, fill);
  }
}

inline void drawStatusOverlay(M5Canvas &canvas, int battery) {
  const uint16_t halo = canvas.color565(8, 2, 6);
  const uint16_t row1Col = canvas.color565(250, 240, 238);
  const uint16_t row2Col = canvas.color565(202, 174, 180);

  // Row 1 (y = 3): app name + version on left, battery text + icon on right.
  drawHaloText(canvas, kAppTitle, 5, 3, 1, row1Col, halo);

  char batBuf[10];
  if (battery >= 0) {
    std::snprintf(batBuf, sizeof(batBuf), "~%d%%", clampInt(battery, 0, 100));
  } else {
    std::snprintf(batBuf, sizeof(batBuf), "--");
  }
  const int iconX = kWidth - 20;  // 220..235
  const int batTextX = iconX - 4 - textWidthPx(batBuf, 1);
  const uint16_t batTextCol = (battery >= 0 && battery <= 20)
                                  ? canvas.color565(255, 118, 96)
                                  : row1Col;
  drawHaloText(canvas, batBuf, batTextX, 3, 1, batTextCol, halo);
  drawBatteryIcon(canvas, iconX, 3, battery, halo);

  // Row 2 (y = 13): fixed version creation date on left.
  drawHaloText(canvas, kAppCreated, 5, 13, 1, row2Col, halo);
}

}  // namespace heartbeat_view

inline void drawHeartbeat(M5Canvas &canvas,
                          const Beat &beat,
                          int battery,
                          bool knob,
                          bool motor,
                          bool touchClear,
                          bool showHeader, int selected, bool paired=false) {
  using namespace heartbeat_view;

  canvas.setTextFont(1);
  canvas.setTextWrap(false);

  const int p0 = beat.power(0);
  const int p1 = beat.power(1);
  const float e0 = beat.paused ? 0.0f : powerEnergy(p0);
  const float e1 = beat.paused ? 0.0f : powerEnergy(p1);
  const float peakE = (e0 > e1) ? e0 : e1;

  // 1. Full-bleed dark velvet background that warms gently on each beat.
  const uint16_t bg = lerpColor565(canvas, 14, 6, 10, 34, 10, 16, peakE * 0.85f);
  canvas.fillScreen(bg);

  // 2. Subtle animated pulse wave trace across the center.
  drawPulseBaseline(canvas, beat, e0, e1);

  // 3. Two throbbing hearts driven directly by motor A ("lub") and motor B ("dub").
  const double ph = beat.phase();
  const double ringA = (ph < 0.35) ? (ph / 0.35) : 0.0;
  const double dubStartFrac = static_cast<double>(beat.dubDelayMs()) /
                              static_cast<double>(beat.periodMs());
  const double ringB = (ph >= dubStartFrac && ph < dubStartFrac + 0.35)
                           ? ((ph - dubStartFrac) / 0.35)
                           : 0.0;

  drawMotorHeart(canvas, 76, 53, 10, 5, p0, true, motor, beat.paused, ringA);
  drawMotorHeart(canvas, 164, 53, 9, 4, p1, false, motor, beat.paused, ringB);

  // 4. Pause or silent state indicator (always visible regardless of showHeader).
  const uint16_t halo = canvas.color565(10, 4, 8);
  if (beat.paused) {
    const int px = 88;
    const int py = 45;
    const int pw = 64;
    const int phBox = 18;
    canvas.fillRoundRect(px, py, pw, phBox, 5, canvas.color565(28, 12, 18));
    canvas.drawRoundRect(px, py, pw, phBox, 5, canvas.color565(245, 166, 92));
    // Pause bars "||" + "PAUSED"
    canvas.fillRect(px + 8, py + 5, 2, 8, canvas.color565(255, 212, 130));
    canvas.fillRect(px + 12, py + 5, 2, 8, canvas.color565(255, 212, 130));
    drawHaloText(canvas, "PAUSED", px + 20, py + 5, 1, canvas.color565(255, 236, 200), halo);
  } else if (beat.intensity <= 0) {
    drawHaloCentered(canvas, "SILENT", 120, 50, 1, canvas.color565(216, 154, 162), halo);
  }

  // Show connection status separately from the animated rhythm.
  char line[40];
  std::snprintf(line, sizeof line, "%.2f beats/s", beat.bpm / 60.0);
  drawHaloText(canvas, line, 5, 86, 1, canvas.color565(255, 215, 194), halo);
  if(!touchClear) std::snprintf(line,sizeof line,"Check 0x38 / touch");
  else if(paired) std::snprintf(line,sizeof line,beat.paused?"Tap hearts to play":"Press A or B to pause");
  else if(!knob && !motor) std::snprintf(line,sizeof line,"No knob or motor");
  else if(!motor) std::snprintf(line,sizeof line,"Knob OK / no motor");
  else if(!knob) std::snprintf(line,sizeof line,"No knob / swipe");
  else if(beat.effectiveFade()<beat.fade) std::snprintf(line,sizeof line,"Fade capped at %dms",beat.effectiveFade());
  else std::snprintf(line,sizeof line,"Push knob to select");
  drawHaloText(canvas,line,235-textWidthPx(line,1),86,1,canvas.color565(250,198,119),halo);

  // 6. Live readouts aligned to the three physical knobs (Left, Center, Right).
  const uint16_t divCol = canvas.color565(56, 24, 34);
  canvas.drawLine(80, 104, 80, 128, divCol);
  canvas.drawLine(160, 104, 160, 128, divCol);

  const int dispBpm = clampInt(beat.bpm, Beat::kMinBpm, Beat::kMaxBpm);
  const int dispInt = clampInt(beat.intensity, Beat::kMinIntensity, Beat::kMaxIntensity);
  const int dispFade = clampInt(beat.fade, Beat::kMinFadeMs, Beat::kMaxFadeMs);
  const int effFade = beat.effectiveFade();

  char buf0[12];
  char buf1[12];
  char buf2[12];
  std::snprintf(buf0, sizeof(buf0), "%d", dispBpm);
  std::snprintf(buf1, sizeof(buf1), "%d%%", dispInt);
  std::snprintf(buf2, sizeof(buf2), "%d", dispFade);

  const float bpmFrac = static_cast<float>(dispBpm - Beat::kMinBpm) /
                        static_cast<float>(Beat::kMaxBpm - Beat::kMinBpm);
  const float intFrac = static_cast<float>(dispInt) / 100.0f;
  const float fadeFrac = static_cast<float>(dispFade - Beat::kMinFadeMs) /
                         static_cast<float>(Beat::kMaxFadeMs - Beat::kMinFadeMs);
  const float effFrac = static_cast<float>(clampInt(effFade, Beat::kMinFadeMs, Beat::kMaxFadeMs) - Beat::kMinFadeMs) /
                        static_cast<float>(Beat::kMaxFadeMs - Beat::kMinFadeMs);

  drawKnobColumn(canvas, 40, buf0, "BPM", bpmFrac, -1.0f, selected == 0,
                 canvas.color565(245, 76, 86));
  drawKnobColumn(canvas, 120, buf1, "INTENSITY", intFrac, -1.0f, selected == 1,
                 canvas.color565(250, 124, 88));
  drawKnobColumn(canvas, 200, buf2, "FADE ms", fadeFrac, effFrac, selected == 2,
                 canvas.color565(242, 168, 92));

  canvas.drawRoundRect(2+80*selected,97,76,38,5,canvas.color565(255,197,77));

  // 7. Overlaid status header drawn strictly last (v1.1 standard: no opaque bar, fixed layout).
  if (showHeader) {
    drawStatusOverlay(canvas, battery);
  }
}
