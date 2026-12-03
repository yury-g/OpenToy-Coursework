// SPDX-License-Identifier: MIT
#include "../firmware/RlcdSuite/SuiteAccessories.h"
#include "../firmware/RlcdSuite/SuiteBattery.h"
#include "../firmware/RlcdSuite/SuiteBoschBmp3.h"
#include "../firmware/RlcdSuite/SuiteDa7280Haptic.h"
#include "../firmware/RlcdSuite/SuiteLsm6dsImu.h"
#include "../firmware/RlcdSuite/SuiteMetadata.h"
#include "../firmware/RlcdSuite/SuiteRouter.h"
#include "../firmware/RlcdSuite/SuiteSerialCmd.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {
using namespace rlcd_suite;
using namespace road_chase;

class AccessoryMockBus final : public I2cBus {
 public:
  bool stickOnline = true;
  uint16_t rawX = 512, rawY = 512;
  bool clickDown = false;
  bool padOnline = true;
  uint32_t padDownMask = 0;
  uint16_t padRawX = 512, padRawY = 512;

  bool imuPresent = false;
  uint8_t imuAddr = SuiteLsm6dsImu::kAddrPrimary;
  uint8_t imuWhoAmI = SuiteLsm6dsImu::kExpectedWhoAmI;
  uint8_t imuStatus = 0x07;  // XLDA | GDA | TDA
  bool imuNack = false;
  bool imuShortBurst = false;
  bool imuCorruptCfg = false;
  uint32_t imuWrites = 0;
  uint8_t imuRegs[256]{};
  int16_t imuRawTemp = 384;  // 25 + 384/256 = 26.5 C
  int16_t imuRawGx = 0, imuRawGy = 0, imuRawGz = 0;
  int16_t imuRawAx = 0, imuRawAy = 0, imuRawAz = 8197;  // ~1.000g @ 0.000122

  bool baroPresent = false;
  uint8_t baroAddr = SuiteBoschBmp3::kAddrPrimary;
  uint8_t baroChipId = SuiteBoschBmp3::kChipIdBmp390;
  uint8_t baroStatus = SuiteBoschBmp3::kStatusCmdRdy |
                       SuiteBoschBmp3::kStatusDrdyPress |
                       SuiteBoschBmp3::kStatusDrdyTemp;
  uint8_t baroErr = 0;
  bool baroNack = false;
  bool baroCorruptCfg = false;
  uint32_t baroWrites = 0;
  uint8_t baroRegs[256]{};
  uint8_t baroCalib[21]{};
  uint32_t baroUncompPress = 8345200u;
  uint32_t baroUncompTemp = 7854120u;

  bool hapticPresent = false;
  uint8_t hapticChipRev = SuiteDa7280Haptic::kExpectedChipRev;
  bool hapticNack = false;
  bool hapticPartialReadFail = false;
  bool hapticCorruptCfg = false;
  bool hapticCorruptMem = false;
  bool hapticIgnoreStop = false;
  bool hapticRequireStandbyForMem = true;
  uint8_t hapticMemCtl1Val = SuiteDa7280Haptic::kRegSnpMemBase;
  uint32_t hapticWrites = 0;
  uint32_t hapticDelayUsTotal = 0;
  uint8_t hapticRegs[256]{};
  std::vector<std::pair<uint8_t, uint8_t>> hapticWriteLog{};
  bool hwPlaying = false;
  uint32_t hwStartMs = 0;
  uint32_t hwDurationMs = 0;
  uint32_t hwNowMs = 0;

  AccessoryMockBus() {
    resetHardwareRegs();
    // Representative synthetic Bosch BMP3 NVM fixture.
    auto put16 = [&](size_t off, uint16_t v) {
      baroCalib[off] = uint8_t(v & 0xFFu);
      baroCalib[off + 1] = uint8_t((v >> 8) & 0xFFu);
    };
    put16(0, 27402u);                // par_t1
    put16(2, 18868u);                // par_t2
    baroCalib[4] = uint8_t(-10);     // par_t3
    put16(5, uint16_t(24000));       // par_p1
    put16(7, uint16_t(16384));       // par_p2
    baroCalib[9] = 0u;               // par_p3
    baroCalib[10] = 0u;              // par_p4
    put16(11, 5000u);                // par_p5
    put16(13, 1000u);                // par_p6
    baroCalib[15] = 0u;              // par_p7
    baroCalib[16] = 0u;              // par_p8
    put16(17, 0u);                   // par_p9
    baroCalib[19] = 0u;              // par_p10
    baroCalib[20] = 0u;              // par_p11
    baroUncompPress = 8345200u;
    baroUncompTemp = 8440000u;
  }

  void resetHardwareRegs() {
    std::memset(imuRegs, 0, sizeof(imuRegs));
    imuRegs[SuiteLsm6dsImu::kRegCtrl3C] = 0x04;
    std::memset(baroRegs, 0, sizeof(baroRegs));
    std::memset(hapticRegs, 0, sizeof(hapticRegs));
    // Reset defaults from DA7280 Rev 3.2 Table 19.
    hapticRegs[SuiteDa7280Haptic::kRegChipRev] = hapticChipRev;
    hapticRegs[0x08u] = 0x40u;  // CIF_I2C1
    hapticRegs[SuiteDa7280Haptic::kRegFrqLraPerH] = 0x21u;
    hapticRegs[SuiteDa7280Haptic::kRegFrqLraPerL] = 0x4Fu;
    hapticRegs[SuiteDa7280Haptic::kRegActuator1] = 0x5Au;
    hapticRegs[SuiteDa7280Haptic::kRegActuator2] = 0x78u;
    hapticRegs[SuiteDa7280Haptic::kRegActuator3] = 0x17u;
    hapticRegs[SuiteDa7280Haptic::kRegCalibV2iH] = 0x01u;
    hapticRegs[SuiteDa7280Haptic::kRegCalibV2iL] = 0x0Du;
    hapticRegs[SuiteDa7280Haptic::kRegTopCfg1] = 0x1Eu;
    hapticRegs[SuiteDa7280Haptic::kRegTopCfg2] = 0x01u;
    hapticRegs[SuiteDa7280Haptic::kRegSeqCtl1] = 0x08u;  // Reserved bit 3 = 1
    hapticRegs[SuiteDa7280Haptic::kRegMemCtl1] = hapticMemCtl1Val;
    hapticRegs[SuiteDa7280Haptic::kRegMemCtl2] = 0x80u;
    hapticWriteLog.clear();
    hapticDelayUsTotal = 0;
    hwPlaying = false;
    hwStartMs = 0;
    hwDurationMs = 0;
  }

  static uint8_t da7280WriteMask(uint8_t reg) {
    switch (reg) {
      case SuiteDa7280Haptic::kRegChipRev:
      case SuiteDa7280Haptic::kRegIrqStatus1:
      case SuiteDa7280Haptic::kRegMemCtl1:
        return 0x00u;  // Read-only!
      case 0x08u:
        return 0xC0u;
      case SuiteDa7280Haptic::kRegFrqLraPerL:
        return 0x7Fu;
      case SuiteDa7280Haptic::kRegActuator3:
        return 0x1Fu;
      case SuiteDa7280Haptic::kRegTopCfg1:
        return 0xBFu;  // Bit 6 is Reserved RO
      case SuiteDa7280Haptic::kRegTopCfg2:
      case SuiteDa7280Haptic::kRegTopCtl1:
        return 0x1Fu;
      case SuiteDa7280Haptic::kRegSeqCtl1:
        return 0x07u;  // Bits [7:3] Reserved RO (bit 3 stays 1)
      case SuiteDa7280Haptic::kRegMemCtl2:
        return 0x80u;  // Only WAV_MEM_LOCK bit 7 is RW
      default:
        return 0xFFu;
    }
  }

  void advanceClock(uint32_t nowMs) {
    hwNowMs = nowMs;
    if (hwPlaying && uint32_t(hwNowMs - hwStartMs) >= hwDurationMs) {
      hwPlaying = false;
      hapticRegs[SuiteDa7280Haptic::kRegTopCtl1] = SuiteDa7280Haptic::kModeInactive;
      hapticRegs[SuiteDa7280Haptic::kRegIrqEvent1] |= SuiteDa7280Haptic::kIrqSeqDoneBit;
      hapticRegs[SuiteDa7280Haptic::kRegIrqStatus1] |= SuiteDa7280Haptic::kStaPatDoneBit;
    }
  }

  void setImuAccelG(float axG, float ayG, float azG) {
    imuRawAx = int16_t(std::lround(axG / SuiteLsm6dsImu::kAccelScale4gPerLsb));
    imuRawAy = int16_t(std::lround(ayG / SuiteLsm6dsImu::kAccelScale4gPerLsb));
    imuRawAz = int16_t(std::lround(azG / SuiteLsm6dsImu::kAccelScale4gPerLsb));
  }

