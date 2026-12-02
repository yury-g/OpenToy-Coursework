// SPDX-License-Identifier: MIT
#include <Arduino.h>
#include <esp32-hal-rgb-led.h>
#include <SPI.h>
#include <Wire.h>
#include <Adafruit_ST7789.h>
#include <cstdlib>
#include "AppMenu.h"
#include "BoardAxes.h"
#include "ButtonInput.h"
#include "Metadata.h"
#include "Qmi8658Adapter.h"
#include "Scene.h"
#include "SerialControl.h"
#include "Telemetry.h"

namespace {
using namespace ws147b;

Adafruit_ST7789 lcd(&SPI, kLcdCsPin, kLcdDcPin, kLcdRstPin);
Qmi8658Adapter imu;
ButtonDebouncer bootButton;
ButtonDebouncer::DiagInjector diagInjector;
Scene scene(AppId::Eyes1, 1);
SerialCommandParser serialParser;
feather_water::Telemetry telemetry;
DiagnosticsSnapshot diag;

uint16_t* frameBuf = nullptr;
bool ready = false;
TelemetryPage pendingReport = TelemetryPage::None;
bool forceFrame = true;

struct WireI2cBus {
  bool readReg(uint8_t addr, uint8_t reg, uint8_t* out, size_t n) {
    Wire.beginTransmission(addr);
    Wire.write(reg);
    if (Wire.endTransmission(true) != 0) return false;
    if (Wire.requestFrom(addr, n) != n) {
      while (Wire.available()) Wire.read();
      return false;
    }
    for (size_t i = 0; i < n; ++i) out[i] = Wire.read();
    return true;
  }

  bool writeReg(uint8_t addr, uint8_t reg, uint8_t val) {
    Wire.beginTransmission(addr);
    Wire.write(reg);
    Wire.write(val);
    return Wire.endTransmission(true) == 0;
  }

