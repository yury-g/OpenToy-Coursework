// SPDX-License-Identifier: MIT
#pragma once

#if __has_include("rc/controls/RoadChaseControllers.h")
#include "rc/controls/RoadChaseControllers.h"
#else
#include "../RoadChase/controls/RoadChaseControllers.h"
#endif

#include "SuiteLsm6dsImu.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace rlcd_suite {

enum class HapticMode : uint8_t {
  Off = 0,
  Low = 1,
};

inline const char* hapticModeLabel(HapticMode m) {
  return (m == HapticMode::Low) ? "LOW" : "OFF";
}

enum class HapticFailKind : uint8_t {
  None = 0,
  InvalidState = 1,
  BusWrite = 2,
  BusRead = 3,
  Mismatch = 4,
  FaultFlag = 5,
};

inline const char* hapticFailKindLabel(HapticFailKind k) {
  switch (k) {
    case HapticFailKind::None: return "none";
    case HapticFailKind::InvalidState: return "inv";
    case HapticFailKind::BusWrite: return "wr";
    case HapticFailKind::BusRead: return "rd";
    case HapticFailKind::Mismatch: return "cmp";
    case HapticFailKind::FaultFlag: return "flt";
  }
  return "unk";
}

enum class HapticFailStage : uint8_t {
  None = 0,
  Probe = 1,
  ConfigCtl = 2,
  ConfigAct = 3,
  ConfigSeq = 4,
  MemStandby = 5,
  MemUnlock = 6,
  MemBase = 7,
  MemWrite = 8,
  MemLock = 9,
  MemIdle = 10,
  ConfigStatus = 11,
  PulsePreCheck = 12,
  PulseArm = 13,
  PulseRun = 14,
  Stop = 15,
};

inline const char* hapticFailStageLabel(HapticFailStage st) {
  switch (st) {
    case HapticFailStage::None: return "none";
    case HapticFailStage::Probe: return "probe";
    case HapticFailStage::ConfigCtl: return "cfg_ctl";
    case HapticFailStage::ConfigAct: return "cfg_act";
    case HapticFailStage::ConfigSeq: return "cfg_seq";
    case HapticFailStage::MemStandby: return "mem_stby";
    case HapticFailStage::MemUnlock: return "mem_unl";
    case HapticFailStage::MemBase: return "mem_base";
    case HapticFailStage::MemWrite: return "mem_wr";
    case HapticFailStage::MemLock: return "mem_lock";
    case HapticFailStage::MemIdle: return "mem_idle";
    case HapticFailStage::ConfigStatus: return "cfg_st";
    case HapticFailStage::PulsePreCheck: return "pls_chk";
    case HapticFailStage::PulseArm: return "pls_arm";
    case HapticFailStage::PulseRun: return "pls_run";
    case HapticFailStage::Stop: return "stop";
  }
  return "unk";
}

// Qualified opt-in driver for SparkFun ROB-17590 (Renesas/Dialog DA7280) with
// factory-attached Jinlong G1040003D coin LRA (owner-confirmed 2026-12-03).
//
// Primary references:
// - Renesas DA7280 Datasheet Rev 3.2 (02-Mar-2022):
//   https://www.renesas.com/en/document/dst/da7280-datasheet
// - SparkFun Qwiic Haptic Driver ROB-17590 & reference Arduino library:
//   https://www.sparkfun.com/sparkfun-qwiic-haptic-driver-da7280.html
//   https://github.com/sparkfun/SparkFun_Qwiic_Haptic_Driver_DA7280_Arduino_Library
// - Jinlong Machinery G1040003D coin LRA specification:
//   https://cdn.sparkfun.com/assets/d/0/4/c/d/G1040003D.pdf
//
// Verified actuator electrical ratings & DA7280 register units (Sections 5.6.2, 5.6.3, Table 36):
// - Jinlong G1040003D ratings: 0.1..2.5 Vrms AC sinewave rated input (3.536 Vpk sinewave peak),
//   f0 = 170 +- 5 Hz (150..200 Hz band), max rated current 170 mArms (~240.4 mApk), Z = 13.8 ohm +- 15%.
// - DA7280 actuator register encoding (fixing SparkFun Haptic_Driver.cpp bit-split bugs):
//   * FRQ_LRA_PER_H/L (0x0A/0x0B) = 0x22 / 0x3C (4412 ticks * 1333.32 ns -> 170.0 Hz)
//   * ACTUATOR1 (0x0C, ACTUATOR_NOMMAX) = 0x5A (90 * 23.4 mV = 2.106 Vrms max nominal drive,
//     full-scale of unsigned waveform when ACCELERATION_EN = 1; <= 2.5 Vrms motor rating)
//   * ACTUATOR2 (0x0D, ACTUATOR_ABSMAX) = 0x60 (96 * 23.4 mV = 2.246 Vpk abs peak overdrive limit
//     when ACCELERATION_EN = 1; conservatively below 3.536 Vpk and even below 2.5 V)
//   * ACTUATOR3 (0x0E, IMAX) = 0x13 (19 * 7.2 + 28.6 = 165.4 mA ceiling; conservatively below
//     170 mArms motor limit and slightly above V_ABSMAX/Z = 2.246 V / 13.8 ohm = 162.8 mA)
//   * CALIB_V2I_H/L (0x0F/0x10) = 0x00 / 0xC5 (round(13.8 * (19 + 4) / 1.6104) = 197 = 0x00C5)
//   * TOP_CFG1 (0x13) = 0x1E (ACTUATOR_TYPE=0 LRA, BEMF_SENSE_EN=1, FREQ_TRACK_EN=1,
//     ACCELERATION_EN=1, RAPID_STOP_EN=1, AMP_PID_EN=0). Per DA7280 Rev 3.2 Section 5.6.3
//     (p.28) and Table 36 (p.65), FREQ_TRACK_EN=1 is REQUIRED whenever ACCELERATION_EN or
//     RAPID_STOP_EN is enabled.
//   * TOP_CFG2 (0x14) = 0x01 (MEM_DATA_SIGNED=0 unsigned format matching ACCELERATION_EN=1)
//
// Autonomous bounded pulse execution (Section 5.6.4, 5.6.5.4, Section 5.8):
// - Pulses NEVER use unbounded DRO continuous mode (TOP_CTL2 stays 0x00).
// - Every pulse uploads & readback-verifies a finite single-sequence one-shot RTWM waveform in
//   SNP_MEM (0x84..), with PS_SEQ_LOOP = 0 and SEQ_CONTINUE = 0, so DA7280 hardware stops switching
//   and returns to IDLE autonomously at <= 250 ms even if host polling stalls or I2C is lost.
// - Safety: Default mode is OFF (passive ID + status probe only; zero register writes).
class SuiteDa7280Haptic {
 public:
  static constexpr uint8_t kAddr = 0x4A;
  static constexpr uint8_t kExpectedChipRev = 0xBA;

