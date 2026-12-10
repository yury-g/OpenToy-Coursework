/**
 * OpenToy — Seeed Studio reTerminal E1002 Offline Delsarte Eyes Peeking Loop
 *
 * Target:  Seeed Studio reTerminal E1002 (ESP32-S3, 8MB OPI PSRAM, 7.3" 800x480 Spectra 6 ED2208)
 * Pinout:  Verified against Seeed_GFX Setup521_Seeed_reTerminal_E1002.h, ED2208_Init.h,
 *          and the owner's recovered reterminal-e1002-air-quality.yaml (GPIO3 INPUT_PULLUP inverted):
 *          - EPD HSPI: SCK=7, MOSI=9, CS=10, DC=11, RST=12, BUSY=13 (SD_CS=14 held HIGH)
 *          - Top buttons (active-LOW, INPUT_PULLUP + RTC pull-up for EXT1 wake):
 *              GPIO 3 (Green)   -> Toggle Provenance card <-> Return to active artwork frame
 *              GPIO 4 (White-L) -> Pause / Resume 60 s auto-advance (or Return from provenance)
 *              GPIO 5 (White-R) -> Step to next artwork pose (or Return from provenance)
 *          - User LED (active-LOW): GPIO 6
 *
 * Source Artwork:
 *   Chart VIII: Attitudes of the Eyeball, Genevieve Stebbins,
 *   Delsarte System of Dramatic Expression (New York: Edgar S. Werner, 1886, public domain;
 *   illustrator uncertain / undocumented in 1886 edition).
 *
 * Display & Refresh Policy:
 * - Native 800x480 Spectra 6 (ED2208), existing manufacturer full-refresh waveform ONLY.
 * - Default loop displays 9 unique artwork-only gaze images on the canonical 10-step
 *   clockwise timeline (Center -> Top -> Top-Right -> Right -> Bottom-Right -> Bottom ->
 *   Bottom-Left -> Left -> Top-Left -> Top -> wrap to Center) with ZERO labels or overlays.
 * - Provenance appears ONLY via verified physical button press (GPIO 3) and returns cleanly.
 * - Retains 60 s ESP32-S3 deep sleep hold AFTER refresh and EPD deep sleep complete.
 * - 100% offline: no Wi-Fi, no BLE, no camera, no tracking.
 */

#include <Arduino.h>
#include <SPI.h>
#include <driver/rtc_io.h>
#include <esp_heap_caps.h>
#include <esp_sleep.h>
#include <miniz.h>

#include "DelsarteLoopLogic.h"
#include "delsarte_loop_pack.h"

SET_LOOP_TASK_STACK_SIZE(16 * 1024);