  void delayMs(uint32_t ms) { delay(ms); }
} wireBus;

void syncDiagSnapshot() {
  diag.heapFree = ESP.getFreeHeap();
  diag.psramFree = ESP.getFreePsram();
  diag.buttonShort = bootButton.shortCount;
  diag.buttonLong = bootButton.longCount;
  diag.buttonDiagInj = bootButton.diagInjectedCount;
  diag.buttonHeld = bootButton.isHeld();
  diag.buttonBootIgnored = bootButton.isBootIgnored();
}

void applyOrientationIfChanged() {
  if (scene.menu.orientationChanged) {
    scene.menu.orientationChanged = false;
    lcd.setRotation(uint8_t(scene.menu.orientation));
    imu.setDisplayOrientation(scene.menu.orientation);
    forceFrame = true;
  }
  if (scene.menu.imuAxisCycleRequested) {
    scene.menu.imuAxisCycleRequested = false;
    imu.cycleAxisRotation();
    forceFrame = true;
  }
}

void handleSerialInput(uint32_t nowMs) {
  for (int i = 0; i < 32 && Serial.available(); ++i) {
    const int ch = Serial.read();
    if (ch < 0) break;
    switch (serialParser.feed(uint8_t(ch))) {
      case SerialCommand::Status:
        pendingReport = TelemetryPage::Status;
        break;
      case SerialCommand::ImuReport:
        pendingReport = TelemetryPage::Imu;
        break;
      case SerialCommand::AppsReport:
        pendingReport = TelemetryPage::Apps;
        break;
      case SerialCommand::HwReport:
        pendingReport = TelemetryPage::Hardware;
        break;
      case SerialCommand::TogglePerformance:
        scene.menu.togglePerformance();
        pendingReport = TelemetryPage::Status;
        forceFrame = true;
        break;
      case SerialCommand::MenuOpen:
        scene.menu.openMenu();
        pendingReport = TelemetryPage::Status;
        forceFrame = true;
        break;
      case SerialCommand::MenuNext:
        if (!scene.menu.playing()) {
          scene.menu.nextItem();
          forceFrame = true;
        }
        break;
      case SerialCommand::MenuPrev:
        if (!scene.menu.playing()) {
          scene.menu.prevItem();
          forceFrame = true;
        }
        break;
      case SerialCommand::MenuSelect:
        if (!scene.menu.playing()) {
          scene.menu.selectFocused();
          applyOrientationIfChanged();
          pendingReport = TelemetryPage::Status;
          forceFrame = true;
        }
        break;
      case SerialCommand::MenuBack:
        if (!scene.menu.playing()) {
          scene.menu.back();
          forceFrame = true;
        }
        break;
      case SerialCommand::AppEyes1:
        scene.menu.selectApp(AppId::Eyes1);
        pendingReport = TelemetryPage::Status;
        forceFrame = true;
        break;
      case SerialCommand::PersonaCurious:
        scene.menu.setPersona(1);
        scene.menu.selectApp(AppId::Eyes1);
        pendingReport = TelemetryPage::Status;
        forceFrame = true;
        break;
      case SerialCommand::PersonaDreamy:
        scene.menu.setPersona(2);
        scene.menu.selectApp(AppId::Eyes1);
        pendingReport = TelemetryPage::Status;
        forceFrame = true;
        break;
      case SerialCommand::PersonaCheeky:
        scene.menu.setPersona(3);
        scene.menu.selectApp(AppId::Eyes1);
        pendingReport = TelemetryPage::Status;
        forceFrame = true;
        break;
      case SerialCommand::PersonaClassic:
        scene.menu.setPersona(0);
        scene.menu.selectApp(AppId::Eyes1);
        pendingReport = TelemetryPage::Status;
        forceFrame = true;
        break;
      case SerialCommand::AppEyes2:
        scene.menu.selectApp(AppId::Eyes2);
        pendingReport = TelemetryPage::Status;
        forceFrame = true;
        break;
      case SerialCommand::AppWater:
        scene.menu.selectApp(AppId::Water);
        pendingReport = TelemetryPage::Status;
        forceFrame = true;
        break;
      case SerialCommand::AppOrange:
        scene.menu.selectApp(AppId::Orange);
        pendingReport = TelemetryPage::Status;
        forceFrame = true;
        break;
      case SerialCommand::AppNesso:
        scene.menu.selectApp(AppId::Nesso);
        pendingReport = TelemetryPage::Status;
        forceFrame = true;
        break;
      case SerialCommand::AppHello:
        scene.menu.selectApp(AppId::Hello);
        pendingReport = TelemetryPage::Status;
        forceFrame = true;
        break;
      case SerialCommand::ImuAxisCycle:
        imu.cycleAxisRotation();
        pendingReport = TelemetryPage::Imu;
        forceFrame = true;
        break;
      case SerialCommand::ImuAxis0:
        imu.setAxisRotation(ImuAxisRotation::Deg0);
        pendingReport = TelemetryPage::Imu;
        forceFrame = true;
        break;
      case SerialCommand::ImuAxis90:
        imu.setAxisRotation(ImuAxisRotation::Deg90);
        pendingReport = TelemetryPage::Imu;
        forceFrame = true;
        break;
      case SerialCommand::ImuAxis180:
        imu.setAxisRotation(ImuAxisRotation::Deg180);
        pendingReport = TelemetryPage::Imu;
        forceFrame = true;
        break;
      case SerialCommand::ImuAxis270:
        imu.setAxisRotation(ImuAxisRotation::Deg270);
        pendingReport = TelemetryPage::Imu;
        forceFrame = true;
        break;
      case SerialCommand::OrientationToggle:
        scene.menu.toggleOrientation();
        applyOrientationIfChanged();
        pendingReport = TelemetryPage::Status;
        break;
      case SerialCommand::OrientationRot1:
        if (scene.menu.orientation != DisplayOrientation::Rot1) {
          scene.menu.toggleOrientation();
          applyOrientationIfChanged();
        }
        pendingReport = TelemetryPage::Status;
        break;
      case SerialCommand::OrientationRot3:
        if (scene.menu.orientation != DisplayOrientation::Rot3) {
          scene.menu.toggleOrientation();
          applyOrientationIfChanged();
        }
        pendingReport = TelemetryPage::Status;
        break;
      case SerialCommand::DiagBtnTap:
        diagInjector.startTap(nowMs);
        ++bootButton.diagInjectedCount;
        break;
      case SerialCommand::DiagBtnHold:
        diagInjector.startHold(nowMs);
        ++bootButton.diagInjectedCount;
        break;
      case SerialCommand::None:
        break;
    }
  }
}

void emitTelemetryPage(TelemetryPage page, uint32_t nowMs) {
  syncDiagSnapshot();
  switch (page) {
    case TelemetryPage::Imu:
      formatImuReport(telemetry, imu, nowMs);
      break;
    case TelemetryPage::Apps:
      formatAppsReport(telemetry, scene);
      break;
    case TelemetryPage::Hardware:
      formatHwReport(telemetry, scene, imu, diag, nowMs);
      break;
    case TelemetryPage::Status:
    case TelemetryPage::None:
      formatStatusReport(telemetry, scene, imu, diag, nowMs);
      break;
  }
}

}  // namespace