  bool startMockRtwmIfValid() {
    const uint8_t topCfg1 = hapticRegs[SuiteDa7280Haptic::kRegTopCfg1];
    const uint8_t topCfg2 = hapticRegs[SuiteDa7280Haptic::kRegTopCfg2];
    const uint8_t seqCtl1 = hapticRegs[SuiteDa7280Haptic::kRegSeqCtl1];
    const uint8_t seqCtl2 = hapticRegs[SuiteDa7280Haptic::kRegSeqCtl2];
    if (!SuiteDa7280Haptic::validLraTopCfg1(topCfg1) || (topCfg2 & 0x10u) != 0u) {
      hapticRegs[SuiteDa7280Haptic::kRegIrqEvent1] |= 0x20u;
      hapticRegs[SuiteDa7280Haptic::kRegIrqWarnDiag] |= 0x10u;
      hapticRegs[SuiteDa7280Haptic::kRegTopCtl1] = 0x00u;
      return false;
    }
    if ((seqCtl1 & 0x03u) != 0u || (seqCtl2 & 0xF0u) != 0u || (seqCtl2 & 0x0Fu) != 0u) {
      hapticRegs[SuiteDa7280Haptic::kRegIrqEvent1] |= 0x10u;
      hapticRegs[SuiteDa7280Haptic::kRegIrqSeqDiag] |= 0x80u;
      hapticRegs[SuiteDa7280Haptic::kRegTopCtl1] = 0x00u;
      return false;
    }
    const uint8_t* m = &hapticRegs[SuiteDa7280Haptic::kRegSnpMemBase];
    if (m[0] != 1u || m[1] != 1u || m[2] != 4u || (m[3] != 5u && m[3] != 6u)) {
      hapticRegs[SuiteDa7280Haptic::kRegIrqEvent1] |= 0x10u;
      hapticRegs[SuiteDa7280Haptic::kRegIrqSeqDiag] |= 0x40u;
      hapticRegs[SuiteDa7280Haptic::kRegTopCtl1] = 0x00u;
      return false;
    }
    const uint8_t pwl = m[4];
    const uint8_t f1 = m[5];
    if ((f1 & 0x80u) != 0u || (f1 & 0x07u) != 1u) {
      hapticRegs[SuiteDa7280Haptic::kRegIrqEvent1] |= 0x10u;
      hapticRegs[SuiteDa7280Haptic::kRegIrqSeqDiag] |= 0x40u;
      hapticRegs[SuiteDa7280Haptic::kRegTopCtl1] = 0x00u;
      return false;
    }
    uint8_t snpLoop = 0u;
    if (m[3] == 6u) {
      const uint8_t f2 = m[6];
      if ((f2 & 0x80u) == 0u || (f2 & 0x04u) != 0u) {
        hapticRegs[SuiteDa7280Haptic::kRegIrqEvent1] |= 0x10u;
        hapticRegs[SuiteDa7280Haptic::kRegIrqSeqDiag] |= 0x40u;
        hapticRegs[SuiteDa7280Haptic::kRegTopCtl1] = 0x00u;
        return false;
      }
      snpLoop = uint8_t((f2 >> 3) & 0x0Fu);
    }
    static constexpr uint32_t kTb0Us[4] = {5440u, 21760u, 43520u, 87040u};
    static constexpr uint32_t kTb1Us[4] = {1360u, 5440u, 21760u, 43520u};
    const uint8_t tbCode = uint8_t((f1 >> 3) & 0x03u);
    const uint8_t pwlTime = uint8_t((pwl >> 4) & 0x07u);
    const uint32_t tbUs = (seqCtl1 & 0x04u) ? kTb1Us[tbCode] : kTb0Us[tbCode];
    const uint32_t durUs = tbUs * uint32_t(pwlTime + 1u) * uint32_t(snpLoop + 1u);
    hwDurationMs = (durUs + 999u) / 1000u;
    hwStartMs = hwNowMs;
    hwPlaying = true;
    return true;
  }

  bool write(uint8_t addr, const uint8_t* data, size_t len) override {
    if (addr == kPadAddr) return padOnline;
    if (addr == imuAddr && imuPresent && !imuNack && len >= 2) {
      ++imuWrites;
      const uint8_t reg = data[0];
      const uint8_t val = data[1];
      if (reg == SuiteLsm6dsImu::kRegCtrl3C && (val & SuiteLsm6dsImu::kCtrl3CSwReset)) {
        std::memset(imuRegs, 0, sizeof(imuRegs));
        imuRegs[SuiteLsm6dsImu::kRegCtrl3C] = 0x04;
      } else {
        imuRegs[reg] = imuCorruptCfg ? uint8_t(val ^ 0xFFu) : val;
      }
      return true;
    }
    if (addr == baroAddr && baroPresent && !baroNack && len >= 2) {
      ++baroWrites;
      const uint8_t reg = data[0];
      const uint8_t val = data[1];
      if (reg == SuiteBoschBmp3::kRegCmd && val == SuiteBoschBmp3::kCmdSoftReset) {
        std::memset(baroRegs, 0, sizeof(baroRegs));
      } else {
        baroRegs[reg] = baroCorruptCfg ? uint8_t(val ^ 0xFFu) : val;
      }
      return true;
    }
    if (addr == SuiteDa7280Haptic::kAddr && hapticPresent && !hapticNack && len >= 2) {
      ++hapticWrites;
      const uint8_t reg = data[0];
      const uint8_t val = data[1];
      hapticWriteLog.push_back({reg, val});
      if (reg == SuiteDa7280Haptic::kRegTopCtl1 && val == SuiteDa7280Haptic::kModeInactive &&
          hapticIgnoreStop) {
        return false;
      }
      if (reg >= SuiteDa7280Haptic::kRegSnpMemBase &&
          reg < uint8_t(SuiteDa7280Haptic::kRegSnpMemBase + SuiteDa7280Haptic::kSnpMemCapacity)) {
        const bool unlocked = (hapticRegs[SuiteDa7280Haptic::kRegMemCtl2] & 0x80u) != 0u;
        const bool standbyOk =
            !hapticRequireStandbyForMem ||
            ((hapticRegs[SuiteDa7280Haptic::kRegTopCtl1] & SuiteDa7280Haptic::kStandbyEnBit) != 0u);
        if (!unlocked || !standbyOk) {
          return true;  // Hardware ignores writes while WAV_MEM_LOCK==0 or IDLE gates mem block
        }
        hapticRegs[reg] = hapticCorruptMem ? uint8_t(val ^ 0x5Au) : val;
        return true;
      }
      if (reg == SuiteDa7280Haptic::kRegIrqEvent1 || reg == SuiteDa7280Haptic::kRegIrqWarnDiag ||
          reg == SuiteDa7280Haptic::kRegIrqSeqDiag) {
        hapticRegs[reg] &= uint8_t(~val);
        if (reg == SuiteDa7280Haptic::kRegIrqEvent1 && (val & 0x20u) != 0u) {
          hapticRegs[SuiteDa7280Haptic::kRegIrqWarnDiag] = 0u;
        }
        if (reg == SuiteDa7280Haptic::kRegIrqEvent1 && (val & 0x10u) != 0u) {
          hapticRegs[SuiteDa7280Haptic::kRegIrqSeqDiag] = 0u;
        }
      } else {
        const uint8_t wmask = da7280WriteMask(reg);
        const uint8_t effective =
            (hapticCorruptCfg && reg == SuiteDa7280Haptic::kRegTopCfg1) ? uint8_t(val ^ 0x08u)
                                                                        : val;
        hapticRegs[reg] =
            uint8_t((hapticRegs[reg] & uint8_t(~wmask)) | (effective & wmask));
        if (reg == SuiteDa7280Haptic::kRegTopCtl1) {
          if ((val & 0x07u) == SuiteDa7280Haptic::kModeRtwm &&
              (val & SuiteDa7280Haptic::kSeqStartBit) != 0u) {
            startMockRtwmIfValid();
          } else if ((val & 0x07u) == SuiteDa7280Haptic::kModeInactive) {
            hwPlaying = false;
          }
        }
      }
      return true;
    }
    return false;
  }

  bool writeRead(uint8_t addr,
                 const uint8_t* tx,
                 size_t txLen,
                 uint8_t* rx,
                 size_t rxLen,
                 uint32_t) override {
    if (addr == kStickAddr && stickOnline && txLen == 1 && tx[0] == 0x00 && rxLen == 8) {
      rx[0] = kStickExpectedId;
      rx[1] = 2;
      rx[2] = 6;
      rx[3] = uint8_t((rawX << 6) >> 8);
      rx[4] = uint8_t((rawX << 6) & 0xC0);
      rx[5] = uint8_t((rawY << 6) >> 8);
      rx[6] = uint8_t((rawY << 6) & 0xC0);
      rx[7] = clickDown ? 0x00 : 0x01;
      return true;
    }
    if (addr == kPadAddr && padOnline && txLen == 2) {
      if (tx[0] == 0x00 && tx[1] == 0x02 && rxLen == 4) {
        rx[0] = uint8_t(kPadExpectedProduct >> 8);
        rx[1] = uint8_t(kPadExpectedProduct & 0xFF);
        rx[2] = 0x20;
        rx[3] = 0x26;
        return true;
      }
      if (tx[0] == 0x01 && tx[1] == 0x04 && rxLen == 4) {
        const uint32_t levels = ~padDownMask;
        rx[0] = uint8_t((levels >> 24) & 0xFF);
        rx[1] = uint8_t((levels >> 16) & 0xFF);
        rx[2] = uint8_t((levels >> 8) & 0xFF);
        rx[3] = uint8_t(levels & 0xFF);
        return true;
      }
      if (tx[0] == kSeesawAdcBase &&
          tx[1] == uint8_t(kSeesawAdcChannelOffset + kSeesawAdcPinX) && rxLen == 2) {
        rx[0] = uint8_t(padRawX >> 8);
        rx[1] = uint8_t(padRawX & 0xFF);
        return true;
      }
      if (tx[0] == kSeesawAdcBase &&
          tx[1] == uint8_t(kSeesawAdcChannelOffset + kSeesawAdcPinY) && rxLen == 2) {
        rx[0] = uint8_t(padRawY >> 8);
        rx[1] = uint8_t(padRawY & 0xFF);
        return true;
      }
    }

    if (addr == imuAddr && imuPresent && !imuNack && txLen == 1) {
      const uint8_t reg = tx[0];
      if (reg == SuiteLsm6dsImu::kRegWhoAmI && rxLen == 1) {
        rx[0] = imuWhoAmI;
        return true;
      }
      if (reg == SuiteLsm6dsImu::kRegStatus && rxLen == 1) {
        rx[0] = imuStatus;
        return true;
      }
      if (reg == SuiteLsm6dsImu::kRegOutTempL && rxLen == 14) {
        if (imuShortBurst) return false;
        auto putI16 = [&](size_t idx, int16_t v) {
          rx[idx] = uint8_t(uint16_t(v) & 0xFFu);
          rx[idx + 1] = uint8_t((uint16_t(v) >> 8) & 0xFFu);
        };
        putI16(0, imuRawTemp);
        putI16(2, imuRawGx);
        putI16(4, imuRawGy);
        putI16(6, imuRawGz);
        putI16(8, imuRawAx);
        putI16(10, imuRawAy);
        putI16(12, imuRawAz);
        return true;
      }
      if (rxLen == 1) {
        rx[0] = imuRegs[reg];
        return true;
      }
    }

    if (addr == baroAddr && baroPresent && !baroNack && txLen == 1) {
      const uint8_t reg = tx[0];
      if (reg == SuiteBoschBmp3::kRegChipId && rxLen == 1) {
        rx[0] = baroChipId;
        return true;
      }
      if (reg == SuiteBoschBmp3::kRegErr && rxLen == 2) {
        rx[0] = baroErr;
        rx[1] = baroStatus;
        return true;
      }
      if (reg == SuiteBoschBmp3::kRegStatus && rxLen == 1) {
        rx[0] = baroStatus;
        return true;
      }
      if (reg == SuiteBoschBmp3::kRegCalibData && rxLen == 21) {
        std::memcpy(rx, baroCalib, 21);
        return true;
      }
      if (reg == SuiteBoschBmp3::kRegData0 && rxLen == 6) {
        rx[0] = uint8_t(baroUncompPress & 0xFFu);
        rx[1] = uint8_t((baroUncompPress >> 8) & 0xFFu);
        rx[2] = uint8_t((baroUncompPress >> 16) & 0xFFu);
        rx[3] = uint8_t(baroUncompTemp & 0xFFu);
        rx[4] = uint8_t((baroUncompTemp >> 8) & 0xFFu);
        rx[5] = uint8_t((baroUncompTemp >> 16) & 0xFFu);
        return true;
      }
      if (rxLen == 1) {
        rx[0] = baroRegs[reg];
        return true;
      }
    }

    if (addr == SuiteDa7280Haptic::kAddr && hapticPresent && !hapticNack && txLen == 1 && rxLen == 1) {
      const uint8_t reg = tx[0];
      if (reg == SuiteDa7280Haptic::kRegChipRev) {
        rx[0] = hapticChipRev;
        return true;
      }
      if (hapticPartialReadFail) {
        return false;
      }
      if (reg >= SuiteDa7280Haptic::kRegSnpMemBase &&
          reg < uint8_t(SuiteDa7280Haptic::kRegSnpMemBase + SuiteDa7280Haptic::kSnpMemCapacity) &&
          hapticRequireStandbyForMem &&
          (hapticRegs[SuiteDa7280Haptic::kRegTopCtl1] & SuiteDa7280Haptic::kStandbyEnBit) == 0u) {
        rx[0] = 0x00u;  // Conservative fixture requires standby for SRAM access; not a measured chip power-state claim.
        return true;
      }
      if (reg == SuiteDa7280Haptic::kRegMemCtl1) {
        rx[0] = hapticMemCtl1Val;
        return true;
      }
      rx[0] = hapticRegs[reg];
      return true;
    }

    return false;
  }

