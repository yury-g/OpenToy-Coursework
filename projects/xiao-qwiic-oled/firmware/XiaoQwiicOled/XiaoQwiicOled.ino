// SPDX-License-Identifier: MIT
#include <Arduino.h>
#include <Wire.h>
#include "I2cMuxOled.h"
#include "Lsm6ds3trcImu.h"
#include "Metadata.h"
#include "Scene.h"
#include "SeesawGamepad.h"
#include "SerialControl.h"
#include "Telemetry.h"

#ifndef XIAO_QWIIC_DEFAULT_MODE
#define XIAO_QWIIC_DEFAULT_MODE 1
#endif
static_assert(XIAO_QWIIC_DEFAULT_MODE == 0 || XIAO_QWIIC_DEFAULT_MODE == 1,
              "XIAO_QWIIC_DEFAULT_MODE must be 0 (hello) or 1 (curious)");

namespace {
using namespace xiao_qwiic;

struct WireI2cBus final : public I2cBus {
  uint32_t currentClockHz = 0;

  bool setClock(uint32_t hz) override {
    if (currentClockHz == hz) return true;
    if (!Wire.setClock(hz)) return false;
    currentClockHz = hz;
    return true;
  }

  bool probe(uint8_t addr) override {
    Wire.beginTransmission(addr);
    return Wire.endTransmission(true) == 0;
  }

  bool write(uint8_t addr, const uint8_t* data, size_t len) override {
    Wire.beginTransmission(addr);
    if (len > 0 && Wire.write(data, len) != len) {
      Wire.endTransmission(true);
      return false;
    }
    return Wire.endTransmission(true) == 0;
  }

  bool read(uint8_t addr, uint8_t* data, size_t len) override {
    if (len == 0) return true;
    if (!data) return false;
    if (Wire.requestFrom(addr, len, true) != len) return false;
    return Wire.readBytes(data, len) == len;
  }

