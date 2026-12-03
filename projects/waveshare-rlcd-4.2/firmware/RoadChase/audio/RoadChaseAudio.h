// SPDX-License-Identifier: MIT
// Portable deterministic 16 kHz stereo synthesizer, original chiptune music
// sequencer, bounded SFX event queue, and session volume settings for RoadChase.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace road_chase {

constexpr int kAudioSampleRate = 16000;
constexpr int kAudioBlockFrames = 256;  // 16 ms stereo block
constexpr uint8_t kAudioMaxVolume = 10;
constexpr uint8_t kAudioDefaultVolume = 2;  // Quiet 2/10 session default
constexpr uint8_t kAudioRingCap = 16;

enum SfxId : uint8_t {
  SFX_NONE = 0,
  SFX_CANNON,
  SFX_SMOKE,
  SFX_OIL,
  SFX_MISSILE,
  SFX_EXPLOSION,
  SFX_HIT,
  SFX_VAN_SUPPLY,
  SFX_SCENE_CHIME,
  SFX_UI_TICK,
  SFX_GAME_OVER,
};

struct AudioSettings {
  uint8_t volume = kAudioDefaultVolume;             // 0..10 (0 mutes output)
  uint8_t lastNonZeroVolume = kAudioDefaultVolume;  // Restored by B unmute if volume == 0
  bool muted = false;
  bool musicEnabled = true;

  void resetDefaults() {
    volume = kAudioDefaultVolume;
    lastNonZeroVolume = kAudioDefaultVolume;
    muted = false;
    musicEnabled = true;
  }

  uint8_t effectiveVolume() const { return muted ? 0u : std::min<uint8_t>(volume, uint8_t(kAudioMaxVolume)); }

  bool isEffectivelyMuted() const { return muted || volume == 0u; }

  bool stepVolume(int delta) {
    const int prevEff = int(effectiveVolume());
    int v = int(volume) + delta;
    if (v < 0) v = 0;
    if (v > int(kAudioMaxVolume)) v = int(kAudioMaxVolume);
    volume = uint8_t(v);
    if (volume > 0u) {
      lastNonZeroVolume = volume;
      if (delta > 0) muted = false;
    } else {
      muted = true;
    }
    return int(effectiveVolume()) != prevEff || delta != 0;
  }

  void toggleMute() {
    if (isEffectivelyMuted()) {
      muted = false;
      if (volume == 0u) {
        volume = (lastNonZeroVolume >= 1u && lastNonZeroVolume <= kAudioMaxVolume)
                     ? lastNonZeroVolume
                     : kAudioDefaultVolume;
      }
      lastNonZeroVolume = volume;
    } else {
      if (volume > 0u) lastNonZeroVolume = volume;
      muted = true;
    }
  }

  void toggleMusic() { musicEnabled = !musicEnabled; }
};

struct AudioEventSlot {
  uint32_t seq = 0;
  uint8_t sfx = SFX_NONE;
};

struct AudioEventRing {
  uint32_t writeSeq = 0;
  AudioEventSlot slots[kAudioRingCap]{};

  void clear() {
    writeSeq = 0;
    std::memset(slots, 0, sizeof(slots));
  }

  void push(SfxId id) {
    if (id == SFX_NONE) return;
    ++writeSeq;
    AudioEventSlot& s = slots[writeSeq % kAudioRingCap];
    s.seq = writeSeq;
    s.sfx = uint8_t(id);
  }
};

struct AudioSyncSnapshot {
  AudioSettings settings{};
  bool musicShouldPlay = true;
  bool engineShouldPlay = false;
  float engineSpeedNorm = 0.0f;  // 0..1 when driving in ST_PLAY
  uint32_t latestSeq = 0;
  uint8_t newEventCount = 0;
  uint8_t newEvents[kAudioRingCap]{};
};

