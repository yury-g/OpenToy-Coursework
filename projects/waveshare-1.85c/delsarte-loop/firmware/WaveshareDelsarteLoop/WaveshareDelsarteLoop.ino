/**
 * OpenToy — Waveshare ESP32-S3-Touch-LCD-1.85C-BOX-EN Rev 2 Delsarte Smooth-Gaze Giant Eye (v1.0.0)
 *
 * Target:  Waveshare ESP32-S3-Touch-LCD-1.85C-BOX-EN Rev 2 (360x360 round ST77916 QSPI, CST816 touch)
 * FQBN:    esp32:esp32:esp32s3:FlashSize=16M,FlashMode=dio,PSRAM=opi,CDCOnBoot=cdc,USBMode=hwcdc,PartitionScheme=app3M_fat9M_16MB
 * Artwork: EXACTLY ONE giant stationary 1886 eyeball across the circular 360x360 viewport,
 *          EXACTLY NINE approved anchor keyframes (0..8) on the canonical 10-step clockwise timeline
 *          [4,1,2,5,8,7,6,3,0,1], with 120 ms saccadic manual motion and 480 ms calm idle autoplay.
 *
 * Hardware Boundaries & Safety:
 * - Audio, microphone, and wireless radios remain strictly OFF (speaker amp GPIO 15 held LOW).
 * - Zero UART (GPIO 43/44) activity; zero broad I2C bus scans; zero Modulino config/address writes.
 * - Shared 100 kHz I2C bus (GPIO 11 SDA / GPIO 10 SCL): TCA9554 (0x20), CST816 touch (0x15),
 *   and optional single J6 Arduino Modulino Knob (0x3A, alt 0x3B fallback) using strict 4-byte
 *   read-only packet + pinstrap check. Knob absence/fault never blocks touch or autoplay.
 * - ST77916 QSPI (40 MHz) fail-closed panel ID check (case2); dirty iris updates transfer ONLY
 *   the 60-row DMA strips overlapping sclera_bbox (~2 strips = ~4.5 ms).
 */

#include <Arduino.h>
#include <Wire.h>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <driver/spi_master.h>
#include <esp_heap_caps.h>
#include <esp_lcd_panel_io.h>
#include <esp_lcd_panel_ops.h>
#include <esp_ota_ops.h>

#include "PanelInit.h"
#include "RoundDelsarteLogic.h"
#include "round_delsarte_pack.h"

