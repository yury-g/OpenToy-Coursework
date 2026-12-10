#pragma once
/**
 * Portable v1.0.0 responsive smooth-gaze giant-eye interaction controller, prompt saccadic manual
 * easing + calm autoplay cubic easing, dirty-rectangle iris compositor, circular 360x360 touch
 * mapper, CST816 packet decoder, and optional J6 Modulino Knob tracker for Waveshare
 * ESP32-S3-Touch-LCD-1.85C-BOX-EN Rev 2.
 *
 * Shares the exact verified Nesso v2.3.0 portable input & motion contract:
 * - Canonical 10-step clockwise timeline across 9 registered anchors [4,1,2,5,8,7,6,3,0,1].
 * - Manual touch/knob retarget uses 120 ms saccadic easeOutCubic with immediate first changed draw.
 * - Calm idle autoplay uses 480 ms easeInOutCubic + 1720 ms hold (2200 ms/step), 0 draws while settled.
 * - Duplicate held touch samples in the same gaze zone NEVER restart an active transition.
 * - Deliberate stationary long-press (>= 1200 ms within 24 px) or qualified J6 knob press toggles
 *   the on-demand provenance card without stealing ordinary taps or drags.
 * - Optional J6 Modulino Knob (0x3A, alt 0x3B) takes over immediately from the live visible pupil
 *   even during an active touch or mid-glide, suppresses continued samples from that same touch
 *   until a real release (without re-arming the 4 s manual hold), and never blocks touch/autoplay
 *   when absent or faulted.
 */

#include <cmath>
#include <cstddef>
#include <cstdint>