  static constexpr uint8_t kRegChipRev = 0x00;
  static constexpr uint8_t kRegIrqEvent1 = 0x03;
  static constexpr uint8_t kRegIrqWarnDiag = 0x04;
  static constexpr uint8_t kRegIrqSeqDiag = 0x05;
  static constexpr uint8_t kRegIrqStatus1 = 0x06;
  static constexpr uint8_t kRegFrqLraPerH = 0x0A;
  static constexpr uint8_t kRegFrqLraPerL = 0x0B;
  static constexpr uint8_t kRegActuator1 = 0x0C;
  static constexpr uint8_t kRegActuator2 = 0x0D;
  static constexpr uint8_t kRegActuator3 = 0x0E;
  static constexpr uint8_t kRegCalibV2iH = 0x0F;
  static constexpr uint8_t kRegCalibV2iL = 0x10;
  static constexpr uint8_t kRegTopCfg1 = 0x13;
  static constexpr uint8_t kRegTopCfg2 = 0x14;
  static constexpr uint8_t kRegTopCtl1 = 0x22;
  static constexpr uint8_t kRegTopCtl2 = 0x23;
  static constexpr uint8_t kRegSeqCtl1 = 0x24;
  static constexpr uint8_t kRegSeqCtl2 = 0x28;
  static constexpr uint8_t kRegMemCtl1 = 0x2C;
  static constexpr uint8_t kRegMemCtl2 = 0x2D;
  static constexpr uint8_t kRegSnpMemBase = 0x84;
  static constexpr size_t kSnpMemCapacity = 100u;

  static constexpr uint8_t kModeInactive = 0x00;
  static constexpr uint8_t kModeDro = 0x01;
  static constexpr uint8_t kModeRtwm = 0x03;
  static constexpr uint8_t kStandbyEnBit = 0x08;
  static constexpr uint8_t kSeqStartBit = 0x10;
  static constexpr uint8_t kTopCtl1CtrlMask = 0x1F;
  static constexpr uint8_t kIrqSeqDoneBit = 0x04;
  static constexpr uint8_t kStaPatDoneBit = 0x04;
  static constexpr uint8_t kMemUnlockVal = 0x80;
  static constexpr uint32_t kStandbySettleUs = 1000;

  static constexpr uint8_t kCfgFrqPerH = 0x22;
  static constexpr uint8_t kCfgFrqPerL = 0x3C;
  static constexpr uint8_t kCfgNomVoltReg = 0x5A;
  static constexpr uint8_t kCfgAbsVoltReg = 0x60;
  static constexpr uint8_t kCfgImaxReg = 0x13;
  static constexpr uint8_t kCfgV2iH = 0x00;
  static constexpr uint8_t kCfgV2iL = 0xC5;
  // LRA=0 (bit5), BEMF_SENSE=1 (bit4), FREQ_TRACK_EN=1 (bit3), ACCEL_EN=1 (bit2), RAPID_STOP=1 (bit1)
  static constexpr uint8_t kCfgTopCfg1Lra = 0x1E;
  static constexpr uint8_t kCfgTopCfg2Unsigned = 0x01;
  // SEQ_CTL1: bit2 FREQ_WAVEFORM_TIMEBASE=1 (1.36/5.44/21.76/43.52ms), WAVEGEN_MODE=0, SEQ_CONTINUE=0
  static constexpr uint8_t kCfgSeqCtl1 = 0x04;
  // SEQ_CTL2: PS_SEQ_LOOP=0 (play once, no loop), PS_SEQ_ID=0
  static constexpr uint8_t kCfgSeqCtl2 = 0x00;

  static constexpr uint8_t kFeedbackDriveLow = 20;
  static constexpr uint8_t kMaxSafeDrive = 40;  // <= 31.5% of 2.106 Vrms nominal cap
  static constexpr uint32_t kMinPulseMs = 40;
  static constexpr uint32_t kDefaultFeedbackMs = 45;
  static constexpr uint32_t kDefaultTestMs = 120;
  static constexpr uint32_t kMaxPulseMs = 250;
  static constexpr uint32_t kCooldownMs = 400;
  static constexpr uint32_t kVibrationSettleMs = 120;
  static constexpr uint32_t kPassivePollMs = 500;
  static constexpr uint32_t kFaultCheckMs = 40;
  static constexpr uint32_t kRetryBackoffMs = 1000;
  static constexpr uint32_t kStopRetryMs = 50;

  struct RtwmWaveformSpec {
    uint8_t requestedDrive = 0;
    uint32_t requestedDurationMs = 0;
    uint8_t gainCode = 0;     // 0: 0dB (1.0x), 1: -6dB (0.5x), 2: -12dB (0.25x), 3: -18dB (0.125x)
    uint8_t amplitude4 = 0;   // 1..15 (of 15) PWL unsigned amplitude
    uint8_t timebaseCode = 1; // With FREQ_WAVEFORM_TIMEBASE=1: 1=5.44ms, 2=21.76ms, 3=43.52ms
    uint8_t pwlTime3 = 0;     // 0..7 -> (pwlTime3 + 1) timebases
    uint8_t snpLoop4 = 0;     // 0..15 -> (snpLoop4 + 1) snippet iterations
    uint32_t actualDurationUs = 0;
    uint32_t actualDurationMs = 0;
    uint16_t effectivePctX10 = 0;  // 0..315 tenths of a percent of ACTUATOR_NOMMAX
    size_t byteLen = 0;
    uint8_t memBytes[8]{};
  };

