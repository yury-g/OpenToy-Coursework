/**
 * OpenToy — Waveshare ESP32-S3-Touch-LCD-7 Delsarte Smooth-Gaze Giant Eye (v1.0.0)
 *
 * Offline native 800x480 artwork interaction for the Waveshare ESP32-S3-Touch-LCD-7
 * (ST7262 16-bit RGB LCD + GT911 capacitive touch + CH422G I2C expander + optional
 * 3.3 V external I2C Arduino Modulino Knob ABX00107 on H1/H2 with signal-matched cable).
 *
 * Pinout & initialization grounded in Waveshare V1.2 schematic (ESP32-S3-Touch-LCD-7-Sch.pdf)
 * and official waveshareteam/ESP32-S3-Touch-LCD-7 (Apache-2.0 / CC0-1.0).
 *
 * Diagnostics over UART1 USB (CH343, 115200 baud, Serial) stay non-blocking; Wi-Fi, BLE,
 * CAN, RS485, SD, and Sensor ADC remain disabled.
 */

#include <Arduino.h>
#include <Wire.h>
#include <esp_heap_caps.h>
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_rgb.h"

#include "Ws7DelsarteLogic.h"
#include "ws7_delsarte_pack.h"

static constexpr char FW_VERSION[] = "1.0.1";
static constexpr char BUILD_TARGET[] = "waveshare-7-st7262-v12";

// I2C0 (shared by CH422G, GT911, and optional H1 external I2C via M1 NDC7002N level shifter)
static constexpr int PIN_I2C_SDA = 8;
static constexpr int PIN_I2C_SCL = 9;
static constexpr uint32_t I2C_HZ = 100000U;

// CH422G I2C addresses (7-bit) and IO output bits
static constexpr uint8_t CH422G_ADDR_MODE = 0x24;
static constexpr uint8_t CH422G_ADDR_OUT  = 0x38;
static constexpr uint8_t EXIO_TP_RST     = (1U << 1);
static constexpr uint8_t EXIO_DISP_BL    = (1U << 2);
static constexpr uint8_t EXIO_LCD_RST    = (1U << 3);
static constexpr uint8_t EXIO_SD_CS      = (1U << 4);
static constexpr uint8_t EXIO_USB_SEL    = (1U << 5); // 0 = ESP_USB, 1 = CAN
static constexpr uint8_t EXIO_LCD_VDD_EN = (1U << 6);

// GT911 Touch
static constexpr int PIN_TP_INT = 4;
static constexpr uint8_t GT911_ADDR_PRIMARY = 0x5D;
static constexpr uint8_t GT911_ADDR_ALT     = 0x14;

// ST7262 800x480 16-bit RGB LCD Pins (ESP32-S3-Touch-LCD-7 V1.2 schematic)
static constexpr int PIN_LCD_VSYNC = 3;
static constexpr int PIN_LCD_HSYNC = 46;
static constexpr int PIN_LCD_DE    = 5;
static constexpr int PIN_LCD_PCLK  = 7;
static constexpr int PIN_LCD_D[16] = {
    14, 38, 18, 17, 10, 39, 0, 45,
    48, 47, 21,  1,  2, 42, 41, 40
};
static constexpr uint32_t LCD_PCLK_HZ = 16000000U;

static constexpr uint32_t TOUCH_POLL_MS = 10U;
static constexpr uint32_t KNOB_POLL_MS  = 10U;

static esp_lcd_panel_handle_t s_panel = nullptr;
static bool s_displayReady = false;
static bool s_ch422gOk = false;
static uint32_t s_displayErrs = 0;

static uint8_t s_gt911Addr = 0;
static char s_gt911Pid[5] = "----";
static uint16_t s_gt911MaxW = 0;
static uint16_t s_gt911MaxH = 0;
static uint32_t s_touchSamples = 0;
static uint32_t s_touchReady = 0;
static uint32_t s_touchContacts = 0;
static uint32_t s_touchDecoded = 0;
static uint32_t s_touchRejected = 0;
static uint32_t s_touchErrs = 0;
static uint32_t s_touchAckErrs = 0;
static uint32_t s_touchDownEvents = 0;
static int s_lastTouchX = -1;
static int s_lastTouchY = -1;
static int s_lastTouchCell = -1;
static uint32_t s_lastTouchPollMs = 0;