  void delayUs(uint32_t us) override { hapticDelayUsTotal += us; }
};

void feedRestFrames(SuiteRouter& router,
                    RoadChaseControllers& ctrl,
                    AccessoryManager& acc,
                    AccessoryMockBus& bus,
                    uint32_t& nowMs,
                    int polls = 20) {
  for (int i = 0; i < polls; ++i) {
    nowMs += 10;
    bus.advanceClock(nowMs);
    StickSample stick{};
    PadEvents pad{};
    if (ctrl.poll(nowMs, bus, stick, pad)) {
      router.stepWithAccessories(nowMs, stick, pad, false, acc, bus);
    }
  }
}

void tapPad(SuiteRouter& router,
            RoadChaseControllers& ctrl,
            AccessoryManager& acc,
            AccessoryMockBus& bus,
            uint32_t& nowMs,
            uint32_t mask,
            uint32_t holdMs = 40) {
  bus.padDownMask = mask;
  for (uint32_t t = 0; t < holdMs; t += 10) {
    nowMs += 10;
    bus.advanceClock(nowMs);
    StickSample s{};
    PadEvents p{};
    if (ctrl.poll(nowMs, bus, s, p)) {
      router.stepWithAccessories(nowMs, s, p, false, acc, bus);
    }
  }
  bus.padDownMask = 0u;
  for (int i = 0; i < 4; ++i) {
    nowMs += 10;
    bus.advanceClock(nowMs);
    StickSample s{};
    PadEvents p{};
    if (ctrl.poll(nowMs, bus, s, p)) {
      router.stepWithAccessories(nowMs, s, p, false, acc, bus);
    }
  }
}

void testKnownWrongIdPassiveProbeAndPartialRead() {
  AccessoryMockBus bus;
  bus.imuPresent = true;
  bus.imuWhoAmI = 0x69;  // Original LSM6DS3 (NOT LSM6DS3TR-C 0x6A!)
  bus.baroPresent = true;
  bus.baroChipId = 0x58; // Unknown byte at reg 0
  bus.hapticPresent = true;
  bus.hapticChipRev = 0x99;

  SuiteLsm6dsImu imu;
  SuiteBoschBmp3 baro;
  SuiteDa7280Haptic hapt;
  imu.reset();
  baro.reset();
  hapt.reset();

  for (uint32_t t = 1000; t <= 1200; t += 10) {
    imu.poll(t, bus);
    baro.poll(t, bus);
    hapt.poll(t, bus);
  }
  assert(bus.imuWrites == 0);
  assert(bus.baroWrites == 0);
  assert(bus.hapticWrites == 0);
  assert(imu.status(1200).state == AccessoryState::WrongChip);
  assert(imu.status(1200).seenId == 0x69);
  assert(baro.status(1200).state == AccessoryState::WrongChip);
  assert(baro.status(1200).seenId == 0x58);
  assert(baro.status(1200).model == BaroModel::Unknown);
  assert(!baro.status(1200).configured);
  assert(hapt.status().state == AccessoryState::WrongChip);
  assert(hapt.status().seenId == 0x99);
  assert(!hapt.isIdVerified());
  assert(!hapt.isStatusValid());

  // Valid DA7280 ID 0xBA with partial status read failure while Off: ZERO writes,
  // idVerified == true, statusValid == false, errors > 0, and state MUST be Error (NOT Discovered)!
  bus.hapticChipRev = SuiteDa7280Haptic::kExpectedChipRev;
  bus.hapticPartialReadFail = true;
  hapt.reset();
  hapt.poll(1500, bus);
  assert(bus.hapticWrites == 0);
  assert(hapt.isIdVerified());
  assert(!hapt.isStatusValid());
  assert(hapt.status().errors > 0u);
  assert(hapt.status().state == AccessoryState::Error);

  // Recover full passive status read in default Off mode: ZERO writes, statusValid == true!
  bus.hapticPartialReadFail = false;
  hapt.reset();
  for (uint32_t t = 2000; t <= 4000; t += 10) {
    hapt.poll(t, bus);
  }
  assert(bus.hapticWrites == 0);
  assert(hapt.isIdVerified());
  assert(hapt.isStatusValid());
  assert(!hapt.isConfigured());
  assert(hapt.mode() == HapticMode::Off);
  assert(hapt.status().state == AccessoryState::Discovered);

  // Secondary addresses (IMU 0x6B, BMP388 0x50 @ 0x76).
  bus.imuAddr = SuiteLsm6dsImu::kAddrSecondary;
  bus.imuWhoAmI = SuiteLsm6dsImu::kExpectedWhoAmI;
  bus.baroAddr = SuiteBoschBmp3::kAddrSecondary;
  bus.baroChipId = SuiteBoschBmp3::kChipIdBmp388;
  imu.reset();
  baro.reset();
  for (uint32_t t = 5000; t <= 5300; t += 10) {
    imu.poll(t, bus);
    baro.poll(t, bus);
  }
  assert(imu.status(5300).state == AccessoryState::Live);
  assert(imu.status(5300).addr == 0x6B);
  assert(imu.sample().tempValid && std::fabs(imu.sample().tempC - 26.5f) < 0.05f);
  assert(baro.status(5300).state == AccessoryState::Live);
  assert(baro.status(5300).model == BaroModel::Bmp388);
  assert(baro.status(5300).addr == 0x76);

  std::puts("PASS wrong-ID zero-write, partial passive probe failure, and secondary addresses");
}

void testShortReadBackoffStaleReadbackFaultAndReconnect() {
  AccessoryMockBus bus;
  bus.imuPresent = true;
  bus.baroPresent = true;
  SuiteLsm6dsImu imu;
  SuiteBoschBmp3 baro;

  // Test IMU & Baro config readback failure handling first.
  bus.imuCorruptCfg = true;
  bus.baroCorruptCfg = true;
  imu.reset();
  baro.reset();
  for (uint32_t t = 100; t <= 300; t += 10) {
    imu.poll(t, bus);
    baro.poll(t, bus);
  }
  assert(!imu.status(300).configured);
  assert(imu.status(300).errors > 0u);
  assert(!baro.status(300).configured);
  assert(baro.status(300).errors > 0u);

  bus.imuCorruptCfg = false;
  bus.baroCorruptCfg = false;
  imu.reset();
  baro.reset();

  uint32_t now = 1000;
  for (int i = 0; i < 40; ++i) {
    now += 10;
    imu.poll(now, bus);
    baro.poll(now, bus);
  }
  assert(imu.isFresh(now));
  assert(baro.isFresh(now));

  // Inject short burst read failure on IMU -> immediate invalidation + backoff.
  bus.imuShortBurst = true;
  now += 20;
  imu.poll(now, bus);
  assert(!imu.isFresh(now));
  assert(!imu.sample().tempValid);
  assert(imu.status(now).errors == 1);
  assert(imu.status(now).state == AccessoryState::Error);

  const uint32_t writesBeforeBackoff = bus.imuWrites;
  for (int i = 0; i < 8; ++i) {
    now += 100;
    imu.poll(now, bus);
  }
  assert(bus.imuWrites == writesBeforeBackoff);

  // Restore healthy IMU -> reconnects cleanly after backoff elapses.
  bus.imuShortBurst = false;
  for (int i = 0; i < 30; ++i) {
    now += 20;
    imu.poll(now, bus);
  }
  assert(imu.isFresh(now));
  assert(imu.status(now).state == AccessoryState::Live);

  // Test <250 ms stale timeout on missing XLDA|GDA ready bits.
  bus.imuStatus = 0x00;
  const uint32_t lastOk = now;
  for (int i = 0; i < 30; ++i) {
    now += 10;
    imu.poll(now, bus);
  }
  assert(uint32_t(now - lastOk) >= 250u);
  assert(!imu.isFresh(now));
  assert(imu.status(now).state == AccessoryState::Stale);

  // uint32_t millis wraparound across BMP3 stale window.
  bus.baroStatus = SuiteBoschBmp3::kStatusCmdRdy;  // no DRDY
  uint32_t wrap = 0xFFFFFCE0u;
  baro.poll(wrap, bus);
  wrap += 2500u;  // wraps past 0
  baro.poll(wrap, bus);
  assert(!baro.isFresh(wrap));

  std::puts("PASS config readback faults, short read, backoff, stale <250ms, wrap, reconnect");
}