  // Enforces Section 5.6.3 / Table 36: Active Acceleration & Rapid Stop require FREQ_TRACK_EN=1
  // and BEMF_SENSE_EN=1 on LRA actuators.
  static bool validLraTopCfg1(uint8_t topCfg1) {
    if ((topCfg1 & 0x20u) != 0u) return false;  // Must be LRA (bit5 = 0)
    const bool accelOrRapid = (topCfg1 & 0x06u) != 0u;
    if (accelOrRapid && ((topCfg1 & 0x08u) == 0u || (topCfg1 & 0x10u) == 0u)) {
      return false;
    }
    return true;
  }

  // Encodes a strictly finite, non-looping single-sequence RTWM one-shot pulse (SNP_ID=1, SEQ_ID=0)
  // per DA7280 Rev 3.2 Section 5.8, capped <= drive/127 amplitude and <= min(durationMs, 250) ms.
  static bool encodeOneShotWaveform(uint8_t drive, uint32_t durationMs, RtwmWaveformSpec& out) {
    out = RtwmWaveformSpec{};
    if (drive == 0u || drive > kMaxSafeDrive ||
        durationMs < kMinPulseMs || durationMs > kMaxPulseMs) {
      return false;
    }
    out.requestedDrive = drive;
    out.requestedDurationMs = durationMs;

    const float targetFrac = float(drive) / 127.0f;
    const float maxSafeFrac = float(kMaxSafeDrive) / 127.0f;
    static constexpr float kGainScale[4] = {1.0f, 0.5f, 0.25f, 0.125f};
    float bestFrac = -1.0f;
    uint8_t bestGain = 3u;
    uint8_t bestAmp = 1u;
    for (uint8_t g = 0; g < 4u; ++g) {
      for (uint8_t a = 1u; a <= 15u; ++a) {
        const float frac = (float(a) / 15.0f) * kGainScale[g];
        if (frac <= targetFrac + 0.004f && frac <= maxSafeFrac + 0.0005f) {
          if (frac > bestFrac) {
            bestFrac = frac;
            bestGain = g;
            bestAmp = a;
          }
        }
      }
    }
    if (bestFrac <= 0.0f) {
      bestGain = 3u;
      bestAmp = 1u;
      bestFrac = (1.0f / 15.0f) * 0.125f;
    }
    out.gainCode = bestGain;
    out.amplitude4 = bestAmp;
    out.effectivePctX10 = uint16_t(std::lround(bestFrac * 1000.0f));

    // Search finite waveform timings under FREQ_WAVEFORM_TIMEBASE = 1:
    // TIMEBASE=1 -> 5440 us, TIMEBASE=2 -> 21760 us, TIMEBASE=3 -> 43520 us.
    static constexpr uint32_t kTbUs[4] = {1360u, 5440u, 21760u, 43520u};
    const uint32_t limitUs = std::min(durationMs, uint32_t(kMaxPulseMs)) * 1000u;
    uint32_t bestUs = 0u;
    uint8_t bestTb = 1u;
    uint8_t bestPwlT = 0u;
    uint8_t bestLoop = 0u;
    for (uint8_t tb = 1u; tb <= 3u; ++tb) {
      for (uint8_t t = 0u; t < 8u; ++t) {
        for (uint8_t lp = 0u; lp < 16u; ++lp) {
          const uint32_t us = kTbUs[tb] * uint32_t(t + 1u) * uint32_t(lp + 1u);
          if (us <= limitUs) {
            if (us > bestUs || (us == bestUs && lp == 0u && bestLoop != 0u)) {
              bestUs = us;
              bestTb = tb;
              bestPwlT = t;
              bestLoop = lp;
            }
          }
        }
      }
    }
    if (bestUs == 0u || bestUs > kMaxPulseMs * 1000u) {
      return false;
    }
    out.timebaseCode = bestTb;
    out.pwlTime3 = bestPwlT;
    out.snpLoop4 = bestLoop;
    out.actualDurationUs = bestUs;
    out.actualDurationMs = (bestUs + 999u) / 1000u;

    // 0-based indices inside 100-byte SNP_MEM (Section 5.8.1):
    //   [0] = 1 snippet, [1] = 1 sequence, [2] = snippet1_end (4), [3] = seq0_end (5 or 6),
    //   [4] = PWL byte (RMP=0, TIME=pwlTime3, AMP=amplitude4),
    //   [5] = Frame byte 1 (COMMAND_TYPE=0, GAIN, TIMEBASE, SNP_ID_L=1),
    //   [6] = Optional Frame byte 2 if snpLoop4 > 0 (COMMAND_TYPE=1, SNP_ID_LOOP, FREQ_CMD=0).
    out.memBytes[0] = 1u;
    out.memBytes[1] = 1u;
    out.memBytes[2] = 4u;
    out.memBytes[3] = (bestLoop == 0u) ? 5u : 6u;
    out.memBytes[4] = uint8_t(((bestPwlT & 0x07u) << 4) | (bestAmp & 0x0Fu));
    out.memBytes[5] =
        uint8_t(((bestGain & 0x03u) << 5) | ((bestTb & 0x03u) << 3) | 0x01u);
    if (bestLoop == 0u) {
      out.byteLen = 6u;
    } else {
      out.memBytes[6] = uint8_t(0x80u | ((bestLoop & 0x0Fu) << 3));
      out.byteLen = 7u;
    }
    return true;
  }

  // IRQ_EVENT1: E_UVLO (0x02), E_OVERTEMP_CRIT (0x08), E_SEQ_FAULT (0x10),
  // E_ACTUATOR_FAULT (0x40), E_OC_FAULT (0x80) are faults.
  // E_WARNING (0x20): bits 6/7 in WARN_DIAG (LIM_DRIVE_ACC/LIM_DRIVE) are hardware limiting notices;
  // bits 0..5 (incl. E_MEM_TYPE 0x10 and E_OVERTEMP_WARN 0x08) or empty warn are blocking faults.
  static bool isCriticalFault(uint8_t ev1, uint8_t warnDiag, uint8_t seqDiag = 0u) {
    if ((ev1 & 0xDAu) != 0u) return true;
    if ((ev1 & 0x20u) != 0u && ((warnDiag == 0u) || ((warnDiag & 0x3Fu) != 0u))) return true;
    if ((seqDiag & 0xE0u) != 0u) return true;
    return false;
  }

