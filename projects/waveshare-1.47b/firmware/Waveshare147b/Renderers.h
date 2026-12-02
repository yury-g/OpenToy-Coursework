// SPDX-License-Identifier: MIT
#pragma once
#include "Companion.h"
#include "DoodlePixels.h"
#include "Metadata.h"
#include "Personality.h"
#include "TinyFont3x5.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace ws147b {

inline constexpr uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
  return uint16_t(((uint16_t(r) >> 3) << 11) | ((uint16_t(g) >> 2) << 5) | (uint16_t(b) >> 3));
}

namespace colors {
inline constexpr uint16_t kBlack = 0x0000;
inline constexpr uint16_t kInk = 0xe7ff;
inline constexpr uint16_t kMuted = 0xad55;
inline constexpr uint16_t kCyan = 0x07ff;
inline constexpr uint16_t kWarn = 0xfbe4;
inline constexpr uint16_t kMenuBg = 0x0841;
inline constexpr uint16_t kMenuRowBg = 0x10a2;
inline constexpr uint16_t kMenuFocusBg = 0x07ff;
inline constexpr uint16_t kMenuEdge = 0x4a69;
inline constexpr uint16_t kOrangeBg = 0x1840;
inline constexpr uint16_t kOrangeInk = rgb565(255, 164, 0);   // OrangeShade standard (step 4)
inline constexpr uint16_t kNessoInk = rgb565(255, 194, 40);   // Distinct warm amber-gold for Nesso
inline constexpr uint16_t kDoodleInk = 0xe7ff;
}  // namespace colors

inline void drawCapsuleSegment(uint16_t* fb,
                               int w,
                               int h,
                               float ax,
                               float ay,
                               float bx,
                               float by,
                               float radius,
                               uint16_t color) {
  const float pad = radius + 0.75f;
  const int x0 = std::max(0, int(std::floor(std::min(ax, bx) - pad)));
  const int x1 = std::min(w - 1, int(std::ceil(std::max(ax, bx) + pad)));
  const int y0 = std::max(0, int(std::floor(std::min(ay, by) - pad)));
  const int y1 = std::min(h - 1, int(std::ceil(std::max(ay, by) + pad)));
  const float dx = bx - ax;
  const float dy = by - ay;
  const float len2 = dx * dx + dy * dy;
  const float r2 = radius * radius;

  for (int py = y0; py <= y1; ++py) {
    for (int px = x0; px <= x1; ++px) {
      const float cx = float(px) + 0.5f;
      const float cy = float(py) + 0.5f;
      const float t = (len2 > 1e-6f)
          ? std::max(0.0f, std::min(1.0f, ((cx - ax) * dx + (cy - ay) * dy) / len2))
          : 0.0f;
      const float ex = cx - (ax + t * dx);
      const float ey = cy - (ay + t * dy);
      if (ex * ex + ey * ey <= r2) {
        fb[py * w + px] = color;
      }
    }
  }
}

inline void drawDoodleQuadratic(uint16_t* fb,
                                int w,
                                int h,
                                DoodlePoint a,
                                DoodlePoint ctrl,
                                DoodlePoint b,
                                float radius,
                                uint16_t color) {
  DoodlePoint old = a;
  for (unsigned i = 1; i <= 24; ++i) {
    const float t = float(i) / 24.0f;
    const float u = 1.0f - t;
    const DoodlePoint p{u * u * a.x + 2.0f * u * t * ctrl.x + t * t * b.x,
                        u * u * a.y + 2.0f * u * t * ctrl.y + t * t * b.y};
    drawCapsuleSegment(fb, w, h, old.x, old.y, p.x, p.y, radius, color);
    old = p;
  }
}

