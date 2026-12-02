// SPDX-License-Identifier: MIT
#pragma once
#include "ButtonInput.h"
#include "Metadata.h"
#include "Qmi8658Adapter.h"
#include "Scene.h"
#include "Telemetry.h"
#include <cstdint>
#include <cstring>

namespace ws147b {

enum class SerialCommand : uint8_t {
  None = 0,
  Status = 1,
  ImuReport = 2,
  AppsReport = 3,
  HwReport = 4,
  TogglePerformance = 5,
  MenuOpen = 6,
  MenuNext = 7,
  MenuPrev = 8,
  MenuSelect = 9,
  MenuBack = 10,
  AppEyes1 = 11,
  AppEyes2 = 12,
  AppWater = 13,
  AppOrange = 14,
  AppNesso = 15,
  AppHello = 16,
  PersonaCurious = 17,
  PersonaDreamy = 18,
  PersonaCheeky = 19,
  PersonaClassic = 20,
  ImuAxisCycle = 21,
  ImuAxis0 = 22,
  ImuAxis90 = 23,
  ImuAxis180 = 24,
  ImuAxis270 = 25,
  OrientationToggle = 26,
  OrientationRot1 = 27,
  OrientationRot3 = 28,
  DiagBtnTap = 29,
  DiagBtnHold = 30,
};

enum class TelemetryPage : uint8_t {
  None = 0,
  Status = 1,
  Imu = 2,
  Apps = 3,
  Hardware = 4,
};

class SerialCommandParser {
 public:
  SerialCommand feed(uint8_t raw) {
    if (raw == '?') {
      reset();
      return SerialCommand::Status;
    }
    if ((raw == 'p' || raw == 'P') && len_ == 0 && !overflow_) {
      return SerialCommand::TogglePerformance;
    }
    if (raw == '\r' || raw == '\n' || raw == ';') {
      SerialCommand out = SerialCommand::None;
      if (!overflow_ && len_ > 0) {
        buf_[len_] = '\0';
        if (std::strcmp(buf_, "status") == 0) out = SerialCommand::Status;
        else if (std::strcmp(buf_, "imu") == 0) out = SerialCommand::ImuReport;
        else if (std::strcmp(buf_, "apps") == 0) out = SerialCommand::AppsReport;
        else if (std::strcmp(buf_, "hw") == 0 || std::strcmp(buf_, "diag") == 0) out = SerialCommand::HwReport;
        else if (std::strcmp(buf_, "perf") == 0) out = SerialCommand::TogglePerformance;
        else if (std::strcmp(buf_, "menu") == 0) out = SerialCommand::MenuOpen;
        else if (std::strcmp(buf_, "next") == 0 || std::strcmp(buf_, "down") == 0) out = SerialCommand::MenuNext;
        else if (std::strcmp(buf_, "up") == 0 || std::strcmp(buf_, "prev") == 0) out = SerialCommand::MenuPrev;
        else if (std::strcmp(buf_, "ok") == 0 || std::strcmp(buf_, "select") == 0) out = SerialCommand::MenuSelect;
        else if (std::strcmp(buf_, "back") == 0) out = SerialCommand::MenuBack;
        else if (std::strcmp(buf_, "eyes") == 0 || std::strcmp(buf_, "eyes1") == 0) out = SerialCommand::AppEyes1;
        else if (std::strcmp(buf_, "curious") == 0) out = SerialCommand::PersonaCurious;
        else if (std::strcmp(buf_, "dreamy") == 0) out = SerialCommand::PersonaDreamy;
        else if (std::strcmp(buf_, "cheeky") == 0) out = SerialCommand::PersonaCheeky;
        else if (std::strcmp(buf_, "classic") == 0) out = SerialCommand::PersonaClassic;
        else if (std::strcmp(buf_, "eyes2") == 0 || std::strcmp(buf_, "doodle") == 0) out = SerialCommand::AppEyes2;
        else if (std::strcmp(buf_, "water") == 0) out = SerialCommand::AppWater;
        else if (std::strcmp(buf_, "orange") == 0) out = SerialCommand::AppOrange;
        else if (std::strcmp(buf_, "nesso") == 0) out = SerialCommand::AppNesso;
        else if (std::strcmp(buf_, "hello") == 0) out = SerialCommand::AppHello;
        else if (std::strcmp(buf_, "imurot") == 0) out = SerialCommand::ImuAxisCycle;
        else if (std::strcmp(buf_, "imu0") == 0) out = SerialCommand::ImuAxis0;
        else if (std::strcmp(buf_, "imu90") == 0) out = SerialCommand::ImuAxis90;
        else if (std::strcmp(buf_, "imu180") == 0) out = SerialCommand::ImuAxis180;
        else if (std::strcmp(buf_, "imu270") == 0) out = SerialCommand::ImuAxis270;
        else if (std::strcmp(buf_, "orientation") == 0 || std::strcmp(buf_, "orient") == 0) {
          out = SerialCommand::OrientationToggle;
        } else if (std::strcmp(buf_, "rot1") == 0) {
          out = SerialCommand::OrientationRot1;
        } else if (std::strcmp(buf_, "rot3") == 0) {
          out = SerialCommand::OrientationRot3;
        } else if (std::strcmp(buf_, "diagtap") == 0) {
          out = SerialCommand::DiagBtnTap;
        } else if (std::strcmp(buf_, "diaghold") == 0) {
          out = SerialCommand::DiagBtnHold;
        }
      }
      reset();
      return out;
    }
    if (raw == ' ' || raw == '\t') return SerialCommand::None;
    if (overflow_) return SerialCommand::None;
    if (len_ + 1 >= sizeof(buf_)) {
      overflow_ = true;
      return SerialCommand::None;
    }
    if (raw >= 'A' && raw <= 'Z') raw = uint8_t(raw + 32);
    buf_[len_++] = char(raw);
    return SerialCommand::None;
  }

