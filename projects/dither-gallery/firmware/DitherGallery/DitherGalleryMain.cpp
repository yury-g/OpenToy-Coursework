// SPDX-License-Identifier: MIT
#include <Arduino.h>
#include <Wire.h>
#include <esp_heap_caps.h>
#include <esp_ota_ops.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>

#include "Controllers.h"
#include "ST7305_U8g2.h"

#if __has_include("DitherMetadata.h")
#include "DitherMetadata.h"
#include "DitherEngine.h"
#include "DitherGalleryUI.h"
#else
#include "../../engine/DitherMetadata.h"
#include "../../engine/DitherEngine.h"
#include "../../engine/DitherGalleryUI.h"
#endif

#if __has_include("Telemetry.h")
#include "Telemetry.h"
#else
#include "../../../animatronic-eyes/shared/Telemetry.h"
#endif

namespace {
using namespace dither_gallery;

class GalleryWireI2cBus final : public I2cBus {
 public:
  void begin() {
    Wire.begin(kI2cSdaPin, kI2cSclPin, kI2cClockHz);
    Wire.setTimeOut(kI2cTimeoutMs);
    delay(20);
  }

  bool write(uint8_t addr, const uint8_t* data, size_t len) override {
    Wire.beginTransmission(addr);
    if (len > 0 && data) {
      Wire.write(data, len);
    }
    return Wire.endTransmission() == 0;
  }

  bool writeRead(uint8_t addr,
                 const uint8_t* tx,
                 size_t txLen,
                 uint8_t* rx,
                 size_t rxLen,
                 uint32_t delayUsVal) override {
    Wire.beginTransmission(addr);
    if (txLen > 0 && tx) {
      Wire.write(tx, txLen);
    }
    if (Wire.endTransmission() != 0) {
      return false;
    }
    if (delayUsVal > 0) {
      delayMicroseconds(delayUsVal);
    }
    if (Wire.requestFrom(addr, rxLen) != rxLen) {
      return false;
    }
    for (size_t i = 0; i < rxLen; ++i) {
      rx[i] = uint8_t(Wire.read());
    }
    return true;
  }

  void delayUs(uint32_t us) override { delayMicroseconds(us); }
};

void* psramAlloc(size_t bytes) {
  if (bytes == 0) return nullptr;
  void* ptr = heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!ptr && bytes <= 16384u) {
    ptr = heap_caps_malloc(bytes, MALLOC_CAP_8BIT);
  }
  return ptr;
}

void psramFree(void* ptr) {
  if (ptr) {
    heap_caps_free(ptr);
  }
}

ST7305_U8g2 lcd(kLcdSckPin, kLcdMosiPin, kLcdDcPin, kLcdCsPin, kLcdRstPin);
U8G2* u8g2 = nullptr;
GalleryWireI2cBus i2cBus;
GalleryControllers controllers;
DitherGalleryApp app;
SemaphoreHandle_t stateMutex = nullptr;

// Display-task-owned buffers & engine (never touched by inputTask or loop).
DitherEngine displayEngine;
GallerySnapshot displaySnap{};
DisplayFrame frame{};
uint32_t lastEffectEpoch = 0;
uint32_t lastReinitEpoch = 0;
uint32_t lastStepMs = 0;
uint32_t displayFrameHash = 0;
bool havePresented = false;
feather_water::Telemetry telemetry;

// Protected by stateMutex for read-only serial telemetry.
ControllerDiagnostics sharedDiag{};
uint32_t sharedFrameHash = 0;
bool lcdReady = false;
bool engineAllocOk = false;
bool tasksReady = false;