// Native 320x172 vector doodle renderer driven directly by canonical DoodleAnimator
// output (DoodleFrame), avoiding 128x64 bitmap upscaling.
inline void drawDoodleNative320x172(uint16_t* fb,
                                    const DoodleFrame& frame,
                                    Expression expression,
                                    float ew,
                                    float bw,
                                    float mw,
                                    float shiftX,
                                    float shiftY,
                                    uint16_t bgColor,
                                    uint16_t inkColor) {
  if (!fb) return;
  std::fill(fb, fb + kPixelCount, bgColor);

  constexpr float kScale = 2.45f;
  constexpr float kStrokeR = 2.35f;
  const float originX = float(kWidth) * 0.5f + shiftX * kScale;
  const float originY = float(kHeight) * 0.5f + 2.0f + shiftY * kScale;
  auto pt = [&](float lx, float ly) -> DoodlePoint {
    return {originX + (lx - 64.0f) * kScale, originY + (ly - 32.0f) * kScale};
  };

  const float* v = frame.v;
  for (unsigned eye = 0; eye < 2; ++eye) {
    const float x = eye ? 91.0f : 37.0f;
    const float side = eye ? 1.0f : -1.0f;
    const float bend = v[DEYE] + (eye ? -1.0f : 1.0f) * v[DASYM] * 0.22f;
    const float y = v[DEYEY] + ew * side * 0.6f;
    const float blink = doodleClamp(v[eye ? DRIGHT : DLEFT], 0.0f, 1.0f);
    drawDoodleQuadratic(fb, kWidth, kHeight,
                        pt(x - v[DEYEWIDTH], y),
                        pt(x + ew * 0.65f, y - (1.0f - blink) * bend * 20.0f),
                        pt(x + v[DEYEWIDTH], y + v[DASYM] * side),
                        kStrokeR, inkColor);

    const float b = v[DBROW] + v[DASYM] * side * 0.55f;
    const float outer = 13.0f - std::fabs(b) * 1.5f + bw * side;
    const float inner = 13.0f + b * 5.0f + bw * 0.6f;
    drawDoodleQuadratic(fb, kWidth, kHeight,
                        pt(x - 9.0f, eye ? inner : outer),
                        pt(x + bw * 0.5f, 11.0f - std::fabs(b) * 2.0f + bw),
                        pt(x + 9.0f, eye ? outer : inner),
                        kStrokeR * 0.9f, inkColor);
  }

  const float center = 64.0f + v[DSKEW] * 4.0f;
  const float w = v[DWIDTH];
  const float left = center - w;
  const float right = center + w;
  const float open = doodleClamp(v[DJAW], 0.0f, 1.0f);
  auto mouthPoint = [&](float t, float sign) -> DoodlePoint {
    const float u = 1.0f - t;
    const float cy = doodleClamp(46.0f + v[DMOUTH] * 13.0f + sign * open * (sign > 0 ? 15.0f : 9.0f),
                                 27.0f, 65.0f);
    const float mx = u * u * u * left + 3.0f * u * u * t * (left + w * 0.6f) +
                     3.0f * u * t * t * (right - w * 0.6f) + t * t * t * right;
    const float my = u * u * u * (46.0f - v[DSKEW] * 2.0f) + 3.0f * u * u * t * (cy + mw) +
                     3.0f * u * t * t * (cy - mw * 0.5f) + t * t * t * (46.0f + v[DSKEW] * 2.0f) +
                     std::sin(t * 3.14159265358979323846f * 4.0f) * v[DWAVE] * 1.45f;
    return pt(mx, my);
  };

  const unsigned edges = (open < 0.045f) ? 1u : 2u;
  for (unsigned edge = 0; edge < edges; ++edge) {
    const float sign = (open < 0.045f) ? 0.0f : (edge ? 1.0f : -1.0f);
    DoodlePoint old = mouthPoint(0.0f, sign);
    for (unsigned i = 1; i <= 28; ++i) {
      const DoodlePoint p = mouthPoint(float(i) / 28.0f, sign);
      drawCapsuleSegment(fb, kWidth, kHeight, old.x, old.y, p.x, p.y, kStrokeR, inkColor);
      old = p;
    }
  }

  auto seg = [&](float x0, float y0, float x1, float y1) {
    const DoodlePoint a = pt(x0, y0);
    const DoodlePoint b = pt(x1, y1);
    drawCapsuleSegment(fb, kWidth, kHeight, a.x, a.y, b.x, b.y, kStrokeR * 0.85f, inkColor);
  };
  if (expression == HAPPY || expression == SURPRISED) {
    seg(16, 26, 13, 23);
    seg(15, 32, 12, 31);
    seg(112, 26, 115, 23);
    seg(113, 32, 116, 31);
  } else if (expression == ANGRY || expression == SORRY) {
    seg(17, 36, 14, 39);
    seg(20, 38, 18, 41);
    seg(111, 36, 114, 39);
    seg(108, 38, 110, 41);
  } else if (expression == NERVOUS) {
    seg(111, 26, 110, 30);
    seg(116, 29, 115, 33);
  }
}

// Native 320x172 full-color Animatronic Eyes 1 renderer fitting both canonical
// 28x32 Companion eyes side by side with personality ink colors.
inline void drawEyes1Native320x172(uint16_t* fb,
                                   const feather_face::CompanionPose& pose,
                                   uint32_t nowMs) {
  if (!fb) return;
  std::fill(fb, fb + kPixelCount, colors::kBlack);
  const auto& pers = feather_face::personality(pose.personality);
  constexpr float kScale = 3.5f;
  constexpr float kInvScale = 1.0f / kScale;
  constexpr float kEyeCx[2] = {86.0f, 234.0f};
  constexpr float kCy = 88.0f;

  for (unsigned eye = 0; eye < 2; ++eye) {
    const auto& face = pose.eye[eye];
    const int mood = pose.mood[eye];
    const auto shake = nesso_eyes::jitter(nowMs, mood, eye);
    const int shift = eyeWhiteY(face) - 16;
    const int offsetY = pers.eyeOffset[eye];
    const float centerX = 14.0f - float(shake.x);
    const float centerY = 16.0f - float(shift + shake.y + offsetY);

    const int x0 = std::max(0, int(std::floor(kEyeCx[eye] - 15.0f * kScale)));
    const int x1 = std::min(kWidth - 1, int(std::ceil(kEyeCx[eye] + 15.0f * kScale)));
    const int y0 = std::max(0, int(std::floor(kCy + (0.0f - centerY - 1.0f) * kScale)));
    const int y1 = std::min(kHeight - 1, int(std::ceil(kCy + (32.0f - centerY + 1.0f) * kScale)));

    for (int py = y0; py <= y1; ++py) {
      const int ly = int(std::floor(centerY + (float(py) + 0.5f - kCy) * kInvScale));
      if (ly < 0 || ly >= 32) continue;
      for (int px = x0; px <= x1; ++px) {
        const int lx = int(std::floor(centerX + (float(px) + 0.5f - kEyeCx[eye]) * kInvScale));
        if (lx < 0 || lx >= 28) continue;
        if (feather_face::companionPixel(face, mood, pose.originalShape, eye, lx, ly,
                                         pose.personality)) {
          fb[py * kWidth + px] = pers.ink;
        }
      }
    }
  }
}

}  // namespace ws147b