  struct Status {
    AccessoryState state = AccessoryState::Uninitialized;
    HapticMode mode = HapticMode::Off;
    uint8_t addr = 0;
    uint8_t seenId = 0;
    bool idVerified = false;
    bool statusValid = false;
    bool configured = false;
    bool waveformVerified = false;
    bool pulseActive = false;
    bool stopPending = false;
    bool faulted = false;
    uint8_t commandedDrive = 0;
    uint8_t events = 0;
    uint8_t warnDiag = 0;
    uint8_t seqDiag = 0;
    uint8_t irqStatus = 0;
    uint8_t opMode = 0;
    uint32_t encodedDurationMs = 0;
    uint16_t encodedPctX10 = 0;
    uint32_t pulses = 0;
    uint32_t errors = 0;
    HapticFailKind failKind = HapticFailKind::None;
    HapticFailStage failStage = HapticFailStage::None;
    uint8_t failReg = 0;
    uint8_t failExpected = 0;
    uint8_t failMask = 0;
    uint8_t failActual = 0;
  };

  void reset() {
    mode_ = HapticMode::Off;
    configRequested_ = false;
    state_ = AccessoryState::Uninitialized;
    addr_ = 0;
    seenId_ = 0;
    idVerified_ = false;
    statusValid_ = false;
    configured_ = false;
    waveformLoaded_ = false;
    loadedSpec_ = RtwmWaveformSpec{};
    pulseActive_ = false;
    stopPending_ = false;
    faulted_ = false;
    hasStopped_ = false;
    commandedDrive_ = 0;
    events_ = 0;
    warnDiag_ = 0;
    seqDiag_ = 0;
    irqStatus_ = 0;
    opMode_ = 0;
    driveReadback_ = 0;
    pulses_ = 0;
    errors_ = 0;
    clearFailure();
    lastProbeMs_ = 0;
    hasProbed_ = false;
    hasConfigAttempted_ = false;
    lastConfigAttemptMs_ = 0;
    lastFaultCheckMs_ = 0;
    pulseStartMs_ = 0;
    pulseDurationMs_ = 0;
    lastStopTryMs_ = 0;
    lastStoppedMs_ = 0;
  }

  HapticMode mode() const { return mode_; }
  bool isConfigured() const { return configured_; }
  bool isIdVerified() const { return idVerified_; }
  bool isStatusValid() const { return statusValid_; }
  bool isWaveformVerified() const { return waveformLoaded_; }
  bool isBusy() const { return pulseActive_ || stopPending_; }
  bool isFaulted() const { return faulted_; }

  bool setMode(HapticMode next, uint32_t nowMs, road_chase::I2cBus* bus = nullptr) {
    mode_ = next;
    configRequested_ = (next == HapticMode::Low);
    if (mode_ == HapticMode::Off) {
      hasConfigAttempted_ = false;
      if (pulseActive_ || stopPending_) {
        if (bus) {
          forceStop(nowMs, *bus);
        } else {
          stopPending_ = true;
          pulseActive_ = false;
        }
      }
      return true;
    }
    return true;
  }

  // Stops any active/pending drive immediately (safe on menu/app transition, fault, or teardown).
  void stop(uint32_t nowMs, road_chase::I2cBus& bus) {
    if (pulseActive_ || stopPending_ || (opMode_ & 0x07u) != kModeInactive ||
        (opMode_ & kSeqStartBit) != 0u || driveReadback_ != 0u || commandedDrive_ != 0u) {
      forceStop(nowMs, bus);
    }
  }

  // Serialized input-task tick: enforces passive discovery in Off mode, opt-in configuration,
  // autonomous RTWM sequence completion cleanup/deadline, fault checks, and stop retry recovery.
  void poll(uint32_t nowMs, road_chase::I2cBus& bus) {
    if (stopPending_) {
      if (uint32_t(nowMs - lastStopTryMs_) >= kStopRetryMs) {
        forceStop(nowMs, bus);
      }
      return;
    }

    if (pulseActive_) {
      if (mode_ == HapticMode::Off ||
          uint32_t(nowMs - pulseStartMs_) >= pulseDurationMs_) {
        forceStop(nowMs, bus);
        return;
      }
      if (uint32_t(nowMs - lastFaultCheckMs_) >= kFaultCheckMs) {
        lastFaultCheckMs_ = nowMs;
        if (!readStatus(bus, HapticFailStage::PulseRun) || faulted_ || driveReadback_ != 0u) {
          if (failKind_ == HapticFailKind::None) {
            if (faulted_) {
              recordFailure(HapticFailKind::FaultFlag, HapticFailStage::PulseRun, kRegIrqEvent1,
                            0x00u, 0xFFu, events_);
            } else {
              recordFailure(HapticFailKind::Mismatch, HapticFailStage::PulseRun, kRegTopCtl2,
                            0x00u, 0xFFu, driveReadback_);
            }
          }
          ++errors_;
          configured_ = false;
          forceStop(nowMs, bus);
          return;
        }
        // Autonomous hardware completion: E_SEQ_DONE or IDLE/Inactive mode before deadline.
        if ((events_ & kIrqSeqDoneBit) != 0u ||
            ((opMode_ & 0x07u) == kModeInactive && (opMode_ & kSeqStartBit) == 0u)) {
          forceStop(nowMs, bus);
        }
      }
      return;
    }

    if (!idVerified_) {
      if (hasProbed_ && uint32_t(nowMs - lastProbeMs_) < kRetryBackoffMs) {
        return;
      }
      hasProbed_ = true;
      lastProbeMs_ = nowMs;
      passiveProbe(bus);
      if (idVerified_ && statusValid_ && configRequested_ && !configured_) {
        hasConfigAttempted_ = true;
        lastConfigAttemptMs_ = nowMs;
        configureQualifiedLra(bus);
      }
      return;
    }

    if (configRequested_ && !configured_) {
      if (!hasConfigAttempted_ || uint32_t(nowMs - lastConfigAttemptMs_) >= kRetryBackoffMs) {
        hasConfigAttempted_ = true;
        lastConfigAttemptMs_ = nowMs;
        configureQualifiedLra(bus);
      }
      return;
    }

    if (!hasProbed_ || uint32_t(nowMs - lastProbeMs_) >= kPassivePollMs) {
      hasProbed_ = true;
      lastProbeMs_ = nowMs;
      if (!readStatus(bus, HapticFailStage::Probe)) {
        ++errors_;
        idVerified_ = false;
        configured_ = false;
        state_ = AccessoryState::Error;
      } else if (faulted_) {
        recordFailureIfEmpty(HapticFailKind::FaultFlag, HapticFailStage::Probe, kRegIrqEvent1,
                             0x00u, 0xFFu, events_);
        configured_ = false;
        state_ = AccessoryState::Error;
      }
    }
  }

