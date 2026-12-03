// SPDX-License-Identifier: MIT
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

#if __has_include("eyes/Battery.h")
#include "eyes/Battery.h"
#else
#include "../RlcdEyes/Battery.h"
#endif

#if defined(ARDUINO_ARCH_ESP32)
#include <esp_adc/adc_cali.h>
#include <esp_adc/adc_cali_scheme.h>
#include <esp_adc/adc_oneshot.h>
#endif

namespace rlcd_suite {

// Measured ESP32-S3 GPIO4 / ADC1_CH3 battery-node voltage state across the 3:1 divider.
// This adapter has no qualified battery-presence, charge-state or SOC sensing path.
// A battery-node voltage alone does not establish any of those states.
struct BatteryReading {
  int batteryMv = -1;
  int pinMv = -1;
  uint32_t sampleMs = 0;
  uint32_t samples = 0;
  uint32_t errors = 0;
  bool calibrated = false;
  bool hasSample = false;
};

constexpr uint32_t kBatteryPollIntervalMs = 2000;
constexpr uint32_t kBatteryStaleTimeoutMs = 5000;
constexpr unsigned kBatterySampleCount = 4;

inline void applyBatteryRawSample(BatteryReading& state,
                                  uint32_t nowMs,
                                  int sumPinMv,
                                  unsigned sampleCount,
                                  bool calibrated,
                                  bool readOk) {
  ++state.samples;
  state.calibrated = calibrated;
  state.pinMv = (calibrated && readOk && sampleCount > 0u && sumPinMv >= 0)
                    ? (sumPinMv / int(sampleCount))
                    : -1;
  const int mv = (calibrated && readOk)
                     ? rlcd_eyes::batteryVoltage(sumPinMv, sampleCount, calibrated)
                     : -1;
  state.batteryMv = mv;
  state.sampleMs = nowMs;
  state.hasSample = true;
  if (mv < 0) {
    ++state.errors;
  }
}

inline int freshBatteryMv(const BatteryReading& state, uint32_t nowMs) {
  if (!state.hasSample || !state.calibrated) return -1;
  const uint32_t ageMs = uint32_t(nowMs - state.sampleMs);
  return rlcd_eyes::visibleBattery(state.batteryMv, ageMs);
}

inline void formatBatteryVoltage(const BatteryReading& state,
                                 uint32_t nowMs,
                                 char* out,
                                 size_t cap) {
  if (!out || cap == 0u) return;
  const int mv = freshBatteryMv(state, nowMs);
  if (mv < 0) {
    std::snprintf(out, cap, "--");
  } else {
    std::snprintf(out, cap, "%d.%02dV", mv / 1000, (mv % 1000) / 10);
  }
}

#if defined(ARDUINO_ARCH_ESP32)
class SuiteBatteryAdc {
 public:
  bool begin() {
    adc_oneshot_unit_init_cfg_t unit{};
    unit.unit_id = ADC_UNIT_1;
    if (adc_oneshot_new_unit(&unit, &adc_) != ESP_OK) {
      adc_ = nullptr;
      return false;
    }
    adc_oneshot_chan_cfg_t chan{};
    chan.atten = ADC_ATTEN_DB_12;
    chan.bitwidth = ADC_BITWIDTH_12;
    if (adc_oneshot_config_channel(adc_, ADC_CHANNEL_3, &chan) != ESP_OK) {
      return false;
    }
    adc_cali_curve_fitting_config_t cfg{};
    cfg.unit_id = ADC_UNIT_1;
    cfg.chan = ADC_CHANNEL_3;
    cfg.atten = ADC_ATTEN_DB_12;
    cfg.bitwidth = ADC_BITWIDTH_12;
    if (adc_cali_create_scheme_curve_fitting(&cfg, &cal_) != ESP_OK) {
      cal_ = nullptr;
    }
    return cal_ != nullptr;
  }

  bool pollIfDue(uint32_t nowMs, BatteryReading& state) {
    if (hasPolled_ && uint32_t(nowMs - lastPollMs_) < kBatteryPollIntervalMs) {
      return false;
    }
    hasPolled_ = true;
    lastPollMs_ = nowMs;

    int totalPinMv = 0;
    bool ok = (adc_ != nullptr && cal_ != nullptr);
    for (unsigned i = 0; ok && i < kBatterySampleCount; ++i) {
      int raw = 0;
      int mv = 0;
      ok = (adc_oneshot_read(adc_, ADC_CHANNEL_3, &raw) == ESP_OK) &&
           (adc_cali_raw_to_voltage(cal_, raw, &mv) == ESP_OK);
      if (ok) {
        totalPinMv += mv;
      }
    }
    applyBatteryRawSample(
        state, nowMs, totalPinMv, kBatterySampleCount, cal_ != nullptr, ok);
    return true;
  }

 private:
  adc_oneshot_unit_handle_t adc_ = nullptr;
  adc_cali_handle_t cal_ = nullptr;
  uint32_t lastPollMs_ = 0;
  bool hasPolled_ = false;
};
#endif

}  // namespace rlcd_suite