void testBoschBmp3Fixture() {
  AccessoryMockBus bus;
  SuiteBoschBmp3::QuantizedCalib q{};
  SuiteBoschBmp3::parseCalibration(bus.baroCalib, q);

  assert(std::fabs(q.parT1 - (27402.0 / 0.00390625)) < 1e-6);
  assert(std::fabs(q.parT2 - (18868.0 / 1073741824.0)) < 1e-12);
  assert(std::fabs(q.parT3 - (-10.0 / 281474976710656.0)) < 1e-20);

  const double tC = SuiteBoschBmp3::compensateTemperatureC(bus.baroUncompTemp, q);
  const double pPa = SuiteBoschBmp3::compensatePressurePa(bus.baroUncompPress, q);
  assert(std::isfinite(tC) && tC > 24.5 && tC < 25.5);
  assert(std::isfinite(pPa) && pPa > 90000.0 && pPa < 110000.0);

  SuiteBoschBmp3::QuantizedCalib zeroQ{};
  zeroQ.parT1 = 0.0;
  zeroQ.parT2 = -1.0;
  assert(SuiteBoschBmp3::compensateTemperatureC(100u, zeroQ) == -40.0);
  zeroQ.tLin = 0.0;
  zeroQ.parP5 = 100.0;
  assert(SuiteBoschBmp3::compensatePressurePa(0u, zeroQ) == 30000.0);
  std::puts("PASS Bosch BMP3 official calibration and compensation fixture");
}

void testSmoothAbsoluteEyesGazeHandoffAndRates() {
  AccessoryMockBus bus;
  bus.imuPresent = true;
  RoadChaseControllers ctrl;
  AccessoryManager acc;
  SuiteRouter router;
  acc.reset();

  uint32_t now = 1000;
  router.reset(now, 0x1234567u);
  feedRestFrames(router, ctrl, acc, bus, now, 30);

  char reply[SuiteRouter::kReplyCapacity]{};
  bool wantStatus = false;
  assert(router.applySerialCommand(now, serial_detail::parseLine("tilt on"), reply, sizeof(reply), wantStatus));
  assert(router.applySerialCommand(now, serial_detail::parseLine("app eyes1"), reply, sizeof(reply), wantStatus));
  bus.setImuAccelG(0.0f, 0.0f, 1.0f);
  feedRestFrames(router, ctrl, acc, bus, now, 15);
  assert(router.accessorySnapshot().tiltRefReady);

  // Measure target pupilX under pure Tilt (-0.35g right-tilt => negative pupilX or positive depending on axis).
  bus.setImuAccelG(-0.35f, 0.0f, 0.90f);
  feedRestFrames(router, ctrl, acc, bus, now, 25);
  const int targetTiltPupilX = router.eyes().pose().eye[0].pupilX;
  assert(std::abs(targetTiltPupilX) >= 55);

  // Now hold OPPOSITE physical stick X while keeping orthogonal Pad Y deflected.
  // RoadChase rawY = 900 -> stickVx < 0 -> opposite pupilX!
  bus.rawY = (targetTiltPupilX > 0) ? 1023u : 0u;
  bus.padRawY = 0u;  // Hold Pad Y independently!
  feedRestFrames(router, ctrl, acc, bus, now, 10);
  const int stickPupilX = router.eyes().pose().eye[0].pupilX;
  const int padPupilY = router.eyes().pose().eye[0].pupilY;
  assert((stickPupilX < 0 && targetTiltPupilX > 0) || (stickPupilX > 0 && targetTiltPupilX < 0));
  assert(std::abs(stickPupilX) >= 75);
  assert(std::abs(padPupilY) >= 60);
  assert(router.accessorySnapshot().ownerX == AxisOwner::Stick);
  assert(router.accessorySnapshot().ownerY == AxisOwner::Pad);

  // Deliberately RELEASE physical Stick X to neutral while Tilt X remains active & Pad Y remains held!
  bus.rawY = 512u;
  std::vector<int> traceX;
  traceX.push_back(stickPupilX);
  bool sawHold = false;
  bool sawTilt = false;
  for (int step = 0; step < 22; ++step) {
    feedRestFrames(router, ctrl, acc, bus, now, 2);  // 20 ms polls
    const auto& pose = router.eyes().pose().eye[0];
    traceX.push_back(pose.pupilX);
    // Orthogonal Y held by Pad MUST stay uninterrupted!
    assert(router.accessorySnapshot().ownerY == AxisOwner::Pad);
    assert(pose.pupilY == padPupilY);
    if (router.accessorySnapshot().ownerX == AxisOwner::Hold) sawHold = true;
    if (router.accessorySnapshot().ownerX == AxisOwner::Tilt) sawTilt = true;
  }
  assert(sawHold && sawTilt);
  // First step after release MUST NOT snap to center 0!
  assert(std::abs(traceX[1]) >= 55);
  // Every consecutive delta across release -> Hold -> Tilt takeover MUST be smoothly bounded!
  int maxStepDelta = 0;
  for (size_t i = 1; i < traceX.size(); ++i) {
    const int d = std::abs(traceX[i] - traceX[i - 1]);
    if (d > maxStepDelta) maxStepDelta = d;
  }
  assert(maxStepDelta <= 22);
  assert(std::abs(traceX.back() - targetTiltPupilX) <= 4);

  // Also test Pad release when physical Stick is offline: Pad release MUST also blend smoothly!
  bus.stickOnline = false;
  bus.padRawY = 512u;
  bus.padRawX = (targetTiltPupilX > 0) ? 1023u : 0u;
  feedRestFrames(router, ctrl, acc, bus, now, 10);
  const int padPreReleaseX = router.eyes().pose().eye[0].pupilX;
  assert(router.accessorySnapshot().ownerX == AxisOwner::Pad);
  bus.padRawX = 512u;
  int prevX = padPreReleaseX;
  int maxPadReleaseDelta = 0;
  for (int step = 0; step < 20; ++step) {
    feedRestFrames(router, ctrl, acc, bus, now, 2);
    const int px = router.eyes().pose().eye[0].pupilX;
    const int d = std::abs(px - prevX);
    if (d > maxPadReleaseDelta) maxPadReleaseDelta = d;
    prevX = px;
  }
  assert(maxPadReleaseDelta <= 22);
  assert(std::abs(prevX - targetTiltPupilX) <= 4);

  // Inject IMU stale/NACK while Eyes gaze was at targetTiltPupilX: gaze must glide smoothly to 0 without snap!
  bus.imuNack = true;
  prevX = router.eyes().pose().eye[0].pupilX;
  int maxStaleDelta = 0;
  for (int step = 0; step < 30; ++step) {
    feedRestFrames(router, ctrl, acc, bus, now, 2);
    const int px = router.eyes().pose().eye[0].pupilX;
    const int d = std::abs(px - prevX);
    if (d > maxStaleDelta) maxStaleDelta = d;
    prevX = px;
  }
  assert(maxStaleDelta <= 22);
  assert(!router.accessorySnapshot().tiltRefReady);
  assert(router.eyes().pose().eye[0].pupilX == 0);

  // Verify DITHER preserves neutral hold (ZERO speed/zoom drift on release) & stale IMU stops cleanly!
  bus.stickOnline = true;
  bus.imuNack = false;
  bus.setImuAccelG(0.0f, 0.0f, 1.0f);
  assert(router.applySerialCommand(now, serial_detail::parseLine("app dither"), reply, sizeof(reply), wantStatus));
  feedRestFrames(router, ctrl, acc, bus, now, 115);

  bus.rawY = 100u;  // Stick X changes Speed
  feedRestFrames(router, ctrl, acc, bus, now, 15);
  assert(router.accessorySnapshot().ownerX == AxisOwner::Stick);
  dither_gallery::GallerySnapshot dsBefore{};
  {
    uint32_t vms = 0;
    router.dither().takeSnapshot(now, true, dsBefore, vms);
  }
  bus.rawY = 512u;  // Release Stick X under Tilt X opposite direction
  bus.setImuAccelG(-0.35f, 0.0f, 0.90f);
  now += 20;
  bus.advanceClock(now);
  {
    StickSample s{};
    PadEvents p{};
    if (ctrl.poll(now, bus, s, p)) {
      router.stepWithAccessories(now, s, p, false, acc, bus);
    }
  }
  assert(router.accessorySnapshot().ownerX == AxisOwner::Hold);
  for (int i = 0; i < 8; ++i) {
    feedRestFrames(router, ctrl, acc, bus, now, 2);  // Still inside 250 ms hold
  }
  {
    dither_gallery::GallerySnapshot dsHold{};
    uint32_t vms = 0;
    router.dither().takeSnapshot(now, true, dsHold, vms);
    assert(dsHold.params[0] == dsBefore.params[0]);
    assert(std::fabs(dsHold.zoom - dsBefore.zoom) < 0.001f);
  }

  std::puts("PASS Eyes smooth per-axis gaze handoff and Dither neutral hold invariance");
}