namespace round_delsarte {

static constexpr int SCREEN_W = 360;
static constexpr int SCREEN_H = 360;
static constexpr int CENTER_X = 180;
static constexpr int CENTER_Y = 180;
static constexpr int CENTER_ZONE_RADIUS_PX = 58; // Inner ~32% circular disk maps cleanly to CENTER(4)
static constexpr int LONG_PRESS_MOVE_LIMIT_PX = 24;
static constexpr uint32_t LONG_PRESS_PROVENANCE_MS = 1200U;

static constexpr uint8_t GAZE_COLS = 3;
static constexpr uint8_t GAZE_ROWS = 3;
static constexpr uint8_t GAZE_COUNT = 9;
static constexpr uint8_t CENTER_GAZE_INDEX = 4;
static constexpr uint8_t TIMELINE_LENGTH = 10;
static constexpr uint8_t CLOCKWISE_TIMELINE[TIMELINE_LENGTH] = {4, 1, 2, 5, 8, 7, 6, 3, 0, 1};

// Portable smooth-motion timing (aligned with Nesso v2.3.0)
static constexpr uint32_t AUTO_TRANSITION_MS = 480U;
static constexpr uint32_t AUTO_HOLD_MS = 1720U;
static constexpr uint32_t AUTOPLAY_STEP_MS = AUTO_TRANSITION_MS + AUTO_HOLD_MS;
static constexpr uint32_t MANUAL_TRANSITION_MS = 120U;
static constexpr uint32_t MANUAL_HOLD_MS = 4000U;
static constexpr uint32_t RENDER_INTERVAL_AUTO_MS = 33U;
static constexpr uint32_t RENDER_INTERVAL_MANUAL_MS = 16U;
static constexpr float MIN_MOVE_REDRAW_PX = 0.25f;

static constexpr uint32_t KNOB_ERROR_LIMIT = 10U;
static constexpr uint32_t KNOB_REPROBE_MS = 2000U;

static constexpr uint8_t MODULINO_KNOB_ADDR_PRIMARY = 0x3A;
static constexpr uint8_t MODULINO_KNOB_ADDR_ALT = 0x3B;

enum class DisplayMode : uint8_t {
    NineGaze = 0,
    Provenance
};

enum class RenderRequest : uint8_t {
    None = 0,
    DirtySclera,
    FullFrame
};

enum class MotionCurve : uint8_t {
    CalmAuto = 0,
    Saccade
};

struct GazeCell {
    uint8_t row;
    uint8_t col;
    uint8_t index;
};

struct PointF {
    float x;
    float y;
};

struct TouchSample {
    bool down = false;
    int x = -1;
    int y = -1;
};

inline bool touchPacketValid(const uint8_t *data, bool ok) {
    if (!ok || data == nullptr || data[1] > 1U) return false;
    if (data[1] == 0U) return true;
    const int x = ((data[2] & 0x0F) << 8) | data[3];
    const int y = ((data[4] & 0x0F) << 8) | data[5];
    return x < SCREEN_W && y < SCREEN_H && (data[2] >> 6) != 3U;
}

inline TouchSample decodeTouchPacket(const uint8_t *data, bool ok) {
    if (!touchPacketValid(data, ok)) return {};
    const int x = ((data[2] & 0x0F) << 8) | data[3];
    const int y = ((data[4] & 0x0F) << 8) | data[5];
    if (x >= SCREEN_W || y >= SCREEN_H) return {};
    return TouchSample{data[1] == 1U && (data[2] >> 6) != 1U, x, y};
}

inline bool modulinoPinstrapValid(uint8_t addr, uint8_t pinstrap) {
    if (pinstrap == 0x00U || pinstrap == 0xFFU) return false;
    return pinstrap == 0x74U || pinstrap == 0x76U || pinstrap == static_cast<uint8_t>(addr << 1);
}

inline float easeInOutCubic(float t) {
    if (t <= 0.0f) return 0.0f;
    if (t >= 1.0f) return 1.0f;
    if (t < 0.5f) {
        return 4.0f * t * t * t;
    }
    const float p = -2.0f * t + 2.0f;
    return 1.0f - (p * p * p) * 0.5f;
}

inline float easeOutCubic(float t) {
    if (t <= 0.0f) return 0.0f;
    if (t >= 1.0f) return 1.0f;
    const float inv = 1.0f - t;
    return 1.0f - (inv * inv * inv);
}

inline float evalMotionCurve(MotionCurve curve, float t) {
    return (curve == MotionCurve::Saccade) ? easeOutCubic(t) : easeInOutCubic(t);
}

/**
 * Circular 9-zone touch mapper for native 360x360 round display:
 * - Inner circle (r <= 58 px) -> CENTER (4).
 * - Outer annulus -> 8 uniform 45-degree compass sectors matching exact visible rim/corner directions.
 */
inline GazeCell mapRoundTouchToGaze(int x, int y) {
    int cx = x;
    int cy = y;
    if (cx < 0) cx = 0;
    if (cx >= SCREEN_W) cx = SCREEN_W - 1;
    if (cy < 0) cy = 0;
    if (cy >= SCREEN_H) cy = SCREEN_H - 1;

    const float dx = static_cast<float>(cx - CENTER_X);
    const float dy = static_cast<float>(cy - CENTER_Y);
    if ((dx * dx + dy * dy) <= static_cast<float>(CENTER_ZONE_RADIUS_PX * CENTER_ZONE_RADIUS_PX)) {
        return GazeCell{1, 1, CENTER_GAZE_INDEX};
    }

    // Angle in degrees [-180, 180], 0 = RIGHT (+x), +90 = BOTTOM (+y), -90 = TOP (-y)
    float deg = std::atan2(dy, dx) * (180.0f / 3.14159265358979323846f);
    if (deg < 0.0f) deg += 360.0f;
    // Shift by +22.5 deg so 8 equal 45-deg sectors center on E, SE, S, SW, W, NW, N, NE
    const int sector = static_cast<int>(std::floor((deg + 22.5f) / 45.0f)) & 7;
    static constexpr uint8_t kSectorToGaze[8] = {
        5, // 0: E  (Right)
        8, // 1: SE (Bottom-Right)
        7, // 2: S  (Bottom)
        6, // 3: SW (Bottom-Left)
        3, // 4: W  (Left)
        0, // 5: NW (Top-Left)
        1, // 6: N  (Top)
        2  // 7: NE (Top-Right)
    };
    const uint8_t idx = kSectorToGaze[sector];
    return GazeCell{static_cast<uint8_t>(idx / GAZE_COLS), static_cast<uint8_t>(idx % GAZE_COLS), idx};
}

inline uint8_t wrapTimelineIndex(uint8_t current, int32_t delta, uint8_t length = TIMELINE_LENGTH) {
    if (length == 0) return 0;
    const int32_t c = static_cast<int32_t>(length);
    int32_t mod = (static_cast<int32_t>(current) + (delta % c)) % c;
    if (mod < 0) mod += c;
    return static_cast<uint8_t>(mod);
}

inline uint8_t syncTimelineToGaze(
    uint8_t currentTimelineIdx,
    uint8_t targetGaze,
    const uint8_t *timeline = CLOCKWISE_TIMELINE,
    uint8_t length = TIMELINE_LENGTH) {
    if (timeline == nullptr || length == 0) return 0;
    if (currentTimelineIdx < length && timeline[currentTimelineIdx] == targetGaze) {
        return currentTimelineIdx;
    }
    for (uint8_t i = 0; i < length; ++i) {
        if (timeline[i] == targetGaze) {
            return i;
        }
    }
    return 0;
}

inline void composeScleraDirtyRectGray(
    uint8_t *dstGray,
    const uint8_t *baseFrame,
    uint16_t fullW,
    uint16_t scleraX0,
    uint16_t scleraY0,
    uint16_t scleraW,
    uint16_t scleraH,
    const uint8_t *scleraMaskBits,
    const uint8_t *irisLuma,
    uint16_t irisW,
    uint16_t irisH,
    const uint8_t *anchorCropOrNull,
    int16_t pupilX16,
    int16_t pupilY16) {

    const size_t nPx = static_cast<size_t>(scleraW) * static_cast<size_t>(scleraH);
    if (anchorCropOrNull != nullptr) {
        for (size_t i = 0; i < nPx; ++i) {
            dstGray[i] = anchorCropOrNull[i];
        }
        return;
    }

    const int32_t originX16 = static_cast<int32_t>(pupilX16) - static_cast<int32_t>(irisW) * 8;
    const int32_t originY16 = static_cast<int32_t>(pupilY16) - static_cast<int32_t>(irisH) * 8;
    const int32_t iw = static_cast<int32_t>(irisW);
    const int32_t ih = static_cast<int32_t>(irisH);

    size_t idx = 0;
    for (uint16_t ly = 0; ly < scleraH; ++ly) {
        const int32_t gy = static_cast<int32_t>(scleraY0 + ly);
        const uint8_t *baseRow = baseFrame + static_cast<size_t>(gy) * fullW + scleraX0;
        const int32_t fy16 = (gy << 4) - originY16;
        const int32_t iy0 = (fy16 >= 0) ? (fy16 >> 4) : -(((-fy16) + 15) >> 4);
        const int32_t ty = fy16 - (iy0 << 4);
        const int32_t wy0 = 16 - ty;
        const int32_t wy1 = ty;
        const bool yInRange = (iy0 >= -1 && iy0 < ih);

        for (uint16_t lx = 0; lx < scleraW; ++lx, ++idx) {
            const uint8_t baseVal = baseRow[lx];
            const bool insideMask = ((scleraMaskBits[idx >> 3] >> (idx & 7)) & 1U) != 0U;
            if (!insideMask || !yInRange) {
                dstGray[idx] = baseVal;
                continue;
            }
            const int32_t gx = static_cast<int32_t>(scleraX0 + lx);
            const int32_t fx16 = (gx << 4) - originX16;
            const int32_t ix0 = (fx16 >= 0) ? (fx16 >> 4) : -(((-fx16) + 15) >> 4);
            if (ix0 < -1 || ix0 >= iw) {
                dstGray[idx] = baseVal;
                continue;
            }
            const int32_t tx = fx16 - (ix0 << 4);
            const int32_t wx0 = 16 - tx;
            const int32_t wx1 = tx;

            auto sampleIris = [&](int32_t sx, int32_t sy) -> int32_t {
                if (sx < 0 || sx >= iw || sy < 0 || sy >= ih) return 255;
                return static_cast<int32_t>(irisLuma[static_cast<size_t>(sy) * irisW + static_cast<size_t>(sx)]);
            };

            const int32_t v00 = sampleIris(ix0, iy0);
            const int32_t v10 = sampleIris(ix0 + 1, iy0);
            const int32_t v01 = sampleIris(ix0, iy0 + 1);
            const int32_t v11 = sampleIris(ix0 + 1, iy0 + 1);

            const int32_t top = v00 * wx0 + v10 * wx1;
            const int32_t bot = v01 * wx0 + v11 * wx1;
            const uint8_t blended = static_cast<uint8_t>((top * wy0 + bot * wy1 + 128) >> 8);
            dstGray[idx] = (blended < baseVal) ? blended : baseVal;
        }
    }
}

struct KnobEvent {
    int16_t delta = 0;
    bool pressEdge = false;
    bool reconnected = false;
    bool disconnected = false;
};

class KnobTracker {
public:
    bool connected() const { return connected_; }
    uint8_t addr() const { return addr_; }
    uint8_t pinstrap() const { return lastPinstrap_; }
    int16_t lastPos() const { return lastPos_; }
    bool lastPressed() const { return lastPressed_; }
    uint32_t sampleCount() const { return sampleCount_; }
    uint32_t consecutiveErrors() const { return consecutiveErrors_; }
    uint32_t totalErrors() const { return totalErrors_; }
    uint32_t turnEvents() const { return turnEvents_; }
    uint32_t pressEvents() const { return pressEvents_; }
    uint32_t reconnects() const { return reconnects_; }

