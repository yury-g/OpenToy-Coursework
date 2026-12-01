// SPDX-License-Identifier: MIT
#pragma once
#include "I2cMuxOled.h"
#include "Metadata.h"
#include "Scene.h"
#include "Telemetry.h"
#include <cstdint>
#include <cstring>

namespace xiao_qwiic {

enum class SerialCommand : uint8_t {
  None = 0,
  Status = 1,
  TogglePerformance = 2,
  ModeHello = 3,
  ModeCurious = 4,
  Rescan = 5,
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
                               const DiscoveryResult& disc,
                               const TransferStats& stats) {
  tel.append("XIAO_QWIIC_OLED app=%s mode=%s version=%s created=%s board=%s overlay=%s bat=%s\n",
             appShortName(app.mode), modeName(app.mode), version, created, board,
             app.headerVisible ? "on" : "perf", batteryText);
  tel.append("BUILD id=%s\n", buildId);

  if (disc.hasSelected) {
    tel.append("I2C status=%s mux=0x%02x ch=%u oled=0x%02x controller=\"%s\" muxes=%u candidates=%u\n",
               discoveryStatusName(disc.status), disc.selected.muxAddr,
               unsigned(disc.selected.channel), disc.selected.oledAddr,
               controllerStatus, unsigned(disc.muxCount), unsigned(disc.totalCandidates));
  } else {
    tel.append("I2C status=%s mux=none ch=-1 oled=none controller=\"%s\" muxes=%u candidates=%u\n",
               discoveryStatusName(disc.status), controllerStatus,
               unsigned(disc.muxCount), unsigned(disc.totalCandidates));
  }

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
    tel.append("ERROR ambiguous OLED candidates (%u); refusing silent selection\n",
               unsigned(disc.totalCandidates));
  }

  tel.append("XFER clock_hz=%lu init_ok=%d attempts=%lu frames_ok=%lu errors=%lu consecutive_err=%u cmds=?:status,p:perf,hello,eyes,rescan\n",
             (unsigned long)kTransferClockHz, stats.initialized ? 1 : 0,
             (unsigned long)stats.frameAttempts, (unsigned long)stats.framesOk,
             (unsigned long)stats.i2cErrors, unsigned(stats.consecutiveErrors));
}

}  // namespace xiao_qwiic