// Telemetry metrics snapshot exported safely from the audio thread/helper.
enum AudioInitStage : uint8_t {
  AUDIO_STAGE_NONE = 0,
  AUDIO_STAGE_OK = 1,
  AUDIO_STAGE_I2S_BEGIN = 2,
  AUDIO_STAGE_DAC_I2C = 3,
  AUDIO_STAGE_SILENCE_PRIME = 4,
  AUDIO_STAGE_TASK_CREATE = 5,
};

inline const char* audioStageName(uint8_t s) {
  switch (s) {
    case AUDIO_STAGE_OK: return "ok";
    case AUDIO_STAGE_I2S_BEGIN: return "i2s_begin";
    case AUDIO_STAGE_DAC_I2C: return "dac_i2c";
    case AUDIO_STAGE_SILENCE_PRIME: return "silence_prime";
    case AUDIO_STAGE_TASK_CREATE: return "task_create";
    case AUDIO_STAGE_NONE:
    default: return "none";
  }
}

struct AudioStats {
  bool initialized = false;
  bool ready = false;
  bool paEnabled = false;
  uint8_t initStage = AUDIO_STAGE_NONE;
  uint8_t firstFailStage = AUDIO_STAGE_NONE;
  uint8_t initAttempts = 0;
  uint8_t failReg = 0;
  uint8_t firstFailReg = 0;
  uint16_t dacRegFails = 0;
  uint16_t initZeroWrites = 0;
  uint32_t initShortBytes = 0;
  uint32_t blocks = 0;
  uint32_t shortWrites = 0;
  uint32_t maxGapUs = 0;
  uint32_t eventsPlayed = 0;
  int16_t lastPeakAbs = 0;
  uint32_t taskStackMinWords = 0;
};

class RoadChaseSynth {
 public:
  static constexpr int kMaxVoices = 4;

  struct Voice {
    SfxId sfx = SFX_NONE;
    uint32_t age = 0;
    uint32_t len = 0;
    float phase = 0.0f;
    float phase2 = 0.0f;
  };

  void reset(uint32_t seed = 0x9E3779B9u) {
    noiseState_ = (seed != 0u) ? seed : 0x9E3779B9u;
    std::memset(voices_, 0, sizeof(voices_));
    musicStep_ = 0;
    musicSampleInStep_ = 0;
    leadPhase_ = 0.0f;
    bassPhase_ = 0.0f;
    enginePhase_ = 0.0f;
    lpNoise_ = 0.0f;
    masterGain_ = 0.0f;
    musicGain_ = 0.0f;
    engineGain_ = 0.0f;
    eventsPlayed_ = 0;
    lastPeakAbs_ = 0;
  }

  void triggerSfx(SfxId id) {
    if (id == SFX_NONE) return;
    int slot = -1;
    uint32_t oldestAge = 0;
    for (int i = 0; i < kMaxVoices; ++i) {
      if (voices_[i].sfx == SFX_NONE) {
        slot = i;
        break;
      }
      if (voices_[i].age >= oldestAge) {
        oldestAge = voices_[i].age;
        slot = i;
      }
    }
    if (slot < 0) slot = 0;
    Voice& v = voices_[slot];
    v.sfx = id;
    v.age = 0;
    v.phase = 0.0f;
    v.phase2 = 0.0f;
    switch (id) {
      case SFX_CANNON: v.len = 900u; break;       // ~56 ms
      case SFX_SMOKE: v.len = 3400u; break;       // ~212 ms
      case SFX_OIL: v.len = 2500u; break;         // ~156 ms
      case SFX_MISSILE: v.len = 4200u; break;     // ~262 ms
      case SFX_EXPLOSION: v.len = 5600u; break;   // ~350 ms
      case SFX_HIT: v.len = 2200u; break;         // ~138 ms
      case SFX_VAN_SUPPLY: v.len = 5200u; break;  // ~325 ms
      case SFX_SCENE_CHIME: v.len = 3800u; break; // ~238 ms
      case SFX_UI_TICK: v.len = 560u; break;      // ~35 ms
      case SFX_GAME_OVER: v.len = 7600u; break;   // ~475 ms
      default: v.len = 0u; break;
    }
    ++eventsPlayed_;
  }