    KnobEvent onProbeConnected(
        uint8_t detectedAddr,
        int16_t initialPos,
        bool initialPressed,
        uint8_t pinstrapByte = 0) {
        KnobEvent ev;
        const bool wasEverConnected = seenOnce_;
        connected_ = true;
        seenOnce_ = true;
        initialized_ = true;
        addr_ = detectedAddr;
        lastPinstrap_ = pinstrapByte;
        lastPos_ = initialPos;
        lastPressed_ = initialPressed;
        consecutiveErrors_ = 0;
        sampleCount_++;
        if (wasEverConnected) {
            reconnects_++;
            ev.reconnected = true;
        }
        return ev;
    }

    KnobEvent onSampleSuccess(int16_t rawPos, bool pressed, uint8_t pinstrapByte = 0) {
        KnobEvent ev;
        consecutiveErrors_ = 0;
        sampleCount_++;
        if (pinstrapByte != 0) lastPinstrap_ = pinstrapByte;
        if (!connected_ || !initialized_) {
            connected_ = true;
            initialized_ = true;
            lastPos_ = rawPos;
            lastPressed_ = pressed;
            return ev;
        }
        const int16_t d = static_cast<int16_t>(
            static_cast<uint16_t>(rawPos) - static_cast<uint16_t>(lastPos_));
        if (d != 0) {
            lastPos_ = rawPos;
            turnEvents_++;
            ev.delta = d;
        }
        if (pressed && !lastPressed_) {
            pressEvents_++;
            ev.pressEdge = true;
        }
        lastPressed_ = pressed;
        return ev;
    }

