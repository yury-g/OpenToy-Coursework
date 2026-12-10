#pragma once
/**
 * Portable v2.3.0 responsive smooth-gaze giant-eye interaction controller, prompt saccadic manual
 * easing + calm autoplay cubic easing, dirty-rectangle iris compositor, 3x3 Chart VIII touch mapper,
 * and Modulino Knob tracker for Arduino Nesso N1 (240x135, rotation 1).
 *
 * Canonical 10-entry clockwise timeline across the 9 approved registered anchor keyframes (0..8):
 *   CENTER(4) -> TOP(1) -> TOP-RIGHT(2) -> RIGHT(5) -> BOTTOM-RIGHT(8) -> BOTTOM(7) ->
 *   BOTTOM-LEFT(6) -> LEFT(3) -> TOP-LEFT(0) -> TOP(1) -> (wrap to CENTER(4)).
 *
 * Portable input & motion contract (shared with round display port):
 * - Calm idle autoplay uses elapsed-time easeInOutCubic (480 ms glide + 1720 ms anchor hold = 2200 ms).
 * - Manual touch/knob/BtnA retarget uses prompt saccadic easeOutCubic (120 ms) with immediate first
 *   changed draw from the exact live visible pupil coordinate (zero jumps, fast launch, soft finish).
 * - While touch owns control, duplicate samples in the same target cell NEVER restart an in-flight
 *   transition; only a target change retargets.
 * - Knob takes over immediately from the live visible pupil even during an active touch or mid-glide,
 *   accumulates signed deltas and quick reversals, and suppresses continued samples from that same
 *   touch until a real release without re-arming the 4 s manual hold from suppressed contact.
 * - After real release, a new intentional touch can retarget immediately from the visible pupil.
 * - At settled endpoints, renders exact bit-identical approved anchor crops inside sclera_bbox;
 *   during motion, composites ONE 1886 iris/pupil strictly inside sclera_mask (0 px outside-mask diff).
 */

#include <cmath>
#include <cstddef>
#include <cstdint>

namespace nesso_delsarte {

static constexpr int SCREEN_W = 240;
static constexpr int SCREEN_H = 135;
static constexpr uint8_t DISPLAY_ROTATION = 1; // Landscape 240x135 (shared by TFT + FT5x06 convertRawXY)

static constexpr uint8_t GAZE_COLS = 3;
static constexpr uint8_t GAZE_ROWS = 3;
static constexpr uint8_t GAZE_COUNT = 9;
static constexpr uint8_t CENTER_GAZE_INDEX = 4; // Normo-normal (row 1, col 1; prior slide 13/17)
static constexpr uint8_t TIMELINE_LENGTH = 10;
static constexpr uint8_t CLOCKWISE_TIMELINE[TIMELINE_LENGTH] = {4, 1, 2, 5, 8, 7, 6, 3, 0, 1};

// Portable smooth-motion timing
static constexpr uint32_t AUTO_TRANSITION_MS = 480U;       // Calm smooth glide between clockwise anchors
static constexpr uint32_t AUTO_HOLD_MS = 1720U;            // Settled hold at anchor (480 + 1720 = 2200 ms)
static constexpr uint32_t AUTOPLAY_STEP_MS = AUTO_TRANSITION_MS + AUTO_HOLD_MS;
static constexpr uint32_t MANUAL_TRANSITION_MS = 120U;     // Prompt saccadic manual motion with soft finish
static constexpr uint32_t MANUAL_HOLD_MS = 4000U;          // Preserved 4 s hold after final manual input
static constexpr uint32_t RENDER_INTERVAL_AUTO_MS = 33U;   // ~30 Hz max redraw cadence during calm autoplay
static constexpr uint32_t RENDER_INTERVAL_MANUAL_MS = 16U; // ~60 Hz max redraw cadence during manual saccade
static constexpr uint32_t RENDER_INTERVAL_MS = RENDER_INTERVAL_AUTO_MS; // Back-compat alias
static constexpr float MIN_MOVE_REDRAW_PX = 0.25f;         // Skip redraw below 0.25 px pupil motion

static constexpr uint32_t KNOB_ERROR_LIMIT = 10U;          // Consecutive read errors before hot-plug drop
static constexpr uint32_t KNOB_REPROBE_MS = 2000U;         // Re-probe interval on 0x3A (alt 0x3B)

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
    uint8_t row;   // 0=Up, 1=Level, 2=Down
    uint8_t col;   // 0=Left, 1=Center, 2=Right
    uint8_t index; // row * 3 + col (0..8)
};

struct ScreenPoint {
    int x;
    int y;
};

struct PointF {
    float x;
    float y;
};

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

inline ScreenPoint convertPortraitRawToRot1(int rawX, int rawY) {
    if (rawX < 0) rawX = 0;
    if (rawX >= SCREEN_H) rawX = SCREEN_H - 1;
    if (rawY < 0) rawY = 0;
    if (rawY >= SCREEN_W) rawY = SCREEN_W - 1;
    return ScreenPoint{rawY, (SCREEN_H - 1) - rawX};
}

