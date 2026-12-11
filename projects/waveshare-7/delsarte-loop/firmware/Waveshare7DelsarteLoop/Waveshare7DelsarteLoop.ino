/**
 * OpenToy — Waveshare ESP32-S3-Touch-LCD-7 Delsarte Smooth-Gaze Giant Eye + OTA Bridge (v1.1.0-ota-rc1)
 *
 * Offline native 800x480 artwork interaction for the Waveshare ESP32-S3-Touch-LCD-7
 * (ST7262 16-bit RGB LCD + GT911 capacitive touch + CH422G I2C expander).
 *
 * Security & Safety Rules:
 * - Radio starts OFF (WiFi.mode(WIFI_OFF)) and only connects transiently when valid local
 *   credentials are supplied during an explicit OT_WIFI_OPEN window and trust is enrolled.
 * - Optional external H1/H2 Modulino Knob polling is FAIL-CLOSED DISABLED by default
 *   (knob_policy=fail_closed_disabled) so zero external 0x3A/0x3B I2C traffic runs with
 *   unresolved H2=3.3 V / crossover wiring. When enabled after electrical qualification,
 *   discovery and polling use strictly read-only 4-byte I2C transactions (0 write probes).
 * - Preserves ST7262 800x480 edge-to-edge Delsarte 9-anchor smooth gaze, GT911 0x814F
 *   touch + 1.2 s long-press provenance modal, and non-blocking UART1 diagnostics.
 */

#include <Arduino.h>
#include <Wire.h>
#include <WiFi.h>
#include <esp_heap_caps.h>
#include <esp_ota_ops.h>
#include <cstring>
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_rgb.h"

#include "Ws7DelsarteLogic.h"
#include "Ws7OtaBridge.h"
#include "ws7_delsarte_pack.h"

static constexpr char FW_VERSION[] = "1.1.0-ota-rc1";
static constexpr char BUILD_TARGET[] = "waveshare-7-st7262-v12";

// I2C0 (internal CH422G + GT911; H1 external bridge stays silent while knob is fail-closed disabled)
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
static uint32_t s_fullFramesDrawn = 0;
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

// Fail-closed knob policy: zero 0x3A/0x3B reads or writes by default until electrically qualified.
static bool s_knobEnabled = false;
static uint32_t s_lastKnobPollMs = 0;
static uint32_t s_lastKnobProbeMs = 0;
static uint32_t s_knobBadPinstrap = 0;
static uint32_t s_knobBadBtn = 0;
static uint32_t s_knobShortReads = 0;
static uint32_t s_knobProbeShort = 0;
static ws7_delsarte::ModulinoPacket s_lastKnobPkt{};

static bool s_diagActive = false;
static uint32_t s_diagStartMs = 0;
static uint32_t s_diagDeferred = 0;
static ws7_delsarte::KnobDiagRing s_diagRing;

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

// Signed OTA / USB preflight state
static opentoy_ota::Esp32SlotInfo s_slots{};
static opentoy_ota::OtaSessionPolicy s_otaPolicy(
    ws7_delsarte::makeWs7DeviceTargetSpec(ws7_delsarte::WS7_LAYOUT_1SLOT, 0x10000U, 0U, 0U, false));
static opentoy_ota::WifiProvisionState s_wifi{};
static opentoy_ota::TlsTrustConfig s_tlsTrust{};
static ws7_delsarte::Ws7RuntimeHealthSnapshot s_healthSnap{};
static opentoy_ota::BoardHealthAdapter s_healthAdapter = ws7_delsarte::makeWs7BoardHealthAdapter(&s_healthSnap);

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

static const char *activeLayoutId() {
    return s_slots.dualSlotAvailable ? ws7_delsarte::WS7_LAYOUT_DUAL : ws7_delsarte::WS7_LAYOUT_1SLOT;
}

static const char *otaStageName(opentoy_ota::OtaStage st) {
    switch (st) {
        case opentoy_ota::OtaStage::Idle: return "Idle";
        case opentoy_ota::OtaStage::ValidatingManifest: return "ValidatingManifest";
        case opentoy_ota::OtaStage::DownloadingToInactiveSlot: return "DownloadingToInactiveSlot";
        case opentoy_ota::OtaStage::RetryWaitFromZero: return "RetryWaitFromZero";
        case opentoy_ota::OtaStage::VerifyingStagedImage: return "VerifyingStagedImage";
        case opentoy_ota::OtaStage::ReadyToReboot: return "ReadyToReboot";
        case opentoy_ota::OtaStage::PendingFirstBootHealth: return "PendingFirstBootHealth";
        case opentoy_ota::OtaStage::Confirmed: return "Confirmed";
        case opentoy_ota::OtaStage::RolledBack: return "RolledBack";
        case opentoy_ota::OtaStage::Rejected: return "Rejected";
    }
    return "Unknown";
}

