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
#include <cstring>

#include "Controllers.h"
#include "ST7305_U8g2.h"
#include "VibesApp.h"
#include "VibesEngine.h"
#include "VibesMetadata.h"

namespace {
using namespace vibes_app;
using dither_gallery::ControllerDiagnostics;
using dither_gallery::DisplayFrame;
using dither_gallery::GalleryControllers;
using dither_gallery::I2cBus;
using dither_gallery::PadEvents;
using dither_gallery::StickSample;
using dither_gallery::kHeight;
using dither_gallery::kI2cClockHz;
using dither_gallery::kI2cSclPin;
using dither_gallery::kI2cSdaPin;
using dither_gallery::kI2cTimeoutMs;
using dither_gallery::kKeyButtonPin;
using dither_gallery::kLcdCsPin;
using dither_gallery::kLcdDcPin;
using dither_gallery::kLcdMosiPin;
using dither_gallery::kLcdRstPin;
using dither_gallery::kLcdSckPin;
using dither_gallery::kSpeakerPaPin;
using dither_gallery::kSt7305BufferBytes;
using dither_gallery::kWidth;
using dither_gallery::packToU8g2R1;

class VibesWireI2cBus final : public I2cBus {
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
  void* p = heap_caps_malloc(bytes, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  return p ? p : heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
}

void psramFree(void* ptr) {
  if (ptr) heap_caps_free(ptr);
}

dither_gallery::ContentFpsTracker contentFps{};

void vibesDisplayYield(void*) {
  static uint32_t lastYieldUs = 0;
  const uint32_t nowUs = micros();
  if (uint32_t(nowUs - lastYieldUs) >= 4000u) {
    lastYieldUs = nowUs;
    vTaskDelay(1);
  }
}

template <size_t Capacity = 2048>
class BoundedTelemetry {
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
VibesWireI2cBus i2cBus;
GalleryControllers controllers;
VibesApp app;
SemaphoreHandle_t stateMutex = nullptr;

VibesEngine displayEngine;
VibesSnapshot displaySnap{};
DisplayFrame frame{};
uint32_t lastSceneEpoch = 0;
uint32_t lastReinitEpoch = 0;
uint32_t lastStepMs = 0;
uint32_t displayFrameHash = 0;
bool havePresented = false;
BoundedTelemetry<2048> telemetry;

ControllerDiagnostics sharedDiag{};
uint32_t sharedFrameHash = 0;
bool lcdReady = false;
bool engineAllocOk = false;
bool tasksReady = false;

const char* modeName(VibesMode m) {
  switch (m) {
    case VibesMode::Browse: return "browse";
    case VibesMode::Live: return "live";
    case VibesMode::Parameter: return "param";
    case VibesMode::Info: return "info";
  }
  return "browse";
}

void reportStatus(uint32_t nowMs) {
  if (telemetry.pending()) return;
  if (!stateMutex || xSemaphoreTake(stateMutex, pdMS_TO_TICKS(10)) != pdTRUE) {
    telemetry.append("STATUS err=mutex_timeout tasks_ok=%d ms=%lu\n",
                     tasksReady ? 1 : 0, static_cast<unsigned long>(nowMs));
    return;
  }
  VibesSnapshot snap;
  app.takeSnapshot(nowMs, snap);
  const uint32_t fpsVal = app.fps();
  const uint32_t framesVal = app.frames();
  const uint32_t xfers = app.transfers();
  const uint32_t skip = app.skipped();
  const uint32_t renUs = app.lastRenderUs();
  const uint32_t maxRenUs = app.maxRenderUs();
  const uint32_t txUs = app.lastPackSendUs();
  const uint32_t maxTxUs = app.maxPackSendUs();
  const ControllerDiagnostics dSnap = sharedDiag;
  const uint32_t hashSnap = sharedFrameHash;
  xSemaphoreGive(stateMutex);

  const auto* appPart = esp_ota_get_running_partition();
  const unsigned long slotAddr = appPart ? static_cast<unsigned long>(appPart->address) : 0UL;
  const auto& sm = catalog::sceneMeta(snap.sceneIndex);
  const auto& km = catalog::kernelMeta(snap.algoIndex);

  telemetry.append(
      "APP id=%s version=%s created=%s revision=%s target=%s bat=%s slot=0x%lx tasks_ok=%d ms=%lu\n",
      appId, version, created, vibes_app::revision, target, batteryText,
      slotAddr, tasksReady ? 1 : 0, static_cast<unsigned long>(nowMs));
  telemetry.append(
      "DISPLAY ready=%d width=%d height=%d mode=%s overlay=%d menu=%d fps=%lu frames=%lu xfers=%lu skip=%lu render_us=%lu max_render_us=%lu pack_send_us=%lu max_pack_send_us=%lu hash=%08lx\n",
      lcdReady ? 1 : 0, kWidth, kHeight, modeName(snap.mode),
      snap.overlayVisible ? 1 : 0, snap.menuOpen ? 1 : 0,
      static_cast<unsigned long>(fpsVal), static_cast<unsigned long>(framesVal),
      static_cast<unsigned long>(xfers), static_cast<unsigned long>(skip),
      static_cast<unsigned long>(renUs), static_cast<unsigned long>(maxRenUs),
      static_cast<unsigned long>(txUs), static_cast<unsigned long>(maxTxUs),
      static_cast<unsigned long>(hashSnap));
  telemetry.append(
      "VIBES scene=%s algo=%s info_pg=%u/%u playing=%d p0=%d p1=%d p2=%d psram_ok=%d free_psram=%lu\n",
      sm.id, km.id, unsigned(snap.infoPage + 1), unsigned(snap.infoPageCount),
      snap.isPlaying ? 1 : 0, snap.params[0], snap.params[1], snap.params[2],
      engineAllocOk ? 1 : 0, static_cast<unsigned long>(ESP.getFreePsram()));
  telemetry.append(
      "CONTROLS stick_on=%d pad_on=%d stick_err=%lu pad_err=%lu key_gpio=%d boot=reserved audio=off mic=off\n",
      dSnap.stickOnline ? 1 : 0, dSnap.padOnline ? 1 : 0,
      static_cast<unsigned long>(dSnap.stickErrors),
      static_cast<unsigned long>(dSnap.padErrors), kKeyButtonPin);
}

void handleSerial(uint32_t nowMs) {
  static char line[32];
  static uint8_t len = 0;
  constexpr unsigned kMaxSerialBytesPerLoop = 32;
  for (unsigned count = 0; count < kMaxSerialBytesPerLoop && Serial.available(); ++count) {
    const int c = Serial.read();
    if (c == '\r' || c == '\n') {
      line[len] = '\0';
      if (std::strcmp(line, "?") == 0 || std::strcmp(line, "status") == 0) {
        reportStatus(nowMs);
      } else if (stateMutex && xSemaphoreTake(stateMutex, pdMS_TO_TICKS(5)) == pdTRUE) {
        if (std::strcmp(line, "H") == 0 || std::strcmp(line, "overlay") == 0) {
          app.toggleOverlay();
        } else if (std::strcmp(line, "live") == 0) {
          app.enterLiveMode();
        } else if (std::strcmp(line, "browse") == 0) {
          app.enterBrowseMode();
        } else if (std::strcmp(line, "info") == 0) {
          app.openInfo();
        } else if (std::strcmp(line, "next") == 0) {
          app.onKeyNext();
        } else if (std::strcmp(line, "back") == 0) {
          app.returnBack();
        } else if (std::strcmp(line, "menu") == 0) {
          if (app.menuOpen()) app.closeMenu();
          else app.openMenuPage(MenuPage::Root);
        }
        xSemaphoreGive(stateMutex);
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
  const TickType_t periodTicks = std::max<TickType_t>(1, pdMS_TO_TICKS(dither_gallery::kInputPeriodMs));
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
      const dither_gallery::ContentActivityState act =
          (displaySnap.menuOpen || displaySnap.mode == VibesMode::Browse ||
           displaySnap.mode == VibesMode::Info)
              ? dither_gallery::ContentActivityState::Idle
              : (VibesEngine::sceneUsesLenticularMode1(displaySnap.sceneIndex, displaySnap.params)
                     ? dither_gallery::ContentActivityState::Static
                     : (displaySnap.isPlaying ? dither_gallery::ContentActivityState::Active
                                              : dither_gallery::ContentActivityState::Paused));
      contentFps.refreshDisplay(startMs, act);
      const dither_gallery::ui_detail::PersistentFpsGauge gauge{
          contentFps.displayFps, contentFps.displayState, true};

      if (lcdReady && u8g2) {
        const uint32_t r0Us = micros();
        if (displayEngine.valid()) {
          const bool willStep =
              (!displaySnap.menuOpen && displaySnap.mode != VibesMode::Browse &&
               displaySnap.mode != VibesMode::Info && displaySnap.isPlaying &&
               dtMs > 0);
          VibesApp::syncEngine(
              displaySnap, displayEngine, &lastSceneEpoch, &lastReinitEpoch, willStep);
          if (willStep) {
            displayEngine.step(dtMs);
          }
        }
        renderVibesFrame(displaySnap, displayEngine, frame, nullptr, &contentHash, &gauge);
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

    uint32_t waitMs = dither_gallery::kDisplayPeriodMs;
    if (xSemaphoreTake(stateMutex, portMAX_DELAY) == pdTRUE) {
      const uint32_t nowMs = millis();
      const int32_t rem = int32_t(app.nextDisplayDeadlineMs() - nowMs);
      waitMs = (rem > 2) ? uint32_t(std::min<int32_t>(rem, int32_t(dither_gallery::kDisplayPeriodMs))) : 2u;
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

  const uint32_t seed = esp_random() ^ 0x561B3501u;
  const uint32_t startMs = millis();
  app.reset(startMs, seed ? seed : 0x561B3501u);
  lastStepMs = startMs;

  contentFps.reset(startMs);
  engineAllocOk = displayEngine.init(
      kWidth, kHeight, seed ? seed : 0x561B3501u, psramAlloc, psramFree, vibesDisplayYield, nullptr,
      nullptr, smallAlloc, psramFree);
  if (!engineAllocOk) {
    telemetry.append("ERROR vibes_psram_alloc_failed free_psram=%lu\n",
                     static_cast<unsigned long>(ESP.getFreePsram()));
  }

  stateMutex = xSemaphoreCreateMutex();
  bool inputTaskOk = false;
  bool displayTaskOk = false;
  if (stateMutex) {
    inputTaskOk = xTaskCreatePinnedToCore(
                      inputTask, "vibes_in", 4096, nullptr, 3, nullptr, 0) == pdPASS;
    displayTaskOk = xTaskCreatePinnedToCore(
                        displayTask, "vibes_disp", 8192, nullptr, 1, nullptr, 1) == pdPASS;
  }
  tasksReady = (stateMutex != nullptr) && inputTaskOk && displayTaskOk;
  if (!tasksReady) {
    telemetry.append("ERROR vibes_init mutex=%d in_task=%d disp_task=%d\n",
                     stateMutex ? 1 : 0, inputTaskOk ? 1 : 0, displayTaskOk ? 1 : 0);
  }
}

void loop() {
  telemetry.pump(Serial);
  handleSerial(millis());
  delay(5);
}