namespace {

constexpr const char *APP_NAME = "OpenToy reTerminal E1002 Delsarte Clockwise Nine-Gaze";
constexpr const char *APP_VERSION = "2.1.0";
constexpr const char *APP_DATE = "2026-12-09";

// Official Seeed_GFX Setup521_Seeed_reTerminal_E1002.h EPD pins
constexpr int PIN_EPD_SCK  = 7;
constexpr int PIN_EPD_MOSI = 9;
constexpr int PIN_EPD_CS   = 10;
constexpr int PIN_EPD_DC   = 11;
constexpr int PIN_EPD_RST  = 12;
constexpr int PIN_EPD_BUSY = 13;
constexpr int PIN_SD_CS    = 14; // Keep microSD deselected on shared SPI bus
constexpr int PIN_USER_LED = 6;  // Active-LOW status LED

constexpr uint64_t US_PER_SECOND = 1000000ULL;

RTC_DATA_ATTR delsarte::LoopState rtc_state = {0, 0, 0, false, false, 0};

SPIClass epdSpi(HSPI);
const SPISettings kEpdSpiSettings(4000000UL, MSBFIRST, SPI_MODE0);

struct EpdTiming {
    uint32_t initMs = 0;
    uint32_t spiXferMs = 0;
    uint32_t busyRefreshMs = 0;
    uint32_t pofSleepMs = 0;
    bool initOk = false;
    bool refreshOk = false;
    bool pofOk = false;
};

void epdCmd(uint8_t cmd) {
    digitalWrite(PIN_EPD_DC, LOW);
    digitalWrite(PIN_EPD_CS, LOW);
    epdSpi.beginTransaction(kEpdSpiSettings);
    epdSpi.transfer(cmd);
    epdSpi.endTransaction();
    digitalWrite(PIN_EPD_CS, HIGH);
}

void epdData(uint8_t val) {
    digitalWrite(PIN_EPD_DC, HIGH);
    digitalWrite(PIN_EPD_CS, LOW);
    epdSpi.beginTransaction(kEpdSpiSettings);
    epdSpi.transfer(val);
    epdSpi.endTransaction();
    digitalWrite(PIN_EPD_CS, HIGH);
}

void epdDataBuf(const uint8_t *buf, size_t len) {
    digitalWrite(PIN_EPD_DC, HIGH);
    digitalWrite(PIN_EPD_CS, LOW);
    epdSpi.beginTransaction(kEpdSpiSettings);
    size_t sent = 0;
    while (sent < len) {
        const size_t chunk = (len - sent > 4096) ? 4096 : (len - sent);
        epdSpi.writeBytes(buf + sent, chunk);
        sent += chunk;
    }
    epdSpi.endTransaction();
    digitalWrite(PIN_EPD_CS, HIGH);
}

bool epdWaitBusy(uint32_t timeoutMs) {
    const uint32_t t0 = millis();
    delay(10);
    while (digitalRead(PIN_EPD_BUSY) == LOW) {
        if (millis() - t0 >= timeoutMs) {
            return false;
        }
        delay(10);
    }
    return true;
}

bool epdInit(uint32_t &initMs) {
    const uint32_t t0 = millis();

    pinMode(PIN_SD_CS, OUTPUT);
    digitalWrite(PIN_SD_CS, HIGH);

    pinMode(PIN_EPD_CS, OUTPUT);
    pinMode(PIN_EPD_DC, OUTPUT);
    pinMode(PIN_EPD_RST, OUTPUT);
    pinMode(PIN_EPD_BUSY, INPUT);
    digitalWrite(PIN_EPD_CS, HIGH);
    digitalWrite(PIN_EPD_DC, HIGH);

    epdSpi.begin(PIN_EPD_SCK, -1, PIN_EPD_MOSI, PIN_EPD_CS);

    // Exact Seeed_GFX ED2208_Init.h reset & manufacturer waveform initialization (full refresh only)
    digitalWrite(PIN_EPD_RST, LOW);
    delay(20);
    digitalWrite(PIN_EPD_RST, HIGH);
    delay(10);

    epdCmd(0xAA); // CMDH
    epdData(0x49); epdData(0x55); epdData(0x20); epdData(0x08); epdData(0x09); epdData(0x18);

    epdCmd(0x01); // EPD_PWRR
    epdData(0x3F); epdData(0x00); epdData(0x32); epdData(0x2A); epdData(0x0E); epdData(0x2A);

    epdCmd(0x00); // EPD_PSR
    epdData(0x5F); epdData(0x69);

    epdCmd(0x03); // EPD_POFS
    epdData(0x00); epdData(0x54); epdData(0x00); epdData(0x44);

    epdCmd(0x05); // EPD_BTST1
    epdData(0x40); epdData(0x1F); epdData(0x1F); epdData(0x2C);

    epdCmd(0x06); // EPD_BTST2
    epdData(0x6F); epdData(0x1F); epdData(0x16); epdData(0x25);

    epdCmd(0x08); // EPD_BTST3
    epdData(0x6F); epdData(0x1F); epdData(0x1F); epdData(0x22);

    epdCmd(0x13); // IPC
    epdData(0x00); epdData(0x04);

    epdCmd(0x30); // EPD_PLL
    epdData(0x02);

    epdCmd(0x41); // TSE
    epdData(0x00);

    epdCmd(0x50); // EPD_CDI
    epdData(0x3F);

    epdCmd(0x60); // EPD_TCON
    epdData(0x02); epdData(0x00);

    epdCmd(0x61); // EPD_TRES (800 x 480)
    epdData((DELSARTE_W >> 8) & 0xFF);
    epdData(DELSARTE_W & 0xFF);
    epdData((DELSARTE_H >> 8) & 0xFF);
    epdData(DELSARTE_H & 0xFF);

    epdCmd(0x82); // EPD_VDCS
    epdData(0x1E);

    epdCmd(0x84); // EPD_T_VDCS
    epdData(0x01);

    epdCmd(0x86); // AGID
    epdData(0x00);

    epdCmd(0xE3); // EPD_PWS
    epdData(0x2F);

    epdCmd(0xE0); // CCSET
    epdData(0x00);

    epdCmd(0xE6); // TSSET
    epdData(0x00);

    epdCmd(0x04); // EPD_PON
    const bool ok = epdWaitBusy(15000);
    initMs = millis() - t0;
    return ok;
}

void epdDisplayFrame(const uint8_t *raw4bpp, EpdTiming &timing) {
    const uint32_t tXfer = millis();
    epdCmd(0x10); // EPD_DTM (4-bit Spectra 6 packed nibbles: 400 bytes/row x 480 rows)
    epdDataBuf(raw4bpp, DELSARTE_RAW_FRAME_BYTES);
    timing.spiXferMs = millis() - tXfer;

    const uint32_t tDrf = millis();
    epdCmd(0x12); // EPD_DRF (full refresh using manufacturer waveform)
    epdData(0x00);
    delay(1);
    timing.refreshOk = epdWaitBusy(45000);
    timing.busyRefreshMs = millis() - tDrf;

    const uint32_t tPof = millis();
    epdCmd(0x02); // EPD_POF
    epdData(0x00);
    delay(1);
    timing.pofOk = epdWaitBusy(5000);

    epdCmd(0x07); // EPD_DSLP
    epdData(0xA5);
    delay(5);
    timing.pofSleepMs = millis() - tPof;

    epdSpi.end();
}

void blinkLed(uint8_t count, uint16_t onMs, uint16_t offMs) {
    for (uint8_t i = 0; i < count; ++i) {
        digitalWrite(PIN_USER_LED, LOW);
        delay(onMs);
        digitalWrite(PIN_USER_LED, HIGH);
        if (i + 1 < count) {
            delay(offMs);
        }
    }
}

void waitDebouncedButtonRelease(uint32_t maxWaitMs) {
    delsarte::ActiveLowDebouncer dbG(50U);
    delsarte::ActiveLowDebouncer dbL(50U);
    delsarte::ActiveLowDebouncer dbR(50U);
    const uint32_t tStart = millis();
    dbG.reset(digitalRead(delsarte::PIN_BTN_GREEN) == HIGH, tStart);
    dbL.reset(digitalRead(delsarte::PIN_BTN_WHITE_L) == HIGH, tStart);
    dbR.reset(digitalRead(delsarte::PIN_BTN_WHITE_R) == HIGH, tStart);

    while (millis() - tStart < maxWaitMs) {
        const uint32_t now = millis();
        dbG.update(digitalRead(delsarte::PIN_BTN_GREEN) == HIGH, now);
        dbL.update(digitalRead(delsarte::PIN_BTN_WHITE_L) == HIGH, now);
        dbR.update(digitalRead(delsarte::PIN_BTN_WHITE_R) == HIGH, now);
        if (dbG.isStableReleased(now) && dbL.isStableReleased(now) && dbR.isStableReleased(now)) {
            return;
        }
        delay(5);
    }
}

void configureButtonWakeAndSleep(bool enableTimerWake, uint16_t holdSeconds) {
    waitDebouncedButtonRelease(3000U);

    const gpio_num_t wakePins[] = {
        static_cast<gpio_num_t>(delsarte::PIN_BTN_GREEN),
        static_cast<gpio_num_t>(delsarte::PIN_BTN_WHITE_L),
        static_cast<gpio_num_t>(delsarte::PIN_BTN_WHITE_R),
    };
    uint64_t mask = 0;
    for (gpio_num_t pin : wakePins) {
        rtc_gpio_init(pin);
        rtc_gpio_set_direction(pin, RTC_GPIO_MODE_INPUT_ONLY);
        rtc_gpio_pullup_en(pin);
        rtc_gpio_pulldown_dis(pin);
        mask |= (1ULL << static_cast<uint32_t>(pin));
    }

    esp_sleep_enable_ext1_wakeup(mask, ESP_EXT1_WAKEUP_ANY_LOW);
    if (enableTimerWake) {
        const uint64_t hold = (holdSeconds < delsarte::MIN_SAFE_HOLD_SECONDS)
                                  ? delsarte::MIN_SAFE_HOLD_SECONDS
                                  : holdSeconds;
        esp_sleep_enable_timer_wakeup(hold * US_PER_SECOND);
    }
    esp_deep_sleep_start();
}

} // namespace

