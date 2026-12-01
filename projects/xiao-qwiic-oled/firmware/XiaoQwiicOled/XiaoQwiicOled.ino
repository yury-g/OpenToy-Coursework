// SPDX-License-Identifier: MIT
#include <Arduino.h>
#include <Wire.h>
#include "I2cMuxOled.h"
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
XiaoQwiicApp app(XIAO_QWIIC_DEFAULT_MODE == 0 ? AppMode::Hello : AppMode::Curious);
SerialCommandParser serialParser;
feather_water::Telemetry telemetry;
uint8_t mono[kMaxDisplays][kMonoBytes] = {};

bool reportRequested = false;
bool forceFrame = true;
uint32_t lastFrameMs = 0;
uint32_t lastPadPollMs = 0;
uint32_t lastReportMs = 0;

void handleSerialInput() {
  for (int i = 0; i < 32 && Serial.available(); ++i) {
    const int ch = Serial.read();
    if (ch < 0) break;
    switch (serialParser.feed(uint8_t(ch))) {
      case SerialCommand::Status:
        reportRequested = true;
        break;
      case SerialCommand::TogglePerformance:
        app.togglePerformance();
        reportRequested = true;
        forceFrame = true;
        break;
      case SerialCommand::ModeHello:
        app.setMode(AppMode::Hello);
        reportRequested = true;
        forceFrame = true;
        break;
      case SerialCommand::ModeCurious:
        app.setMode(AppMode::Curious);
        reportRequested = true;
        forceFrame = true;
        break;
      case SerialCommand::Rescan:
        controller.requestRescan();
        gamepad.requestRescan();
        reportRequested = true;
        forceFrame = true;
        break;
      case SerialCommand::SwapEyes:
        controller.toggleSwap();
        reportRequested = true;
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
      const bool ok = controller.pushFrame(bus, i, mono[i]);
      if (!ok && !controller.isDisplayReady(i)) {
        reportRequested = true;
      }
    }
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

  const uint32_t now = millis();
  controller.ensureReady(bus, now);
  gamepad.poll(bus, now);
  app.renderDisplays(mono, controller, gamepad, now);
  pushReadyDisplays();
  lastFrameMs = now;
  lastPadPollMs = now;
  lastReportMs = now;

  formatStatusReport(telemetry, app, controller, gamepad, millis());
  telemetry.pump(Serial);
}

void loop() {
  const uint32_t now = millis();
  handleSerialInput();

  const uint8_t wasReadyMask = controller.readyMask();
  controller.ensureReady(bus, now);
  const uint8_t readyMask = controller.readyMask();
  if (readyMask != wasReadyMask) {
    reportRequested = true;
    forceFrame = true;
  }

  const bool wasPadConnected = gamepad.stats.connected;
  bool needFrame = forceFrame || uint32_t(now - lastFrameMs) >= kFrameIntervalMs;
  if (!gamepad.stats.connected) {
    gamepad.poll(bus, now);
  } else if (needFrame || uint32_t(now - lastPadPollMs) >= kGamepadPollIntervalMs) {
    lastPadPollMs = now;
    gamepad.poll(bus, now);
  }
  if (gamepad.stats.connected != wasPadConnected) {
    reportRequested = true;
    forceFrame = true;
    needFrame = true;
  }

  if (needFrame) {
    forceFrame = false;
    lastFrameMs = now;
    app.renderDisplays(mono, controller, gamepad, now);
    if (readyMask != 0) {
      pushReadyDisplays();
    }
  }

  if (Serial && !telemetry.pending() &&
      (reportRequested || uint32_t(now - lastReportMs) >= kStatusIntervalMs)) {
    reportRequested = false;
    lastReportMs = now;
    formatStatusReport(telemetry, app, controller, gamepad, millis());
  }
  telemetry.pump(Serial);
  delay(1);
}
