// SPDX-License-Identifier: MIT
/**
 * OpenToy — Waveshare ESP32-S3-Touch-LCD-7 VER1.2 Touch-First App Suite (v0.4.0)
 *
 * Host apps integrated on ST7262 800x480 RGB LCD + GT911 multi-touch + CH422G:
 *   1. Grand Tour and RoadChase Classic
 *   2. Eyes 1 (NativeEyes 640x480 + touch gaze/poke + personality rail)
 *   3. Dither Gallery (640x480 + scene/algo/play-pause touch zones)
 *   4. Vibes (PSRAM procedural dither + touch zones)
 *   5. Delsarte Giant Eye (native 800x480 9-anchor smooth gaze + 1.2 s hold provenance)
 *
 * Safety & Hardware Boundaries:
 * - Radio starts OFF (WiFi.mode(WIFI_OFF)); zero Wi-Fi/BLE or OTA traffic.
 * - Optional DIAL reads only. Default off. No accessory bus programming.
 * - Internal I2C0 initializes only CH422G (0x24/0x38) and GT911 (0x5D/0x14).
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
#include "Ws7Dial.h"
#include "Ws7SuiteCompositor.h"
#include "Ws7SuiteMetadata.h"
#include "Ws7SuiteRouter.h"

SET_LOOP_TASK_STACK_SIZE(24576);

namespace {

constexpr char FW_VERSION[] = "0.4.0";
constexpr char BUILD_TARGET[] = "waveshare-7-st7262-v12";

// Shared I2C0. CH422G and GT911 at startup, optional read-only DIAL in play.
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

// PSRAM buffers & runtime objects
// Three buffers: the ISR may still copy the previous frame into the
// internal bounce buffers, the last submission waits for selection, and
// the painter owns the third buffer. The IDF bounce callback runs after
// picking the new source. Retirement is a handoff, not an optical timestamp.
uint16_t* s_frameRgb565 = nullptr;
uint16_t* s_rgb[3]{};
volatile uint32_t s_dmaFrames = 0;
uint32_t s_swapAt = 0, s_swaps = 0, s_presented = 0, s_timeouts = 0;
uint32_t s_cap = 0, s_nextUs = 0, s_lastIssueUs = 0, s_peakGapUs = 0;
uint32_t s_gapHist[501]{}, s_renderSum = 0, s_gapN = 0;
unsigned s_front = 0;
bool s_pending = false;

bool IRAM_ATTR dmaDone(esp_lcd_panel_handle_t, const esp_lcd_rgb_panel_event_data_t*, void*) {
  s_dmaFrames = s_dmaFrames + 1;
  return false;
}

bool retireSwap() {
  if (!s_pending) return true;
  if (s_swapAt == s_dmaFrames) return false;
  s_pending = false;
  ++s_presented;
  return true;
}

uint32_t percentile95() {
  uint32_t sum = 0;
  for (uint32_t ms = 0; ms <= 500; ++ms) {
    sum += s_gapHist[ms];
    if (sum * 100 >= s_gapN * 95) return ms;
  }
  return 500;
}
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
  panel_config.num_fbs = 3;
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
  esp_lcd_rgb_panel_event_callbacks_t cb{};
  cb.on_frame_buf_complete = dmaDone;
  void *front = nullptr, *back = nullptr, *third = nullptr;
  if (esp_lcd_rgb_panel_get_frame_buffer(s_panel, 3, &front, &back, &third) != ESP_OK ||
      !front || !back || !third || front == back || back == third || third == front ||
      esp_lcd_rgb_panel_register_event_callbacks(s_panel, &cb, nullptr) != ESP_OK) return false;
  s_rgb[0] = static_cast<uint16_t*>(front);
  s_rgb[1] = static_cast<uint16_t*>(back);
  s_rgb[2] = static_cast<uint16_t*>(third);
  s_frameRgb565 = s_rgb[1];
  if (esp_lcd_panel_reset(s_panel) != ESP_OK) return false;
  if (esp_lcd_panel_init(s_panel) != ESP_OK) return false;
  return true;
}

bool initSuiteBuffers() {
  const size_t fullPx = size_t(ws7_suite::SCREEN_W) * ws7_suite::SCREEN_H;

  s_delsarteBufs.baseGray = static_cast<uint8_t*>(psramAlloc(fullPx));
  s_delsarteBufs.provGray = static_cast<uint8_t*>(psramAlloc(fullPx));
  s_delsarteBufs.dirtyGray = static_cast<uint8_t*>(psramAlloc(ws7_pack::SCLERA_PIXELS));

  void* rlcdRaw = psramAlloc(sizeof(road_chase::DisplayFrame));
  void* scratchRaw = psramAlloc(sizeof(rlcd_suite::SuiteRenderScratch));
  void* routerRaw = psramAlloc(sizeof(ws7_suite::Ws7SuiteRouter));
  void* compRaw = psramAlloc(sizeof(ws7_suite::Ws7SuiteCompositor));
  if (!s_delsarteBufs.baseGray || !s_delsarteBufs.provGray || !s_delsarteBufs.dirtyGray ||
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

// Keep LCD interrupts and submission on the Arduino core. The other CPU
// writes only the idle buffer. Both tasks rendezvous before touching game
// state again. No second I2C owner and no LCD timing changes.
TaskHandle_t s_painter = nullptr;
SemaphoreHandle_t s_paintDone = nullptr;
// Same-core painting sustained a steadier LCD cadence on this panel.
// The alternate core is available only for serial benchmark comparisons.
bool s_parallel = false;
void paint() {
  s_compositor->composeFullRgb565(*s_router, *s_rlcdFrame, s_delsarteBufs, s_frameRgb565);
}
void painter(void*) {
  for (;;) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    paint();
    xSemaphoreGive(s_paintDone);
  }
}

ws7_suite::DialTracker s_dial;
struct DialReport {
  unsigned attempts = 0, empty = 0, shortRead = 0, rejected = 0;
  uint8_t bytes[4] = {};
  size_t length = 0;
} s_report[2];
uint8_t s_dialAddress = 0;
uint32_t s_dialLast = 0, s_dialReads = 0, s_dialLost = 0, s_dialClicks = 0;
int32_t s_turns = 0;
int s_queuedTurn = 0;
bool s_queuedClick = false, s_dialWasEnabled = false;

// Queue input even during a long frame. No changes to renderer state here.
// 0x3a/0x3b overlap CH422G write addresses. Never send a register byte,
// address-only WRITE probe, counter reset or configuration on this bus.
void sampleDial(uint32_t now) {
  if (!s_dialWasEnabled || now-s_dialLast < (s_dialAddress ? 10U : 1500U)) return;
  s_dialLast = now;
  const uint8_t start = s_dialAddress ? s_dialAddress : 0x3a;
  const uint8_t end = s_dialAddress ? s_dialAddress : 0x3b;
  for (uint8_t a=start; a<=end; ++a) {
    uint8_t raw[4] = {};
    const size_t got = Wire.requestFrom(int(a),4,true);
    size_t n=0;
    while (n<4 && n<got && Wire.available()) raw[n++]=uint8_t(Wire.read());
    auto ev = s_dial.read(now,a,raw,n);
    auto& stats = s_report[a - 0x3a];
    ++stats.attempts;
    if (!n) ++stats.empty;
    else if (n<4) ++stats.shortRead;
    else if (!ev.valid) ++stats.rejected;
    if (n) {
      stats.length=n;
      memcpy(stats.bytes,raw,4);
    }
    if (!ev.valid) continue;
    s_dialAddress = a;
    ++s_dialReads;
    s_queuedTurn += ev.delta;
    s_queuedClick |= ev.click;
    s_dialClicks += ev.click;
    s_turns += ev.delta;
    return;
  }
  if (s_dialAddress) ++s_dialLost;
  s_dialAddress = 0;
  s_queuedTurn = 0;
  s_queuedClick = false;
}
void deliverDial(uint32_t now) {
  const bool enabled = s_router->isGrandTourActive() && s_router->dialEnabled() &&
                       s_router->grandTour().state() == ws7_suite::TOUR_STATE_PLAY;
  if (enabled != s_dialWasEnabled) {
    s_dial.drop();
    s_dialAddress = 0;
    s_queuedTurn = 0;
    s_queuedClick = false;
    s_dialLast = now - 1500;
    s_dialWasEnabled = enabled;
  }
  if (!enabled) return;
  sampleDial(now);
  if ((s_router->tourUiHighlight().dialState == 2) != bool(s_dialAddress))
    s_router->setDialConnected(bool(s_dialAddress));
  if (s_queuedTurn || s_queuedClick) s_router->onDial(s_queuedTurn, s_queuedClick);
  s_queuedTurn = 0;
  s_queuedClick = false;
}

void renderAndBlitIfNeeded(uint32_t nowMs, bool forceDraw) {
  if (!s_buffersOk || !s_router || !s_scratch || !s_rlcdFrame || !s_frameRgb565 || !s_compositor) return;

  if (!s_displayReady) return;
  retireSwap();
  const uint32_t tRender0 = micros();
  if (!forceDraw && s_cap && int32_t(tRender0 - s_nextUs) < 0) return;
  s_nextUs = tRender0 + (s_cap ? 1000000u / s_cap : 0);
  s_frameRgb565 = s_rgb[(s_front + 1) % 3];
  const bool wantCompose = s_router->renderFrame(nowMs, *s_scratch, *s_rlcdFrame) || forceDraw;
  if (!wantCompose) {
    const uint32_t composeUs = micros() - tRender0;
    s_router->recordFramebufferResult(
        nowMs, composeUs, 0U, 0U, ws7_suite::FrameWriteResult::SkippedUnchanged);
    return;
  }

  // Read the encoder between terrain strips when this task draws. The
  // alternate worker never touches the bus. Both paths defer play changes
  // to the next logic step so one image has a single coherent state.
  s_compositor->setTourService(nullptr);
  if (s_painter && s_parallel) {
    xTaskNotifyGive(s_painter);
    while (xSemaphoreTake(s_paintDone, pdMS_TO_TICKS(10)) != pdTRUE) sampleDial(millis());
  } else {
    if (s_dialWasEnabled) s_compositor->setTourService([]{ sampleDial(millis()); });
    paint();
  }
  // Exact comparison exits at the first differing byte. The hardware path
  // passes a generation number to the router only after a successful submit.
  constexpr size_t bytes = size_t(ws7_suite::SCREEN_W) * ws7_suite::SCREEN_H * 2;
  const bool duplicate = s_swaps && std::memcmp(s_frameRgb565, s_rgb[s_front], bytes) == 0;
  const uint32_t fbHash = s_swaps + (duplicate ? 0 : 1);
  const uint32_t composeUs = micros() - tRender0;
  if (duplicate) {
    s_router->recordFramebufferResult(
        millis(), composeUs, 0U, fbHash, ws7_suite::FrameWriteResult::SkippedUnchanged);
    return;
  }

  // Overlap composition with the previous swap. Wait only before the next
  // submit, so no pending buffer is replaced before the ISR can select it.
  const uint32_t startWait = millis();
  while (!retireSwap()) {
    if (millis()-startWait > 100) {
      ++s_timeouts;
      s_router->recordFramebufferResult(
          millis(), composeUs, 0U, fbHash, ws7_suite::FrameWriteResult::WriteFailed);
      return;
    }
    sampleDial(millis());
    delay(1);
  }
  uint32_t drawBitmapUs = 0U;
  ws7_suite::FrameWriteResult writeRes = ws7_suite::FrameWriteResult::WriteFailed;
  if (s_displayReady && s_panel) {
    const uint32_t tBlit0 = micros();
    if (esp_lcd_panel_draw_bitmap(
            s_panel, 0, 0, ws7_suite::SCREEN_W, ws7_suite::SCREEN_H, s_frameRgb565) == ESP_OK) {
      writeRes = ws7_suite::FrameWriteResult::Updated;
      s_swapAt = s_dmaFrames;
      s_pending = true;
      s_front = (s_front + 1) % 3;
      ++s_swaps;
      const uint32_t t = micros();
      if (s_lastIssueUs) {
        const uint32_t gap = t - s_lastIssueUs;
        ++s_gapHist[std::min<uint32_t>(500U, (gap + 500) / 1000)];
        if (gap > s_peakGapUs) s_peakGapUs = gap;
        ++s_gapN;
        s_renderSum += composeUs;
      }
      s_lastIssueUs = t;
    } else {
      s_displayErrs++;
    }
    drawBitmapUs = micros() - tBlit0;
  }
  s_router->recordFramebufferResult(millis(), composeUs, drawBitmapUs, fbHash, writeRes);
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
      "fb_update_fps=%lu frames_attempted=%lu fb_updates=%lu fb_skipped_unchanged=%lu fb_write_failures=%lu "
      "compose_us=%lu/%lu draw_bitmap_us=%lu/%lu input_to_fb_ms=%lu/%lu "
      "touch_samples=%lu touch_contacts=%lu stale_clears=%lu touch_errs=%lu disp_errs=%lu "
      "knob_policy=opt_in_read_only wifi=off\n",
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
      static_cast<unsigned long>(t.fbUpdateFps),
      static_cast<unsigned long>(t.framesAttempted),
      static_cast<unsigned long>(t.fbUpdatesCompleted),
      static_cast<unsigned long>(t.fbUpdatesSkippedUnchanged),
      static_cast<unsigned long>(t.fbWriteFailures),
      static_cast<unsigned long>(t.lastComposeUs),
      static_cast<unsigned long>(t.maxComposeUs),
      static_cast<unsigned long>(t.lastDrawBitmapUs),
      static_cast<unsigned long>(t.maxDrawBitmapUs),
      static_cast<unsigned long>(t.lastInputToFbUpdateMs),
      static_cast<unsigned long>(t.maxInputToFbUpdateMs),
      static_cast<unsigned long>(t.touchSamples),
      static_cast<unsigned long>(t.touchContacts),
      static_cast<unsigned long>(t.staleClears),
      static_cast<unsigned long>(s_touchErrs),
      static_cast<unsigned long>(s_displayErrs));
}

void handleSerialCommands(uint32_t nowMs) {
  if (!s_router) return;
  static char rx[48];
  static size_t n = 0;
  static bool drop = false;
  bool complete = false;
  for (int budget = 48; budget && Serial.available(); --budget) {
    int ch = Serial.read();
    if (ch < 0) break;
    if (ch == 13) continue;
    if (ch == 10) { complete = true; break; }
    if (n + 1 < sizeof(rx)) rx[n++] = char(ch);
    else drop = true;
  }
  if (!complete) return;
  rx[n] = 0;
  n = 0;
  if (drop) { drop = false; return; }
  String cmd(rx);
  cmd.trim();
  if (cmd.length() == 0) return;

  if (cmd == "tour restart" && s_router->activeApp() == ws7_suite::WS7_APP_ROADCHASE && !s_router->pickerOpen()) {
    s_router->setRoadChaseGrandTourMode(nowMs);
    s_router->restartGrandTour(nowMs);
    s_router->markDirty();
    Serial.println("RESTART tour");
    return;
  }
  if (cmd == "dialraw") {
    // Read back the accumulated observations. No new bus transaction.
    Serial.print("DIALRAW");
    for (int i=0; i<2; ++i) {
      const auto& d=s_report[i];
      Serial.printf(" addr%d=%u attempts%d=%u empty%d=%u short%d=%u bad%d=%u len%d=%u raw%d=%02x%02x%02x%02x",
        i,58+i,i,d.attempts,i,d.empty,i,d.shortRead,i,d.rejected,i,unsigned(d.length),i,
        d.bytes[0],d.bytes[1],d.bytes[2],d.bytes[3]);
    }
    Serial.println();
    return;
  }
  if (cmd == "ride") {
    const auto& g = s_router->grandTour();
    Serial.printf("RIDE cab=%d scene=%d car=%d gear=%u tools=%u civilian=%u side=%u pushes=%u rear=%u ramps=%u center=%u\n",
                  int(g.cab()),g.sceneryEra(),g.playerEra(),unsigned(g.kit()),g.toolsUsed(),
                  g.clearCount(),g.sideHits(),g.shoves(),g.rearHits(),g.transfers(),g.bullseyes());
    return;
  }
  if (cmd == "controls") {
    const auto& g = s_router->grandTour();
    Serial.printf("CONTROLS x=%d mode=%s shots=%u hits=%u rivals=%u dial=%d addr=%u reads=%u losses=%u turns=%d clicks=%u worker=%d paintstack=%u\n",
      g.playerScreenX(), g.byDial()?"dial":g.steering()?"touch":"free", unsigned(g.shots()),unsigned(g.hits()),unsigned(g.hitMask()),
      int(s_dialWasEnabled), unsigned(s_dialAddress),unsigned(s_dialReads),unsigned(s_dialLost),
      int(s_turns),unsigned(s_dialClicks),int(s_parallel && s_painter),
      unsigned(s_painter ? uxTaskGetStackHighWaterMark(s_painter) : 0));
    return;
  }
  if (cmd == "worker 1" || cmd == "worker 0") {
    s_parallel = cmd.endsWith("1");
    Serial.printf("WORKER enabled=%d\n",int(s_parallel && s_painter));
    return;
  }
  if (cmd.startsWith("simdial ")) {
    int delta=0, click=0;
    if (sscanf(cmd.c_str()+8, "%d %d", &delta, &click)==2 && delta>=-16 && delta<=16 &&
        (click==0 || click==1) && s_router->isGrandTourActive()) {
      s_router->onDial(delta, click==1);
      Serial.printf("SIMDIAL delta=%d click=%d\n",delta,click);
    }
    return;
  }
  if (cmd == "tour") {
    const auto& g = s_router->grandTourTelemetry();
    Serial.printf("TOUR ms=%u active=%u state=%s elapsed=%u ch=%u lap=%u terrain=%s vehicle=%s "
                  "pilot=%u cruise=%u speed=%u target=%u meters=%u score=%u bumps=%u passes=%u "
                  "steer=%u pace=%u worlds=%u seen=%u clean=%u boats=%u win=%u ticks=%u shots=%u hits=%u rivals=%u\n",
        unsigned(millis()), unsigned(s_router->isGrandTourActive()), g.stateId, unsigned(g.activeTimeMs),
        unsigned(g.chapterIndex+1), unsigned(g.lap), g.terrainId, g.vehicleId,
        unsigned(g.autoPilot), unsigned(g.autoSpeed), unsigned(g.speedKmh), unsigned(g.targetSpeedKmh),
        unsigned(g.distanceMeters), unsigned(g.score), unsigned(g.bumps), unsigned(g.overtakes),
        unsigned(g.autoSteerAdjusts), unsigned(g.autoSpeedAdjusts), unsigned(g.terrainsVisitedMask),
        unsigned(g.encountersSeenMask), unsigned(g.cleanMask), unsigned(g.boatChaptersCompleted), unsigned(g.victory), unsigned(g.simTicks),
        unsigned(s_router->grandTour().shots()),unsigned(s_router->grandTour().hits()),unsigned(s_router->grandTour().hitMask()));
    return;
  }
  if (cmd == "perf") {
    retireSwap();
    Serial.printf("PERF ms=%u cap=%u issued=%u retired=%u dma=%u avg_us=%u p95_ms=%u max_us=%u timeouts=%u toucherr=%u disp=%u heap=%u psram=%u stack=%u\n",
        unsigned(millis()), unsigned(s_cap), unsigned(s_swaps), unsigned(s_presented),
        unsigned(s_dmaFrames), unsigned(s_gapN ? s_renderSum / s_gapN : 0),
        unsigned(percentile95()), unsigned(s_peakGapUs), unsigned(s_timeouts),
        unsigned(s_touchErrs), unsigned(s_displayErrs), unsigned(ESP.getFreeHeap()),
        unsigned(ESP.getFreePsram()), unsigned(uxTaskGetStackHighWaterMark(nullptr)));
    return;
  }
  if (cmd == "cap 0" || cmd == "cap 10" || cmd == "cap 12" || cmd == "cap 15" || cmd == "cap 20" || cmd == "cap 18" || cmd == "cap 24" || cmd == "cap 30" || cmd == "cap 36") {
    s_cap = unsigned(atoi(rx + 4));
    s_nextUs = micros();
    s_lastIssueUs = s_peakGapUs = s_renderSum = s_gapN = 0;
    memset(s_gapHist,0,sizeof(s_gapHist));
    Serial.printf("CAP %u\n",unsigned(s_cap));
    return;
  }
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
      down.points[0] = ws7_suite::TouchPoint{0U, tx, ty, 20U};
      s_router->stepTouchAndLogic(nowMs, down, true);
      renderAndBlitIfNeeded(nowMs, true);

      ws7_suite::MultiTouchFrame up{};
      up.status = ws7_suite::MultiTouchStatus::NoContact;
      up.count = 0U;
      s_router->stepTouchAndLogic(millis(), up, true);
      renderAndBlitIfNeeded(millis(), true);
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
  s_paintDone = xSemaphoreCreateBinary();
  if (s_paintDone && s_displayReady) {
    if (xTaskCreatePinnedToCore(painter,"tour-paint",16384,nullptr,2,&s_painter,0)!=pdPASS)
      s_painter = nullptr;
  }
  if (s_router) {
    s_router->reset(millis(), 0x70570101u);
    renderAndBlitIfNeeded(millis(), true);
  }
  printStatusLine();
}

void loop() {
  const uint32_t nowMs = millis();
  handleSerialCommands(nowMs);
  pollTouch(millis());
  if (s_router) deliverDial(millis());
  renderAndBlitIfNeeded(millis(), false);
  delay(1);
}
