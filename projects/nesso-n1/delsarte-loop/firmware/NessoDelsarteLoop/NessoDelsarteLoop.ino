/**
 * OpenToy — Arduino Nesso N1 + Modulino Knob Delsarte Smooth-Gaze Giant Eye (v2.3.0)
 *
 * Target:  Arduino Nesso N1 (TPX00227, ESP32-C6, 16 MB flash, 240x135 RGB565 IPS TFT)
 * Board:   esp32:esp32:arduino_nesso_n1:PartitionScheme=app3M_fat9M_16MB
 * Artwork: EXACTLY ONE giant stationary 1886 eyeball rim-to-rim, EXACTLY NINE approved anchor
 *          keyframes (0..8) on the canonical 10-step clockwise timeline [4,1,2,5,8,7,6,3,0,1],
 *          with prompt saccadic manual motion (120 ms easeOutCubic) and calm idle autoplay
 *          (480 ms easeInOutCubic + 1720 ms hold) inside the fixed sclera aperture mask.
 *
 * Preserved Verified Hardware Practices:
 * - NXP UM10204 §3.1.16 9-clock SYS_I2C bus recovery on boot if SDA (GPIO10) is stuck LOW.
 * - Unified 100 kHz I2C on M5.In_I2C across FT5x06 touch (0x38) and Modulino Knob (0x3A, alt 0x3B).
 * - Strict read-only 4-byte Modulino Knob I2C packet (pinstrap, pos_lo, pos_hi, pressed); zero config writes.
 * - FIFO SPI display workaround (dma_channel = 0), rotation = 1 (240x135), touch bus_shared = false.
 * - Explicit FT5x06 read + M5.Display.convertRawXY(&pt, 1); failed I2C releases touch immediately.
 * - PI4IO BtnA/BtnB boot-prime + 300 ms settle guard. Non-blocking serial diagnostics.
 */

#include <Arduino.h>
#include <M5Unified.h>
#include <cstdarg>
#include <cstdio>
#include <esp_ota_ops.h>

#include "OtaPolicy.h"
#include "Esp32HttpsOtaAdapter.h"
#include "NessoDelsarteLogic.h"
#include "NessoOtaBridge.h"
#include "nesso_delsarte_pack.h"

SET_LOOP_TASK_STACK_SIZE(16 * 1024);