  bool triggerPulse(uint32_t nowMs,
                    road_chase::I2cBus& bus,
                    uint8_t drive = kFeedbackDriveLow,
                    uint32_t durationMs = kDefaultFeedbackMs) {
    if (mode_ == HapticMode::Off || !idVerified_ || !configured_) return false;
    if (pulseActive_ || stopPending_ || faulted_) return false;
    if (hasStopped_ && uint32_t(nowMs - lastStoppedMs_) < kCooldownMs) return false;

    RtwmWaveformSpec spec{};
    if (!encodeOneShotWaveform(drive, durationMs, spec)) return false;

    clearFailure();
    if (!readStatus(bus, HapticFailStage::PulsePreCheck) || faulted_ ||
        (opMode_ & 0x07u) != kModeInactive || driveReadback_ != 0u) {
      if (failKind_ == HapticFailKind::None) {
        if (faulted_) {
          recordFailure(HapticFailKind::FaultFlag, HapticFailStage::PulsePreCheck, kRegIrqEvent1,
                        0x00u, 0xFFu, events_);
        } else if (driveReadback_ != 0u) {
          recordFailure(HapticFailKind::Mismatch, HapticFailStage::PulsePreCheck, kRegTopCtl2,
                        0x00u, 0xFFu, driveReadback_);
        } else {
          recordFailure(HapticFailKind::Mismatch, HapticFailStage::PulsePreCheck, kRegTopCtl1,
                        kModeInactive, 0x07u, opMode_);
        }
      }
      configured_ = false;
      return false;
    }

    if (!ensureWaveformProgrammed(bus, spec)) {
      ++errors_;
      configured_ = false;
      waveformLoaded_ = false;
      forceStop(nowMs, bus);
      return false;
    }

    // Clear stale IRQ flags before arming RTWM sequence.
    (void)writeReg(bus, kRegIrqEvent1, 0xFFu);
    (void)writeReg(bus, kRegIrqWarnDiag, 0xFFu);
    (void)writeReg(bus, kRegIrqSeqDiag, 0xE0u);

    // Per DA7280 Rev 3.2 Section 5.6.5.4 (Fig 15, p.32): set OPERATION_MODE = 3 (RTWM),
    // verify PS_SEQ_ID = 0 & PS_SEQ_LOOP = 0 & TOP_CTL2 = 0, then trigger SEQ_START = 1.
    if (!updateBitsVerify(bus, kRegSeqCtl1, 0x07u, kCfgSeqCtl1, HapticFailStage::PulseArm) ||
        !writeVerify(bus, kRegSeqCtl2, kCfgSeqCtl2, 0xFFu, HapticFailStage::PulseArm) ||
        !writeRegChecked(bus, kRegTopCtl2, 0x00u, HapticFailStage::PulseArm) ||
        !writeRegChecked(bus, kRegTopCtl1, kModeRtwm, HapticFailStage::PulseArm) ||
        !writeRegChecked(bus, kRegTopCtl1, uint8_t(kModeRtwm | kSeqStartBit),
                         HapticFailStage::PulseArm) ||
        !readStatus(bus, HapticFailStage::PulseArm) || faulted_ || driveReadback_ != 0u ||
        (opMode_ & 0x07u) != kModeRtwm) {
      if (failKind_ == HapticFailKind::None) {
        if (faulted_) {
          recordFailure(HapticFailKind::FaultFlag, HapticFailStage::PulseArm, kRegIrqEvent1,
                        0x00u, 0xFFu, events_);
        } else if (driveReadback_ != 0u) {
          recordFailure(HapticFailKind::Mismatch, HapticFailStage::PulseArm, kRegTopCtl2,
                        0x00u, 0xFFu, driveReadback_);
        } else {
          recordFailure(HapticFailKind::Mismatch, HapticFailStage::PulseArm, kRegTopCtl1,
                        kModeRtwm, 0x07u, opMode_);
        }
      }
      ++errors_;
      configured_ = false;
      forceStop(nowMs, bus);
      return false;
    }

    clearFailure();
    commandedDrive_ = drive;
    loadedSpec_ = spec;
    waveformLoaded_ = true;
    pulseActive_ = true;
    pulseStartMs_ = nowMs;
    pulseDurationMs_ = spec.actualDurationMs;
    lastFaultCheckMs_ = nowMs;
    ++pulses_;
    return true;
  }

  // Suppresses IMU tilt transitions during vibration + bounded post-stop settle without
  // blocking motionless tilt indefinitely.
  bool vibrationMaskActive(uint32_t nowMs) const {
    if (pulseActive_ || stopPending_) return true;
    return hasStopped_ && uint32_t(nowMs - lastStoppedMs_) < kVibrationSettleMs;
  }

  bool canStartCooldown(uint32_t nowMs) const {
    return !pulseActive_ && !stopPending_ &&
           (!hasStopped_ || uint32_t(nowMs - lastStoppedMs_) >= kCooldownMs);
  }

  Status status() const {
    Status s{};
    s.state = state_;
    s.mode = mode_;
    s.addr = addr_;
    s.seenId = seenId_;
    s.idVerified = idVerified_;
    s.statusValid = statusValid_;
    s.configured = configured_;
    s.waveformVerified = waveformLoaded_;
    s.pulseActive = pulseActive_;
    s.stopPending = stopPending_;
    s.faulted = faulted_;
    s.commandedDrive = commandedDrive_;
    s.events = events_;
    s.warnDiag = warnDiag_;
    s.seqDiag = seqDiag_;
    s.irqStatus = irqStatus_;
    s.opMode = opMode_;
    s.encodedDurationMs = loadedSpec_.actualDurationMs;
    s.encodedPctX10 = loadedSpec_.effectivePctX10;
    s.pulses = pulses_;
    s.errors = errors_;
    s.failKind = failKind_;
    s.failStage = failStage_;
    s.failReg = failReg_;
    s.failExpected = failExpected_;
    s.failMask = failMask_;
    s.failActual = failActual_;
    return s;
  }

