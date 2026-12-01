// SPDX-License-Identifier: MIT
#include "Metadata.h"
#include "MonoCanvas.h"
#include "Scene.h"
#include "SeesawGamepad.h"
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
  disc.displayCount = 1;
  disc.displays[0] = disc.candidates[0];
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
  disc.displayCount = 1;
  disc.displays[0] = disc.candidates[0];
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
  for (char c : std::string("swap\r")) {
    auto cmd = parser.feed(uint8_t(c));
    if (c == '\r') assert(cmd == SerialCommand::SwapEyes);
    else assert(cmd == SerialCommand::None);
  }

  // Format report for >2 ambiguous discovery + gamepad telemetry and verify all required fields + 1024-byte fit.
  XiaoQwiicApp app(AppMode::Hello);
  DiscoveryResult disc;
  disc.status = DiscoveryStatus::AmbiguousOled;
  disc.muxCount = 1;
  disc.muxAddrs[0] = 0x70;
  disc.totalCandidates = 3;
  disc.candidateCount = 3;
  disc.candidates[0] = {0x70, 0, 0x3C};
  disc.candidates[1] = {0x70, 3, 0x3D};
  disc.candidates[2] = {0x70, 5, 0x3C};
  TransferStats stats;
  stats.frameAttempts = 12;
  stats.framesOk = 10;
  stats.i2cErrors = 2;

  SeesawGamepadController gamepad;
  gamepad.discovery.status = GamepadDiscoveryStatus::UniqueGamepad;
  gamepad.discovery.hasSelected = true;
  gamepad.discovery.selected = {GamepadLocation::MuxChannel, 0x70, 2, 0x50, 5743, 0x88};
  gamepad.stats.connected = true;
  gamepad.stats.samples = 42;
  gamepad.stats.errors = 1;
  gamepad.stats.hasObservedAxes = true;
  gamepad.stats.xMin = 120;
  gamepad.stats.xMax = 910;
  gamepad.stats.yMin = 200;
  gamepad.stats.yMax = 880;
  gamepad.stats.buttonsSeen = feather_face::A | feather_face::START;
  gamepad.input.x = 640;
  gamepad.input.y = 480;
  gamepad.input.buttons = feather_face::A;
  gamepad.input.sampleOk = true;
  gamepad.input.lastSampleMs = 950;

  feather_water::Telemetry tel;
  formatStatusReport(tel, app, disc, stats, gamepad, 1000);
  FakePort port;
  tel.pump(port);
  assert(port.out.find("mode=hello") != std::string::npos);
  assert(port.out.find("version=0.2.0") != std::string::npos);
  assert(port.out.find("created=2026-12-01") != std::string::npos);
  assert(port.out.find("buildId") == std::string::npos);
  assert(port.out.find("id=xiao-qwiic-oled-0.2.0") != std::string::npos);
  assert(port.out.find("SH1106 configured, not detected") != std::string::npos);
  assert(port.out.find("GAMEPAD status=unique_gamepad") != std::string::npos);
  assert(port.out.find("loc=0x70:ch2") != std::string::npos);
  assert(port.out.find("addr=0x50") != std::string::npos);
  assert(port.out.find("product=5743") != std::string::npos);
  assert(port.out.find("connected=1") != std::string::npos);
  assert(port.out.find("valid=1") != std::string::npos);
  assert(port.out.find("axes=640,480") != std::string::npos);
  assert(port.out.find("buttons=0x20") != std::string::npos);
  assert(port.out.find("samples=42") != std::string::npos);
  assert(port.out.find("errors=1") != std::string::npos);
  assert(port.out.find("age_ms=50") != std::string::npos);
  assert(port.out.find("GAMEPAD_EVIDENCE x_min=120 x_max=910 y_min=200 y_max=880 buttons_seen=0x10020") !=
         std::string::npos);
  assert(port.out.find("attempts=12") != std::string::npos);
  assert(port.out.find("frames_ok=10") != std::string::npos);
  assert(port.out.find("errors=2") != std::string::npos);
  assert(port.out.find("0x70:ch0:0x3c") != std::string::npos);
  assert(port.out.find("0x70:ch3:0x3d") != std::string::npos);
  assert(port.out.find("0x70:ch5:0x3c") != std::string::npos);
  assert(port.out.find("ERROR >2 OLED candidates (3)") != std::string::npos);
  assert(port.out.find("swap,rescan") != std::string::npos);
  assert(port.out.size() < 1024);

  // Dual-OLED status report with per-display counters + swap must also fit inside 1024 bytes.
  Sh1106MuxController dualCtrl;
  dualCtrl.discovery.status = DiscoveryStatus::DualOled;
  dualCtrl.discovery.muxCount = 1;
  dualCtrl.discovery.muxAddrs[0] = 0x70;
  dualCtrl.discovery.totalCandidates = 2;
  dualCtrl.discovery.candidateCount = 2;
  dualCtrl.discovery.displayCount = 2;
  dualCtrl.discovery.displays[0] = {0x70, 2, 0x3C};
  dualCtrl.discovery.displays[1] = {0x70, 5, 0x3C};
  dualCtrl.discovery.candidates[0] = dualCtrl.discovery.displays[0];
  dualCtrl.discovery.candidates[1] = dualCtrl.discovery.displays[1];
  dualCtrl.discovery.hasSelected = true;
  dualCtrl.discovery.selected = dualCtrl.discovery.displays[0];
  dualCtrl.displayStats[0].initialized = true;
  dualCtrl.displayStats[0].frameAttempts = 25;
  dualCtrl.displayStats[0].framesOk = 25;
  dualCtrl.displayStats[1].initialized = false;
  dualCtrl.displayStats[1].frameAttempts = 10;
  dualCtrl.displayStats[1].framesOk = 7;
  dualCtrl.displayStats[1].i2cErrors = 3;
  dualCtrl.displayStats[1].consecutiveErrors = 3;
  dualCtrl.swapped = true;
  dualCtrl.stats.initialized = true;
  dualCtrl.stats.frameAttempts = 35;
  dualCtrl.stats.framesOk = 32;
  dualCtrl.stats.i2cErrors = 3;

  formatStatusReport(tel, app, dualCtrl, gamepad, 1000);
  FakePort dualPort;
  tel.pump(dualPort);
  assert(dualPort.out.size() < 1024);
  assert(dualPort.out.find("I2C status=dual_oled displays=2 swap=1") != std::string::npos);
  assert(dualPort.out.find("DISP idx=0 side=right loc=0x70:ch2:0x3c init=1 att=25 ok=25 err=0 cerr=0") !=
         std::string::npos);
  assert(dualPort.out.find("DISP idx=1 side=left loc=0x70:ch5:0x3c init=0 att=10 ok=7 err=3 cerr=3") !=
         std::string::npos);
  assert(dualPort.out.find("XFER ") != std::string::npos);

  // Disconnected serial port must drop cleanly without blocking.
  formatStatusReport(tel, app, disc, stats, gamepad, 1000);
  FakePort disconnected;
  disconnected.connected = false;
  tel.pump(disconnected);
  assert(!tel.pending());
}