namespace {

constexpr const char *APP_NAME = "OpenToy Waveshare 1.85C Delsarte Smooth-Gaze";
constexpr const char *APP_VERSION = "1.0.0";
constexpr const char *APP_DATE = "2026-12-09";
constexpr int STRIP_ROWS = 60;
constexpr uint32_t I2C_BUS_FREQ = 100000U;
constexpr uint32_t TOUCH_POLL_INTERVAL_MS = 10U;
constexpr uint32_t KNOB_POLL_INTERVAL_MS = 10U;
constexpr int PIN_AMP_SHUTDOWN = 15;
constexpr int PIN_BACKLIGHT = 5;
constexpr int PIN_TOUCH_INT = 4;
constexpr int PIN_BAT_ADC = 8;

using namespace round_delsarte;

esp_lcd_panel_handle_t panel = nullptr;
esp_lcd_panel_io_handle_t panelIO = nullptr;
SemaphoreHandle_t transferDoneSem = nullptr;
uint16_t *stripBuf = nullptr;

uint8_t dirtyGrayBuf[ROUND_SCLERA_PIXELS];
Controller ctrl;
KnobTracker knob;

bool boardReady = false;
uint32_t lastTouchPollMs = 0;
uint32_t lastKnobReadMs = 0;
uint32_t lastKnobProbeMs = 0;
uint32_t lastBatteryMs = 0;
int batteryMv = -1;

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
uint32_t knobInvalidPinstrap = 0;

uint32_t displayTransfers = 0;
uint32_t displayErrors = 0;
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

char serialLine[64]{};
size_t serialLen = 0;

const char *modeName(DisplayMode m) {
    return (m == DisplayMode::Provenance) ? "provenance" : "smooth_gaze";
}

const char *curveName(MotionCurve c) {
    return (c == MotionCurve::Saccade) ? "saccade" : "calm";
}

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

void recordFirstChangedDrawIfArmed() {
    if (!inputLatencyArmed) return;
    inputLatencyArmed = false;
    firstDrawLastUs = micros() - inputCaptureUs;
    firstDrawSumUs += firstDrawLastUs;
    if (firstDrawLastUs > firstDrawMaxUs) firstDrawMaxUs = firstDrawLastUs;
    firstDrawCount++;
}

bool i2cReadReg(uint8_t address, uint8_t reg, uint8_t *data, size_t size) {
    Wire.beginTransmission(address);
    Wire.write(reg);
    if (Wire.endTransmission(true) != 0) return false;
    if (Wire.requestFrom(address, size) != size) {
        while (Wire.available()) Wire.read();
        return false;
    }
    for (size_t i = 0; i < size; ++i) data[i] = Wire.read();
    return true;
}

bool i2cWriteReg(uint8_t address, uint8_t reg, uint8_t value) {
    Wire.beginTransmission(address);
    Wire.write(reg);
    Wire.write(value);
    return Wire.endTransmission(true) == 0;
}

bool IRAM_ATTR onTransferDone(esp_lcd_panel_io_handle_t, esp_lcd_panel_io_event_data_t *, void *) {
    BaseType_t wake = pdFALSE;
    xSemaphoreGiveFromISR(transferDoneSem, &wake);
    return wake == pdTRUE;
}

bool pushStrip(int y, const uint16_t *pixels) {
    if (!boardReady || y < 0 || y + STRIP_ROWS > SCREEN_H) return false;
    if (esp_lcd_panel_draw_bitmap(panel, 0, y, SCREEN_W, y + STRIP_ROWS, pixels) != ESP_OK ||
        xSemaphoreTake(transferDoneSem, pdMS_TO_TICKS(80)) != pdTRUE) {
        displayErrors++;
        boardReady = false;
        digitalWrite(PIN_AMP_SHUTDOWN, LOW);
        return false;
    }
    displayTransfers++;
    return true;
}

int readBatteryMv() {
    uint32_t mv = 0;
    for (int i = 0; i < 4; ++i) mv += analogReadMilliVolts(PIN_BAT_ADC);
    mv = (mv * 3U) / 4U;
    return (mv >= 2500U && mv <= 4500U) ? static_cast<int>(mv) : -1;
}

bool boardBegin() {
    pinMode(PIN_AMP_SHUTDOWN, OUTPUT);
    digitalWrite(PIN_AMP_SHUTDOWN, LOW); // Speaker amp strictly OFF
    pinMode(PIN_BACKLIGHT, OUTPUT);
    digitalWrite(PIN_BACKLIGHT, LOW);

    Wire.begin(11, 10, I2C_BUS_FREQ);
    Wire.setTimeOut(12);

    // TCA9554 (0x20): preserve unrelated outputs; pulse touch/display reset bits 0..1
    uint8_t config = 0, output = 0;
    if (!i2cReadReg(0x20, 3, &config, 1) || !i2cReadReg(0x20, 1, &output, 1)) return false;
    if (!i2cWriteReg(0x20, 1, output & ~3U) || !i2cWriteReg(0x20, 3, config & ~3U)) return false;
    delay(10);
    if (!i2cWriteReg(0x20, 1, output | 3U)) return false;
    delay(120);

    pinMode(PIN_TOUCH_INT, INPUT_PULLUP);
    if (!i2cWriteReg(0x15, 0xFE, 0xFF)) return false; // Disable CST816 auto-sleep for bounded polling

    spi_bus_config_t bus{};
    bus.data0_io_num = 46;
    bus.data1_io_num = 45;
    bus.sclk_io_num = 40;
    bus.data2_io_num = 42;
    bus.data3_io_num = 41;
    bus.data4_io_num = bus.data5_io_num = bus.data6_io_num = bus.data7_io_num = -1;
    bus.max_transfer_sz = SCREEN_W * STRIP_ROWS * 2;
    bus.flags = SPICOMMON_BUSFLAG_MASTER;
    if (spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO) != ESP_OK) return false;