  void applySync(const AudioSyncSnapshot& sync) {
    for (uint8_t i = 0; i < sync.newEventCount; ++i) {
      if (sync.newEvents[i] != SFX_NONE && !sync.settings.isEffectivelyMuted()) {
        triggerSfx(SfxId(sync.newEvents[i]));
      }
    }
  }

  // Synthesizes `frames` interleaved stereo (L, R) 16-bit PCM frames.
  void renderBlock(const AudioSyncSnapshot& sync, int16_t* stereoOut, int frames) {
    if (!stereoOut || frames <= 0) return;

    const uint8_t effVol = sync.settings.effectiveVolume();
    // Gentle perceptual curve with strict linear headroom across all voices + music + engine.
    const float volNorm = float(effVol) / float(kAudioMaxVolume);
    const float targetMaster = (effVol == 0u) ? 0.0f : (0.72f * std::sqrt(volNorm) * volNorm);
    const float targetMusic = (effVol > 0u && sync.settings.musicEnabled && sync.musicShouldPlay) ? 1.0f : 0.0f;
    const float targetEngine =
        (effVol > 0u && sync.engineShouldPlay) ? (0.045f + 0.035f * clamp01(sync.engineSpeedNorm)) : 0.0f;

    int16_t peak = 0;
    for (int f = 0; f < frames; ++f) {
      // Smooth gain slewing prevents clicks/pops; fast ramp-down reaches exact zero in <3 ms when muted.
      const float stepUp = 0.008f;
      const float stepDn = (targetMaster == 0.0f) ? 0.04f : 0.012f;
      masterGain_ += (targetMaster - masterGain_) * ((targetMaster < masterGain_) ? stepDn : stepUp);
      if (targetMaster == 0.0f && masterGain_ < 0.0002f) {
        masterGain_ = 0.0f;
      }

      musicGain_ += (targetMusic - musicGain_) * 0.01f;
      if (targetMusic == 0.0f && musicGain_ < 0.0002f) {
        musicGain_ = 0.0f;
      }

      engineGain_ += (targetEngine - engineGain_) * 0.008f;
      if (targetEngine == 0.0f && engineGain_ < 0.0001f) {
        engineGain_ = 0.0f;
      }

      // Advance sequencer clock deterministically even while music gain is muted.
      float musicSig = stepMusicSample();
      float sfxSig = stepVoicesSample();
      float engSig = stepEngineSample(sync.engineSpeedNorm);

      if (masterGain_ == 0.0f) {
        stereoOut[2 * f] = 0;
        stereoOut[2 * f + 1] = 0;
        continue;
      }

      const float mixed = (musicSig * musicGain_ * 0.42f) + (sfxSig * 0.92f) + (engSig * engineGain_);
      const float scaled = clampf(mixed * masterGain_, -0.95f, 0.95f);
      const int32_t q = int32_t(scaled * 32767.0f);
      const int16_t outSample = int16_t(std::max<int32_t>(-32767, std::min<int32_t>(32767, q)));
      stereoOut[2 * f] = outSample;
      stereoOut[2 * f + 1] = outSample;
      const int16_t a = (outSample < 0) ? int16_t(-outSample) : outSample;
      if (a > peak) peak = a;
    }
    lastPeakAbs_ = peak;
  }

  uint32_t eventsPlayed() const { return eventsPlayed_; }
  int16_t lastPeakAbs() const { return lastPeakAbs_; }