void setup() {
  // Keep onboard WS2812B RGB LED off.
  pinMode(kRgbLedPin, OUTPUT);
  digitalWrite(kRgbLedPin, LOW);
  rgbLedWrite(kRgbLedPin, 0, 0, 0);  // Clear a color latched by previous firmware.

  // BOOT (GPIO 0) active-LOW input with internal pull-up; owner exception for this board only.
  pinMode(kBootButtonPin, INPUT_PULLUP);
  bootButton.sample(digitalRead(kBootButtonPin) == LOW, millis());

  // Non-blocking native USB Hardware CDC serial.
  Serial.setTxTimeoutMs(0);
  Serial.begin(115200);

  Wire.begin(kI2cSdaPin, kI2cSclPin, kI2cClockHz);
  Wire.setTimeOut(kI2cTimeoutMs);
  imu.probe(wireBus, millis());

  // Initialize ST7789 172x320 panel with exact col=34 / row=0 offsets in rotation 1 (320x172).
  pinMode(kLcdBlPin, OUTPUT);
  digitalWrite(kLcdBlPin, LOW);
  SPI.begin(kLcdSclkPin, kLcdMisoPin, kLcdMosiPin, kLcdCsPin);
  lcd.init(kNativeWidth, kNativeHeight);
  lcd.setRotation(uint8_t(scene.menu.orientation));
  lcd.invertDisplay(true);
  lcd.setSPISpeed(kSpiClockHz);
  lcd.fillScreen(0);
  diag.lcdConfigured = true;
  diag.spiClockHz = kSpiClockHz;

  frameBuf = static_cast<uint16_t*>(std::malloc(kFrameBytes));
  ready = (frameBuf != nullptr);

  if (ready) {
    syncDiagSnapshot();
    const uint32_t now = millis();
    scene.stepAndRender(frameBuf, imu, diag, now);
    lcd.drawRGBBitmap(0, 0, frameBuf, kWidth, kHeight);
    ++diag.frames;
  }
  digitalWrite(kLcdBlPin, HIGH);  // Active HIGH backlight enabled after first clean frame.

  emitTelemetryPage(TelemetryPage::Status, millis());
  telemetry.pump(Serial);
}

void loop() {
  static uint32_t lastInputMs = 0;
  static uint32_t lastImuMs = 0;
  static uint32_t lastFrameMs = 0;
  static uint32_t lastReportMs = 0;

  const uint32_t now = millis();
  handleSerialInput(now);

  if (uint32_t(now - lastInputMs) >= 5u) {
    lastInputMs = now;
    const bool rawPressed = (digitalRead(kBootButtonPin) == LOW) ||
                            (diagInjector.active() && diagInjector.sampleSyntheticPressed(now));
    const ButtonEvent ev = bootButton.sample(rawPressed, now);
    if (ev != ButtonEvent::None) {
      scene.menu.handleButtonEvent(ev);
      applyOrientationIfChanged();
      forceFrame = true;
    }
  }

  if (uint32_t(now - lastImuMs) >= 20u) {
    lastImuMs = now;
    imu.poll(wireBus, now);
  }

  if (ready && (forceFrame || uint32_t(now - lastFrameMs) >= 33u)) {
    forceFrame = false;
    lastFrameMs = now;
    syncDiagSnapshot();
    scene.stepAndRender(frameBuf, imu, diag, now);
    lcd.drawRGBBitmap(0, 0, frameBuf, kWidth, kHeight);
    ++diag.frames;
  }

  const uint32_t reportNow = millis();
  if (Serial && !telemetry.pending()) {
    if (pendingReport != TelemetryPage::None) {
      const TelemetryPage p = pendingReport;
      pendingReport = TelemetryPage::None;
      lastReportMs = reportNow;
      emitTelemetryPage(p, reportNow);
    } else if (uint32_t(reportNow - lastReportMs) >= 2000u) {
      lastReportMs = reportNow;
      emitTelemetryPage(TelemetryPage::Status, reportNow);
    }
  }
  telemetry.pump(Serial);
  delay(1);
}
