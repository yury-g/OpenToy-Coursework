/**
 * OpenToy — Soldered Inkplate 2 Offline Delsarte Eyes Deep-Sleep Slideshow
 *
 * Target:  Soldered Inkplate 2 (ESP32-D0WD-V3, 2.13" 212x104 black/white/red EPD)
 * Board:   Inkplate_Boards:esp32:Inkplate2 (PartitionScheme=huge_app)
 * Library: Soldered InkplateLibrary 11.2.3
 *
 * Artwork: 9 cropped eye attitudes from Chart VIII ("Attitudes of the Eyeball"),
 *          Genevieve Stebbins, Delsarte System of Dramatic Expression (1886, public domain).
 *
 * Behavior:
 * - 100% offline: no Wi-Fi, Bluetooth, downloads, or credentials.
 * - Uses an RTC-persisted Fisher-Yates shuffle bag so all 9 eye gazes appear in
 *   random order without back-to-back repeats (including across bag reshuffles).
 * - Renders one cropped 212x104 eye + Delsarte label + 3x3 red-dot gaze indicator
 *   via InkplateLibrary ImageColor::draw() and display.display() (which powers down
 *   and deep-sleeps the EPD panel immediately after the full refresh).
 * - Enters ESP32 deep sleep for SLEEP_SECONDS (60 s) between gaze shifts. Pressing
 *   the board's RESET button wakes and advances to the next eye immediately.
 */

#ifndef ARDUINO_INKPLATE2
#error "Wrong board selected. Choose Soldered Inkplate2 (Inkplate_Boards:esp32:Inkplate2)."
#endif

#include <Inkplate.h>
#include <bootloader_random.h>
#include <esp_sleep.h>
#include <esp_system.h>

#include "delsarte_eyes.h"

static constexpr const char *APP_NAME = "OpenToy Inkplate 2 Delsarte Eyes";
static constexpr const char *APP_VERSION = "0.2.0";
static constexpr const char *APP_DATE = "2026-12-08";

static constexpr uint64_t SLEEP_SECONDS = 60ULL;
static constexpr uint64_t US_PER_SECOND = 1000000ULL;
static constexpr uint32_t RTC_MAGIC = 0xD315A87EU;

RTC_DATA_ATTR uint32_t rtc_magic = 0;
RTC_DATA_ATTR uint8_t rtc_bag[DELSARTE_EYE_COUNT] = {0};
RTC_DATA_ATTR uint8_t rtc_pos = 0;
RTC_DATA_ATTR uint8_t rtc_last_eye = 0xFF;
RTC_DATA_ATTR uint32_t rtc_slide_count = 0;

Inkplate display;

static uint32_t nextHardwareRandom()
{
    return esp_random();
}

static void reshuffleBag(uint8_t avoid_first)
{
    for (uint8_t i = 0; i < DELSARTE_EYE_COUNT; ++i)
    {
        rtc_bag[i] = i;
    }

    // Enable ESP32 SAR ADC entropy source briefly while Wi-Fi/BT remain offline
    bootloader_random_enable();
    for (int i = DELSARTE_EYE_COUNT - 1; i > 0; --i)
    {
        uint32_t j = nextHardwareRandom() % static_cast<uint32_t>(i + 1);
        uint8_t tmp = rtc_bag[i];
        rtc_bag[i] = rtc_bag[j];
        rtc_bag[j] = tmp;
    }
    // Avoid immediate repeat across bag boundary
    if (avoid_first < DELSARTE_EYE_COUNT && rtc_bag[0] == avoid_first)
    {
        uint8_t swap_idx = 1 + (nextHardwareRandom() % (DELSARTE_EYE_COUNT - 1));
        uint8_t tmp = rtc_bag[0];
        rtc_bag[0] = rtc_bag[swap_idx];
        rtc_bag[swap_idx] = tmp;
    }
    bootloader_random_disable();

    rtc_pos = 0;
    rtc_magic = RTC_MAGIC;
}

static uint8_t pickNextEye()
{
    if (rtc_magic != RTC_MAGIC || rtc_pos >= DELSARTE_EYE_COUNT)
    {
        reshuffleBag(rtc_last_eye);
    }
    uint8_t eye_idx = rtc_bag[rtc_pos++];
    rtc_last_eye = eye_idx;
    rtc_slide_count++;
    return eye_idx;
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
    const uint8_t eye_idx = pickNextEye();
    const uint8_t row = eye_idx / 3;
    const uint8_t col = eye_idx % 3;

    Serial.println();
    Serial.println("=== OpenToy Inkplate 2 Delsarte Eyes ===");
    Serial.printf("app=%s version=%s date=%s\n", APP_NAME, APP_VERSION, APP_DATE);
    Serial.printf("chip=%s rev=%u flash_bytes=%u psram_found=%d psram_bytes=%u\n",
                  ESP.getChipModel(),
                  ESP.getChipRevision(),
                  ESP.getFlashChipSize(),
                  psramFound() ? 1 : 0,
                  ESP.getPsramSize());
    Serial.printf("network=offline wakeup=%s slide_num=%lu eye_idx=%u grid=%u,%u label=%s\n",
                  wakeupCauseName(wake_cause),
                  static_cast<unsigned long>(rtc_slide_count),
                  eye_idx,
                  row,
                  col,
                  DELSARTE_EYE_LABELS[eye_idx]);
    Serial.printf("eyes_count=%u frame_bytes=%u pack_sha256=%s sleep_s=%llu\n",
                  DELSARTE_EYE_COUNT,
                  static_cast<unsigned>(DELSARTE_EYE_BYTES),
                  DELSARTE_EYES_SHA256,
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
        const bool drawn = display.image.draw(DELSARTE_EYES[eye_idx], 0, 0, DELSARTE_EYE_W, DELSARTE_EYE_H);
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
    // Intentionally empty: setup() displays one eye and returns to deep sleep.
}
