// SPDX-License-Identifier: MIT
// Waveshare ESP32-S3-RLCD-4.2 output-only ES8311 DAC + I2S speaker driver
// and portable startup/silence/short-write failure policy.
// Derived from Waveshare RLCD Arduino examples and HarmonicsViz v2.1.1 verified
// pinout and speaker DAC register sequence; omits ES7210 microphone init.
#pragma once

#include "../Metadata.h"
#include "../controls/RoadChaseControllers.h"
#include "RoadChaseAudio.h"

#include <cstring>

#ifdef ARDUINO
#include <Arduino.h>
#include <ESP_I2S.h>
#endif

namespace road_chase {

class AudioHardwarePort {
 public:
  virtual ~AudioHardwarePort() = default;
  virtual bool startI2s() = 0;
  virtual void stopI2s() = 0;
  virtual bool initSpeakerDac(I2cBus& bus) = 0;
  virtual void setPaEnabled(bool on) = 0;
  virtual size_t writeStereoBytes(const uint8_t* data, size_t lenBytes) = 0;
  virtual uint16_t lastDacRegFails() const { return 0; }
  virtual uint8_t lastDacFailReg() const { return 0; }
  virtual void delayMs(uint32_t ms) = 0;
  virtual uint32_t nowUs() = 0;
};

// Portable audio lifecycle & short-write fault policy shared by ESP32 firmware and host tests.
class AudioSessionManager {
 public:
  static constexpr int kInitSilenceBlocks = 2;
  static constexpr uint8_t kShortWriteShutdownThreshold = 4;
  static constexpr uint32_t kShortWriteBackoffMs = 20;

  bool initAndPrime(I2cBus& bus,
                    AudioHardwarePort& hw,
                    AudioStats& stats,
                    bool preserveFailureHistory = false) {
    const uint8_t prevFirstStage =
        preserveFailureHistory ? stats.firstFailStage : uint8_t(AUDIO_STAGE_NONE);
    const uint8_t prevFirstReg = preserveFailureHistory ? stats.firstFailReg : 0u;
    const uint8_t prevAttempts = preserveFailureHistory ? stats.initAttempts : 0u;
    const uint16_t prevDacFails = preserveFailureHistory ? stats.dacRegFails : 0u;
    const uint16_t prevZeroWr = preserveFailureHistory ? stats.initZeroWrites : 0u;
    const uint32_t prevShortB = preserveFailureHistory ? stats.initShortBytes : 0u;
    const uint32_t prevShortW = preserveFailureHistory ? stats.shortWrites : 0u;

    hw.setPaEnabled(false);
    stats = AudioStats{};
    stats.initialized = true;
    stats.ready = false;
    stats.paEnabled = false;
    stats.firstFailStage = prevFirstStage;
    stats.firstFailReg = prevFirstReg;
    stats.initAttempts = uint8_t(prevAttempts + 1u);
    stats.dacRegFails = prevDacFails;
    stats.initZeroWrites = prevZeroWr;
    stats.initShortBytes = prevShortB;
    stats.shortWrites = prevShortW;
    consecutiveShortWrites_ = 0;
    lastBlockUs_ = 0;
    primed_ = false;
    active_ = false;

    if (!hw.startI2s()) {
      stats.initStage = AUDIO_STAGE_I2S_BEGIN;
      if (stats.firstFailStage == AUDIO_STAGE_NONE) {
        stats.firstFailStage = AUDIO_STAGE_I2S_BEGIN;
      }
      hw.stopI2s();
      return false;
    }
    if (!hw.initSpeakerDac(bus)) {
      const uint16_t rf = hw.lastDacRegFails();
      const uint8_t fr = hw.lastDacFailReg();
      stats.initStage = AUDIO_STAGE_DAC_I2C;
      stats.failReg = fr;
      stats.dacRegFails = uint16_t(stats.dacRegFails + (rf ? rf : 1u));
      if (stats.firstFailStage == AUDIO_STAGE_NONE) {
        stats.firstFailStage = AUDIO_STAGE_DAC_I2C;
        stats.firstFailReg = fr;
      }
      hw.setPaEnabled(false);
      hw.stopI2s();
      return false;
    }

    int16_t zeros[kAudioBlockFrames * 2]{};
    const size_t expectedBytes = size_t(kAudioBlockFrames) * 2u * sizeof(int16_t);
    for (int i = 0; i < kInitSilenceBlocks; ++i) {
      const size_t wrote = hw.writeStereoBytes(reinterpret_cast<const uint8_t*>(zeros), expectedBytes);
      if (wrote != expectedBytes) {
        stats.initStage = AUDIO_STAGE_SILENCE_PRIME;
        if (stats.firstFailStage == AUDIO_STAGE_NONE) {
          stats.firstFailStage = AUDIO_STAGE_SILENCE_PRIME;
        }
        ++stats.shortWrites;
        if (wrote == 0u) ++stats.initZeroWrites;
        if (wrote < expectedBytes) {
          stats.initShortBytes += uint32_t(expectedBytes - wrote);
        }
        hw.setPaEnabled(false);
        hw.stopI2s();
        return false;
      }
      ++stats.blocks;
    }

    stats.initStage = AUDIO_STAGE_OK;
    primed_ = true;
    // PA and ready stay false until task creation succeeds and activateOutput() runs.
    return true;
  }

