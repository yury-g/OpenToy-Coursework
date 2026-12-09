// SPDX-License-Identifier: MIT
// WaveshareRoundGallery — Offline 17-slide round-medallion art gallery for
// Waveshare ESP32-S3-Touch-LCD-1.85C-BOX-EN (V2 hardware, 360x360 ST77916 QSPI IPS + CST816S touch)
//
// Features:
//   - 17 public-domain artworks composed specifically for the 360x360 circular aperture:
//       01: Flammarion Engraving (1888)
//       02-08: 7 Augustus L. Jansson / Queen City Printing Ink Co. prints (1903-1907)
//       09-17: 9 Francois Delsarte "Attitudes of the Eyeball" plates (1886)
//   - Auto-advances every 12 seconds; touch left/right or swipe to browse; tap center to pause/resume.
//   - 100% offline: Wi-Fi, BLE, microphone, and speaker amplifier kept off.
//   - Bounded factory app install (0x10000, <3 MB); preserves bootloader, partition table, NVS, test, and model data.

#include <Arduino.h>
#include <Wire.h>
#include <driver/spi_master.h>
#include <esp_heap_caps.h>
#include <esp_lcd_panel_io.h>
#include <esp_lcd_panel_ops.h>
#include <esp_ota_ops.h>
#include <jpeg_decoder.h>
#include <cstring>

#include "PanelInit.h"
#include "round_gallery_data.h"