  // Writes a standard 44-byte RIFF/WAVE header + 16-bit stereo PCM buffer to `path`.
  static bool writeWavFile(const char* path, const int16_t* stereoPcm, size_t totalFrames) {
    if (!path || !stereoPcm || totalFrames == 0) return false;
    FILE* fp = std::fopen(path, "wb");
    if (!fp) return false;
    const uint32_t dataBytes = uint32_t(totalFrames * 2u * sizeof(int16_t));
    const uint32_t riffSize = 36u + dataBytes;
    const uint32_t byteRate = uint32_t(kAudioSampleRate * 2u * sizeof(int16_t));
    uint8_t hdr[44] = {
        'R', 'I', 'F', 'F',
        uint8_t(riffSize & 0xFFu), uint8_t((riffSize >> 8) & 0xFFu),
        uint8_t((riffSize >> 16) & 0xFFu), uint8_t((riffSize >> 24) & 0xFFu),
        'W', 'A', 'V', 'E',
        'f', 'm', 't', ' ',
        16, 0, 0, 0,        // PCM chunk size
        1, 0,               // PCM format
        2, 0,               // 2 channels (stereo)
        uint8_t(kAudioSampleRate & 0xFFu), uint8_t((kAudioSampleRate >> 8) & 0xFFu),
        uint8_t((kAudioSampleRate >> 16) & 0xFFu), uint8_t((kAudioSampleRate >> 24) & 0xFFu),
        uint8_t(byteRate & 0xFFu), uint8_t((byteRate >> 8) & 0xFFu),
        uint8_t((byteRate >> 16) & 0xFFu), uint8_t((byteRate >> 24) & 0xFFu),
        4, 0,               // Block align
        16, 0,              // Bits per sample
        'd', 'a', 't', 'a',
        uint8_t(dataBytes & 0xFFu), uint8_t((dataBytes >> 8) & 0xFFu),
        uint8_t((dataBytes >> 16) & 0xFFu), uint8_t((dataBytes >> 24) & 0xFFu),
    };
    const bool okHdr = std::fwrite(hdr, 1, sizeof(hdr), fp) == sizeof(hdr);
    const bool okData = std::fwrite(stereoPcm, sizeof(int16_t), totalFrames * 2u, fp) == totalFrames * 2u;
    std::fclose(fp);
    return okHdr && okData;
  }

 private:
  uint32_t noiseState_ = 0x9E3779B9u;
  Voice voices_[kMaxVoices]{};
  uint8_t musicStep_ = 0;
  uint16_t musicSampleInStep_ = 0;
  float leadPhase_ = 0.0f;
  float bassPhase_ = 0.0f;
  float enginePhase_ = 0.0f;
  float lpNoise_ = 0.0f;
  float masterGain_ = 0.0f;
  float musicGain_ = 0.0f;
  float engineGain_ = 0.0f;
  uint32_t eventsPlayed_ = 0;
  int16_t lastPeakAbs_ = 0;

  static inline float clampf(float v, float lo, float hi) {
    return v < lo ? lo : (v > hi ? hi : v);
  }
  static inline float clamp01(float v) { return clampf(v, 0.0f, 1.0f); }

  float nextNoise() {
    uint32_t x = noiseState_;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    noiseState_ = x ? x : 0xA341316Cu;
    return float(int32_t(noiseState_ >> 16) - 32768) * (1.0f / 32768.0f);
  }

  static float midiToHz(int midi) {
    // 12-TET lookup over A4 = 440 Hz using integer semitone table for zero powf jitter.
    static constexpr float kBaseOct[12] = {
        261.6256f, 277.1826f, 293.6648f, 311.1270f, 329.6276f, 349.2282f,
        369.9944f, 391.9954f, 415.3047f, 440.0000f, 466.1638f, 493.8833f,
    };
    const int semi = ((midi % 12) + 12) % 12;
    const int oct = (midi / 12) - 5;  // MIDI 60 (C4) -> oct = 0
    float hz = kBaseOct[semi];
    if (oct > 0) hz *= float(1 << oct);
    else if (oct < 0) hz /= float(1 << (-oct));
    return hz;
  }