  // Bounded audio startup retry (<= 3 attempts total) with safe PA OFF + I2S cleanup between tries.
  // Never erases first-attempt failure diagnostics if a retry recovers.
  bool initAndPrimeWithRetry(I2cBus& bus,
                             AudioHardwarePort& hw,
                             AudioStats& stats,
                             uint8_t maxAttempts = 3,
                             uint32_t retryDelayMs = 20u) {
    const uint8_t capped = (maxAttempts < 1u) ? 1u : ((maxAttempts > 3u) ? 3u : maxAttempts);
    stats = AudioStats{};
    for (uint8_t attempt = 0; attempt < capped; ++attempt) {
      if (initAndPrime(bus, hw, stats, attempt > 0)) {
        return true;
      }
      if ((attempt + 1u) < capped && retryDelayMs > 0u) {
        hw.delayMs(retryDelayMs);
      }
    }
    return false;
  }

  void noteTaskCreateFailure(AudioHardwarePort& hw, AudioStats& stats) {
    stats.initStage = AUDIO_STAGE_TASK_CREATE;
    if (stats.firstFailStage == AUDIO_STAGE_NONE) {
      stats.firstFailStage = AUDIO_STAGE_TASK_CREATE;
    }
    shutdownOutput(hw, stats);
  }

  void activateOutput(AudioHardwarePort& hw, AudioStats& stats) {
    if (!primed_) return;
    hw.setPaEnabled(true);
    active_ = true;
    stats.paEnabled = true;
    stats.ready = true;
  }

  void shutdownOutput(AudioHardwarePort& hw, AudioStats& stats) {
    hw.setPaEnabled(false);
    hw.stopI2s();
    primed_ = false;
    active_ = false;
    stats.paEnabled = false;
    stats.ready = false;
  }

  // Executes one synthesized audio block + bounded short-write backoff/shutdown policy.
  // Returns false when persistent I2S failure forces clean shutdown so audioTask can suspend.
  bool runOneBlock(AudioHardwarePort& hw,
                   RoadChaseSynth& synth,
                   const AudioSyncSnapshot& sync,
                   int16_t* stereoPcm,
                   size_t frames,
                   AudioStats& stats) {
    if (!active_ || !stereoPcm || frames == 0) {
      shutdownOutput(hw, stats);
      return false;
    }

    synth.applySync(sync);
    synth.renderBlock(sync, stereoPcm, int(frames));
    const size_t expectedBytes = frames * 2u * sizeof(int16_t);
    const size_t wrote = hw.writeStereoBytes(reinterpret_cast<const uint8_t*>(stereoPcm), expectedBytes);
    ++stats.blocks;
    stats.eventsPlayed = synth.eventsPlayed();
    stats.lastPeakAbs = synth.lastPeakAbs();

    const uint32_t tUs = hw.nowUs();
    if (lastBlockUs_ != 0u) {
      const uint32_t gapUs = uint32_t(tUs - lastBlockUs_);
      if (gapUs > stats.maxGapUs) stats.maxGapUs = gapUs;
    }
    lastBlockUs_ = tUs;

    if (wrote == expectedBytes) {
      consecutiveShortWrites_ = 0;
      return true;
    }

    ++stats.shortWrites;
    ++consecutiveShortWrites_;
    if (consecutiveShortWrites_ >= kShortWriteShutdownThreshold) {
      shutdownOutput(hw, stats);
      return false;
    }
    hw.delayMs(kShortWriteBackoffMs);
    return true;
  }

