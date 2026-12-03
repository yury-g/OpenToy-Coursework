// SPDX-License-Identifier: MIT
#pragma once
#include "RoadChaseAdapter.h"
namespace rlcd_suite {
// Owned exclusively by the audio consumer. Generation catches even a quick
// menu round-trip between audio blocks. Settings live in the app, not the synth.
class SuiteAudioGate {
 public:
  void prepare(road_chase::RoadChaseSynth& synth, uint32_t generation,
               road_chase::AudioSyncSnapshot& sync) {
    if (!seen_ || generation != generation_) {
      synth.reset();
      sync.newEventCount = 0; // Drain events straddling the route boundary.
      generation_ = generation;
      seen_ = true;
    }
  }
 private:
  bool seen_ = false;
  uint32_t generation_ = 0;
};
}  // namespace rlcd_suite
