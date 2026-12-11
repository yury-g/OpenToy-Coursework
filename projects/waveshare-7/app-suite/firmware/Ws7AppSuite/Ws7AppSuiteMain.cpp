// SPDX-License-Identifier: MIT
/**
 * OpenToy — Waveshare ESP32-S3-Touch-LCD-7 VER1.2 Touch-First App Suite (v0.1.0)
 *
 * Host apps integrated on ST7262 800x480 RGB LCD + GT911 multi-touch + CH422G:
 *   1. RoadChase v0.2.1 (playable first; center 640x480 + left/right touch rails + AF assist)
 *   2. Eyes 1 (NativeEyes 640x480 + touch gaze/poke + personality rail)
 *   3. Dither Gallery (640x480 + scene/algo/play-pause touch zones)
 *   4. Vibes (PSRAM procedural dither + touch zones)
 *   5. Delsarte Giant Eye (native 800x480 9-anchor smooth gaze + 1.2 s hold provenance)
 *
 * Safety & Hardware Boundaries:
 * - Radio starts OFF (WiFi.mode(WIFI_OFF)); zero Wi-Fi/BLE or OTA traffic.
 * - Zero external H1/H2 Modulino Knob I2C traffic (0x3A/0x3B untouched).
 * - Internal I2C0 communicates only with CH422G (0x24/0x38) and GT911 (0x5D/0x14).
 */

#include <Arduino.h>
#include <Wire.h>
#include <WiFi.h>
#include <esp_heap_caps.h>
#include <new>
#include <cstdio>
#include <cstring>
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_rgb.h"

#include "Ws7MultiTouch.h"
#include "Ws7SuiteCompositor.h"
#include "Ws7SuiteMetadata.h"
#include "Ws7SuiteRouter.h"