    KnobEvent onSampleFailure() {
        KnobEvent ev;
        consecutiveErrors_++;
        totalErrors_++;
        if (connected_ && consecutiveErrors_ >= KNOB_ERROR_LIMIT) {
            connected_ = false;
            initialized_ = false;
            addr_ = 0;
            lastPinstrap_ = 0;
            lastPressed_ = false;
            ev.disconnected = true;
        }
        return ev;
    }

private:
    bool connected_ = false;
    bool seenOnce_ = false;
    bool initialized_ = false;
    uint8_t addr_ = 0;
    uint8_t lastPinstrap_ = 0;
    int16_t lastPos_ = 0;
    bool lastPressed_ = false;
    uint32_t sampleCount_ = 0;
    uint32_t consecutiveErrors_ = 0;
    uint32_t totalErrors_ = 0;
    uint32_t turnEvents_ = 0;
    uint32_t pressEvents_ = 0;
    uint32_t reconnects_ = 0;
};

class Controller {
public:
    Controller(const int16_t *anchorX16 = nullptr, const int16_t *anchorY16 = nullptr, uint32_t bootMs = 0)
        : mode_(DisplayMode::NineGaze),
          timelineIndex_(0),
          touchActive_(false),
          suppressTouchUntilRelease_(false),
          longPressEligible_(false),
          touchDownMs_(bootMs),
          touchDownX_(0),
          touchDownY_(0),
          manualPaused_(false),
          hasManualInput_(false),
          lastManualMs_(bootMs),
          lastAutoMs_(bootMs),
          animActive_(false),
          animStartMs_(bootMs),
          animDurationMs_(0),
          animCurve_(MotionCurve::CalmAuto),
          firstFramePending_(false),
          settledAnchor_(CENTER_GAZE_INDEX),
          lastDrawMs_(bootMs),
          hasDrawnOnce_(false),
          pendingRender_(RenderRequest::FullFrame) {
        for (uint8_t i = 0; i < GAZE_COUNT; ++i) {
            if (anchorX16 && anchorY16) {
                anchors_[i] = PointF{anchorX16[i] / 16.0f, anchorY16[i] / 16.0f};
            } else {
                anchors_[i] = PointF{
                    120.0f + static_cast<float>(i % 3) * 60.0f,
                    150.0f + static_cast<float>(i / 3) * 30.0f};
            }
        }
        cur_ = anchors_[CENTER_GAZE_INDEX];
        start_ = cur_;
        target_ = cur_;
        lastDrawn_ = cur_;
    }