void testTiltOrientationRecenterVibesAndMenuLock() {
  AccessoryMockBus bus;
  bus.imuPresent = true;
  RoadChaseControllers ctrl;
  AccessoryManager acc;
  SuiteRouter router;
  acc.reset();

  uint32_t now = 1000;
  router.reset(now, 0x1234567u);
  feedRestFrames(router, ctrl, acc, bus, now, 30);
  char reply[SuiteRouter::kReplyCapacity]{};
  bool wantStatus = false;
  router.applySerialCommand(now, serial_detail::parseLine("tilt on"), reply, sizeof(reply), wantStatus);
  feedRestFrames(router, ctrl, acc, bus, now, 15);
  assert(router.accessorySnapshot().tiltRefReady);

  // Menu lock + X modal open / B close
  tapPad(router, ctrl, acc, bus, now, 1u << kPinX);
  assert(router.sensorsModalOpen());
  tapPad(router, ctrl, acc, bus, now, 1u << kPinB);
  assert(!router.sensorsModalOpen());
  bus.setImuAccelG(-0.40f, -0.40f, 0.80f);
  feedRestFrames(router, ctrl, acc, bus, now, 15);
  assert(router.selectedSlot() == APP_ROADCHASE);

  // Recenter while tilted -> new neutral
  bus.setImuAccelG(-0.30f, 0.0f, 0.95f);
  feedRestFrames(router, ctrl, acc, bus, now, 10);
  router.applySerialCommand(now, serial_detail::parseLine("tilt recenter"), reply, sizeof(reply), wantStatus);
  feedRestFrames(router, ctrl, acc, bus, now, 15);
  assert(std::fabs(router.accessorySnapshot().tiltX) < 0.01f);

  // 90 deg rotation swaps axes cleanly
  bus.setImuAccelG(0.0f, 0.0f, 1.0f);
  router.applySerialCommand(now, serial_detail::parseLine("tilt orient 90"), reply, sizeof(reply), wantStatus);
  feedRestFrames(router, ctrl, acc, bus, now, 15);
  bus.setImuAccelG(0.0f, -0.35f, 0.90f);
  feedRestFrames(router, ctrl, acc, bus, now, 10);
  assert(std::fabs(router.accessorySnapshot().tiltX) > 0.3f);

  // Vibes Browse lock, Live continuous MIX, Lenticular MODE exclusion, and IMU stale freeze
  router.applySerialCommand(now, serial_detail::parseLine("tilt orient 0"), reply, sizeof(reply), wantStatus);
  bus.setImuAccelG(0.0f, 0.0f, 1.0f);
  feedRestFrames(router, ctrl, acc, bus, now, 15);
  router.applySerialCommand(now, serial_detail::parseLine("app vibes"), reply, sizeof(reply), wantStatus);
  router.applySerialCommand(now, serial_detail::parseLine("vibes scene lenticular"), reply, sizeof(reply), wantStatus);
  bus.setImuAccelG(-0.35f, -0.35f, 0.85f);
  feedRestFrames(router, ctrl, acc, bus, now, 20);
  assert(router.vibes().app().mode() == vibes_app::VibesMode::Browse);
  assert(router.accessorySnapshot().ownerX == AxisOwner::None);

  bus.setImuAccelG(0.0f, 0.0f, 1.0f);
  router.applySerialCommand(now, serial_detail::parseLine("vibes live"), reply, sizeof(reply), wantStatus);
  feedRestFrames(router, ctrl, acc, bus, now, 10);
  bus.setImuAccelG(-0.35f, -0.35f, 0.85f);
  const int mixBefore = router.vibes().app().paramValue(0);
  feedRestFrames(router, ctrl, acc, bus, now, 25);
  assert(router.vibes().app().paramValue(0) != mixBefore);

  // Sudden IMU NACK/stale must freeze Vibes param without unexpected change!
  const int mixAtStale = router.vibes().app().paramValue(0);
  bus.imuNack = true;
  for (int i = 0; i < 30; ++i) {
    feedRestFrames(router, ctrl, acc, bus, now, 2);
  }
  assert(router.vibes().app().paramValue(0) == mixAtStale);

  router.vibes().app().setSelectedParamIndex(2);
  const int modeBefore = router.vibes().app().paramValue(2);
  bus.imuNack = false;
  feedRestFrames(router, ctrl, acc, bus, now, 25);
  assert(router.vibes().app().paramValue(2) == modeBefore);
  assert(router.accessorySnapshot().ownerX == AxisOwner::None);

  std::puts("PASS tilt orientation, recenter, menu lock, Vibes exclusion, and stale freeze");
}