static uint32_t s_lastKnobPollMs = 0;
static uint32_t s_lastKnobProbeMs = 0;
static uint32_t s_knobBadPinstrap = 0;

// PSRAM buffers unpacked once at boot
static uint8_t *s_baseGray = nullptr;
static uint8_t *s_provGray = nullptr;
static uint8_t *s_anchorCrops[ws7_pack::GAZE_COUNT] = {};
static uint8_t *s_dirtyGray = nullptr;
static uint16_t *s_dirtyRgb565 = nullptr;
static uint16_t *s_stripeRgb565 = nullptr;
static bool s_buffersOk = false;

static ws7_delsarte::KnobTracker s_knob;
static ws7_delsarte::Controller s_ctrl(ws7_pack::ANCHOR_X16, ws7_pack::ANCHOR_Y16, 0U);

// Telemetry metrics
static uint32_t s_lastTouchI2cUs = 0;
static uint32_t s_maxTouchI2cUs = 0;
static uint32_t s_lastKnobI2cUs = 0;
static uint32_t s_lastFullDrawMs = 0;
static uint32_t s_lastDirtyDrawUs = 0;
static uint32_t s_maxDirtyDrawUs = 0;
static uint32_t s_firstChangeTransferUs = 0;
static uint32_t s_lastAnimSettleMs = 0;
static bool s_trackingAnimLatency = false;
static uint32_t s_animCmdStartUs = 0;

static bool ch422gWrite(uint8_t addr, uint8_t val) {
    Wire.beginTransmission(addr);
    Wire.write(val);
    return Wire.endTransmission(true) == 0;
}

static bool i2cProbeAddr(uint8_t addr) {
    Wire.beginTransmission(addr);
    return Wire.endTransmission(true) == 0;
}

static bool gt911ReadReg(uint8_t addr, uint16_t reg, uint8_t *buf, size_t len) {
    Wire.beginTransmission(addr);
    Wire.write(static_cast<uint8_t>(reg >> 8));
    Wire.write(static_cast<uint8_t>(reg & 0xFF));
    if (Wire.endTransmission(false) != 0) return false;
    const size_t got = Wire.requestFrom(static_cast<int>(addr), static_cast<int>(len), true);
    if (got != len) return false;
    for (size_t i = 0; i < len; ++i) {
        buf[i] = static_cast<uint8_t>(Wire.read());
    }
    return true;
}

static bool gt911WriteRegByte(uint8_t addr, uint16_t reg, uint8_t val) {
    Wire.beginTransmission(addr);
    Wire.write(static_cast<uint8_t>(reg >> 8));
    Wire.write(static_cast<uint8_t>(reg & 0xFF));
    Wire.write(val);
    return Wire.endTransmission(true) == 0;
}