    DisplayMode mode() const { return mode_; }
    uint8_t timelineIndex() const { return timelineIndex_; }
    uint8_t gazeIndex() const { return CLOCKWISE_TIMELINE[timelineIndex_ % TIMELINE_LENGTH]; }
    PointF currentPupilPx() const { return cur_; }
    int16_t currentPupilX16() const { return static_cast<int16_t>(std::lround(cur_.x * 16.0f)); }
    int16_t currentPupilY16() const { return static_cast<int16_t>(std::lround(cur_.y * 16.0f)); }
    bool isAnimating() const { return animActive_; }
    MotionCurve activeCurve() const { return animCurve_; }
    uint32_t animStartMs() const { return animStartMs_; }
    int8_t settledAnchor() const { return settledAnchor_; }
    bool touchActive() const { return touchActive_; }
    bool touchSuppressed() const { return suppressTouchUntilRelease_; }
    bool isProvenance() const { return mode_ == DisplayMode::Provenance; }
    bool manualPaused() const { return manualPaused_; }

    RenderRequest consumeRenderRequest(uint32_t nowMs) {
        if (pendingRender_ == RenderRequest::None) return RenderRequest::None;
        if (pendingRender_ == RenderRequest::DirtySclera && animActive_ && hasDrawnOnce_) {
            const float dx = cur_.x - lastDrawn_.x;
            const float dy = cur_.y - lastDrawn_.y;
            if ((dx * dx + dy * dy) < (MIN_MOVE_REDRAW_PX * MIN_MOVE_REDRAW_PX)) {
                pendingRender_ = RenderRequest::None;
                return RenderRequest::None;
            }
            const uint32_t intervalMs =
                (animCurve_ == MotionCurve::Saccade) ? RENDER_INTERVAL_MANUAL_MS : RENDER_INTERVAL_AUTO_MS;
            if (!firstFramePending_ && static_cast<uint32_t>(nowMs - lastDrawMs_) < intervalMs) {
                return RenderRequest::None;
            }
        }
        const RenderRequest req = pendingRender_;
        pendingRender_ = RenderRequest::None;
        firstFramePending_ = false;
        lastDrawn_ = cur_;
        lastDrawMs_ = nowMs;
        hasDrawnOnce_ = true;
        return req;
    }

    bool isInManualHold(uint32_t nowMs) const {
        if (touchActive_) return true;
        if (!hasManualInput_) return false;
        return static_cast<uint32_t>(nowMs - lastManualMs_) < MANUAL_HOLD_MS;
    }

    uint32_t manualHoldRemainingMs(uint32_t nowMs) const {
        if (touchActive_) return MANUAL_HOLD_MS;
        if (!hasManualInput_) return 0;
        const uint32_t elapsed = static_cast<uint32_t>(nowMs - lastManualMs_);
        return (elapsed < MANUAL_HOLD_MS) ? (MANUAL_HOLD_MS - elapsed) : 0;
    }