void testDa7280RequirementAndAutonomousRtwmPulse() {
  // Independent Renesas Rev 3.2 Section 5.6.3 / Table 36 requirement assertions:
  assert(!SuiteDa7280Haptic::validLraTopCfg1(0x16u));  // Old buggy value (ACCEL+RAPID without FREQ_TRACK)
  assert(SuiteDa7280Haptic::validLraTopCfg1(SuiteDa7280Haptic::kCfgTopCfg1Lra));  // 0x1E
  assert((SuiteDa7280Haptic::kCfgTopCfg1Lra & 0x08u) != 0u);  // FREQ_TRACK_EN == 1

  // Verify waveform encoder bounds across allowed & rejected inputs:
  SuiteDa7280Haptic::RtwmWaveformSpec sp{};
  assert(!SuiteDa7280Haptic::encodeOneShotWaveform(0u, 120u, sp));
  assert(!SuiteDa7280Haptic::encodeOneShotWaveform(41u, 120u, sp));
  assert(!SuiteDa7280Haptic::encodeOneShotWaveform(20u, 39u, sp));
  assert(!SuiteDa7280Haptic::encodeOneShotWaveform(20u, 251u, sp));
  for (uint8_t drv : {uint8_t(1), uint8_t(SuiteDa7280Haptic::kFeedbackDriveLow),
                      uint8_t(SuiteDa7280Haptic::kMaxSafeDrive)}) {
    for (uint32_t ms : {40u, 45u, 70u, 120u, 200u, 250u}) {
      assert(SuiteDa7280Haptic::encodeOneShotWaveform(drv, ms, sp));
      assert(sp.actualDurationMs <= std::min(ms, uint32_t(SuiteDa7280Haptic::kMaxPulseMs)));
      assert(sp.actualDurationUs <= 250000u);
      assert(sp.effectivePctX10 <= 320u);
      assert(sp.byteLen == 6u || sp.byteLen == 7u);
      assert(sp.memBytes[0] == 1u && sp.memBytes[1] == 1u && sp.memBytes[2] == 4u);
      assert(sp.memBytes[3] == sp.byteLen - 1u);
      assert((sp.memBytes[5] & 0x87u) == 0x01u);  // COMMAND_TYPE=0, SNP_ID_L=1
      if (sp.byteLen == 7u) {
        assert((sp.memBytes[6] & 0x87u) == 0x80u);  // COMMAND_TYPE=1, FREQ_CMD=0, no wideband
      }
    }
  }

  AccessoryMockBus bus;
  bus.imuPresent = true;
  bus.hapticPresent = true;

  // Config readback corruption on TOP_CFG1 -> fails config honestly & retains exact first-fail diag!
  {
    SuiteDa7280Haptic h;
    h.reset();
    bus.hapticCorruptCfg = true;
    h.setMode(HapticMode::Low, 1000u, &bus);
    h.poll(1010u, bus);
    assert(!h.isConfigured());
    assert(!bus.hwPlaying);
    assert(h.status().errors > 0u);
    assert(h.status().state == AccessoryState::Error);
    assert(h.status().failKind == HapticFailKind::Mismatch);
    assert(h.status().failStage == HapticFailStage::ConfigAct);
    assert(h.status().failReg == SuiteDa7280Haptic::kRegTopCfg1);
    assert(h.status().failExpected == 0x1Eu);
    assert(h.status().failMask == 0xBFu);
    assert(h.status().failActual == 0x16u);
    // Cleanup restore to Off MUST retain first-failure diag until next successful config/reset!
    h.setMode(HapticMode::Off, 1020u, &bus);
    h.poll(1600u, bus);
    assert(h.status().failKind == HapticFailKind::Mismatch);
    assert(h.status().failReg == SuiteDa7280Haptic::kRegTopCfg1);
    bus.hapticCorruptCfg = false;
  }

  // Waveform memory readback mismatch -> fails config cleanly, preserves exact reg 0x84 diag across Off!
  {
    SuiteDa7280Haptic h;
    h.reset();
    bus.hapticCorruptMem = true;
    h.setMode(HapticMode::Low, 1000u, &bus);
    h.poll(1010u, bus);
    assert(!h.isConfigured());
    assert(!h.isWaveformVerified());
    assert(!bus.hwPlaying);
    assert((bus.hapticRegs[SuiteDa7280Haptic::kRegTopCtl1] & 0x1Fu) == 0u);
    assert(h.status().errors > 0u);
    assert(h.status().failKind == HapticFailKind::Mismatch);
    assert(h.status().failStage == HapticFailStage::MemWrite);
    assert(h.status().failReg == SuiteDa7280Haptic::kRegSnpMemBase);
    assert(h.status().failExpected == 0x01u);
    assert(h.status().failActual == uint8_t(0x01u ^ 0x5Au));
    h.setMode(HapticMode::Off, 1020u, &bus);
    assert(h.status().failStage == HapticFailStage::MemWrite);
    bus.hapticCorruptMem = false;
  }

  // Wrong MEM_CTL1 base address -> MemBase mismatch recorded distinctly from bus read/write!
  {
    SuiteDa7280Haptic h;
    h.reset();
    bus.hapticMemCtl1Val = 0x90u;
    h.setMode(HapticMode::Low, 1000u, &bus);
    h.poll(1010u, bus);
    assert(!h.isConfigured());
    assert(h.status().failKind == HapticFailKind::Mismatch);
    assert(h.status().failStage == HapticFailStage::MemBase);
    assert(h.status().failReg == SuiteDa7280Haptic::kRegMemCtl1);
    assert(h.status().failExpected == SuiteDa7280Haptic::kRegSnpMemBase);
    assert(h.status().failActual == 0x90u);
    bus.hapticMemCtl1Val = SuiteDa7280Haptic::kRegSnpMemBase;
  }

  // BusRead vs BusWrite distinction on I2C partial failure / NACK after ID probe:
  {
    SuiteDa7280Haptic h;
    h.reset();
    bus.resetHardwareRegs();
    h.poll(1000u, bus);  // Passive probe succeeds
    assert(h.isIdVerified() && h.isStatusValid());
    bus.hapticPartialReadFail = true;
    h.setMode(HapticMode::Low, 1010u, &bus);
    h.poll(1020u, bus);
    assert(!h.isConfigured());
    assert(h.status().failKind == HapticFailKind::BusRead);
    assert(h.status().failStage == HapticFailStage::ConfigCtl);
    assert(h.status().failReg == SuiteDa7280Haptic::kRegTopCtl2);
    bus.hapticPartialReadFail = false;
    bus.hapticNack = true;
    h.setMode(HapticMode::Low, 2100u, &bus);
    h.poll(2110u, bus);
    assert(h.status().failKind == HapticFailKind::BusWrite);
    assert(h.status().failStage == HapticFailStage::ConfigCtl);
    assert(h.status().failReg == SuiteDa7280Haptic::kRegTopCtl2);
    bus.hapticNack = false;
  }

  // Realistic STANDBY_EN-required SRAM mock: old IDLE-only write would read back 0x00 at 0x84,
  // whereas 0.2.9 enters STANDBY_EN=1 (0x08) with settle delay, uploads/verifies SNP_MEM,
  // locks WAV_MEM_LOCK=0, preserves SEQ_CTL1 reserved bit3 (0x0C), returns to IDLE (0x00),
  // and NEVER writes nonzero TOP_CTL2 or nonzero OPERATION_MODE/SEQ_START during config!
  {
    bus.resetHardwareRegs();
    SuiteDa7280Haptic h;
    h.reset();
    h.poll(1000u, bus);
    bus.hapticWriteLog.clear();
    bus.hapticDelayUsTotal = 0;
    h.setMode(HapticMode::Low, 1010u, &bus);
    h.poll(1020u, bus);
    assert(h.isConfigured());
    assert(h.status().failKind == HapticFailKind::None);
    assert(bus.hapticDelayUsTotal >= SuiteDa7280Haptic::kStandbySettleUs);
    bool sawStandbyDuringConfig = false;
    for (const auto& wr : bus.hapticWriteLog) {
      if (wr.first == SuiteDa7280Haptic::kRegTopCtl2) {
        assert(wr.second == 0x00u);
      }
      if (wr.first == SuiteDa7280Haptic::kRegTopCtl1) {
        assert((wr.second & 0x17u) == 0x00u);  // NEVER non-Inactive / SEQ_START during config!
        if ((wr.second & SuiteDa7280Haptic::kStandbyEnBit) != 0u) {
          sawStandbyDuringConfig = true;
        }
      }
    }
    assert(sawStandbyDuringConfig);
    assert(bus.hapticRegs[SuiteDa7280Haptic::kRegTopCtl1] == 0x00u);  // Returned to IDLE
    assert(bus.hapticRegs[SuiteDa7280Haptic::kRegSeqCtl1] == 0x0Cu);  // Reserved bit 3 preserved!
    assert((bus.hapticRegs[SuiteDa7280Haptic::kRegMemCtl2] & 0x80u) == 0x00u);
    assert(!bus.hwPlaying);
  }

  bus.resetHardwareRegs();
  RoadChaseControllers ctrl;
  AccessoryManager acc;
  SuiteRouter router;
  acc.reset();

  uint32_t now = 1000;
  bus.advanceClock(now);
  router.reset(now, 0x1234567u);
  feedRestFrames(router, ctrl, acc, bus, now, 30);

  // Boot default Off -> haptic test rejected!
  char reply[SuiteRouter::kReplyCapacity]{};
  bool wantStatus = false;
  assert(!router.applySerialCommand(
      now, serial_detail::parseLine("haptic test 20 120"), reply, sizeof(reply), wantStatus));
  assert(std::string(reply).find("ERR haptic_off") != std::string::npos);

  // Opt-in Low mode -> qualifies Jinlong G1040003D + TOP_CFG1=0x1E + locked SNP_MEM!
  assert(router.applySerialCommand(
      now, serial_detail::parseLine("haptic mode low"), reply, sizeof(reply), wantStatus));
  feedRestFrames(router, ctrl, acc, bus, now, 10);
  const auto hs = router.accessorySnapshot().haptic;
  assert(hs.idVerified && hs.statusValid && hs.configured && hs.waveformVerified && !hs.faulted);
  assert(bus.hapticRegs[SuiteDa7280Haptic::kRegFrqLraPerH] == SuiteDa7280Haptic::kCfgFrqPerH);
  assert(bus.hapticRegs[SuiteDa7280Haptic::kRegFrqLraPerL] == SuiteDa7280Haptic::kCfgFrqPerL);
  assert(bus.hapticRegs[SuiteDa7280Haptic::kRegActuator1] == SuiteDa7280Haptic::kCfgNomVoltReg);
  assert(bus.hapticRegs[SuiteDa7280Haptic::kRegActuator2] == SuiteDa7280Haptic::kCfgAbsVoltReg);
  assert(bus.hapticRegs[SuiteDa7280Haptic::kRegActuator3] == SuiteDa7280Haptic::kCfgImaxReg);
  assert(bus.hapticRegs[SuiteDa7280Haptic::kRegCalibV2iH] == SuiteDa7280Haptic::kCfgV2iH);
  assert(bus.hapticRegs[SuiteDa7280Haptic::kRegCalibV2iL] == SuiteDa7280Haptic::kCfgV2iL);
  assert(bus.hapticRegs[SuiteDa7280Haptic::kRegTopCfg1] == 0x1Eu);
  assert(bus.hapticRegs[SuiteDa7280Haptic::kRegTopCfg2] == 0x01u);
  assert((bus.hapticRegs[SuiteDa7280Haptic::kRegMemCtl2] & 0x80u) == 0x00u);  // Locked!
  assert(bus.hapticRegs[SuiteDa7280Haptic::kRegSeqCtl1] == 0x0Cu);           // Reserved bit 3=1, SEQ_CONTINUE=0
  assert(bus.hapticRegs[SuiteDa7280Haptic::kRegSeqCtl2] == 0x00u);           // PS_SEQ_LOOP=0

  // Trigger RTWM pulse + verify DRO register TOP_CTL2 stays 0 and hardware starts bounded sequence:
  router.applySerialCommand(now, serial_detail::parseLine("tilt on"), reply, sizeof(reply), wantStatus);
  router.applySerialCommand(now, serial_detail::parseLine("app dither"), reply, sizeof(reply), wantStatus);
  feedRestFrames(router, ctrl, acc, bus, now, 15);
  assert(router.applySerialCommand(
      now, serial_detail::parseLine("haptic test 20 120"), reply, sizeof(reply), wantStatus));
  now += 10;
  bus.advanceClock(now);
  router.stepWithAccessories(now, StickSample{}, PadEvents{}, false, acc, bus);
  assert(router.accessorySnapshot().haptic.pulseActive);
  assert(bus.hwPlaying);
  assert(bus.hwDurationMs <= 120u);
  assert(bus.hapticRegs[SuiteDa7280Haptic::kRegTopCtl2] == 0u);  // NEVER DRO!
  assert(bus.hapticRegs[SuiteDa7280Haptic::kRegTopCtl1] ==
         (SuiteDa7280Haptic::kModeRtwm | SuiteDa7280Haptic::kSeqStartBit));
  assert((bus.hapticRegs[SuiteDa7280Haptic::kRegMemCtl2] & 0x80u) == 0x00u);

  // Vibration mask isolates accel during active + settle:
  bus.setImuAccelG(-0.35f, -0.35f, 0.90f);
  for (int i = 0; i < 6; ++i) {
    now += 10;
    bus.advanceClock(now);
    router.stepWithAccessories(now, StickSample{}, PadEvents{}, false, acc, bus);
    assert(router.accessorySnapshot().tiltVibMasked);
    assert(std::fabs(router.accessorySnapshot().tiltX) == 0.0f);
  }

  // HARD BOUNDED AUTONOMOUS TERMINATION TEST:
  // Freeze ALL host polling AND NACK I2C! Hardware must still stop autonomously <= 250 ms!
  bus.hapticNack = true;
  bus.advanceClock(now + 200u);  // zero calls to acc.poll or bus writes!
  assert(!bus.hwPlaying);
  assert((bus.hapticRegs[SuiteDa7280Haptic::kRegTopCtl1] & 0x07u) == 0u);
  assert((bus.hapticRegs[SuiteDa7280Haptic::kRegIrqEvent1] & SuiteDa7280Haptic::kIrqSeqDoneBit) != 0u);

  // Unblock I2C -> host stop cleans up cleanly and enters cooldown:
  bus.hapticNack = false;
  now += 200u;
  bus.advanceClock(now);
  router.stepWithAccessories(now, StickSample{}, PadEvents{}, false, acc, bus);
  assert(!router.accessorySnapshot().haptic.pulseActive);
  assert(!acc.triggerSparseFeedback(now + 10, &bus, 20, 120));

  // Wait past cooldown, trigger menu transition stop with stop failure -> observable stopPending/Error!
  bus.setImuAccelG(0.0f, 0.0f, 1.0f);
  feedRestFrames(router, ctrl, acc, bus, now, 50);
  assert(router.applySerialCommand(
      now, serial_detail::parseLine("haptic test 20 200"), reply, sizeof(reply), wantStatus));
  now += 10;
  bus.advanceClock(now);
  router.stepWithAccessories(now, StickSample{}, PadEvents{}, false, acc, bus);
  assert(router.accessorySnapshot().haptic.pulseActive);

  bus.hapticIgnoreStop = true;
  router.applySerialCommand(now, serial_detail::parseLine("menu"), reply, sizeof(reply), wantStatus);
  now += 10;
  bus.advanceClock(now);
  router.stepWithAccessories(now, StickSample{}, PadEvents{}, false, acc, bus);
  assert(!router.accessorySnapshot().haptic.pulseActive);
  assert(router.accessorySnapshot().haptic.stopPending);
  assert(router.accessorySnapshot().haptic.state == AccessoryState::Error);
  assert(router.accessorySnapshot().haptic.errors > 0u);

  // Clear stop failure -> recovery succeeds!
  bus.hapticIgnoreStop = false;
  now += 60;
  bus.advanceClock(now);
  router.stepWithAccessories(now, StickSample{}, PadEvents{}, false, acc, bus);
  assert(!router.accessorySnapshot().haptic.stopPending);

  std::puts("PASS TOP_CFG1 requirement, autonomous RTWM hardware bound, readback faults, stop observability");
}

