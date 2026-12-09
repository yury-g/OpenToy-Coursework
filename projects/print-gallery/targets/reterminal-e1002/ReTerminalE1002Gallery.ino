/**
 * OpenToy — Seeed Studio reTerminal E1002 Offline 6-Color Spectra 6 Gallery (17 Slides)
 *
 * Target:  Seeed Studio reTerminal E1002 (ESP32-S3, 8MB OPI PSRAM, 7.3" 800x480 Spectra 6 ED2208)
 * Pinout:  Exact Seeed_GFX Setup521_Seeed_reTerminal_E1002.h + Seeed reTerminal E-Series docs:
 *          EPD SPI (HSPI): SCK=7, MOSI=9, CS=10, DC=11, RST=12, BUSY=13 (SD_CS=14 held HIGH)
 *          Buttons (active-LOW, RTC wake): Green=GPIO 3 (Next), White1=GPIO 4 (Prev), White2=GPIO 5 (Next)
 *          User LED (active-LOW): GPIO 6 (ON while refreshing, OFF in deep sleep)
 *
 * Slides (17 total, 100% offline, zlib-compressed in PROGMEM -> decompressed via ESP32-S3 ROM miniz):
 * - 0:     Flammarion Engraving (1888, public domain; The Public Domain Review)
 * - 1..7:  7 Augustus L. Jansson / Queen City Printing Ink Co. specimen prints (1903-1907, public domain)
 * - 8..16: 9 Delsarte "Attitudes of the Eyeball" plates (Genevieve Stebbins, 1886, public domain)
 *
 * Behavior:
 * - On cold boot, displays Slide 0 (Flammarion Engraving), then shuffles all 17 slides randomly
 *   without back-to-back repeats in RTC_DATA_ATTR memory.
 * - Advances automatically every 60 s via ESP32-S3 deep sleep timer wakeup.
 * - Pressing any of the 3 top physical buttons wakes the ESP32-S3 immediately from deep sleep:
 *     GPIO 3 (Green)  -> Next slide
 *     GPIO 4 (White)  -> Previous slide
 *     GPIO 5 (White)  -> Next slide
 * - EPD panel is powered off (0x02) and placed into deep sleep (0x07 0xA5) after every refresh.
 */

#include <Arduino.h>
#include <SPI.h>
#include <driver/rtc_io.h>
#include <esp_heap_caps.h>
#include <esp_random.h>
#include <esp_sleep.h>
#include <miniz.h>

#include "spectra6_gallery.h"

SET_LOOP_TASK_STACK_SIZE(16 * 1024);