void testGamepadControlsNeutralIdleAndDisconnectResetInScene() {
  XiaoQwiicApp app(AppMode::Curious);
  DiscoveryResult disc;
  disc.status = DiscoveryStatus::UniqueOled;
  disc.displayCount = 1;
  disc.displays[0] = {0x70, 5, 0x3C};
  disc.hasSelected = true;
  disc.selected = disc.displays[0];
  TransferStats stats;
  stats.initialized = true;

  SeesawGamepadController pad;
  pad.stats.connected = true;
  pad.input.sampleOk = true;
  pad.input.lastSampleMs = 1000;
  pad.input.x = 512;
  pad.input.y = 512;
  pad.input.buttons = 0;

  uint8_t neutralFrame[1024] = {};
  uint8_t movedFrame[1024] = {};
  uint8_t closedFrame[1024] = {};

  app.render(neutralFrame, disc, stats, pad, 1000);

  // Move stick left -> pupils move -> rendered frame must differ from neutral.
  pad.input.x = 100;
  pad.input.lastSampleMs = 1100;
  app.render(movedFrame, disc, stats, pad, 1100);
  assert(std::memcmp(neutralFrame, movedFrame, 1024) != 0);

  // Select + Start -> close both eyes (only mid-row lid lines remain).
  pad.input.x = 512;
  pad.input.buttons = feather_face::SELECT | feather_face::START;
  pad.input.lastSampleMs = 1200;
  app.render(closedFrame, disc, stats, pad, 1200);
  int closedLit = 0;
  for (int y = 16; y < 64; ++y) {
    for (int x = 0; x < 128; ++x) {
      if (monoPixel(closedFrame, x, y)) ++closedLit;
    }
  }
  assert(closedLit > 0 && closedLit < 120);

  // Return stick to neutral within deadzone and release buttons -> idle activates after 0.9s.
  pad.input.x = 540;
  pad.input.y = 490;
  pad.input.buttons = 0;
  for (uint32_t t = 1300; t <= 4500; t += 100) {
    pad.input.lastSampleMs = t;
    app.render(neutralFrame, disc, stats, pad, t);
  }
  assert(app.companion.update(pad.input.x, pad.input.y, pad.input.buttons, true, 4500).idle.active);
  assert(app.companion.idle.blinks[0] > 0 || app.companion.idle.blinks[1] > 0);

  // Stale gamepad (>200ms old) clears manual input back to automatic Curious.
  pad.input.buttons = feather_face::X;
  pad.input.lastSampleMs = 4600;
  app.render(movedFrame, disc, stats, pad, 4600);
  assert(!pad.isInputValid(4850));
  app.render(neutralFrame, disc, stats, pad, 4850);
  // Stale input must have cleared surprised originalShape in Companion.
  const auto poseAfterStale = app.companion.update(512, 512, 0, false, 4900);
  assert(!poseAfterStale.originalShape);

  // Fast disconnectGen increment without an intermediate valid=false render must also clear held button latch.
  pad.input.buttons = feather_face::X;
  pad.input.lastSampleMs = 5000;
  app.render(movedFrame, disc, stats, pad, 5000);
  assert(app.companion.update(512, 512, feather_face::X, true, 5010).originalShape);
  ++pad.input.disconnectGen;
  pad.input.buttons = 0;
  pad.input.lastSampleMs = 5100;
  app.render(neutralFrame, disc, stats, pad, 5100);
  assert(!app.companion.update(512, 512, 0, true, 5110).originalShape);
}