  void delayMs(uint32_t ms) override { delay(ms); }
  void delayUs(uint32_t us) override { delayMicroseconds(us); }
};

constexpr uint32_t kFrameIntervalMs = 50;
constexpr uint32_t kStatusIntervalMs = 2000;

WireI2cBus bus;
Sh1106MuxController controller;
SeesawGamepadController gamepad;
Lsm6ds3trcImuController imu;
XiaoQwiicApp app(XIAO_QWIIC_DEFAULT_MODE == 0 ? AppId::Hello : AppId::Eyes1, 1);
SerialCommandParser serialParser;
feather_water::Telemetry telemetry;
uint8_t mono[kMaxDisplays][kMonoBytes] = {};

TelemetryPage pendingReportPage = TelemetryPage::None;
bool forceFrame = true;
uint32_t lastFrameMs = 0;
uint32_t lastPadPollMs = 0;
uint32_t lastImuPollMs = 0;
uint32_t lastReportMs = 0;

void requestPage(TelemetryPage page) {
  pendingReportPage = page;
}

void handleSerialInput() {
  for (int i = 0; i < 32 && Serial.available(); ++i) {
    const int ch = Serial.read();
    if (ch < 0) break;
    switch (serialParser.feed(uint8_t(ch))) {
      case SerialCommand::Status:
        requestPage(TelemetryPage::Status);
        break;
      case SerialCommand::ImuReport:
        requestPage(TelemetryPage::Imu);
        break;
      case SerialCommand::GamepadReport:
        requestPage(TelemetryPage::Gamepad);
        break;
      case SerialCommand::AppsReport:
        requestPage(TelemetryPage::Apps);
        break;
      case SerialCommand::HwReport:
        requestPage(TelemetryPage::Hardware);
        break;
      case SerialCommand::DisplaysReport:
        requestPage(TelemetryPage::Displays);
        break;
      case SerialCommand::MouthReport:
        requestPage(TelemetryPage::Mouth);
        break;
      case SerialCommand::TogglePerformance:
        app.togglePerformance();
        requestPage(TelemetryPage::Status);
        forceFrame = true;
        break;
      case SerialCommand::ModeHello:
        app.setApp(AppId::Hello);
        requestPage(TelemetryPage::Status);
        forceFrame = true;
        break;
      case SerialCommand::ModeCurious:
      case SerialCommand::PersonaCurious:
        app.menu.setPersona(1);
        app.setApp(AppId::Eyes1);
        requestPage(TelemetryPage::Status);
        forceFrame = true;
        break;
      case SerialCommand::AppEyes1:
        app.setApp(AppId::Eyes1);
        requestPage(TelemetryPage::Status);
        forceFrame = true;
        break;
      case SerialCommand::AppEyes2:
        app.setApp(AppId::Eyes2);
        requestPage(TelemetryPage::Status);
        forceFrame = true;
        break;
      case SerialCommand::AppWater:
        app.setApp(AppId::Water);
        requestPage(TelemetryPage::Status);
        forceFrame = true;
        break;
      case SerialCommand::AppOrange:
        app.setApp(AppId::Orange);
        requestPage(TelemetryPage::Status);
        forceFrame = true;
        break;
      case SerialCommand::AppNesso:
        app.setApp(AppId::Nesso);
        requestPage(TelemetryPage::Status);
        forceFrame = true;
        break;
      case SerialCommand::PersonaDreamy:
        app.menu.setPersona(2);
        app.setApp(AppId::Eyes1);
        requestPage(TelemetryPage::Status);
        forceFrame = true;
        break;
      case SerialCommand::PersonaCheeky:
        app.menu.setPersona(3);
        app.setApp(AppId::Eyes1);
        requestPage(TelemetryPage::Status);
        forceFrame = true;
        break;
      case SerialCommand::Rescan:
        controller.requestRescan();
        gamepad.requestRescan();
        imu.requestRescan();
        requestPage(TelemetryPage::Status);
        forceFrame = true;
        break;
      case SerialCommand::SwapEyes:
        controller.toggleSwap();
        requestPage(TelemetryPage::Status);
        forceFrame = true;
        break;
      case SerialCommand::MenuOpen:
        app.menu.openMenu();
        app.syncMirrorFields();
        requestPage(TelemetryPage::Apps);
        forceFrame = true;
        break;
      case SerialCommand::MenuUp:
        if (!app.menu.playing()) {
          app.menu.prevItem();
          forceFrame = true;
        }
        break;
      case SerialCommand::MenuDown:
        if (!app.menu.playing()) {
          app.menu.nextItem();
          forceFrame = true;
        }
        break;
      case SerialCommand::MenuSelect:
        if (!app.menu.playing()) {
          app.menu.selectFocused();
          app.syncMirrorFields();
          requestPage(TelemetryPage::Status);
          forceFrame = true;
        }
        break;
      case SerialCommand::MenuBack:
        if (!app.menu.playing()) {
          app.menu.back();
          app.syncMirrorFields();
          forceFrame = true;
        }
        break;
      case SerialCommand::ImuAxis0:
        imu.setAxisRotation(ImuAxisRotation::Deg0);
        requestPage(TelemetryPage::Imu);
        forceFrame = true;
        break;
      case SerialCommand::ImuAxis90:
        imu.setAxisRotation(ImuAxisRotation::Deg90);
        requestPage(TelemetryPage::Imu);
        forceFrame = true;
        break;
      case SerialCommand::ImuAxis180:
        imu.setAxisRotation(ImuAxisRotation::Deg180);
        requestPage(TelemetryPage::Imu);
        forceFrame = true;
        break;
      case SerialCommand::ImuAxis270:
        imu.setAxisRotation(ImuAxisRotation::Deg270);
        requestPage(TelemetryPage::Imu);
        forceFrame = true;
        break;
      case SerialCommand::ImuAxisCycle:
        imu.cycleAxisRotation();
        requestPage(TelemetryPage::Imu);
        forceFrame = true;
        break;
      case SerialCommand::None:
        break;
    }
  }
}

void pushReadyDisplays() {
  for (uint8_t i = 0; i < controller.discovery.displayCount && i < kMaxDisplays; ++i) {
    if (controller.isDisplayReady(i)) {
      const bool ok = controller.pushFrame(bus, i, mono[i], controller.bytesForDisplay(i));
      if (!ok && !controller.isDisplayReady(i)) {
        requestPage(TelemetryPage::Status);
      }
    }
  }
}

void emitTelemetryPage(TelemetryPage page, uint32_t nowMs) {
  switch (page) {
    case TelemetryPage::Imu:
      formatImuReport(telemetry, imu, nowMs);
      break;
    case TelemetryPage::Gamepad:
      formatGamepadReport(telemetry, gamepad, nowMs);
      break;
    case TelemetryPage::Apps:
      formatAppsReport(telemetry, app);
      break;
    case TelemetryPage::Hardware:
      formatHwReport(telemetry, controller, gamepad, imu);
      break;
    case TelemetryPage::Displays:
      formatDisplaysReport(telemetry, controller);
      break;
    case TelemetryPage::Mouth:
      formatMouthReport(telemetry, app, controller);
      break;
    case TelemetryPage::Status:
    case TelemetryPage::None:
      formatStatusReport(telemetry, app, controller, gamepad, imu, nowMs);
      break;
  }
}

}  // namespace

