// SPDX-License-Identifier: MIT
#include <Arduino.h>
#include <Wire.h>
#include <esp_heap_caps.h>
#include <esp_ota_ops.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>

#include <algorithm>
#include <cstdarg>
#include <cstdio>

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
  void* p = heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  return p ? p : heap_caps_malloc(bytes, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
}

void* smallAlloc(size_t bytes) {
  if (bytes == 0) return nullptr;
  void* internalPtr = heap_caps_malloc(bytes, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  return internalPtr ? internalPtr : heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
}

void galleryDisplayYield(void*) {
  static uint32_t lastYieldUs = 0;
  const uint32_t nowUs = micros();
  if (uint32_t(nowUs - lastYieldUs) >= 4000u) {
    lastYieldUs = nowUs;
    vTaskDelay(1);
  }
}

void psramFree(void* ptr) {
  if (ptr) {
    heap_caps_free(ptr);
  }
}

ContentFpsTracker contentFps{};

template <size_t Capacity = 2048>
class GalleryBoundedTelemetry {
 public:
  bool pending() const { return sent_ < used_; }
  void append(const char* format, ...) {
    va_list args;
    va_start(args, format);
    const int n = std::vsnprintf(bytes_ + used_, Capacity - used_, format, args);
    va_end(args);
    if (n >= 0 && size_t(n) < (Capacity - used_)) {
      used_ += size_t(n);
    }
  }
  template <class Port>
  void pump(Port& port) {
    if (!port) {
      used_ = sent_ = 0;
      return;
    }
    if (!pending()) return;
    const int space = port.availableForWrite();
    if (space <= 0) return;
    size_t n = used_ - sent_;
    if (n > size_t(space)) n = size_t(space);
    sent_ += port.write(reinterpret_cast<const unsigned char*>(bytes_ + sent_), n);
    if (sent_ == used_) used_ = sent_ = 0;
  }

 private:
  char bytes_[Capacity]{};
  size_t used_ = 0;
  size_t sent_ = 0;
};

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
GalleryBoundedTelemetry<2048> telemetry;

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
  const uint32_t framesVal = app.frames();
  const uint32_t xfers = app.transfers();
  const uint32_t skip = app.skipped();
  const uint32_t renUs = app.lastRenderUs();
  const uint32_t maxRenUs = app.maxRenderUs();
  const uint32_t txUs = app.lastPackSendUs();
  const uint32_t maxTxUs = app.maxPackSendUs();
  const auto doneEff = app.completedEffect();
  const auto doneAlg = app.completedAlgo();
  const uint32_t doneEffEp = app.completedEffectEpoch();
  const uint32_t doneStateEp = app.completedStateEpoch();
  const ControllerDiagnostics dSnap = sharedDiag;
  const uint32_t hashSnap = sharedFrameHash;
  xSemaphoreGive(stateMutex);

  const float stickVx = dSnap.stickOnline ? -GalleryControllers::decodeAxis(dSnap.stickRawY) : 0.0f;
  const float stickVy = dSnap.stickOnline ? GalleryControllers::decodeAxis(dSnap.stickRawX) : 0.0f;
  const float padVx = dSnap.padOnline ? -GalleryControllers::decodeAxis(dSnap.padRawX) : 0.0f;
  const float padVy = dSnap.padOnline ? GalleryControllers::decodeAxis(dSnap.padRawY) : 0.0f;

  const auto* appPart = esp_ota_get_running_partition();
  const unsigned long slotAddr = appPart ? static_cast<unsigned long>(appPart->address) : 0UL;
  const auto& ed = effectDescriptor(snap.effect);
  const auto& ad = algorithmDescriptor(snap.algorithm);

  telemetry.append(
      "APP id=%s version=%s created=%s revision=%s target=%s bat=%s slot=0x%lx tasks_ok=%d ms=%lu\n",
      appId, version, created, dither_gallery::revision, target, batteryText,
      slotAddr, tasksReady ? 1 : 0, static_cast<unsigned long>(nowMs));
  telemetry.append(
      "DISPLAY ready=%d width=%d height=%d overlay=%d menu=%d fps=%lu frames=%lu xfers=%lu skip=%lu render_us=%lu max_render_us=%lu pack_send_us=%lu max_pack_send_us=%lu done_eff=%s done_alg=%s done_ep=%lu,%lu hash=%08lx\n",
      lcdReady ? 1 : 0, kWidth, kHeight, snap.overlayVisible ? 1 : 0,
      snap.menuOpen ? 1 : 0, static_cast<unsigned long>(fpsVal),
      static_cast<unsigned long>(framesVal),
      static_cast<unsigned long>(xfers), static_cast<unsigned long>(skip),
      static_cast<unsigned long>(renUs), static_cast<unsigned long>(maxRenUs),
      static_cast<unsigned long>(txUs), static_cast<unsigned long>(maxTxUs),
      effectDescriptor(doneEff).idStr, algorithmDescriptor(doneAlg).idStr,
      static_cast<unsigned long>(doneEffEp), static_cast<unsigned long>(doneStateEp),
      static_cast<unsigned long>(hashSnap));
  telemetry.append(
      "DITHER effect=%s algo=%s ep=%lu,%lu playing=%d autoplay=%d zoom=%.2f adv=%d p0=%d p1=%d p2=%d psram_ok=%d free_psram=%lu\n",
      ed.idStr, ad.idStr, static_cast<unsigned long>(snap.effectEpoch),
      static_cast<unsigned long>(snap.stateEpoch),
      snap.isPlaying ? 1 : 0, snap.autoplay ? 1 : 0,
      double(snap.zoom), snap.advancedParamMode ? 1 : 0,
      snap.params[0], snap.params[1], snap.params[2], engineAllocOk ? 1 : 0,
      static_cast<unsigned long>(ESP.getFreePsram()));
  telemetry.append(
      "CONTROLS stick_on=%d pad_on=%d stick_raw=%u,%u stick_n=%.2f,%.2f pad_raw=%u,%u pad_n=%.2f,%.2f stick_err=%lu pad_err=%lu key_gpio=%d boot=reserved audio=off mic=off\n",
      dSnap.stickOnline ? 1 : 0, dSnap.padOnline ? 1 : 0,
      unsigned(dSnap.stickRawX), unsigned(dSnap.stickRawY), stickVx, stickVy,
      unsigned(dSnap.padRawX), unsigned(dSnap.padRawY), padVx, padVy,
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
      uint32_t renderUs = 0;
      uint32_t packSendUs = 0;
      uint32_t contentHash = 0;
      const ContentActivityState act =
          displaySnap.menuOpen
              ? ContentActivityState::Idle
              : (displaySnap.isPlaying ? ContentActivityState::Active
                                       : ContentActivityState::Paused);
      contentFps.refreshDisplay(startMs, act);
      const ui_detail::PersistentFpsGauge gauge{contentFps.displayFps, contentFps.displayState, true};

      if (lcdReady && u8g2) {
        const uint32_t r0Us = micros();
        if (displayEngine.valid()) {
          DitherGalleryApp::syncEngine(displaySnap, displayEngine, &lastEffectEpoch, &lastReinitEpoch);
          if (!displaySnap.menuOpen && displaySnap.isPlaying) {
            displayEngine.step(dtMs);
          }
        }
        // Renders either full 400x300 scene or explicit MEM ALLOC FAILED card (never silent blank screen).
        renderGalleryFrame(displaySnap, displayEngine, frame, nullptr, &contentHash, &gauge);
        const uint32_t hash = frame.fnv1aHash();
        renderUs = uint32_t(micros() - r0Us);
        if (!havePresented || hash != displayFrameHash) {
          const uint32_t s0Us = micros();
          uint8_t* buf = u8g2->getBufferPtr();
          if (buf) {
            std::memset(buf, 0xFF, size_t(kSt7305BufferBytes));
            packToU8g2R1(frame, buf, size_t(kSt7305BufferBytes));
            u8g2->sendBuffer();
            displayFrameHash = hash;
            havePresented = true;
            transferred = true;
          }
          packSendUs = uint32_t(micros() - s0Us);
        }
      }
      contentFps.recordCompleted(millis(), contentHash, transferred, act);

      const uint32_t doneMs = millis();
      if (xSemaphoreTake(stateMutex, portMAX_DELAY) == pdTRUE) {
        if (transferred) {
          sharedFrameHash = displayFrameHash;
        }
        app.completeDisplayFrame(doneMs, transferred, &displaySnap, renderUs, packSendUs);
        xSemaphoreGive(stateMutex);
      }
    }

    uint32_t waitMs = kDisplayPeriodMs;
    if (xSemaphoreTake(stateMutex, portMAX_DELAY) == pdTRUE) {
      const uint32_t nowMs = millis();
      const int32_t rem = int32_t(app.nextDisplayDeadlineMs() - nowMs);
      waitMs = (rem > 2) ? uint32_t(std::min<int32_t>(rem, int32_t(kDisplayPeriodMs))) : 2u;
      xSemaphoreGive(stateMutex);
    }
    lastWake = xTaskGetTickCount();
    const TickType_t waitTicks = std::max<TickType_t>(2, pdMS_TO_TICKS(waitMs));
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

  contentFps.reset(startMs);
  engineAllocOk = displayEngine.init(
      kWidth, kHeight, seed ? seed : 0xD174E201u, psramAlloc, psramFree, galleryDisplayYield, nullptr,
      smallAlloc, psramFree);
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
                        displayTask, "dither_disp", 8192, nullptr, 1, nullptr, 1) == pdPASS;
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
