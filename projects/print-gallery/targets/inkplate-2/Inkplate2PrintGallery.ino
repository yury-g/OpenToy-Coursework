/**
 * OpenToy — Soldered Inkplate 2 Offline Historical Print Gallery (16 Slides)
 *
 * Target:  Soldered Inkplate 2 (ESP32-D0WD-V3, 2.13" 212x104 black/white/red EPD)
 * Board:   Inkplate_Boards:esp32:Inkplate2 (PartitionScheme=huge_app)
 * Library: Soldered InkplateLibrary 11.2.3
 *
 * Slides (16 total, 100% offline in PROGMEM):
 * - 0..8:  9 cropped eye attitudes from Chart VIII ("Attitudes of the Eyeball"),
 *          Genevieve Stebbins, Delsarte System of Dramatic Expression (1886, public domain).
 * - 9..15: 7 specimen prints by Augustus L. Jansson for The Queen City Printing Ink Co.
 *          (1903-1907, public domain; The Public Domain Review collection:
 *          https://publicdomainreview.org/collection/augustus-janssons-queen-city-ink-adverts-1903-1907/),
 *          rendered as tri-color 212x104 letterpress cards.
 *
 * Behavior:
 * - 100% offline: no Wi-Fi, Bluetooth, downloads, or credentials.
 * - Uses an RTC-persisted Fisher-Yates shuffle bag seeded via ESP32 hardware SAR ADC
 *   entropy so all 16 slides appear in random order with zero back-to-back repeats.
 * - Runs one manufacturer-supported full refresh (display.display(), putting the EPD
 *   panel into deep sleep), then enters ESP32 timer deep sleep for 60 seconds.
 * - Pressing RESET wakes and advances immediately to the next slide.
 */

#ifndef ARDUINO_INKPLATE2
#error "Wrong board selected. Choose Soldered Inkplate2 (Inkplate_Boards:esp32:Inkplate2)."
#endif

#include <Inkplate.h>
#include <bootloader_random.h>
#include <esp_sleep.h>
#include <esp_system.h>

#include "delsarte_eyes.h"
#include "jansson_prints.h"

static constexpr const char *APP_NAME = "OpenToy Inkplate 2 Print Gallery";
static constexpr const char *APP_VERSION = "0.3.0";
static constexpr const char *APP_DATE = "2026-12-08";

static constexpr uint8_t TOTAL_SLIDES = DELSARTE_EYE_COUNT + JANSSON_PRINT_COUNT; // 9 + 7 = 16
static constexpr uint64_t SLEEP_SECONDS = 60ULL;
static constexpr uint64_t US_PER_SECOND = 1000000ULL;
static constexpr uint32_t RTC_MAGIC = 0x07A11E90U;

RTC_DATA_ATTR uint32_t rtc_magic = 0;
RTC_DATA_ATTR uint8_t rtc_bag[TOTAL_SLIDES] = {0};
RTC_DATA_ATTR uint8_t rtc_pos = 0;
RTC_DATA_ATTR uint8_t rtc_last_slide = 0xFF;
RTC_DATA_ATTR uint32_t rtc_slide_count = 0;

Inkplate display;

static void reshuffleBag(uint8_t avoid_first)
{
    for (uint8_t i = 0; i < TOTAL_SLIDES; ++i)
    {
        rtc_bag[i] = i;
    }

    bootloader_random_enable();
    for (int i = TOTAL_SLIDES - 1; i > 0; --i)
    {
        uint32_t j = esp_random() % static_cast<uint32_t>(i + 1);
        uint8_t tmp = rtc_bag[i];
        rtc_bag[i] = rtc_bag[j];
        rtc_bag[j] = tmp;
    }
    // On first cold boot (avoid_first == 0xFF), start with one of the 7 new Jansson prints
    // so the user immediately sees the newly added series, then shuffle freely across all 16!
    if (avoid_first == 0xFF && rtc_bag[0] < DELSARTE_EYE_COUNT)
    {
        for (uint8_t k = 1; k < TOTAL_SLIDES; ++k)
        {
            if (rtc_bag[k] >= DELSARTE_EYE_COUNT)
            {
                uint8_t tmp = rtc_bag[0];
                rtc_bag[0] = rtc_bag[k];
                rtc_bag[k] = tmp;
                break;
            }
        }
    }
    else if (avoid_first < TOTAL_SLIDES && rtc_bag[0] == avoid_first)
    {
        uint8_t swap_idx = 1 + (esp_random() % (TOTAL_SLIDES - 1));
        uint8_t tmp = rtc_bag[0];
        rtc_bag[0] = rtc_bag[swap_idx];
        rtc_bag[swap_idx] = tmp;
    }
    bootloader_random_disable();

    rtc_pos = 0;
    rtc_magic = RTC_MAGIC;
}