    esp_lcd_panel_io_spi_config_t io{};
    io.cs_gpio_num = 21;
    io.dc_gpio_num = -1;
    io.spi_mode = 0;
    io.pclk_hz = 5000000;
    io.trans_queue_depth = 1;
    io.lcd_cmd_bits = 32;
    io.lcd_param_bits = 8;
    io.flags.quad_mode = 1;
    if (esp_lcd_new_panel_io_spi(static_cast<esp_lcd_spi_bus_handle_t>(SPI2_HOST), &io, &panelIO) != ESP_OK) {
        return false;
    }
    uint8_t id[4]{};
    const esp_err_t idErr = esp_lcd_panel_io_rx_param(panelIO, 0x0b000400, id, sizeof(id));
    esp_lcd_panel_io_del(panelIO);
    panelIO = nullptr;
    if (idErr != ESP_OK || id[0] != 0 || id[1] != 2 || id[2] != 0x7F || id[3] != 0x7F) return false;

    transferDoneSem = xSemaphoreCreateBinary();
    stripBuf = static_cast<uint16_t *>(heap_caps_malloc(bus.max_transfer_sz, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL));
    if (!transferDoneSem || !stripBuf) return false;

    io.pclk_hz = 40000000;
    io.on_color_trans_done = onTransferDone;
    if (esp_lcd_new_panel_io_spi(static_cast<esp_lcd_spi_bus_handle_t>(SPI2_HOST), &io, &panelIO) != ESP_OK) {
        return false;
    }

    st77916_vendor_config_t vendor{};
    vendor.flags.use_qspi_interface = 1;
    vendor.init_cmds = vendor_specific_init_new;
    vendor.init_cmds_size = sizeof(vendor_specific_init_new) / sizeof(vendor_specific_init_new[0]);

    esp_lcd_panel_dev_config_t pc{};
    pc.reset_gpio_num = -1;
    pc.rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB;
    pc.bits_per_pixel = 16;
    pc.data_endian = LCD_RGB_DATA_ENDIAN_BIG;
    pc.vendor_config = &vendor;
    if (esp_lcd_new_panel_st77916(panelIO, &pc, &panel) != ESP_OK ||
        esp_lcd_panel_init(panel) != ESP_OK ||
        esp_lcd_panel_disp_on_off(panel, true) != ESP_OK) {
        return false;
    }

    boardReady = true;
    memset(stripBuf, 0, bus.max_transfer_sz);
    for (int y = 0; y < SCREEN_H; y += STRIP_ROWS) {
        if (!pushStrip(y, stripBuf)) return false;
    }

    if (!ledcAttach(PIN_BACKLIGHT, 20000, 10)) return false;
    ledcWrite(PIN_BACKLIGHT, 460);
    analogReadResolution(12);
    analogSetPinAttenuation(PIN_BAT_ADC, ADC_11db);
    batteryMv = readBatteryMv();
    return true;
}

void composeDirtyBuffer() {
    const int8_t anchor = ctrl.settledAnchor();
    const uint8_t *anchorCrop =
        (anchor >= 0 && anchor < ROUND_GAZE_COUNT) ? ROUND_ANCHOR_CROPS[anchor] : nullptr;

    composeScleraDirtyRectGray(
        dirtyGrayBuf,
        ROUND_BASE_FRAME,
        ROUND_ART_W,
        ROUND_SCLERA_X0,
        ROUND_SCLERA_Y0,
        ROUND_SCLERA_W,
        ROUND_SCLERA_H,
        ROUND_SCLERA_MASK_BITS,
        ROUND_IRIS_LUMA,
        ROUND_IRIS_W,
        ROUND_IRIS_H,
        anchorCrop,
        ctrl.currentPupilX16(),
        ctrl.currentPupilY16());
}