inline GazeCell mapScreenToGazeCell(int x, int y) {
    int cx = x;
    int cy = y;
    if (cx < 0) cx = 0;
    if (cx >= SCREEN_W) cx = SCREEN_W - 1;
    if (cy < 0) cy = 0;
    if (cy >= SCREEN_H) cy = SCREEN_H - 1;

    const uint8_t col = static_cast<uint8_t>((cx < 80) ? 0 : ((cx < 160) ? 1 : 2));
    const uint8_t row = static_cast<uint8_t>((cy < 45) ? 0 : ((cy < 90) ? 1 : 2));
    return GazeCell{row, col, static_cast<uint8_t>(row * GAZE_COLS + col)};
}

inline uint8_t wrapTimelineIndex(uint8_t current, int32_t delta, uint8_t length = TIMELINE_LENGTH) {
    if (length == 0) return 0;
    const int32_t c = static_cast<int32_t>(length);
    int32_t mod = (static_cast<int32_t>(current) + (delta % c)) % c;
    if (mod < 0) mod += c;
    return static_cast<uint8_t>(mod);
}

inline uint8_t wrapGazeIndex(uint8_t current, int32_t delta, uint8_t count = GAZE_COUNT) {
    return wrapTimelineIndex(current, delta, count);
}

/**
 * Deterministic timeline synchronization for 3x3 touch:
 * - If tapped gaze is already targeted at currentTimelineIdx, preserve currentTimelineIdx
 *   (distinguishing outbound TOP [1] vs return-bridge TOP [9]).
 * - Otherwise select the first occurrence of targetGaze in the canonical timeline.
 */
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

/**
 * Portable integer fixed-point (1/16 px) dirty-rectangle compositor for ONE single 1886 iris/pupil
 * inside the registered sclera mask. Used identically in host tests and firmware.
 *
 * - If anchorCropOrNull != nullptr: copies exact approved anchor crop bit-for-bit.
 * - Otherwise: copies stationary base outside sclera mask and bilinearly composites irisLuma inside
 *   sclera mask with darken blend (min(base, iris)) -> ZERO pixel diffs outside sclera mask.
 */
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
        const int32_t ty = fy16 - (iy0 << 4); // 0..15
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
            const int32_t tx = fx16 - (ix0 << 4); // 0..15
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
        if (pinstrapByte != 0) {
            lastPinstrap_ = pinstrapByte;
        }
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
                // Fallback synthetic grid centers for unit tests without pack headers
                anchors_[i] = PointF{
                    66.0f + static_cast<float>(i % 3) * 36.0f,
                    50.0f + static_cast<float>(i / 3) * 18.0f};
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
        if (pendingRender_ == RenderRequest::None) {
            return RenderRequest::None;
        }
        // Throttle intermediate dirty-rect redraws while moving; never delay FullFrame,
        // final settled-anchor redraws, or the first visible saccadic launch frame.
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

    bool consumeDirty(uint32_t nowMs = 0) {
        return consumeRenderRequest(nowMs) != RenderRequest::None;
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
            if (touchActive_) {
                touchActive_ = false;
                hasManualInput_ = true;
                lastManualMs_ = nowMs;
                lastAutoMs_ = nowMs;
            }
            return false;
        }

        // Continued samples from a touch superseded by knob or provenance are ignored
        // until a real release and must NOT re-arm the manual hold timer.
        if (suppressTouchUntilRelease_) {
            return false;
        }

        if (mode_ == DisplayMode::Provenance) {
            closeProvenance_(nowMs);
            suppressTouchUntilRelease_ = true;
            return true;
        }

        const GazeCell cell = mapScreenToGazeCell(x, y);
        const uint8_t nextTl = syncTimelineToGaze(timelineIndex_, cell.index);
        const bool isNewTouch = !touchActive_;
        const bool targetChanged = (timelineIndex_ != nextTl);
        touchActive_ = true;
        mode_ = DisplayMode::NineGaze;

        // Only retarget when target cell changes (or once on fresh tap upgrading slow autoplay);
        // duplicate held samples on the same cell MUST NOT restart the active transition!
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

        // Knob takes over immediately from the live visible pupil even during an active touch
        // or mid-glide, suppressing continued samples from that same touch until a real release.
        if (touchActive_) {
            touchActive_ = false;
            suppressTouchUntilRelease_ = true;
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
            updateMotion_(nowMs);
            mode_ = DisplayMode::Provenance;
            if (touchActive_) {
                touchActive_ = false;
                suppressTouchUntilRelease_ = true;
            }
            pendingRender_ = RenderRequest::FullFrame;
        }
        return true;
    }

    bool onBtnA(uint32_t nowMs) {
        if (mode_ == DisplayMode::Provenance) {
            closeProvenance_(nowMs);
            return true;
        }
        return onKnobDelta(+1, nowMs);
    }

    void setManualPaused(bool paused, uint32_t nowMs) {
        manualPaused_ = paused;
        if (!paused) {
            lastAutoMs_ = nowMs;
        }
    }

    // Returns true when an automatic clockwise transition starts (for clean telemetry logging).
    bool tick(uint32_t nowMs) {
        if (mode_ == DisplayMode::Provenance) {
            return false;
        }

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

} // namespace nesso_delsarte