static uint8_t pickNextSlide()
{
    if (rtc_magic != RTC_MAGIC || rtc_pos >= TOTAL_SLIDES)
    {
        reshuffleBag(rtc_last_slide);
    }
    uint8_t idx = rtc_bag[rtc_pos++];
    rtc_last_slide = idx;
    rtc_slide_count++;
    return idx;
}

static const uint8_t *slidePixels(uint8_t idx)
{
    if (idx < DELSARTE_EYE_COUNT)
    {
        return DELSARTE_EYES[idx];
    }
    return JANSSON_PRINTS[idx - DELSARTE_EYE_COUNT];
}

static const char *slideLabel(uint8_t idx)
{
    if (idx < DELSARTE_EYE_COUNT)
    {
        return DELSARTE_EYE_LABELS[idx];
    }
    return JANSSON_PRINT_LABELS[idx - DELSARTE_EYE_COUNT];
}

static const char *slideSeries(uint8_t idx)
{
    return (idx < DELSARTE_EYE_COUNT) ? "delsarte_1886" : "jansson_1904_1906";
}

static const char *wakeupCauseName(esp_sleep_wakeup_cause_t cause)
{
    switch (cause)
    {
    case ESP_SLEEP_WAKEUP_TIMER:
        return "timer";
    case ESP_SLEEP_WAKEUP_UNDEFINED:
        return "cold_or_reset";
    default:
        return "other";
    }
}

void setup()
{
    Serial.begin(115200);
    delay(250);

    const esp_sleep_wakeup_cause_t wake_cause = esp_sleep_get_wakeup_cause();
    const uint8_t slide_idx = pickNextSlide();

    Serial.println();
    Serial.println("=== OpenToy Inkplate 2 Print Gallery ===");
    Serial.printf("app=%s version=%s date=%s\n", APP_NAME, APP_VERSION, APP_DATE);
    Serial.printf("chip=%s rev=%u flash_bytes=%u psram_found=%d psram_bytes=%u\n",
                  ESP.getChipModel(),
                  ESP.getChipRevision(),
                  ESP.getFlashChipSize(),
                  psramFound() ? 1 : 0,
                  ESP.getPsramSize());
    Serial.printf("network=offline wakeup=%s slide_num=%lu slide_idx=%u/%u series=%s label=%s\n",
                  wakeupCauseName(wake_cause),
                  static_cast<unsigned long>(rtc_slide_count),
                  slide_idx,
                  TOTAL_SLIDES,
                  slideSeries(slide_idx),
                  slideLabel(slide_idx));
    Serial.printf("delsarte_sha256=%.16s jansson_sha256=%.16s sleep_s=%llu\n",
                  DELSARTE_EYES_SHA256,
                  JANSSON_PRINTS_SHA256,
                  static_cast<unsigned long long>(SLEEP_SECONDS));

    Serial.println("step=display.begin");
    display.begin();

    const bool fb_ok = (display.DMemory4Bit != nullptr);
    const int16_t disp_w = display.width();
    const int16_t disp_h = display.height();
    const uint8_t rot = display.getRotation();
    Serial.printf("display_ready=1 fb_ok=%d rotation=%u width=%d height=%d\n",
                  fb_ok ? 1 : 0,
                  rot,
                  disp_w,
                  disp_h);

    if (fb_ok && disp_w == DELSARTE_EYE_W && disp_h == DELSARTE_EYE_H)
    {
        display.clearDisplay();
        const bool drawn = display.image.draw(slidePixels(slide_idx), 0, 0, DELSARTE_EYE_W, DELSARTE_EYE_H);
        Serial.printf("step=image.draw ok=%d\n", drawn ? 1 : 0);

        Serial.println("step=display.display start");
        Serial.flush();
        const unsigned long t0 = millis();
        display.display();
        const unsigned long elapsed_ms = millis() - t0;
        Serial.printf("step=display.display done elapsed_ms=%lu epd_deep_sleep=1\n", elapsed_ms);
    }
    else
    {
        Serial.println("error=display_geometry_or_fb_mismatch");
    }

    Serial.printf("state=timer_deep_sleep next_wakeup_s=%llu\n", static_cast<unsigned long long>(SLEEP_SECONDS));
    Serial.flush();
    delay(150);

    esp_sleep_enable_timer_wakeup(SLEEP_SECONDS * US_PER_SECOND);
    esp_deep_sleep_start();
}

void loop()
{
    // Intentionally empty: setup() displays one slide and returns to deep sleep.
}