void renderStripsRange(int firstStripY, int lastStripYExcl, bool isProvenance) {
    if (!boardReady) return;
    for (int sy = firstStripY; sy < lastStripYExcl; sy += STRIP_ROWS) {
        for (int r = 0; r < STRIP_ROWS; ++r) {
            const int gy = sy + r;
            uint16_t *dstRow = stripBuf + static_cast<size_t>(r) * SCREEN_W;
            const uint8_t *srcRow = (isProvenance ? ROUND_PROVENANCE_GRAY : ROUND_BASE_FRAME) +
                                    static_cast<size_t>(gy) * SCREEN_W;
            for (int x = 0; x < SCREEN_W; ++x) {
                dstRow[x] = ROUND_ARCHIVAL_LUT_BE[srcRow[x]];
            }
            if (!isProvenance && gy >= ROUND_SCLERA_Y0 && gy < (ROUND_SCLERA_Y0 + ROUND_SCLERA_H)) {
                const uint8_t *dirtyRow = dirtyGrayBuf + static_cast<size_t>(gy - ROUND_SCLERA_Y0) * ROUND_SCLERA_W;
                uint16_t *dstSclera = dstRow + ROUND_SCLERA_X0;
                for (uint16_t lx = 0; lx < ROUND_SCLERA_W; ++lx) {
                    dstSclera[lx] = ROUND_ARCHIVAL_LUT_BE[dirtyRow[lx]];
                }
            }
        }
        if (!pushStrip(sy, stripBuf)) return;
    }
}

void renderFullFrame() {
    if (!boardReady) return;
    const uint32_t t0 = micros();
    const bool prov = (ctrl.mode() == DisplayMode::Provenance);
    if (!prov) composeDirtyBuffer();
    renderStripsRange(0, SCREEN_H, prov);
    lastFullDrawUs = micros() - t0;
    fullFramesDrawn++;
    recordFirstChangedDrawIfArmed();
}

void renderDirtySclera() {
    if (!boardReady) return;
    const uint32_t t0 = micros();
    composeDirtyBuffer();
    // Push ONLY the 60-row ST77916 DMA strips overlapping sclera_bbox (2 strips for y=143..236!)
    const int firstStripY = (ROUND_SCLERA_Y0 / STRIP_ROWS) * STRIP_ROWS;
    const int lastStripYExcl = ((ROUND_SCLERA_Y0 + ROUND_SCLERA_H + STRIP_ROWS - 1) / STRIP_ROWS) * STRIP_ROWS;
    renderStripsRange(firstStripY, lastStripYExcl, false);
    lastDirtyDrawUs = micros() - t0;
    dirtyFramesDrawn++;
    dirtyDrawSumUs += lastDirtyDrawUs;
    if (lastDirtyDrawUs > dirtyDrawMaxUs) dirtyDrawMaxUs = lastDirtyDrawUs;
    recordFirstChangedDrawIfArmed();
}