void reportStatus(uint32_t nowMs) {
  if (telemetry.pending()) return;
  if (!stateMutex || xSemaphoreTake(stateMutex, pdMS_TO_TICKS(10)) != pdTRUE) {
    telemetry.append("STATUS err=mutex_timeout tasks_ok=%d ms=%lu\n",
                     tasksReady ? 1 : 0, static_cast<unsigned long>(nowMs));
    return;
  }
  GallerySnapshot snap;
  app.takeSnapshot(nowMs, snap);
  const uint32_t fpsVal = app.fps();
  const uint32_t xfers = app.transfers();
  const uint32_t skip = app.skipped();
  const ControllerDiagnostics dSnap = sharedDiag;
  const uint32_t hashSnap = sharedFrameHash;
  xSemaphoreGive(stateMutex);

  const auto* appPart = esp_ota_get_running_partition();
  const unsigned long slotAddr = appPart ? static_cast<unsigned long>(appPart->address) : 0UL;
  const auto& ed = effectDescriptor(snap.effect);
  const auto& ad = algorithmDescriptor(snap.algorithm);

  telemetry.append(
      "APP id=%s version=%s created=%s revision=%s target=%s bat=%s slot=0x%lx tasks_ok=%d ms=%lu\n",
      appId, version, created, dither_gallery::revision, target, batteryText,
      slotAddr, tasksReady ? 1 : 0, static_cast<unsigned long>(nowMs));
  telemetry.append(
      "DISPLAY ready=%d width=%d height=%d overlay=%d menu=%d fps=%lu xfers=%lu skip=%lu hash=%08lx\n",
      lcdReady ? 1 : 0, kWidth, kHeight, snap.overlayVisible ? 1 : 0,
      snap.menuOpen ? 1 : 0, static_cast<unsigned long>(fpsVal),
      static_cast<unsigned long>(xfers), static_cast<unsigned long>(skip),
      static_cast<unsigned long>(hashSnap));
  telemetry.append(
      "DITHER effect=%s algo=%s playing=%d autoplay=%d p0=%d p1=%d p2=%d psram_ok=%d free_psram=%lu\n",
      ed.idStr, ad.idStr, snap.isPlaying ? 1 : 0, snap.autoplay ? 1 : 0,
      snap.params[0], snap.params[1], snap.params[2], engineAllocOk ? 1 : 0,
      static_cast<unsigned long>(ESP.getFreePsram()));
  telemetry.append(
      "CONTROLS stick_on=%d pad_on=%d stick_err=%lu pad_err=%lu key_gpio=%d boot=reserved audio=off mic=off\n",
      dSnap.stickOnline ? 1 : 0, dSnap.padOnline ? 1 : 0,
      static_cast<unsigned long>(dSnap.stickErrors),
      static_cast<unsigned long>(dSnap.padErrors), kKeyButtonPin);
}

void handleSerial(uint32_t nowMs) {
  static char line[24];
  static uint8_t len = 0;
  constexpr unsigned kMaxSerialBytesPerLoop = 32;
  for (unsigned count = 0; count < kMaxSerialBytesPerLoop && Serial.available(); ++count) {
    const int c = Serial.read();
    if (c == '\r' || c == '\n') {
      line[len] = '\0';
      if (std::strcmp(line, "?") == 0 || std::strcmp(line, "status") == 0) {
        reportStatus(nowMs);
      } else if (std::strcmp(line, "H") == 0 || std::strcmp(line, "overlay") == 0) {
        if (stateMutex && xSemaphoreTake(stateMutex, pdMS_TO_TICKS(5)) == pdTRUE) {
          app.toggleOverlay();
          xSemaphoreGive(stateMutex);
        }
        reportStatus(nowMs);
      }
      len = 0;
    } else if (c == '?' && len == 0) {
      reportStatus(nowMs);
    } else if (c >= 32 && c <= 126 && len < sizeof(line) - 1) {
      line[len++] = char(c);
    }
  }
}

void inputTask(void*) {
  TickType_t lastWake = xTaskGetTickCount();
  const TickType_t periodTicks = std::max<TickType_t>(1, pdMS_TO_TICKS(kInputPeriodMs));
  for (;;) {
    vTaskDelayUntil(&lastWake, periodTicks);
    const uint32_t nowMs = millis();
    StickSample stick;
    PadEvents pad;
    const bool polled = controllers.poll(nowMs, i2cBus, stick, pad);
    const bool keyDown = (digitalRead(kKeyButtonPin) == LOW);
    const ControllerDiagnostics diag = controllers.diagnostics();
    if (xSemaphoreTake(stateMutex, portMAX_DELAY) == pdTRUE) {
      sharedDiag = diag;
      if (polled) {
        app.onInputPoll(nowMs, stick, pad, keyDown);
      }
      xSemaphoreGive(stateMutex);
    }
  }
}