    bool onTouch(bool down, int x, int y, uint32_t nowMs) {
        if (!down) {
            suppressTouchUntilRelease_ = false;
            longPressEligible_ = false;
            if (touchActive_) {
                touchActive_ = false;
                hasManualInput_ = true;
                lastManualMs_ = nowMs;
                lastAutoMs_ = nowMs;
            }
            return false;
        }

        if (suppressTouchUntilRelease_) {
            return false;
        }

        if (mode_ == DisplayMode::Provenance) {
            closeProvenance_(nowMs);
            suppressTouchUntilRelease_ = true;
            longPressEligible_ = false;
            return true;
        }

        const GazeCell cell = mapRoundTouchToGaze(x, y);
        const uint8_t nextTl = syncTimelineToGaze(timelineIndex_, cell.index);
        const bool isNewTouch = !touchActive_;
        const bool targetChanged = (timelineIndex_ != nextTl);
        touchActive_ = true;
        mode_ = DisplayMode::NineGaze;

        if (isNewTouch) {
            touchDownMs_ = nowMs;
            touchDownX_ = x;
            touchDownY_ = y;
            longPressEligible_ = true;
        } else if (longPressEligible_) {
            const int ddx = x - touchDownX_;
            const int ddy = y - touchDownY_;
            if ((ddx * ddx + ddy * ddy) > (LONG_PRESS_MOVE_LIMIT_PX * LONG_PRESS_MOVE_LIMIT_PX) || targetChanged) {
                longPressEligible_ = false;
            } else if (static_cast<uint32_t>(nowMs - touchDownMs_) >= LONG_PRESS_PROVENANCE_MS) {
                // Deliberate stationary long-press opens provenance without stealing ordinary taps
                openProvenance_(nowMs);
                return true;
            }
        }

        if (targetChanged || (isNewTouch && animActive_ && animCurve_ == MotionCurve::CalmAuto)) {
            retarget_(nextTl, nowMs, MANUAL_TRANSITION_MS, MotionCurve::Saccade);
        }

        hasManualInput_ = true;
        lastManualMs_ = nowMs;
        lastAutoMs_ = nowMs;
        return isNewTouch || targetChanged;
    }

    void onTouchLost(uint32_t nowMs) {
        onTouch(false, -1, -1, nowMs);
    }

    bool onKnobDelta(int32_t delta, uint32_t nowMs) {
        if (delta == 0) return false;
        if (mode_ == DisplayMode::Provenance) return false;

        if (touchActive_) {
            touchActive_ = false;
            suppressTouchUntilRelease_ = true;
            longPressEligible_ = false;
        }

        const uint8_t next = wrapTimelineIndex(timelineIndex_, delta, TIMELINE_LENGTH);
        if (next != timelineIndex_ || animActive_) {
            retarget_(next, nowMs, MANUAL_TRANSITION_MS, MotionCurve::Saccade);
        }
        hasManualInput_ = true;
        lastManualMs_ = nowMs;
        lastAutoMs_ = nowMs;
        return true;
    }

    bool onToggleProvenance(uint32_t nowMs) {
        if (mode_ == DisplayMode::Provenance) {
            closeProvenance_(nowMs);
        } else {
            openProvenance_(nowMs);
        }
        return true;
    }

    void setManualPaused(bool paused, uint32_t nowMs) {
        manualPaused_ = paused;
        if (!paused) lastAutoMs_ = nowMs;
    }

    bool tick(uint32_t nowMs) {
        if (mode_ == DisplayMode::Provenance) return false;

        updateMotion_(nowMs);

        if (touchActive_ || manualPaused_ || animActive_ || isInManualHold(nowMs)) {
            return false;
        }

        if (static_cast<uint32_t>(nowMs - lastAutoMs_) >= AUTOPLAY_STEP_MS) {
            const uint8_t nextTl = wrapTimelineIndex(timelineIndex_, +1, TIMELINE_LENGTH);
            retarget_(nextTl, nowMs, AUTO_TRANSITION_MS, MotionCurve::CalmAuto);
            lastAutoMs_ = nowMs;
            return true;
        }
        return false;
    }

private:
    void requestDirty_() {
        if (pendingRender_ == RenderRequest::None) {
            pendingRender_ = RenderRequest::DirtySclera;
        }
    }