namespace {

constexpr const char *APP_NAME = "OpenToy Nesso N1 Delsarte Smooth-Gaze";
constexpr const char *APP_VERSION = "2.4.0-ota-rc1";
constexpr const char *APP_DATE = "2026-12-11";
constexpr uint32_t KNOB_I2C_FREQ = 100000U;
constexpr uint32_t TOUCH_I2C_FREQ = 100000U;
constexpr uint8_t TOUCH_I2C_ADDR = 0x38;
constexpr uint32_t TOUCH_POLL_INTERVAL_MS = 10U;
constexpr uint32_t KNOB_POLL_INTERVAL_MS = 10U;

using namespace nesso_delsarte;

M5Canvas frameSprite(&M5.Display);
uint8_t dirtyGrayBuf[NESSO_SCLERA_PIXELS];
uint16_t dirtyRgb565Buf[NESSO_SCLERA_PIXELS];
Controller ctrl;
KnobTracker knob;

bool boardReady = false;
bool touchInitialized = false;
uint32_t bootReadyMs = 0;

opentoy_ota::Esp32SlotInfo s_slots{};
opentoy_ota::OtaSessionPolicy s_otaPolicy{};
opentoy_ota::WifiProvisionState s_wifi{};
NessoRuntimeHealthSnapshot s_healthSnap{};
opentoy_ota::BoardHealthAdapter s_healthAdapter = makeNessoBoardHealthAdapter(&s_healthSnap);
const opentoy_ota::TlsTrustConfig s_tlsTrust{
    NESSO_TLS_ROOT_CA_PEM,
    NESSO_TLS_CRT_BUNDLE,
    NESSO_TLS_CRT_BUNDLE_SIZE,
};
uint32_t lastKnobReadMs = 0;
uint32_t lastKnobProbeMs = 0;
uint32_t lastTouchPollMs = 0;

uint32_t touchSamples = 0;
uint32_t touchErrors = 0;
uint32_t touchEvents = 0;
uint32_t touchI2cLastUs = 0;
uint32_t touchI2cSumUs = 0;
uint32_t touchI2cMaxUs = 0;
uint32_t touchPollGapMs = 0;
int lastTouchX = -1;
int lastTouchY = -1;

uint32_t knobI2cLastUs = 0;
uint32_t knobI2cSumUs = 0;
uint32_t knobI2cMaxUs = 0;
uint32_t knobPollGapMs = 0;

uint32_t fullFramesDrawn = 0;
uint32_t dirtyFramesDrawn = 0;
uint32_t lastFullDrawUs = 0;
uint32_t lastDirtyDrawUs = 0;
uint32_t dirtyDrawSumUs = 0;
uint32_t dirtyDrawMaxUs = 0;

bool inputLatencyArmed = false;
uint32_t inputCaptureUs = 0;
uint32_t firstDrawLastUs = 0;
uint32_t firstDrawSumUs = 0;
uint32_t firstDrawMaxUs = 0;
uint32_t firstDrawCount = 0;
uint32_t lastAnimTotalMs = 0;
uint32_t serialDrops = 0;

char serialLine[256]{};
size_t serialLen = 0;

void refreshHealthSnapshot() {
    s_healthSnap.boardDetected = boardReady;
    s_healthSnap.displayGeometryOk =
        boardReady && (M5.Display.width() == NESSO_EXPECTED_W) && (M5.Display.height() == NESSO_EXPECTED_H);
    s_healthSnap.spriteAllocated = boardReady && (frameSprite.getBuffer() != nullptr);
    s_healthSnap.fullFramesDrawn = fullFramesDrawn;
    s_healthSnap.touchInitialized = touchInitialized;
    s_healthSnap.touchSamples = touchSamples;
    s_healthSnap.touchErrors = touchErrors;
    s_healthSnap.otaSubsystemReady = (s_slots.runningOffset != 0U) && (WiFi.getMode() == WIFI_MODE_NULL || WiFi.getMode() == WIFI_STA);
    s_healthSnap.knobConnected = knob.connected();
    s_healthSnap.knobErrors = knob.totalErrors();
}

const char *modeName(DisplayMode m) {
    switch (m) {
        case DisplayMode::NineGaze:   return "smooth_gaze";
        case DisplayMode::Provenance: return "provenance";
        default:                      return "unknown";
    }
}

const char *curveName(MotionCurve c) {
    return (c == MotionCurve::Saccade) ? "saccade" : "calm";
}

// Non-blocking event logger: never stalls display/input loop if no USB-CDC reader is draining TX.
void logEvent(const char *fmt, ...) {
    if (Serial.availableForWrite() < 192) {
        serialDrops++;
        return;
    }
    char buf[256];
    va_list args;
    va_start(args, fmt);
    const int n = vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    if (n > 0) {
        const size_t len = (static_cast<size_t>(n) < sizeof(buf)) ? static_cast<size_t>(n) : (sizeof(buf) - 1U);
        Serial.write(reinterpret_cast<const uint8_t *>(buf), len);
    }
}

void armInputLatency(uint32_t captureUs) {
    inputCaptureUs = captureUs;
    inputLatencyArmed = true;
}

bool readModulinoKnob(uint8_t addr, int16_t &pos, bool &pressed, uint8_t &pinstrap, uint32_t &i2cUs) {
    uint8_t raw[4]{};
    const uint32_t t0 = micros();
    if (!M5.In_I2C.start(addr, true, KNOB_I2C_FREQ)) {
        i2cUs = micros() - t0;
        return false;
    }
    const bool ok = M5.In_I2C.read(raw, sizeof(raw), true);
    M5.In_I2C.stop();
    i2cUs = micros() - t0;
    if (!ok) {
        return false;
    }
    pinstrap = raw[0];
    pos = static_cast<int16_t>(static_cast<uint16_t>(raw[1]) | (static_cast<uint16_t>(raw[2]) << 8));
    pressed = (raw[3] != 0);
    return true;
}

bool probeModulinoKnob() {
    static constexpr uint8_t kAddrs[2] = {MODULINO_KNOB_ADDR_PRIMARY, MODULINO_KNOB_ADDR_ALT};
    for (uint8_t addr : kAddrs) {
        int16_t pos = 0;
        bool pressed = false;
        uint8_t pinstrap = 0;
        uint32_t i2cUs = 0;
        if (readModulinoKnob(addr, pos, pressed, pinstrap, i2cUs)) {
            knobI2cLastUs = i2cUs;
            knobI2cSumUs += i2cUs;
            if (i2cUs > knobI2cMaxUs) knobI2cMaxUs = i2cUs;
            const KnobEvent ev = knob.onProbeConnected(addr, pos, pressed, pinstrap);
            logEvent("event=knob_%s kind=modulino_knob addr=0x%02x pinstrap=0x%02x pos=%d pressed=%d i2c_us=%lu reconnects=%lu\n",
                     ev.reconnected ? "reconnected" : "detected",
                     addr,
                     pinstrap,
                     pos,
                     pressed ? 1 : 0,
                     static_cast<unsigned long>(i2cUs),
                     static_cast<unsigned long>(knob.reconnects()));
            return true;
        }
    }
    return false;
}

void composeDirtyBuffer() {
    const int8_t anchor = ctrl.settledAnchor();
    const uint8_t *anchorCrop =
        (anchor >= 0 && anchor < NESSO_GAZE_COUNT) ? NESSO_ANCHOR_CROPS[anchor] : nullptr;

    composeScleraDirtyRectGray(
        dirtyGrayBuf,
        NESSO_BASE_FRAME,
        NESSO_ART_W,
        NESSO_SCLERA_X0,
        NESSO_SCLERA_Y0,
        NESSO_SCLERA_W,
        NESSO_SCLERA_H,
        NESSO_SCLERA_MASK_BITS,
        NESSO_IRIS_LUMA,
        NESSO_IRIS_W,
        NESSO_IRIS_H,
        anchorCrop,
        ctrl.currentPupilX16(),
        ctrl.currentPupilY16());

    for (size_t i = 0; i < NESSO_SCLERA_PIXELS; ++i) {
        dirtyRgb565Buf[i] = NESSO_ARCHIVAL_LUT[dirtyGrayBuf[i]];
    }
}

void recordFirstChangedDrawIfArmed() {
    if (!inputLatencyArmed) return;
    inputLatencyArmed = false;
    firstDrawLastUs = micros() - inputCaptureUs;
    firstDrawSumUs += firstDrawLastUs;
    if (firstDrawLastUs > firstDrawMaxUs) {
        firstDrawMaxUs = firstDrawLastUs;
    }
    firstDrawCount++;
}

void renderFullFrame() {
    if (!boardReady) return;
    const uint32_t t0 = micros();
    uint16_t *dst = static_cast<uint16_t *>(frameSprite.getBuffer());
    if (!dst) return;

    if (ctrl.mode() == DisplayMode::Provenance) {
        memcpy(dst, NESSO_PROVENANCE_RGB565, NESSO_GRAY_FRAME_BYTES * sizeof(uint16_t));
    } else {
        for (size_t i = 0; i < NESSO_GRAY_FRAME_BYTES; ++i) {
            dst[i] = NESSO_ARCHIVAL_LUT[NESSO_BASE_FRAME[i]];
        }
        composeDirtyBuffer();
        for (uint16_t ly = 0; ly < NESSO_SCLERA_H; ++ly) {
            uint16_t *rowDst = dst + static_cast<size_t>(NESSO_SCLERA_Y0 + ly) * NESSO_ART_W + NESSO_SCLERA_X0;
            memcpy(rowDst, dirtyRgb565Buf + static_cast<size_t>(ly) * NESSO_SCLERA_W, NESSO_SCLERA_W * sizeof(uint16_t));
        }
    }

    frameSprite.pushSprite(0, 0);
    lastFullDrawUs = micros() - t0;
    fullFramesDrawn++;
    recordFirstChangedDrawIfArmed();
}

void renderDirtySclera() {
    if (!boardReady) return;
    const uint32_t t0 = micros();
    composeDirtyBuffer();
    M5.Display.pushImage(
        NESSO_SCLERA_X0,
        NESSO_SCLERA_Y0,
        NESSO_SCLERA_W,
        NESSO_SCLERA_H,
        dirtyRgb565Buf);
    lastDirtyDrawUs = micros() - t0;
    dirtyFramesDrawn++;
    dirtyDrawSumUs += lastDirtyDrawUs;
    if (lastDirtyDrawUs > dirtyDrawMaxUs) {
        dirtyDrawMaxUs = lastDirtyDrawUs;
    }
    recordFirstChangedDrawIfArmed();
}

void printStatus() {
    const uint32_t now = millis();
    const esp_partition_t *running = esp_ota_get_running_partition();
    const uint32_t slotAddr = running ? running->address : 0U;
    const char *activeSlug = (ctrl.mode() == DisplayMode::Provenance)
                                 ? "provenance-240x135"
                                 : NESSO_GAZE_SLUGS[ctrl.gazeIndex()];
    const PointF p = ctrl.currentPupilPx();
    const uint32_t avgDirtyUs = (dirtyFramesDrawn > 0) ? (dirtyDrawSumUs / dirtyFramesDrawn) : 0U;
    const uint32_t avgKnobI2cUs = (knob.sampleCount() > 0) ? (knobI2cSumUs / knob.sampleCount()) : 0U;
    const uint32_t avgTouchI2cUs = (touchSamples > 0) ? (touchI2cSumUs / touchSamples) : 0U;
    const uint32_t avgFirstDrawUs = (firstDrawCount > 0) ? (firstDrawSumUs / firstDrawCount) : 0U;
    Serial.printf(
        "STATUS app=\"%s\" version=%s date=%s board=nesso_n1 rev=%s chip=%s layout=%s slot=0x%lx inactive=0x%lx "
        "dual_ota=%d pending_verify=%d rollback_verified=%d ota_stage=%u ota_trust=%s wifi_setup=1 %s "
        "display=%dx%d rot=%u "
        "mode=%s curve=%s step=%u/%u gaze=%u/9(%u,%u) slug=%s anim=%d settled=%d pupil=%.1f,%.1f "
        "hold_rem_ms=%lu paused=%d "
        "knob_conn=%d knob_addr=0x%02x knob_pinstrap=0x%02x knob_pos=%d knob_samples=%lu knob_turns=%lu "
        "knob_presses=%lu knob_errs=%lu knob_reconn=%lu knob_i2c_us=%lu/%lu/%lu knob_poll_ms=%lu "
        "touch_samples=%lu touch_errs=%lu touch_events=%lu touch_down=%d touch_suppressed=%d touch_xy=%d,%d "
        "touch_i2c_us=%lu/%lu/%lu touch_poll_ms=%lu "
        "full_frames=%lu dirty_frames=%lu full_us=%lu dirty_us=%lu dirty_avg_us=%lu dirty_max_us=%lu "
        "first_draw_us=%lu/%lu/%lu anim_ms=%lu serial_drops=%lu free_heap=%lu bat=%ld%% pack_sha256=%.16s\n",
        APP_NAME,
        APP_VERSION,
        APP_DATE,
        NESSO_BOARD_REV,
        NESSO_BOARD_CHIP,
        NESSO_LAYOUT_ID,
        static_cast<unsigned long>(slotAddr),
        static_cast<unsigned long>(s_slots.inactiveOffset),
        s_slots.dualSlotAvailable ? 1 : 0,
        s_slots.pendingVerify ? 1 : 0,
        s_slots.bootloaderRollbackVerified ? 1 : 0,
        static_cast<unsigned>(s_otaPolicy.stage()),
        NESSO_PRIVATE_ENROLLMENT_PRESENT ? "enrolled" : "unprovisioned",
        s_wifi.redactedSummary().c_str(),
        M5.Display.width(),
        M5.Display.height(),
        static_cast<unsigned>(DISPLAY_ROTATION),
        modeName(ctrl.mode()),
        curveName(ctrl.activeCurve()),
        static_cast<unsigned>(ctrl.timelineIndex() + 1),
        static_cast<unsigned>(TIMELINE_LENGTH),
        static_cast<unsigned>(ctrl.gazeIndex() + 1),
        static_cast<unsigned>(ctrl.gazeIndex() / GAZE_COLS),
        static_cast<unsigned>(ctrl.gazeIndex() % GAZE_COLS),
        activeSlug,
        ctrl.isAnimating() ? 1 : 0,
        static_cast<int>(ctrl.settledAnchor()),
        p.x,
        p.y,
        static_cast<unsigned long>(ctrl.manualHoldRemainingMs(now)),
        ctrl.manualPaused() ? 1 : 0,
        knob.connected() ? 1 : 0,
        knob.addr(),
        knob.pinstrap(),
        knob.lastPos(),
        static_cast<unsigned long>(knob.sampleCount()),
        static_cast<unsigned long>(knob.turnEvents()),
        static_cast<unsigned long>(knob.pressEvents()),
        static_cast<unsigned long>(knob.totalErrors()),
        static_cast<unsigned long>(knob.reconnects()),
        static_cast<unsigned long>(knobI2cLastUs),
        static_cast<unsigned long>(avgKnobI2cUs),
        static_cast<unsigned long>(knobI2cMaxUs),
        static_cast<unsigned long>(knobPollGapMs),
        static_cast<unsigned long>(touchSamples),
        static_cast<unsigned long>(touchErrors),
        static_cast<unsigned long>(touchEvents),
        ctrl.touchActive() ? 1 : 0,
        ctrl.touchSuppressed() ? 1 : 0,
        lastTouchX,
        lastTouchY,
        static_cast<unsigned long>(touchI2cLastUs),
        static_cast<unsigned long>(avgTouchI2cUs),
        static_cast<unsigned long>(touchI2cMaxUs),
        static_cast<unsigned long>(touchPollGapMs),
        static_cast<unsigned long>(fullFramesDrawn),
        static_cast<unsigned long>(dirtyFramesDrawn),
        static_cast<unsigned long>(lastFullDrawUs),
        static_cast<unsigned long>(lastDirtyDrawUs),
        static_cast<unsigned long>(avgDirtyUs),
        static_cast<unsigned long>(dirtyDrawMaxUs),
        static_cast<unsigned long>(firstDrawLastUs),
        static_cast<unsigned long>(avgFirstDrawUs),
        static_cast<unsigned long>(firstDrawMaxUs),
        static_cast<unsigned long>(lastAnimTotalMs),
        static_cast<unsigned long>(serialDrops),
        static_cast<unsigned long>(ESP.getFreeHeap()),
        static_cast<long>(M5.Power.getBatteryLevel()),
        NESSO_PACK_SHA256);
}

void pollTouch(uint32_t now) {
    const uint32_t gap = now - lastTouchPollMs;
    if (gap < TOUCH_POLL_INTERVAL_MS) return;
    if (lastTouchPollMs != 0U) touchPollGapMs = gap;
    lastTouchPollMs = now;

    uint8_t data[13]{};
    const uint32_t t0 = micros();
    bool ok = M5.In_I2C.readRegister(TOUCH_I2C_ADDR, 0x02, data, sizeof(data), TOUCH_I2C_FREQ);
    const uint32_t i2cUs = micros() - t0;
    touchI2cLastUs = i2cUs;
    touchI2cSumUs += i2cUs;
    if (i2cUs > touchI2cMaxUs) touchI2cMaxUs = i2cUs;

    bool touched = false;
    int tx = -1;
    int ty = -1;

    if (ok) {
        const unsigned count = data[0] & 0x0F;
        if (count > 2U) {
            ok = false;
        } else {
            for (unsigned i = 0; i < count; ++i) {
                const uint8_t *p = data + 1 + 6 * i;
                const unsigned evType = p[0] >> 6;
                if (evType == 1U || evType == 3U) continue;
                m5gfx::touch_point_t pt{};
                pt.x = ((p[0] & 0x0F) << 8) | p[1];
                pt.y = ((p[2] & 0x0F) << 8) | p[3];
                if (pt.x >= 135 || pt.y >= 240) continue;
                M5.Display.convertRawXY(&pt, 1);
                tx = pt.x;
                ty = pt.y;
                touched = true;
                break;
            }
        }
    }

    touchSamples++;
    if (!ok) {
        touchErrors++;
        lastTouchX = -1;
        lastTouchY = -1;
        ctrl.onTouchLost(now);
        return;
    }

    const bool wasDown = ctrl.touchActive();
    const uint8_t prevStep = ctrl.timelineIndex();
    if (touched) {
        lastTouchX = tx;
        lastTouchY = ty;
    }
    const uint32_t capUs = micros();
    const bool changed = ctrl.onTouch(touched, tx, ty, now);
    if (touched && !wasDown && !ctrl.touchSuppressed()) {
        touchEvents++;
    }
    if (changed) {
        if (ctrl.timelineIndex() != prevStep || ctrl.isAnimating() || ctrl.isProvenance()) {
            armInputLatency(capUs);
        }
        const PointF p = ctrl.currentPupilPx();
        logEvent("event=hw_touch mode=%s xy=%d,%d step=%u/%u gaze=%u/9 slug=%s anim=%d pupil=%.1f,%.1f\n",
                 modeName(ctrl.mode()),
                 tx,
                 ty,
                 static_cast<unsigned>(ctrl.timelineIndex() + 1),
                 static_cast<unsigned>(TIMELINE_LENGTH),
                 static_cast<unsigned>(ctrl.gazeIndex() + 1),
                 ctrl.isProvenance() ? "provenance" : NESSO_GAZE_SLUGS[ctrl.gazeIndex()],
                 ctrl.isAnimating() ? 1 : 0,
                 p.x,
                 p.y);
    }
}

void pollKnob(uint32_t now) {
    if (!knob.connected()) {
        if (now - lastKnobProbeMs >= KNOB_REPROBE_MS) {
            lastKnobProbeMs = now;
            probeModulinoKnob();
        }
        return;
    }

    const uint32_t gap = now - lastKnobReadMs;
    if (gap < KNOB_POLL_INTERVAL_MS) return;
    if (lastKnobReadMs != 0U) knobPollGapMs = gap;
    lastKnobReadMs = now;

    int16_t pos = 0;
    bool pressed = false;
    uint8_t pinstrap = 0;
    uint32_t i2cUs = 0;
    if (!readModulinoKnob(knob.addr(), pos, pressed, pinstrap, i2cUs)) {
        const KnobEvent ev = knob.onSampleFailure();
        if (ev.disconnected) {
            logEvent("event=knob_disconnected errs=%lu reprobe_ms=%lu\n",
                     static_cast<unsigned long>(knob.totalErrors()),
                     static_cast<unsigned long>(KNOB_REPROBE_MS));
            lastKnobProbeMs = now;
        }
        return;
    }

    knobI2cLastUs = i2cUs;
    knobI2cSumUs += i2cUs;
    if (i2cUs > knobI2cMaxUs) knobI2cMaxUs = i2cUs;

    const uint32_t capUs = micros();
    const KnobEvent ev = knob.onSampleSuccess(pos, pressed, pinstrap);
    if (ev.delta != 0) {
        if (ctrl.onKnobDelta(ev.delta, now)) {
            armInputLatency(capUs);
            const PointF p = ctrl.currentPupilPx();
            logEvent("event=hw_knob_scrub delta=%d raw_pos=%d step=%u/%u gaze=%u/9 slug=%s anim=%d touch_suppressed=%d pupil=%.1f,%.1f\n",
                     static_cast<int>(ev.delta),
                     static_cast<int>(pos),
                     static_cast<unsigned>(ctrl.timelineIndex() + 1),
                     static_cast<unsigned>(TIMELINE_LENGTH),
                     static_cast<unsigned>(ctrl.gazeIndex() + 1),
                     NESSO_GAZE_SLUGS[ctrl.gazeIndex()],
                     ctrl.isAnimating() ? 1 : 0,
                     ctrl.touchSuppressed() ? 1 : 0,
                     p.x,
                     p.y);
        }
    }
    if (ev.pressEdge) {
        armInputLatency(capUs);
        ctrl.onToggleProvenance(now);
        logEvent("event=hw_knob_press mode=%s step=%u/%u\n",
                 modeName(ctrl.mode()),
                 static_cast<unsigned>(ctrl.timelineIndex() + 1),
                 static_cast<unsigned>(TIMELINE_LENGTH));
    }
}

void pollButtons(uint32_t now) {
    M5.update();
    if (now - bootReadyMs < 300U) {
        return;
    }
    if (M5.BtnA.wasPressed()) {
        armInputLatency(micros());
        if (ctrl.onBtnA(now)) {
            logEvent("event=hw_btnA mode=%s step=%u/%u gaze=%u/9\n",
                     modeName(ctrl.mode()),
                     static_cast<unsigned>(ctrl.timelineIndex() + 1),
                     static_cast<unsigned>(TIMELINE_LENGTH),
                     static_cast<unsigned>(ctrl.gazeIndex() + 1));
        }
    }
    if (M5.BtnB.wasPressed()) {
        armInputLatency(micros());
        ctrl.onToggleProvenance(now);
        logEvent("event=hw_btnB mode=%s step=%u/%u\n",
                 modeName(ctrl.mode()),
                 static_cast<unsigned>(ctrl.timelineIndex() + 1),
                 static_cast<unsigned>(TIMELINE_LENGTH));
    }
}

void handleSerialCommand(const char *cmd, uint32_t now) {
    if (strcmp(cmd, "?") == 0 || strcmp(cmd, "status") == 0) {
        printStatus();
    } else if (strncmp(cmd, "knob ", 5) == 0) {
        const int delta = atoi(cmd + 5);
        armInputLatency(micros());
        const bool ok = ctrl.onKnobDelta(delta, now);
        const PointF p = ctrl.currentPupilPx();
        Serial.printf("event=synthetic_knob ok=%d delta=%d mode=%s step=%u/%u gaze=%u/9 slug=%s anim=%d touch_suppressed=%d pupil=%.1f,%.1f\n",
                      ok ? 1 : 0,
                      delta, modeName(ctrl.mode()),
                      static_cast<unsigned>(ctrl.timelineIndex() + 1),
                      static_cast<unsigned>(TIMELINE_LENGTH),
                      static_cast<unsigned>(ctrl.gazeIndex() + 1),
                      NESSO_GAZE_SLUGS[ctrl.gazeIndex()],
                      ctrl.isAnimating() ? 1 : 0,
                      ctrl.touchSuppressed() ? 1 : 0,
                      p.x, p.y);
    } else if (strcmp(cmd, "press") == 0 || strcmp(cmd, "prov") == 0) {
        armInputLatency(micros());
        ctrl.onToggleProvenance(now);
        Serial.printf("event=synthetic_provenance mode=%s step=%u/%u gaze=%u/9\n",
                      modeName(ctrl.mode()),
                      static_cast<unsigned>(ctrl.timelineIndex() + 1),
                      static_cast<unsigned>(TIMELINE_LENGTH),
                      static_cast<unsigned>(ctrl.gazeIndex() + 1));
    } else if (strncmp(cmd, "touch ", 6) == 0) {
        int x = 120, y = 67;
        if (sscanf(cmd + 6, "%d %d", &x, &y) == 2) {
            const uint32_t capUs = micros();
            const bool ch = ctrl.onTouch(true, x, y, now);
            if (ch) armInputLatency(capUs);
            const PointF p = ctrl.currentPupilPx();
            Serial.printf("event=synthetic_touch changed=%d xy=%d,%d mode=%s step=%u/%u gaze=%u/9 slug=%s anim=%d pupil=%.1f,%.1f\n",
                          ch ? 1 : 0,
                          x, y, modeName(ctrl.mode()),
                          static_cast<unsigned>(ctrl.timelineIndex() + 1),
                          static_cast<unsigned>(TIMELINE_LENGTH),
                          static_cast<unsigned>(ctrl.gazeIndex() + 1),
                          NESSO_GAZE_SLUGS[ctrl.gazeIndex()],
                          ctrl.isAnimating() ? 1 : 0,
                          p.x, p.y);
        }
    } else if (strcmp(cmd, "release") == 0) {
        ctrl.onTouch(false, -1, -1, now);
        Serial.printf("event=synthetic_release mode=%s step=%u/%u hold_rem_ms=%lu touch_suppressed=%d\n",
                      modeName(ctrl.mode()),
                      static_cast<unsigned>(ctrl.timelineIndex() + 1),
                      static_cast<unsigned>(TIMELINE_LENGTH),
                      static_cast<unsigned long>(ctrl.manualHoldRemainingMs(now)),
                      ctrl.touchSuppressed() ? 1 : 0);
    } else if (strcmp(cmd, "btnA") == 0) {
        armInputLatency(micros());
        ctrl.onBtnA(now);
        Serial.printf("event=synthetic_btnA mode=%s step=%u/%u gaze=%u/9\n",
                      modeName(ctrl.mode()),
                      static_cast<unsigned>(ctrl.timelineIndex() + 1),
                      static_cast<unsigned>(TIMELINE_LENGTH),
                      static_cast<unsigned>(ctrl.gazeIndex() + 1));
    } else if (strcmp(cmd, "btnB") == 0) {
        armInputLatency(micros());
        ctrl.onToggleProvenance(now);
        Serial.printf("event=synthetic_btnB mode=%s\n", modeName(ctrl.mode()));
    } else if (strcmp(cmd, "pause") == 0) {
        ctrl.setManualPaused(!ctrl.manualPaused(), now);
        Serial.printf("event=synthetic_pause paused=%d\n", ctrl.manualPaused() ? 1 : 0);
    } else if (strcmp(cmd, "OT_WIFI_OPEN") == 0) {
        s_wifi.openSetupWindow(now);
        Serial.println(s_wifi.lastAck.c_str());
    } else if (opentoy_ota::WifiProvisionState::isWifiCommandLine(cmd)) {
        s_wifi.applySerialProvisionLine(cmd, now);
        Serial.println(s_wifi.lastAck.c_str());
    } else if (strncmp(cmd, "OT_OTA_PULL ", 12) == 0) {
        if (!NESSO_PRIVATE_ENROLLMENT_PRESENT) {
            Serial.println("ERR OT_OTA_REJECTED reason=unprovisioned_trust_enrollment");
        } else if (!s_wifi.credentialsLoaded) {
            Serial.println("ERR OT_OTA_REJECTED reason=no_wifi_creds");
        } else {
            const char *url = cmd + 12;
            const opentoy_ota::OtaRejectReason rc = opentoy_ota::pullSignedManifestAndFirmware(
                s_otaPolicy,
                url,
                NESSO_TRUSTED_KEYS,
                NESSO_TRUST_KEY_COUNT,
                s_wifi.ssid,
                s_wifi.passphrase,
                s_tlsTrust);
            WiFi.mode(WIFI_OFF);
            if (rc == opentoy_ota::OtaRejectReason::None) {
                Serial.println("OK OT_OTA_STAGED_REBOOT_READY");
                ESP.restart();
            } else {
                Serial.printf("ERR OT_OTA_REJECTED code=%u\n", static_cast<unsigned>(rc));
            }
        }
    }
}

void pollSerial(uint32_t now) {
    while (Serial.available() > 0) {
        const char ch = static_cast<char>(Serial.read());
        if (ch == '\r' || ch == '\n' || ch == ';') {
            if (serialLen > 0) {
                serialLine[serialLen] = '\0';
                handleSerialCommand(serialLine, now);
                serialLen = 0;
            }
        } else if (serialLen + 1 < sizeof(serialLine)) {
            serialLine[serialLen++] = ch;
        }
    }
}

bool recoverSysI2cIfStuck() {
    constexpr int PIN_SYS_SCL = 8;
    constexpr int PIN_SYS_SDA = 10;
    pinMode(PIN_SYS_SDA, INPUT_PULLUP);
    pinMode(PIN_SYS_SCL, INPUT_PULLUP);
    delayMicroseconds(20);
    if (digitalRead(PIN_SYS_SDA) == HIGH) {
        pinMode(PIN_SYS_SDA, INPUT);
        pinMode(PIN_SYS_SCL, INPUT);
        return false;
    }

    pinMode(PIN_SYS_SCL, OUTPUT_OPEN_DRAIN);
    digitalWrite(PIN_SYS_SCL, HIGH);
    for (int i = 0; i < 9 && digitalRead(PIN_SYS_SDA) == LOW; ++i) {
        digitalWrite(PIN_SYS_SCL, LOW);
        delayMicroseconds(10);
        digitalWrite(PIN_SYS_SCL, HIGH);
        delayMicroseconds(10);
    }
    pinMode(PIN_SYS_SDA, OUTPUT_OPEN_DRAIN);
    digitalWrite(PIN_SYS_SDA, LOW);
    delayMicroseconds(10);
    digitalWrite(PIN_SYS_SCL, HIGH);
    delayMicroseconds(10);
    digitalWrite(PIN_SYS_SDA, HIGH);
    delayMicroseconds(10);

    pinMode(PIN_SYS_SDA, INPUT);
    pinMode(PIN_SYS_SCL, INPUT);
    return true;
}

} // namespace

