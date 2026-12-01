// SPDX-License-Identifier: MIT
#pragma once
#include "I2cMuxOled.h"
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
        } else if (std::strcmp(buf_, "rescan") == 0 || std::strcmp(buf_, "scan") == 0) {
          out = SerialCommand::Rescan;
        } else if (std::strcmp(buf_, "swap") == 0) {
          out = SerialCommand::SwapEyes;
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
                               const XiaoQwiicApp& app,
                               const Sh1106MuxController& ctrl,
                               const SeesawGamepadController& gamepad,
                               uint32_t nowMs) {
  const auto& disc = ctrl.discovery;
  const auto& stats = ctrl.stats;
  tel.append("XIAO_QWIIC_OLED app=%s mode=%s version=%s created=%s board=%s overlay=%s bat=%s\n",
             appShortName(app.mode), modeName(app.mode), version, created, board,
             app.headerVisible ? "on" : "perf", batteryText);
  tel.append("BUILD id=%s\n", buildId);

  if (disc.displayCount > 0) {
    tel.append("I2C status=%s displays=%u swap=%d mux=0x%02x ch=%u oled=0x%02x controller=\"%s\" muxes=%u candidates=%u\n",
               discoveryStatusName(disc.status), unsigned(disc.displayCount),
               ctrl.swapped ? 1 : 0, disc.displays[0].muxAddr,
               unsigned(disc.displays[0].channel), disc.displays[0].oledAddr,
               controllerStatus, unsigned(disc.muxCount), unsigned(disc.totalCandidates));
  } else {
    tel.append("I2C status=%s displays=0 swap=%d mux=none ch=-1 oled=none controller=\"%s\" muxes=%u candidates=%u\n",
               discoveryStatusName(disc.status), ctrl.swapped ? 1 : 0, controllerStatus,
               unsigned(disc.muxCount), unsigned(disc.totalCandidates));
  }

  for (uint8_t i = 0; i < disc.displayCount && i < kMaxDisplays; ++i) {
    const auto& ep = disc.displays[i];
    const auto& ds = ctrl.displayStats[i];
    tel.append("DISP idx=%u side=%s loc=0x%02x:ch%u:0x%02x init=%d att=%lu ok=%lu err=%lu cerr=%u\n",
               unsigned(i), eyeSideName(ctrl.sideForDisplay(i)), ep.muxAddr,
               unsigned(ep.channel), ep.oledAddr, ds.initialized ? 1 : 0,
               (unsigned long)ds.frameAttempts, (unsigned long)ds.framesOk,
               (unsigned long)ds.i2cErrors, unsigned(ds.consecutiveErrors));
  }

  char gpLoc[16] = "none";
  if (gamepad.discovery.hasSelected) {
    if (gamepad.discovery.selected.location == GamepadLocation::Root) {
      std::snprintf(gpLoc, sizeof(gpLoc), "root");
    } else if (gamepad.discovery.selected.location == GamepadLocation::MuxChannel) {
      std::snprintf(gpLoc, sizeof(gpLoc), "0x%02x:ch%u",
                    gamepad.discovery.selected.muxAddr,
                    unsigned(gamepad.discovery.selected.channel));
    }
  }
  const unsigned gpAddr = gamepad.discovery.hasSelected ? unsigned(gamepad.discovery.selected.addr) : unsigned(kGamepadAddr);
  const unsigned gpProduct = gamepad.discovery.hasSelected
      ? unsigned(gamepad.discovery.selected.product)
      : (gamepad.discovery.status == GamepadDiscoveryStatus::WrongProduct ? unsigned(gamepad.discovery.seenProduct) : 0u);
  const bool gpValid = gamepad.isInputValid(nowMs);
  tel.append("GAMEPAD status=%s loc=%s addr=0x%02x product=%u connected=%d valid=%d axes=%d,%d buttons=0x%lx samples=%lu errors=%lu age_ms=%ld\n",
             gamepadStatusName(gamepad.discovery.status), gpLoc, gpAddr, gpProduct,
             gamepad.stats.connected ? 1 : 0, gpValid ? 1 : 0,
             gamepad.input.x, gamepad.input.y, (unsigned long)gamepad.input.buttons,
             (unsigned long)gamepad.stats.samples, (unsigned long)gamepad.stats.errors,
             (long)gamepad.ageMs(nowMs));
  tel.append("GAMEPAD_EVIDENCE x_min=%d x_max=%d y_min=%d y_max=%d buttons_seen=0x%lx\n",
             gamepad.stats.hasObservedAxes ? gamepad.stats.xMin : -1,
             gamepad.stats.hasObservedAxes ? gamepad.stats.xMax : -1,
             gamepad.stats.hasObservedAxes ? gamepad.stats.yMin : -1,
             gamepad.stats.hasObservedAxes ? gamepad.stats.yMax : -1,
             (unsigned long)gamepad.stats.buttonsSeen);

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
    if (disc.totalCandidates > disc.candidateCount) {
      tel.append(" (+%u more)", unsigned(disc.totalCandidates - disc.candidateCount));
    }
    tel.append("\n");
  }

  if (disc.status == DiscoveryStatus::BusError) {
    tel.append("ERROR incomplete mux scan/isolation (%lu errors); refusing selection\n",
               (unsigned long)disc.probeErrors);
  } else if (disc.status == DiscoveryStatus::NoMux) {
    tel.append("ERROR no TCA9548A mux acknowledged in 0x70..0x77\n");
  } else if (disc.status == DiscoveryStatus::NoOled) {
    tel.append("ERROR no OLED (0x3c/0x3d) acknowledged on mux channels 0..7\n");
  } else if (disc.status == DiscoveryStatus::AmbiguousOled) {
    tel.append("ERROR >2 OLED candidates (%u); refusing ambiguous mapping\n",
               unsigned(disc.totalCandidates));
  }

  tel.append("XFER clock_hz=%lu init_ok=%d attempts=%lu frames_ok=%lu errors=%lu consecutive_err=%u cmds=?:status,p:perf,hello,eyes,swap,rescan\n",
             (unsigned long)kTransferClockHz, stats.initialized ? 1 : 0,
             (unsigned long)stats.frameAttempts, (unsigned long)stats.framesOk,
             (unsigned long)stats.i2cErrors, unsigned(stats.consecutiveErrors));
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
  formatStatusReport(tel, app, tmp, gamepad, nowMs);
}

}  // namespace xiao_qwiic
