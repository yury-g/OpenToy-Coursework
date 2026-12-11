#pragma once
/**
 * Portable v1.0.0 responsive smooth-gaze giant-eye interaction controller, prompt saccadic manual
 * easing + calm autoplay cubic easing, PackBits RLE decoder, dirty-rectangle iris compositor,
 * 800x480 3x3 touch mapper, GT911 register decoder, and optional I2C Modulino Knob tracker
 * for Waveshare ESP32-S3-Touch-LCD-7.
 *
 * Interaction & timing contract:
 * - Canonical 10-step clockwise timeline across 9 registered anchors [4,1,2,5,8,7,6,3,0,1].
 * - Manual touch/knob retarget uses 120 ms saccadic easeOutCubic with immediate first changed draw.
 * - Calm idle autoplay uses 480 ms easeInOutCubic + 1720 ms hold (2200 ms/step), 0 draws while settled.
 * - Duplicate held touch samples in the same gaze cell NEVER restart an active transition.
 * - Deliberate stationary long-press (>= 1200 ms within 32 px) or optional knob press toggles
 *   the on-demand 800x480 provenance card without stealing ordinary taps or drags.
 * - Optional I2C Modulino Knob (0x3A, alt 0x3B) takes over immediately from the live visible pupil
 *   even during an active touch or mid-glide, suppresses continued samples from that same touch
 *   until a real release, and never blocks touch/autoplay when absent/disconnected.
 */

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>