// Strict read-only 4-byte Arduino Modulino Knob read on shared J6 I2C (zero config/address writes!)
bool readModulinoKnob(uint8_t addr, int16_t &pos, bool &pressed, uint8_t &pinstrap, uint32_t &i2cUs) {
    uint8_t raw[4]{};
    const uint32_t t0 = micros();
    const size_t got = Wire.requestFrom(addr, static_cast<size_t>(4U), true);
    if (got != 4U) {
        while (Wire.available()) Wire.read();
        i2cUs = micros() - t0;
        return false;
    }
    for (size_t i = 0; i < 4U; ++i) raw[i] = Wire.read();
    i2cUs = micros() - t0;
    if (!modulinoPinstrapValid(addr, raw[0])) {
        knobInvalidPinstrap++;
        return false;
    }
    pinstrap = raw[0];
    pos = static_cast<int16_t>(static_cast<uint16_t>(raw[1]) | (static_cast<uint16_t>(raw[2]) << 8));
    pressed = (raw[3] != 0U);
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
            logEvent("event=knob_%s kind=modulino_knob port=J6_I2C addr=0x%02x pinstrap=0x%02x pos=%d pressed=%d i2c_us=%lu reconnects=%lu\n",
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

void printStatus() {
    const uint32_t now = millis();
    const esp_partition_t *running = esp_ota_get_running_partition();
    const uint32_t slotAddr = running ? running->address : 0U;
    const char *activeSlug = (ctrl.mode() == DisplayMode::Provenance)
                                 ? "provenance-360x360"
                                 : ROUND_GAZE_SLUGS[ctrl.gazeIndex()];
    const PointF p = ctrl.currentPupilPx();
    const uint32_t avgDirtyUs = (dirtyFramesDrawn > 0) ? (dirtyDrawSumUs / dirtyFramesDrawn) : 0U;
    const uint32_t avgKnobI2cUs = (knob.sampleCount() > 0) ? (knobI2cSumUs / knob.sampleCount()) : 0U;
    const uint32_t avgTouchI2cUs = (touchSamples > 0) ? (touchI2cSumUs / touchSamples) : 0U;
    const uint32_t avgFirstDrawUs = (firstDrawCount > 0) ? (firstDrawSumUs / firstDrawCount) : 0U;
    Serial.printf(
        "STATUS app=\"%s\" version=%s date=%s board=waveshare_185c_v2 slot=0x%lx ready=%d display=%dx%d "
        "mode=%s curve=%s step=%u/%u gaze=%u/9(%u,%u) slug=%s anim=%d settled=%d pupil=%.1f,%.1f "
        "hold_rem_ms=%lu paused=%d "
        "knob_conn=%d knob_addr=0x%02x knob_pinstrap=0x%02x knob_pos=%d knob_samples=%lu knob_turns=%lu "
        "knob_presses=%lu knob_errs=%lu knob_bad_pinstrap=%lu knob_reconn=%lu knob_i2c_us=%lu/%lu/%lu knob_poll_ms=%lu "
        "touch_samples=%lu touch_errs=%lu touch_events=%lu touch_down=%d touch_suppressed=%d touch_xy=%d,%d "
        "touch_i2c_us=%lu/%lu/%lu touch_poll_ms=%lu "
        "full_frames=%lu dirty_frames=%lu transfers=%lu disp_errs=%lu full_us=%lu dirty_us=%lu dirty_avg_us=%lu dirty_max_us=%lu "
        "first_draw_us=%lu/%lu/%lu anim_ms=%lu amp=%d audio=off mic=off radio=off battery_mv=%d "
        "serial_drops=%lu free_heap=%lu psram=%lu pack_sha256=%.16s\n",
        APP_NAME,
        APP_VERSION,
        APP_DATE,
        static_cast<unsigned long>(slotAddr),
        boardReady ? 1 : 0,
        SCREEN_W,
        SCREEN_H,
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
        static_cast<unsigned long>(knobInvalidPinstrap),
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
        static_cast<unsigned long>(displayTransfers),
        static_cast<unsigned long>(displayErrors),
        static_cast<unsigned long>(lastFullDrawUs),
        static_cast<unsigned long>(lastDirtyDrawUs),
        static_cast<unsigned long>(avgDirtyUs),
        static_cast<unsigned long>(dirtyDrawMaxUs),
        static_cast<unsigned long>(firstDrawLastUs),
        static_cast<unsigned long>(avgFirstDrawUs),
        static_cast<unsigned long>(firstDrawMaxUs),
        static_cast<unsigned long>(lastAnimTotalMs),
        digitalRead(PIN_AMP_SHUTDOWN) == HIGH ? 1 : 0,
        batteryMv,
        static_cast<unsigned long>(serialDrops),
        static_cast<unsigned long>(ESP.getFreeHeap()),
        static_cast<unsigned long>(ESP.getFreePsram()),
        ROUND_PACK_SHA256);
}

void pollTouch(uint32_t now) {
    const uint32_t gap = now - lastTouchPollMs;
    if (gap < TOUCH_POLL_INTERVAL_MS) return;
    if (lastTouchPollMs != 0U) touchPollGapMs = gap;
    lastTouchPollMs = now;

    uint8_t bytes[6]{};
    const uint32_t t0 = micros();
    const bool ok = i2cReadReg(0x15, 0x01, bytes, sizeof(bytes));
    const uint32_t i2cUs = micros() - t0;
    touchI2cLastUs = i2cUs;
    touchI2cSumUs += i2cUs;
    if (i2cUs > touchI2cMaxUs) touchI2cMaxUs = i2cUs;

    touchSamples++;
    const bool valid = touchPacketValid(bytes, ok);
    if (!valid) {
        touchErrors++;
        lastTouchX = -1;
        lastTouchY = -1;
        ctrl.onTouchLost(now);
        return;
    }

    const TouchSample ts = decodeTouchPacket(bytes, true);
    const bool wasDown = ctrl.touchActive();
    const uint8_t prevStep = ctrl.timelineIndex();
    if (ts.down) {
        lastTouchX = ts.x;
        lastTouchY = ts.y;
    }
    const uint32_t capUs = micros();
    const bool changed = ctrl.onTouch(ts.down, ts.x, ts.y, now);
    if (ts.down && !wasDown && !ctrl.touchSuppressed()) {
        touchEvents++;
    }
    if (changed) {
        if (ctrl.timelineIndex() != prevStep || ctrl.isAnimating() || ctrl.isProvenance()) {
            armInputLatency(capUs);
        }
        const PointF p = ctrl.currentPupilPx();
        logEvent("event=hw_touch mode=%s xy=%d,%d step=%u/%u gaze=%u/9 slug=%s anim=%d pupil=%.1f,%.1f\n",
                 modeName(ctrl.mode()),
                 ts.x, ts.y,
                 static_cast<unsigned>(ctrl.timelineIndex() + 1),
                 static_cast<unsigned>(TIMELINE_LENGTH),
                 static_cast<unsigned>(ctrl.gazeIndex() + 1),
                 ctrl.isProvenance() ? "provenance" : ROUND_GAZE_SLUGS[ctrl.gazeIndex()],
                 ctrl.isAnimating() ? 1 : 0,
                 p.x, p.y);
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
                     ROUND_GAZE_SLUGS[ctrl.gazeIndex()],
                     ctrl.isAnimating() ? 1 : 0,
                     ctrl.touchSuppressed() ? 1 : 0,
                     p.x, p.y);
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

void handleSerialCommand(const char *cmd, uint32_t now) {
    if (strcmp(cmd, "?") == 0 || strcmp(cmd, "status") == 0) {
        printStatus();
    } else if (strncmp(cmd, "knob ", 5) == 0) {
        const int delta = atoi(cmd + 5);
        armInputLatency(micros());
        const bool ok = ctrl.onKnobDelta(delta, now);
        const PointF p = ctrl.currentPupilPx();
        Serial.printf("event=synthetic_knob ok=%d delta=%d mode=%s step=%u/%u gaze=%u/9 slug=%s anim=%d touch_suppressed=%d pupil=%.1f,%.1f\n",
                      ok ? 1 : 0, delta, modeName(ctrl.mode()),
                      static_cast<unsigned>(ctrl.timelineIndex() + 1),
                      static_cast<unsigned>(TIMELINE_LENGTH),
                      static_cast<unsigned>(ctrl.gazeIndex() + 1),
                      ROUND_GAZE_SLUGS[ctrl.gazeIndex()],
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
        int x = CENTER_X, y = CENTER_Y;
        if (sscanf(cmd + 6, "%d %d", &x, &y) == 2) {
            const uint32_t capUs = micros();
            const bool ch = ctrl.onTouch(true, x, y, now);
            if (ch) armInputLatency(capUs);
            const PointF p = ctrl.currentPupilPx();
            Serial.printf("event=synthetic_touch changed=%d xy=%d,%d mode=%s step=%u/%u gaze=%u/9 slug=%s anim=%d pupil=%.1f,%.1f\n",
                          ch ? 1 : 0, x, y, modeName(ctrl.mode()),
                          static_cast<unsigned>(ctrl.timelineIndex() + 1),
                          static_cast<unsigned>(TIMELINE_LENGTH),
                          static_cast<unsigned>(ctrl.gazeIndex() + 1),
                          ROUND_GAZE_SLUGS[ctrl.gazeIndex()],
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
    } else if (strcmp(cmd, "pause") == 0) {
        ctrl.setManualPaused(!ctrl.manualPaused(), now);
        Serial.printf("event=synthetic_pause paused=%d\n", ctrl.manualPaused() ? 1 : 0);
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

} // namespace

void setup() {
    Serial.setTxBufferSize(2048);
    Serial.setTxTimeoutMs(0);
    Serial.begin(115200);
    delay(200);

    Serial.println();
    Serial.println("=== OpenToy Waveshare 1.85C Delsarte Smooth-Gaze ===");
    Serial.printf(
        "app=\"%s\" version=%s date=%s gazes=%u timeline_len=%u manual_ms=%lu auto_ms=%lu "
        "sclera=%ux%u@%u,%u iris=%ux%u pack_bytes=%lu pack_sha256=%.16s\n",
        APP_NAME, APP_VERSION, APP_DATE,
        static_cast<unsigned>(GAZE_COUNT),
        static_cast<unsigned>(TIMELINE_LENGTH),
        static_cast<unsigned long>(MANUAL_TRANSITION_MS),
        static_cast<unsigned long>(AUTO_TRANSITION_MS),
        static_cast<unsigned>(ROUND_SCLERA_W),
        static_cast<unsigned>(ROUND_SCLERA_H),
        static_cast<unsigned>(ROUND_SCLERA_X0),
        static_cast<unsigned>(ROUND_SCLERA_Y0),
        static_cast<unsigned>(ROUND_IRIS_W),
        static_cast<unsigned>(ROUND_IRIS_H),
        static_cast<unsigned long>(ROUND_PACK_TOTAL_BYTES),
        ROUND_PACK_SHA256);

    if (!boardBegin()) {
        Serial.println("ERR board_begin_failed (check ST77916 case2 / TCA9554 / CST816)");
        return;
    }

    const uint32_t now = millis();
    ctrl = Controller(ROUND_ANCHOR_X16, ROUND_ANCHOR_Y16, now);

    if (!probeModulinoKnob()) {
        Serial.println("event=knob_absent port=J6_I2C (touch/long-press/autoplay active; re-probing 0x3A/0x3B every 2s)");
    }

    if (ctrl.consumeRenderRequest(now) != RenderRequest::None) {
        renderFullFrame();
    }
    printStatus();
}

void loop() {
    const uint32_t now = millis();
    if (boardReady) {
        pollTouch(now);
        pollKnob(now);
        if (now - lastBatteryMs >= 2000U) {
            lastBatteryMs = now;
            batteryMv = readBatteryMv();
        }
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
                     ROUND_GAZE_SLUGS[ctrl.gazeIndex()],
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
                     ROUND_GAZE_SLUGS[ctrl.gazeIndex()],
                     p.x, p.y,
                     static_cast<unsigned long>(lastAnimTotalMs),
                     static_cast<unsigned long>(firstDrawLastUs),
                     static_cast<unsigned long>(dirtyFramesDrawn),
                     static_cast<unsigned long>(lastDirtyDrawUs));
        }
    }
    pollSerial(now);
    delay((ctrl.isAnimating() || ctrl.touchActive()) ? 1 : 4);
}
