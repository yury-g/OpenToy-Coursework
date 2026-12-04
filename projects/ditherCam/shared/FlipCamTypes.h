// SPDX-License-Identifier: MIT
#pragma once
#include <cctype>
#include <cstddef>
#include <cstdint>

namespace flipcam {

constexpr const char* kFwVersion = "1.1.0";
constexpr const char* kMediaPartitionLabel = "media";

enum class AppMode : uint8_t {
  LIVE = 0,
  GALLERY = 1,
};

// Binary values 0 (Bayer4 / legacy DITHER) and 1 (legacy THRESHOLD) preserve
// on-flash FlipCamSettings and MediaEntry compatibility.
enum class LookMode : uint8_t {
  DITHER = 0,
  BAYER4 = 0,
  THRESHOLD = 1,
  BAYER8 = 2,
  FLOYD = 3,
  ATKINSON = 4,
  STOCHASTIC = 5,
  COUNT = 6,
};

enum class ContrastLevel : uint8_t {
  C_LOW = 0,
  C_NORMAL = 1,
  C_HIGH = 2,
};

enum class OrientationMode : uint8_t {
  SELFIE = 0,
  REAR = 1,
};

enum class MediaType : uint8_t {
  STILL = 1,
  CLIP = 2,
};

enum class LinkState : uint8_t {
  DISCONNECTED = 0,
  CONNECTING = 1,
  CONNECTED = 2,
  STALE = 3,
};

struct FlipCamSettings {
  uint32_t magic = 0x46435331u;  // 'FCS1'
  uint16_t version = 1;
  uint8_t look = static_cast<uint8_t>(LookMode::DITHER);
  uint8_t contrast = static_cast<uint8_t>(ContrastLevel::C_HIGH);
  uint8_t mirror = 0;   // 0=off, 1=on
  uint8_t sound = 1;    // 1=on by default for real audio playback
  uint8_t orientation = static_cast<uint8_t>(OrientationMode::SELFIE);  // 0=selfie, 1=rear (was reserved[0])
  uint8_t reserved = 0;
  uint32_t crc32 = 0;

  bool operator==(const FlipCamSettings& o) const {
    return look == o.look && contrast == o.contrast && mirror == o.mirror &&
           sound == o.sound && orientation == o.orientation;
  }
  bool operator!=(const FlipCamSettings& o) const { return !(*this == o); }
};
static_assert(sizeof(FlipCamSettings) == 16, "FlipCamSettings must remain 16 bytes");

struct MediaEntry {
  uint32_t id = 0;
  uint8_t type = static_cast<uint8_t>(MediaType::STILL);
  uint8_t look = 0;
  uint8_t contrast = 1;
  uint8_t mirror = 0;
  uint8_t synthetic = 0;
  uint8_t hasAudio = 0;
  uint16_t width = 0;
  uint16_t height = 0;
  uint32_t sizeBytes = 0;
  uint32_t durationMs = 0;
  uint32_t crc32 = 0;
  uint32_t createdSeq = 0;
  char filename[32] = {};
  char title[24] = {};
};

inline const char* modeName(AppMode m) {
  switch (m) {
    case AppMode::LIVE: return "live";
    case AppMode::GALLERY: return "gallery";
  }
  return "live";
}

inline bool isValidLookMode(uint8_t look) {
  return look < static_cast<uint8_t>(LookMode::COUNT);
}

// Cycle order: Bayer4 -> Bayer8 -> Threshold -> Floyd-Steinberg -> Atkinson -> Stochastic -> Bayer4
inline uint8_t nextLookMode(uint8_t look) {
  switch (static_cast<LookMode>(look)) {
    case LookMode::BAYER4: return static_cast<uint8_t>(LookMode::BAYER8);
    case LookMode::BAYER8: return static_cast<uint8_t>(LookMode::THRESHOLD);
    case LookMode::THRESHOLD: return static_cast<uint8_t>(LookMode::FLOYD);
    case LookMode::FLOYD: return static_cast<uint8_t>(LookMode::ATKINSON);
    case LookMode::ATKINSON: return static_cast<uint8_t>(LookMode::STOCHASTIC);
    case LookMode::STOCHASTIC:
    default:
      return static_cast<uint8_t>(LookMode::BAYER4);
  }
}

inline const char* lookName(uint8_t look) {
  switch (static_cast<LookMode>(look)) {
    case LookMode::BAYER8: return "bayer8";
    case LookMode::THRESHOLD: return "threshold";
    case LookMode::FLOYD: return "floyd";
    case LookMode::ATKINSON: return "atkinson";
    case LookMode::STOCHASTIC: return "stochastic";
    case LookMode::BAYER4:
    default:
      return "bayer4";
  }
}

inline const char* lookLabel(uint8_t look) {
  switch (static_cast<LookMode>(look)) {
    case LookMode::BAYER8: return "BAYER8";
    case LookMode::THRESHOLD: return "THRESHOLD";
    case LookMode::FLOYD: return "FLOYD";
    case LookMode::ATKINSON: return "ATKINSON";
    case LookMode::STOCHASTIC: return "STOCHASTIC";
    case LookMode::BAYER4:
    default:
      return "BAYER4";
  }
}

inline bool eqAsciiNoCase(const char* a, const char* b) {
  if (!a || !b) return false;
  for (size_t i = 0;; ++i) {
    const unsigned char ca = static_cast<unsigned char>(a[i]);
    const unsigned char cb = static_cast<unsigned char>(b[i]);
    if (std::tolower(ca) != std::tolower(cb)) return false;
    if (ca == '\0') return true;
  }
}

inline bool parseLookMode(const char* val, uint8_t& outLook) {
  if (!val || !val[0]) return false;
  if (eqAsciiNoCase(val, "bayer4") || eqAsciiNoCase(val, "dither")) {
    outLook = static_cast<uint8_t>(LookMode::BAYER4);
    return true;
  }
  if (eqAsciiNoCase(val, "bayer8")) {
    outLook = static_cast<uint8_t>(LookMode::BAYER8);
    return true;
  }
  if (eqAsciiNoCase(val, "threshold") || eqAsciiNoCase(val, "thresh")) {
    outLook = static_cast<uint8_t>(LookMode::THRESHOLD);
    return true;
  }
  if (eqAsciiNoCase(val, "floyd") || eqAsciiNoCase(val, "floyd-steinberg") ||
      eqAsciiNoCase(val, "floyd_steinberg")) {
    outLook = static_cast<uint8_t>(LookMode::FLOYD);
    return true;
  }
  if (eqAsciiNoCase(val, "atkinson")) {
    outLook = static_cast<uint8_t>(LookMode::ATKINSON);
    return true;
  }
  if (eqAsciiNoCase(val, "stochastic") || eqAsciiNoCase(val, "stoch")) {
    outLook = static_cast<uint8_t>(LookMode::STOCHASTIC);
    return true;
  }
  return false;
}

inline const char* contrastName(uint8_t c) {
  switch (static_cast<ContrastLevel>(c)) {
    case ContrastLevel::C_LOW: return "low";
    case ContrastLevel::C_HIGH: return "high";
    default: return "normal";
  }
}

inline const char* orientationName(uint8_t o) {
  return o == static_cast<uint8_t>(OrientationMode::REAR) ? "rear" : "selfie";
}

inline const char* linkStateName(LinkState s) {
  switch (s) {
    case LinkState::DISCONNECTED: return "link_lost";
    case LinkState::CONNECTING: return "reconnecting";
    case LinkState::CONNECTED: return "connected";
    case LinkState::STALE: return "stale";
  }
  return "link_lost";
}

}  // namespace flipcam