void testSensorsTelemetryWorstCaseAndCapacity() {
  SuiteRouter router;
  router.reset(1000u, 0x1234567u);

  // 1. Default/unknown/stale snapshot: MUST emit `na` instead of `0.0`!
  AccessorySnapshot emptySnap{};
  emptySnap.imu.state = AccessoryState::Stale;
  emptySnap.imu.addr = 0x6A;
  emptySnap.imu.seenId = 0x6A;
  emptySnap.imu.configured = true;
  emptySnap.imu.hasSample = false;
  emptySnap.imuSample.tempValid = false;
  emptySnap.imuSample.tempC = 0.0f;
  emptySnap.baro.state = AccessoryState::Absent;
  emptySnap.baro.hasSample = false;
  emptySnap.haptic.state = AccessoryState::Error;
  emptySnap.haptic.idVerified = true;
  emptySnap.haptic.statusValid = false;
  router.setAccessorySnapshot(emptySnap);

  char line[SuiteRouter::kReplyCapacity]{};
  router.formatSensorsLine(line, sizeof(line));
  const std::string ls(line);
  assert(ls.find("cfg=1,v=0,tv=0") != std::string::npos);
  assert(ls.find("a=na,g=na,t=na") != std::string::npos);
  assert(ls.find("p=na,t=na") != std::string::npos);
  assert(ls.find("sv=0") != std::string::npos);
  assert(ls.find("ev=na,wd=na,sd=na") != std::string::npos);
  assert(ls.find("fk=none,fs=none,fr=00") != std::string::npos);
  assert(ls.back() == '\n');

  // 2. Worst-case huge UINT32_MAX counters, negative ages, negative extreme floats + fail diag:
  AccessorySnapshot worst{};
  worst.imu.state = AccessoryState::WrongChip;
  worst.imu.addr = 0x6B;
  worst.imu.seenId = 0xFF;
  worst.imu.configured = true;
  worst.imu.hasSample = true;
  worst.imu.samples = 0xFFFFFFFFu;
  worst.imu.errors = 0xFFFFFFFFu;
  worst.imuAgeMs = -2147483647 - 1;
  worst.imuSample.tempValid = true;
  worst.imuSample.axG = -4.10f;
  worst.imuSample.ayG = -4.10f;
  worst.imuSample.azG = -4.10f;
  worst.imuSample.gxDps = -580.0f;
  worst.imuSample.gyDps = -580.0f;
  worst.imuSample.gzDps = -580.0f;
  worst.imuSample.tempC = -40.0f;

  worst.baro.state = AccessoryState::WrongChip;
  worst.baro.model = BaroModel::Bmp390;
  worst.baro.addr = 0x77;
  worst.baro.seenId = 0xFF;
  worst.baro.configured = true;
  worst.baro.hasSample = true;
  worst.baro.samples = 0xFFFFFFFFu;
  worst.baro.errors = 0xFFFFFFFFu;
  worst.baroAgeMs = -2147483647 - 1;
  worst.baroSample.pressureHpa = 1250.0f;
  worst.baroSample.tempC = -40.0f;

  worst.haptic.state = AccessoryState::WrongChip;
  worst.haptic.addr = 0x4A;
  worst.haptic.seenId = 0xFF;
  worst.haptic.statusValid = true;
  worst.haptic.mode = HapticMode::Low;
  worst.haptic.configured = true;
  worst.haptic.pulseActive = true;
  worst.haptic.stopPending = true;
  worst.haptic.faulted = true;
  worst.haptic.events = 0xFF;
  worst.haptic.warnDiag = 0xFF;
  worst.haptic.seqDiag = 0xFF;
  worst.haptic.pulses = 0xFFFFFFFFu;
  worst.haptic.errors = 0xFFFFFFFFu;
  worst.haptic.failKind = HapticFailKind::BusWrite;
  worst.haptic.failStage = HapticFailStage::MemUnlock;
  worst.haptic.failReg = 0xFFu;
  worst.haptic.failExpected = 0xFFu;
  worst.haptic.failMask = 0xFFu;
  worst.haptic.failActual = 0xFFu;

  worst.tiltEnabled = true;
  worst.tiltRefReady = true;
  worst.tiltVibMasked = true;
  worst.tiltOrientation = TiltOrientation::Deg270;
  worst.tiltX = -1.00f;
  worst.tiltY = -1.00f;
  worst.ownerX = AxisOwner::Stick;
  worst.ownerY = AxisOwner::Stick;
  router.setAccessorySnapshot(worst);

  char worstSensors[SuiteRouter::kReplyCapacity]{};
  router.formatSensorsLine(worstSensors, sizeof(worstSensors));
  const size_t sensorsLen = std::strlen(worstSensors);
  assert(sensorsLen < SuiteRouter::kReplyCapacity - 1u);
  assert(worstSensors[sensorsLen - 1u] == '\n');
  assert(std::string(worstSensors).find("fk=wr,fs=mem_unl,fr=ff,fe=ff,fm=ff,fa=ff") !=
         std::string::npos);

  // Render Page 0 Sensors modal with worst-case negative temp + errors + pressure age -> no crash/clip.
  bool modalWantStatus = false;
  router.applySerialCommand(1000u, serial_detail::parseLine("modal sensors 0"), line, sizeof(line), modalWantStatus);
  SuiteSnapshot modalSnap{};
  router.takeSnapshot(1010u, modalSnap);
  DisplayFrame frame{};
  renderSuiteMenuWithContentHash(modalSnap, frame);
  assert(frame.fnv1aHash() != 0u);

  // 3. Full multi-line reportStatus capacity test using RlcdSuiteMain's exact BoundedTelemetry<kTelemetryCapacity>:
  BoundedTelemetry<SuiteRouter::kTelemetryCapacity> fullTel;
  char perfBuf[SuiteRouter::kReplyCapacity]{};
  router.formatPerfLine(perfBuf, sizeof(perfBuf));
  assert(perfBuf[0] == 'P' && std::strlen(perfBuf) < sizeof(perfBuf) - 1u);
  assert(fullTel.append(
      "SUITE id=%s version=%s created=%s revision=%s route=ROADCHASE sel=ROADCHASE last=ROADCHASE return=1 bat=4.20V slot=0x340000 tasks_ok=1 ms=4294967295\n",
      suiteAppId, suiteVersion, suiteCreated, "worstcase-rev-label"));
  assert(fullTel.append(
      "DISPLAY ready=1 width=400 height=300 overlay=1 fps=60 frames=4294967295 xfers=4294967295 skip=4294967295 render_us=4294967295 max_ren_us=4294967295 pack_send_us=4294967295 max_tx_us=4294967295 done_rt=ROADCHASE done_eff=waveform done_alg=threshold done_ep=4294967295,4294967295 hash=ffffffff c_fps=60 c_st=static c_cnt=4294967295 c_pres_hash=ffffffff c_gen_hash=ffffffff diag=motion:gradient:1\n"));
  assert(fullTel.append(
      "APPS rc_state=GAMEOVER rc_score=4294967295 rc_dist=4294967295 rc_laps=4294967295 eyes_persona=CHEEKY dg_eff=waveform dg_alg=stochastic dg_ep=4294967295,4294967295 dg_play=1 dg_auto=1 dg_zoom=4.00 dg_adv=1 dg_p0=100 dg_p1=100 dg_p2=100 dg_psram_ok=1 v_scene=waveinterf v_alg=threshold v_mode=PARAMETER v_ok=1 free_psram=8388608\n"));
  assert(fullTel.append(
      "CONTROLS stick_on=1 pad_on=1 stick_raw=1023,1023 stick_n=-1.00,-1.00 pad_raw=1023,1023 pad_n=-1.00,-1.00 stick_err=4294967295 pad_err=4294967295 key=18 boot=res\n"));
  assert(fullTel.append(
      "PERF rt=ROADCHASE ep=4294967295,4294967295 gray_us=4294967295 zoom_us=4294967295 dither_us=4294967295 pack_us=4294967295 spi_us=4294967295 ren_us=4294967295 max_ren_us=4294967295 max_gray=4294967295 max_dith=4294967295 max_spi=4294967295 yields=4294967295 ygap_us=4294967295 max_ygap=4294967295 yslp_us=4294967295 max_yslp=4294967295 in_polls=4294967295 in_max_ms=4294967295 done_ms=4294967295 tx_ms=4294967295 frames=4294967295 xfers=4294967295 c_fps=255 c_cnt=4294967295 c_int_ms=4294967295 c_st=static\n"));
  assert(fullTel.append("%s", worstSensors));
  assert(fullTel.append(
      "MEM free_int=327680 min_int=327680 min_psram=8388608 int_tbl=1,1,1,1 stk_w=8192,4096,4096\n"));
  assert(fullTel.append(
      "BATTERY mv=4200 pin_mv=1400 cal=1 n=4294967295 err=4294967295 age_ms=4294967295 disp=4.20V soc=unknown charge=unknown presence=unknown src=gpio4_adc1_3to1\n"));
  assert(fullTel.append(
      "AUDIO ready=1 pa=1 active_app=QUIET vol=10 mute=1 music=1 mic=off blocks=4294967295 short=4294967295 stg=failed_stage f_stg=failed_stage att=255 reg=0xff f_reg=0xff r_fail=255 z_wr=255\n"));
  assert(!fullTel.overflowed());
  assert(fullTel.usedBytes() < SuiteRouter::kTelemetryCapacity);
  assert(fullTel.data()[fullTel.usedBytes() - 1u] == '\n');

  std::puts("PASS sensor telemetry flags, na-substitution, worst-case line, and full status capacity");
}