static bool initCh422gAndGt911() {
    Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
    Wire.setClock(I2C_HZ);
    Wire.setTimeOut(20);

    // Enable all CH422G IO push-pull outputs
    if (!ch422gWrite(CH422G_ADDR_MODE, 0x01U)) {
        return false;
    }

    const uint8_t baseOut = EXIO_LCD_VDD_EN | EXIO_SD_CS | EXIO_DISP_BL; // USB_SEL=0 (ESP_USB)

    // 1. Reset LCD via EXIO3
    if (!ch422gWrite(CH422G_ADDR_OUT, baseOut | EXIO_TP_RST)) return false;
    delay(10);
    if (!ch422gWrite(CH422G_ADDR_OUT, baseOut | EXIO_LCD_RST | EXIO_TP_RST)) return false;
    delay(100);

    // 2. Strap GT911 onto 0x5D (TP_INT held LOW across TP_RST rising edge)
    pinMode(PIN_TP_INT, OUTPUT);
    digitalWrite(PIN_TP_INT, LOW);
    delay(10);
    if (!ch422gWrite(CH422G_ADDR_OUT, baseOut | EXIO_LCD_RST)) return false; // TP_RST LOW
    delay(100);
    if (!ch422gWrite(CH422G_ADDR_OUT, baseOut | EXIO_LCD_RST | EXIO_TP_RST)) return false; // TP_RST HIGH
    delay(200);
    pinMode(PIN_TP_INT, INPUT);
    s_ch422gOk = true;

    // 3. Identify GT911 (0x5D primary, 0x14 fallback)
    const uint8_t addrs[2] = {GT911_ADDR_PRIMARY, GT911_ADDR_ALT};
    for (uint8_t a : addrs) {
        if (!i2cProbeAddr(a)) continue;
        uint8_t pid[4] = {};
        if (gt911ReadReg(a, 0x8140U, pid, 4)) {
            s_gt911Addr = a;
            for (int i = 0; i < 4; ++i) {
                s_gt911Pid[i] = (pid[i] >= 0x20 && pid[i] <= 0x7E) ? static_cast<char>(pid[i]) : '?';
            }
            s_gt911Pid[4] = '\0';
            uint8_t resBuf[4] = {};
            if (gt911ReadReg(a, 0x8146U, resBuf, 4)) {
                s_gt911MaxW = static_cast<uint16_t>(resBuf[0]) | (static_cast<uint16_t>(resBuf[1]) << 8);
                s_gt911MaxH = static_cast<uint16_t>(resBuf[2]) | (static_cast<uint16_t>(resBuf[3]) << 8);
            }
            break;
        }
    }
    return true;
}

static bool initRgbPanel() {
    esp_lcd_rgb_panel_config_t panel_config = {};
    panel_config.clk_src = LCD_CLK_SRC_DEFAULT;
    panel_config.timings.pclk_hz = LCD_PCLK_HZ;
    panel_config.timings.h_res = ws7_pack::WIDTH;
    panel_config.timings.v_res = ws7_pack::HEIGHT;
    panel_config.timings.hsync_pulse_width = 4;
    panel_config.timings.hsync_back_porch = 8;
    panel_config.timings.hsync_front_porch = 8;
    panel_config.timings.vsync_pulse_width = 4;
    panel_config.timings.vsync_back_porch = 8;
    panel_config.timings.vsync_front_porch = 8;
    panel_config.timings.flags.pclk_active_neg = 1;
    panel_config.data_width = 16;
    panel_config.bits_per_pixel = 16;
    panel_config.num_fbs = 1;
    panel_config.bounce_buffer_size_px = ws7_pack::WIDTH * 10;
    panel_config.hsync_gpio_num = PIN_LCD_HSYNC;
    panel_config.vsync_gpio_num = PIN_LCD_VSYNC;
    panel_config.de_gpio_num = PIN_LCD_DE;
    panel_config.pclk_gpio_num = PIN_LCD_PCLK;
    panel_config.disp_gpio_num = -1;
    for (int i = 0; i < 16; ++i) {
        panel_config.data_gpio_nums[i] = PIN_LCD_D[i];
    }
    panel_config.flags.fb_in_psram = 1;

    if (esp_lcd_new_rgb_panel(&panel_config, &s_panel) != ESP_OK) return false;
    if (esp_lcd_panel_reset(s_panel) != ESP_OK) return false;
    if (esp_lcd_panel_init(s_panel) != ESP_OK) return false;
    return true;
}