  bool isActive() const { return active_; }
  uint8_t consecutiveShortWrites() const { return consecutiveShortWrites_; }

 private:
  bool primed_ = false;
  bool active_ = false;
  uint8_t consecutiveShortWrites_ = 0;
  uint32_t lastBlockUs_ = 0;
};

#ifdef ARDUINO
class RcldEs8311Port final : public AudioHardwarePort {
 public:
  // Proven Waveshare ESP32-S3-RLCD-4.2 I2S pins (DIN = -1 for output-only).
  static constexpr int kI2sBclkPin = 9;
  static constexpr int kI2sLrclkPin = 45;
  static constexpr int kI2sDoutPin = 8;
  static constexpr int kI2sDinPin = -1;
  static constexpr int kI2sMclkPin = 16;
  static constexpr uint8_t kEs8311Addr = 0x18;

  bool startI2s() override {
    if (i2sActive_) {
      i2s_.end();
      i2sActive_ = false;
    }
    i2s_.setPins(kI2sBclkPin, kI2sLrclkPin, kI2sDoutPin, kI2sDinPin, kI2sMclkPin);
    i2sActive_ = i2s_.begin(I2S_MODE_STD, kAudioSampleRate, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO);
    return i2sActive_;
  }

  void stopI2s() override {
    if (i2sActive_) {
      i2s_.end();
      i2sActive_ = false;
    }
  }

  bool initSpeakerDac(I2cBus& bus) override {
    // Verified Waveshare ESP32-S3-RLCD-4.2 ES8311 speaker DAC register sequence (addr 0x18).
    static constexpr uint8_t kSpkInit[][2] = {
        {0x44, 0x08}, {0x01, 0x30}, {0x02, 0x00}, {0x03, 0x10}, {0x16, 0x24},
        {0x04, 0x20}, {0x05, 0x00}, {0x0b, 0x00}, {0x0c, 0x00}, {0x10, 0x1f},
        {0x11, 0x7f}, {0x00, 0x80}, {0x01, 0x3f}, {0x06, 0x03}, {0x13, 0x10},
        {0x1b, 0x0a}, {0x1c, 0x6a}, {0x44, 0x58}, {0x09, 0x0c}, {0x0a, 0x4c},
        {0x17, 0xbf}, {0x0e, 0x02}, {0x12, 0x00}, {0x14, 0x1a}, {0x0d, 0x01},
        {0x15, 0x40}, {0x37, 0x08}, {0x45, 0x00}, {0x31, 0x00}, {0x32, 0xb0},
    };
    dacRegFails_ = 0;
    failReg_ = 0;
    bool ok = true;
    for (const auto& pair : kSpkInit) {
      if (!bus.write(kEs8311Addr, pair, 2)) {
        ++dacRegFails_;
        if (ok) failReg_ = pair[0];
        ok = false;
      }
    }
    return ok;
  }

  uint16_t lastDacRegFails() const override { return dacRegFails_; }
  uint8_t lastDacFailReg() const override { return failReg_; }

  void setPaEnabled(bool on) override {
    pinMode(kSpeakerPaPin, OUTPUT);
    digitalWrite(kSpeakerPaPin, on ? HIGH : LOW);
  }

  size_t writeStereoBytes(const uint8_t* data, size_t lenBytes) override {
    if (!i2sActive_ || !data || lenBytes == 0) return 0;
    return i2s_.write(data, lenBytes);
  }

  void delayMs(uint32_t ms) override { delay(ms); }
  uint32_t nowUs() override { return micros(); }

 private:
  I2SClass i2s_;
  bool i2sActive_ = false;
  uint16_t dacRegFails_ = 0;
  uint8_t failReg_ = 0;
};
#endif

}  // namespace road_chase