void bboxOfEye(const uint8_t* mono, int yMinClamp, int& minX, int& maxX, int& minY, int& maxY, int& lit) {
  minX = 128;
  maxX = -1;
  minY = 64;
  maxY = -1;
  lit = 0;
  for (int y = yMinClamp; y < 64; ++y) {
    for (int x = 0; x < 128; ++x) {
      if (monoPixel(mono, x, y)) {
        ++lit;
        if (x < minX) minX = x;
        if (x > maxX) maxX = x;
        if (y < minY) minY = y;
        if (y > maxY) maxY = y;
      }
    }
  }
}

Sh1106MuxController makeDualController() {
  Sh1106MuxController ctrl;
  ctrl.discovery.status = DiscoveryStatus::DualOled;
  ctrl.discovery.muxCount = 1;
  ctrl.discovery.muxAddrs[0] = 0x70;
  ctrl.discovery.displayCount = 2;
  ctrl.discovery.totalCandidates = 2;
  ctrl.discovery.candidateCount = 2;
  ctrl.discovery.displays[0] = {0x70, 2, 0x3C};
  ctrl.discovery.displays[1] = {0x70, 5, 0x3C};
  ctrl.discovery.candidates[0] = ctrl.discovery.displays[0];
  ctrl.discovery.candidates[1] = ctrl.discovery.displays[1];
  ctrl.discovery.hasSelected = true;
  ctrl.discovery.selected = ctrl.discovery.displays[0];
  ctrl.displayStats[0].initialized = true;
  ctrl.displayStats[1].initialized = true;
  ctrl.stats.initialized = true;
  return ctrl;
}