namespace {

constexpr char FW_VERSION[] = "0.1.0";
constexpr char BUILD_TARGET[] = "waveshare-7-st7262-v12";

// Internal I2C0 (CH422G + GT911 ONLY; zero external knob 0x3A/0x3B traffic).
constexpr int PIN_I2C_SDA = 8;
constexpr int PIN_I2C_SCL = 9;
constexpr uint32_t I2C_HZ = 100000U;

// CH422G 7-bit addresses & output bits
constexpr uint8_t CH422G_ADDR_MODE = 0x24;
constexpr uint8_t CH422G_ADDR_OUT  = 0x38;
constexpr uint8_t EXIO_TP_RST     = (1U << 1);
constexpr uint8_t EXIO_DISP_BL    = (1U << 2);
constexpr uint8_t EXIO_LCD_RST    = (1U << 3);
constexpr uint8_t EXIO_SD_CS      = (1U << 4);
constexpr uint8_t EXIO_USB_SEL    = (1U << 5);  // 0 = ESP_USB
constexpr uint8_t EXIO_LCD_VDD_EN = (1U << 6);

// GT911 Capacitive Touch
constexpr int PIN_TP_INT = 4;
constexpr uint8_t GT911_ADDR_PRIMARY = 0x5D;
constexpr uint8_t GT911_ADDR_ALT     = 0x14;

// ST7262 800x480 16-bit RGB LCD Pins (ESP32-S3-Touch-LCD-7 V1.2 schematic)
constexpr int PIN_LCD_VSYNC = 3;
constexpr int PIN_LCD_HSYNC = 46;
constexpr int PIN_LCD_DE    = 5;
constexpr int PIN_LCD_PCLK  = 7;
constexpr int PIN_LCD_D[16] = {
    14, 38, 18, 17, 10, 39, 0, 45,
    48, 47, 21,  1,  2, 42, 41, 40
};
constexpr uint32_t LCD_PCLK_HZ = 16000000U;
constexpr uint32_t TOUCH_POLL_MS = 10U;

esp_lcd_panel_handle_t s_panel = nullptr;
bool s_displayReady = false;
bool s_ch422gOk = false;
bool s_buffersOk = false;
uint32_t s_displayErrs = 0U;

uint8_t s_gt911Addr = 0U;
char s_gt911Pid[5] = "----";
uint16_t s_gt911MaxW = 0U;
uint16_t s_gt911MaxH = 0U;
uint32_t s_touchErrs = 0U;
uint32_t s_lastTouchPollMs = 0U;
uint32_t s_lastBlitHash = 0U;
bool s_hasBlitHash = false;

// PSRAM buffers & runtime objects
uint16_t* s_frameRgb565 = nullptr;
ws7_suite::DelsartePsramBuffers s_delsarteBufs{};
road_chase::DisplayFrame* s_rlcdFrame = nullptr;
rlcd_suite::SuiteRenderScratch* s_scratch = nullptr;
ws7_suite::Ws7SuiteRouter* s_router = nullptr;
ws7_suite::Ws7SuiteCompositor* s_compositor = nullptr;

void* psramAlloc(size_t bytes) {
  if (bytes == 0U) return nullptr;
  void* p = heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  return p ? p : heap_caps_malloc(bytes, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
}

void psramFree(void* ptr) {
  if (ptr) {
    heap_caps_free(ptr);
  }
}

bool ch422gWrite(uint8_t addr, uint8_t val) {
  Wire.beginTransmission(addr);
  Wire.write(val);
  return Wire.endTransmission(true) == 0;
}

bool i2cProbeAddr(uint8_t addr) {
  Wire.beginTransmission(addr);
  return Wire.endTransmission(true) == 0;
}

bool gt911ReadReg(uint8_t addr, uint16_t reg, uint8_t* buf, size_t len) {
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

bool gt911WriteRegByte(uint8_t addr, uint16_t reg, uint8_t val) {
  Wire.beginTransmission(addr);
  Wire.write(static_cast<uint8_t>(reg >> 8));
  Wire.write(static_cast<uint8_t>(reg & 0xFF));
  Wire.write(val);
  return Wire.endTransmission(true) == 0;
}

bool initCh422gAndGt911() {
  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
  Wire.setClock(I2C_HZ);
  Wire.setTimeOut(20);

  if (!ch422gWrite(CH422G_ADDR_MODE, 0x01U)) {
    return false;
  }

  const uint8_t baseOut = EXIO_LCD_VDD_EN | EXIO_SD_CS | EXIO_DISP_BL;  // EXIO_USB_SEL=0 (ESP_USB)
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

bool initRgbPanel() {
  esp_lcd_rgb_panel_config_t panel_config = {};
  panel_config.clk_src = LCD_CLK_SRC_DEFAULT;
  panel_config.timings.pclk_hz = LCD_PCLK_HZ;
  panel_config.timings.h_res = ws7_suite::SCREEN_W;
  panel_config.timings.v_res = ws7_suite::SCREEN_H;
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
  panel_config.bounce_buffer_size_px = ws7_suite::SCREEN_W * 10;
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

bool initSuiteBuffers() {
  const size_t fullPx = size_t(ws7_suite::SCREEN_W) * ws7_suite::SCREEN_H;
  s_frameRgb565 = static_cast<uint16_t*>(psramAlloc(fullPx * sizeof(uint16_t)));
  s_delsarteBufs.baseGray = static_cast<uint8_t*>(psramAlloc(fullPx));
  s_delsarteBufs.provGray = static_cast<uint8_t*>(psramAlloc(fullPx));
  s_delsarteBufs.dirtyGray = static_cast<uint8_t*>(psramAlloc(ws7_pack::SCLERA_PIXELS));

  void* rlcdRaw = psramAlloc(sizeof(road_chase::DisplayFrame));
  void* scratchRaw = psramAlloc(sizeof(rlcd_suite::SuiteRenderScratch));
  void* routerRaw = psramAlloc(sizeof(ws7_suite::Ws7SuiteRouter));
  void* compRaw = psramAlloc(sizeof(ws7_suite::Ws7SuiteCompositor));
  if (!s_frameRgb565 || !s_delsarteBufs.baseGray || !s_delsarteBufs.provGray || !s_delsarteBufs.dirtyGray ||
      !rlcdRaw || !scratchRaw || !routerRaw || !compRaw) {
    return false;
  }

  s_rlcdFrame = new (rlcdRaw) road_chase::DisplayFrame();
  s_scratch = new (scratchRaw) rlcd_suite::SuiteRenderScratch();
  s_router = new (routerRaw) ws7_suite::Ws7SuiteRouter();
  s_compositor = new (compRaw) ws7_suite::Ws7SuiteCompositor();

  if (!ws7_delsarte::decodePackBits(
          ws7_pack::BASE_GRAY_RLE, ws7_pack::BASE_RLE_BYTES, s_delsarteBufs.baseGray, fullPx)) {
    return false;
  }
  if (!ws7_delsarte::decodePackBits(
          ws7_pack::PROV_GRAY_RLE, ws7_pack::PROV_RLE_BYTES, s_delsarteBufs.provGray, fullPx)) {
    return false;
  }
  for (uint8_t g = 0U; g < ws7_pack::GAZE_COUNT; ++g) {
    s_delsarteBufs.anchorCrops[g] = static_cast<uint8_t*>(psramAlloc(ws7_pack::SCLERA_PIXELS));
    if (!s_delsarteBufs.anchorCrops[g]) return false;
    if (!ws7_delsarte::decodePackBits(
            ws7_pack::ANCHOR_CROPS_RLE + ws7_pack::ANCHOR_RLE_OFFSETS[g],
            ws7_pack::ANCHOR_RLE_LENGTHS[g],
            s_delsarteBufs.anchorCrops[g],
            ws7_pack::SCLERA_PIXELS)) {
      return false;
    }
  }
  s_delsarteBufs.valid = true;

  // Ensure large Dither & Vibes working buffers live in OPI PSRAM rather than internal DRAM.
  const bool ditherOk = s_scratch->ensureDitherInitialized(
      psramAlloc, psramFree, 0xD174E201u, nullptr, nullptr, nullptr, nullptr, psramAlloc, psramFree);
  const bool vibesOk = s_scratch->ensureVibesInitialized(
      psramAlloc, psramFree, 0x561B3501u, nullptr, nullptr, nullptr, nullptr, psramAlloc, psramFree);
  return ditherOk && vibesOk;
}

uint32_t sampleStrideHash32(const uint16_t* px, size_t count) {
  uint32_t h = 2166136261u;
  // Sample every 17th pixel across the 384k-pixel frame (~22.5k samples) plus metadata state
  // in software so hashing runs quickly while detecting layout, sprite, and HUD transitions.
  for (size_t i = 0; i < count; i += 17U) {
    h ^= px[i];
    h *= 16777619u;
  }
  return h ? h : 1u;
}

void renderAndBlitIfNeeded(uint32_t nowMs, bool forceDraw) {
  if (!s_buffersOk || !s_router || !s_scratch || !s_rlcdFrame || !s_frameRgb565 || !s_compositor) return;

  const uint32_t tRender0 = micros();
  const bool wantRender = s_router->renderFrame(nowMs, *s_scratch, *s_rlcdFrame) || forceDraw;
  if (!wantRender) {
    const uint32_t renderUs = micros() - tRender0;
    s_router->completeFrameTelemetry(nowMs, renderUs, 0U, 0U, false);
    return;
  }

  s_compositor->composeFullRgb565(*s_router, *s_rlcdFrame, s_delsarteBufs, s_frameRgb565);
  const uint32_t frameHash =
      sampleStrideHash32(s_frameRgb565, size_t(ws7_suite::SCREEN_W) * ws7_suite::SCREEN_H) ^
      (uint32_t(s_router->activeApp()) << 24U) ^
      (s_router->pickerOpen() ? 0x01000000U : 0U) ^
      (s_router->overlayVisible() ? 0x02000000U : 0U) ^
      (s_router->autoFireAssist() ? 0x04000000U : 0U);
  const uint32_t renderUs = micros() - tRender0;

  uint32_t blitUs = 0U;
  bool transferred = false;
  const bool hashChanged = !s_hasBlitHash || (frameHash != s_lastBlitHash);
  if (s_displayReady && s_panel && (forceDraw || hashChanged)) {
    const uint32_t tBlit0 = micros();
    if (esp_lcd_panel_draw_bitmap(
            s_panel, 0, 0, ws7_suite::SCREEN_W, ws7_suite::SCREEN_H, s_frameRgb565) == ESP_OK) {
      transferred = true;
      s_lastBlitHash = frameHash;
      s_hasBlitHash = true;
    } else {
      s_displayErrs++;
    }
    blitUs = micros() - tBlit0;
  }
  s_router->completeFrameTelemetry(millis(), renderUs, blitUs, frameHash, transferred);
}

void printStatusLine() {
  if (!s_router) return;
  const ws7_suite::Ws7SuiteTelemetry& t = s_router->telemetry();
  const auto& rc = s_router->roadChase().game();
  const auto& app = ws7_suite::kWs7Apps[size_t(s_router->activeApp()) % ws7_suite::kWs7AppCount];
  Serial.printf(
      "WS7_SUITE_STATUS version=%s board=%s target=%s panel=%ux%u ready=%d buffers=%d ch422g=%d "
      "gt911_addr=0x%02X gt911_pid=%s gt911_max=%ux%u "
      "active_app=%u app_id=%s picker=%d overlay=%d auto_fire=%d "
      "rc_state=%u rc_mode=%u rc_score=%lu rc_speed=%lu "
      "completed_fps=%lu frames_attempted=%lu frames_completed=%lu frames_skipped=%lu "
      "render_us=%lu/%lu blit_us=%lu/%lu input_lat_ms=%lu/%lu "
      "touch_samples=%lu touch_contacts=%lu stale_clears=%lu touch_errs=%lu disp_errs=%lu "
      "knob_policy=zero_external_i2c wifi=off\n",
      FW_VERSION,
      ws7_suite::SUITE_TARGET,
      BUILD_TARGET,
      static_cast<unsigned>(ws7_suite::SCREEN_W),
      static_cast<unsigned>(ws7_suite::SCREEN_H),
      s_displayReady ? 1 : 0,
      s_buffersOk ? 1 : 0,
      s_ch422gOk ? 1 : 0,
      s_gt911Addr,
      s_gt911Pid,
      s_gt911MaxW,
      s_gt911MaxH,
      static_cast<unsigned>(s_router->activeApp()),
      app.appId,
      s_router->pickerOpen() ? 1 : 0,
      s_router->overlayVisible() ? 1 : 0,
      s_router->autoFireAssist() ? 1 : 0,
      static_cast<unsigned>(rc.state),
      static_cast<unsigned>(rc.mode),
      static_cast<unsigned long>(rc.score),
      static_cast<unsigned long>(rc.pl.speed * 24.0f + 0.5f),
      static_cast<unsigned long>(t.completedFps),
      static_cast<unsigned long>(t.framesAttempted),
      static_cast<unsigned long>(t.framesCompleted),
      static_cast<unsigned long>(t.framesSkippedUnchanged),
      static_cast<unsigned long>(t.lastRenderUs),
      static_cast<unsigned long>(t.maxRenderUs),
      static_cast<unsigned long>(t.lastBlitUs),
      static_cast<unsigned long>(t.maxBlitUs),
      static_cast<unsigned long>(t.lastInputToUpdateMs),
      static_cast<unsigned long>(t.maxInputToUpdateMs),
      static_cast<unsigned long>(t.touchSamples),
      static_cast<unsigned long>(t.touchContacts),
      static_cast<unsigned long>(t.staleClears),
      static_cast<unsigned long>(s_touchErrs),
      static_cast<unsigned long>(s_displayErrs));
}

void handleSerialCommands(uint32_t nowMs) {
  if (!Serial.available() || !s_router) return;
  String cmd = Serial.readStringUntil('\n');
  cmd.trim();
  if (cmd.length() == 0) return;

  if (cmd == "?") {
    printStatusLine();
    return;
  }
  if (cmd == "picker open") {
    s_router->openPicker(nowMs);
    renderAndBlitIfNeeded(nowMs, true);
    printStatusLine();
    return;
  }
  if (cmd == "picker close") {
    s_router->closePicker(nowMs);
    renderAndBlitIfNeeded(nowMs, true);
    printStatusLine();
    return;
  }
  if (cmd == "hud toggle") {
    s_router->toggleOverlay();
    renderAndBlitIfNeeded(nowMs, true);
    printStatusLine();
    return;
  }
  if (cmd == "pause") {
    s_router->toggleRoadChasePause(nowMs);
    renderAndBlitIfNeeded(nowMs, true);
    printStatusLine();
    return;
  }
  if (cmd.startsWith("app ")) {
    String arg = cmd.substring(4);
    arg.trim();
    ws7_suite::Ws7AppId next = s_router->activeApp();
    if (arg == "roadchase" || arg == "0") next = ws7_suite::WS7_APP_ROADCHASE;
    else if (arg == "eyes1" || arg == "1") next = ws7_suite::WS7_APP_EYES1;
    else if (arg == "dither" || arg == "2") next = ws7_suite::WS7_APP_DITHER;
    else if (arg == "vibes" || arg == "3") next = ws7_suite::WS7_APP_VIBES;
    else if (arg == "delsarte" || arg == "4") next = ws7_suite::WS7_APP_DELSARTE;
    s_router->setActiveApp(next, nowMs);
    renderAndBlitIfNeeded(nowMs, true);
    printStatusLine();
    return;
  }
  if (cmd.startsWith("tap ")) {
    int tx = -1;
    int ty = -1;
    if (sscanf(cmd.c_str() + 4, "%d %d", &tx, &ty) == 2 && tx >= 0 && tx < 800 && ty >= 0 && ty < 480) {
      ws7_suite::MultiTouchFrame down{};
      down.status = ws7_suite::MultiTouchStatus::Contact;
      down.count = 1U;
      down.points[0] = ws7_suite::TouchPoint{tx, ty, 0U};
      s_router->stepTouchAndLogic(nowMs, down, true);
      renderAndBlitIfNeeded(nowMs, true);

      ws7_suite::MultiTouchFrame up{};
      up.status = ws7_suite::MultiTouchStatus::NoContact;
      up.count = 0U;
      s_router->stepTouchAndLogic(nowMs + 20U, up, true);
      renderAndBlitIfNeeded(nowMs + 20U, true);
      Serial.printf("SYN_TAP x=%d y=%d active_app=%s\n",
                    tx, ty, ws7_suite::kWs7Apps[size_t(s_router->activeApp()) % ws7_suite::kWs7AppCount].appId);
    }
    return;
  }
}

void pollTouch(uint32_t nowMs) {
  if (!s_router || s_gt911Addr == 0U || (nowMs - s_lastTouchPollMs) < TOUCH_POLL_MS) {
    if (s_router) {
      ws7_suite::MultiTouchFrame empty{};
      s_router->stepTouchAndLogic(nowMs, empty, false);
    }
    return;
  }
  s_lastTouchPollMs = nowMs;

  const ws7_suite::MultiTouchFrame frame = ws7_suite::pollGt911Multi(
      [](uint16_t reg, uint8_t* buf, size_t len) -> bool {
        return gt911ReadReg(s_gt911Addr, reg, buf, len);
      },
      [](uint16_t reg, uint8_t val) -> bool {
        return gt911WriteRegByte(s_gt911Addr, reg, val);
      });
  if (frame.status == ws7_suite::MultiTouchStatus::ReadError ||
      frame.status == ws7_suite::MultiTouchStatus::AckError) {
    s_touchErrs++;
  }
  const bool sampled = (frame.status == ws7_suite::MultiTouchStatus::Contact ||
                        frame.status == ws7_suite::MultiTouchStatus::NoContact);
  s_router->stepTouchAndLogic(nowMs, frame, sampled);
}

}  // namespace

void setup() {
  Serial.begin(115200);
  delay(120);
  WiFi.mode(WIFI_OFF);

  s_buffersOk = initSuiteBuffers();
  initCh422gAndGt911();
  s_displayReady = s_buffersOk && initRgbPanel();
  if (s_router) {
    s_router->reset(millis(), 0x70570101u);
    renderAndBlitIfNeeded(millis(), true);
  }
  printStatusLine();
}

void loop() {
  const uint32_t nowMs = millis();
  handleSerialCommands(nowMs);
  pollTouch(nowMs);
  renderAndBlitIfNeeded(nowMs, false);
  delay(2);
}