static bool unpackArtworkToPsram() {
    const size_t fullPx = static_cast<size_t>(ws7_pack::WIDTH) * ws7_pack::HEIGHT;
    s_baseGray = static_cast<uint8_t *>(heap_caps_malloc(fullPx, MALLOC_CAP_SPIRAM));
    s_provGray = static_cast<uint8_t *>(heap_caps_malloc(fullPx, MALLOC_CAP_SPIRAM));
    s_dirtyGray = static_cast<uint8_t *>(heap_caps_malloc(ws7_pack::SCLERA_PIXELS, MALLOC_CAP_SPIRAM));
    s_dirtyRgb565 = static_cast<uint16_t *>(heap_caps_malloc(ws7_pack::SCLERA_PIXELS * sizeof(uint16_t), MALLOC_CAP_SPIRAM));
    s_stripeRgb565 = static_cast<uint16_t *>(heap_caps_malloc(static_cast<size_t>(ws7_pack::WIDTH) * 40U * sizeof(uint16_t), MALLOC_CAP_SPIRAM));
    if (!s_baseGray || !s_provGray || !s_dirtyGray || !s_dirtyRgb565 || !s_stripeRgb565) {
        return false;
    }

    if (!ws7_delsarte::decodePackBits(ws7_pack::BASE_GRAY_RLE, ws7_pack::BASE_RLE_BYTES, s_baseGray, fullPx)) {
        return false;
    }
    if (!ws7_delsarte::decodePackBits(ws7_pack::PROV_GRAY_RLE, ws7_pack::PROV_RLE_BYTES, s_provGray, fullPx)) {
        return false;
    }
    for (uint8_t g = 0; g < ws7_pack::GAZE_COUNT; ++g) {
        s_anchorCrops[g] = static_cast<uint8_t *>(heap_caps_malloc(ws7_pack::SCLERA_PIXELS, MALLOC_CAP_SPIRAM));
        if (!s_anchorCrops[g]) return false;
        if (!ws7_delsarte::decodePackBits(
                ws7_pack::ANCHOR_CROPS_RLE + ws7_pack::ANCHOR_RLE_OFFSETS[g],
                ws7_pack::ANCHOR_RLE_LENGTHS[g],
                s_anchorCrops[g],
                ws7_pack::SCLERA_PIXELS)) {
            return false;
        }
    }
    return true;
}

static void drawFullGrayFrame(const uint8_t *gray800x480) {
    if (!s_displayReady || !s_panel || !gray800x480 || !s_stripeRgb565) return;
    const uint32_t t0 = millis();
    static constexpr uint16_t STRIPE_H = 40;
    for (uint16_t y0 = 0; y0 < ws7_pack::HEIGHT; y0 += STRIPE_H) {
        const uint16_t h = (y0 + STRIPE_H <= ws7_pack::HEIGHT) ? STRIPE_H : (ws7_pack::HEIGHT - y0);
        const uint8_t *src = gray800x480 + static_cast<size_t>(y0) * ws7_pack::WIDTH;
        const size_t n = static_cast<size_t>(ws7_pack::WIDTH) * h;
        for (size_t i = 0; i < n; ++i) {
            s_stripeRgb565[i] = ws7_pack::ARCHIVAL_LUT_LE[src[i]];
        }
        if (esp_lcd_panel_draw_bitmap(s_panel, 0, y0, ws7_pack::WIDTH, y0 + h, s_stripeRgb565) != ESP_OK) {
            s_displayErrs++;
        }
    }
    s_lastFullDrawMs = millis() - t0;
}

static void drawDirtyScleraRect() {
    if (!s_displayReady || !s_panel || !s_buffersOk) return;
    const uint32_t t0 = micros();
    const int8_t settled = s_ctrl.settledAnchor();
    const uint8_t *exactCrop = (settled >= 0 && settled < ws7_pack::GAZE_COUNT) ? s_anchorCrops[settled] : nullptr;

    ws7_delsarte::composeScleraDirtyRectGray(
        s_dirtyGray,
        s_baseGray,
        ws7_pack::WIDTH,
        ws7_pack::SCLERA_X0,
        ws7_pack::SCLERA_Y0,
        ws7_pack::SCLERA_W,
        ws7_pack::SCLERA_H,
        ws7_pack::SCLERA_MASK_BITS,
        ws7_pack::IRIS_LUMA,
        ws7_pack::IRIS_W,
        ws7_pack::IRIS_H,
        exactCrop,
        s_ctrl.currentPupilX16(),
        s_ctrl.currentPupilY16());

    for (size_t i = 0; i < ws7_pack::SCLERA_PIXELS; ++i) {
        s_dirtyRgb565[i] = ws7_pack::ARCHIVAL_LUT_LE[s_dirtyGray[i]];
    }
    if (esp_lcd_panel_draw_bitmap(
            s_panel,
            ws7_pack::SCLERA_X0,
            ws7_pack::SCLERA_Y0,
            ws7_pack::SCLERA_X0 + ws7_pack::SCLERA_W,
            ws7_pack::SCLERA_Y0 + ws7_pack::SCLERA_H,
            s_dirtyRgb565) != ESP_OK) {
        s_displayErrs++;
    }
    const uint32_t dtUs = micros() - t0;
    s_lastDirtyDrawUs = dtUs;
    if (dtUs > s_maxDirtyDrawUs) s_maxDirtyDrawUs = dtUs;
}