namespace {

constexpr const char* kAppName = "waveshare-round-gallery";
constexpr const char* kAppVersion = "0.1.0";
constexpr int kWidth = 360;
constexpr int kHeight = 360;
constexpr int kStripRows = 60;
constexpr uint32_t kSlideIntervalMs = 12000;
constexpr uint32_t kTouchPollMs = 15;
constexpr uint32_t kOverlayMs = 1400;
constexpr int kBacklightDuty = 700;  // 10-bit PWM (0..1023)

// Hardware handles
esp_lcd_panel_handle_t gPanel = nullptr;
esp_lcd_panel_io_handle_t gPanelIO = nullptr;
SemaphoreHandle_t gTransferDone = nullptr;
uint16_t* gFrameBuf = nullptr;   // 360x360 RGB565 big-endian in PSRAM
uint16_t* gStripBuf = nullptr;   // 360x60 RGB565 big-endian in internal DMA SRAM
uint8_t* gJpegWork = nullptr;    // 65 KiB reusable tjpgd working buffer
bool gDisplayReady = false;

// Slideshow & diagnostics state
int gSlideIndex = 0;
bool gPaused = false;
uint32_t gSlideShownAt = 0;
uint32_t gOverlayUntil = 0;
bool gOverlayActive = false;
uint32_t gDecodeUs = 0;
uint32_t gBlitUs = 0;
uint32_t gTransfers = 0;
uint32_t gDisplayErrors = 0;
uint32_t gTouchEvents = 0;
uint16_t gCenterPixelBE = 0;

// Touch tracking (CST816S on shared I2C 0x15)
struct TouchState {
  bool down = false;
  int startX = 0;
  int startY = 0;
  int lastX = 0;
  int lastY = 0;
  uint32_t downAt = 0;
};
TouchState gTouch;

bool i2cReadReg(uint8_t addr, uint8_t reg, uint8_t* data, size_t len) {
  Wire.beginTransmission(addr);
  Wire.write(reg);
  if (Wire.endTransmission(true) != 0) return false;
  if (Wire.requestFrom(addr, len) != len) {
    while (Wire.available()) Wire.read();
    return false;
  }
  for (size_t i = 0; i < len; ++i) data[i] = Wire.read();
  return true;
}

bool i2cWriteReg(uint8_t addr, uint8_t reg, uint8_t val) {
  Wire.beginTransmission(addr);
  Wire.write(reg);
  Wire.write(val);
  return Wire.endTransmission(true) == 0;
}

bool IRAM_ATTR onTransferDone(esp_lcd_panel_io_handle_t, esp_lcd_panel_io_event_data_t*, void*) {
  BaseType_t wake = pdFALSE;
  xSemaphoreGiveFromISR(gTransferDone, &wake);
  return wake == pdTRUE;
}

inline uint16_t toBE565(uint8_t r, uint8_t g, uint8_t b) {
  uint16_t v = ((uint16_t)(r & 0xF8) << 8) | ((uint16_t)(g & 0xFC) << 3) | (b >> 3);
  return (uint16_t)((v >> 8) | (v << 8));
}

int readBatteryMv() {
  uint32_t mv = 0;
  for (int i = 0; i < 4; ++i) mv += analogReadMilliVolts(8);
  mv = (mv * 3) / 4;  // 200K/100K divider -> 3x scaling
  return (mv >= 2500 && mv <= 4500) ? (int)mv : -1;
}

bool sendStrip(int y, const uint16_t* data) {
  if (!gDisplayReady || y < 0 || y + kStripRows > kHeight) return false;
  if (esp_lcd_panel_draw_bitmap(gPanel, 0, y, kWidth, y + kStripRows, data) != ESP_OK ||
      xSemaphoreTake(gTransferDone, pdMS_TO_TICKS(100)) != pdTRUE) {
    ++gDisplayErrors;
    gDisplayReady = false;
    return false;
  }
  ++gTransfers;
  return true;
}

bool boardBegin() {
  // Keep speaker amplifier off and backlight off during panel init.
  pinMode(15, OUTPUT);
  digitalWrite(15, LOW);
  pinMode(5, OUTPUT);
  digitalWrite(5, LOW);

  Wire.begin(11, 10, 400000);
  Wire.setTimeOut(12);

  // Pulse TCA9554 EXIO1 (touch reset) & EXIO2 (LCD reset) while preserving other bits.
  uint8_t cfg = 0, out = 0;
  if (!i2cReadReg(0x20, 3, &cfg, 1) || !i2cReadReg(0x20, 1, &out, 1)) {
    Serial.println("ERR: TCA9554 not found at 0x20");
    return false;
  }
  if (!i2cWriteReg(0x20, 1, out & ~0x03) || !i2cWriteReg(0x20, 3, cfg & ~0x03)) return false;
  delay(10);
  if (!i2cWriteReg(0x20, 1, out | 0x03)) return false;
  delay(120);

  pinMode(4, INPUT_PULLUP);
  i2cWriteReg(0x15, 0xFE, 0xFF);  // Disable CST816 auto-sleep for consistent polling

  spi_bus_config_t bus = {};
  bus.data0_io_num = 46;
  bus.data1_io_num = 45;
  bus.sclk_io_num = 40;
  bus.data2_io_num = 42;
  bus.data3_io_num = 41;
  bus.data4_io_num = bus.data5_io_num = bus.data6_io_num = bus.data7_io_num = -1;
  bus.max_transfer_sz = kWidth * kStripRows * 2;
  bus.flags = SPICOMMON_BUSFLAG_MASTER;
  if (spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO) != ESP_OK) {
    Serial.println("ERR: spi_bus_initialize failed");
    return false;
  }