void setup() {
  // Native USB CDC diagnostics without blocking when host serial is disconnected.
  Serial.setTxTimeoutMs(0);
  Serial.begin(115200);

  Wire.begin(kSdaPin, kSclPin, kProbeClockHz);
  Wire.setTimeOut(kI2cTimeoutMs);
  bus.currentClockHz = kProbeClockHz;

  controller.ensureReady(bus, millis());
  // Use fresh millis() right at each peripheral sample (not pre-OLED-init ~200 ms timestamp).
  const uint32_t padNow = millis();
  gamepad.poll(bus, padNow);
  lastPadPollMs = padNow;

  const uint32_t imuNow = millis();
  imu.poll(bus, imuNow);
  lastImuPollMs = imuNow;

  const uint32_t frameNow = millis();
  app.renderDisplays(mono, controller, gamepad, &imu, frameNow);
  pushReadyDisplays();
  lastFrameMs = frameNow;
  lastReportMs = millis();

  formatStatusReport(telemetry, app, controller, gamepad, imu, lastReportMs);
  telemetry.pump(Serial);
}

void loop() {
  handleSerialInput();

  const uint8_t wasReadyMask = controller.readyMask();
  controller.ensureReady(bus, millis());
  const uint8_t readyMask = controller.readyMask();
  if (readyMask != wasReadyMask) {
    if (pendingReportPage == TelemetryPage::None) requestPage(TelemetryPage::Status);
    forceFrame = true;
  }

  const uint32_t now = millis();
  bool needFrame = forceFrame || uint32_t(now - lastFrameMs) >= kFrameIntervalMs;

  const bool wasPadConnected = gamepad.stats.connected;
  if (!gamepad.stats.connected) {
    gamepad.poll(bus, millis());
  } else if (needFrame || uint32_t(now - lastPadPollMs) >= kGamepadPollIntervalMs) {
    const uint32_t padNow = millis();
    lastPadPollMs = padNow;
    gamepad.poll(bus, padNow);
  }
  if (gamepad.stats.connected != wasPadConnected) {
    if (pendingReportPage == TelemetryPage::None) requestPage(TelemetryPage::Status);
    forceFrame = true;
    needFrame = true;
  }

  const bool wasImuConnected = imu.stats.connected;
  if (!imu.stats.connected) {
    imu.poll(bus, millis());
  } else if (needFrame || uint32_t(now - lastImuPollMs) >= kImuPollIntervalMs) {
    const uint32_t imuNow = millis();
    lastImuPollMs = imuNow;
    imu.poll(bus, imuNow);
  }
  if (imu.stats.connected != wasImuConnected) {
    if (pendingReportPage == TelemetryPage::None) requestPage(TelemetryPage::Status);
    forceFrame = true;
    needFrame = true;
  }

  if (needFrame) {
    forceFrame = false;
    const uint32_t renderNow = millis();
    lastFrameMs = renderNow;
    app.renderDisplays(mono, controller, gamepad, &imu, renderNow);
    if (readyMask != 0) {
      pushReadyDisplays();
    }
  }

  const uint32_t reportNow = millis();
  if (Serial && !telemetry.pending()) {
    if (pendingReportPage != TelemetryPage::None) {
      const TelemetryPage page = pendingReportPage;
      pendingReportPage = TelemetryPage::None;
      lastReportMs = reportNow;
      emitTelemetryPage(page, reportNow);
    } else if (uint32_t(reportNow - lastReportMs) >= kStatusIntervalMs) {
      lastReportMs = reportNow;
      emitTelemetryPage(TelemetryPage::Status, reportNow);
    }
  }
  telemetry.pump(Serial);
  delay(1);
}