  float stepMusicSample() {
    // Original 64-step (4-bar, 16th-note) A-Dorian arcade driving chiptune @ ~135 BPM (1778 samples/step).
    static constexpr uint16_t kStepSamples = 1778;
    // MIDI note numbers (0 = rest). Upbeat original Dorian arpeggio motif — distinct from Spy Hunter / Peter Gunn.
    static constexpr int8_t kLead[64] = {
        69, 0,  72, 0,  76, 0,  79, 76,  74, 0,  72, 0,  74, 0,  76, 0,
        69, 0,  72, 0,  76, 79, 81, 0,   79, 0,  76, 0,  74, 72, 69, 0,
        74, 0,  76, 0,  78, 0,  81, 78,  76, 0,  74, 0,  72, 0,  74, 0,
        72, 0,  74, 76, 79, 0,  76, 0,   74, 0,  72, 0,  69, 0,  67, 0,
    };
    static constexpr int8_t kBass[64] = {
        45, 45, 57, 45, 45, 45, 57, 45, 43, 43, 55, 43, 45, 45, 57, 45,
        45, 45, 57, 45, 48, 48, 60, 48, 43, 43, 55, 43, 45, 0,  57, 0,
        50, 50, 62, 50, 50, 50, 62, 50, 48, 48, 60, 48, 43, 43, 55, 43,
        41, 41, 53, 41, 43, 43, 55, 43, 45, 45, 57, 45, 43, 0,  55, 0,
    };

    const uint16_t pos = musicSampleInStep_;
    const int leadNote = kLead[musicStep_];
    const int bassNote = kBass[musicStep_];

    float sig = 0.0f;
    if (leadNote > 0 && pos < 1450u) {
      leadPhase_ += midiToHz(leadNote) / float(kAudioSampleRate);
      if (leadPhase_ >= 1.0f) leadPhase_ -= 1.0f;
      const float env = 1.0f - (float(pos) / 1450.0f) * 0.55f;
      const float sq = (leadPhase_ < 0.28f) ? 1.0f : -1.0f;  // 28% pulse wave
      sig += sq * env * 0.36f;
    }

    if (bassNote > 0 && pos < 1550u) {
      bassPhase_ += midiToHz(bassNote) / float(kAudioSampleRate);
      if (bassPhase_ >= 1.0f) bassPhase_ -= 1.0f;
      const float env = 1.0f - (float(pos) / 1550.0f) * 0.35f;
      // Warm soft triangle-bass wave
      const float tri = 4.0f * std::fabs(bassPhase_ - 0.5f) - 1.0f;
      sig += tri * env * 0.44f;
    }

    // Crisp offbeat hi-hat noise tick on steps 2, 6, 10, 14...
    const float n = nextNoise();
    if ((musicStep_ & 3u) == 2u && pos < 220u) {
      const float hatEnv = 1.0f - float(pos) / 220.0f;
      sig += n * hatEnv * hatEnv * 0.14f;
    }

    ++musicSampleInStep_;
    if (musicSampleInStep_ >= kStepSamples) {
      musicSampleInStep_ = 0;
      musicStep_ = uint8_t((musicStep_ + 1u) & 63u);
    }
    return sig;
  }

  float stepEngineSample(float speedNorm) {
    const float hz = 52.0f + clamp01(speedNorm) * 64.0f;
    enginePhase_ += hz / float(kAudioSampleRate);
    if (enginePhase_ >= 1.0f) enginePhase_ -= 1.0f;
    const float saw = 2.0f * enginePhase_ - 1.0f;
    return saw * 0.55f;
  }