 private:
  HapticMode mode_ = HapticMode::Off;
  bool configRequested_ = false;
  AccessoryState state_ = AccessoryState::Uninitialized;
  uint8_t addr_ = 0;
  uint8_t seenId_ = 0;
  bool idVerified_ = false;
  bool statusValid_ = false;
  bool configured_ = false;
  bool waveformLoaded_ = false;
  RtwmWaveformSpec loadedSpec_{};
  bool pulseActive_ = false;
  bool stopPending_ = false;
  bool faulted_ = false;
  bool hasStopped_ = false;
  uint8_t commandedDrive_ = 0;
  uint8_t events_ = 0;
  uint8_t warnDiag_ = 0;
  uint8_t seqDiag_ = 0;
  uint8_t irqStatus_ = 0;
  uint8_t opMode_ = 0;
  uint8_t driveReadback_ = 0;
  uint32_t pulses_ = 0;
  uint32_t errors_ = 0;
  bool hasProbed_ = false;
  uint32_t lastProbeMs_ = 0;
  bool hasConfigAttempted_ = false;
  uint32_t lastConfigAttemptMs_ = 0;
  uint32_t lastFaultCheckMs_ = 0;
  uint32_t pulseStartMs_ = 0;
  uint32_t pulseDurationMs_ = 0;
  uint32_t lastStopTryMs_ = 0;
  uint32_t lastStoppedMs_ = 0;
  HapticFailKind failKind_ = HapticFailKind::None;
  HapticFailStage failStage_ = HapticFailStage::None;
  uint8_t failReg_ = 0;
  uint8_t failExpected_ = 0;
  uint8_t failMask_ = 0;
  uint8_t failActual_ = 0;

  void clearFailure() {
    failKind_ = HapticFailKind::None;
    failStage_ = HapticFailStage::None;
    failReg_ = 0;
    failExpected_ = 0;
    failMask_ = 0;
    failActual_ = 0;
  }

  void recordFailure(HapticFailKind kind,
                     HapticFailStage stage,
                     uint8_t reg,
                     uint8_t expected,
                     uint8_t mask,
                     uint8_t actual) {
    failKind_ = kind;
    failStage_ = stage;
    failReg_ = reg;
    failExpected_ = expected;
    failMask_ = mask;
    failActual_ = actual;
  }

  void recordFailureIfEmpty(HapticFailKind kind,
                            HapticFailStage stage,
                            uint8_t reg,
                            uint8_t expected,
                            uint8_t mask,
                            uint8_t actual) {
    if (failKind_ == HapticFailKind::None) {
      recordFailure(kind, stage, reg, expected, mask, actual);
    }
  }

  static bool readReg(road_chase::I2cBus& bus, uint8_t reg, uint8_t& val) {
    return bus.writeRead(kAddr, &reg, 1, &val, 1, 0);
  }

  static bool writeReg(road_chase::I2cBus& bus, uint8_t reg, uint8_t val) {
    const uint8_t buf[2] = {reg, val};
    return bus.write(kAddr, buf, sizeof(buf));
  }

  bool readRegChecked(road_chase::I2cBus& bus, uint8_t reg, uint8_t& val, HapticFailStage stage) {
    if (!readReg(bus, reg, val)) {
      recordFailureIfEmpty(HapticFailKind::BusRead, stage, reg, 0x00u, 0xFFu, 0x00u);
      return false;
    }
    return true;
  }

  bool writeRegChecked(road_chase::I2cBus& bus, uint8_t reg, uint8_t val, HapticFailStage stage) {
    if (!writeReg(bus, reg, val)) {
      recordFailureIfEmpty(HapticFailKind::BusWrite, stage, reg, val, 0xFFu, 0x00u);
      return false;
    }
    return true;
  }

  bool writeVerify(road_chase::I2cBus& bus,
                   uint8_t reg,
                   uint8_t val,
                   uint8_t mask,
                   HapticFailStage stage) {
    if (!writeReg(bus, reg, val)) {
      recordFailureIfEmpty(HapticFailKind::BusWrite, stage, reg, uint8_t(val & mask), mask, 0x00u);
      return false;
    }
    uint8_t rb = 0;
    if (!readReg(bus, reg, rb)) {
      recordFailureIfEmpty(HapticFailKind::BusRead, stage, reg, uint8_t(val & mask), mask, 0x00u);
      return false;
    }
    if ((rb & mask) != (val & mask)) {
      recordFailureIfEmpty(HapticFailKind::Mismatch, stage, reg, uint8_t(val & mask), mask, rb);
      return false;
    }
    return true;
  }

  // Preserves reserved/unowned register bits (e.g. SEQ_CTL1 bit3 reset=1) while verifying
  // the caller-owned bits against expected masked value.
  bool updateBitsVerify(road_chase::I2cBus& bus,
                        uint8_t reg,
                        uint8_t mask,
                        uint8_t val,
                        HapticFailStage stage) {
    uint8_t cur = 0;
    if (!readReg(bus, reg, cur)) {
      recordFailureIfEmpty(HapticFailKind::BusRead, stage, reg, uint8_t(val & mask), mask, 0x00u);
      return false;
    }
    const uint8_t next = uint8_t((cur & uint8_t(~mask)) | (val & mask));
    return writeVerify(bus, reg, next, mask, stage);
  }

  bool readStatus(road_chase::I2cBus& bus, HapticFailStage stage = HapticFailStage::Probe) {
    uint8_t chip = 0;
    uint8_t ev = 0;
    uint8_t wd = 0;
    uint8_t sd = 0;
    uint8_t st1 = 0;
    uint8_t ctl1 = 0;
    uint8_t ctl2 = 0;
    if (!readRegChecked(bus, kRegChipRev, chip, stage)) {
      statusValid_ = false;
      return false;
    }
    seenId_ = chip;
    if (chip != kExpectedChipRev) {
      recordFailureIfEmpty(HapticFailKind::Mismatch, stage, kRegChipRev, kExpectedChipRev, 0xFFu, chip);
      idVerified_ = false;
      statusValid_ = false;
      configured_ = false;
      state_ = AccessoryState::WrongChip;
      return false;
    }
    if (!readRegChecked(bus, kRegIrqEvent1, ev, stage) ||
        !readRegChecked(bus, kRegIrqWarnDiag, wd, stage) ||
        !readRegChecked(bus, kRegIrqSeqDiag, sd, stage) ||
        !readRegChecked(bus, kRegIrqStatus1, st1, stage) ||
        !readRegChecked(bus, kRegTopCtl1, ctl1, stage) ||
        !readRegChecked(bus, kRegTopCtl2, ctl2, stage)) {
      statusValid_ = false;
      return false;
    }
    events_ = ev;
    warnDiag_ = wd;
    seqDiag_ = sd;
    irqStatus_ = st1;
    opMode_ = ctl1;
    driveReadback_ = ctl2;
    faulted_ = isCriticalFault(ev, wd, sd);
    statusValid_ = true;
    return true;
  }

