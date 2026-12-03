// SPDX-License-Identifier: MIT
#include <Arduino.h>
#include <Wire.h>
#include <esp_ota_ops.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>

#include "Metadata.h"
#include "ST7305_U8g2.h"
#include "Telemetry.h"
#include "audio/RcldEs8311Audio.h"
#include "audio/RoadChaseAudio.h"
#include "controls/RoadChaseControllers.h"
#include "core/RoadChaseScheduler.h"
#include "panel/PanelPacking.h"
#include "renderer/RoadChaseRenderer.h"

namespace {
using namespace road_chase;

class WireI2cBus final : public I2cBus {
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
WireI2cBus i2cBus;
RoadChaseControllers controllers;
RoadChaseScheduler scheduler;
RcldEs8311Port audioPort;
AudioSessionManager audioSession;
RoadChaseSynth synth;
AudioStats audioStats{};
int16_t audioPcm[kAudioBlockFrames * 2]{};
TaskHandle_t audioTaskHandle = nullptr;
SemaphoreHandle_t stateMutex = nullptr;

// Display-task-owned buffers (never touched by inputTask or loop).
RoadChaseSnapshot displaySnap;
DisplayFrame frame;
uint32_t displayFrameHash = 0;
bool havePresented = false;
feather_water::Telemetry telemetry;

// Protected by stateMutex for cross-core read-only diagnostic snapshots.
ControllerDiagnostics sharedDiag{};
uint32_t sharedFrameHash = 0;
bool lcdReady = false;
bool tasksReady = false;

void reportStatus(uint32_t nowMs) {
  if (telemetry.pending()) return;
  GState st = ST_TITLE;
  PlayMode md = MODE_CREATIVE;
  uint32_t sc = 0, distM = 0, cBest = 0, cDist = 0, aBest = 0, aDist = 0;
  int lv = 3, hp = 3, ammo = 0, tier = 1, idleS = 0, area = 1;
  uint32_t laps = 0;
  Special sp = SP_NONE;
  bool overlay = true;
  AudioSettings audCfg{};
  AudioStats audStat{};
  TelemetrySnapshot tSnap{};
  ControllerDiagnostics dSnap{};
  uint32_t hashSnap = 0;

  if (!stateMutex || xSemaphoreTake(stateMutex, pdMS_TO_TICKS(10)) != pdTRUE) {
    telemetry.append("STATUS err=mutex_timeout tasks_ok=%d ms=%lu\n",
                     tasksReady ? 1 : 0, static_cast<unsigned long>(nowMs));
    return;
  }
  st = scheduler.game.state;
  md = scheduler.game.mode;
  sc = scheduler.game.score;
  distM = scheduler.game.distanceMeters();
  cBest = scheduler.game.creativeBestScore;
  cDist = scheduler.game.creativeBestDistM;
  aBest = scheduler.game.autoBestScore;
  aDist = scheduler.game.autoBestDistM;
  idleS = int(scheduler.game.idleSec);
  lv = scheduler.game.lives;
  hp = int(scheduler.game.pl.hull);
  sp = scheduler.game.pl.sp;
  ammo = scheduler.game.pl.ammo;
  tier = scheduler.game.difficultyTier();
  area = (scheduler.game.sceneIdx % RoadChaseGame::kSceneCount) + 1;
  laps = scheduler.game.routeLaps;
  overlay = scheduler.game.overlayVisible;
  audCfg = scheduler.game.audio;
  audStat = scheduler.audioStats();
  tSnap = scheduler.telemetry();
  dSnap = sharedDiag;
  hashSnap = sharedFrameHash;
  xSemaphoreGive(stateMutex);

  const auto* app = esp_ota_get_running_partition();
  const unsigned long slotAddr = app ? static_cast<unsigned long>(app->address) : 0UL;
  telemetry.append(
      "APP id=%s name=%s version=%s created=%s revision=%s target=%s bat=%s slot=0x%lx tasks_ok=%d ms=%lu\n",
      appId, appName, version, created, revision, target, batteryText, slotAddr,
      tasksReady ? 1 : 0, static_cast<unsigned long>(nowMs));
  telemetry.append(
      "DISPLAY ready=%d width=%d height=%d overlay=%d fps=%lu rnd_ms=%lu rnd_max_ms=%lu cgap_max_ms=%lu xgap_max_ms=%lu xfers=%lu skip=%lu hash=%08lx\n",
      lcdReady ? 1 : 0, kWidth, kHeight, overlay ? 1 : 0,
      static_cast<unsigned long>(tSnap.fps),
      static_cast<unsigned long>(tSnap.lastRenderMs),
      static_cast<unsigned long>(tSnap.maxRenderMs),
      static_cast<unsigned long>(tSnap.displayMaxGapMs),
      static_cast<unsigned long>(tSnap.transferMaxGapMs),
      static_cast<unsigned long>(tSnap.transfers),
      static_cast<unsigned long>(tSnap.skipped),
      static_cast<unsigned long>(hashSnap));
  telemetry.append(
      "GAME state=%s mode=%s score=%lu dist_m=%lu cbest=%lu cdist_m=%lu abest=%lu adist_m=%lu idle_s=%d area=%d/6 laps=%lu lives=%d hull=%d special=%s ammo=%d tier=%d igap_max_ms=%lu lat_old=%lu lat_new=%lu lat_max=%lu\n",
      stateName(st), playModeName(md), static_cast<unsigned long>(sc), static_cast<unsigned long>(distM),
      static_cast<unsigned long>(cBest), static_cast<unsigned long>(cDist),
      static_cast<unsigned long>(aBest), static_cast<unsigned long>(aDist),
      idleS, area, static_cast<unsigned long>(laps), lv, hp, specialName(sp), ammo, tier,
      static_cast<unsigned long>(tSnap.inputMaxGapMs),
      static_cast<unsigned long>(tSnap.lastOldestLatencyMs),
      static_cast<unsigned long>(tSnap.lastLatestLatencyMs),
      static_cast<unsigned long>(tSnap.maxInputLatencyMs));
  telemetry.append(
      "CONTROLS stick_online=%d stick_fw=%u.%u stick_x=%u stick_y=%u stick_clk=%d stick_err=%lu pad_online=%d pad_prod=%u pad_x=%u pad_y=%u pad_err=%lu\n",
      dSnap.stickOnline ? 1 : 0, unsigned(dSnap.stickFwMajor),
      unsigned(dSnap.stickFwMinor), unsigned(dSnap.stickRawX), unsigned(dSnap.stickRawY),
      dSnap.stickButtonDown ? 1 : 0, static_cast<unsigned long>(dSnap.stickErrors),
      dSnap.padOnline ? 1 : 0, unsigned(dSnap.padProduct),
      unsigned(dSnap.padRawX), unsigned(dSnap.padRawY),
      static_cast<unsigned long>(dSnap.padErrors));
  telemetry.append(
      "AUDIO ready=%d pa=%d sr=%d vol=%u mute=%d music=%d blocks=%lu short=%lu gap_max_us=%lu ev=%lu stg=%s f_stg=%s att=%u reg=0x%02x f_reg=0x%02x r_fail=%u\n",
      audStat.ready ? 1 : 0, audStat.paEnabled ? 1 : 0, kAudioSampleRate,
      unsigned(audCfg.volume), audCfg.isEffectivelyMuted() ? 1 : 0, audCfg.musicEnabled ? 1 : 0,
      static_cast<unsigned long>(audStat.blocks),
      static_cast<unsigned long>(audStat.shortWrites),
      static_cast<unsigned long>(audStat.maxGapUs),
      static_cast<unsigned long>(audStat.eventsPlayed),
      audioStageName(audStat.initStage),
      audioStageName(audStat.firstFailStage),
      unsigned(audStat.initAttempts),
      unsigned(audStat.failReg),
      unsigned(audStat.firstFailReg),
      unsigned(audStat.dacRegFails));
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
          scheduler.game.toggleOverlay();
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
    // I2C polling runs exclusively on inputTask outside stateMutex.
    const bool polled = controllers.poll(nowMs, i2cBus, stick, pad);
    const ControllerDiagnostics diag = controllers.diagnostics();
    if (xSemaphoreTake(stateMutex, portMAX_DELAY) == pdTRUE) {
      sharedDiag = diag;
      if (polled) {
        scheduler.onInputPoll(nowMs, stick, pad);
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
      due = scheduler.shouldRunDisplay(startMs);
      if (due) {
        // Copy ~1.5 KB POD snapshot under mutex; render and SPI transfer run unlocked.
        scheduler.takeSnapshot(startMs, displaySnap);
      }
      xSemaphoreGive(stateMutex);
    }

    if (due) {
      uint32_t doneMs = startMs;
      uint32_t renderDurationMs = 0;
      bool transferred = false;
      if (lcdReady && u8g2) {
        const uint32_t t0Ms = millis();
        renderDisplayFrame(displaySnap, frame);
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
        scheduler.completeDisplayFrame(doneMs, renderDurationMs, transferred, displaySnap);
        xSemaphoreGive(stateMutex);
      }
    }

    uint32_t waitMs = kDisplayPeriodMs;
    if (xSemaphoreTake(stateMutex, portMAX_DELAY) == pdTRUE) {
      const uint32_t nowMs = millis();
      const int32_t rem = int32_t(scheduler.nextDisplayDeadlineMs() - nowMs);
      waitMs = (rem > 1) ? uint32_t(std::min<int32_t>(rem, int32_t(kDisplayPeriodMs))) : 1u;
      xSemaphoreGive(stateMutex);
    }
  lastWake = xTaskGetTickCount();
  const TickType_t waitTicks = std::max<TickType_t>(1, pdMS_TO_TICKS(waitMs));
  vTaskDelayUntil(&lastWake, waitTicks);
  }
}

void audioTask(void*) {
  // Wait until setup() finishes enabling PA and publishing initial ready state.
  ulTaskNotifyTake(pdTRUE, portMAX_DELAY);

  uint32_t lastSeq = 0;
  for (;;) {
    AudioSyncSnapshot sync{};
    if (xSemaphoreTake(stateMutex, portMAX_DELAY) == pdTRUE) {
      scheduler.fillAudioSync(lastSeq, sync);
      xSemaphoreGive(stateMutex);
    }

    const bool keepRunning = audioSession.runOneBlock(
        audioPort, synth, sync, audioPcm, size_t(kAudioBlockFrames), audioStats);

    if (xSemaphoreTake(stateMutex, keepRunning ? pdMS_TO_TICKS(5) : portMAX_DELAY) == pdTRUE) {
      scheduler.setAudioStats(audioStats);
      xSemaphoreGive(stateMutex);
    }

    if (!keepRunning) {
      // The loop-owned telemetry buffer reports the published failure in status.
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

  // Keep speaker amplifier LOW until ES8311 DAC + output-only I2S succeed.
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
  const bool audioPrimed =
      audioSession.initAndPrimeWithRetry(i2cBus, audioPort, audioStats, 3, 20u);

  const uint32_t seed = esp_random() ^ 0x1234567u;
  scheduler.reset(millis(), seed ? seed : 0x1234567u);
  scheduler.setAudioStats(audioStats);

  stateMutex = xSemaphoreCreateMutex();
  bool inputTaskOk = false;
  bool displayTaskOk = false;
  bool audioTaskOk = true;
  if (stateMutex) {
    inputTaskOk = xTaskCreatePinnedToCore(
                      inputTask, "road_in", 4096, nullptr, 3, nullptr, 0) == pdPASS;
    displayTaskOk = xTaskCreatePinnedToCore(
                        displayTask, "road_disp", 8192, nullptr, 2, nullptr, 1) == pdPASS;
    if (audioPrimed) {
      audioTaskOk = xTaskCreatePinnedToCore(
                        audioTask, "road_aud", 4096, nullptr, 2, &audioTaskHandle, 0) == pdPASS;
      if (audioTaskOk && audioTaskHandle) {
        audioSession.activateOutput(audioPort, audioStats);
        if (xSemaphoreTake(stateMutex, portMAX_DELAY) == pdTRUE) {
          scheduler.setAudioStats(audioStats);
          xSemaphoreGive(stateMutex);
        }
        xTaskNotifyGive(audioTaskHandle);
      } else {
        audioSession.noteTaskCreateFailure(audioPort, audioStats);
        if (xSemaphoreTake(stateMutex, portMAX_DELAY) == pdTRUE) {
          scheduler.setAudioStats(audioStats);
          xSemaphoreGive(stateMutex);
        }
      }
    }
  } else if (audioPrimed) {
    audioSession.noteTaskCreateFailure(audioPort, audioStats);
    scheduler.setAudioStats(audioStats);
  }
  tasksReady = (stateMutex != nullptr) && inputTaskOk && displayTaskOk;
  if (!tasksReady || (audioPrimed && !audioTaskOk)) {
    telemetry.append("ERROR roadchase_init mutex=%d in_task=%d disp_task=%d aud_prime=%d aud_task=%d\n",
                     stateMutex ? 1 : 0, inputTaskOk ? 1 : 0, displayTaskOk ? 1 : 0,
                     audioPrimed ? 1 : 0, audioTaskOk ? 1 : 0);
  }
}

void loop() {
  telemetry.pump(Serial);
  handleSerial(millis());
  delay(5);
}