  // Verify panel ID (case2 ST77916) at 5 MHz before switching to 40 MHz.
  esp_lcd_panel_io_spi_config_t io = {};
  io.cs_gpio_num = 21;
  io.dc_gpio_num = -1;
  io.spi_mode = 0;
  io.pclk_hz = 5000000;
  io.trans_queue_depth = 1;
  io.lcd_cmd_bits = 32;
  io.lcd_param_bits = 8;
  io.flags.quad_mode = 1;
  if (esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)SPI2_HOST, &io, &gPanelIO) != ESP_OK) return false;
  uint8_t id[4] = {};
  esp_err_t err = esp_lcd_panel_io_rx_param(gPanelIO, 0x0b000400, id, sizeof(id));
  esp_lcd_panel_io_del(gPanelIO);
  gPanelIO = nullptr;
  if (err != ESP_OK || id[0] != 0 || id[1] != 2 || id[2] != 0x7f || id[3] != 0x7f) {
    Serial.printf("ERR: Unexpected ST77916 panel ID %02x %02x %02x %02x\n", id[0], id[1], id[2], id[3]);
    return false;
  }

  gTransferDone = xSemaphoreCreateBinary();
  gStripBuf = (uint16_t*)heap_caps_malloc(kWidth * kStripRows * 2, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
  gFrameBuf = (uint16_t*)heap_caps_malloc(kWidth * kHeight * 2, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  gJpegWork = (uint8_t*)heap_caps_malloc(65536, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  if (!gTransferDone || !gStripBuf || !gFrameBuf || !gJpegWork) {
    Serial.println("ERR: Buffer allocation failed");
    return false;
  }

  io.pclk_hz = 40000000;
  io.on_color_trans_done = onTransferDone;
  if (esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)SPI2_HOST, &io, &gPanelIO) != ESP_OK) return false;

  st77916_vendor_config_t vendor = {};
  vendor.flags.use_qspi_interface = 1;
  vendor.init_cmds = vendor_specific_init_new;
  vendor.init_cmds_size = sizeof(vendor_specific_init_new) / sizeof(vendor_specific_init_new[0]);

  esp_lcd_panel_dev_config_t pc = {};
  pc.reset_gpio_num = -1;
  pc.rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB;
  pc.bits_per_pixel = 16;
  pc.data_endian = LCD_RGB_DATA_ENDIAN_BIG;
  pc.vendor_config = &vendor;

  if (esp_lcd_new_panel_st77916(gPanelIO, &pc, &gPanel) != ESP_OK ||
      esp_lcd_panel_init(gPanel) != ESP_OK ||
      esp_lcd_panel_disp_on_off(gPanel, true) != ESP_OK) {
    Serial.println("ERR: ST77916 panel init failed");
    return false;
  }

  gDisplayReady = true;
  memset(gStripBuf, 0, kWidth * kStripRows * 2);
  for (int y = 0; y < kHeight; y += kStripRows) {
    if (!sendStrip(y, gStripBuf)) return false;
  }

  if (!ledcAttach(5, 20000, 10)) return false;
  ledcWrite(5, kBacklightDuty);
  analogReadResolution(12);
  analogSetPinAttenuation(8, ADC_11db);
  return true;
}

void drawFilledCircle(uint16_t* fb, int cx, int cy, int r, uint16_t colorBE) {
  int r2 = r * r;
  for (int y = cy - r; y <= cy + r; ++y) {
    if (y < 0 || y >= kHeight) continue;
    for (int x = cx - r; x <= cx + r; ++x) {
      if (x < 0 || x >= kWidth) continue;
      int dx = x - cx, dy = y - cy;
      if (dx * dx + dy * dy <= r2) fb[y * kWidth + x] = colorBE;
    }
  }
}

void drawFilledRect(uint16_t* fb, int x0, int y0, int w, int h, uint16_t colorBE) {
  for (int y = y0; y < y0 + h; ++y) {
    if (y < 0 || y >= kHeight) continue;
    for (int x = x0; x < x0 + w; ++x) {
      if (x < 0 || x >= kWidth) continue;
      fb[y * kWidth + x] = colorBE;
    }
  }
}