void setup() {
    Serial.setTxBufferSize(2048);
    Serial.begin(115200);
    delay(250);

    // Keep radio OFF at boot and enter pending-verify tracking BEFORE display/peripheral checks
    // so a failing OTA candidate still hits watchdog rollback instead of hanging silently.
    WiFi.mode(WIFI_OFF);
    s_slots = opentoy_ota::inspectEsp32Slots(NESSO_BOOTLOADER_ROLLBACK_ENROLLED);
    s_otaPolicy = opentoy_ota::OtaSessionPolicy(
        makeNessoDeviceTargetSpec(
            s_slots.runningOffset,
            s_slots.inactiveOffset,
            s_slots.inactiveSize,
            s_slots.bootloaderRollbackVerified));
    if (s_slots.pendingVerify) {
        s_otaPolicy.enterPendingBootVerification(millis());
    }

    Serial.println();
    Serial.println("=== OpenToy Nesso N1 Delsarte Smooth-Gaze ===");
    Serial.printf(
        "app=\"%s\" version=%s date=%s gazes=%u timeline_len=%u manual_ms=%lu auto_ms=%lu "
        "sclera=%ux%u@%u,%u iris=%ux%u pack_bytes=%lu pack_sha256=%.16s\n",
        APP_NAME, APP_VERSION, APP_DATE,
        static_cast<unsigned>(GAZE_COUNT),
        static_cast<unsigned>(TIMELINE_LENGTH),
        static_cast<unsigned long>(MANUAL_TRANSITION_MS),
        static_cast<unsigned long>(AUTO_TRANSITION_MS),
        static_cast<unsigned>(NESSO_SCLERA_W),
        static_cast<unsigned>(NESSO_SCLERA_H),
        static_cast<unsigned>(NESSO_SCLERA_X0),
        static_cast<unsigned>(NESSO_SCLERA_Y0),
        static_cast<unsigned>(NESSO_IRIS_W),
        static_cast<unsigned>(NESSO_IRIS_H),
        static_cast<unsigned long>(NESSO_PACK_TOTAL_BYTES),
        NESSO_PACK_SHA256);

    const bool i2cRecovered = recoverSysI2cIfStuck();
    pinMode(18, INPUT_PULLUP);
    pinMode(8, INPUT);
    pinMode(10, INPUT);
    delayMicroseconds(20);
    Serial.printf("pre_m5 i2c_recovered=%d gpio18=%d gpio8_scl=%d gpio10_sda=%d\n",
                  i2cRecovered ? 1 : 0,
                  digitalRead(18),
                  digitalRead(8),
                  digitalRead(10));

    auto cfg = M5.config();
    cfg.internal_imu = false;
    cfg.internal_spk = false;
    cfg.internal_mic = false;
    M5.begin(cfg);

    if (M5.getBoard() != m5::board_t::board_ArduinoNessoN1) {
        delay(120);
        M5.begin(cfg);
    }

    if (M5.getBoard() != m5::board_t::board_ArduinoNessoN1) {
        Serial.printf("ERR board_mismatch board=%d\n", static_cast<int>(M5.getBoard()));
        return;
    }

    auto *bus = static_cast<lgfx::Bus_SPI *>(M5.Display.panel()->bus());
    auto busCfg = bus->config();
    busCfg.dma_channel = 0;
    bus->config(busCfg);

    M5.Display.setRotation(DISPLAY_ROTATION);
    M5.Display.setBrightness(195);
    M5.Display.setSwapBytes(true);

    if (auto *touch = M5.Display.touch()) {
        auto tCfg = touch->config();
        tCfg.bus_shared = false;
        tCfg.freq = TOUCH_I2C_FREQ;
        touch->config(tCfg);
        touchInitialized = true;
    }

    if (M5.Display.width() != SCREEN_W || M5.Display.height() != SCREEN_H) {
        Serial.printf("ERR geometry w=%d h=%d\n", M5.Display.width(), M5.Display.height());
        return;
    }

    frameSprite.setColorDepth(16);
    frameSprite.setSwapBytes(true);
    if (!frameSprite.createSprite(SCREEN_W, SCREEN_H)) {
        Serial.println("ERR sprite_alloc");
        return;
    }

    boardReady = true;
    delay(40);
    M5.update();
    M5.update();
    bootReadyMs = millis();
    ctrl = Controller(NESSO_ANCHOR_X16, NESSO_ANCHOR_Y16, bootReadyMs);

    if (!probeModulinoKnob()) {
        Serial.println("event=knob_absent (touch/BtnA/BtnB/autoplay active; re-probing 0x3A/0x3B every 2s)");
    }

    if (ctrl.consumeRenderRequest(bootReadyMs) != RenderRequest::None) {
        renderFullFrame();
    }
    refreshHealthSnapshot();
    printStatus();
}