namespace ws7_delsarte {

static constexpr int SCREEN_W = 800;
static constexpr int SCREEN_H = 480;
static constexpr int LONG_PRESS_MOVE_LIMIT_PX = 32;
static constexpr uint32_t LONG_PRESS_PROVENANCE_MS = 1200U;

static constexpr uint8_t GAZE_COLS = 3;
static constexpr uint8_t GAZE_ROWS = 3;
static constexpr uint8_t GAZE_COUNT = 9;
static constexpr uint8_t CENTER_GAZE_INDEX = 4;
static constexpr uint8_t TIMELINE_LENGTH = 10;
static constexpr uint8_t CLOCKWISE_TIMELINE[TIMELINE_LENGTH] = {4, 1, 2, 5, 8, 7, 6, 3, 0, 1};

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
static constexpr uint8_t KNOB_PRESS_CONFIRM_SAMPLES = 3U;
static constexpr uint8_t KNOB_RELEASE_CONFIRM_SAMPLES = 3U;
static constexpr size_t KNOB_DIAG_RING_CAP = 64U;
static constexpr uint32_t KNOB_DIAG_WINDOW_MS = 60000U;
static constexpr size_t KNOB_DIAG_TX_BUF_BYTES = 2048U;
static constexpr size_t KNOB_DIAG_LINE_BUF_BYTES = 256U;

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

/**
 * Lossless PackBits RLE decoder matching build_ws7_delsarte.py:
 *   ctrl < 0x80  -> (ctrl + 1) literal bytes
 *   ctrl >= 0x80 -> ((ctrl - 0x80) + 2) copies of next byte
 */
inline bool decodePackBits(const uint8_t *src, size_t srcLen, uint8_t *dst, size_t dstLen) {
    if (src == nullptr || dst == nullptr) return false;
    size_t si = 0;
    size_t di = 0;
    while (si < srcLen && di < dstLen) {
        const uint8_t c = src[si++];
        if (c < 0x80U) {
            const size_t ln = static_cast<size_t>(c) + 1U;
            if (si + ln > srcLen || di + ln > dstLen) return false;
            for (size_t k = 0; k < ln; ++k) {
                dst[di++] = src[si++];
            }
        } else {
            const size_t ln = static_cast<size_t>(c - 0x80U) + 2U;
            if (si >= srcLen || di + ln > dstLen) return false;
            const uint8_t v = src[si++];
            for (size_t k = 0; k < ln; ++k) {
                dst[di++] = v;
            }
        }
    }
    return di == dstLen && si == srcLen;
}

inline constexpr uint16_t GT911_REG_STATUS = 0x814EU;
inline constexpr uint16_t GT911_REG_POINT1 = GT911_REG_STATUS + 1U; // 0x814F: track_id + X + Y + size
inline constexpr size_t   GT911_POINT_BYTES = 8U;
inline constexpr uint8_t  GT911_MAX_POINTS  = 5U;

enum class Gt911DecodeStatus : uint8_t {
    NotReady = 0,
    NoContact,
    Contact,
    RejectedOutOfRange,
    InvalidCount,
    ReadError,
    AckError,
};

struct Gt911Frame {
    Gt911DecodeStatus status = Gt911DecodeStatus::NotReady;
    TouchSample sample{};
    uint8_t rawCount = 0;
    uint8_t trackId = 0;
    uint16_t rawX = 0;
    uint16_t rawY = 0;
};

inline bool gt911StatusValid(uint8_t statusByte) {
    const bool ready = (statusByte & 0x80U) != 0U;
    const uint8_t points = statusByte & 0x0FU;
    return ready && points <= GT911_MAX_POINTS;
}

inline Gt911Frame parseGt911Frame(uint8_t statusByte, const uint8_t *point1Bytes8, bool pointReadOk) {
    Gt911Frame frame{};
    if ((statusByte & 0x80U) == 0U) {
        frame.status = Gt911DecodeStatus::NotReady;
        return frame;
    }
    const uint8_t points = statusByte & 0x0FU;
    frame.rawCount = points;
    if (points > GT911_MAX_POINTS) {
        frame.status = Gt911DecodeStatus::InvalidCount;
        return frame;
    }
    if (points == 0U) {
        frame.status = Gt911DecodeStatus::NoContact;
        return frame;
    }
    if (!pointReadOk || point1Bytes8 == nullptr) {
        frame.status = Gt911DecodeStatus::ReadError;
        return frame;
    }
    // GT911 point 1 record starts at 0x814F (per Waveshare esp_lcd_touch_gt911.c lines 272-289):
    // [0]=track_id, [1]=x_l, [2]=x_h, [3]=y_l, [4]=y_h, [5..6]=size, [7]=reserved
    frame.trackId = point1Bytes8[0];
    frame.rawX = static_cast<uint16_t>(point1Bytes8[1]) | (static_cast<uint16_t>(point1Bytes8[2]) << 8);
    frame.rawY = static_cast<uint16_t>(point1Bytes8[3]) | (static_cast<uint16_t>(point1Bytes8[4]) << 8);
    if (frame.rawX >= static_cast<uint16_t>(SCREEN_W) || frame.rawY >= static_cast<uint16_t>(SCREEN_H)) {
        frame.status = Gt911DecodeStatus::RejectedOutOfRange;
        return frame;
    }
    frame.status = Gt911DecodeStatus::Contact;
    frame.sample = TouchSample{true, static_cast<int>(frame.rawX), static_cast<int>(frame.rawY)};
    return frame;
}

inline TouchSample decodeGt911Touch(uint8_t statusByte, const uint8_t *point1Bytes8, bool ok) {
    return parseGt911Frame(statusByte, point1Bytes8, ok).sample;
}

template <typename ReadFn, typename WriteFn>
inline Gt911Frame pollGt911Once(ReadFn &&readReg, WriteFn &&writeRegByte) {
    Gt911Frame frame{};
    uint8_t status = 0;
    if (!readReg(GT911_REG_STATUS, &status, 1U)) {
        frame.status = Gt911DecodeStatus::ReadError;
        return frame;
    }
    if ((status & 0x80U) == 0U) {
        frame.status = Gt911DecodeStatus::NotReady;
        return frame;
    }
    const uint8_t count = status & 0x0FU;
    uint8_t pt[GT911_POINT_BYTES] = {};
    if (count > 0U && count <= GT911_MAX_POINTS) {
        if (!readReg(GT911_REG_POINT1, pt, GT911_POINT_BYTES)) {
            frame.status = Gt911DecodeStatus::ReadError;
            return frame;
        }
    }
    if (!writeRegByte(GT911_REG_STATUS, 0x00U)) {
        frame.status = Gt911DecodeStatus::AckError;
        return frame;
    }
    return parseGt911Frame(status, pt, true);
}

inline bool modulinoPinstrapValid(uint8_t addr, uint8_t pinstrap) {
    if (pinstrap == 0x00U || pinstrap == 0xFFU) return false;
    return pinstrap == 0x74U || pinstrap == 0x76U || pinstrap == static_cast<uint8_t>(addr << 1);
}

enum class ModulinoPacketStatus : uint8_t {
    Valid = 0,
    ShortRead,
    BadPinstrap,
    InvalidButton
};

struct ModulinoPacket {
    ModulinoPacketStatus status = ModulinoPacketStatus::ShortRead;
    uint8_t addr = 0;
    uint8_t raw[4] = {0, 0, 0, 0};
    uint8_t rawLen = 0;
    int16_t position = 0;
    uint8_t rawButton = 0xFFU;
    bool pressed = false;
};

/**
 * Validate and decode an official Arduino Modulino Knob 4-byte I2C read packet:
 *   [0] = pinstrap address byte (0x74 / 0x76, or addr << 1)
 *   [1] = position low byte (int16_t little-endian)
 *   [2] = position high byte (int16_t little-endian)
 *   [3] = button field (strictly 0x00 released or 0x01 pressed)
 */
inline ModulinoPacket parseModulinoPacket(uint8_t addr, const uint8_t *raw4, size_t len) {
    ModulinoPacket pkt{};
    pkt.addr = addr;
    const size_t copyLen = (raw4 == nullptr) ? 0U : ((len < 4U) ? len : 4U);
    pkt.rawLen = static_cast<uint8_t>(copyLen);
    for (size_t i = 0; i < copyLen; ++i) {
        pkt.raw[i] = raw4[i];
    }
    if (raw4 == nullptr || len != 4U) {
        pkt.status = ModulinoPacketStatus::ShortRead;
        return pkt;
    }
    pkt.rawButton = raw4[3];
    if (!modulinoPinstrapValid(addr, raw4[0])) {
        pkt.status = ModulinoPacketStatus::BadPinstrap;
        return pkt;
    }
    if (raw4[3] > 1U) {
        pkt.status = ModulinoPacketStatus::InvalidButton;
        return pkt;
    }
    pkt.position = static_cast<int16_t>(
        static_cast<uint16_t>(raw4[1]) | (static_cast<uint16_t>(raw4[2]) << 8));
    pkt.pressed = (raw4[3] == 1U);
    pkt.status = ModulinoPacketStatus::Valid;
    return pkt;
}

template <typename Read4Fn>
inline ModulinoPacket pollModulinoReadOnly(uint8_t addr, Read4Fn &&read4) {
    uint8_t raw[4] = {0, 0, 0, 0};
    const size_t got = read4(addr, raw);
    return parseModulinoPacket(addr, raw, got);
}

/**
 * Read-only discovery across MODULINO_KNOB_ADDR_PRIMARY (0x3A) and ALT (0x3B).
 * Performs zero I2C write-direction address probes to avoid overlapping CH422G WR-IO commands.
 */
template <typename Read4Fn>
inline ModulinoPacket probeModulinoReadOnly(
    Read4Fn &&read4,
    ModulinoPacket *outAttempts = nullptr,
    size_t *outAttemptCount = nullptr) {
    static constexpr uint8_t kCandidates[2] = {
        MODULINO_KNOB_ADDR_PRIMARY,
        MODULINO_KNOB_ADDR_ALT
    };
    if (outAttemptCount != nullptr) {
        *outAttemptCount = 0U;
    }
    ModulinoPacket lastAttempt{};
    for (size_t i = 0; i < 2U; ++i) {
        const ModulinoPacket pkt = pollModulinoReadOnly(kCandidates[i], read4);
        lastAttempt = pkt;
        if (outAttempts != nullptr && outAttemptCount != nullptr) {
            outAttempts[*outAttemptCount] = pkt;
            (*outAttemptCount)++;
        }
        if (pkt.status == ModulinoPacketStatus::Valid) {
            return pkt;
        }
    }
    return lastAttempt;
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
 * 3x3 landscape touch grid over native 800x480 screen coordinates.
 */
inline GazeCell mapWs7TouchToGaze(int x, int y) {
    int cx = x;
    int cy = y;
    if (cx < 0) cx = 0;
    if (cx >= SCREEN_W) cx = SCREEN_W - 1;
    if (cy < 0) cy = 0;
    if (cy >= SCREEN_H) cy = SCREEN_H - 1;

    const uint8_t col = static_cast<uint8_t>((cx * GAZE_COLS) / SCREEN_W);
    const uint8_t row = static_cast<uint8_t>((cy * GAZE_ROWS) / SCREEN_H);
    const uint8_t idx = static_cast<uint8_t>(row * GAZE_COLS + col);
    return GazeCell{row, col, idx};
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
    bool buttonGlitchFiltered = false;
    bool connectedNow = false;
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
    bool lastRawPressed() const { return lastRawPressed_; }
    uint32_t sampleCount() const { return sampleCount_; }
    uint32_t consecutiveErrors() const { return consecutiveErrors_; }
    uint32_t totalErrors() const { return totalErrors_; }
    uint32_t shortReadErrors() const { return shortReadErrors_; }
    uint32_t badPinstrapErrors() const { return badPinstrapErrors_; }
    uint32_t invalidButtonErrors() const { return invalidButtonErrors_; }
    uint32_t glitchesFiltered() const { return glitchesFiltered_; }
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
        lastRawPressed_ = initialPressed;
        pressStreak_ = 0U;
        releaseStreak_ = 0U;
        consecutiveErrors_ = 0;
        sampleCount_++;
        ev.connectedNow = true;
        if (wasEverConnected) {
            reconnects_++;
            ev.reconnected = true;
        }
        return ev;
    }

    KnobEvent onSampleSuccess(int16_t rawPos, bool rawPressed, uint8_t pinstrapByte = 0) {
        KnobEvent ev;
        consecutiveErrors_ = 0;
        sampleCount_++;
        if (pinstrapByte != 0) lastPinstrap_ = pinstrapByte;
        if (!connected_ || !initialized_) {
            connected_ = true;
            initialized_ = true;
            lastPos_ = rawPos;
            lastPressed_ = rawPressed;
            lastRawPressed_ = rawPressed;
            pressStreak_ = 0U;
            releaseStreak_ = 0U;
            return ev;
        }
        const int16_t d = static_cast<int16_t>(
            static_cast<uint16_t>(rawPos) - static_cast<uint16_t>(lastPos_));
        if (d != 0) {
            lastPos_ = rawPos;
            turnEvents_++;
            ev.delta = d;
        }
        lastRawPressed_ = rawPressed;
        if (!lastPressed_) {
            if (rawPressed) {
                pressStreak_++;
                if (pressStreak_ >= KNOB_PRESS_CONFIRM_SAMPLES) {
                    lastPressed_ = true;
                    pressStreak_ = 0U;
                    releaseStreak_ = 0U;
                    pressEvents_++;
                    ev.pressEdge = true;
                }
            } else if (pressStreak_ > 0U) {
                glitchesFiltered_++;
                ev.buttonGlitchFiltered = true;
                pressStreak_ = 0U;
            }
        } else {
            if (!rawPressed) {
                releaseStreak_++;
                if (releaseStreak_ >= KNOB_RELEASE_CONFIRM_SAMPLES) {
                    lastPressed_ = false;
                    pressStreak_ = 0U;
                    releaseStreak_ = 0U;
                }
            } else if (releaseStreak_ > 0U) {
                glitchesFiltered_++;
                ev.buttonGlitchFiltered = true;
                releaseStreak_ = 0U;
            }
        }
        return ev;
    }

    KnobEvent onPacketFailure(ModulinoPacketStatus st) {
        KnobEvent ev;
        consecutiveErrors_++;
        totalErrors_++;
        switch (st) {
            case ModulinoPacketStatus::ShortRead:
                shortReadErrors_++;
                break;
            case ModulinoPacketStatus::BadPinstrap:
                badPinstrapErrors_++;
                break;
            case ModulinoPacketStatus::InvalidButton:
                invalidButtonErrors_++;
                break;
            case ModulinoPacketStatus::Valid:
                break;
        }
        // Reset button debounce streaks so invalid/corrupted packets never bridge a glitch into an edge.
        pressStreak_ = 0U;
        releaseStreak_ = 0U;
        if (connected_ && consecutiveErrors_ >= KNOB_ERROR_LIMIT) {
            connected_ = false;
            initialized_ = false;
            addr_ = 0;
            lastPinstrap_ = 0;
            lastPressed_ = false;
            lastRawPressed_ = false;
            ev.disconnected = true;
        }
        return ev;
    }

    KnobEvent onSampleFailure() {
        return onPacketFailure(ModulinoPacketStatus::ShortRead);
    }

private:
    bool connected_ = false;
    bool seenOnce_ = false;
    bool initialized_ = false;
    uint8_t addr_ = 0;
    uint8_t lastPinstrap_ = 0;
    int16_t lastPos_ = 0;
    bool lastPressed_ = false;
    bool lastRawPressed_ = false;
    uint8_t pressStreak_ = 0;
    uint8_t releaseStreak_ = 0;
    uint32_t sampleCount_ = 0;
    uint32_t consecutiveErrors_ = 0;
    uint32_t totalErrors_ = 0;
    uint32_t shortReadErrors_ = 0;
    uint32_t badPinstrapErrors_ = 0;
    uint32_t invalidButtonErrors_ = 0;
    uint32_t glitchesFiltered_ = 0;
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
                    260.0f + static_cast<float>(i % 3) * 140.0f,
                    180.0f + static_cast<float>(i / 3) * 60.0f};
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