  float stepVoicesSample() {
    float sum = 0.0f;
    const float n = nextNoise();
    lpNoise_ += 0.16f * (n - lpNoise_);

    for (auto& v : voices_) {
      if (v.sfx == SFX_NONE) continue;
      if (v.age >= v.len) {
        v.sfx = SFX_NONE;
        continue;
      }
      const float t = float(v.age) / float(v.len);
      const float env = 1.0f - t;
      float s = 0.0f;
      switch (v.sfx) {
        case SFX_CANNON: {
          const float hz = 860.0f - 590.0f * t;
          v.phase += hz / float(kAudioSampleRate);
          if (v.phase >= 1.0f) v.phase -= 1.0f;
          s = ((v.phase < 0.35f ? 0.7f : -0.7f) + n * 0.35f) * env * env * 0.55f;
          break;
        }
        case SFX_SMOKE: {
          s = lpNoise_ * std::sin(t * 3.14159265f) * 0.60f;
          break;
        }
        case SFX_OIL: {
          const float hz = 320.0f + 160.0f * std::sin(t * 14.0f) - 120.0f * t;
          v.phase += hz / float(kAudioSampleRate);
          if (v.phase >= 1.0f) v.phase -= 1.0f;
          s = (4.0f * std::fabs(v.phase - 0.5f) - 1.0f) * env * 0.50f;
          break;
        }
        case SFX_MISSILE: {
          const float hz = 340.0f + 780.0f * t;
          v.phase += hz / float(kAudioSampleRate);
          if (v.phase >= 1.0f) v.phase -= 1.0f;
          s = (((v.phase < 0.5f) ? 0.5f : -0.5f) + lpNoise_ * 0.4f) * env * 0.55f;
          break;
        }
        case SFX_EXPLOSION: {
          const float hz = 125.0f - 85.0f * t;
          v.phase += hz / float(kAudioSampleRate);
          if (v.phase >= 1.0f) v.phase -= 1.0f;
          const float boom = 4.0f * std::fabs(v.phase - 0.5f) - 1.0f;
          s = (n * 0.70f + boom * 0.55f) * env * env * 0.75f;
          break;
        }
        case SFX_HIT: {
          v.phase += (240.0f - 100.0f * t) / float(kAudioSampleRate);
          if (v.phase >= 1.0f) v.phase -= 1.0f;
          s = (((v.phase < 0.5f) ? 0.65f : -0.65f) + n * 0.35f) * env * 0.55f;
          break;
        }
        case SFX_VAN_SUPPLY: {
          static constexpr float kNotes[4] = {523.25f, 659.25f, 783.99f, 1046.50f};
          const int step = std::min(3, int(t * 4.0f));
          v.phase += kNotes[step] / float(kAudioSampleRate);
          if (v.phase >= 1.0f) v.phase -= 1.0f;
          s = (v.phase < 0.35f ? 0.6f : -0.6f) * env * 0.50f;
          break;
        }
        case SFX_SCENE_CHIME: {
          const float hz = (t < 0.45f) ? 440.0f : 659.25f;
          v.phase += hz / float(kAudioSampleRate);
          if (v.phase >= 1.0f) v.phase -= 1.0f;
          s = (v.phase < 0.35f ? 0.6f : -0.6f) * env * 0.48f;
          break;
        }
        case SFX_UI_TICK: {
          v.phase += 660.0f / float(kAudioSampleRate);
          if (v.phase >= 1.0f) v.phase -= 1.0f;
          s = (v.phase < 0.4f ? 0.5f : -0.5f) * env * 0.40f;
          break;
        }
        case SFX_GAME_OVER: {
          static constexpr float kNotes[3] = {440.0f, 349.23f, 293.66f};
          const int step = std::min(2, int(t * 3.0f));
          v.phase += kNotes[step] / float(kAudioSampleRate);
          if (v.phase >= 1.0f) v.phase -= 1.0f;
          s = (v.phase < 0.5f ? 0.6f : -0.6f) * env * 0.52f;
          break;
        }
        default:
          break;
      }
      sum += s;
      ++v.age;
    }
    // Fixed per-voice headroom normalization prevents hard clipping multi-voice explosions before master gain.
    return sum * (1.0f / float(kMaxVoices));
  }
};

}  // namespace road_chase