static void renderPendingIfNeeded(uint32_t nowMs) {
    const ws7_delsarte::RenderRequest req = s_ctrl.consumeRenderRequest(nowMs);
    if (req == ws7_delsarte::RenderRequest::None) return;

    if (req == ws7_delsarte::RenderRequest::FullFrame) {
        if (s_ctrl.isProvenance()) {
            drawFullGrayFrame(s_provGray);
        } else {
            drawFullGrayFrame(s_baseGray);
            drawDirtyScleraRect();
        }
    } else {
        drawDirtyScleraRect();
    }

    if (s_trackingAnimLatency) {
        if (s_firstChangeTransferUs == 0U) {
            s_firstChangeTransferUs = micros() - s_animCmdStartUs;
        }
        if (!s_ctrl.isAnimating()) {
            s_lastAnimSettleMs = (micros() - s_animCmdStartUs) / 1000U;
            s_trackingAnimLatency = false;
        }
    }
}

static void pollTouch(uint32_t nowMs) {
    if (s_gt911Addr == 0 || (nowMs - s_lastTouchPollMs) < TOUCH_POLL_MS) return;
    s_lastTouchPollMs = nowMs;

    const uint32_t t0 = micros();
    const ws7_delsarte::Gt911Frame frame = ws7_delsarte::pollGt911Once(
        [](uint16_t reg, uint8_t *buf, size_t len) -> bool {
            return gt911ReadReg(s_gt911Addr, reg, buf, len);
        },
        [](uint16_t reg, uint8_t val) -> bool {
            return gt911WriteRegByte(s_gt911Addr, reg, val);
        });
    const uint32_t dtUs = micros() - t0;
    s_lastTouchI2cUs = dtUs;
    if (dtUs > s_maxTouchI2cUs) s_maxTouchI2cUs = dtUs;

    s_touchSamples++;
    switch (frame.status) {
        case ws7_delsarte::Gt911DecodeStatus::NotReady:
            return;
        case ws7_delsarte::Gt911DecodeStatus::NoContact:
            s_touchReady++;
            s_ctrl.onTouch(false, -1, -1, nowMs);
            return;
        case ws7_delsarte::Gt911DecodeStatus::Contact:
            s_touchReady++;
            s_touchContacts++;
            s_touchDecoded++;
            s_touchDownEvents++;
            s_lastTouchX = frame.sample.x;
            s_lastTouchY = frame.sample.y;
            s_lastTouchCell = static_cast<int>(ws7_delsarte::mapWs7TouchToGaze(frame.sample.x, frame.sample.y).index);
            if (s_ctrl.onTouch(true, frame.sample.x, frame.sample.y, nowMs)) {
                if (s_ctrl.isAnimating() && !s_trackingAnimLatency) {
                    s_animCmdStartUs = micros();
                    s_firstChangeTransferUs = 0U;
                    s_trackingAnimLatency = true;
                }
            }
            return;
        case ws7_delsarte::Gt911DecodeStatus::RejectedOutOfRange:
            s_touchReady++;
            s_touchContacts++;
            s_touchRejected++;
            return;
        case ws7_delsarte::Gt911DecodeStatus::InvalidCount:
            s_touchReady++;
            s_touchRejected++;
            return;
        case ws7_delsarte::Gt911DecodeStatus::AckError:
            s_touchReady++;
            s_touchAckErrs++;
            s_ctrl.onTouchLost(nowMs);
            return;
        case ws7_delsarte::Gt911DecodeStatus::ReadError:
            s_touchErrs++;
            s_ctrl.onTouchLost(nowMs);
            return;
    }
}

