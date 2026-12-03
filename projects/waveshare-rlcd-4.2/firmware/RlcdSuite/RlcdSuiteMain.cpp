// SPDX-License-Identifier: MIT
#include <Arduino.h>
#include <Wire.h>
#include <esp_ota_ops.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>

#include "SuiteMetadata.h"
#include "SuiteRouter.h"
#include "SuiteAudioGate.h"

#if __has_include("ST7305_U8g2.h")
#include "ST7305_U8g2.h"
#else
#include "../RoadChase/ST7305_U8g2.h"
#endif

#if __has_include("Telemetry.h")
#include "Telemetry.h"
#else
#include "../../../animatronic-eyes/shared/Telemetry.h"
#endif

#if __has_include("rc/audio/RcldEs8311Audio.h")
#include "rc/audio/RcldEs8311Audio.h"
#include "rc/panel/PanelPacking.h"
#else
#include "../RoadChase/audio/RcldEs8311Audio.h"
#include "../RoadChase/panel/PanelPacking.h"
#endif

namespace {
using namespace rlcd_suite;
using namespace road_chase;

class SuiteWireI2cBus final : public I2cBus {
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

ST7305_U8g2 lcd(kLcdSckPin, kLcdMosiPin, kLcdDcPin, kLcdCsPin, kLcdRstPin);
U8G2* u8g2 = nullptr;
SuiteWireI2cBus i2cBus;
RoadChaseControllers controllers;
SuiteRouter router;
RcldEs8311Port audioPort;
AudioSessionManager audioSession;
RoadChaseSynth synth;
AudioStats audioStats{};
int16_t audioPcm[kAudioBlockFrames * 2]{};
TaskHandle_t audioTaskHandle = nullptr;
SemaphoreHandle_t stateMutex = nullptr;

// Display-task-owned framebuffers (rendered and packed outside stateMutex).
SuiteSnapshot displaySnap{};
DisplayFrame frame{};
SuiteRenderScratch renderScratch{}; // displayTask-only, never copied under stateMutex
uint32_t displayFrameHash = 0;
bool havePresented = false;
feather_water::Telemetry telemetry;

// Protected by stateMutex for read-only serial telemetry.
ControllerDiagnostics sharedDiag{};
uint32_t sharedFrameHash = 0;
bool lcdReady = false;
bool tasksReady = false;

const char* routeName(SuiteRoute r) {
  switch (r) {
    case ROUTE_MENU: return "MENU";
    case ROUTE_ROADCHASE: return "ROADCHASE";
    case ROUTE_EYES1: return "EYES1";
    default: return "UNKNOWN";
  }
}

void reportStatus(uint32_t nowMs) {
  if (telemetry.pending()) return;
  if (!stateMutex || xSemaphoreTake(stateMutex, pdMS_TO_TICKS(10)) != pdTRUE) {
    telemetry.append("STATUS err=mutex_timeout tasks_ok=%d ms=%lu\n",
                     tasksReady ? 1 : 0, static_cast<unsigned long>(nowMs));
    return;
  }
  const SuiteRoute rt = router.route();
  const AppSlot sel = router.selectedSlot();
  const AppSlot last = router.lastApp();
  const bool hasRet = router.hasReturnApp();
  const bool ov = router.overlayVisible();
  const uint32_t fpsVal = router.fps();
  const uint32_t xfers = router.transfers();
  const uint32_t skip = router.skipped();
  const auto& rc = router.roadChase().game();
  const auto rcState = rc.state;
  const auto rcScore = rc.score;
  const auto rcDist = rc.distanceMeters();
  const auto rcLaps = rc.routeLaps;
  const auto eyesPers = router.eyes().personalityName();
  const auto audCfg = rc.audio;
  const auto audStat = router.roadChase().scheduler().audioStats();
  const auto dSnap = sharedDiag;
  const uint32_t hashSnap = sharedFrameHash;
  xSemaphoreGive(stateMutex);

  const auto* app = esp_ota_get_running_partition();
  const unsigned long slotAddr = app ? static_cast<unsigned long>(app->address) : 0UL;
  telemetry.append(
      "SUITE id=%s version=%s created=%s revision=%s route=%s sel=%s last=%s return=%d bat=%s slot=0x%lx tasks_ok=%d ms=%lu\n",
      suiteAppId, suiteVersion, suiteCreated, rlcd_suite::revision,
      routeName(rt), appShortLabel(sel), appShortLabel(last), hasRet ? 1 : 0,
      rlcd_suite::batteryText, slotAddr, tasksReady ? 1 : 0, static_cast<unsigned long>(nowMs));
  telemetry.append(
      "DISPLAY ready=%d width=%d height=%d overlay=%d fps=%lu xfers=%lu skip=%lu hash=%08lx\n",
      lcdReady ? 1 : 0, kWidth, kHeight, ov ? 1 : 0,
      static_cast<unsigned long>(fpsVal),
      static_cast<unsigned long>(xfers),
      static_cast<unsigned long>(skip),
      static_cast<unsigned long>(hashSnap));
  telemetry.append(
      "APPS rc_state=%s rc_score=%lu rc_dist=%lu rc_laps=%lu eyes_persona=%s\n",
      stateName(rcState), static_cast<unsigned long>(rcScore),
      static_cast<unsigned long>(rcDist), static_cast<unsigned long>(rcLaps), eyesPers);
  telemetry.append(
      "CONTROLS stick_on=%d pad_on=%d stick_err=%lu pad_err=%lu chord=SELECT+START_800MS boot=reserved\n",
      dSnap.stickOnline ? 1 : 0, dSnap.padOnline ? 1 : 0,
      static_cast<unsigned long>(dSnap.stickErrors),
      static_cast<unsigned long>(dSnap.padErrors));
  telemetry.append(
      "AUDIO ready=%d pa=%d active_app=%s vol=%u mute=%d music=%d blocks=%lu short=%lu\n",
      audStat.ready ? 1 : 0, audStat.paEnabled ? 1 : 0,
      (rt == ROUTE_ROADCHASE) ? "ON" : "QUIET",
      unsigned(audCfg.volume), audCfg.isEffectivelyMuted() ? 1 : 0,
      audCfg.musicEnabled ? 1 : 0,
      static_cast<unsigned long>(audStat.blocks),
      static_cast<unsigned long>(audStat.shortWrites));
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
          router.toggleOverlay();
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
    const ControllerDiagnostics diag = controllers.diagnostics();
    if (xSemaphoreTake(stateMutex, portMAX_DELAY) == pdTRUE) {
      sharedDiag = diag;
      if (polled) {
        router.onInputPoll(nowMs, stick, pad);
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
      due = router.shouldRunDisplay(startMs);
      if (due) {
        router.takeSnapshot(startMs, displaySnap);
      }
      xSemaphoreGive(stateMutex);
    }

    if (due) {
      uint32_t doneMs = startMs;
      uint32_t renderDurationMs = 0;
      bool transferred = false;
      if (lcdReady && u8g2) {
        const uint32_t t0Ms = millis();
        renderSuiteFrame(displaySnap, frame, renderScratch);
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
        doneMs = millis();
        renderDurationMs = uint32_t(doneMs - t0Ms);
      }
      if (xSemaphoreTake(stateMutex, portMAX_DELAY) == pdTRUE) {
        if (transferred) {
          sharedFrameHash = displayFrameHash;
        }
        router.completeDisplayFrame(doneMs, renderDurationMs, transferred, displaySnap);
        xSemaphoreGive(stateMutex);
      }
    }

    uint32_t waitMs = kDisplayPeriodMs;
    if (xSemaphoreTake(stateMutex, portMAX_DELAY) == pdTRUE) {
      const uint32_t nowMs = millis();
      const int32_t rem = int32_t(router.nextDisplayDeadlineMs() - nowMs);
      waitMs = (rem > 1) ? uint32_t(std::min<int32_t>(rem, int32_t(kDisplayPeriodMs))) : 1u;
      xSemaphoreGive(stateMutex);
    }
    lastWake = xTaskGetTickCount();
    const TickType_t waitTicks = std::max<TickType_t>(1, pdMS_TO_TICKS(waitMs));
    vTaskDelayUntil(&lastWake, waitTicks);
  }
}

void audioTask(void*) {
  ulTaskNotifyTake(pdTRUE, portMAX_DELAY);

  uint32_t lastSeq = 0;
  SuiteAudioGate audioGate;
  for (;;) {
    AudioSyncSnapshot sync{};
    uint32_t generation = 0;
    if (xSemaphoreTake(stateMutex, portMAX_DELAY) == pdTRUE) {
      router.fillAudioSync(lastSeq, sync);
      generation = router.audioGeneration();
      xSemaphoreGive(stateMutex);
    }

    audioGate.prepare(synth, generation, sync);
    const bool keepRunning = audioSession.runOneBlock(
        audioPort, synth, sync, audioPcm, size_t(kAudioBlockFrames), audioStats);

    if (xSemaphoreTake(stateMutex, keepRunning ? pdMS_TO_TICKS(5) : portMAX_DELAY) == pdTRUE) {
      router.setAudioStats(audioStats);
      xSemaphoreGive(stateMutex);
    }

    if (!keepRunning) {
      audioTaskHandle = nullptr;
      vTaskDelete(nullptr);
      return;
    }
  }
}

}  // namespace

void setup() {
  Serial.setTxBufferSize(2048);
  Serial.setTxTimeoutMs(0);
  Serial.begin(115200);

  pinMode(kSpeakerPaPin, OUTPUT);
  digitalWrite(kSpeakerPaPin, LOW);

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
  synth.reset(0x9E3779B9u);
  const bool audioPrimed = audioSession.initAndPrime(i2cBus, audioPort, audioStats);

  const uint32_t seed = esp_random() ^ 0x1234567u;
  router.reset(millis(), seed ? seed : 0x1234567u);
  router.setAudioStats(audioStats);

  stateMutex = xSemaphoreCreateMutex();
  bool inputTaskOk = false;
  bool displayTaskOk = false;
  bool audioTaskOk = true;
  if (stateMutex) {
    inputTaskOk = xTaskCreatePinnedToCore(
                      inputTask, "suite_in", 4096, nullptr, 3, nullptr, 0) == pdPASS;
    displayTaskOk = xTaskCreatePinnedToCore(
                        displayTask, "suite_disp", 8192, nullptr, 2, nullptr, 1) == pdPASS;
    if (audioPrimed) {
      audioTaskOk = xTaskCreatePinnedToCore(
                        audioTask, "suite_aud", 4096, nullptr, 2, &audioTaskHandle, 0) == pdPASS;
      if (audioTaskOk && audioTaskHandle) {
        audioSession.activateOutput(audioPort, audioStats);
        if (xSemaphoreTake(stateMutex, portMAX_DELAY) == pdTRUE) {
          router.setAudioStats(audioStats);
          xSemaphoreGive(stateMutex);
        }
        xTaskNotifyGive(audioTaskHandle);
      } else {
        audioSession.shutdownOutput(audioPort, audioStats);
        if (xSemaphoreTake(stateMutex, portMAX_DELAY) == pdTRUE) {
          router.setAudioStats(audioStats);
          xSemaphoreGive(stateMutex);
        }
      }
    }
  } else if (audioPrimed) {
    audioSession.shutdownOutput(audioPort, audioStats);
    router.setAudioStats(audioStats);
  }
  tasksReady = (stateMutex != nullptr) && inputTaskOk && displayTaskOk;
  if (!tasksReady || (audioPrimed && !audioTaskOk)) {
    telemetry.append("ERROR rlcd_suite_init mutex=%d in_task=%d disp_task=%d aud_prime=%d aud_task=%d\n",
                     stateMutex ? 1 : 0, inputTaskOk ? 1 : 0, displayTaskOk ? 1 : 0,
                     audioPrimed ? 1 : 0, audioTaskOk ? 1 : 0);
  }
}

void loop() {
  telemetry.pump(Serial);
  handleSerial(millis());
  delay(5);
}
