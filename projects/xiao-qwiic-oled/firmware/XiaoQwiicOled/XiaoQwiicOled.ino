// SPDX-License-Identifier: MIT
#include <Arduino.h>
#include <Wire.h>
#include "I2cMuxOled.h"
#include "Metadata.h"
#include "Scene.h"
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

  void delayMs(uint32_t ms) override { delay(ms); }
};

constexpr uint32_t kFrameIntervalMs = 95;
constexpr uint32_t kStatusIntervalMs = 2000;

WireI2cBus bus;
Sh1106MuxController controller;
XiaoQwiicApp app(XIAO_QWIIC_DEFAULT_MODE == 0 ? AppMode::Hello : AppMode::Curious);
SerialCommandParser serialParser;
feather_water::Telemetry telemetry;
uint8_t mono[kMonoBytes] = {};

bool reportRequested = false;
bool forceFrame = true;
uint32_t lastFrameMs = 0;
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
        reportRequested = true;
        forceFrame = true;
        break;
      case SerialCommand::None:
        break;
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
  app.render(mono, controller.discovery, controller.stats, now);
  if (controller.stats.initialized) {
    controller.pushFrame(bus, mono);
  }
  lastFrameMs = now;
  lastReportMs = now;

  formatStatusReport(telemetry, app, controller.discovery, controller.stats);
  telemetry.pump(Serial);
}

void loop() {
  const uint32_t now = millis();
  handleSerialInput();

  const bool wasReady = controller.stats.initialized;
  const bool ready = controller.ensureReady(bus, now);
  if (ready != wasReady) {
    reportRequested = true;
    forceFrame = true;
  }

  if (forceFrame || uint32_t(now - lastFrameMs) >= kFrameIntervalMs) {
    forceFrame = false;
    lastFrameMs = now;
    app.render(mono, controller.discovery, controller.stats, now);
    if (ready) {
      controller.pushFrame(bus, mono);
    }
  }

  if (Serial && !telemetry.pending() &&
      (reportRequested || uint32_t(now - lastReportMs) >= kStatusIntervalMs)) {
    reportRequested = false;
    lastReportMs = now;
    formatStatusReport(telemetry, app, controller.discovery, controller.stats);
  }
  telemetry.pump(Serial);
  delay(1);
}