static bool readModulinoPacket(uint8_t addr, uint8_t out4[4]) {
    const uint32_t t0 = micros();
    const size_t got = Wire.requestFrom(static_cast<int>(addr), 4, true);
    s_lastKnobI2cUs = micros() - t0;
    if (got != 4) return false;
    for (int i = 0; i < 4; ++i) {
        out4[i] = static_cast<uint8_t>(Wire.read());
    }
    return ws7_delsarte::modulinoPinstrapValid(addr, out4[0]);
}

static void pollOptionalKnob(uint32_t nowMs) {
    if (!s_ch422gOk) return;
    if (!s_knob.connected()) {
        if ((nowMs - s_lastKnobProbeMs) < ws7_delsarte::KNOB_REPROBE_MS) return;
        s_lastKnobProbeMs = nowMs;
        const uint8_t candidates[2] = {
            ws7_delsarte::MODULINO_KNOB_ADDR_PRIMARY,
            ws7_delsarte::MODULINO_KNOB_ADDR_ALT
        };
        for (uint8_t addr : candidates) {
            if (!i2cProbeAddr(addr)) continue;
            uint8_t pkt[4] = {};
            if (readModulinoPacket(addr, pkt)) {
                const int16_t rawPos = static_cast<int16_t>(
                    static_cast<uint16_t>(pkt[1]) | (static_cast<uint16_t>(pkt[2]) << 8));
                s_knob.onProbeConnected(addr, rawPos, pkt[3] != 0U, pkt[0]);
                break;
            } else {
                s_knobBadPinstrap++;
            }
        }
        return;
    }

    if ((nowMs - s_lastKnobPollMs) < KNOB_POLL_MS) return;
    s_lastKnobPollMs = nowMs;
    uint8_t pkt[4] = {};
    if (!readModulinoPacket(s_knob.addr(), pkt)) {
        s_knob.onSampleFailure();
        return;
    }
    const int16_t rawPos = static_cast<int16_t>(
        static_cast<uint16_t>(pkt[1]) | (static_cast<uint16_t>(pkt[2]) << 8));
    const ws7_delsarte::KnobEvent ev = s_knob.onSampleSuccess(rawPos, pkt[3] != 0U, pkt[0]);
    if (ev.pressEdge) {
        s_ctrl.onToggleProvenance(nowMs);
    } else if (ev.delta != 0) {
        if (s_ctrl.onKnobDelta(ev.delta, nowMs)) {
            s_animCmdStartUs = micros();
            s_firstChangeTransferUs = 0U;
            s_trackingAnimLatency = true;
        }
    }
}

static void printStatusLine() {
    Serial.printf(
        "WS7_STATUS version=%s target=%s ready=%d ch422g=%d panel=%ux%u gt911_addr=0x%02X gt911_pid=%s gt911_max=%ux%u "
        "step=%u gaze=%u prov=%d anim=%d touch_samples=%lu touch_ready=%lu touch_contacts=%lu touch_decoded=%lu "
        "touch_rejected=%lu touch_errs=%lu touch_ack_errs=%lu touch_downs=%lu last_touch=%d,%d,%d "
        "touch_i2c_us=%lu/%lu dirty_us=%lu/%lu full_ms=%lu first_draw_us=%lu anim_ms=%lu "
        "knob_conn=%d knob_addr=0x%02X knob_errs=%lu knob_bad_pinstrap=%lu disp_errs=%lu pack_sha=%s\n",
        FW_VERSION,
        BUILD_TARGET,
        s_displayReady ? 1 : 0,
        s_ch422gOk ? 1 : 0,
        ws7_pack::WIDTH,
        ws7_pack::HEIGHT,
        s_gt911Addr,
        s_gt911Pid,
        s_gt911MaxW,
        s_gt911MaxH,
        s_ctrl.timelineIndex(),
        s_ctrl.gazeIndex(),
        s_ctrl.isProvenance() ? 1 : 0,
        s_ctrl.isAnimating() ? 1 : 0,
        static_cast<unsigned long>(s_touchSamples),
        static_cast<unsigned long>(s_touchReady),
        static_cast<unsigned long>(s_touchContacts),
        static_cast<unsigned long>(s_touchDecoded),
        static_cast<unsigned long>(s_touchRejected),
        static_cast<unsigned long>(s_touchErrs),
        static_cast<unsigned long>(s_touchAckErrs),
        static_cast<unsigned long>(s_touchDownEvents),
        s_lastTouchX,
        s_lastTouchY,
        s_lastTouchCell,
        static_cast<unsigned long>(s_lastTouchI2cUs),
        static_cast<unsigned long>(s_maxTouchI2cUs),
        static_cast<unsigned long>(s_lastDirtyDrawUs),
        static_cast<unsigned long>(s_maxDirtyDrawUs),
        static_cast<unsigned long>(s_lastFullDrawMs),
        static_cast<unsigned long>(s_firstChangeTransferUs),
        static_cast<unsigned long>(s_lastAnimSettleMs),
        s_knob.connected() ? 1 : 0,
        s_knob.addr(),
        static_cast<unsigned long>(s_knob.totalErrors()),
        static_cast<unsigned long>(s_knobBadPinstrap),
        static_cast<unsigned long>(s_displayErrs),
        ws7_pack::PACK_SHA256_PREFIX);
}