    void updateMotion_(uint32_t nowMs) {
        if (!animActive_) return;
        const uint32_t elapsed = static_cast<uint32_t>(nowMs - animStartMs_);
        if (animDurationMs_ == 0U || elapsed >= animDurationMs_) {
            cur_ = target_;
            animActive_ = false;
            firstFramePending_ = false;
            settledAnchor_ = static_cast<int8_t>(gazeIndex());
            requestDirty_();
            return;
        }
        const float s = static_cast<float>(elapsed) / static_cast<float>(animDurationMs_);
        const float u = evalMotionCurve(animCurve_, s);
        cur_.x = start_.x + (target_.x - start_.x) * u;
        cur_.y = start_.y + (target_.y - start_.y) * u;
        settledAnchor_ = -1;
        const float dx = cur_.x - lastDrawn_.x;
        const float dy = cur_.y - lastDrawn_.y;
        if ((dx * dx + dy * dy) >= (MIN_MOVE_REDRAW_PX * MIN_MOVE_REDRAW_PX)) {
            requestDirty_();
        }
    }

    void retarget_(uint8_t newTimelineIdx, uint32_t nowMs, uint32_t durationMs, MotionCurve curve) {
        updateMotion_(nowMs);
        timelineIndex_ = static_cast<uint8_t>(newTimelineIdx % TIMELINE_LENGTH);
        const uint8_t targetGaze = gazeIndex();
        start_ = cur_;
        target_ = anchors_[targetGaze];
        const float dx = target_.x - start_.x;
        const float dy = target_.y - start_.y;
        if ((dx * dx + dy * dy) < (MIN_MOVE_REDRAW_PX * MIN_MOVE_REDRAW_PX) || durationMs == 0U) {
            cur_ = target_;
            animActive_ = false;
            firstFramePending_ = false;
            settledAnchor_ = static_cast<int8_t>(targetGaze);
            requestDirty_();
            return;
        }
        animStartMs_ = nowMs;
        animDurationMs_ = durationMs;
        animCurve_ = curve;
        animActive_ = true;
        firstFramePending_ = (curve == MotionCurve::Saccade);
        settledAnchor_ = -1;
        requestDirty_();
    }

    void openProvenance_(uint32_t nowMs) {
        updateMotion_(nowMs);
        mode_ = DisplayMode::Provenance;
        if (touchActive_) {
            touchActive_ = false;
            suppressTouchUntilRelease_ = true;
        }
        longPressEligible_ = false;
        pendingRender_ = RenderRequest::FullFrame;
    }

    void closeProvenance_(uint32_t nowMs) {
        mode_ = DisplayMode::NineGaze;
        const uint8_t targetGaze = gazeIndex();
        cur_ = anchors_[targetGaze];
        start_ = cur_;
        target_ = cur_;
        animActive_ = false;
        firstFramePending_ = false;
        settledAnchor_ = static_cast<int8_t>(targetGaze);
        hasManualInput_ = true;
        lastManualMs_ = nowMs;
        lastAutoMs_ = nowMs;
        pendingRender_ = RenderRequest::FullFrame;
    }

    DisplayMode mode_;
    uint8_t timelineIndex_;
    PointF anchors_[GAZE_COUNT];
    PointF cur_;
    PointF start_;
    PointF target_;
    PointF lastDrawn_;
    bool touchActive_;
    bool suppressTouchUntilRelease_;
    bool longPressEligible_;
    uint32_t touchDownMs_;
    int touchDownX_;
    int touchDownY_;
    bool manualPaused_;
    bool hasManualInput_;
    uint32_t lastManualMs_;
    uint32_t lastAutoMs_;
    bool animActive_;
    uint32_t animStartMs_;
    uint32_t animDurationMs_;
    MotionCurve animCurve_;
    bool firstFramePending_;
    int8_t settledAnchor_;
    uint32_t lastDrawMs_;
    bool hasDrawnOnce_;
    RenderRequest pendingRender_;
};

} // namespace round_delsarte