void loop() {
    const uint32_t now = millis();
    if (boardReady) {
        pollTouch(now);
        pollKnob(now);
        pollButtons(now);
        const bool wasAnim = ctrl.isAnimating();
        const uint32_t prevAnimStart = ctrl.animStartMs();
        if (ctrl.tick(now)) {
            const PointF p = ctrl.currentPupilPx();
            logEvent("event=auto_glide_start step=%u/%u gaze=%u/9(%u,%u) slug=%s from=%.1f,%.1f\n",
                     static_cast<unsigned>(ctrl.timelineIndex() + 1),
                     static_cast<unsigned>(TIMELINE_LENGTH),
                     static_cast<unsigned>(ctrl.gazeIndex() + 1),
                     static_cast<unsigned>(ctrl.gazeIndex() / GAZE_COLS),
                     static_cast<unsigned>(ctrl.gazeIndex() % GAZE_COLS),
                     NESSO_GAZE_SLUGS[ctrl.gazeIndex()],
                     p.x, p.y);
        }
        const RenderRequest req = ctrl.consumeRenderRequest(now);
        if (req == RenderRequest::FullFrame) {
            renderFullFrame();
        } else if (req == RenderRequest::DirtySclera) {
            renderDirtySclera();
        }
        if (wasAnim && !ctrl.isAnimating() && ctrl.settledAnchor() >= 0) {
            lastAnimTotalMs = now - prevAnimStart;
            const PointF p = ctrl.currentPupilPx();
            logEvent("event=anchor_settled curve=%s step=%u/%u gaze=%u/9 slug=%s pupil=%.1f,%.1f anim_ms=%lu first_draw_us=%lu dirty_frames=%lu last_dirty_us=%lu\n",
                     curveName(ctrl.activeCurve()),
                     static_cast<unsigned>(ctrl.timelineIndex() + 1),
                     static_cast<unsigned>(TIMELINE_LENGTH),
                     static_cast<unsigned>(ctrl.gazeIndex() + 1),
                     NESSO_GAZE_SLUGS[ctrl.gazeIndex()],
                     p.x, p.y,
                     static_cast<unsigned long>(lastAnimTotalMs),
                     static_cast<unsigned long>(firstDrawLastUs),
                     static_cast<unsigned long>(dirtyFramesDrawn),
                     static_cast<unsigned long>(lastDirtyDrawUs));
        }
    }
    if (s_otaPolicy.pendingBootVerify()) {
        refreshHealthSnapshot();
        const opentoy_ota::OtaStage st = s_otaPolicy.tickHealth(now, opentoy_ota::sampleBoardHealth(s_healthAdapter));
        if (st == opentoy_ota::OtaStage::Confirmed) {
            opentoy_ota::confirmCandidateOrRollback(s_healthAdapter, false);
        } else if (st == opentoy_ota::OtaStage::RolledBack) {
            opentoy_ota::confirmCandidateOrRollback(s_healthAdapter, true);
        }
    }
    pollSerial(now);
    delay((ctrl.isAnimating() || ctrl.touchActive()) ? 1 : 4);
}