static void handleSerialCommands(uint32_t nowMs) {
    if (!Serial.available()) return;
    const String line = Serial.readStringUntil('\n');
    String cmd = line;
    cmd.trim();
    if (cmd.length() == 0) return;

    if (cmd == "?") {
        printStatusLine();
        return;
    }
    if (cmd == "p") {
        s_ctrl.onToggleProvenance(nowMs);
        Serial.printf("SYN_PROV prov=%d\n", s_ctrl.isProvenance() ? 1 : 0);
        return;
    }
    if (cmd.startsWith("t ")) {
        const int cell = cmd.substring(2).toInt();
        if (cell >= 0 && cell < ws7_pack::GAZE_COUNT) {
            const int cx = (cell % 3) * 267 + 133;
            const int cy = (cell / 3) * 160 + 80;
            s_animCmdStartUs = micros();
            s_firstChangeTransferUs = 0U;
            s_trackingAnimLatency = true;
            s_ctrl.onTouch(true, cx, cy, nowMs);
            s_ctrl.tick(nowMs + 16U);
            renderPendingIfNeeded(nowMs + 16U);
            s_ctrl.onTouch(false, -1, -1, nowMs + 20U);
            Serial.printf("SYN_TOUCH cell=%d gaze=%u first_draw_us=%lu\n",
                          cell, s_ctrl.gazeIndex(), static_cast<unsigned long>(s_firstChangeTransferUs));
        }
        return;
    }
    if (cmd.startsWith("k ")) {
        const int delta = cmd.substring(2).toInt();
        if (delta != 0) {
            s_animCmdStartUs = micros();
            s_firstChangeTransferUs = 0U;
            s_trackingAnimLatency = true;
            s_ctrl.onKnobDelta(delta, nowMs);
            s_ctrl.tick(nowMs + 16U);
            renderPendingIfNeeded(nowMs + 16U);
            Serial.printf("SYN_KNOB delta=%d step=%u gaze=%u first_draw_us=%lu\n",
                          delta, s_ctrl.timelineIndex(), s_ctrl.gazeIndex(),
                          static_cast<unsigned long>(s_firstChangeTransferUs));
        }
        return;
    }
}

void setup() {
    Serial.begin(115200);
    delay(150);

    s_buffersOk = unpackArtworkToPsram();
    initCh422gAndGt911();
    s_displayReady = s_buffersOk && initRgbPanel();
    if (s_displayReady) {
        drawFullGrayFrame(s_baseGray);
        s_ctrl = ws7_delsarte::Controller(ws7_pack::ANCHOR_X16, ws7_pack::ANCHOR_Y16, millis());
        s_ctrl.consumeRenderRequest(millis());
        drawDirtyScleraRect();
    }
    printStatusLine();
}

void loop() {
    const uint32_t nowMs = millis();
    handleSerialCommands(nowMs);
    pollOptionalKnob(nowMs);
    pollTouch(nowMs);
    s_ctrl.tick(nowMs);
    renderPendingIfNeeded(nowMs);
    delay(2);
}
