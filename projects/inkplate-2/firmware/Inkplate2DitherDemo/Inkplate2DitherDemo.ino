/**
 * OpenToy — Soldered Inkplate 2 Offline Dithered Image Demo
 *
 * Target:  Soldered Inkplate 2 (ESP32-D0WD-V3, 2.13" 212x104 black/white/red EPD)
 * Board:   Inkplate_Boards:esp32:Inkplate2 (PartitionScheme=huge_app)
 * Library: Soldered InkplateLibrary 11.2.3
 *
 * Behavior:
 * - Completely offline: no Wi-Fi, no Bluetooth, no downloads, no credentials.
 * - Draws an embedded 212x104 2-BPP tri-color dithered illustration using the
 *   official InkplateLibrary ImageColor::draw() decoder and default landscape
 *   orientation (rotation 1: 212x104).
 * - Performs a single manufacturer-supported full refresh via display.display(),
 *   which puts the e-paper controller into deep sleep on completion.
 * - Flushes startup diagnostics over USB serial (115200 baud) and enters ESP32
 *   deep sleep with no wakeup timer so the image is preserved indefinitely with
 *   no continuous refresh or animation.
 */

#ifndef ARDUINO_INKPLATE2
#error "Wrong board selected. Choose Soldered Inkplate2 (Inkplate_Boards:esp32:Inkplate2)."
#endif

#include <Inkplate.h>
#include <esp_sleep.h>

#include "demo_image.h"

static constexpr const char *APP_NAME = "OpenToy Inkplate 2 Dither Demo";
static constexpr const char *APP_VERSION = "0.1.0";
static constexpr const char *APP_DATE = "2026-12-08";

Inkplate display;

void setup()
{
    Serial.begin(115200);
    delay(250);

    Serial.println();
    Serial.println("=== OpenToy Inkplate 2 Offline Dither Demo ===");
    Serial.printf("app=%s version=%s date=%s\n", APP_NAME, APP_VERSION, APP_DATE);
    Serial.printf("chip=%s rev=%u flash_bytes=%u psram_found=%d psram_bytes=%u\n",
                  ESP.getChipModel(),
                  ESP.getChipRevision(),
                  ESP.getFlashChipSize(),
                  psramFound() ? 1 : 0,
                  ESP.getPsramSize());
    Serial.printf("network=offline image_size=%dx%d packed_bytes=%u image_sha256=%s\n",
                  demo_image_w,
                  demo_image_h,
                  static_cast<unsigned>(demo_image_len),
                  demo_image_sha256);

    Serial.println("step=display.begin");
    display.begin();

    const int16_t disp_w = display.width();
    const int16_t disp_h = display.height();
    const uint8_t rot = display.getRotation();
    const bool fb_ok = (display.DMemory4Bit != nullptr);
    Serial.printf("display_ready=1 fb_ok=%d rotation=%u width=%d height=%d\n",
                  fb_ok ? 1 : 0,
                  rot,
                  disp_w,
                  disp_h);

    if (!fb_ok || disp_w != demo_image_w || disp_h != demo_image_h)
    {
        Serial.println("error=display_geometry_or_fb_mismatch");
        Serial.flush();
        delay(150);
        esp_deep_sleep_start();
    }

    display.clearDisplay();
    const bool drawn = display.image.draw(demo_image, 0, 0, demo_image_w, demo_image_h);
    Serial.printf("step=image.draw ok=%d\n", drawn ? 1 : 0);

    Serial.println("step=display.display start");
    Serial.flush();
    const unsigned long t0 = millis();
    display.display();
    const unsigned long elapsed_ms = millis() - t0;
    Serial.printf("step=display.display done elapsed_ms=%lu epd_deep_sleep=1\n", elapsed_ms);

    Serial.println("state=idle_deep_sleep wakeup=reset_or_power_cycle");
    Serial.flush();
    delay(150);

    // Put the ESP32 into indefinite deep sleep (no wakeup timer) so the
    // bistable e-paper retains the rendered image without periodic refreshes.
    esp_deep_sleep_start();
}

void loop()
{
    // Intentionally empty: setup() completes a single refresh and sleeps.
}