// Draw a discreet pause/play glyph badge inside the safe top arc when requested.
void drawStatusOverlay(uint16_t* fb, bool showFlashBadge) {
  if (!gPaused && !showFlashBadge) return;
  const uint16_t pillBg = toBE565(26, 28, 34);
  const uint16_t cream = toBE565(247, 242, 229);
  const uint16_t crimson = toBE565(186, 40, 36);

  if (showFlashBadge) {
    // Small pill at top inner safe zone (cx=180, cy=25)
    drawFilledCircle(fb, 166, 25, 11, pillBg);
    drawFilledCircle(fb, 194, 25, 11, pillBg);
    drawFilledRect(fb, 166, 14, 28, 22, pillBg);
    if (gPaused) {
      // Two pause bars
      drawFilledRect(fb, 173, 19, 4, 12, cream);
      drawFilledRect(fb, 183, 19, 4, 12, cream);
    } else {
      // Play triangle
      for (int dx = 0; dx < 10; ++dx) {
        int halfH = (10 - dx) * 6 / 10;
        drawFilledRect(fb, 176 + dx, 25 - halfH, 1, halfH * 2 + 1, cream);
      }
    }
  } else if (gPaused) {
    // Persistent tiny crimson dot at 12 o'clock inner edge while paused
    drawFilledCircle(fb, 180, 20, 4, crimson);
  }
}

bool blitFramebuffer() {
  if (!gDisplayReady) return false;
  uint32_t t0 = micros();
  for (int y = 0; y < kHeight; y += kStripRows) {
    memcpy(gStripBuf, gFrameBuf + y * kWidth, kWidth * kStripRows * 2);
    if (!sendStrip(y, gStripBuf)) return false;
  }
  gBlitUs = micros() - t0;
  return true;
}

bool renderSlide(int idx, bool showBadge = false) {
  if (!gDisplayReady) return false;
  idx = ((idx % ROUND_SLIDE_COUNT) + ROUND_SLIDE_COUNT) % ROUND_SLIDE_COUNT;
  gSlideIndex = idx;

  const auto& meta = kRoundSlides[idx];
  esp_jpeg_image_cfg_t cfg = {};
  cfg.indata = const_cast<uint8_t*>(meta.jpg);
  cfg.indata_size = meta.jpg_len;
  cfg.outbuf = reinterpret_cast<uint8_t*>(gFrameBuf);
  cfg.outbuf_size = kWidth * kHeight * 2;
  cfg.out_format = JPEG_IMAGE_FORMAT_RGB565;
  cfg.out_scale = JPEG_IMAGE_SCALE_0;
  cfg.flags.swap_color_bytes = 1;  // Big-endian RGB565 for ST77916 DMA
  cfg.advanced.working_buffer = gJpegWork;
  cfg.advanced.working_buffer_size = 65536;

  esp_jpeg_image_output_t out = {};
  uint32_t t0 = micros();
  esp_err_t err = esp_jpeg_decode(&cfg, &out);
  gDecodeUs = micros() - t0;
  if (err != ESP_OK || out.width != kWidth || out.height != kHeight) {
    Serial.printf("ERR: JPEG decode failed slide=%d err=%d (%ux%u)\n", idx, (int)err, out.width, out.height);
    return false;
  }

  gCenterPixelBE = gFrameBuf[(kHeight / 2) * kWidth + (kWidth / 2)];
  drawStatusOverlay(gFrameBuf, showBadge);
  if (!blitFramebuffer()) return false;

  gSlideShownAt = millis();
  if (showBadge) {
    gOverlayActive = true;
    gOverlayUntil = gSlideShownAt + kOverlayMs;
  } else {
    gOverlayActive = false;
  }

  Serial.printf("SLIDE %02d/%02d slug=%s title=\"%s\" decode_us=%lu blit_us=%lu paused=%d center_be=0x%04x\n",
                idx + 1, ROUND_SLIDE_COUNT, meta.slug, meta.title,
                (unsigned long)gDecodeUs, (unsigned long)gBlitUs, gPaused ? 1 : 0, gCenterPixelBE);
  return true;
}

void printDiagnostics() {
  const auto* part = esp_ota_get_running_partition();
  const auto& meta = kRoundSlides[gSlideIndex];
  Serial.printf(
      "GALLERY app=%s version=%s slot=0x%lx ready=%d slide=%d/%d slug=%s paused=%d "
      "decode_us=%lu blit_us=%lu transfers=%lu errors=%lu touches=%lu battery_mv=%d heap=%lu psram=%lu\n",
      kAppName, kAppVersion, part ? (unsigned long)part->address : 0UL, gDisplayReady ? 1 : 0,
      gSlideIndex + 1, ROUND_SLIDE_COUNT, meta.slug, gPaused ? 1 : 0,
      (unsigned long)gDecodeUs, (unsigned long)gBlitUs, (unsigned long)gTransfers,
      (unsigned long)gDisplayErrors, (unsigned long)gTouchEvents, readBatteryMv(),
      (unsigned long)ESP.getFreeHeap(), (unsigned long)ESP.getFreePsram());
}