  // Boot / Off discovery: zero register writes. Partial read failures after valid ID report honestly.
  void passiveProbe(road_chase::I2cBus& bus) {
    uint8_t chip = 0;
    if (!readReg(bus, kRegChipRev, chip)) {
      addr_ = 0;
      seenId_ = 0;
      idVerified_ = false;
      statusValid_ = false;
      configured_ = false;
      state_ = AccessoryState::Absent;
      return;
    }
    addr_ = kAddr;
    seenId_ = chip;
    if (chip != kExpectedChipRev) {
      recordFailureIfEmpty(HapticFailKind::Mismatch, HapticFailStage::Probe, kRegChipRev,
                           kExpectedChipRev, 0xFFu, chip);
      idVerified_ = false;
      statusValid_ = false;
      configured_ = false;
      state_ = AccessoryState::WrongChip;
      return;
    }
    idVerified_ = true;
    if (!readStatus(bus, HapticFailStage::Probe)) {
      ++errors_;
      configured_ = false;
      state_ = AccessoryState::Error;
      return;
    }
    state_ = faulted_ ? AccessoryState::Error
                      : (configured_ ? AccessoryState::Configured : AccessoryState::Discovered);
  }

  bool ensureWaveformProgrammed(road_chase::I2cBus& bus, const RtwmWaveformSpec& spec) {
    if (waveformLoaded_ &&
        loadedSpec_.byteLen == spec.byteLen &&
        std::equal(loadedSpec_.memBytes, loadedSpec_.memBytes + spec.byteLen, spec.memBytes)) {
      return true;
    }
    if (spec.byteLen == 0u || spec.byteLen > kSnpMemCapacity) {
      recordFailureIfEmpty(HapticFailKind::InvalidState, HapticFailStage::MemBase, kRegMemCtl1,
                           kRegSnpMemBase, 0xFFu, uint8_t(spec.byteLen));
      return false;
    }
    // Per Dialog da7280.c da7280_init (STANDBY_EN=1 while keeping OPERATION_MODE=0 Inactive,
    // SEQ_START=0, OVERRIDE_VAL=0) + Datasheet Section 5.6.4 steps 1..5:
    // Enter Inactive STANDBY -> unlock WAV_MEM_LOCK=1 -> read MEM_CTL1 -> upload & verify
    // SNP_MEM -> lock WAV_MEM_LOCK=0 -> return to low-power Inactive IDLE (STANDBY_EN=0).
    if (!updateBitsVerify(bus, kRegTopCtl1, kTopCtl1CtrlMask, kStandbyEnBit,
                          HapticFailStage::MemStandby)) {
      return false;
    }
    bus.delayUs(kStandbySettleUs);
    if (!updateBitsVerify(bus, kRegMemCtl2, 0x80u, kMemUnlockVal, HapticFailStage::MemUnlock)) {
      (void)updateBitsVerify(bus, kRegTopCtl1, kTopCtl1CtrlMask, kModeInactive,
                             HapticFailStage::MemIdle);
      return false;
    }
    uint8_t baseAddr = 0u;
    if (!readRegChecked(bus, kRegMemCtl1, baseAddr, HapticFailStage::MemBase)) {
      (void)updateBitsVerify(bus, kRegMemCtl2, 0x80u, 0x00u, HapticFailStage::MemLock);
      (void)updateBitsVerify(bus, kRegTopCtl1, kTopCtl1CtrlMask, kModeInactive,
                             HapticFailStage::MemIdle);
      return false;
    }
    if (baseAddr != kRegSnpMemBase) {
      recordFailureIfEmpty(HapticFailKind::Mismatch, HapticFailStage::MemBase, kRegMemCtl1,
                           kRegSnpMemBase, 0xFFu, baseAddr);
      (void)updateBitsVerify(bus, kRegMemCtl2, 0x80u, 0x00u, HapticFailStage::MemLock);
      (void)updateBitsVerify(bus, kRegTopCtl1, kTopCtl1CtrlMask, kModeInactive,
                             HapticFailStage::MemIdle);
      return false;
    }
    bool ok = true;
    for (size_t i = 0; i < spec.byteLen; ++i) {
      if (!writeVerify(bus, uint8_t(baseAddr + i), spec.memBytes[i], 0xFFu,
                       HapticFailStage::MemWrite)) {
        ok = false;
        break;
      }
    }
    // Always re-lock WAV_MEM_LOCK = 0 and return to Inactive IDLE (STANDBY_EN = 0).
    if (!updateBitsVerify(bus, kRegMemCtl2, 0x80u, 0x00u, HapticFailStage::MemLock)) {
      ok = false;
    }
    if (!updateBitsVerify(bus, kRegTopCtl1, kTopCtl1CtrlMask, kModeInactive,
                          HapticFailStage::MemIdle)) {
      ok = false;
    }
    return ok;
  }

