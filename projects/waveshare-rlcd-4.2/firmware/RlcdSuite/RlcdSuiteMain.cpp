// SPDX-License-Identifier: MIT
#include <Arduino.h>
#include <Wire.h>
#include <esp_heap_caps.h>
#include <esp_memory_utils.h>
#include <esp_ota_ops.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>

#include "SuiteAudioGate.h"
#include "SuiteBattery.h"
#include "SuiteMetadata.h"
#include "SuiteRouter.h"
#include "SuiteSerialCmd.h"

#if __has_include("ST7305_U8g2.h")
#include "ST7305_U8g2.h"
#else
#include "../RoadChase/ST7305_U8g2.h"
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

constexpr int kSuiteKeyButtonPin = 18;  // Exposed user KEY (active LOW); BOOT GPIO0 unused.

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
    // Use I2C Repeated START (Sr, no intervening STOP) for zero-delay DA7280 register
    // reads matching SparkFun Haptic_Driver::_readRegister() & DA7280 Rev 3.2 Fig 35;
    // retain STOP for Seesaw timed reads (delayUsVal > 0) and other bus devices.
    const bool sendStop = (delayUsVal > 0) || (addr != SuiteDa7280Haptic::kAddr);
    if (Wire.endTransmission(sendStop) != 0) {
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

void* suitePsramAlloc(size_t bytes) {
  if (bytes == 0) return nullptr;
  void* p = heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  return p ? p : heap_caps_malloc(bytes, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
}

void* suiteSmallAlloc(size_t bytes) {
  if (bytes == 0) return nullptr;
  void* internalPtr = heap_caps_malloc(bytes, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  return internalPtr ? internalPtr : heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
}

struct DisplayYieldTracker {
  uint32_t lastYieldUs = 0;
  uint32_t gapStartUs = 0;
  uint32_t yields = 0;
  uint32_t maxGapUs = 0;
  uint32_t yieldSleepUs = 0;
};

DisplayYieldTracker displayYieldTracker{};

uint32_t suiteClockUs(void*) {
  return micros();
}

void suiteYieldBeginFrame() {
  const uint32_t now = micros();
  displayYieldTracker.lastYieldUs = now;
  displayYieldTracker.gapStartUs = now;
  displayYieldTracker.yields = 0u;
  displayYieldTracker.maxGapUs = 0u;
  displayYieldTracker.yieldSleepUs = 0u;
}

void suiteDisplayYield(void*) {
  const uint32_t nowUs = micros();
  if (uint32_t(nowUs - displayYieldTracker.lastYieldUs) >= 4000u) {
    const uint32_t gap = uint32_t(nowUs - displayYieldTracker.gapStartUs);
    if (gap > displayYieldTracker.maxGapUs) {
      displayYieldTracker.maxGapUs = gap;
    }
    ++displayYieldTracker.yields;
    const uint32_t sleepStartUs = micros();
    vTaskDelay(1);
    const uint32_t wakeUs = micros();
    displayYieldTracker.yieldSleepUs += uint32_t(wakeUs - sleepStartUs);
    displayYieldTracker.lastYieldUs = wakeUs;
    displayYieldTracker.gapStartUs = wakeUs;
  }
}

void suiteYieldEndFrame() {
  const uint32_t gap = uint32_t(micros() - displayYieldTracker.gapStartUs);
  if (gap > displayYieldTracker.maxGapUs) {
    displayYieldTracker.maxGapUs = gap;
  }
}

void suitePsramFree(void* ptr) {
  if (ptr) {
    heap_caps_free(ptr);
  }
}

ST7305_U8g2 lcd(kLcdSckPin, kLcdMosiPin, kLcdDcPin, kLcdCsPin, kLcdRstPin);
U8G2* u8g2 = nullptr;
SuiteWireI2cBus i2cBus;
RoadChaseControllers controllers;
AccessoryManager accessories;
SuiteBatteryAdc batteryAdc;
SuiteRouter router;
RcldEs8311Port audioPort;
AudioSessionManager audioSession;
RoadChaseSynth synth;
AudioStats audioStats{};
int16_t audioPcm[kAudioBlockFrames * 2]{};
TaskHandle_t inputTaskHandle = nullptr;
TaskHandle_t displayTaskHandle = nullptr;
TaskHandle_t audioTaskHandle = nullptr;
SemaphoreHandle_t stateMutex = nullptr;
SuiteSerialFramer serialFramer;

// Display-task-owned framebuffers & PSRAM dither engine (never touched by inputTask or loop).
SuiteSnapshot displaySnap{};
DisplayFrame frame{};
SuiteRenderScratch renderScratch{};  // displayTask-only, never copied under stateMutex
uint32_t displayFrameHash = 0;
bool havePresented = false;
BoundedTelemetry<SuiteRouter::kTelemetryCapacity> telemetry;

// Protected by stateMutex for read-only serial telemetry.
ControllerDiagnostics sharedDiag{};
uint32_t sharedFrameHash = 0;
uint32_t sharedPresentedContentHash = 0;
uint32_t sharedGeneratedContentHash = 0;
bool lcdReady = false;
bool dgPsramOk = false;
bool vibesPsramOk = false;
bool tasksReady = false;
bool intTblErr = false;
bool intTblLine = false;
bool intTblLut = false;
bool intTblZoom = false;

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
  const uint32_t framesVal = router.frames();
  const uint32_t xfers = router.transfers();
  const uint32_t skip = router.skipped();
  const uint32_t renUs = router.lastRenderUs();
  const uint32_t maxRenUs = router.maxRenderUs();
  const uint32_t txUs = router.lastPackSendUs();
  const uint32_t maxTxUs = router.maxPackSendUs();
  const SuiteRoute doneRt = router.completedRoute();
  const auto doneEff = router.completedDitherEffect();
  const auto doneAlg = router.completedDitherAlgorithm();
  const uint32_t doneEffEp = router.completedDitherEffectEpoch();
  const uint32_t doneStateEp = router.completedDitherStateEpoch();
  const auto& rc = router.roadChase().game();
  const auto rcState = rc.state;
  const auto rcScore = rc.score;
  const auto rcDist = rc.distanceMeters();
  const auto rcLaps = rc.routeLaps;
  const auto eyesPers = router.eyes().personalityName();
  const auto& dgApp = router.dither().app();
  const auto dgEff = dgApp.effect();
  const auto dgAlg = dgApp.algorithm();
  const bool dgPlay = dgApp.isPlaying();
  const bool dgAuto = dgApp.autoplay();
  dither_gallery::GallerySnapshot dgSnap{};
  uint32_t dgVms = 0;
  router.dither().takeSnapshot(nowMs, ov, dgSnap, dgVms);
  vibes_app::VibesSnapshot vbSnap{};
  uint32_t vbVms = 0;
  router.vibes().takeSnapshot(nowMs, ov, vbSnap, vbVms);
  const auto audCfg = rc.audio;
  const auto audStat = router.roadChase().scheduler().audioStats();
  const auto dSnap = sharedDiag;
  const uint32_t hashSnap = sharedFrameHash;
  const uint32_t cPresHashSnap = sharedPresentedContentHash;
  const uint32_t cGenHashSnap = sharedGeneratedContentHash;
  const auto cFps = router.contentFpsTracker();
  const uint8_t dMode = router.diagMode();
  const bool dResend = router.diagResend();
  const BatteryReading batSnap = router.batteryReading();
  char perfLineBuf[SuiteRouter::kReplyCapacity] = {};
  router.formatPerfLine(perfLineBuf, sizeof(perfLineBuf));
  char sensorsLineBuf[SuiteRouter::kReplyCapacity] = {};
  router.formatSensorsLine(sensorsLineBuf, sizeof(sensorsLineBuf));
  xSemaphoreGive(stateMutex);

  const unsigned long freeInt =
      static_cast<unsigned long>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
  const unsigned long minInt =
      static_cast<unsigned long>(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
  const unsigned long minPsram =
      static_cast<unsigned long>(heap_caps_get_minimum_free_size(MALLOC_CAP_SPIRAM));
  const unsigned long stkDisp =
      displayTaskHandle ? static_cast<unsigned long>(uxTaskGetStackHighWaterMark(displayTaskHandle)) : 0UL;
  const unsigned long stkIn =
      inputTaskHandle ? static_cast<unsigned long>(uxTaskGetStackHighWaterMark(inputTaskHandle)) : 0UL;
  const unsigned long stkAud =
      audioTaskHandle ? static_cast<unsigned long>(uxTaskGetStackHighWaterMark(audioTaskHandle)) : 0UL;

  char batTextBuf[12] = "--";
  formatBatteryVoltage(batSnap, nowMs, batTextBuf, sizeof(batTextBuf));
  const unsigned long batAgeMs =
      batSnap.hasSample ? static_cast<unsigned long>(uint32_t(nowMs - batSnap.sampleMs)) : 0UL;

  const float stickVx = dSnap.stickOnline ? -RoadChaseControllers::decodeAxis(dSnap.stickRawY) : 0.0f;
  const float stickVy = dSnap.stickOnline ? RoadChaseControllers::decodeAxis(dSnap.stickRawX) : 0.0f;
  const float padVx = dSnap.padOnline ? -RoadChaseControllers::decodeAxis(dSnap.padRawX) : 0.0f;
  const float padVy = dSnap.padOnline ? RoadChaseControllers::decodeAxis(dSnap.padRawY) : 0.0f;

  const auto* app = esp_ota_get_running_partition();
  const unsigned long slotAddr = app ? static_cast<unsigned long>(app->address) : 0UL;
  telemetry.append(
      "SUITE id=%s version=%s created=%s revision=%s route=%s sel=%s last=%s return=%d bat=%s slot=0x%lx tasks_ok=%d ms=%lu\n",
      suiteAppId, suiteVersion, suiteCreated, rlcd_suite::revision,
      SuiteRouter::routeLabel(rt), appShortLabel(sel), appShortLabel(last), hasRet ? 1 : 0,
      batTextBuf, slotAddr, tasksReady ? 1 : 0, static_cast<unsigned long>(nowMs));
  telemetry.append(
      "DISPLAY ready=%d width=%d height=%d overlay=%d fps=%lu frames=%lu xfers=%lu skip=%lu render_us=%lu max_ren_us=%lu pack_send_us=%lu max_tx_us=%lu done_rt=%s done_eff=%s done_alg=%s done_ep=%lu,%lu hash=%08lx c_fps=%u c_st=%s c_cnt=%lu c_pres_hash=%08lx c_gen_hash=%08lx diag=%s:%d\n",
      lcdReady ? 1 : 0, kWidth, kHeight, ov ? 1 : 0,
      static_cast<unsigned long>(fpsVal),
      static_cast<unsigned long>(framesVal),
      static_cast<unsigned long>(xfers),
      static_cast<unsigned long>(skip),
      static_cast<unsigned long>(renUs),
      static_cast<unsigned long>(maxRenUs),
      static_cast<unsigned long>(txUs),
      static_cast<unsigned long>(maxTxUs),
      SuiteRouter::routeLabel(doneRt),
      dither_gallery::effectDescriptor(doneEff).idStr,
      dither_gallery::algorithmDescriptor(doneAlg).idStr,
      static_cast<unsigned long>(doneEffEp),
      static_cast<unsigned long>(doneStateEp),
      static_cast<unsigned long>(hashSnap),
      unsigned(cFps.displayFps),
      dither_gallery::contentStateLabel(cFps.displayState),
      static_cast<unsigned long>(cFps.changedContentCount),
      static_cast<unsigned long>(cPresHashSnap),
      static_cast<unsigned long>(cGenHashSnap),
      diagModeName(dMode),
      dResend ? 1 : 0);
  telemetry.append(
      "APPS rc_state=%s rc_score=%lu rc_dist=%lu rc_laps=%lu eyes_persona=%s dg_eff=%s dg_alg=%s dg_ep=%lu,%lu dg_play=%d dg_auto=%d dg_zoom=%.2f dg_adv=%d dg_p0=%d dg_p1=%d dg_p2=%d dg_psram_ok=%d v_scene=%s v_alg=%s v_mode=%s v_ok=%d free_psram=%lu\n",
      stateName(rcState), static_cast<unsigned long>(rcScore),
      static_cast<unsigned long>(rcDist), static_cast<unsigned long>(rcLaps), eyesPers,
      dither_gallery::effectDescriptor(dgEff).idStr,
      dither_gallery::algorithmDescriptor(dgAlg).idStr,
      static_cast<unsigned long>(dgSnap.effectEpoch),
      static_cast<unsigned long>(dgSnap.stateEpoch),
      dgPlay ? 1 : 0, dgAuto ? 1 : 0,
      double(dgSnap.zoom), dgSnap.advancedParamMode ? 1 : 0,
      dgSnap.params[0], dgSnap.params[1], dgSnap.params[2],
      dgPsramOk ? 1 : 0,
      vibes_app::catalog::sceneMeta(vbSnap.sceneIndex).id,
      dither_gallery::algorithmDescriptor(dither_gallery::AlgorithmId(vbSnap.algoIndex)).idStr,
      vibes_app::VibesApp::modeLabel(vbSnap.mode),
      vibesPsramOk ? 1 : 0,
      static_cast<unsigned long>(ESP.getFreePsram()));
  telemetry.append(
      "CONTROLS stick_on=%d pad_on=%d stick_raw=%u,%u stick_n=%.2f,%.2f pad_raw=%u,%u pad_n=%.2f,%.2f stick_err=%lu pad_err=%lu key=%d boot=res\n",
      dSnap.stickOnline ? 1 : 0, dSnap.padOnline ? 1 : 0,
      unsigned(dSnap.stickRawX), unsigned(dSnap.stickRawY), stickVx, stickVy,
      unsigned(dSnap.padRawX), unsigned(dSnap.padRawY), padVx, padVy,
      static_cast<unsigned long>(dSnap.stickErrors),
      static_cast<unsigned long>(dSnap.padErrors), kSuiteKeyButtonPin);
  telemetry.append("%s", perfLineBuf);
  telemetry.append("%s", sensorsLineBuf);
  telemetry.append(
      "MEM free_int=%lu min_int=%lu min_psram=%lu int_tbl=%d,%d,%d,%d stk_w=%lu,%lu,%lu\n",
      freeInt, minInt, minPsram,
      intTblErr ? 1 : 0, intTblLine ? 1 : 0, intTblLut ? 1 : 0, intTblZoom ? 1 : 0,
      stkDisp, stkIn, stkAud);
  telemetry.append(
      "BATTERY mv=%d pin_mv=%d cal=%d n=%lu err=%lu age_ms=%lu disp=%s soc=unknown charge=unknown presence=unknown src=gpio4_adc1_3to1\n",
      batSnap.batteryMv, batSnap.pinMv, batSnap.calibrated ? 1 : 0,
      static_cast<unsigned long>(batSnap.samples),
      static_cast<unsigned long>(batSnap.errors),
      batAgeMs, batTextBuf);
  telemetry.append(
      "AUDIO ready=%d pa=%d active_app=%s vol=%u mute=%d music=%d mic=off blocks=%lu short=%lu stg=%s f_stg=%s att=%u reg=0x%02x f_reg=0x%02x r_fail=%u z_wr=%u\n",
      audStat.ready ? 1 : 0, audStat.paEnabled ? 1 : 0,
      (rt == ROUTE_ROADCHASE) ? "ON" : "QUIET",
      unsigned(audCfg.volume), audCfg.isEffectivelyMuted() ? 1 : 0,
      audCfg.musicEnabled ? 1 : 0,
      static_cast<unsigned long>(audStat.blocks),
      static_cast<unsigned long>(audStat.shortWrites),
      audioStageName(audStat.initStage),
      audioStageName(audStat.firstFailStage),
      unsigned(audStat.initAttempts),
      unsigned(audStat.failReg),
      unsigned(audStat.firstFailReg),
      unsigned(audStat.dacRegFails),
      unsigned(audStat.initZeroWrites));
}

void handleSerial(uint32_t nowMs) {
  constexpr unsigned kMaxSerialBytesPerLoop = 48;
  for (unsigned count = 0; count < kMaxSerialBytesPerLoop && Serial.available(); ++count) {
    SuiteSerialCommand cmd{};
    if (!serialFramer.pushByte(Serial.read(), cmd)) {
      continue;
    }
    if (cmd.kind == CMD_NONE) continue;
    if (cmd.kind == CMD_ERR_OVERFLOW || cmd.kind == CMD_ERR_MALFORMED) {
      telemetry.append("ERR %s\n", cmd.errCode ? cmd.errCode : "bad_cmd");
      continue;
    }
    if (!stateMutex || xSemaphoreTake(stateMutex, pdMS_TO_TICKS(10)) != pdTRUE) {
      telemetry.append("ERR mutex_timeout\n");
      continue;
    }
    char reply[SuiteRouter::kReplyCapacity] = {};
    bool wantStatus = false;
    router.applySerialCommand(nowMs, cmd, reply, sizeof(reply), wantStatus);
    xSemaphoreGive(stateMutex);

    if (reply[0] != '\0') {
      telemetry.append("%s", reply);
    }
    if (wantStatus) {
      reportStatus(nowMs);
    }
  }
}

void inputTask(void*) {
  TickType_t lastWake = xTaskGetTickCount();
  const TickType_t periodTicks = std::max<TickType_t>(1, pdMS_TO_TICKS(kInputPeriodMs));
  BatteryReading localBattery{};
  uint32_t appliedRecenterSeq = 0u;
  uint32_t appliedStopSeq = 0u;
  for (;;) {
    vTaskDelayUntil(&lastWake, periodTicks);
    const uint32_t nowMs = millis();

    SuiteRouter::AccessoryDispatch preDispatch{};
    if (xSemaphoreTake(stateMutex, portMAX_DELAY) == pdTRUE) {
      preDispatch = router.takeAccessoryDispatch();
      xSemaphoreGive(stateMutex);
    }

    // All Wire activity runs strictly on Core 0 inputTask outside stateMutex.
    SuiteRouter::applyAccessoryPrePoll(
        preDispatch, nowMs, accessories, &i2cBus, appliedRecenterSeq, appliedStopSeq);
    StickSample stick;
    PadEvents pad;
    const bool polled = controllers.poll(nowMs, i2cBus, stick, pad);
    accessories.poll(nowMs, i2cBus);
    if (preDispatch.runTest) {
      SuiteRouter::applyAccessoryPostPoll(preDispatch, nowMs, accessories, &i2cBus);
    }
    const bool batUpdated = batteryAdc.pollIfDue(nowMs, localBattery);
    const bool keyDown = (digitalRead(kSuiteKeyButtonPin) == LOW);
    const ControllerDiagnostics diag = controllers.diagnostics();
    const AccessorySnapshot preAccSnap = accessories.snapshot(nowMs);

    SuiteRouter::AccessoryDispatch postDispatch{};
    if (xSemaphoreTake(stateMutex, portMAX_DELAY) == pdTRUE) {
      sharedDiag = diag;
      router.setAccessorySnapshot(preAccSnap);
      if (batUpdated) {
        router.setBatteryReading(localBattery);
      }
      if (polled) {
        router.onInputPollWithAccessories(nowMs, stick, pad, keyDown, &accessories);
      }
      postDispatch = router.takeAccessoryDispatch();
      xSemaphoreGive(stateMutex);
    }

    // Execute any sparse/transition haptic I2C actions strictly outside stateMutex, then sync state.
    if (postDispatch.stopSeq != appliedStopSeq || postDispatch.runTest || postDispatch.runSparse) {
      SuiteRouter::applyAccessoryPrePoll(
          postDispatch, nowMs, accessories, &i2cBus, appliedRecenterSeq, appliedStopSeq);
      SuiteRouter::applyAccessoryPostPoll(postDispatch, nowMs, accessories, &i2cBus);
      const AccessorySnapshot postAccSnap = accessories.snapshot(nowMs);
      if (xSemaphoreTake(stateMutex, pdMS_TO_TICKS(5)) == pdTRUE) {
        router.setAccessorySnapshot(postAccSnap);
        xSemaphoreGive(stateMutex);
      }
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
      uint32_t renderUs = 0;
      uint32_t packSendUs = 0;
      uint32_t contentHash = 0;
      dither_gallery::RenderPhaseTimingsUs phases{};
      bool transferred = false;
      if (lcdReady && u8g2) {
        const uint32_t t0Ms = millis();
        suiteYieldBeginFrame();
        const uint32_t r0Us = micros();
        renderSuiteFrameWithContentHash(displaySnap, frame, renderScratch, &contentHash);
        const uint32_t hash = frame.fnv1aHash();
        renderUs = uint32_t(micros() - r0Us);
        suiteYieldEndFrame();
        phases = renderScratch.lastFrameTimings;
        const uint32_t knownSubUs = phases.grayUs + phases.zoomUs + phases.ditherUs;
        const uint32_t rasterOnlyUs = (renderUs > knownSubUs) ? (renderUs - knownSubUs) : 0u;
        uint32_t panelPackUs = 0;
        uint32_t spiUs = 0;
        if (!havePresented || hash != displayFrameHash || displaySnap.diagResend) {
          const uint32_t s0Us = micros();
          uint8_t* buf = u8g2->getBufferPtr();
          if (buf) {
            std::memset(buf, 0xFF, size_t(kSt7305BufferBytes));
            packToU8g2R1(frame, buf, size_t(kSt7305BufferBytes));
            const uint32_t p1Us = micros();
            panelPackUs = uint32_t(p1Us - s0Us);
            u8g2->sendBuffer();
            spiUs = uint32_t(micros() - p1Us);
            displayFrameHash = hash;
            havePresented = true;
            transferred = true;
          }
          packSendUs = uint32_t(micros() - s0Us);
        }
        phases.rasterPackUs = rasterOnlyUs + panelPackUs;
        phases.spiSendUs = spiUs;
        phases.yields = displayYieldTracker.yields;
        phases.maxYieldGapUs = displayYieldTracker.maxGapUs;
        phases.yieldSleepUs = displayYieldTracker.yieldSleepUs;
        doneMs = millis();
        renderDurationMs = uint32_t(doneMs - t0Ms);
      }
      if (xSemaphoreTake(stateMutex, portMAX_DELAY) == pdTRUE) {
        if (transferred) {
          sharedFrameHash = displayFrameHash;
          sharedPresentedContentHash = contentHash;
        }
        sharedGeneratedContentHash = contentHash;
        router.completeDisplayFrame(
            doneMs, renderDurationMs, transferred, displaySnap, renderUs, packSendUs, &phases,
            contentHash, true);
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
  pinMode(kSuiteKeyButtonPin, INPUT_PULLUP);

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
  batteryAdc.begin();
  synth.reset(0x9E3779B9u);
  const bool audioPrimed =
      audioSession.initAndPrimeWithRetry(i2cBus, audioPort, audioStats, 3, 20u);

  const uint32_t seed = esp_random() ^ 0x1234567u;
  dgPsramOk = renderScratch.ensureDitherInitialized(
      suitePsramAlloc,
      suitePsramFree,
      (seed ^ 0xD174E201u) ? (seed ^ 0xD174E201u) : 0xD174E201u,
      suiteDisplayYield,
      nullptr,
      suiteClockUs,
      nullptr,
      suiteSmallAlloc,
      suitePsramFree);
  if (!dgPsramOk) {
    telemetry.append("ERROR suite_dither_psram_alloc_failed free_psram=%lu\n",
                     static_cast<unsigned long>(ESP.getFreePsram()));
  } else {
    intTblErr = esp_ptr_internal(renderScratch.ditherEngine.effects().errScratchPtr());
    intTblLine = esp_ptr_internal(renderScratch.ditherEngine.effects().lineScratchPtr());
    intTblLut = esp_ptr_internal(renderScratch.ditherEngine.effects().sinLutPtr());
    intTblZoom = esp_ptr_internal(renderScratch.ditherEngine.zoomScratchPtr());
    vibesPsramOk = renderScratch.ensureVibesInitialized(
        suitePsramAlloc,
        suitePsramFree,
        (seed ^ 0x561B3501u) ? (seed ^ 0x561B3501u) : 0x561B3501u,
        suiteDisplayYield,
        nullptr,
        suiteClockUs,
        nullptr,
        suiteSmallAlloc,
        suitePsramFree);
    if (!vibesPsramOk) {
      telemetry.append("ERROR suite_vibes_psram_alloc_failed free_psram=%lu\n",
                       static_cast<unsigned long>(ESP.getFreePsram()));
    }
  }

  accessories.reset();
  router.reset(millis(), seed ? seed : 0x1234567u);
  router.setAudioStats(audioStats);

  stateMutex = xSemaphoreCreateMutex();
  bool inputTaskOk = false;
  bool displayTaskOk = false;
  bool audioTaskOk = true;
  if (stateMutex) {
    inputTaskOk = xTaskCreatePinnedToCore(
                      inputTask, "suite_in", 4096, nullptr, 3, &inputTaskHandle, 0) == pdPASS;
    // Match Arduino loopTask priority (1) on Core 1 so serial/loop stays responsive during renders.
    displayTaskOk = xTaskCreatePinnedToCore(
                        displayTask, "suite_disp", 8192, nullptr, 1, &displayTaskHandle, 1) == pdPASS;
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
        audioSession.noteTaskCreateFailure(audioPort, audioStats);
        if (xSemaphoreTake(stateMutex, portMAX_DELAY) == pdTRUE) {
          router.setAudioStats(audioStats);
          xSemaphoreGive(stateMutex);
        }
      }
    }
  } else if (audioPrimed) {
    audioSession.noteTaskCreateFailure(audioPort, audioStats);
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
