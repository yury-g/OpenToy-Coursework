// SPDX-License-Identifier: MIT
#pragma once
#include "I2cMuxOled.h"
#include "Lsm6ds3trcImu.h"
#include "Metadata.h"
#include "Scene.h"
#include "SeesawGamepad.h"
#include "Telemetry.h"
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace xiao_qwiic {

enum class SerialCommand : uint8_t {
  None = 0,
  Status = 1,
  TogglePerformance = 2,
  ModeHello = 3,
  ModeCurious = 4,
  Rescan = 5,
  SwapEyes = 6,
  ImuReport = 7,
  GamepadReport = 8,
  AppsReport = 9,
  HwReport = 10,
  AppEyes1 = 11,
  AppEyes2 = 12,
  AppWater = 13,
  AppOrange = 14,
  AppNesso = 15,
  PersonaCurious = 16,
  PersonaDreamy = 17,
  PersonaCheeky = 18,
  MenuOpen = 19,
  MenuUp = 20,
  MenuDown = 21,
  MenuSelect = 22,
  MenuBack = 23,
  ImuAxis0 = 24,
  ImuAxis90 = 25,
  ImuAxis180 = 26,
  ImuAxis270 = 27,
  ImuAxisCycle = 28,
};

enum class TelemetryPage : uint8_t {
  None = 0,
  Status = 1,
  Imu = 2,
  Gamepad = 3,
  Apps = 4,
  Hardware = 5,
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
        else if (std::strcmp(buf_, "perf") == 0) out = SerialCommand::TogglePerformance;
        else if (std::strcmp(buf_, "hello") == 0) out = SerialCommand::ModeHello;
        else if (std::strcmp(buf_, "eyes") == 0 || std::strcmp(buf_, "curious") == 0) {
          out = SerialCommand::ModeCurious;
        } else if (std::strcmp(buf_, "eyes1") == 0) {
          out = SerialCommand::AppEyes1;
        } else if (std::strcmp(buf_, "eyes2") == 0 || std::strcmp(buf_, "doodle") == 0) {
          out = SerialCommand::AppEyes2;
        } else if (std::strcmp(buf_, "water") == 0) {
          out = SerialCommand::AppWater;
        } else if (std::strcmp(buf_, "orange") == 0) {
          out = SerialCommand::AppOrange;
        } else if (std::strcmp(buf_, "nesso") == 0) {
          out = SerialCommand::AppNesso;
        } else if (std::strcmp(buf_, "dreamy") == 0) {
          out = SerialCommand::PersonaDreamy;
        } else if (std::strcmp(buf_, "cheeky") == 0) {
          out = SerialCommand::PersonaCheeky;
        } else if (std::strcmp(buf_, "rescan") == 0 || std::strcmp(buf_, "scan") == 0) {
          out = SerialCommand::Rescan;
        } else if (std::strcmp(buf_, "swap") == 0) {
          out = SerialCommand::SwapEyes;
        } else if (std::strcmp(buf_, "imu") == 0) {
          out = SerialCommand::ImuReport;
        } else if (std::strcmp(buf_, "gamepad") == 0) {
          out = SerialCommand::GamepadReport;
        } else if (std::strcmp(buf_, "apps") == 0) {
          out = SerialCommand::AppsReport;
        } else if (std::strcmp(buf_, "hw") == 0 || std::strcmp(buf_, "diag") == 0) {
          out = SerialCommand::HwReport;
        } else if (std::strcmp(buf_, "menu") == 0) {
          out = SerialCommand::MenuOpen;
        } else if (std::strcmp(buf_, "up") == 0) {
          out = SerialCommand::MenuUp;
        } else if (std::strcmp(buf_, "down") == 0) {
          out = SerialCommand::MenuDown;
        } else if (std::strcmp(buf_, "ok") == 0 || std::strcmp(buf_, "select") == 0) {
          out = SerialCommand::MenuSelect;
        } else if (std::strcmp(buf_, "back") == 0) {
          out = SerialCommand::MenuBack;
        } else if (std::strcmp(buf_, "imu0") == 0) {
          out = SerialCommand::ImuAxis0;
        } else if (std::strcmp(buf_, "imu90") == 0) {
          out = SerialCommand::ImuAxis90;
        } else if (std::strcmp(buf_, "imu180") == 0) {
          out = SerialCommand::ImuAxis180;
        } else if (std::strcmp(buf_, "imu270") == 0) {
          out = SerialCommand::ImuAxis270;
        } else if (std::strcmp(buf_, "imurot") == 0) {
          out = SerialCommand::ImuAxisCycle;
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

inline void formatLocationStr(char (&out)[16],
                              bool hasSelected,
                              bool isRoot,
                              uint8_t muxAddr,
                              uint8_t channel) {
  if (!hasSelected) {
    std::snprintf(out, sizeof(out), "none");
  } else if (isRoot) {
    std::snprintf(out, sizeof(out), "root");
  } else {
    std::snprintf(out, sizeof(out), "0x%02x:ch%u", muxAddr, unsigned(channel));
  }
}

inline void formatStatusReport(feather_water::Telemetry& tel,
                               const XiaoQwiicApp& app,
                               const Sh1106MuxController& ctrl,
                               const SeesawGamepadController& gamepad,
                               const Lsm6ds3trcImuController& imu,
                               uint32_t nowMs) {
  const auto& disc = ctrl.discovery;
  const auto& stats = ctrl.stats;
  const char* ctrlText = (disc.status == DiscoveryStatus::QuadOled ||
                          disc.status == DiscoveryStatus::PentaOled)
      ? "SH1106+SSD1306 cfg"
      : controllerStatus;
  tel.append("XIAO_QWIIC_OLED slug=%s version=%s created=%s ov=%s bat=%s menu=%u:%u\n",
             appSlug(app.activeApp()), version, created,
             app.headerVisible ? "on" : "perf", "--",
             unsigned(app.menu.page), app.menu.focus);
  tel.append("BUILD id=%s p=%u,2,3,0 imu=%d\n",
             buildId, app.activePersona_, imuAxisRotationDegrees(imu.axisRotation));

  tel.append("I2C status=%s displays=%u swap=%d controller=\"%s\"\n",
             discoveryStatusName(disc.status), unsigned(disc.displayCount),
             ctrl.swapped ? 1 : 0, ctrlText);

  for (uint8_t i = 0; i < disc.displayCount && i < kMaxDisplays; ++i) {
    const auto& ep = disc.displays[i];
    const auto& ds = ctrl.displayStats[i];
    tel.append("DISP idx=%u side=%s loc=0x%02x:ch%u:0x%02x %s %d %lu/%lu/%lu\n",
               unsigned(i), eyeSideName(ctrl.sideForDisplay(i)), ep.muxAddr,
               unsigned(ep.channel), ep.oledAddr,
               displayDriverShort(ctrl.driverForDisplay(i)),
               ds.initialized ? 1 : 0,
               (unsigned long)ds.framesOk, (unsigned long)ds.frameAttempts,
               (unsigned long)ds.i2cErrors);
  }

  char gpLoc[16];
  formatLocationStr(gpLoc, gamepad.discovery.hasSelected,
                    gamepad.discovery.selected.location == GamepadLocation::Root,
                    gamepad.discovery.selected.muxAddr, gamepad.discovery.selected.channel);
  const unsigned gpProduct = gamepad.discovery.hasSelected
      ? unsigned(gamepad.discovery.selected.product)
      : (gamepad.discovery.status == GamepadDiscoveryStatus::WrongProduct ? unsigned(gamepad.discovery.seenProduct) : 0u);
  tel.append("GAMEPAD status=%s loc=%s prod=%u conn=%d valid=%d axes=%d,%d btn=0x%lx smp=%lu err=%lu age=%ld\n",
             gamepadStatusName(gamepad.discovery.status), gpLoc, gpProduct,
             gamepad.stats.connected ? 1 : 0, gamepad.isInputValid(nowMs) ? 1 : 0,
             gamepad.input.x, gamepad.input.y, (unsigned long)gamepad.input.buttons,
             (unsigned long)gamepad.stats.samples, (unsigned long)gamepad.stats.errors,
             (long)gamepad.ageMs(nowMs));

  char imuLoc[16];
  formatLocationStr(imuLoc, imu.discovery.hasSelected,
                    imu.discovery.selected.location == ImuLocation::Root,
                    imu.discovery.selected.muxAddr, imu.discovery.selected.channel);
  const unsigned imuWho = imu.discovery.hasSelected ? unsigned(imu.discovery.selected.whoAmI)
      : (imu.discovery.wrongChipCount > 0 ? unsigned(imu.discovery.seenWhoAmI) : 0u);
  tel.append("IMU status=%s who=0x%02x loc=%s conn=%d valid=%d smp=%lu err=%lu stl=%lu age=%ld\n",
             imuStatusName(imu.discovery.status), imuWho, imuLoc,
             imu.stats.connected ? 1 : 0, imu.isMotionValid(nowMs) ? 1 : 0,
             (unsigned long)imu.stats.samples, (unsigned long)imu.stats.errors,
             (unsigned long)imu.stats.staleTimeouts, (long)imu.ageMs(nowMs));

  if (disc.status == DiscoveryStatus::BusError) {
    tel.append("ERROR incomplete mux scan/isolation (%lu errors)\n", (unsigned long)disc.probeErrors);
  } else if (disc.status == DiscoveryStatus::NoMux) {
    tel.append("ERROR no TCA9548A mux in 0x70..0x77\n");
  } else if (disc.status == DiscoveryStatus::NoOled) {
    tel.append("ERROR no OLED on mux ch 0..7\n");
  } else if (disc.status == DiscoveryStatus::AmbiguousOled) {
    tel.append("ERROR >3 OLEDs (%u); refused\n", unsigned(disc.totalCandidates));
  }

  tel.append("XFER hz=%lu init=%d att=%lu ok=%lu err=%lu cmds=?:status,imu,gamepad,apps,hw,p,menu,swap,rescan\n",
             (unsigned long)kTransferClockHz, stats.initialized ? 1 : 0,
             (unsigned long)stats.frameAttempts, (unsigned long)stats.framesOk,
             (unsigned long)stats.i2cErrors);
}

inline void formatImuReport(feather_water::Telemetry& tel,
                            const Lsm6ds3trcImuController& imu,
                            uint32_t nowMs) {
  char imuLoc[16];
  formatLocationStr(imuLoc, imu.discovery.hasSelected,
                    imu.discovery.selected.location == ImuLocation::Root,
                    imu.discovery.selected.muxAddr, imu.discovery.selected.channel);
  const unsigned imuAddr = imu.discovery.hasSelected ? unsigned(imu.discovery.selected.addr)
      : (imu.discovery.wrongChipCount > 0 ? unsigned(imu.discovery.seenAddr) : unsigned(kImuAddrPrimary));
  const unsigned imuWho = imu.discovery.hasSelected ? unsigned(imu.discovery.selected.whoAmI)
      : (imu.discovery.wrongChipCount > 0 ? unsigned(imu.discovery.seenWhoAmI) : 0u);
  tel.append("IMU_DETAIL status=%s who=0x%02x expected=0x%02x loc=%s addr=0x%02x axis_deg=%d conn=%d valid=%d age_ms=%ld\n",
             imuStatusName(imu.discovery.status), imuWho, unsigned(kLsm6ds3trcWhoAmI),
             imuLoc, imuAddr, imuAxisRotationDegrees(imu.axisRotation),
             imu.stats.connected ? 1 : 0, imu.isMotionValid(nowMs) ? 1 : 0, (long)imu.ageMs(nowMs));
  tel.append("IMU_RAW a=%d,%d,%d g=%d,%d,%d smp=%lu err=%lu stale=%lu\n",
             imu.sample.rawAx, imu.sample.rawAy, imu.sample.rawAz,
             imu.sample.rawGx, imu.sample.rawGy, imu.sample.rawGz,
             (unsigned long)imu.stats.samples, (unsigned long)imu.stats.errors,
             (unsigned long)imu.stats.staleTimeouts);
  float ax = 0, ay = 0, az = 0, gx = 0, gy = 0, gz = 0, spin = 0;
  imu.mappedMotion(ax, ay, az, gx, gy, gz, spin);
  tel.append("IMU_SCALED raw_g=%.4f,%.4f,%.4f map_g=%.4f,%.4f,%.4f dps=%.2f,%.2f,%.2f spin=%.2f\n",
             imu.sample.ax, imu.sample.ay, imu.sample.az, ax, ay, az, gx, gy, gz, spin);
  if (imu.stats.hasObservedRanges) {
    tel.append("IMU_RANGES ax=%.3f..%.3f ay=%.3f..%.3f az=%.3f..%.3f gmax=%.1f,%.1f,%.1f spin_max=%.1f\n",
               imu.stats.axMin, imu.stats.axMax, imu.stats.ayMin, imu.stats.ayMax,
               imu.stats.azMin, imu.stats.azMax, imu.stats.gxMaxAbs,
               imu.stats.gyMaxAbs, imu.stats.gzMaxAbs, imu.stats.spinMax);
  } else {
    tel.append("IMU_RANGES none\n");
  }
  tel.append("IMU_CFG odr_hz=104 accel_g=4 gyro_dps=500 bdu=1 if_inc=1 stale_ms=%lu retry_ms=%lu\n",
             (unsigned long)kImuStaleMs, (unsigned long)kImuRetryMs);
}

inline void formatGamepadReport(feather_water::Telemetry& tel,
                                const SeesawGamepadController& gamepad,
                                uint32_t nowMs) {
  char gpLoc[16];
  formatLocationStr(gpLoc, gamepad.discovery.hasSelected,
                    gamepad.discovery.selected.location == GamepadLocation::Root,
                    gamepad.discovery.selected.muxAddr, gamepad.discovery.selected.channel);
  const unsigned gpAddr = gamepad.discovery.hasSelected ? unsigned(gamepad.discovery.selected.addr) : unsigned(kGamepadAddr);
  const unsigned gpProduct = gamepad.discovery.hasSelected
      ? unsigned(gamepad.discovery.selected.product)
      : (gamepad.discovery.status == GamepadDiscoveryStatus::WrongProduct ? unsigned(gamepad.discovery.seenProduct) : 0u);
  tel.append("GAMEPAD status=%s loc=%s addr=0x%02x product=%u hw_id=0x%02x connected=%d valid=%d axes=%d,%d buttons=0x%lx samples=%lu errors=%lu age_ms=%ld\n",
             gamepadStatusName(gamepad.discovery.status), gpLoc, gpAddr, gpProduct,
             unsigned(gamepad.discovery.selected.hwId),
             gamepad.stats.connected ? 1 : 0, gamepad.isInputValid(nowMs) ? 1 : 0,
             gamepad.input.x, gamepad.input.y, (unsigned long)gamepad.input.buttons,
             (unsigned long)gamepad.stats.samples, (unsigned long)gamepad.stats.errors,
             (long)gamepad.ageMs(nowMs));
  tel.append("GAMEPAD_EVIDENCE x_min=%d x_max=%d y_min=%d y_max=%d buttons_seen=0x%lx\n",
             gamepad.stats.hasObservedAxes ? gamepad.stats.xMin : -1,
             gamepad.stats.hasObservedAxes ? gamepad.stats.xMax : -1,
             gamepad.stats.hasObservedAxes ? gamepad.stats.yMin : -1,
             gamepad.stats.hasObservedAxes ? gamepad.stats.yMax : -1,
             (unsigned long)gamepad.stats.buttonsSeen);
}

inline void formatAppsReport(feather_water::Telemetry& tel, const XiaoQwiicApp& app) {
  tel.append("APPS active=%s canonical=%s persona=%u(%s) menu_page=%u focus=%u overlay=%s\n",
             appShortName(app.activeApp()), appCanonicalId(app.activeApp()),
             app.activePersona_, feather_face::personality(app.activePersona_).name,
             unsigned(app.menu.page), app.menu.focus, app.headerVisible ? "on" : "perf");
  tel.append("RUNNABLE eyes1(curious/dreamy/cheeky),eyes2,water,orange,nesso,hello\n");
  for (size_t i = 0; i < kUnavailableAppCount; ++i) {
    const auto& u = unavailableApp(i);
    tel.append("UNAVAILABLE id=%s reason=%s detail=\"%s %s\"\n",
               u.id, u.reasonShort, u.reasonLine1, u.reasonLine2);
  }
}

inline void formatHwReport(feather_water::Telemetry& tel,
                           const Sh1106MuxController& ctrl,
                           const SeesawGamepadController& gamepad,
                           const Lsm6ds3trcImuController& imu) {
  const auto& disc = ctrl.discovery;
  const char* ctrlText = (disc.status == DiscoveryStatus::QuadOled ||
                          disc.status == DiscoveryStatus::PentaOled)
      ? multiControllerStatus
      : controllerStatus;
  tel.append("HW version=%s build=%s board=%s muxes=%u candidates=%u displays=%u swap=%d ctrl=\"%s\"\n",
             version, buildId, board, unsigned(disc.muxCount), unsigned(disc.totalCandidates),
             unsigned(disc.displayCount), ctrl.swapped ? 1 : 0, ctrlText);
  if (disc.muxCount > 0) {
    tel.append("MUXES");
    for (uint8_t i = 0; i < disc.muxCount; ++i) {
      tel.append(" 0x%02x", disc.muxAddrs[i]);
    }
    tel.append("\n");
  }
  if (disc.candidateCount > 0) {
    tel.append("CANDIDATES");
    for (uint8_t i = 0; i < disc.candidateCount; ++i) {
      tel.append(" 0x%02x:ch%u:0x%02x", disc.candidates[i].muxAddr,
                 unsigned(disc.candidates[i].channel), disc.candidates[i].oledAddr);
    }
    tel.append("\n");
  }
  for (uint8_t i = 0; i < disc.displayCount && i < kMaxDisplays; ++i) {
    const auto& ep = disc.displays[i];
    const auto& ds = ctrl.displayStats[i];
    tel.append("DISP idx=%u side=%s loc=0x%02x:ch%u:0x%02x drv=%s col=%u init=%d ok=%lu att=%lu err=%lu\n",
               unsigned(i), eyeSideName(ctrl.sideForDisplay(i)), ep.muxAddr,
               unsigned(ep.channel), ep.oledAddr,
               displayDriverName(ctrl.driverForDisplay(i)),
               unsigned(ctrl.colOffsetForDisplay(i)),
               ds.initialized ? 1 : 0, (unsigned long)ds.framesOk,
               (unsigned long)ds.frameAttempts, (unsigned long)ds.i2cErrors);
  }
  tel.append("CAPS bat_gauge=0 spk=0 mic=0 touch=0 camera=0 ble=0 wifi=0 pad=%d imu=%d\n",
             gamepad.stats.connected ? 1 : 0, imu.stats.connected ? 1 : 0);
}

// Backward-compatible overloads for v0.2.0 test callers.
inline void formatStatusReport(feather_water::Telemetry& tel,
                               const XiaoQwiicApp& app,
                               const Sh1106MuxController& ctrl,
                               const SeesawGamepadController& gamepad,
                               uint32_t nowMs) {
  const Lsm6ds3trcImuController offlineImu;
  formatStatusReport(tel, app, ctrl, gamepad, offlineImu, nowMs);
}

inline void formatStatusReport(feather_water::Telemetry& tel,
                               const XiaoQwiicApp& app,
                               const DiscoveryResult& disc,
                               const TransferStats& stats,
                               const SeesawGamepadController& gamepad,
                               uint32_t nowMs) {
  Sh1106MuxController tmp;
  tmp.discovery = disc;
  tmp.displayStats[0] = stats;
  tmp.stats = stats;
  const Lsm6ds3trcImuController offlineImu;
  formatStatusReport(tel, app, tmp, gamepad, offlineImu, nowMs);
}

}  // namespace xiao_qwiic