namespace {

constexpr const char *APP_NAME = "OpenToy reTerminal E1002 Spectra6 Gallery";
constexpr const char *APP_VERSION = "0.1.0";
constexpr const char *APP_DATE = "2026-12-09";

// Official Seeed_GFX Setup521_Seeed_reTerminal_E1002.h pins
constexpr int PIN_EPD_SCK  = 7;
constexpr int PIN_EPD_MOSI = 9;
constexpr int PIN_EPD_CS   = 10;
constexpr int PIN_EPD_DC   = 11;
constexpr int PIN_EPD_RST  = 12;
constexpr int PIN_EPD_BUSY = 13;
constexpr int PIN_SD_CS    = 14; // Keep microSD deselected on shared SPI bus

// Official reTerminal E1002 top user buttons (active-LOW, all valid ESP32-S3 RTC GPIOs)
constexpr int PIN_BTN_GREEN = 3; // Next slide
constexpr int PIN_BTN_PREV  = 4; // Previous slide
constexpr int PIN_BTN_NEXT  = 5; // Next slide
constexpr int PIN_USER_LED  = 6; // Active-LOW green LED

constexpr uint64_t SLEEP_SECONDS = 60ULL;
constexpr uint64_t US_PER_SECOND = 1000000ULL;
constexpr uint32_t RTC_MAGIC = 0xE10026A1U;

RTC_DATA_ATTR uint32_t rtc_magic = 0;
RTC_DATA_ATTR uint8_t rtc_bag[E1002_SLIDE_COUNT] = {0};
RTC_DATA_ATTR int8_t rtc_pos = 0;
RTC_DATA_ATTR uint8_t rtc_last_slide = 0xFF;
RTC_DATA_ATTR uint32_t rtc_slide_count = 0;

SPIClass epdSpi(HSPI);
const SPISettings kEpdSpiSettings(4000000UL, MSBFIRST, SPI_MODE0);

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
    // Stream in 4 KiB chunks cleanly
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

bool epdInit() {
    pinMode(PIN_SD_CS, OUTPUT);
    digitalWrite(PIN_SD_CS, HIGH); // Keep shared SPI SD slot deselected

    pinMode(PIN_EPD_CS, OUTPUT);
    pinMode(PIN_EPD_DC, OUTPUT);
    pinMode(PIN_EPD_RST, OUTPUT);
    pinMode(PIN_EPD_BUSY, INPUT);
    digitalWrite(PIN_EPD_CS, HIGH);
    digitalWrite(PIN_EPD_DC, HIGH);

    epdSpi.begin(PIN_EPD_SCK, -1, PIN_EPD_MOSI, PIN_EPD_CS);

    // Exact Seeed_GFX ED2208_Init.h reset & register initialization sequence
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
    epdData((E1002_W >> 8) & 0xFF);
    epdData(E1002_W & 0xFF);
    epdData((E1002_H >> 8) & 0xFF);
    epdData(E1002_H & 0xFF);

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
    return epdWaitBusy(15000);
}

bool epdDisplayFrame(const uint8_t *raw4bpp, uint32_t &refreshMs) {
    epdCmd(0x10); // EPD_DTM (4-bit Spectra 6 packed nibbles: 400 bytes/row x 480 rows)
    epdDataBuf(raw4bpp, E1002_RAW_FRAME_BYTES);

    const uint32_t t0 = millis();
    epdCmd(0x12); // EPD_DRF
    epdData(0x00);
    delay(1);
    const bool ok = epdWaitBusy(45000);
    refreshMs = millis() - t0;

    // Power off panel (EPD_POF) and enter EPD deep sleep (EPD_DSLP)
    epdCmd(0x02);
    epdData(0x00);
    delay(1);
    epdWaitBusy(5000);

    epdCmd(0x07);
    epdData(0xA5);
    delay(5);

    epdSpi.end();
    return ok;
}

void reshuffleBag(uint8_t avoidFirst, bool forceFlammarionFirst) {
    for (uint8_t i = 0; i < E1002_SLIDE_COUNT; ++i) {
        rtc_bag[i] = i;
    }
    for (int i = E1002_SLIDE_COUNT - 1; i > 0; --i) {
        const uint32_t j = esp_random() % static_cast<uint32_t>(i + 1);
        const uint8_t tmp = rtc_bag[i];
        rtc_bag[i] = rtc_bag[j];
        rtc_bag[j] = tmp;
    }
    if (forceFlammarionFirst && rtc_bag[0] != 0) {
        for (uint8_t k = 1; k < E1002_SLIDE_COUNT; ++k) {
            if (rtc_bag[k] == 0) {
                rtc_bag[k] = rtc_bag[0];
                rtc_bag[0] = 0;
                break;
            }
        }
    } else if (avoidFirst < E1002_SLIDE_COUNT && rtc_bag[0] == avoidFirst) {
        const uint8_t swapIdx = 1 + (esp_random() % (E1002_SLIDE_COUNT - 1));
        const uint8_t tmp = rtc_bag[0];
        rtc_bag[0] = rtc_bag[swapIdx];
        rtc_bag[swapIdx] = tmp;
    }
    rtc_pos = 0;
    rtc_magic = RTC_MAGIC;
}

uint8_t selectSlide(int stepDir) {
    if (rtc_magic != RTC_MAGIC) {
        reshuffleBag(0xFF, true);
        rtc_pos = 0;
    } else if (stepDir < 0) {
        rtc_pos--;
        if (rtc_pos < 0) {
            rtc_pos = static_cast<int8_t>(E1002_SLIDE_COUNT - 1);
        }
    } else {
        rtc_pos++;
        if (rtc_pos >= static_cast<int8_t>(E1002_SLIDE_COUNT)) {
            reshuffleBag(rtc_last_slide, false);
        }
    }
    const uint8_t slide = rtc_bag[rtc_pos];
    rtc_last_slide = slide;
    rtc_slide_count++;
    return slide;
}

void configureButtonWakeAndSleep() {
    // Wait briefly for user to release any held button so deep sleep does not immediately re-trigger
    const uint32_t waitStart = millis();
    while ((digitalRead(PIN_BTN_GREEN) == LOW ||
            digitalRead(PIN_BTN_PREV) == LOW ||
            digitalRead(PIN_BTN_NEXT) == LOW) &&
           (millis() - waitStart < 3000)) {
        delay(20);
    }

    // Configure RTC pull-ups on GPIO 3, 4, 5 for reliable active-LOW EXT1 wakeup
    const gpio_num_t wakePins[] = {
        static_cast<gpio_num_t>(PIN_BTN_GREEN),
        static_cast<gpio_num_t>(PIN_BTN_PREV),
        static_cast<gpio_num_t>(PIN_BTN_NEXT),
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
    esp_sleep_enable_timer_wakeup(SLEEP_SECONDS * US_PER_SECOND);
    esp_deep_sleep_start();
}

} // namespace

void setup() {
    // Release RTC hold if waking from deep sleep so digitalRead works cleanly
    rtc_gpio_deinit(static_cast<gpio_num_t>(PIN_BTN_GREEN));
    rtc_gpio_deinit(static_cast<gpio_num_t>(PIN_BTN_PREV));
    rtc_gpio_deinit(static_cast<gpio_num_t>(PIN_BTN_NEXT));

    pinMode(PIN_BTN_GREEN, INPUT_PULLUP);
    pinMode(PIN_BTN_PREV, INPUT_PULLUP);
    pinMode(PIN_BTN_NEXT, INPUT_PULLUP);
    pinMode(PIN_USER_LED, OUTPUT);
    digitalWrite(PIN_USER_LED, LOW); // Active-LOW LED ON during refresh

    Serial.begin(115200);
    delay(250);

    const esp_sleep_wakeup_cause_t cause = esp_sleep_get_wakeup_cause();
    const uint64_t ext1Mask = (cause == ESP_SLEEP_WAKEUP_EXT1) ? esp_sleep_get_ext1_wakeup_status() : 0;

    int stepDir = +1;
    const char *wakeReason = "cold_or_reset";
    if (cause == ESP_SLEEP_WAKEUP_TIMER) {
        wakeReason = "timer";
        stepDir = +1;
    } else if (cause == ESP_SLEEP_WAKEUP_EXT1) {
        if (ext1Mask & (1ULL << PIN_BTN_PREV)) {
            wakeReason = "btn_prev_gpio4";
            stepDir = -1;
        } else if (ext1Mask & (1ULL << PIN_BTN_GREEN)) {
            wakeReason = "btn_green_gpio3";
            stepDir = +1;
        } else if (ext1Mask & (1ULL << PIN_BTN_NEXT)) {
            wakeReason = "btn_next_gpio5";
            stepDir = +1;
        } else {
            wakeReason = "btn_ext1";
            stepDir = +1;
        }
    }

    const uint8_t slideIdx = selectSlide(stepDir);
    const E1002SlideMeta &meta = E1002_SLIDES[slideIdx];

    Serial.println();
    Serial.println("=== OpenToy reTerminal E1002 Spectra 6 Gallery ===");
    Serial.printf("app=%s version=%s date=%s\n", APP_NAME, APP_VERSION, APP_DATE);
    Serial.printf("chip=%s rev=%u flash_bytes=%u psram_found=%d psram_bytes=%u\n",
                  ESP.getChipModel(),
                  ESP.getChipRevision(),
                  ESP.getFlashChipSize(),
                  psramFound() ? 1 : 0,
                  ESP.getPsramSize());
    Serial.printf("network=offline wakeup=%s ext1_mask=0x%llx slide_num=%lu slide_idx=%u/%u label=\"%s\"\n",
                  wakeReason,
                  static_cast<unsigned long long>(ext1Mask),
                  static_cast<unsigned long>(rtc_slide_count),
                  static_cast<unsigned>(slideIdx + 1),
                  static_cast<unsigned>(E1002_SLIDE_COUNT),
                  meta.label);
    Serial.printf("pack_sha256=%.16s comp_bytes=%lu raw_bytes=%u sleep_s=%llu\n",
                  E1002_PACK_SHA256,
                  static_cast<unsigned long>(meta.comp_len),
                  static_cast<unsigned>(E1002_RAW_FRAME_BYTES),
                  static_cast<unsigned long long>(SLEEP_SECONDS));

    // Allocate 192 KiB 4-bit Spectra 6 framebuffer (prefer PSRAM, fallback internal)
    uint8_t *frameBuf = static_cast<uint8_t *>(heap_caps_malloc(E1002_RAW_FRAME_BYTES, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (!frameBuf) {
        frameBuf = static_cast<uint8_t *>(malloc(E1002_RAW_FRAME_BYTES));
    }

    if (!frameBuf) {
        Serial.println("error=framebuffer_alloc_failed");
    } else {
        const uint32_t td0 = millis();
        // Heap-allocate tinfl_decompressor (~11 KiB) so loopTask stack never overflows
        tinfl_decompressor *decomp = static_cast<tinfl_decompressor *>(calloc(1, sizeof(tinfl_decompressor)));
        size_t inBytes = meta.comp_len;
        size_t outBytes = E1002_RAW_FRAME_BYTES;
        tinfl_status zst = TINFL_STATUS_FAILED;
        if (decomp) {
            tinfl_init(decomp);
            zst = tinfl_decompress(
                decomp,
                E1002_PACK_BLOB + meta.offset,
                &inBytes,
                frameBuf,
                frameBuf,
                &outBytes,
                TINFL_FLAG_PARSE_ZLIB_HEADER | TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF);
            free(decomp);
        }
        const uint32_t decompMs = millis() - td0;
        const bool decompOk = (zst == TINFL_STATUS_DONE && outBytes == E1002_RAW_FRAME_BYTES);
        Serial.printf("step=decompress ok=%d status=%d bytes=%u ms=%lu\n",
                      decompOk ? 1 : 0,
                      static_cast<int>(zst),
                      static_cast<unsigned>(outBytes),
                      static_cast<unsigned long>(decompMs));

        if (decompOk) {
            Serial.println("step=epd.init start");
            const bool initOk = epdInit();
            Serial.printf("step=epd.init done ok=%d busy_pin=%d\n", initOk ? 1 : 0, digitalRead(PIN_EPD_BUSY));

            if (initOk) {
                Serial.println("step=epd.display start");
                Serial.flush();
                uint32_t refreshMs = 0;
                const bool dispOk = epdDisplayFrame(frameBuf, refreshMs);
                Serial.printf("step=epd.display done ok=%d elapsed_ms=%lu epd_deep_sleep=1\n",
                              dispOk ? 1 : 0,
                              static_cast<unsigned long>(refreshMs));
            }
        }
        free(frameBuf);
    }

    digitalWrite(PIN_USER_LED, HIGH); // LED OFF before deep sleep
    Serial.printf("state=deep_sleep next_wakeup_s=%llu btn_wake_gpios=3,4,5\n",
                  static_cast<unsigned long long>(SLEEP_SECONDS));
    Serial.flush();
    delay(150);

    configureButtonWakeAndSleep();
}

void loop() {
    // Intentionally empty: setup() displays one slide and sleeps until button press or 60 s timer.
}
