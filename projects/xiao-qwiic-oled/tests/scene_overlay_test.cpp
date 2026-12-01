// SPDX-License-Identifier: MIT
#include "Metadata.h"
#include "MonoCanvas.h"
#include "Scene.h"
#include "SerialControl.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>

using namespace xiao_qwiic;

namespace {

struct FakePort {
  bool connected = true;
  int writeBudget = 4096;
  std::string out;

  explicit operator bool() const { return connected; }
  int availableForWrite() const { return writeBudget; }
  size_t write(const unsigned char* p, size_t n) {
    size_t k = std::min<size_t>(n, size_t(std::max(0, writeBudget)));
    out.append(reinterpret_cast<const char*>(p), k);
    writeBudget -= int(k);
    return k;
  }
};

bool monoPixel(const uint8_t* mono, int x, int y) {
  if (x < 0 || x >= 128 || y < 0 || y >= 64) return false;
  return (mono[(y / 8) * 128 + x] & (1u << (y & 7))) != 0;
}

void testLegacyDisplayMemoryBitLayout() {
  uint8_t mono[1024] = {};
  setMonoPixel(mono, 0, 0, true);
  setMonoPixel(mono, 127, 7, true);
  setMonoPixel(mono, 5, 8, true);
  setMonoPixel(mono, 127, 63, true);
  assert(mono[0] == 0x01);
  assert(mono[127] == 0x80);
  assert(mono[128 + 5] == 0x01);
  assert(mono[7 * 128 + 127] == 0x80);

  // Confirm compatibility with Companion::drawCompanion page layout.
  feather_face::Companion c(1);
  auto pose = c.update(512, 512, 0, true, 0);
  feather_face::drawCompanion(pose, 0, mono);
  int litCount = 0;
  for (int y = 0; y < 64; ++y) {
    for (int x = 0; x < 128; ++x) {
      if (monoPixel(mono, x, y)) ++litCount;
    }
  }
  assert(litCount > 200);
}

void testOverlayTwoRowsAndPerformanceToggleDoesNotResetEyes() {
  XiaoQwiicApp app(AppMode::Curious);
  assert(app.headerVisible);
  assert(app.mode == AppMode::Curious);

  DiscoveryResult disc;
  disc.status = DiscoveryStatus::UniqueOled;
  disc.muxCount = 1;
  disc.muxAddrs[0] = 0x70;
  disc.totalCandidates = 1;
  disc.candidateCount = 1;
  disc.candidates[0] = {0x70, 0, 0x3C};
  disc.hasSelected = true;
  disc.selected = disc.candidates[0];
  TransferStats stats;
  stats.initialized = true;

  uint8_t withHeader[1024] = {};
  uint8_t perfOff[1024] = {};
  uint8_t restored[1024] = {};

  // Step Curious autonomously to a non-initial gaze/blink timestamp.
  for (uint32_t t = 0; t <= 2500; t += 100) {
    app.render(withHeader, disc, stats, t);
  }
  // Header pixels in top two rows (y = 0..14) must contain lit pixels when visible.
  int headerLit = 0;
  for (int y = 0; y < 15; ++y) {
    for (int x = 0; x < 128; ++x) {
      if (monoPixel(withHeader, x, y)) ++headerLit;
    }
  }
  assert(headerLit > 20);

  // Toggle performance mode ON: hides overlay ONLY, does not reset Companion state/eyes!
  app.togglePerformance();
  assert(!app.headerVisible);
  app.render(perfOff, disc, stats, 2500);
  // Lower eye canvas (y >= 16) must be byte-identical to withHeader (overlay doesn't alter eyes).
  for (int p = 2; p < 8; ++p) {
    assert(std::memcmp(withHeader + p * 128, perfOff + p * 128, 128) == 0);
  }
  // Top two rows (y = 0..14) in Curious mode at resting y=16 are empty when overlay is hidden.
  int topLitPerf = 0;
  for (int y = 0; y < 15; ++y) {
    for (int x = 0; x < 128; ++x) {
      if (monoPixel(perfOff, x, y)) ++topLitPerf;
    }
  }
  assert(topLitPerf == 0);

  // Restore overlay: must restore identically without resetting eyes.
  app.togglePerformance();
  assert(app.headerVisible);
  app.render(restored, disc, stats, 2500);
  assert(std::memcmp(withHeader, restored, 1024) == 0);

  // Verify halo clears surrounding bright pixels around text without opaque full-width bar.
  uint8_t bright[1024];
  std::fill(bright, bright + 1024, uint8_t(0xFF));
  XiaoQwiicApp::drawStatusOverlay(bright, AppMode::Curious);
  // Gap between "EYES1 V0.1.0" (ends x=48) and "BAT --" (starts x=103) remains untouched (still lit).
  assert(monoPixel(bright, 75, 4));
  // 1px dark halo immediately above 'E' at (2, 2) must be cleared at (2, 1).
  assert(monoPixel(bright, 2, 2));
  assert(!monoPixel(bright, 2, 1));

  // Verify Curious (personality 1) autonomously blinks and looks without serial input.
  for (uint32_t t = 2600; t <= 4000; t += 100) {
    app.render(withHeader, disc, stats, t);
  }
  assert(app.companion.idle.blinks[0] > 0 || app.companion.idle.blinks[1] > 0);
}

void testHelloWorldBorderAndMetadata() {
  XiaoQwiicApp app(AppMode::Hello);
  DiscoveryResult disc;
  disc.status = DiscoveryStatus::UniqueOled;
  disc.muxCount = 1;
  disc.muxAddrs[0] = 0x70;
  disc.totalCandidates = 1;
  disc.candidateCount = 1;
  disc.candidates[0] = {0x70, 2, 0x3C};
  disc.hasSelected = true;
  disc.selected = disc.candidates[0];
  TransferStats stats;
  stats.initialized = true;

  uint8_t mono[1024] = {};
  app.render(mono, disc, stats, 1000);
  // Edge-to-edge border corners prove full 128x64 canvas without opaque reserved bar.
  assert(monoPixel(mono, 0, 0));
  assert(monoPixel(mono, 127, 0));
  assert(monoPixel(mono, 0, 63));
  assert(monoPixel(mono, 127, 63));
}

void testSerialCommandsAndStatusReporting() {
  SerialCommandParser parser;
  assert(parser.feed('?') == SerialCommand::Status);
  assert(parser.feed('p') == SerialCommand::TogglePerformance);
  for (char c : std::string("hello\n")) {
    auto cmd = parser.feed(uint8_t(c));
    if (c == '\n') assert(cmd == SerialCommand::ModeHello);
    else assert(cmd == SerialCommand::None);
  }
  for (char c : std::string("EYES\r")) {
    auto cmd = parser.feed(uint8_t(c));
    if (c == '\r') assert(cmd == SerialCommand::ModeCurious);
    else assert(cmd == SerialCommand::None);
  }
  for (char c : std::string("status\n")) {
    auto cmd = parser.feed(uint8_t(c));
    if (c == '\n') assert(cmd == SerialCommand::Status);
    else assert(cmd == SerialCommand::None);
  }
  for (char c : std::string("rescan\n")) {
    auto cmd = parser.feed(uint8_t(c));
    if (c == '\n') assert(cmd == SerialCommand::Rescan);
    else assert(cmd == SerialCommand::None);
  }

  // Format report for ambiguous discovery and verify all required fields + honesty.
  XiaoQwiicApp app(AppMode::Hello);
  DiscoveryResult disc;
  disc.status = DiscoveryStatus::AmbiguousOled;
  disc.muxCount = 1;
  disc.muxAddrs[0] = 0x70;
  disc.totalCandidates = 2;
  disc.candidateCount = 2;
  disc.candidates[0] = {0x70, 0, 0x3C};
  disc.candidates[1] = {0x70, 3, 0x3D};
  TransferStats stats;
  stats.frameAttempts = 12;
  stats.framesOk = 10;
  stats.i2cErrors = 2;

  feather_water::Telemetry tel;
  formatStatusReport(tel, app, disc, stats);
  FakePort port;
  tel.pump(port);
  assert(port.out.find("mode=hello") != std::string::npos);
  assert(port.out.find("version=0.1.0") != std::string::npos);
  assert(port.out.find("created=2026-12-01") != std::string::npos);
  assert(port.out.find("SH1106 configured, not detected") != std::string::npos);
  assert(port.out.find("attempts=12") != std::string::npos);
  assert(port.out.find("frames_ok=10") != std::string::npos);
  assert(port.out.find("errors=2") != std::string::npos);
  assert(port.out.find("0x70:ch0:0x3c") != std::string::npos);
  assert(port.out.find("0x70:ch3:0x3d") != std::string::npos);
  assert(port.out.find("ERROR") != std::string::npos);

  // Disconnected serial port must drop cleanly without blocking.
  formatStatusReport(tel, app, disc, stats);
  FakePort disconnected;
  disconnected.connected = false;
  tel.pump(disconnected);
  assert(!tel.pending());
}

}  // namespace

int main() {
  testLegacyDisplayMemoryBitLayout();
  testOverlayTwoRowsAndPerformanceToggleDoesNotResetEyes();
  testHelloWorldBorderAndMetadata();
  testSerialCommandsAndStatusReporting();
  std::puts("PASS SH1106 page bit layout, 2-row haloed overlay, Performance toggle, Hello/Curious scenes, and serial diagnostics");
  return 0;
}