  bool configureQualifiedLra(road_chase::I2cBus& bus) {
    clearFailure();
    if (!idVerified_ || seenId_ != kExpectedChipRev || !validLraTopCfg1(kCfgTopCfg1Lra)) {
      recordFailure(HapticFailKind::InvalidState, HapticFailStage::ConfigCtl, kRegChipRev,
                    kExpectedChipRev, 0xFFu, seenId_);
      return false;
    }
    RtwmWaveformSpec defaultSpec{};
    if (!encodeOneShotWaveform(kFeedbackDriveLow, kDefaultFeedbackMs, defaultSpec)) {
      recordFailure(HapticFailKind::InvalidState, HapticFailStage::ConfigSeq, kRegSeqCtl1, 0u,
                    0u, 0u);
      return false;
    }
    const bool cfgOk =
        writeVerify(bus, kRegTopCtl2, 0x00u, 0xFFu, HapticFailStage::ConfigCtl) &&
        updateBitsVerify(bus, kRegTopCtl1, kTopCtl1CtrlMask, kStandbyEnBit,
                         HapticFailStage::ConfigCtl) &&
        ([&]() {
          bus.delayUs(kStandbySettleUs);
          return true;
        }()) &&
        writeVerify(bus, kRegFrqLraPerH, kCfgFrqPerH, 0xFFu, HapticFailStage::ConfigAct) &&
        updateBitsVerify(bus, kRegFrqLraPerL, 0x7Fu, kCfgFrqPerL, HapticFailStage::ConfigAct) &&
        writeVerify(bus, kRegActuator1, kCfgNomVoltReg, 0xFFu, HapticFailStage::ConfigAct) &&
        writeVerify(bus, kRegActuator2, kCfgAbsVoltReg, 0xFFu, HapticFailStage::ConfigAct) &&
        updateBitsVerify(bus, kRegActuator3, 0x1Fu, kCfgImaxReg, HapticFailStage::ConfigAct) &&
        writeVerify(bus, kRegCalibV2iH, kCfgV2iH, 0xFFu, HapticFailStage::ConfigAct) &&
        writeVerify(bus, kRegCalibV2iL, kCfgV2iL, 0xFFu, HapticFailStage::ConfigAct) &&
        updateBitsVerify(bus, kRegTopCfg1, 0xBFu, kCfgTopCfg1Lra, HapticFailStage::ConfigAct) &&
        updateBitsVerify(bus, kRegTopCfg2, 0x1Fu, kCfgTopCfg2Unsigned, HapticFailStage::ConfigSeq) &&
        updateBitsVerify(bus, kRegSeqCtl1, 0x07u, kCfgSeqCtl1, HapticFailStage::ConfigSeq) &&
        writeVerify(bus, kRegSeqCtl2, kCfgSeqCtl2, 0xFFu, HapticFailStage::ConfigSeq) &&
        ensureWaveformProgrammed(bus, defaultSpec);
    if (!cfgOk) {
      // Safe non-driving cleanup without erasing first failure record.
      (void)writeReg(bus, kRegTopCtl2, 0x00u);
      (void)writeReg(bus, kRegTopCtl1, kModeInactive);
      (void)readStatus(bus, failStage_ == HapticFailStage::None ? HapticFailStage::ConfigStatus
                                                               : failStage_);
      ++errors_;
      configured_ = false;
      waveformLoaded_ = false;
      state_ = AccessoryState::Error;
      return false;
    }
    // Clear latched POR / stale event flags after inactive verification.
    (void)writeReg(bus, kRegIrqEvent1, 0xFFu);
    (void)writeReg(bus, kRegIrqWarnDiag, 0xFFu);
    (void)writeReg(bus, kRegIrqSeqDiag, 0xE0u);

    commandedDrive_ = 0;
    loadedSpec_ = defaultSpec;
    waveformLoaded_ = true;
    if (!readStatus(bus, HapticFailStage::ConfigStatus) || faulted_ || driveReadback_ != 0u ||
        (opMode_ & kTopCtl1CtrlMask) != kModeInactive) {
      if (failKind_ == HapticFailKind::None) {
        if (faulted_) {
          recordFailure(HapticFailKind::FaultFlag, HapticFailStage::ConfigStatus, kRegIrqEvent1,
                        0x00u, 0xFFu, events_);
        } else if (driveReadback_ != 0u) {
          recordFailure(HapticFailKind::Mismatch, HapticFailStage::ConfigStatus, kRegTopCtl2,
                        0x00u, 0xFFu, driveReadback_);
        } else {
          recordFailure(HapticFailKind::Mismatch, HapticFailStage::ConfigStatus, kRegTopCtl1,
                        kModeInactive, kTopCtl1CtrlMask, opMode_);
        }
      }
      ++errors_;
      configured_ = false;
      state_ = faulted_ ? AccessoryState::Error : AccessoryState::Discovered;
      return false;
    }
    clearFailure();
    configured_ = true;
    state_ = AccessoryState::Configured;
    return true;
  }

  void forceStop(uint32_t nowMs, road_chase::I2cBus& bus) {
    pulseActive_ = false;
    lastStopTryMs_ = nowMs;
    const bool w1 = writeRegChecked(bus, kRegTopCtl2, 0x00u, HapticFailStage::Stop);
    const bool w2 = writeRegChecked(bus, kRegTopCtl1, kModeInactive, HapticFailStage::Stop);
    const bool rs = readStatus(bus, HapticFailStage::Stop);
    if (rs && (events_ & kIrqSeqDoneBit) != 0u) {
      (void)writeReg(bus, kRegIrqEvent1, kIrqSeqDoneBit);
      events_ &= uint8_t(~kIrqSeqDoneBit);
    }
    const bool confirmed = w1 && w2 && rs && (driveReadback_ == 0u) &&
                           ((opMode_ & 0x07u) == kModeInactive) &&
                           ((opMode_ & kSeqStartBit) == 0u);
    if (confirmed) {
      stopPending_ = false;
      commandedDrive_ = 0;
      hasStopped_ = true;
      lastStoppedMs_ = nowMs;
      if (faulted_) {
        recordFailureIfEmpty(HapticFailKind::FaultFlag, HapticFailStage::Stop, kRegIrqEvent1,
                             0x00u, 0xFFu, events_);
        configured_ = false;
        state_ = AccessoryState::Error;
      } else {
        state_ = configured_ ? AccessoryState::Configured : AccessoryState::Discovered;
      }
    } else {
      if (failKind_ == HapticFailKind::None && rs) {
        if (driveReadback_ != 0u) {
          recordFailure(HapticFailKind::Mismatch, HapticFailStage::Stop, kRegTopCtl2, 0x00u,
                        0xFFu, driveReadback_);
        } else {
          recordFailure(HapticFailKind::Mismatch, HapticFailStage::Stop, kRegTopCtl1,
                        kModeInactive, 0x17u, opMode_);
        }
      }
      ++errors_;
      stopPending_ = true;
      configured_ = false;
      state_ = AccessoryState::Error;
    }
  }
};

}  // namespace rlcd_suite