void testDualOledOnePosePerFrameWinkPokePupilShiftOverlayAndSwap() {
  Sh1106MuxController ctrl = makeDualController();
  XiaoQwiicApp app(AppMode::Curious);
  assert(app.mode == AppMode::Curious);
  assert(app.headerVisible);

  SeesawGamepadController pad;
  pad.stats.connected = true;
  pad.input.sampleOk = true;
  pad.input.lastSampleMs = 1000;
  pad.input.x = 512;
  pad.input.y = 512;
  pad.input.buttons = 0;

  uint8_t dualBuf[kMaxDisplays][kMonoBytes] = {};

  // 1. Verify single-pose-per-frame: companion idle state advances IDENTICALLY to a reference
  //    Companion stepped once per frame (never twice per frame).
  feather_face::Companion refCompanion(1);
  for (uint32_t t = 1000; t <= 4500; t += 100) {
    pad.input.lastSampleMs = t;
    app.renderDisplays(dualBuf, ctrl, pad, t);
    refCompanion.update(512, 512, 0, true, t);
  }
  assert(app.companion.idle.blinks[0] == refCompanion.idle.blinks[0]);
  assert(app.companion.idle.blinks[1] == refCompanion.idle.blinks[1]);
  assert(app.companion.idle.looks == refCompanion.idle.looks);

  // 2. Verify enlarged centered aspect-ratio projection + header independence (`p` hides both overlays).
  pad.input.buttons = feather_face::Y;  // Neutral full-height eye shape
  pad.input.x = 512;
  pad.input.y = 512;
  pad.input.lastSampleMs = 4600;
  app.togglePerformance();  // Hide overlays on BOTH screens.
  assert(!app.headerVisible);
  app.renderDisplays(dualBuf, ctrl, pad, 4600);
  int minX = 0, maxX = 0, minY = 0, maxY = 0, lit = 0;
  bboxOfEye(dualBuf[0], 0, minX, maxX, minY, maxY, lit);
  const int eyeW = maxX - minX + 1;
  const int eyeH = maxY - minY + 1;
  // Resting enlarged Curious eye (~46x57) vs 1x (26x32), centered around (64, 32).
  assert(eyeH >= 52 && eyeH <= 60);
  assert(eyeW >= 42 && eyeW <= 50);
  assert(std::abs((minX + maxX) - 127) <= 3);
  assert(std::abs((minY + maxY) - 63) <= 3);

  uint8_t withHeaderBuf[kMaxDisplays][kMonoBytes] = {};
  app.togglePerformance();  // Restore overlays on BOTH screens at same timestamp.
  assert(app.headerVisible);
  app.renderDisplays(withHeaderBuf, ctrl, pad, 4600);
  // Lower eye area (y >= 16) is byte-identical with/without header -> fixed screen geometry!
  for (int p = 2; p < 8; ++p) {
    assert(std::memcmp(dualBuf[0] + p * 128, withHeaderBuf[0] + p * 128, 128) == 0);
    assert(std::memcmp(dualBuf[1] + p * 128, withHeaderBuf[1] + p * 128, 128) == 0);
  }
  // Top two rows contain overlay pixels on BOTH screens when headerVisible, and 0 when perf-hidden
  // (at resting scale eye starts at y >= 3; wait: eye white top at 1.778x is y ~ 4, so compare
  //  row 0..14 difference in corners where "LEFT" / "RIGHT" and "EYES1" sit).
  assert(std::memcmp(dualBuf[0], withHeaderBuf[0], 2 * 128) != 0);
  assert(std::memcmp(dualBuf[1], withHeaderBuf[1], 2 * 128) != 0);

  // 3. Targeted wink: START + stick left (rawX=1023) closes LEFT eye (buf[0]) to horizontal line,
  //    while RIGHT eye (buf[1]) remains wide open! START + rawX=0 does the opposite.
  app.togglePerformance();  // Keep overlays hidden for clean eye pixel measurements.
  pad.input.x = 1023;
  pad.input.y = 512;
  pad.input.buttons = feather_face::START;
  pad.input.lastSampleMs = 4700;
  app.renderDisplays(dualBuf, ctrl, pad, 4700);
  int lMinX, lMaxX, lMinY, lMaxY, lLit;
  int rMinX, rMaxX, rMinY, rMaxY, rLit;
  bboxOfEye(dualBuf[0], 0, lMinX, lMaxX, lMinY, lMaxY, lLit);
  bboxOfEye(dualBuf[1], 0, rMinX, rMaxX, rMinY, rMaxY, rLit);
  assert(lMaxY - lMinY <= 3 && lLit > 20 && lLit < 150);  // Left eye closed line
  assert(rMaxY - rMinY >= 40 && rLit > 500);               // Right eye open

  pad.input.x = 0;
  pad.input.lastSampleMs = 4800;
  app.renderDisplays(dualBuf, ctrl, pad, 4800);
  bboxOfEye(dualBuf[0], 0, lMinX, lMaxX, lMinY, lMaxY, lLit);
  bboxOfEye(dualBuf[1], 0, rMinX, rMaxX, rMinY, rMaxY, rLit);
  assert(lMaxY - lMinY >= 40 && lLit > 500);               // Left eye open
  assert(rMaxY - rMinY <= 3 && rLit > 20 && rLit < 150);   // Right eye closed line

  // 4. Targeted poke: SELECT + X pokes LEFT eye (eye 0); SELECT + Y pokes RIGHT eye (eye 1).
  pad.input.x = 512;
  pad.input.y = 512;
  pad.input.buttons = feather_face::SELECT | feather_face::X;
  pad.input.lastSampleMs = 4900;
  app.renderDisplays(dualBuf, ctrl, pad, 4900);
  assert(app.lastPose_.pokeMask == 1);
  assert(app.lastPose_.mood[0] == -100);
  assert(app.lastPose_.mood[1] > app.lastPose_.mood[0]);
  assert(app.lastPose_.eye[0].left == 100);
  assert(app.lastPose_.eye[1].right == 0);
  // Left eye closed line vs right eye open (maybe angry slant):
  bboxOfEye(dualBuf[0], 0, lMinX, lMaxX, lMinY, lMaxY, lLit);
  bboxOfEye(dualBuf[1], 0, rMinX, rMaxX, rMinY, rMaxY, rLit);
  assert(lMaxY - lMinY <= 3);
  assert(rMaxY - rMinY >= 30);

  // Release and allow reopen (>300ms), then poke RIGHT eye (SELECT + Y):
  pad.input.buttons = 0;
  pad.input.lastSampleMs = 5300;
  app.renderDisplays(dualBuf, ctrl, pad, 5300);
  pad.input.buttons = feather_face::SELECT | feather_face::Y;
  pad.input.lastSampleMs = 5350;
  app.renderDisplays(dualBuf, ctrl, pad, 5350);
  assert(app.lastPose_.pokeMask == 2);
  assert(app.lastPose_.mood[1] == -100);
  assert(app.lastPose_.eye[1].right == 100);
  assert(app.lastPose_.eye[0].left == 0);
  bboxOfEye(dualBuf[0], 0, lMinX, lMaxX, lMinY, lMaxY, lLit);
  bboxOfEye(dualBuf[1], 0, rMinX, rMaxX, rMinY, rMaxY, rLit);
  assert(lMaxY - lMinY >= 30);
  assert(rMaxY - rMinY <= 3);

  // 5. Pupil control (stick without modifiers) + manual vertical shift (SELECT + stick Y) without clipping.
  pad.input.buttons = feather_face::Y;  // Neutral emotion
  pad.input.lastSampleMs = 5800;
  app.renderDisplays(dualBuf, ctrl, pad, 5800);
  pad.input.buttons = 0;
  pad.input.x = 512;
  pad.input.y = 512;
  pad.input.lastSampleMs = 5900;
  app.renderDisplays(dualBuf, ctrl, pad, 5900);
  uint8_t centerPupil[kMonoBytes];
  std::memcpy(centerPupil, dualBuf[0], kMonoBytes);

  pad.input.x = 0;
  pad.input.y = 1023;
  pad.input.lastSampleMs = 6000;
  app.renderDisplays(dualBuf, ctrl, pad, 6000);
  assert(std::memcmp(centerPupil, dualBuf[0], kMonoBytes) != 0);

  // Manual vertical shift UP (rawY=0 -> axis=-100 -> shift=-14) vs DOWN (rawY=1023 -> shift=+14):
  pad.input.buttons = feather_face::SELECT;
  pad.input.x = 512;
  pad.input.y = 0;
  pad.input.lastSampleMs = 6100;
  app.renderDisplays(dualBuf, ctrl, pad, 6100);
  int upMinY, upMaxY, dnMinY, dnMaxY;
  bboxOfEye(dualBuf[0], 0, lMinX, lMaxX, upMinY, upMaxY, lLit);
  pad.input.y = 1023;
  pad.input.lastSampleMs = 6200;
  app.renderDisplays(dualBuf, ctrl, pad, 6200);
  bboxOfEye(dualBuf[0], 0, lMinX, lMaxX, dnMinY, dnMaxY, lLit);
  assert(upMinY < dnMinY && upMaxY < dnMaxY);
  assert(upMinY >= 0 && dnMaxY < 64);

  // 6. Swap command: exchanges rendered eye & overlay/Hello labels ONLY, without mutating Companion state.
  pad.input.buttons = feather_face::START;
  pad.input.x = 1023;  // Left eye closed, right eye open (asymmetric!)
  pad.input.y = 512;
  pad.input.lastSampleMs = 6300;
  app.togglePerformance();  // Turn header back on so LEFT/RIGHT overlay labels also swap.
  uint8_t preSwap[kMaxDisplays][kMonoBytes] = {};
  app.renderDisplays(preSwap, ctrl, pad, 6300);
  const auto preIdleBlinks0 = app.companion.idle.blinks[0];
  const auto preIdleBlinks1 = app.companion.idle.blinks[1];
  const auto preLooks = app.companion.idle.looks;
  const auto prePers = app.lastPose_.personality;

  ctrl.toggleSwap();
  assert(ctrl.swapped);
  assert(ctrl.sideForDisplay(0) == EyeSide::Right);
  assert(ctrl.sideForDisplay(1) == EyeSide::Left);
  uint8_t postSwap[kMaxDisplays][kMonoBytes] = {};
  app.renderDisplays(postSwap, ctrl, pad, 6300);
  assert(std::memcmp(preSwap[0], postSwap[1], kMonoBytes) == 0);
  assert(std::memcmp(preSwap[1], postSwap[0], kMonoBytes) == 0);
  assert(app.companion.idle.blinks[0] == preIdleBlinks0);
  assert(app.companion.idle.blinks[1] == preIdleBlinks1);
  assert(app.companion.idle.looks == preLooks);
  assert(app.lastPose_.personality == prePers);

  // Hello mode in dual-OLED: distinct LEFT EYE / RIGHT EYE screens with full borders, swapping cleanly.
  app.setMode(AppMode::Hello);
  ctrl.setSwapped(false);
  uint8_t helloDual[kMaxDisplays][kMonoBytes] = {};
  app.renderDisplays(helloDual, ctrl, pad, 6400);
  assert(std::memcmp(helloDual[0], helloDual[1], kMonoBytes) != 0);
  assert(monoPixel(helloDual[0], 0, 0) && monoPixel(helloDual[0], 127, 63));
  assert(monoPixel(helloDual[1], 0, 0) && monoPixel(helloDual[1], 127, 63));

  // 7. Single-display fallback preserves canonical drawCompanion whole face (both eyes in one 128x64 buffer).
  app.setMode(AppMode::Curious);
  Sh1106MuxController singleCtrl;
  singleCtrl.discovery.status = DiscoveryStatus::UniqueOled;
  singleCtrl.discovery.displayCount = 1;
  singleCtrl.discovery.displays[0] = {0x70, 5, 0x3C};
  singleCtrl.discovery.hasSelected = true;
  singleCtrl.discovery.selected = singleCtrl.discovery.displays[0];
  singleCtrl.displayStats[0].initialized = true;
  singleCtrl.stats.initialized = true;

  pad.input.buttons = 0;
  pad.input.x = 512;
  pad.input.y = 512;
  pad.input.lastSampleMs = 6500;
  uint8_t singleFallback[kMaxDisplays][kMonoBytes] = {};
  app.renderDisplays(singleFallback, singleCtrl, pad, 6500);
  // Both left (x in 22..49) and right (x in 78..105) eyes present in single buffer!
  int leftHalfLit = 0, rightHalfLit = 0;
  for (int y = 16; y < 64; ++y) {
    for (int x = 20; x < 52; ++x) if (monoPixel(singleFallback[0], x, y)) ++leftHalfLit;
    for (int x = 76; x < 108; ++x) if (monoPixel(singleFallback[0], x, y)) ++rightHalfLit;
  }
  assert(leftHalfLit > 100 && rightHalfLit > 100);
}

}  // namespace

int main() {
  testLegacyDisplayMemoryBitLayout();
  testOverlayTwoRowsAndPerformanceToggleDoesNotResetEyes();
  testHelloWorldBorderAndMetadata();
  testSerialCommandsAndStatusReporting();
  testGamepadControlsNeutralIdleAndDisconnectResetInScene();
  testDualOledOnePosePerFrameWinkPokePupilShiftOverlayAndSwap();
  std::puts("PASS SH1106 page bit layout, 2-row haloed overlay, Performance toggle, Hello/Curious dual/single scenes, swap, gamepad controls, and serial diagnostics");
  return 0;
}