static void refreshHealthSnapshot() {
    s_healthSnap.ch422gOk = s_ch422gOk;
    s_healthSnap.displayReady = s_displayReady;
    s_healthSnap.buffersOk = s_buffersOk;
    s_healthSnap.fullFramesDrawn = s_fullFramesDrawn;
    s_healthSnap.displayErrs = s_displayErrs;
    s_healthSnap.gt911Addr = s_gt911Addr;
    s_healthSnap.touchSamples = s_touchSamples;
    s_healthSnap.touchErrs = s_touchErrs;
    s_healthSnap.otaSubsystemReady = s_slots.dualSlotAvailable && ws7_delsarte::WS7_PRIVATE_ENROLLMENT_PRESENT;
    s_healthSnap.knobEnabled = s_knobEnabled;
    s_healthSnap.knobConnected = s_knob.connected();
    s_healthSnap.knobErrors = s_knob.totalErrors();
}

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

    if (!ch422gWrite(CH422G_ADDR_MODE, 0x01U)) {
        return false;
    }

    const uint8_t baseOut = EXIO_LCD_VDD_EN | EXIO_SD_CS | EXIO_DISP_BL; // USB_SEL=0 (ESP_USB)

    if (!ch422gWrite(CH422G_ADDR_OUT, baseOut | EXIO_TP_RST)) return false;
    delay(10);
    if (!ch422gWrite(CH422G_ADDR_OUT, baseOut | EXIO_LCD_RST | EXIO_TP_RST)) return false;
    delay(100);

    pinMode(PIN_TP_INT, OUTPUT);
    digitalWrite(PIN_TP_INT, LOW);
    delay(10);
    if (!ch422gWrite(CH422G_ADDR_OUT, baseOut | EXIO_LCD_RST)) return false;
    delay(100);
    if (!ch422gWrite(CH422G_ADDR_OUT, baseOut | EXIO_LCD_RST | EXIO_TP_RST)) return false;
    delay(200);
    pinMode(PIN_TP_INT, INPUT);
    s_ch422gOk = true;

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
    s_fullFramesDrawn++;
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

    const ws7_delsarte::DisplayMode modeBefore = s_ctrl.mode();
    const uint8_t gazeBefore = s_ctrl.gazeIndex();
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
            if (s_diagActive && (s_ctrl.mode() != modeBefore || s_ctrl.gazeIndex() != gazeBefore)) {
                ws7_delsarte::KnobDiagRecord rec{};
                rec.tsMs = nowMs;
                rec.isPhysical = true;
                rec.addr = s_gt911Addr;
                rec.pktStatus = ws7_delsarte::ModulinoPacketStatus::Valid;
                rec.modeBefore = modeBefore;
                rec.modeAfter = s_ctrl.mode();
                rec.gazeBefore = gazeBefore;
                rec.gazeAfter = s_ctrl.gazeIndex();
                if (modeBefore != s_ctrl.mode()) {
                    rec.action = s_ctrl.isProvenance()
                                     ? ws7_delsarte::KnobDiagAction::TouchProvOpen
                                     : ws7_delsarte::KnobDiagAction::TouchProvClose;
                } else {
                    rec.action = ws7_delsarte::KnobDiagAction::TouchGaze;
                }
                s_diagRing.push(rec);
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

static size_t readModulinoRaw4(uint8_t addr, uint8_t out4[4]) {
    const uint32_t t0 = micros();
    const size_t got = Wire.requestFrom(static_cast<int>(addr), 4, true);
    const size_t count = (got < 4U) ? got : 4U;
    for (size_t i = 0; i < count; ++i) {
        out4[i] = static_cast<uint8_t>(Wire.read());
    }
    while (Wire.available() > 0) {
        static_cast<void>(Wire.read());
    }
    s_lastKnobI2cUs = micros() - t0;
    return count;
}

static void pushKnobDiagFromPacket(
    uint32_t nowMs,
    const ws7_delsarte::ModulinoPacket &pkt,
    int16_t delta,
    uint8_t stableBtn,
    uint8_t pressEdge,
    uint8_t glitchFiltered,
    ws7_delsarte::DisplayMode modeBefore,
    uint8_t gazeBefore,
    ws7_delsarte::KnobDiagAction act) {
    ws7_delsarte::KnobDiagRecord rec{};
    rec.tsMs = nowMs;
    rec.isPhysical = true;
    rec.addr = pkt.addr;
    for (size_t i = 0; i < 4U; ++i) {
        rec.raw[i] = pkt.raw[i];
    }
    rec.rawLen = pkt.rawLen;
    rec.pktStatus = pkt.status;
    rec.rawPos = pkt.position;
    rec.delta = delta;
    rec.rawBtn = pkt.rawButton;
    rec.stableBtn = stableBtn;
    rec.pressEdge = pressEdge;
    rec.glitchFiltered = glitchFiltered;
    rec.modeBefore = modeBefore;
    rec.modeAfter = s_ctrl.mode();
    rec.gazeBefore = gazeBefore;
    rec.gazeAfter = s_ctrl.gazeIndex();
    rec.action = act;
    s_diagRing.push(rec);
}

static void pollOptionalKnob(uint32_t nowMs) {
    // Fail-closed safety gate: zero 0x3A/0x3B external transactions unless explicitly enabled after H2/cable qualification.
    if (!s_knobEnabled || !s_ch422gOk) return;
    if (!s_knob.connected()) {
        if ((nowMs - s_lastKnobProbeMs) < ws7_delsarte::KNOB_REPROBE_MS) return;
        s_lastKnobProbeMs = nowMs;
        ws7_delsarte::ModulinoPacket attempts[2]{};
        size_t attemptCount = 0U;
        const ws7_delsarte::ModulinoPacket validPkt = ws7_delsarte::probeModulinoReadOnly(
            [](uint8_t addr, uint8_t out4[4]) -> size_t {
                return readModulinoRaw4(addr, out4);
            },
            attempts,
            &attemptCount);
        for (size_t i = 0; i < attemptCount; ++i) {
            const ws7_delsarte::ModulinoPacket &ap = attempts[i];
            s_lastKnobPkt = ap;
            if (ap.status == ws7_delsarte::ModulinoPacketStatus::ShortRead) {
                s_knobProbeShort++;
                if (s_diagActive) {
                    pushKnobDiagFromPacket(
                        nowMs, ap, 0, 0U, 0U, 0U,
                        s_ctrl.mode(), s_ctrl.gazeIndex(),
                        ws7_delsarte::KnobDiagAction::ProbeFail);
                }
            } else if (ap.status == ws7_delsarte::ModulinoPacketStatus::BadPinstrap) {
                s_knobBadPinstrap++;
                if (s_diagActive) {
                    pushKnobDiagFromPacket(
                        nowMs, ap, 0, 0U, 0U, 0U,
                        s_ctrl.mode(), s_ctrl.gazeIndex(),
                        ws7_delsarte::KnobDiagAction::ProbeFail);
                }
            } else if (ap.status == ws7_delsarte::ModulinoPacketStatus::InvalidButton) {
                s_knobBadBtn++;
                if (s_diagActive) {
                    pushKnobDiagFromPacket(
                        nowMs, ap, 0, 0U, 0U, 0U,
                        s_ctrl.mode(), s_ctrl.gazeIndex(),
                        ws7_delsarte::KnobDiagAction::ProbeFail);
                }
            }
        }
        if (validPkt.status == ws7_delsarte::ModulinoPacketStatus::Valid) {
            const ws7_delsarte::KnobEvent ev = s_knob.onProbeConnected(
                validPkt.addr, validPkt.position, validPkt.pressed, validPkt.raw[0]);
            if (s_diagActive) {
                pushKnobDiagFromPacket(
                    nowMs,
                    validPkt,
                    0,
                    s_knob.lastPressed() ? 1U : 0U,
                    0U,
                    0U,
                    s_ctrl.mode(),
                    s_ctrl.gazeIndex(),
                    ev.reconnected ? ws7_delsarte::KnobDiagAction::Reconnected
                                   : ws7_delsarte::KnobDiagAction::Connected);
            }
        }
        return;
    }

    if ((nowMs - s_lastKnobPollMs) < KNOB_POLL_MS) return;
    s_lastKnobPollMs = nowMs;
    const ws7_delsarte::ModulinoPacket pkt = ws7_delsarte::pollModulinoReadOnly(
        s_knob.addr(),
        [](uint8_t addr, uint8_t out4[4]) -> size_t {
            return readModulinoRaw4(addr, out4);
        });
    s_lastKnobPkt = pkt;

    if (pkt.status != ws7_delsarte::ModulinoPacketStatus::Valid) {
        if (pkt.status == ws7_delsarte::ModulinoPacketStatus::ShortRead) {
            s_knobShortReads++;
        } else if (pkt.status == ws7_delsarte::ModulinoPacketStatus::BadPinstrap) {
            s_knobBadPinstrap++;
        } else if (pkt.status == ws7_delsarte::ModulinoPacketStatus::InvalidButton) {
            s_knobBadBtn++;
        }
        const ws7_delsarte::KnobEvent ev = s_knob.onPacketFailure(pkt.status);
        if (s_diagActive) {
            const uint32_t ce = s_knob.consecutiveErrors();
            if (ev.disconnected || ce <= 8U || (ce % 10U) == 0U) {
                pushKnobDiagFromPacket(
                    nowMs,
                    pkt,
                    0,
                    s_knob.lastPressed() ? 1U : 0U,
                    0U,
                    0U,
                    s_ctrl.mode(),
                    s_ctrl.gazeIndex(),
                    ev.disconnected ? ws7_delsarte::KnobDiagAction::Disconnected
                                    : ws7_delsarte::KnobDiagAction::SampleError);
            }
        }
        return;
    }

    const bool prevRawBtn = s_knob.lastRawPressed();
    const bool prevStableBtn = s_knob.lastPressed();
    const ws7_delsarte::DisplayMode modeBefore = s_ctrl.mode();
    const uint8_t gazeBefore = s_ctrl.gazeIndex();
    const ws7_delsarte::KnobEvent ev = s_knob.onSampleSuccess(pkt.position, pkt.pressed, pkt.raw[0]);

    ws7_delsarte::KnobDiagAction act = ws7_delsarte::KnobDiagAction::None;
    if (ev.pressEdge) {
        s_ctrl.onToggleProvenance(nowMs);
        act = s_ctrl.isProvenance()
                  ? ws7_delsarte::KnobDiagAction::ToggleProvOpen
                  : ws7_delsarte::KnobDiagAction::ToggleProvClose;
    } else if (ev.delta != 0) {
        if (s_ctrl.onKnobDelta(ev.delta, nowMs)) {
            s_animCmdStartUs = micros();
            s_firstChangeTransferUs = 0U;
            s_trackingAnimLatency = true;
            act = (modeBefore == ws7_delsarte::DisplayMode::Provenance)
                      ? ws7_delsarte::KnobDiagAction::ExitProvAndStep
                      : ws7_delsarte::KnobDiagAction::GazeStep;
        }
    } else if (ev.buttonGlitchFiltered) {
        act = ws7_delsarte::KnobDiagAction::GlitchFiltered;
    }

    if (s_diagActive &&
        (act != ws7_delsarte::KnobDiagAction::None ||
         pkt.pressed != prevRawBtn ||
         s_knob.lastPressed() != prevStableBtn)) {
        pushKnobDiagFromPacket(
            nowMs,
            pkt,
            ev.delta,
            s_knob.lastPressed() ? 1U : 0U,
            ev.pressEdge ? 1U : 0U,
            ev.buttonGlitchFiltered ? 1U : 0U,
            modeBefore,
            gazeBefore,
            act);
    }
}

static void printDiagRecord(const char *tag, const ws7_delsarte::KnobDiagRecord &r) {
    char line[ws7_delsarte::KNOB_DIAG_LINE_BUF_BYTES]{};
    const size_t len = ws7_delsarte::formatDiagRecordLine(line, sizeof(line), tag, r);
    if (len > 0U) {
        Serial.write(reinterpret_cast<const uint8_t *>(line), len);
    }
}

static void drainDiagIfEnabled(uint32_t nowMs) {
    if (!s_diagActive) return;
    if (static_cast<uint32_t>(nowMs - s_diagStartMs) >= ws7_delsarte::KNOB_DIAG_WINDOW_MS) {
        s_diagActive = false;
        char msg[112]{};
        const int n = snprintf(
            msg, sizeof(msg),
            "WS7_DIAG state=auto_off count=%u skipped=%lu deferred=%lu ts_ms=%lu\n",
            static_cast<unsigned>(s_diagRing.size()),
            static_cast<unsigned long>(s_diagRing.streamSkipped()),
            static_cast<unsigned long>(s_diagDeferred),
            static_cast<unsigned long>(nowMs));
        if (n > 0 && static_cast<size_t>(n) < sizeof(msg) && Serial.availableForWrite() >= n) {
            Serial.write(reinterpret_cast<const uint8_t *>(msg), static_cast<size_t>(n));
        }
        return;
    }
    ws7_delsarte::drainDiagRingNonBlocking(
        s_diagRing,
        "WS7_DIAG_EVT",
        4U,
        []() -> size_t {
            const int a = Serial.availableForWrite();
            return (a > 0) ? static_cast<size_t>(a) : 0U;
        },
        [](const uint8_t *buf, size_t len) {
            Serial.write(buf, len);
        },
        s_diagDeferred);
}

static void printStatusLine() {
    refreshHealthSnapshot();
    const char *wifiSummary = s_wifi.optInWindowOpen ? "setup_window_open"
                            : (s_wifi.credentialsLoaded ? "configured_hidden" : "unconfigured");
    Serial.printf(
        "WS7_STATUS version=%s board=%s rev=%s chip=%s layout=%s target=%s "
        "slot=0x%lX inactive=0x%lX dual_ota=%d pending_verify=%d rollback_verified=%d "
        "ota_stage=%s ota_trust=%s wifi_setup=1 wifi=%s knob_policy=%s "
        "ready=%d ch422g=%d panel=%ux%u gt911_addr=0x%02X gt911_pid=%s gt911_max=%ux%u "
        "step=%u gaze=%u prov=%d anim=%d touch_samples=%lu touch_ready=%lu touch_contacts=%lu touch_decoded=%lu "
        "touch_rejected=%lu touch_errs=%lu touch_ack_errs=%lu touch_downs=%lu last_touch=%d,%d,%d "
        "touch_i2c_us=%lu/%lu dirty_us=%lu/%lu full_ms=%lu first_draw_us=%lu anim_ms=%lu "
        "knob_enabled=%d knob_conn=%d knob_addr=0x%02X knob_pinstrap=0x%02X knob_pos=%d knob_btn=%d/%d "
        "knob_samples=%lu knob_turns=%lu knob_presses=%lu knob_reconn=%lu knob_errs=%lu "
        "knob_short=%lu knob_probe_short=%lu knob_bad_pinstrap=%lu knob_bad_btn=%lu knob_glitches=%lu "
        "knob_raw=%02X,%02X,%02X,%02X/%u diag=%d/%u/%lu/%lu disp_errs=%lu pack_sha=%s\n",
        FW_VERSION,
        ws7_delsarte::WS7_BOARD_WIRE_ID,
        ws7_delsarte::WS7_BOARD_REV,
        ws7_delsarte::WS7_BOARD_CHIP,
        activeLayoutId(),
        BUILD_TARGET,
        static_cast<unsigned long>(s_slots.runningOffset),
        static_cast<unsigned long>(s_slots.inactiveOffset),
        s_slots.dualSlotAvailable ? 1 : 0,
        s_slots.pendingVerify ? 1 : 0,
        s_slots.bootloaderRollbackVerified ? 1 : 0,
        otaStageName(s_otaPolicy.stage()),
        ws7_delsarte::WS7_PRIVATE_ENROLLMENT_PRESENT ? "private_bench_enrolled" : "unprovisioned",
        wifiSummary,
        s_knobEnabled ? "read_only_enabled" : "fail_closed_disabled",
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
        s_knobEnabled ? 1 : 0,
        s_knob.connected() ? 1 : 0,
        s_knob.addr(),
        s_knob.pinstrap(),
        static_cast<int>(s_knob.lastPos()),
        s_knob.lastPressed() ? 1 : 0,
        s_knob.lastRawPressed() ? 1 : 0,
        static_cast<unsigned long>(s_knob.sampleCount()),
        static_cast<unsigned long>(s_knob.turnEvents()),
        static_cast<unsigned long>(s_knob.pressEvents()),
        static_cast<unsigned long>(s_knob.reconnects()),
        static_cast<unsigned long>(s_knob.totalErrors()),
        static_cast<unsigned long>(s_knobShortReads),
        static_cast<unsigned long>(s_knobProbeShort),
        static_cast<unsigned long>(s_knobBadPinstrap),
        static_cast<unsigned long>(s_knobBadBtn),
        static_cast<unsigned long>(s_knob.glitchesFiltered()),
        s_lastKnobPkt.raw[0],
        s_lastKnobPkt.raw[1],
        s_lastKnobPkt.raw[2],
        s_lastKnobPkt.raw[3],
        static_cast<unsigned>(s_lastKnobPkt.rawLen),
        s_diagActive ? 1 : 0,
        static_cast<unsigned>(s_diagRing.size()),
        static_cast<unsigned long>(s_diagRing.streamSkipped()),
        static_cast<unsigned long>(s_diagDeferred),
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
    if (cmd == "OT_WIFI_OPEN") {
        s_wifi.openSetupWindow(nowMs);
        Serial.println(s_wifi.lastAck.c_str());
        return;
    }
    if (opentoy_ota::WifiProvisionState::isWifiCommandLine(cmd.c_str())) {
        s_wifi.applySerialProvisionLine(cmd.c_str(), nowMs);
        Serial.println(s_wifi.lastAck.c_str());
        return;
    }
    if (cmd.startsWith("OT_OTA_PULL ")) {
        if (!ws7_delsarte::WS7_PRIVATE_ENROLLMENT_PRESENT) {
            Serial.println("ERR OT_OTA_REJECTED reason=unprovisioned_trust_enrollment");
            return;
        }
        if (!s_slots.dualSlotAvailable) {
            Serial.println("ERR OT_OTA_REJECTED reason=no_inactive_slot");
            return;
        }
        if (!s_slots.bootloaderRollbackVerified) {
            Serial.println("ERR OT_OTA_REJECTED reason=bootloader_rollback_unverified");
            return;
        }
        if (!s_wifi.credentialsLoaded) {
            Serial.println("ERR OT_OTA_REJECTED reason=no_wifi_creds");
            return;
        }
        const String url = cmd.substring(12);
        const opentoy_ota::OtaRejectReason rc = opentoy_ota::pullSignedManifestAndFirmware(
            s_otaPolicy,
            url.c_str(),
            ws7_delsarte::WS7_TRUSTED_KEYS,
            ws7_delsarte::WS7_TRUST_KEY_COUNT,
            s_wifi.ssid,
            s_wifi.passphrase,
            s_tlsTrust,
            opentoy_ota::DownloadBudget{},
            ws7_delsarte::WS7_ALLOWED_URL_PREFIX);
        WiFi.mode(WIFI_OFF);
        if (rc == opentoy_ota::OtaRejectReason::None) {
            Serial.println("OK OT_OTA_STAGED_REBOOT_READY");
            delay(50);
            ESP.restart();
        } else {
            Serial.printf("ERR OT_OTA_REJECTED code=%u\n", static_cast<unsigned>(rc));
        }
        return;
    }
    if (cmd == "d on" || cmd == "d start") {
        s_diagRing.clear();
        s_diagDeferred = 0U;
        s_diagStartMs = nowMs;
        s_diagActive = true;
        Serial.printf("WS7_DIAG state=on window_ms=%lu tx_buf=%u ts_ms=%lu\n",
                      static_cast<unsigned long>(ws7_delsarte::KNOB_DIAG_WINDOW_MS),
                      static_cast<unsigned>(ws7_delsarte::KNOB_DIAG_TX_BUF_BYTES),
                      static_cast<unsigned long>(nowMs));
        return;
    }
    if (cmd == "d off" || cmd == "d stop") {
        s_diagActive = false;
        Serial.printf("WS7_DIAG state=off count=%u skipped=%lu deferred=%lu ts_ms=%lu\n",
                      static_cast<unsigned>(s_diagRing.size()),
                      static_cast<unsigned long>(s_diagRing.streamSkipped()),
                      static_cast<unsigned long>(s_diagDeferred),
                      static_cast<unsigned long>(nowMs));
        return;
    }
    if (cmd == "d dump") {
        const size_t n = s_diagRing.size();
        Serial.printf("WS7_DIAG_BEGIN count=%u total=%lu skipped=%lu deferred=%lu ts_ms=%lu\n",
                      static_cast<unsigned>(n),
                      static_cast<unsigned long>(s_diagRing.totalPushed()),
                      static_cast<unsigned long>(s_diagRing.streamSkipped()),
                      static_cast<unsigned long>(s_diagDeferred),
                      static_cast<unsigned long>(nowMs));
        for (size_t i = 0; i < n; ++i) {
            printDiagRecord("WS7_DIAG_REC", s_diagRing.at(i));
        }
        Serial.println("WS7_DIAG_END");
        return;
    }
    if (cmd == "d snap") {
        ws7_delsarte::ModulinoPacket snap = s_lastKnobPkt;
        if (s_knobEnabled && s_ch422gOk && s_knob.connected()) {
            snap = ws7_delsarte::pollModulinoReadOnly(
                s_knob.addr(),
                [](uint8_t addr, uint8_t out4[4]) -> size_t {
                    return readModulinoRaw4(addr, out4);
                });
        }
        ws7_delsarte::KnobDiagRecord rec{};
        rec.tsMs = nowMs;
        rec.isPhysical = true;
        rec.addr = snap.addr;
        for (size_t i = 0; i < 4U; ++i) {
            rec.raw[i] = snap.raw[i];
        }
        rec.rawLen = snap.rawLen;
        rec.pktStatus = snap.status;
        rec.rawPos = snap.position;
        rec.rawBtn = snap.rawButton;
        rec.stableBtn = s_knob.lastPressed() ? 1U : 0U;
        rec.modeBefore = s_ctrl.mode();
        rec.modeAfter = s_ctrl.mode();
        rec.gazeBefore = s_ctrl.gazeIndex();
        rec.gazeAfter = s_ctrl.gazeIndex();
        rec.action = ws7_delsarte::KnobDiagAction::Snap;
        printDiagRecord("WS7_DIAG_SNAP", rec);
        return;
    }
    if (cmd == "p") {
        const ws7_delsarte::DisplayMode modeBefore = s_ctrl.mode();
        const uint8_t gazeBefore = s_ctrl.gazeIndex();
        s_ctrl.onToggleProvenance(nowMs);
        if (s_diagActive) {
            ws7_delsarte::KnobDiagRecord rec{};
            rec.tsMs = nowMs;
            rec.isPhysical = false;
            rec.pktStatus = ws7_delsarte::ModulinoPacketStatus::Valid;
            rec.modeBefore = modeBefore;
            rec.modeAfter = s_ctrl.mode();
            rec.gazeBefore = gazeBefore;
            rec.gazeAfter = s_ctrl.gazeIndex();
            rec.action = ws7_delsarte::KnobDiagAction::SynProv;
            s_diagRing.push(rec);
        }
        Serial.printf("SYN_PROV prov=%d\n", s_ctrl.isProvenance() ? 1 : 0);
        return;
    }
    if (cmd.startsWith("t ")) {
        const int cell = cmd.substring(2).toInt();
        if (cell >= 0 && cell < ws7_pack::GAZE_COUNT) {
            const ws7_delsarte::DisplayMode modeBefore = s_ctrl.mode();
            const uint8_t gazeBefore = s_ctrl.gazeIndex();
            const int cx = (cell % 3) * 267 + 133;
            const int cy = (cell / 3) * 160 + 80;
            s_animCmdStartUs = micros();
            s_firstChangeTransferUs = 0U;
            s_trackingAnimLatency = true;
            s_ctrl.onTouch(true, cx, cy, nowMs);
            s_ctrl.tick(nowMs + 16U);
            renderPendingIfNeeded(nowMs + 16U);
            s_ctrl.onTouch(false, -1, -1, nowMs + 20U);
            if (s_diagActive) {
                ws7_delsarte::KnobDiagRecord rec{};
                rec.tsMs = nowMs;
                rec.isPhysical = false;
                rec.pktStatus = ws7_delsarte::ModulinoPacketStatus::Valid;
                rec.modeBefore = modeBefore;
                rec.modeAfter = s_ctrl.mode();
                rec.gazeBefore = gazeBefore;
                rec.gazeAfter = s_ctrl.gazeIndex();
                rec.action = ws7_delsarte::KnobDiagAction::SynTouch;
                s_diagRing.push(rec);
            }
            Serial.printf("SYN_TOUCH cell=%d gaze=%u first_draw_us=%lu\n",
                          cell, s_ctrl.gazeIndex(), static_cast<unsigned long>(s_firstChangeTransferUs));
        }
        return;
    }
    if (cmd.startsWith("k ")) {
        const int delta = cmd.substring(2).toInt();
        if (delta != 0) {
            const ws7_delsarte::DisplayMode modeBefore = s_ctrl.mode();
            const uint8_t gazeBefore = s_ctrl.gazeIndex();
            s_animCmdStartUs = micros();
            s_firstChangeTransferUs = 0U;
            s_trackingAnimLatency = true;
            s_ctrl.onKnobDelta(delta, nowMs);
            s_ctrl.tick(nowMs + 16U);
            renderPendingIfNeeded(nowMs + 16U);
            if (s_diagActive) {
                ws7_delsarte::KnobDiagRecord rec{};
                rec.tsMs = nowMs;
                rec.isPhysical = false;
                rec.pktStatus = ws7_delsarte::ModulinoPacketStatus::Valid;
                rec.delta = static_cast<int16_t>(delta);
                rec.modeBefore = modeBefore;
                rec.modeAfter = s_ctrl.mode();
                rec.gazeBefore = gazeBefore;
                rec.gazeAfter = s_ctrl.gazeIndex();
                rec.action = ws7_delsarte::KnobDiagAction::SynKnob;
                s_diagRing.push(rec);
            }
            Serial.printf("SYN_KNOB delta=%d step=%u gaze=%u first_draw_us=%lu\n",
                          delta, s_ctrl.timelineIndex(), s_ctrl.gazeIndex(),
                          static_cast<unsigned long>(s_firstChangeTransferUs));
        }
        return;
    }
}

void setup() {
    Serial.setTxBufferSize(ws7_delsarte::KNOB_DIAG_TX_BUF_BYTES);
    Serial.begin(115200);
    delay(150);

    // Keep radio OFF at boot and inspect running/inactive partition + pending-verify state BEFORE panel/I2C init.
    WiFi.mode(WIFI_OFF);
    s_slots = opentoy_ota::inspectEsp32Slots(ws7_delsarte::WS7_BOOTLOADER_ROLLBACK_ENROLLED);
    s_tlsTrust.rootCaPem = ws7_delsarte::WS7_TLS_ROOT_CA_PEM;
    s_tlsTrust.crtBundle = ws7_delsarte::WS7_TLS_CRT_BUNDLE;
    s_tlsTrust.crtBundleSize = ws7_delsarte::WS7_TLS_CRT_BUNDLE_SIZE;
    s_otaPolicy = opentoy_ota::OtaSessionPolicy(
        ws7_delsarte::makeWs7DeviceTargetSpec(
            activeLayoutId(),
            s_slots.runningOffset,
            s_slots.inactiveOffset,
            s_slots.inactiveSize,
            s_slots.bootloaderRollbackVerified));
    if (s_slots.pendingVerify) {
        s_otaPolicy.enterPendingBootVerification(millis());
    }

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

    if (ws7_delsarte::WS7_SKIP_FIRST_BOOT_CONFIRM && s_slots.pendingVerify) {
        // Private bench rollback-proof mode only: leave slot PENDING_VERIFY and trigger warm reset
        // to prove installed bootloader rollback on hardware. Never active in public builds.
        Serial.println("WS7_BENCH_UNCONFIRMED_RESET triggering reset without confirming OTA slot");
        delay(200);
        ESP.restart();
    }
}

void loop() {
    const uint32_t nowMs = millis();
    handleSerialCommands(nowMs);
    pollOptionalKnob(nowMs);
    pollTouch(nowMs);
    const ws7_delsarte::DisplayMode modeBeforeTick = s_ctrl.mode();
    const uint8_t gazeBeforeTick = s_ctrl.gazeIndex();
    s_ctrl.tick(nowMs);
    if (s_diagActive && modeBeforeTick != s_ctrl.mode() && s_ctrl.isProvenance()) {
        ws7_delsarte::KnobDiagRecord rec{};
        rec.tsMs = nowMs;
        rec.isPhysical = true;
        rec.addr = s_gt911Addr;
        rec.pktStatus = ws7_delsarte::ModulinoPacketStatus::Valid;
        rec.modeBefore = modeBeforeTick;
        rec.modeAfter = s_ctrl.mode();
        rec.gazeBefore = gazeBeforeTick;
        rec.gazeAfter = s_ctrl.gazeIndex();
        rec.action = ws7_delsarte::KnobDiagAction::TouchProvOpen;
        s_diagRing.push(rec);
    }
    renderPendingIfNeeded(nowMs);

    if (s_otaPolicy.pendingBootVerify() && !ws7_delsarte::WS7_SKIP_FIRST_BOOT_CONFIRM) {
        refreshHealthSnapshot();
        const opentoy_ota::OtaStage st = s_otaPolicy.tickHealth(nowMs, opentoy_ota::sampleBoardHealth(s_healthAdapter));
        if (st == opentoy_ota::OtaStage::Confirmed) {
            if (opentoy_ota::confirmCandidateOrRollback(s_healthAdapter, false)) {
                s_slots = opentoy_ota::inspectEsp32Slots(ws7_delsarte::WS7_BOOTLOADER_ROLLBACK_ENROLLED);
                Serial.println("OK WS7_OTA_BOOT_CONFIRMED");
            }
        } else if (st == opentoy_ota::OtaStage::RolledBack) {
            opentoy_ota::confirmCandidateOrRollback(s_healthAdapter, true);
        }
    }

    drainDiagIfEnabled(nowMs);
    delay(2);
}