void setup() {
    rtc_gpio_deinit(static_cast<gpio_num_t>(delsarte::PIN_BTN_GREEN));
    rtc_gpio_deinit(static_cast<gpio_num_t>(delsarte::PIN_BTN_WHITE_L));
    rtc_gpio_deinit(static_cast<gpio_num_t>(delsarte::PIN_BTN_WHITE_R));

    pinMode(delsarte::PIN_BTN_GREEN, INPUT_PULLUP);
    pinMode(delsarte::PIN_BTN_WHITE_L, INPUT_PULLUP);
    pinMode(delsarte::PIN_BTN_WHITE_R, INPUT_PULLUP);
    pinMode(PIN_USER_LED, OUTPUT);
    digitalWrite(PIN_USER_LED, HIGH); // LED off until refresh starts

    Serial.begin(115200);
    delay(250);

    const int rawG3 = digitalRead(delsarte::PIN_BTN_GREEN);
    const int rawG4 = digitalRead(delsarte::PIN_BTN_WHITE_L);
    const int rawG5 = digitalRead(delsarte::PIN_BTN_WHITE_R);

    const esp_sleep_wakeup_cause_t cause = esp_sleep_get_wakeup_cause();
    const uint64_t ext1Mask = (cause == ESP_SLEEP_WAKEUP_EXT1) ? esp_sleep_get_ext1_wakeup_status() : 0ULL;

    delsarte::WakeEvent wakeEv = delsarte::WakeEvent::ColdBoot;
    const char *wakeCauseStr = "cold_or_reset";
    if (cause == ESP_SLEEP_WAKEUP_TIMER) {
        wakeEv = delsarte::WakeEvent::Timer;
        wakeCauseStr = "timer";
    } else if (cause == ESP_SLEEP_WAKEUP_EXT1) {
        wakeEv = delsarte::decodeExt1Mask(ext1Mask);
        wakeCauseStr = "ext1_button";
    }

    const delsarte::StepOutcome outcome = delsarte::stepDelsarteLoop(
        rtc_state,
        wakeEv,
        DELSARTE_TIMELINE,
        DELSARTE_TIMELINE_LENGTH,
        DELSARTE_ARTWORK_COUNT,
        DELSARTE_PROVENANCE_INDEX,
        delsarte::MIN_SAFE_HOLD_SECONDS);

    const DelsarteFrameMeta &meta = DELSARTE_FRAMES[outcome.frameToDisplay];

    Serial.println();
    Serial.println("=== OpenToy reTerminal E1002 Delsarte Clockwise Nine-Gaze ===");
    Serial.printf("app=\"%s\" version=%s date=%s\n", APP_NAME, APP_VERSION, APP_DATE);
    Serial.printf("chip=%s rev=%u flash_bytes=%u psram_found=%d psram_bytes=%u\n",
                  ESP.getChipModel(),
                  ESP.getChipRevision(),
                  ESP.getFlashChipSize(),
                  psramFound() ? 1 : 0,
                  ESP.getPsramSize());
    Serial.printf("network=offline camera=none tracking=none refresh_mode=full_only_ed2208\n");
    Serial.printf("btn_polarity=active_low_pullup btn_raw_g3=%d btn_raw_g4=%d btn_raw_g5=%d\n",
                  rawG3, rawG4, rawG5);
    Serial.printf("wakeup=%s ext1_mask=0x%llx action=%s render_count=%lu\n",
                  wakeCauseStr,
                  static_cast<unsigned long long>(ext1Mask),
                  outcome.actionLabel,
                  static_cast<unsigned long>(rtc_state.renderCount));
    Serial.printf("state timeline_step=%u/%u artwork_idx=%u/%u showing_provenance=%d paused=%d needs_refresh=%d\n",
                  static_cast<unsigned>(rtc_state.timelineIndex + 1),
                  static_cast<unsigned>(DELSARTE_TIMELINE_LENGTH),
                  static_cast<unsigned>(rtc_state.artworkIndex + 1),
                  static_cast<unsigned>(DELSARTE_ARTWORK_COUNT),
                  rtc_state.showingProvenance ? 1 : 0,
                  rtc_state.paused ? 1 : 0,
                  outcome.needsRefresh ? 1 : 0);
    Serial.printf("frame idx=%u slug=%s is_provenance=%d comp_bytes=%lu raw_bytes=%u pack_sha256=%.16s\n",
                  static_cast<unsigned>(outcome.frameToDisplay),
                  meta.slug,
                  meta.is_provenance ? 1 : 0,
                  static_cast<unsigned long>(meta.comp_len),
                  static_cast<unsigned>(DELSARTE_RAW_FRAME_BYTES),
                  DELSARTE_PACK_SHA256);

    if (outcome.needsRefresh) {
        digitalWrite(PIN_USER_LED, LOW); // Active-LOW LED ON during active e-paper refresh

        uint8_t *frameBuf = static_cast<uint8_t *>(
            heap_caps_malloc(DELSARTE_RAW_FRAME_BYTES, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
        if (!frameBuf) {
            frameBuf = static_cast<uint8_t *>(malloc(DELSARTE_RAW_FRAME_BYTES));
        }

        if (!frameBuf) {
            Serial.println("error=framebuffer_alloc_failed");
        } else {
            const uint32_t td0 = millis();
            tinfl_decompressor *decomp =
                static_cast<tinfl_decompressor *>(calloc(1, sizeof(tinfl_decompressor)));
            size_t inBytes = meta.comp_len;
            size_t outBytes = DELSARTE_RAW_FRAME_BYTES;
            tinfl_status zst = TINFL_STATUS_FAILED;
            if (decomp) {
                tinfl_init(decomp);
                zst = tinfl_decompress(
                    decomp,
                    DELSARTE_PACK_BLOB + meta.offset,
                    &inBytes,
                    frameBuf,
                    frameBuf,
                    &outBytes,
                    TINFL_FLAG_PARSE_ZLIB_HEADER | TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF);
                free(decomp);
            }
            const uint32_t decodeMs = millis() - td0;
            const bool decodeOk = (zst == TINFL_STATUS_DONE && outBytes == DELSARTE_RAW_FRAME_BYTES);
            Serial.printf("timing_decode ok=%d status=%d bytes=%u decode_ms=%lu\n",
                          decodeOk ? 1 : 0,
                          static_cast<int>(zst),
                          static_cast<unsigned>(outBytes),
                          static_cast<unsigned long>(decodeMs));

            if (decodeOk) {
                EpdTiming t;
                t.initOk = epdInit(t.initMs);
                Serial.printf("timing_epd_init ok=%d init_ms=%lu busy_pin=%d\n",
                              t.initOk ? 1 : 0,
                              static_cast<unsigned long>(t.initMs),
                              digitalRead(PIN_EPD_BUSY));
                Serial.flush();

                if (t.initOk) {
                    epdDisplayFrame(frameBuf, t);
                    Serial.printf(
                        "timing_epd_refresh ok=%d pof_ok=%d spi_xfer_ms=%lu busy_refresh_ms=%lu "
                        "pof_sleep_ms=%lu total_epd_ms=%lu documented_typical_refresh_s=15-20 epd_deep_sleep=1\n",
                        t.refreshOk ? 1 : 0,
                        t.pofOk ? 1 : 0,
                        static_cast<unsigned long>(t.spiXferMs),
                        static_cast<unsigned long>(t.busyRefreshMs),
                        static_cast<unsigned long>(t.pofSleepMs),
                        static_cast<unsigned long>(t.initMs + t.spiXferMs + t.busyRefreshMs + t.pofSleepMs));
                }
            }
            free(frameBuf);
        }
        digitalWrite(PIN_USER_LED, HIGH);
    } else {
        // Pause/resume without unnecessary e-paper wear: brief LED acknowledgement
        blinkLed(rtc_state.paused ? 2 : 1, 90, 90);
        Serial.println("timing_epd_refresh skipped=1 reason=preserve_current_image");
    }

    Serial.printf("state=deep_sleep hold_after_refresh_s=%u timer_wake=%d btn_wake_gpios=3,4,5\n",
                  static_cast<unsigned>(outcome.holdSeconds),
                  outcome.enableTimerWake ? 1 : 0);
    Serial.flush();
    delay(150);

    configureButtonWakeAndSleep(outcome.enableTimerWake, outcome.holdSeconds);
}

void loop() {
    // Intentionally empty: setup() performs one deterministic state transition and sleeps.
}