        const GazeCell cell = mapWs7TouchToGaze(x, y);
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

        if (touchActive_) {
            touchActive_ = false;
            suppressTouchUntilRelease_ = true;
            longPressEligible_ = false;
        }

        if (mode_ == DisplayMode::Provenance) {
            closeProvenance_(nowMs);
            const uint8_t next = wrapTimelineIndex(timelineIndex_, delta, TIMELINE_LENGTH);
            if (next != timelineIndex_) {
                retarget_(next, nowMs, MANUAL_TRANSITION_MS, MotionCurve::Saccade);
            }
            hasManualInput_ = true;
            lastManualMs_ = nowMs;
            lastAutoMs_ = nowMs;
            return true;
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

        if (touchActive_ && longPressEligible_ &&
            static_cast<uint32_t>(nowMs - touchDownMs_) >= LONG_PRESS_PROVENANCE_MS) {
            openProvenance_(nowMs);
            return true;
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

enum class KnobDiagAction : uint8_t {
    None = 0,
    ProbeFail,
    Connected,
    Reconnected,
    SampleError,
    Disconnected,
    GlitchFiltered,
    GazeStep,
    ExitProvAndStep,
    ToggleProvOpen,
    ToggleProvClose,
    TouchGaze,
    TouchProvOpen,
    TouchProvClose,
    SynKnob,
    SynTouch,
    SynProv,
    Snap
};

struct KnobDiagRecord {
    uint32_t tsMs = 0;
    bool isPhysical = true;
    uint8_t addr = 0;
    uint8_t raw[4] = {0, 0, 0, 0};
    uint8_t rawLen = 0;
    ModulinoPacketStatus pktStatus = ModulinoPacketStatus::Valid;
    int16_t rawPos = 0;
    int16_t delta = 0;
    uint8_t rawBtn = 0xFFU;
    uint8_t stableBtn = 0U;
    uint8_t pressEdge = 0U;
    uint8_t glitchFiltered = 0U;
    DisplayMode modeBefore = DisplayMode::NineGaze;
    DisplayMode modeAfter = DisplayMode::NineGaze;
    uint8_t gazeBefore = 0U;
    uint8_t gazeAfter = 0U;
    KnobDiagAction action = KnobDiagAction::None;
};

class KnobDiagRing {
public:
    void clear() {
        head_ = 0U;
        count_ = 0U;
        totalPushed_ = 0U;
        streamReadSeq_ = 0U;
        streamSkipped_ = 0U;
    }

    void push(const KnobDiagRecord &rec) {
        buf_[head_] = rec;
        head_ = (head_ + 1U) % KNOB_DIAG_RING_CAP;
        if (count_ < KNOB_DIAG_RING_CAP) {
            count_++;
        }
        totalPushed_++;
        if (totalPushed_ > count_) {
            const uint32_t oldestSeq = totalPushed_ - static_cast<uint32_t>(count_);
            if (streamReadSeq_ < oldestSeq) {
                streamSkipped_ += (oldestSeq - streamReadSeq_);
                streamReadSeq_ = oldestSeq;
            }
        }
    }

    size_t size() const { return count_; }
    uint32_t totalPushed() const { return totalPushed_; }
    uint32_t streamSkipped() const { return streamSkipped_; }

    const KnobDiagRecord &at(size_t logicalIdx) const {
        const size_t oldest = (head_ + KNOB_DIAG_RING_CAP - count_) % KNOB_DIAG_RING_CAP;
        const size_t slot = (oldest + (logicalIdx % count_)) % KNOB_DIAG_RING_CAP;
        return buf_[slot];
    }

    bool peekStreamPending(KnobDiagRecord &out) const {
        if (streamReadSeq_ >= totalPushed_ || count_ == 0U) {
            return false;
        }
        const uint32_t oldestSeq = totalPushed_ - static_cast<uint32_t>(count_);
        const uint32_t effectiveSeq = (streamReadSeq_ < oldestSeq) ? oldestSeq : streamReadSeq_;
        const size_t logicalIdx = static_cast<size_t>(effectiveSeq - oldestSeq);
        out = at(logicalIdx);
        return true;
    }

    void consumeStreamPending() {
        if (streamReadSeq_ < totalPushed_) {
            const uint32_t oldestSeq = (totalPushed_ > count_)
                                           ? (totalPushed_ - static_cast<uint32_t>(count_))
                                           : 0U;
            if (streamReadSeq_ < oldestSeq) {
                streamReadSeq_ = oldestSeq;
            }
            streamReadSeq_++;
        }
    }

    bool popStreamPending(KnobDiagRecord &out) {
        if (!peekStreamPending(out)) {
            return false;
        }
        consumeStreamPending();
        return true;
    }

private:
    KnobDiagRecord buf_[KNOB_DIAG_RING_CAP]{};
    size_t head_ = 0U;
    size_t count_ = 0U;
    uint32_t totalPushed_ = 0U;
    uint32_t streamReadSeq_ = 0U;
    uint32_t streamSkipped_ = 0U;
};

inline const char *pktStatusName(ModulinoPacketStatus st) {
    switch (st) {
        case ModulinoPacketStatus::Valid:         return "ok";
        case ModulinoPacketStatus::ShortRead:     return "short";
        case ModulinoPacketStatus::BadPinstrap:   return "bad_pinstrap";
        case ModulinoPacketStatus::InvalidButton: return "bad_btn";
    }
    return "unknown";
}

inline const char *diagActionName(KnobDiagAction act) {
    switch (act) {
        case KnobDiagAction::None:            return "none";
        case KnobDiagAction::ProbeFail:       return "probe_fail";
        case KnobDiagAction::Connected:       return "connected";
        case KnobDiagAction::Reconnected:     return "reconnected";
        case KnobDiagAction::SampleError:     return "sample_err";
        case KnobDiagAction::Disconnected:    return "disconnected";
        case KnobDiagAction::GlitchFiltered:  return "glitch_filtered";
        case KnobDiagAction::GazeStep:        return "gaze_step";
        case KnobDiagAction::ExitProvAndStep: return "exit_prov_step";
        case KnobDiagAction::ToggleProvOpen:  return "toggle_prov_open";
        case KnobDiagAction::ToggleProvClose: return "toggle_prov_close";
        case KnobDiagAction::TouchGaze:       return "touch_gaze";
        case KnobDiagAction::TouchProvOpen:   return "touch_prov_open";
        case KnobDiagAction::TouchProvClose:  return "touch_prov_close";
        case KnobDiagAction::SynKnob:         return "syn_knob";
        case KnobDiagAction::SynTouch:        return "syn_touch";
        case KnobDiagAction::SynProv:         return "syn_prov";
        case KnobDiagAction::Snap:            return "snap";
    }
    return "unknown";
}

inline const char *modeName(DisplayMode m) {
    return (m == DisplayMode::Provenance) ? "prov" : "eye";
}

inline size_t formatDiagRecordLine(
    char *dst,
    size_t dstCap,
    const char *tag,
    const KnobDiagRecord &r) {
    if (dst == nullptr || dstCap < 2U) {
        return 0U;
    }
    const char *safeTag = (tag != nullptr) ? tag : "WS7_DIAG";
    const int n = std::snprintf(
        dst,
        dstCap,
        "%s ts_ms=%lu src=%s action=%s addr=0x%02X raw=%02X,%02X,%02X,%02X/%u pkt=%s "
        "pos=%d delta=%d raw_btn=%u stable_btn=%u edge=%u glitch=%u mode=%s->%s gaze=%u->%u\n",
        safeTag,
        static_cast<unsigned long>(r.tsMs),
        r.isPhysical ? "hw" : "syn",
        diagActionName(r.action),
        static_cast<unsigned>(r.addr),
        static_cast<unsigned>(r.raw[0]),
        static_cast<unsigned>(r.raw[1]),
        static_cast<unsigned>(r.raw[2]),
        static_cast<unsigned>(r.raw[3]),
        static_cast<unsigned>(r.rawLen),
        pktStatusName(r.pktStatus),
        static_cast<int>(r.rawPos),
        static_cast<int>(r.delta),
        static_cast<unsigned>(r.rawBtn),
        static_cast<unsigned>(r.stableBtn),
        static_cast<unsigned>(r.pressEdge),
        static_cast<unsigned>(r.glitchFiltered),
        modeName(r.modeBefore),
        modeName(r.modeAfter),
        static_cast<unsigned>(r.gazeBefore),
        static_cast<unsigned>(r.gazeAfter));
    if (n <= 0) {
        dst[0] = '\0';
        return 0U;
    }
    if (static_cast<size_t>(n) >= dstCap) {
        dst[dstCap - 2U] = '\n';
        dst[dstCap - 1U] = '\0';
        return dstCap - 1U;
    }
    return static_cast<size_t>(n);
}

template <typename AvailFn, typename WriteFn>
inline size_t drainDiagRingNonBlocking(
    KnobDiagRing &ring,
    const char *tag,
    size_t maxLines,
    AvailFn &&availFn,
    WriteFn &&writeFn,
    uint32_t &outDeferred) {
    size_t emitted = 0U;
    char line[KNOB_DIAG_LINE_BUF_BYTES]{};
    while (emitted < maxLines) {
        KnobDiagRecord rec{};
        if (!ring.peekStreamPending(rec)) {
            break;
        }
        const size_t len = formatDiagRecordLine(line, sizeof(line), tag, rec);
        if (len == 0U) {
            ring.consumeStreamPending();
            continue;
        }
        if (availFn() < len) {
            outDeferred++;
            break;
        }
        writeFn(reinterpret_cast<const uint8_t *>(line), len);
        ring.consumeStreamPending();
        emitted++;
    }
    return emitted;
}

} // namespace ws7_delsarte