void displayTask(void*) {
  TickType_t lastWake = xTaskGetTickCount();
  for (;;) {
    const uint32_t startMs = millis();
    bool due = false;
    if (xSemaphoreTake(stateMutex, portMAX_DELAY) == pdTRUE) {
      due = app.shouldRunDisplay(startMs);
      if (due) {
        app.takeSnapshot(startMs, displaySnap);
      }
      xSemaphoreGive(stateMutex);
    }

    if (due) {
      const uint32_t dtMs = uint32_t(startMs - lastStepMs);
      lastStepMs = startMs;
      bool transferred = false;

      if (lcdReady && u8g2) {
        if (displayEngine.valid()) {
          DitherGalleryApp::syncEngine(displaySnap, displayEngine, &lastEffectEpoch, &lastReinitEpoch);
          if (!displaySnap.menuOpen && displaySnap.isPlaying) {
            displayEngine.step(dtMs);
          }
        }
        // Renders either full 400x300 scene or explicit MEM ALLOC FAILED card (never silent blank screen).
        renderGalleryFrame(displaySnap, displayEngine, frame);
        const uint32_t hash = frame.fnv1aHash();
        if (!havePresented || hash != displayFrameHash) {
          uint8_t* buf = u8g2->getBufferPtr();
          if (buf) {
            std::memset(buf, 0xFF, size_t(kSt7305BufferBytes));
            packToU8g2R1(frame, buf, size_t(kSt7305BufferBytes));
            u8g2->sendBuffer();
            displayFrameHash = hash;
            havePresented = true;
            transferred = true;
          }
        }
      }

      const uint32_t doneMs = millis();
      if (xSemaphoreTake(stateMutex, portMAX_DELAY) == pdTRUE) {
        if (transferred) {
          sharedFrameHash = displayFrameHash;
        }
        app.completeDisplayFrame(doneMs, transferred);
        xSemaphoreGive(stateMutex);
      }
    }

    uint32_t waitMs = kDisplayPeriodMs;
    if (xSemaphoreTake(stateMutex, portMAX_DELAY) == pdTRUE) {
      const uint32_t nowMs = millis();
      const int32_t rem = int32_t(app.nextDisplayDeadlineMs() - nowMs);
      waitMs = (rem > 1) ? uint32_t(std::min<int32_t>(rem, int32_t(kDisplayPeriodMs))) : 1u;
      xSemaphoreGive(stateMutex);
    }
    lastWake = xTaskGetTickCount();
    const TickType_t waitTicks = std::max<TickType_t>(1, pdMS_TO_TICKS(waitMs));
    vTaskDelayUntil(&lastWake, waitTicks);
  }
}

}  // namespace

void setup() {
  Serial.setTxBufferSize(2048);
  Serial.setTxTimeoutMs(0);
  Serial.begin(115200);

  // Quiet speaker: PA GPIO 46 held LOW, no audio or mic init.
  pinMode(kSpeakerPaPin, OUTPUT);
  digitalWrite(kSpeakerPaPin, LOW);
  pinMode(kKeyButtonPin, INPUT_PULLUP);

  lcd.begin(0, U8G2_R1);
  u8g2 = lcd.getU8g2();
  lcd.fullInit();
  if (u8g2 && u8g2->getBufferPtr()) {
    std::memset(u8g2->getBufferPtr(), 0xFF, size_t(kSt7305BufferBytes));
    u8g2->sendBuffer();
    delay(50);
    lcdReady = true;
  }

  i2cBus.begin();

  const uint32_t seed = esp_random() ^ 0xD174E201u;
  const uint32_t startMs = millis();
  app.reset(startMs, seed ? seed : 0xD174E201u);
  lastStepMs = startMs;

  engineAllocOk = displayEngine.init(kWidth, kHeight, seed ? seed : 0xD174E201u, psramAlloc, psramFree);
  if (!engineAllocOk) {
    telemetry.append("ERROR dither_psram_alloc_failed free_psram=%lu\n",
                     static_cast<unsigned long>(ESP.getFreePsram()));
  }

  stateMutex = xSemaphoreCreateMutex();
  bool inputTaskOk = false;
  bool displayTaskOk = false;
  if (stateMutex) {
    inputTaskOk = xTaskCreatePinnedToCore(
                      inputTask, "dither_in", 4096, nullptr, 3, nullptr, 0) == pdPASS;
    displayTaskOk = xTaskCreatePinnedToCore(
                        displayTask, "dither_disp", 8192, nullptr, 2, nullptr, 1) == pdPASS;
  }
  tasksReady = (stateMutex != nullptr) && inputTaskOk && displayTaskOk;
  if (!tasksReady) {
    telemetry.append("ERROR dither_init mutex=%d in_task=%d disp_task=%d\n",
                     stateMutex ? 1 : 0, inputTaskOk ? 1 : 0, displayTaskOk ? 1 : 0);
  }
}

void loop() {
  telemetry.pump(Serial);
  handleSerial(millis());
  delay(5);
}