 private:
  void reset() {
    len_ = 0;
    overflow_ = false;
  }

  char buf_[16] = {};
  size_t len_ = 0;
  bool overflow_ = false;
};

inline void formatStatusReport(feather_water::Telemetry& tel,
                               const Scene& scene,
                               const Qmi8658Adapter& imu,
                               const DiagnosticsSnapshot& diag,
                               uint32_t nowMs) {
  tel.append("WS147B app=%s slug=%s version=%s created=%s overlay=%s bat=%s menu=%u:%u\n",
             appShortName(scene.menu.activeApp), appSlug(scene.menu.activeApp), version, created,
             scene.menu.headerVisible ? "on" : "perf", batteryText,
             unsigned(scene.menu.page), scene.menu.focus);
  tel.append("BUILD id=%s persona=%u rot=%s imu_axis=%d frames=%lu heap=%lu\n",
             buildId, scene.activePersona_, orientationLabel(scene.menu.orientation),
             imuAxisRotationDegrees(imu.axisRotation), (unsigned long)diag.frames,
             (unsigned long)diag.heapFree);
  tel.append("LCD %s w=%d h=%d off=%d,%d spi_hz=%lu\n",
             diag.lcdConfigured ? "configured" : "uninit", kWidth, kHeight,
             kColOffset, kRowOffset, (unsigned long)diag.spiClockHz);
  tel.append("BTN pin=GPIO%d(BOOT_EXCEP) short=%lu long=%lu held=%d boot_ign=%d diag_inj=%lu\n",
             kBootButtonPin, (unsigned long)diag.buttonShort, (unsigned long)diag.buttonLong,
             diag.buttonHeld ? 1 : 0, diag.buttonBootIgnored ? 1 : 0,
             (unsigned long)diag.buttonDiagInj);
  tel.append("IMU status=%s addr=0x%02x who=0x%02x valid=%d a=%.2f,%.2f,%.2f smp=%lu err=%lu stale=%lu age=%ld\n",
             imu.statusName(nowMs),
             imu.state.present ? imu.state.address : (imu.wrongChipSeen ? imu.seenAddr : 0u),
             imu.state.present ? imu.state.whoAmI : (imu.wrongChipSeen ? imu.seenWhoAmI : 0u),
             imu.isMotionValid(nowMs) ? 1 : 0, imu.state.ax, imu.state.ay, imu.state.az,
             (unsigned long)imu.state.samples, (unsigned long)imu.state.errors,
             (unsigned long)imu.staleTimeouts, (long)imu.state.ageMs(nowMs));
  tel.append("CMDS ?:status,imu,apps,hw,menu,next,ok,back,eyes/eyes2/water/orange/nesso/hello,p,imurot,orientation\n");
}

inline void formatImuReport(feather_water::Telemetry& tel,
                            const Qmi8658Adapter& imu,
                            uint32_t nowMs) {
  const uint8_t addr = imu.state.present ? imu.state.address : (imu.wrongChipSeen ? imu.seenAddr : 0u);
  const uint8_t who = imu.state.present ? imu.state.whoAmI : (imu.wrongChipSeen ? imu.seenWhoAmI : 0u);
  tel.append("IMU_DETAIL status=%s addr=0x%02x who=0x%02x expected=0x%02x rev=0x%02x axis_deg=%d rot=%s valid=%d age_ms=%ld\n",
             imu.statusName(nowMs), addr, who, touch169::qmi8658::kExpectedWhoAmI,
             imu.state.revision, imuAxisRotationDegrees(imu.axisRotation),
             orientationLabel(imu.displayOrientation), imu.isMotionValid(nowMs) ? 1 : 0,
             (long)imu.state.ageMs(nowMs));
  float ax = 0, ay = 0, az = 0, gx = 0, gy = 0, gz = 0, spin = 0;
  imu.mappedMotion(ax, ay, az, gx, gy, gz, spin);
  tel.append("IMU_SCALED raw_g=%.3f,%.3f,%.3f map_g=%.3f,%.3f,%.3f dps=%.1f,%.1f,%.1f spin=%.1f\n",
             imu.state.ax, imu.state.ay, imu.state.az, ax, ay, az, gx, gy, gz, spin);
  if (imu.hasObservedRanges) {
    tel.append("IMU_RANGES ax=%.2f..%.2f ay=%.2f..%.2f az=%.2f..%.2f spin_max=%.1f\n",
               imu.axMin, imu.axMax, imu.ayMin, imu.ayMax, imu.azMin, imu.azMax, imu.spinMax);
  } else {
    tel.append("IMU_RANGES none\n");
  }
  tel.append("IMU_CFG sda=%u scl=%u hz=%lu smp=%lu err=%lu stale=%lu stale_ms=%lu\n",
             kI2cSdaPin, kI2cSclPin, (unsigned long)kI2cClockHz,
             (unsigned long)imu.state.samples, (unsigned long)imu.state.errors,
             (unsigned long)imu.staleTimeouts, (unsigned long)touch169::qmi8658::kStaleMs);
}

inline void formatAppsReport(feather_water::Telemetry& tel, const Scene& scene) {
  tel.append("APPS active=%s canonical=%s persona=%u(%s) menu_page=%u focus=%u overlay=%s\n",
             appShortName(scene.menu.activeApp), appCanonicalId(scene.menu.activeApp),
             scene.activePersona_, feather_face::personality(scene.activePersona_).name,
             unsigned(scene.menu.page), scene.menu.focus, scene.menu.headerVisible ? "on" : "perf");
  tel.append("RUNNABLE eyes1(curious/dreamy/cheeky/classic),eyes2,water,orange,nesso,hello\n");
  for (size_t i = 0; i < kUnavailableAppCount; ++i) {
    const auto& u = unavailableApp(i);
    tel.append("UNAVAILABLE id=%s reason=%s detail=\"%s %s\"\n",
               u.id, u.reasonShort, u.reasonLine1, u.reasonLine2);
  }
}

inline void formatHwReport(feather_water::Telemetry& tel,
                           const Scene& scene,
                           const Qmi8658Adapter& imu,
                           const DiagnosticsSnapshot& diag,
                           uint32_t nowMs) {
  tel.append("HW version=%s build=%s board=%s frames=%lu heap=%lu psram=%lu\n",
             version, buildId, board, (unsigned long)diag.frames,
             (unsigned long)diag.heapFree, (unsigned long)diag.psramFree);
  tel.append("PINS lcd=sclk:%d,mosi:%d,cs:%d,dc:%d,rst:%d,bl:%d i2c=sda:%u,scl:%u btn=gpio%d rgb=gpio%d(off)\n",
             kLcdSclkPin, kLcdMosiPin, kLcdCsPin, kLcdDcPin, kLcdRstPin, kLcdBlPin,
             kI2cSdaPin, kI2cSclPin, kBootButtonPin, kRgbLedPin);
  tel.append("LCD state=%s rot=%s native=%dx%d active=%dx%d off=%d,%d spi_hz=%lu\n",
             diag.lcdConfigured ? "configured" : "uninit",
             orientationLabel(scene.menu.orientation),
             kNativeWidth, kNativeHeight, kWidth, kHeight, kColOffset, kRowOffset,
             (unsigned long)diag.spiClockHz);
  tel.append("CAPS bat_gauge=0 bat_adc_unqualified=1 spk=0 mic=0 touch=0 camera=0 ble=0 wifi=0 imu=%d\n",
             imu.isMotionValid(nowMs) ? 1 : 0);
}

}  // namespace ws147b