void pollTouch(uint32_t now) {
  uint8_t bytes[6] = {};
  bool ok = i2cReadReg(0x15, 1, bytes, 6);
  if (!ok || bytes[1] > 1) return;

  bool isDown = false;
  int tx = -1, ty = -1;
  if (bytes[1] == 1) {
    tx = ((bytes[2] & 0x0F) << 8) | bytes[3];
    ty = ((bytes[4] & 0x0F) << 8) | bytes[5];
    uint8_t ev = bytes[2] >> 6;
    if (tx < kWidth && ty < kHeight && ev != 3) {
      isDown = (ev != 1);
    }
  }

  if (isDown && !gTouch.down) {
    gTouch.down = true;
    gTouch.startX = gTouch.lastX = tx;
    gTouch.startY = gTouch.lastY = ty;
    gTouch.downAt = now;
  } else if (isDown && gTouch.down) {
    gTouch.lastX = tx;
    gTouch.lastY = ty;
  } else if (!isDown && gTouch.down) {
    // Release-to-activate gesture handling
    gTouch.down = false;
    ++gTouchEvents;
    int dx = gTouch.lastX - gTouch.startX;
    if (dx <= -40) {
      // Swipe left -> next slide
      renderSlide(gSlideIndex + 1, false);
    } else if (dx >= 40) {
      // Swipe right -> previous slide
      renderSlide(gSlideIndex - 1, false);
    } else if (gTouch.lastX >= 215) {
      // Right tap -> next slide
      renderSlide(gSlideIndex + 1, false);
    } else if (gTouch.lastX <= 145) {
      // Left tap -> previous slide
      renderSlide(gSlideIndex - 1, false);
    } else {
      // Center tap -> toggle pause/resume
      gPaused = !gPaused;
      renderSlide(gSlideIndex, true);
    }
  }
}

void handleSerial() {
  while (Serial.available()) {
    int c = Serial.read();
    if (c == '?') {
      printDiagnostics();
    } else if (c == 'n' || c == 'N' || c == '>') {
      renderSlide(gSlideIndex + 1, false);
    } else if (c == 'p' || c == 'P' || c == '<') {
      renderSlide(gSlideIndex - 1, false);
    } else if (c == ' ') {
      gPaused = !gPaused;
      renderSlide(gSlideIndex, true);
    } else if (c >= '1' && c <= '9') {
      renderSlide(c - '1', false);
    }
  }
}

}  // namespace

void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.printf("BOOT %s v%s slides=%d interval_ms=%lu\n",
                kAppName, kAppVersion, ROUND_SLIDE_COUNT, (unsigned long)kSlideIntervalMs);

  if (!boardBegin()) {
    Serial.println("FATAL: Waveshare 1.85C V2 display initialization failed");
    return;
  }

  renderSlide(0, false);
  printDiagnostics();
}

void loop() {
  handleSerial();
  if (!gDisplayReady) {
    delay(20);
    return;
  }

  uint32_t now = millis();
  static uint32_t lastTouchPoll = 0;
  if (uint32_t(now - lastTouchPoll) >= kTouchPollMs) {
    lastTouchPoll = now;
    pollTouch(now);
  }

  if (gOverlayActive && int32_t(now - gOverlayUntil) >= 0) {
    gOverlayActive = false;
    renderSlide(gSlideIndex, false);
  }

  if (!gPaused && uint32_t(now - gSlideShownAt) >= kSlideIntervalMs) {
    renderSlide(gSlideIndex + 1, false);
  }

  delay(2);
}