void testSamePollSelectionIsolationBoundary() {
  AccessoryMockBus bus;
  bus.imuPresent = true;
  RoadChaseControllers ctrl;
  AccessoryManager acc;
  SuiteRouter router;
  acc.reset();

  uint32_t now = 1000;
  router.reset(now, 0x1234567u);
  feedRestFrames(router, ctrl, acc, bus, now, 30);

  char reply[SuiteRouter::kReplyCapacity]{};
  bool wantStatus = false;
  auto cmd = [&](const char* c) {
    assert(router.applySerialCommand(now, serial_detail::parseLine(c), reply, sizeof(reply), wantStatus));
  };
  cmd("tilt on");
  feedRestFrames(router, ctrl, acc, bus, now, 15);
  cmd("app vibes");
  cmd("vibes scene lenticular");
  cmd("vibes live");
  feedRestFrames(router, ctrl, acc, bus, now, 15);

  // Sustained tilt X in active Vibes Live session.
  bus.setImuAccelG(-0.35f, 0.0f, 0.90f);
  feedRestFrames(router, ctrl, acc, bus, now, 25);

  // 1. Both selection directions with neutral physical X across 60 scheduled phases (mirrors boundary.cpp):
  //    a) PITCH (1) -> MODE (2) via vy = -0.9 (selDir = +1)
  //    b) MIX (0)   -> MODE (2) via vy = +0.9 (selDir = -1, wrapping)
  for (int trial = 0; trial < 60; ++trial) {
    for (int dirCase = 0; dirCase < 2; ++dirCase) {
      const uint8_t startParam = (dirCase == 0) ? 1u : 0u;
      const float selVy = (dirCase == 0) ? -0.9f : 0.9f;
      router.vibes().app().setParamValue(2, 1);
      router.vibes().app().setSelectedParamIndex(startParam);

      now += 20;
      bus.advanceClock(now);
      StickSample neutral{};
      neutral.online = true;
      PadEvents pad{};
      pad.online = true;
      router.stepWithAccessories(now, neutral, pad, false, acc, bus);

      StickSample y = neutral;
      y.vy = selVy;
      now += 20;
      bus.advanceClock(now);
      router.stepWithAccessories(now, y, pad, false, acc, bus);
      assert(router.vibes().app().selectedParam() == 2u);
      assert(router.vibes().app().paramValue(2) == 1);
    }
  }

  // 2. Subsequent neutral-Y polls: already-selected MODE stays locked; continuous param resumes tilt!
  for (int i = 0; i < 20; ++i) {
    now += 20;
    bus.advanceClock(now);
    StickSample neutral{};
    neutral.online = true;
    PadEvents pad{};
    pad.online = true;
    router.stepWithAccessories(now, neutral, pad, false, acc, bus);
    assert(router.vibes().app().paramValue(2) == 1);
    assert(router.accessorySnapshot().ownerX == AxisOwner::None);
  }

  // Switch physically from MODE (2) -> PITCH (1) with vy = +0.9 (no edit on selection poll),
  // then release Y back to neutral: subsequent polls must resume tiltX onto PITCH (1)!
  router.vibes().app().setParamValue(1, 10);
  router.vibes().app().setSelectedParamIndex(2);
  {
    StickSample y{};
    y.online = true;
    y.vy = 0.9f;
    PadEvents pad{};
    pad.online = true;
    now += 20;
    bus.advanceClock(now);
    router.stepWithAccessories(now, y, pad, false, acc, bus);
    assert(router.vibes().app().selectedParam() == 1u);
    assert(router.vibes().app().paramValue(1) == 10);

    StickSample neutral{};
    neutral.online = true;
    for (int i = 0; i < 20; ++i) {
      now += 20;
      bus.advanceClock(now);
      router.stepWithAccessories(now, neutral, pad, false, acc, bus);
    }
    assert(router.vibes().app().paramValue(1) > 10);
    assert(router.accessorySnapshot().ownerX == AxisOwner::Tilt);
  }

  // 3. Same-poll explicit physical X intent WITH physical Y selection preserves user X edit!
  router.vibes().app().setParamValue(2, 1);
  router.vibes().app().setSelectedParamIndex(1);
  {
    StickSample diag{};
    diag.online = true;
    diag.vy = -0.9f;  // selects PITCH (1) -> MODE (2)
    diag.vx = 0.9f;   // deliberate physical +X edit
    PadEvents pad{};
    pad.online = true;
    now += 20;
    bus.advanceClock(now);
    router.stepWithAccessories(now, diag, pad, false, acc, bus);
    assert(router.vibes().app().selectedParam() == 2u);
    assert(router.vibes().app().paramValue(2) == 2);
    assert(router.accessorySnapshot().ownerX == AxisOwner::Stick);
  }

  // Release stick & settle past 250ms hold; test independent Pad Y algorithm cycling alongside tilt X
  // AND same-poll Pad X scene switch isolating new scene param on the switch poll!
  for (int i = 0; i < 20; ++i) {
    now += 20;
    bus.advanceClock(now);
    StickSample neutral{};
    neutral.online = true;
    PadEvents pad{};
    pad.online = true;
    router.stepWithAccessories(now, neutral, pad, false, acc, bus);
  }
  router.vibes().app().setSelectedParamIndex(0);
  router.vibes().app().setParamValue(0, 40);
  {
    const size_t algBefore = router.vibes().app().algorithmIndex();
    StickSample neutral{};
    neutral.online = true;
    PadEvents padAlg{};
    padAlg.online = true;
    padAlg.vy = 0.9f;  // Independent Pad Y cycles algo without blocking Tilt X!
    for (int i = 0; i < 15; ++i) {
      now += 20;
      bus.advanceClock(now);
      router.stepWithAccessories(now, neutral, (i == 0) ? padAlg : PadEvents{true, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}, false, acc, bus);
    }
    assert(router.vibes().app().algorithmIndex() != algBefore);
    assert(router.vibes().app().paramValue(0) > 40);

    // Same-poll Pad X scene switch -> must NOT leak tilt pulse onto new scene's param 0 on that poll!
    PadEvents padScene{};
    padScene.online = true;
    padScene.vx = -0.9f;
    const size_t sceneBefore = router.vibes().app().sceneIndex();
    now += 20;
    bus.advanceClock(now);
    router.stepWithAccessories(now, neutral, padScene, false, acc, bus);
    assert(router.vibes().app().sceneIndex() != sceneBefore);
    assert(router.accessorySnapshot().ownerX == AxisOwner::None);
  }

  // 4. Info / Browse / Common Menu locks + stale IMU freeze remain intact:
  cmd("vibes info");
  const int infoParam = router.vibes().app().paramValue(0);
  const auto infoPg = router.vibes().app().infoPage();
  for (int i = 0; i < 20; ++i) {
    now += 20;
    bus.advanceClock(now);
    StickSample neutral{};
    neutral.online = true;
    PadEvents pad{};
    pad.online = true;
    router.stepWithAccessories(now, neutral, pad, false, acc, bus);
  }
  assert(router.vibes().app().mode() == vibes_app::VibesMode::Info);
  assert(router.vibes().app().paramValue(0) == infoParam);
  assert(router.vibes().app().infoPage() == infoPg);
  assert(router.accessorySnapshot().ownerX == AxisOwner::None);

  // 5. Dither Advanced Mode equivalent: physical Y param selection suppresses same-poll synthetic X!
  cmd("app dither");
  cmd("dither effect plasma");
  bus.setImuAccelG(0.0f, 0.0f, 1.0f);
  feedRestFrames(router, ctrl, acc, bus, now, 15);
  assert(router.applySerialCommand(now, serial_detail::parseLine("dither play"), reply, sizeof(reply), wantStatus));
  {
    // Enter Advanced mode via solo START tap on Pad
    StickSample neutralSt{true};
    PadEvents padStart{true};
    padStart.downMask = (1u << kPinStart);
    now += 20;
    bus.advanceClock(now);
    router.stepWithAccessories(now, neutralSt, padStart, false, acc, bus);
    now += 200;
    bus.advanceClock(now);
    router.stepWithAccessories(now, neutralSt, PadEvents{true}, false, acc, bus);
    assert(router.dither().app().advancedParamMode());

    bus.setImuAccelG(-0.35f, 0.0f, 0.90f);
    feedRestFrames(router, ctrl, acc, bus, now, 20);
    for (int trial = 0; trial < 30; ++trial) {
      dither_gallery::GallerySnapshot before{};
      dither_gallery::GallerySnapshot after{};
      uint32_t vms = 0;
      assert(router.dither().app().setParamValue(0, 5));
      assert(router.dither().app().setParamValue(1, 15));
      now += 20;
      bus.advanceClock(now);
      StickSample neutral{true};
      router.stepWithAccessories(now, neutral, PadEvents{true}, false, acc, bus);
      router.dither().takeSnapshot(now, true, before, vms);
      const uint8_t targetParam = (before.selectedParam == 0u) ? 1u : 0u;
      const int targetBefore = before.params[targetParam];
      StickSample ySel{true};
      ySel.vy = (before.selectedParam == 0u) ? -0.9f : 0.9f;
      now += 20;
      bus.advanceClock(now);
      router.stepWithAccessories(now, ySel, PadEvents{true}, false, acc, bus);
      router.dither().takeSnapshot(now, true, after, vms);
      assert(after.selectedParam == targetParam);
      assert(after.params[targetParam] == targetBefore);
    }
  }

  std::puts("PASS same-poll selection/scene isolation, physical X intent, independent axes, and Dither Adv");
}

void testSparseAppFeedback() {
  AccessoryMockBus bus; bus.imuPresent=true; bus.hapticPresent=true;
  RoadChaseControllers ctrl; AccessoryManager acc; SuiteRouter router;
  uint32_t now=1000; acc.reset(); router.reset(now,0x1234567u);
  feedRestFrames(router,ctrl,acc,bus,now,40);
  char reply[SuiteRouter::kReplyCapacity]{}; bool want=false;
  auto cmd=[&](const char* s){assert(router.applySerialCommand(now,serial_detail::parseLine(s),reply,sizeof(reply),want));};
  cmd("haptic low");feedRestFrames(router,ctrl,acc,bus,now,60);
  assert(acc.haptic().status().configured);
  const char* apps[]={"app dither","app vibes","app eyes1"};
  for(int i=0;i<3;++i){
    cmd(apps[i]); if(i==1) cmd("vibes live");
    feedRestFrames(router,ctrl,acc,bus,now,70);
    auto before=acc.haptic().status().pulses;
    tapPad(router,ctrl,acc,bus,now,1u<<(i==2?kPinB:kPinA));
    feedRestFrames(router,ctrl,acc,bus,now,10);
    assert(acc.haptic().status().pulses==before+1);
    feedRestFrames(router,ctrl,acc,bus,now,100);
    assert(acc.haptic().status().pulses==before+1);
    assert(!acc.haptic().isBusy());
  }
  cmd("app roadchase");feedRestFrames(router,ctrl,acc,bus,now,70);
  router.roadChase().game().state=road_chase::ST_PLAY;
  auto roadBefore=acc.haptic().status().pulses;
  router.roadChase().game().audioEvents.push(road_chase::SFX_SCENE_CHIME);
  feedRestFrames(router,ctrl,acc,bus,now,10);
  assert(acc.haptic().status().pulses==roadBefore+1);
  cmd("menu");feedRestFrames(router,ctrl,acc,bus,now,70);
  assert(!acc.haptic().isBusy());
  auto menuBefore=acc.haptic().status().pulses;
  StickSample neutral{};neutral.online=true;
  PadEvents select{};select.online=true;select.vy=-0.9f;
  now+=20;bus.advanceClock(now);router.stepWithAccessories(now,neutral,select,false,acc,bus);
  feedRestFrames(router,ctrl,acc,bus,now,10);
  assert(acc.haptic().status().pulses==menuBefore+1);
  cmd("haptic off");feedRestFrames(router,ctrl,acc,bus,now,60);
  auto before=acc.haptic().status().pulses;
  tapPad(router,ctrl,acc,bus,now,1u<<kPinB);
  feedRestFrames(router,ctrl,acc,bus,now,100);
  assert(acc.haptic().status().pulses==before);
  std::puts("PASS Gallery/Vibes/Eyes button, RoadChase event and menu-selection feedback; no rest retrigger, transition stop and OFF suppression (host mock).");
}

}  // namespace

int main() {
  testKnownWrongIdPassiveProbeAndPartialRead();
  testShortReadBackoffStaleReadbackFaultAndReconnect();
  testBoschBmp3Fixture();
  testSmoothAbsoluteEyesGazeHandoffAndRates();
  testTiltOrientationRecenterVibesAndMenuLock();
  testDa7280RequirementAndAutonomousRtwmPulse();
  testSensorsTelemetryWorstCaseAndCapacity();
  testSamePollSelectionIsolationBoundary();
  testSparseAppFeedback();
  std::puts("PASS all rlcd_accessories tests");
  return 0;
}
