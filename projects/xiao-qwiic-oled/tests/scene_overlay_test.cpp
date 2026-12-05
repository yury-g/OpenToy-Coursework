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
#include <vector>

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
  auto feedCmd = [&](const char* s) {
    SerialCommand last = SerialCommand::None;
    for (size_t i = 0; s[i]; ++i) last = parser.feed(uint8_t(s[i]));
    return last;
  };
  assert(feedCmd("imu\n") == SerialCommand::ImuReport);
  assert(feedCmd("gamepad\n") == SerialCommand::GamepadReport);
  assert(feedCmd("apps\n") == SerialCommand::AppsReport);
  assert(feedCmd("hw\n") == SerialCommand::HwReport);
  assert(feedCmd("eyes2\n") == SerialCommand::AppEyes2);
  assert(feedCmd("water\n") == SerialCommand::AppWater);
  assert(feedCmd("orange\n") == SerialCommand::AppOrange);
  assert(feedCmd("nesso\n") == SerialCommand::AppNesso);
  assert(feedCmd("dreamy\n") == SerialCommand::PersonaDreamy);
  assert(feedCmd("cheeky\n") == SerialCommand::PersonaCheeky);
  assert(feedCmd("menu\n") == SerialCommand::MenuOpen);
  assert(feedCmd("up\n") == SerialCommand::MenuUp);
  assert(feedCmd("down\n") == SerialCommand::MenuDown);
  assert(feedCmd("ok\n") == SerialCommand::MenuSelect);
  assert(feedCmd("back\n") == SerialCommand::MenuBack);
  assert(feedCmd("imu90\n") == SerialCommand::ImuAxis90);
  assert(feedCmd("imu270\n") == SerialCommand::ImuAxis270);
  assert(feedCmd("imurot\n") == SerialCommand::ImuAxisCycle);
  assert(feedCmd("displays\n") == SerialCommand::DisplaysReport);
  assert(feedCmd("disp\n") == SerialCommand::DisplaysReport);
  assert(feedCmd("mouth\n") == SerialCommand::MouthReport);

  // Format report for >3 ambiguous discovery + gamepad telemetry and verify all required fields + 1024-byte fit.
  auto makeTripleControllerSafe = []() {
    Sh1106MuxController c;
    c.discovery.status = DiscoveryStatus::TripleOled;
    c.discovery.muxCount = 1;
    c.discovery.muxAddrs[0] = 0x70;
    c.discovery.displayCount = 3;
    c.discovery.totalCandidates = 3;
    c.discovery.candidateCount = 3;
    c.discovery.displays[0] = {0x70, 0, 0x3C};
    c.discovery.displays[1] = {0x70, 5, 0x3C};
    c.discovery.displays[2] = {0x70, 7, 0x3C};
    c.discovery.candidates[0] = c.discovery.displays[0];
    c.discovery.candidates[1] = c.discovery.displays[1];
    c.discovery.candidates[2] = c.discovery.displays[2];
    return c;
  };
  XiaoQwiicApp app(AppMode::Hello);
  DiscoveryResult disc;
  disc.status = DiscoveryStatus::AmbiguousOled;
  disc.muxCount = 1;
  disc.muxAddrs[0] = 0x70;
  disc.totalCandidates = 4;
  disc.candidateCount = 4;
  disc.candidates[0] = {0x70, 0, 0x3C};
  disc.candidates[1] = {0x70, 3, 0x3D};
  disc.candidates[2] = {0x70, 5, 0x3C};
  disc.candidates[3] = {0x70, 7, 0x3C};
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
  assert(port.out.find("slug=hello") != std::string::npos);
  assert(port.out.find("version=0.6.0") != std::string::npos);
  assert(port.out.find("created=2026-12-05") != std::string::npos);
  assert(port.out.find("buildId") == std::string::npos);
  assert(port.out.find("id=xiao-qwiic-oled-0.6.0") != std::string::npos);
  assert(port.out.find("SH1106 configured, not detected") != std::string::npos);
  assert(port.out.find("GAMEPAD status=unique_gamepad") != std::string::npos);
  assert(port.out.find("loc=0x70:ch2") != std::string::npos);
  assert(port.out.find("prod=5743") != std::string::npos);
  assert(port.out.find("conn=1") != std::string::npos);
  assert(port.out.find("valid=1") != std::string::npos);
  assert(port.out.find("axes=640,480") != std::string::npos);
  assert(port.out.find("btn=0x20") != std::string::npos);
  assert(port.out.find("smp=42") != std::string::npos);
  assert(port.out.find("err=1") != std::string::npos);
  assert(port.out.find("age=50") != std::string::npos);
  assert(port.out.find("IMU status=not_scanned") != std::string::npos);
  assert(port.out.find("att=12") != std::string::npos);
  assert(port.out.find("ok=10") != std::string::npos);
  assert(port.out.find("err=2") != std::string::npos);
  assert(port.out.find("ERROR >3 OLEDs (4)") != std::string::npos);
  assert(port.out.find("swap,rescan") != std::string::npos);
  assert(port.out.size() < 1024);

  // Verify dedicated telemetry pages (imu, gamepad, apps, hw) each fit cleanly < 1024 bytes.
  Lsm6ds3trcImuController imu;
  imu.discovery.status = ImuDiscoveryStatus::UniqueImu;
  imu.discovery.hasSelected = true;
  imu.discovery.selected = {ImuLocation::MuxChannel, 0x70, 4, 0x6A, 0x6A};
  imu.stats.connected = true;
  imu.stats.samples = 15;
  imu.stats.errors = 1;
  imu.stats.staleTimeouts = 1;
  imu.stats.hasObservedRanges = true;
  imu.stats.axMin = -0.5f; imu.stats.axMax = 0.4f;
  imu.stats.ayMin = -0.2f; imu.stats.ayMax = 1.0f;
  imu.stats.azMin = 0.0f; imu.stats.azMax = 0.9f;
  imu.sample.valid = true;
  imu.sample.lastSampleMs = 960;
  imu.sample.ax = 0.12f; imu.sample.ay = 0.98f; imu.sample.az = 0.05f;
  imu.sample.gx = 12.5f; imu.sample.gy = -4.2f; imu.sample.gz = 1.1f;

  auto checkPage = [](feather_water::Telemetry& t, const char* expected) {
    FakePort p;
    t.pump(p);
    assert(p.out.size() > 20 && p.out.size() < 1024);
    assert(p.out.find(expected) != std::string::npos);
  };

  formatImuReport(tel, imu, 1000);
  checkPage(tel, "IMU_DETAIL status=unique_imu who=0x6a expected=0x6a loc=0x70:ch4 addr=0x6a");
  formatGamepadReport(tel, gamepad, 1000);
  checkPage(tel, "GAMEPAD_EVIDENCE x_min=120 x_max=910 y_min=200 y_max=880 buttons_seen=0x10020");
  formatAppsReport(tel, app);
  checkPage(tel, "UNAVAILABLE id=nearby-buddy reason=peer-radio");
  formatHwReport(tel, makeTripleControllerSafe(), gamepad, imu);
  checkPage(tel, "CAPS bat_gauge=0 spk=0 mic=0 touch=0 camera=0 ble=0 wifi=0 pad=1 imu=1");

  // Triple-OLED status report with per-display counters + swap + huge counters must fit < 1024 bytes with zero dropped lines.
  Sh1106MuxController tripleCtrl;
  tripleCtrl.discovery.status = DiscoveryStatus::TripleOled;
  tripleCtrl.discovery.muxCount = 1;
  tripleCtrl.discovery.muxAddrs[0] = 0x70;
  tripleCtrl.discovery.totalCandidates = 3;
  tripleCtrl.discovery.candidateCount = 3;
  tripleCtrl.discovery.displayCount = 3;
  tripleCtrl.discovery.displays[0] = {0x70, 0, 0x3C};
  tripleCtrl.discovery.displays[1] = {0x70, 5, 0x3C};
  tripleCtrl.discovery.displays[2] = {0x70, 7, 0x3C};
  tripleCtrl.discovery.candidates[0] = tripleCtrl.discovery.displays[0];
  tripleCtrl.discovery.candidates[1] = tripleCtrl.discovery.displays[1];
  tripleCtrl.discovery.candidates[2] = tripleCtrl.discovery.displays[2];
  tripleCtrl.discovery.hasSelected = true;
  tripleCtrl.discovery.selected = tripleCtrl.discovery.displays[0];
  for (uint8_t i = 0; i < 3; ++i) {
    tripleCtrl.displayStats[i].initialized = (i != 1);
    tripleCtrl.displayStats[i].frameAttempts = 4000000000u + i;
    tripleCtrl.displayStats[i].framesOk = 3999999000u + i;
    tripleCtrl.displayStats[i].i2cErrors = 99999999u;
    tripleCtrl.displayStats[i].consecutiveErrors = (i == 1) ? 255 : 0;
  }
  tripleCtrl.swapped = true;
  tripleCtrl.stats.initialized = true;
  tripleCtrl.stats.frameAttempts = 4294967295u;
  tripleCtrl.stats.framesOk = 4294967290u;
  tripleCtrl.stats.i2cErrors = 299999997u;

  gamepad.input.x = 1023;
  gamepad.input.y = 1023;
  gamepad.input.buttons = 0xffffffffu;
  gamepad.stats.samples = 4294967295u;
  gamepad.stats.errors = 4294967295u;
  gamepad.input.lastSampleMs = 0;
  imu.sample.ax = -3.99f; imu.sample.ay = -3.99f; imu.sample.az = -3.99f;
  imu.sample.gx = -500.0f; imu.sample.gy = -500.0f; imu.sample.gz = -500.0f;
  imu.stats.samples = 4294967295u;
  imu.stats.errors = 4294967295u;
  imu.stats.staleTimeouts = 4294967295u;
  imu.sample.lastSampleMs = 0;
  app.menu.page = opentoy_tiny_ui::MenuPage::About;
  app.menu.focus = 10;
  app.headerVisible = false;

  formatStatusReport(tel, app, tripleCtrl, gamepad, imu, 2000000000u);
  FakePort triplePort;
  tel.pump(triplePort);
  assert(triplePort.out.size() < 1024);
  assert(triplePort.out.find("I2C status=triple_oled displays=3 swap=1") != std::string::npos);
  assert(triplePort.out.find("DISP idx=0 side=right loc=0x70:ch0:0x3c") != std::string::npos);
  assert(triplePort.out.find("DISP idx=1 side=left loc=0x70:ch5:0x3c") != std::string::npos);
  assert(triplePort.out.find("DISP idx=2 side=third loc=0x70:ch7:0x3c") != std::string::npos);
  assert(triplePort.out.find("GAMEPAD status=unique_gamepad") != std::string::npos);
  assert(triplePort.out.find("IMU status=unique_imu who=0x6a loc=0x70:ch4") != std::string::npos);
  assert(triplePort.out.find("XFER ") != std::string::npos);
  assert(triplePort.out.find("cmds=?:status,imu,gamepad,apps,hw,p,menu,swap,rescan") != std::string::npos);
  size_t lineCount = 0;
  for (char ch : triplePort.out) {
    if (ch == '\n') ++lineCount;
  }
  assert(lineCount == 9);  // XIAO_QWIIC_OLED, BUILD, I2C, 3x DISP, GAMEPAD, IMU, XFER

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

  // Select + Start -> in Play, stationary Select+Start is withheld while disambiguating Menu vs Blink;
  // Start + stick down closes both eyes directly without triggering Menu!
  pad.input.x = 512;
  pad.input.y = 1023;
  pad.input.buttons = feather_face::START;
  pad.input.lastSampleMs = 1200;
  app.render(closedFrame, disc, stats, pad, 1200);
  int closedLit = 0;
  for (int y = 16; y < 64; ++y) {
    for (int x = 0; x < 128; ++x) {
      if (monoPixel(closedFrame, x, y)) ++closedLit;
    }
  }
  assert(closedLit > 0 && closedLit < 120);

  // Note: short Select+Start tap (< 800 ms) blinks cleanly on release; stationary >= 800 ms opens Menu.
  pad.input.y = 512;
  pad.input.buttons = feather_face::SELECT | feather_face::START;
  pad.input.lastSampleMs = 1250;
  app.render(closedFrame, disc, stats, pad, 1250);
  pad.input.buttons = 0;
  pad.input.lastSampleMs = 1350;
  app.render(closedFrame, disc, stats, pad, 1350);
  assert(int32_t(app.menu.blinkPulseUntilMs - 1350) > 0);
  assert(app.menu.playing());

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

void testHeldStickWaitsForReleaseAfterAppSwitch() {
  Sh1106MuxController ctrl = makeDualController();
  XiaoQwiicApp app(AppId::Eyes1, 1);
  SeesawGamepadController pad;
  pad.stats.connected = true;
  pad.input.sampleOk = true;
  pad.input.x = 512;
  pad.input.y = 512;
  uint8_t frames[kMaxDisplays][kMonoBytes] = {};
  pad.input.lastSampleMs = 1000;
  app.renderDisplays(frames, ctrl, pad, 1000);
  app.setApp(AppId::Water);
  pad.input.x = 100;
  pad.input.lastSampleMs = 1050;
  app.renderDisplays(frames, ctrl, pad, 1050);
  const float initial = app.waterCursorX_;
  pad.input.lastSampleMs = 1100;
  app.renderDisplays(frames, ctrl, pad, 1100);
  assert(app.waterCursorX_ == initial);
  pad.input.x = 512;
  pad.input.lastSampleMs = 1150;
  app.renderDisplays(frames, ctrl, pad, 1150);
  pad.input.x = 100;
  pad.input.lastSampleMs = 1200;
  app.renderDisplays(frames, ctrl, pad, 1200);
  assert(app.waterCursorX_ > initial);
}

void testAllRunnableAppsMirroringWaterImuOrangeNessoAndNoLeak() {
  Sh1106MuxController ctrl = makeDualController();
  XiaoQwiicApp app(AppId::Eyes1, 1);
  SeesawGamepadController pad;
  pad.stats.connected = true;
  pad.input.sampleOk = true;
  pad.input.x = 512;
  pad.input.y = 512;
  pad.input.buttons = 0;

  Lsm6ds3trcImuController imu;
  imu.discovery.status = ImuDiscoveryStatus::UniqueImu;
  imu.discovery.hasSelected = true;
  imu.discovery.selected = {ImuLocation::MuxChannel, 0x70, 4, 0x6A, 0x6A};
  imu.stats.connected = true;
  imu.sample.valid = true;
  imu.sample.ax = 0.0f;
  imu.sample.ay = 1.0f;  // Upright -> screenDown = (0, +1.0)
  imu.sample.az = 0.0f;

  uint8_t dualBuf[kMaxDisplays][kMonoBytes] = {};

  // 1. Eyes1 personalities: Curious (1), Dreamy (2), Cheeky (3) render distinct frames.
  uint8_t eyesCurious[kMonoBytes] = {}, eyesDreamy[kMonoBytes] = {}, eyesCheeky[kMonoBytes] = {};
  pad.input.lastSampleMs = 1000;
  app.renderDisplays(dualBuf, ctrl, pad, &imu, 1000);
  std::memcpy(eyesCurious, dualBuf[0], kMonoBytes);
  app.menu.setPersona(2);
  app.renderDisplays(dualBuf, ctrl, pad, &imu, 1050);
  std::memcpy(eyesDreamy, dualBuf[0], kMonoBytes);
  app.menu.setPersona(3);
  app.renderDisplays(dualBuf, ctrl, pad, &imu, 1100);
  std::memcpy(eyesCheeky, dualBuf[0], kMonoBytes);
  assert(std::memcmp(eyesCurious, eyesDreamy, kMonoBytes) != 0);
  assert(std::memcmp(eyesDreamy, eyesCheeky, kMonoBytes) != 0);

  // 2. Animatronic Eyes 2: complete 128x64 doodle scene mirrored identically on both OLEDs,
  //    stepped once per frame, responding to gamepad expressions + Performance overlay toggle.
  app.setApp(AppId::Eyes2);
  pad.input.buttons = feather_face::A;  // Held A right after app switch must wait for release!
  pad.input.lastSampleMs = 1200;
  app.renderDisplays(dualBuf, ctrl, pad, &imu, 1200);
  assert(app.lastEyes2Face.expression == NEUTRAL);  // No held A leak!
  pad.input.buttons = 0;
  pad.input.lastSampleMs = 1250;
  app.renderDisplays(dualBuf, ctrl, pad, &imu, 1250);
  pad.input.buttons = feather_face::X;  // Surprised
  pad.input.lastSampleMs = 1300;
  app.renderDisplays(dualBuf, ctrl, pad, &imu, 1300);
  assert(app.lastEyes2Face.expression == SURPRISED);
  assert(std::memcmp(dualBuf[0], dualBuf[1], kMonoBytes) == 0);  // Mirrored both OLEDs!

  // 3. Gravity Water: IMU drives gravity even WITHOUT gamepad; offline IMU neutralizes gravity
  //    (no fake acceleration), and Performance mode preserves physics bounds/steps!
  app.setApp(AppId::Water);
  pad.stats.connected = false;
  pad.input.sampleOk = false;
  imu.sample.ax = -1.0f;  // Tilt right -> down.x = +1.0, down.y = 0.0
  imu.sample.ay = 0.0f;
  for (uint32_t t = 1400; t <= 2400; t += 50) {
    imu.sample.lastSampleMs = t;
    app.renderDisplays(dualBuf, ctrl, pad, &imu, t);
  }
  assert(std::memcmp(dualBuf[0], dualBuf[1], kMonoBytes) == 0);
  long sumXRight = 0;
  for (int i = 0; i < app.waterParticles.count(); ++i) sumXRight += app.waterParticles.particle(i).x;
  assert(float(sumXRight) / app.waterParticles.count() / 256.0f > 75.0f);  // Sloshed to right side!

  // Offline IMU: particles settle/neutralize (gravX=0, gravY=0) and do NOT drift left/right!
  imu.stats.connected = false;
  imu.sample.valid = false;
  app.renderDisplays(dualBuf, ctrl, pad, &imu, 2450);
  assert(!app.waterImuActive_);
  const uint32_t stepsBeforePerf = app.waterSteps_;
  app.togglePerformance();
  assert(!app.headerVisible);
  app.renderDisplays(dualBuf, ctrl, pad, &imu, 2500);
  assert(app.waterSteps_ > stepsBeforePerf);  // Physics keeps advancing in Performance mode!
  app.togglePerformance();

  // Gamepad Water cursor + A repel works even while IMU is offline!
  pad.stats.connected = true;
  pad.input.sampleOk = true;
  pad.input.x = 512;
  pad.input.y = 512;
  pad.input.buttons = 0;
  pad.input.lastSampleMs = 2550;
  app.renderDisplays(dualBuf, ctrl, pad, &imu, 2550);
  const float cursorBefore = app.waterCursorX_;
  pad.input.x = 100;
  pad.input.lastSampleMs = 2600;
  app.renderDisplays(dualBuf, ctrl, pad, &imu, 2600);
  assert(app.waterCursorX_ > cursorBefore);
  pad.input.buttons = feather_face::A;
  pad.input.lastSampleMs = 2650;
  app.renderDisplays(dualBuf, ctrl, pad, &imu, 2650);
  assert(app.waterParticles.meanEnergy() > 0);

  // 4. Orange Face: gamepad tickle buttons + IMU shake reaction + monochrome mirror.
  app.setApp(AppId::Orange);
  pad.input.x = 512;
  pad.input.y = 512;
  pad.input.buttons = 0;
  pad.input.lastSampleMs = 2700;
  app.renderDisplays(dualBuf, ctrl, pad, &imu, 2700);
  pad.input.buttons = feather_face::X;  // Left tickle -> Smile
  pad.input.lastSampleMs = 2750;
  app.renderDisplays(dualBuf, ctrl, pad, &imu, 2750);
  assert(app.orangeReactions.mood(2750) == orange_face_canon::Mood::Smile);
  assert(app.orangeReactions.tickle() == orange_face_canon::Tickle::Left);
  assert(std::memcmp(dualBuf[0], dualBuf[1], kMonoBytes) == 0);

  // IMU shake right after touch triggers Giggle; shake after touch expires triggers Startled!
  imu.stats.connected = true;
  imu.sample.valid = true;
  imu.sample.ax = 1.9f;
  imu.sample.ay = 0.5f;
  imu.sample.az = 0.5f;
  imu.sample.spin = 260.0f;
  imu.sample.lastSampleMs = 2800;
  pad.input.buttons = 0;
  pad.input.lastSampleMs = 2800;
  app.renderDisplays(dualBuf, ctrl, pad, &imu, 2800);
  assert(app.orangeReactions.mood(2800) == orange_face_canon::Mood::Giggle);

  // After touch/giggle/shake windows expire (>= 1200ms), fresh shake produces Startled -> Dizzy.
  imu.sample.lastSampleMs = 4200;
  pad.input.lastSampleMs = 4200;
  app.renderDisplays(dualBuf, ctrl, pad, &imu, 4200);
  assert(app.orangeReactions.mood(4200) == orange_face_canon::Mood::Startled);

  // 5. Nesso Face: gamepad tickle + IMU shake + monochrome mirror.
  app.setApp(AppId::Nesso);
  imu.sample.ax = 0.0f; imu.sample.ay = 1.0f; imu.sample.az = 0.0f; imu.sample.spin = 0.0f;
  imu.sample.lastSampleMs = 4300;
  pad.input.buttons = 0;
  pad.input.lastSampleMs = 4300;
  app.renderDisplays(dualBuf, ctrl, pad, &imu, 4300);
  pad.input.buttons = feather_face::Y;  // Right tickle
  pad.input.lastSampleMs = 4350;
  imu.sample.lastSampleMs = 4350;
  app.renderDisplays(dualBuf, ctrl, pad, &imu, 4350);
  assert(app.nessoReactions.mood(4350) == nesso_face_canon::Mood::Smile);
  assert(app.nessoReactions.tickle() == nesso_face_canon::Tickle::Right);
  assert(std::memcmp(dualBuf[0], dualBuf[1], kMonoBytes) == 0);

  // 6. Common Menu mirrored across both OLEDs when open.
  app.menu.openMenu();
  pad.input.lastSampleMs = 4400;
  app.renderDisplays(dualBuf, ctrl, pad, &imu, 4400);
  assert(std::memcmp(dualBuf[0], dualBuf[1], kMonoBytes) == 0);
}

Sh1106MuxController makeTripleController() {
  Sh1106MuxController ctrl;
  ctrl.discovery.status = DiscoveryStatus::TripleOled;
  ctrl.discovery.muxCount = 1;
  ctrl.discovery.muxAddrs[0] = 0x70;
  ctrl.discovery.displayCount = 3;
  ctrl.discovery.totalCandidates = 3;
  ctrl.discovery.candidateCount = 3;
  ctrl.discovery.displays[0] = {0x70, 0, 0x3C};
  ctrl.discovery.displays[1] = {0x70, 5, 0x3C};
  ctrl.discovery.displays[2] = {0x70, 7, 0x3C};
  ctrl.discovery.candidates[0] = ctrl.discovery.displays[0];
  ctrl.discovery.candidates[1] = ctrl.discovery.displays[1];
  ctrl.discovery.candidates[2] = ctrl.discovery.displays[2];
  ctrl.discovery.hasSelected = true;
  ctrl.discovery.selected = ctrl.discovery.displays[0];
  ctrl.displayStats[0].initialized = true;
  ctrl.displayStats[1].initialized = true;
  ctrl.displayStats[2].initialized = true;
  ctrl.stats.initialized = true;
  return ctrl;
}

void testTripleOledIndependentThirdDreamyEyeAndStability() {
  Sh1106MuxController ctrl = makeTripleController();
  XiaoQwiicApp activeApp(AppId::Eyes1, 1);
  XiaoQwiicApp neutralApp(AppId::Eyes1, 1);

  SeesawGamepadController activePad;
  activePad.stats.connected = true;
  activePad.input.sampleOk = true;
  activePad.input.x = 512;
  activePad.input.y = 512;
  activePad.input.buttons = 0;

  SeesawGamepadController offPad;

  uint8_t activeBuf[kMaxDisplays][kMonoBytes] = {};
  uint8_t neutralBuf[kMaxDisplays][kMonoBytes] = {};

  // Step through multiple frames including stick moves, A/B/X/Y expressions, pokes, winks, and short blink tap:
  // Third eye (buf[2]) must match neutralApp's buf[2] byte-for-byte on EVERY frame (zero gamepad leakage!).
  for (uint32_t t = 1000; t <= 6000; t += 50) {
    activePad.input.lastSampleMs = t;
    if (t >= 1200 && t < 1600) {
      activePad.input.x = 100;
      activePad.input.y = 900;
      activePad.input.buttons = feather_face::X;  // Surprised
    } else if (t >= 1700 && t < 2100) {
      activePad.input.x = 512;
      activePad.input.y = 512;
      activePad.input.buttons = feather_face::SELECT | feather_face::X;  // Poke left
    } else if (t >= 2200 && t < 2600) {
      activePad.input.x = 1023;
      activePad.input.y = 512;
      activePad.input.buttons = feather_face::START;  // Wink left
    } else if (t == 2700) {
      activePad.input.x = 512;
      activePad.input.y = 512;
      activePad.input.buttons = feather_face::SELECT | feather_face::START;
    } else if (t == 2800) {
      activePad.input.buttons = 0;  // Short tap release -> blink pulse on main pair only!
    } else if (t >= 3000 && t < 3400) {
      activePad.input.buttons = feather_face::B;  // Angry poke both
    } else {
      activePad.input.x = 512;
      activePad.input.y = 512;
      activePad.input.buttons = 0;
    }

    activeApp.renderDisplays(activeBuf, ctrl, activePad, t);
    neutralApp.renderDisplays(neutralBuf, ctrl, offPad, t);
    assert(std::memcmp(activeBuf[2], neutralBuf[2], kMonoBytes) == 0);
  }
  assert(activeApp.lastThirdPose_.personality == 2);
  assert(activeApp.lastThirdPose_.idle.active);
  assert(activeApp.thirdCompanion.idle.looks > 0);
  assert(activeApp.thirdCompanion.idle.blinks[0] > 0);

  // Verify third eye draws one centered enlarged eye + overlay retention across Performance toggle.
  activeApp.togglePerformance();  // Hide overlays
  assert(!activeApp.headerVisible);
  uint8_t perfBuf[kMaxDisplays][kMonoBytes] = {};
  activeApp.renderDisplays(perfBuf, ctrl, offPad, 6050);
  int minX = 0, maxX = 0, minY = 0, maxY = 0, lit = 0;
  bboxOfEye(perfBuf[2], 0, minX, maxX, minY, maxY, lit);
  assert(maxX - minX + 1 >= 42 && maxX - minX + 1 <= 54);
  assert(maxY - minY + 1 >= 34 && maxY - minY + 1 <= 56);
  assert(std::abs((minX + maxX) - 127) <= 4);
  assert(minY >= 4 && maxY <= 61 && maxY > 48);

  activeApp.togglePerformance();  // Restore overlays at same timestamp
  uint8_t headerBuf[kMaxDisplays][kMonoBytes] = {};
  activeApp.renderDisplays(headerBuf, ctrl, offPad, 6050);
  for (int p = 2; p < 8; ++p) {
    assert(std::memcmp(perfBuf[2] + p * 128, headerBuf[2] + p * 128, 128) == 0);
  }
  assert(std::memcmp(perfBuf[2], headerBuf[2], 2 * 128) != 0);

  // Swap in 3-display mode: swaps 0 and 1 ONLY; third (buf[2]) stays byte-identical!
  activePad.input.x = 1023;
  activePad.input.y = 512;
  activePad.input.buttons = feather_face::START;
  activePad.input.lastSampleMs = 6100;
  uint8_t preSwap[kMaxDisplays][kMonoBytes] = {};
  activeApp.renderDisplays(preSwap, ctrl, activePad, 6100);
  ctrl.toggleSwap();
  uint8_t postSwap[kMaxDisplays][kMonoBytes] = {};
  activeApp.renderDisplays(postSwap, ctrl, activePad, 6100);
  assert(std::memcmp(preSwap[0], postSwap[1], kMonoBytes) == 0);
  assert(std::memcmp(preSwap[1], postSwap[0], kMonoBytes) == 0);
  assert(std::memcmp(preSwap[2], postSwap[2], kMonoBytes) == 0);
  ctrl.setSwapped(false);

  // Even when main pair is ALSO switched to Dreamy (2), third eye remains asynchronous in gaze/blinks.
  XiaoQwiicApp bothDreamy(AppId::Eyes1, 2);
  bool sawDifferentMainVsThird = false;
  uint8_t bothBuf[kMaxDisplays][kMonoBytes] = {};
  for (uint32_t t = 1000; t <= 5000; t += 50) {
    bothDreamy.renderDisplays(bothBuf, ctrl, offPad, t);
    if (bothDreamy.lastPose_.eye[0].pupilX != bothDreamy.lastThirdPose_.eye[0].pupilX ||
        bothDreamy.lastPose_.eye[0].left != bothDreamy.lastThirdPose_.eye[0].left) {
      sawDifferentMainVsThird = true;
    }
  }
  assert(sawDifferentMainVsThird);
  assert(bothDreamy.lastThirdPose_.personality == 2);

  // Rollover safety across uint32_t wraparound (0xFFFFF800 -> 0x00001000).
  XiaoQwiicApp wrapApp(AppId::Eyes1, 1);
  uint32_t wrapT = 0xFFFFF800u;
  for (int step = 0; step < 120; ++step) {
    wrapApp.renderDisplays(bothBuf, ctrl, offPad, wrapT);
    wrapT += 50u;
  }
  assert(wrapApp.lastThirdPose_.idle.active);
  assert(wrapApp.thirdCompanion.idle.looks > 0);
  assert(wrapApp.thirdCompanion.idle.blinks[0] > 0);
}

void testTripleOledMirroredAppsMenuAndHello() {
  Sh1106MuxController ctrl = makeTripleController();
  XiaoQwiicApp app(AppId::Eyes2, 1);
  SeesawGamepadController pad;
  pad.stats.connected = true;
  pad.input.sampleOk = true;
  pad.input.x = 512;
  pad.input.y = 512;

  Lsm6ds3trcImuController imu;
  imu.discovery.status = ImuDiscoveryStatus::UniqueImu;
  imu.discovery.hasSelected = true;
  imu.discovery.selected = {ImuLocation::MuxChannel, 0x70, 4, 0x6A, 0x6A};
  imu.stats.connected = true;
  imu.sample.valid = true;
  imu.sample.ax = -0.35f;
  imu.sample.ay = 0.92f;

  uint8_t tripleBuf[kMaxDisplays][kMonoBytes] = {};

  // Eyes2 mirrored identically across all 3 displays.
  pad.input.lastSampleMs = 1000;
  imu.sample.lastSampleMs = 1000;
  app.renderDisplays(tripleBuf, ctrl, pad, &imu, 1000);
  assert(std::memcmp(tripleBuf[0], tripleBuf[1], kMonoBytes) == 0);
  assert(std::memcmp(tripleBuf[0], tripleBuf[2], kMonoBytes) == 0);

  // Water steps once per frame and mirrors identically across all 3 displays.
  app.setApp(AppId::Water);
  for (uint32_t t = 1050; t <= 1500; t += 50) {
    pad.input.lastSampleMs = t;
    imu.sample.lastSampleMs = t;
    app.renderDisplays(tripleBuf, ctrl, pad, &imu, t);
  }
  assert(app.waterSteps_ == 27);  // 9 frames * 50ms @ 60Hz = 27 steps (NOT 3x = 81).
  assert(std::memcmp(tripleBuf[0], tripleBuf[1], kMonoBytes) == 0);
  assert(std::memcmp(tripleBuf[0], tripleBuf[2], kMonoBytes) == 0);

  // Orange & Nesso mirrored across all 3 displays.
  app.setApp(AppId::Orange);
  pad.input.lastSampleMs = 1550;
  imu.sample.lastSampleMs = 1550;
  app.renderDisplays(tripleBuf, ctrl, pad, &imu, 1550);
  assert(std::memcmp(tripleBuf[0], tripleBuf[1], kMonoBytes) == 0);
  assert(std::memcmp(tripleBuf[0], tripleBuf[2], kMonoBytes) == 0);

  app.setApp(AppId::Nesso);
  pad.input.lastSampleMs = 1600;
  imu.sample.lastSampleMs = 1600;
  app.renderDisplays(tripleBuf, ctrl, pad, &imu, 1600);
  assert(std::memcmp(tripleBuf[0], tripleBuf[1], kMonoBytes) == 0);
  assert(std::memcmp(tripleBuf[0], tripleBuf[2], kMonoBytes) == 0);

  // Common Menu mirrored across all 3 displays.
  app.menu.openMenu();
  pad.input.lastSampleMs = 1650;
  app.renderDisplays(tripleBuf, ctrl, pad, &imu, 1650);
  assert(std::memcmp(tripleBuf[0], tripleBuf[1], kMonoBytes) == 0);
  assert(std::memcmp(tripleBuf[0], tripleBuf[2], kMonoBytes) == 0);

  // Hello Diag renders distinct LEFT EYE / RIGHT EYE / THIRD EYE screens with full borders.
  app.setApp(AppId::Hello);
  pad.input.lastSampleMs = 1700;
  app.renderDisplays(tripleBuf, ctrl, pad, &imu, 1700);
  assert(std::memcmp(tripleBuf[0], tripleBuf[1], kMonoBytes) != 0);
  assert(std::memcmp(tripleBuf[1], tripleBuf[2], kMonoBytes) != 0);
  assert(std::memcmp(tripleBuf[0], tripleBuf[2], kMonoBytes) != 0);
  for (int i = 0; i < 3; ++i) {
    assert(monoPixel(tripleBuf[i], 0, 0) && monoPixel(tripleBuf[i], 127, 63));
  }
}

Sh1106MuxController makeQuadController() {
  Sh1106MuxController ctrl = makeTripleController();
  ctrl.discovery.status = DiscoveryStatus::QuadOled;
  ctrl.discovery.displayCount = 4;
  ctrl.discovery.totalCandidates = 4;
  ctrl.discovery.candidateCount = 4;
  ctrl.discovery.candidates[0] = {0x70, 0, 0x3C};
  ctrl.discovery.candidates[1] = {0x70, 1, 0x3C};
  ctrl.discovery.candidates[2] = {0x70, 5, 0x3C};
  ctrl.discovery.candidates[3] = {0x70, 7, 0x3C};
  ctrl.discovery.displays[3] = {0x70, 1, 0x3C};
  ctrl.displayStats[3].initialized = true;
  return ctrl;
}

Sh1106MuxController makePentaController() {
  Sh1106MuxController ctrl = makeQuadController();
  ctrl.discovery.status = DiscoveryStatus::PentaOled;
  ctrl.discovery.displayCount = 5;
  ctrl.discovery.totalCandidates = 5;
  ctrl.discovery.candidateCount = 5;
  ctrl.discovery.candidates[2] = {0x70, 2, 0x3C};
  ctrl.discovery.candidates[3] = {0x70, 5, 0x3C};
  ctrl.discovery.candidates[4] = {0x70, 7, 0x3C};
  ctrl.discovery.displays[4] = {0x70, 2, 0x3C};
  ctrl.displayStats[4].initialized = true;
  return ctrl;
}

void testQuadAndPentaIndependentFourthFifthEyesAndTelemetryBudget() {
  Sh1106MuxController pentaCtrl = makePentaController();
  XiaoQwiicApp activeApp(AppId::Eyes1, 1);
  XiaoQwiicApp neutralApp(AppId::Eyes1, 1);

  SeesawGamepadController activePad;
  activePad.stats.connected = true;
  activePad.input.sampleOk = true;
  activePad.input.x = 512;
  activePad.input.y = 512;
  activePad.input.buttons = 0;

  SeesawGamepadController offPad;

  uint8_t activeBuf[kMaxDisplays][kMonoBytes] = {};
  uint8_t neutralBuf[kMaxDisplays][kMonoBytes] = {};

  // Third (Dreamy), Fourth (Cheeky), and Fifth (Classic) must have zero gamepad/wink/poke/blink leakage!
  for (uint32_t t = 1000; t <= 6500; t += 50) {
    activePad.input.lastSampleMs = t;
    if (t >= 1200 && t < 1600) {
      activePad.input.x = 100;
      activePad.input.y = 900;
      activePad.input.buttons = feather_face::X;
    } else if (t >= 1700 && t < 2100) {
      activePad.input.x = 512;
      activePad.input.y = 512;
      activePad.input.buttons = feather_face::SELECT | feather_face::X;
    } else if (t >= 2200 && t < 2600) {
      activePad.input.x = 1023;
      activePad.input.y = 512;
      activePad.input.buttons = feather_face::START;
    } else if (t == 2700) {
      activePad.input.x = 512;
      activePad.input.y = 512;
      activePad.input.buttons = feather_face::SELECT | feather_face::START;
    } else if (t == 2800) {
      activePad.input.buttons = 0;
    } else if (t >= 3000 && t < 3400) {
      activePad.input.buttons = feather_face::B;
    } else {
      activePad.input.x = 512;
      activePad.input.y = 512;
      activePad.input.buttons = 0;
    }

    activeApp.renderDisplays(activeBuf, pentaCtrl, activePad, t);
    neutralApp.renderDisplays(neutralBuf, pentaCtrl, offPad, t);
    assert(std::memcmp(activeBuf[2], neutralBuf[2], kMonoBytes) == 0);
    assert(std::memcmp(activeBuf[3], neutralBuf[3], kMonoBytes) == 0);
    assert(std::memcmp(activeBuf[4], neutralBuf[4], kMonoBytes) == 0);
  }
  assert(activeApp.lastThirdPose_.personality == 2);
  assert(activeApp.lastFourthPose_.personality == 3);
  assert(activeApp.lastFifthPose_.personality == 0);
  assert(activeApp.lastFourthPose_.idle.active && activeApp.fourthCompanion.idle.looks > 0 &&
         (activeApp.fourthCompanion.idle.blinks[0] > 0 || activeApp.fourthCompanion.idle.blinks[1] > 0));
  assert(activeApp.lastFifthPose_.idle.active && activeApp.fifthCompanion.idle.looks > 0 &&
         (activeApp.fifthCompanion.idle.blinks[0] > 0 || activeApp.fifthCompanion.idle.blinks[1] > 0));

  // Swap keeps 2, 3, 4 byte-identical while swapping 0 and 1.
  activePad.input.x = 1023;
  activePad.input.y = 512;
  activePad.input.buttons = feather_face::START;
  activePad.input.lastSampleMs = 6600;
  uint8_t preSwap[kMaxDisplays][kMonoBytes] = {};
  activeApp.renderDisplays(preSwap, pentaCtrl, activePad, 6600);
  pentaCtrl.toggleSwap();
  uint8_t postSwap[kMaxDisplays][kMonoBytes] = {};
  activeApp.renderDisplays(postSwap, pentaCtrl, activePad, 6600);
  assert(std::memcmp(preSwap[0], postSwap[1], kMonoBytes) == 0);
  assert(std::memcmp(preSwap[1], postSwap[0], kMonoBytes) == 0);
  assert(std::memcmp(preSwap[2], postSwap[2], kMonoBytes) == 0);
  assert(std::memcmp(preSwap[3], postSwap[3], kMonoBytes) == 0);
  assert(std::memcmp(preSwap[4], postSwap[4], kMonoBytes) == 0);
  pentaCtrl.setSwapped(false);

  // QuadOled does NOT advance fifthCompanion and keeps 4th Cheeky active + mirrored scenes.
  Sh1106MuxController quadCtrl = makeQuadController();
  XiaoQwiicApp quadApp(AppId::Eyes1, 3);  // Main pair also Cheeky: Fourth must remain out-of-phase!
  bool sawDiffFourth = false;
  uint8_t quadBuf[kMaxDisplays][kMonoBytes] = {};
  for (uint32_t t = 1000; t <= 5000; t += 50) {
    quadApp.renderDisplays(quadBuf, quadCtrl, offPad, t);
    if (quadApp.lastPose_.eye[0].pupilX != quadApp.lastFourthPose_.eye[0].pupilX ||
        quadApp.lastPose_.eye[0].left != quadApp.lastFourthPose_.eye[0].left) {
      sawDiffFourth = true;
    }
  }
  assert(sawDiffFourth);
  assert(!quadApp.fifthInited_);

  // Even when main pair selects Classic (0), Fifth remains out-of-phase.
  XiaoQwiicApp bothClassic(AppId::Eyes1, 0);
  bool sawDiffFifth = false;
  for (uint32_t t = 1000; t <= 5000; t += 50) {
    bothClassic.renderDisplays(activeBuf, pentaCtrl, offPad, t);
    if (bothClassic.lastPose_.eye[0].pupilX != bothClassic.lastFifthPose_.eye[0].pupilX ||
        bothClassic.lastPose_.eye[0].left != bothClassic.lastFifthPose_.eye[0].left) {
      sawDiffFifth = true;
    }
  }
  assert(sawDiffFifth);

  // Rollover safety across uint32_t wraparound for Third, Fourth, and Fifth.
  XiaoQwiicApp wrapApp(AppId::Eyes1, 1);
  uint32_t wrapT = 0xFFFFF800u;
  for (int step = 0; step < 120; ++step) {
    wrapApp.renderDisplays(activeBuf, pentaCtrl, offPad, wrapT);
    wrapT += 50u;
  }
  assert(wrapApp.lastFourthPose_.idle.active && wrapApp.fourthCompanion.idle.looks > 0);
  assert(wrapApp.lastFifthPose_.idle.active && wrapApp.fifthCompanion.idle.looks > 0);

  // Mirrored scenes & Hello across all 5 displays (single physics step per frame).
  XiaoQwiicApp mirrorApp(AppId::Eyes1, 1);
  mirrorApp.renderDisplays(activeBuf, pentaCtrl, offPad, 1000);
  mirrorApp.setApp(AppId::Water);
  Lsm6ds3trcImuController imu;
  imu.discovery.status = ImuDiscoveryStatus::UniqueImu;
  imu.discovery.hasSelected = true;
  imu.discovery.selected = {ImuLocation::MuxChannel, 0x70, 4, 0x6A, 0x6A};
  imu.stats.connected = true;
  imu.sample.valid = true;
  imu.sample.ay = 1.0f;
  for (uint32_t t = 1050; t <= 1500; t += 50) {
    imu.sample.lastSampleMs = t;
    mirrorApp.renderDisplays(activeBuf, pentaCtrl, offPad, &imu, t);
  }
  assert(mirrorApp.waterSteps_ == 27);
  for (int i = 1; i < 5; ++i) {
    assert(std::memcmp(activeBuf[0], activeBuf[i], kMonoBytes) == 0);
  }

  mirrorApp.setApp(AppId::Hello);
  mirrorApp.renderDisplays(activeBuf, pentaCtrl, offPad, &imu, 1550);
  for (int i = 0; i < 5; ++i) {
    assert(monoPixel(activeBuf[i], 0, 0) && monoPixel(activeBuf[i], 127, 63));
    for (int j = i + 1; j < 5; ++j) {
      assert(std::memcmp(activeBuf[i], activeBuf[j], kMonoBytes) != 0);
    }
  }

  // Worst-case 5-display status + hw reports MUST fit < 1024 bytes with all 11 lines intact!
  for (uint8_t i = 0; i < 5; ++i) {
    pentaCtrl.displayStats[i].initialized = (i != 3);
    pentaCtrl.displayStats[i].frameAttempts = 4000000000u + i;
    pentaCtrl.displayStats[i].framesOk = 3999999000u + i;
    pentaCtrl.displayStats[i].i2cErrors = 99999999u;
    pentaCtrl.displayStats[i].consecutiveErrors = (i == 3) ? 255 : 0;
  }
  pentaCtrl.swapped = true;
  pentaCtrl.stats.initialized = true;
  pentaCtrl.stats.frameAttempts = 4294967295u;
  pentaCtrl.stats.framesOk = 4294967290u;
  pentaCtrl.stats.i2cErrors = 499999995u;

  SeesawGamepadController maxPad;
  maxPad.discovery.status = GamepadDiscoveryStatus::UniqueGamepad;
  maxPad.discovery.hasSelected = true;
  maxPad.discovery.selected = {GamepadLocation::MuxChannel, 0x70, 3, 0x50, 5743, 0x88};
  maxPad.stats.connected = true;
  maxPad.input.x = 1023;
  maxPad.input.y = 1023;
  maxPad.input.buttons = 0xffffffffu;
  maxPad.stats.samples = 4294967295u;
  maxPad.stats.errors = 4294967295u;
  maxPad.input.lastSampleMs = 0;

  imu.stats.samples = 4294967295u;
  imu.stats.errors = 4294967295u;
  imu.stats.staleTimeouts = 4294967295u;
  imu.sample.lastSampleMs = 0;

  feather_water::Telemetry tel;
  formatStatusReport(tel, mirrorApp, pentaCtrl, maxPad, imu, 2000000000u);
  FakePort pentaPort;
  tel.pump(pentaPort);
  assert(pentaPort.out.size() < 1024);
  assert(pentaPort.out.find("I2C status=penta_oled displays=5 swap=1") != std::string::npos);
  assert(pentaPort.out.find("DISP idx=3 side=fourth loc=0x70:ch1:0x3c ssd") != std::string::npos);
  assert(pentaPort.out.find("DISP idx=4 side=fifth loc=0x70:ch2:0x3c ssd") != std::string::npos);
  assert(pentaPort.out.find("XFER ") != std::string::npos);
  size_t lines = 0;
  for (char c : pentaPort.out) {
    if (c == '\n') ++lines;
  }
  assert(lines == 11);

  formatHwReport(tel, pentaCtrl, maxPad, imu);
  FakePort hwPort;
  tel.pump(hwPort);
  assert(hwPort.out.size() < 1024);
  assert(hwPort.out.find("drv=ssd1306 col=0") != std::string::npos);
  assert(hwPort.out.find("drv=sh1106 col=2") != std::string::npos);
  assert(hwPort.out.find("CAPS ") != std::string::npos);
}

bool mouthPixel(const uint8_t* mono512, int x, int y) {
  if (x < 0 || x >= kMouthWidth || y < 0 || y >= kMouthHeight) return false;
  return (mono512[(y / 8) * kMouthWidth + x] & (1u << (y & 7))) != 0;
}

Sh1106MuxController makePentaFixedEyesController() {
  Sh1106MuxController ctrl = makeQuadController();
  ctrl.discovery.status = DiscoveryStatus::PentaOled;
  ctrl.discovery.displayCount = 5;
  ctrl.discovery.totalCandidates = 5;
  ctrl.discovery.candidateCount = 5;
  ctrl.discovery.candidates[2] = {0x70, 5, 0x3C};
  ctrl.discovery.candidates[3] = {0x70, 6, 0x3C};
  ctrl.discovery.candidates[4] = {0x70, 7, 0x3C};
  ctrl.discovery.displays[4] = {0x70, 6, 0x3C};
  ctrl.displayStats[4].initialized = true;
  return ctrl;
}

Sh1106MuxController makeHexaController(uint8_t mouthCh) {
  Sh1106MuxController ctrl = makePentaFixedEyesController();
  ctrl.discovery.status = DiscoveryStatus::HexaOled;
  ctrl.discovery.displayCount = 6;
  ctrl.discovery.totalCandidates = 6;
  ctrl.discovery.candidateCount = 6;
  ctrl.discovery.displays[5] = {0x70, mouthCh, 0x3C};
  ctrl.displayStats[5].initialized = true;
  return ctrl;
}

Sh1106MuxController makeHeptaController() {
  Sh1106MuxController ctrl = makePentaFixedEyesController();
  ctrl.discovery.status = DiscoveryStatus::HeptaOled;
  ctrl.discovery.displayCount = 7;
  ctrl.discovery.totalCandidates = 7;
  ctrl.discovery.candidateCount = 7;
  ctrl.discovery.displays[5] = {0x70, 4, 0x3C};
  ctrl.discovery.displays[6] = {0x70, 2, 0x3C};
  ctrl.displayStats[5].initialized = true;
  ctrl.displayStats[6].initialized = true;
  return ctrl;
}

double meanLitYInSpan(const uint8_t* mono512, int x0, int x1, int yMin = 13, int yMax = 31) {
  long sum = 0;
  int cnt = 0;
  for (int y = yMin; y <= yMax; ++y) {
    for (int x = x0; x <= x1; ++x) {
      if (mouthPixel(mono512, x, y)) {
        sum += y;
        ++cnt;
      }
    }
  }
  return cnt > 0 ? double(sum) / double(cnt) : -1.0;
}

void testHeptaTwoMouthsLoopOffsetBoundsIndependenceAndTelemetry() {
  // 1. Tightly-allocated 512-byte guarded buffers under ASan + distinct Smile/Frown/Confused shapes.
  std::vector<uint8_t> smileBuf(512, 0);
  std::vector<uint8_t> frownBuf(512, 0);
  std::vector<uint8_t> confusedBuf(512, 0);
  std::vector<uint8_t> blendBuf(512, 0);

  renderMouthScene(smileBuf.data(), smileBuf.size(), mouthPoseAtPhase(0));
  renderMouthScene(frownBuf.data(), frownBuf.size(), mouthPoseAtPhase(3000));
  renderMouthScene(confusedBuf.data(), confusedBuf.size(), mouthPoseAtPhase(6000));
  renderMouthScene(blendBuf.data(), blendBuf.size(), mouthPoseAtPhase(2400));  // Mid Smile->Frown

  assert(std::memcmp(smileBuf.data(), frownBuf.data(), 512) != 0);
  assert(std::memcmp(frownBuf.data(), confusedBuf.data(), 512) != 0);
  assert(std::memcmp(smileBuf.data(), confusedBuf.data(), 512) != 0);
  assert(std::memcmp(smileBuf.data(), blendBuf.data(), 512) != 0);
  assert(std::memcmp(frownBuf.data(), blendBuf.data(), 512) != 0);

  // Smile: center (x=56..71) sits lower (larger y) than corners (x=28..38).
  const double smileCenterY = meanLitYInSpan(smileBuf.data(), 56, 71);
  const double smileCornerY = meanLitYInSpan(smileBuf.data(), 28, 38);
  assert(smileCenterY > smileCornerY + 4.0);

  // Frown: center sits higher (smaller y) than corners.
  const double frownCenterY = meanLitYInSpan(frownBuf.data(), 56, 71);
  const double frownCornerY = meanLitYInSpan(frownBuf.data(), 28, 38);
  assert(frownCenterY + 4.0 < frownCornerY);

  // Confused: visibly asymmetric left vs right half!
  const double confLeftY = meanLitYInSpan(confusedBuf.data(), 36, 52);
  const double confRightY = meanLitYInSpan(confusedBuf.data(), 74, 90);
  assert(std::abs(confLeftY - confRightY) > 2.5);

  // Overlay draws strictly in y=0..12 without altering any mouth pixels (y>=13).
  std::vector<uint8_t> overlayBuf = confusedBuf;
  drawMouthStatusOverlay(overlayBuf.data(), overlayBuf.size(), AppId::Eyes1, "M1 CONF");
  for (int y = 13; y < 32; ++y) {
    for (int x = 0; x < 128; ++x) {
      assert(mouthPixel(overlayBuf.data(), x, y) == mouthPixel(confusedBuf.data(), x, y));
    }
  }
  int ovTopLit = 0;
  for (int y = 0; y < 12; ++y) {
    for (int x = 0; x < 128; ++x) {
      if (mouthPixel(overlayBuf.data(), x, y)) ++ovTopLit;
    }
  }
  assert(ovTopLit > 15);

  // Native 128x32 Hello guarded check.
  Sh1106MuxController heptaCtrl = makeHeptaController();
  std::vector<uint8_t> helloMouth(512, 0);
  renderMouthHello(helloMouth.data(), helloMouth.size(), heptaCtrl.discovery, 5, EyeSide::Mouth1, 500);
  assert(mouthPixel(helloMouth.data(), 0, 0) && mouthPixel(helloMouth.data(), 127, 31));

  // 2. Two mouths in HeptaOled: +3100ms phase offset, uint32_t wraparound, and Mouth2 preservation.
  XiaoQwiicApp heptaApp(AppId::Eyes1, 1);
  XiaoQwiicApp pentaApp(AppId::Eyes1, 1);
  Sh1106MuxController pentaCtrl = makePentaFixedEyesController();

  SeesawGamepadController activePad;
  activePad.stats.connected = true;
  activePad.input.sampleOk = true;
  activePad.input.x = 100;
  activePad.input.y = 950;
  activePad.input.buttons = feather_face::X;

  SeesawGamepadController offPad;
  XiaoQwiicApp neutralHepta(AppId::Eyes1, 1);

  uint8_t heptaBuf[kMaxDisplays][kMonoBytes] = {};
  uint8_t neutralHeptaBuf[kMaxDisplays][kMonoBytes] = {};
  uint8_t pentaBuf[kMaxDisplays][kMonoBytes] = {};

  for (uint32_t t = 1000; t <= 10500; t += 100) {
    activePad.input.lastSampleMs = t;
    if (t == 3000) heptaApp.menu.setPersona(2);
    if (t == 4000) heptaCtrl.toggleSwap();
    heptaApp.renderDisplays(heptaBuf, heptaCtrl, activePad, t);
    neutralHepta.renderDisplays(neutralHeptaBuf, heptaCtrl, offPad, t);

    // Mouth1 (slot 5) and Mouth2 (slot 6) remain bitwise identical despite active gamepad,
    // personality changes, and Swap Eyes, and differ from each other due to +3100ms phase offset!
    assert(std::memcmp(heptaBuf[5], neutralHeptaBuf[5], kMouthMonoBytes) == 0);
    assert(std::memcmp(heptaBuf[6], neutralHeptaBuf[6], kMouthMonoBytes) == 0);
    assert(std::memcmp(heptaBuf[5], heptaBuf[6], kMouthMonoBytes) != 0);
    assert(((heptaApp.mouth1.phaseMs() + kMouth2PhaseOffsetMs) % kMouthCycleMs) ==
           heptaApp.mouth2.phaseMs());
  }
  heptaCtrl.setSwapped(false);

  // Existing eyes 0..4 in HeptaOled are BITWISE IDENTICAL to PentaOled across all 6 apps and Menu!
  XiaoQwiicApp cmpHepta(AppId::Eyes1, 1);
  XiaoQwiicApp cmpPenta(AppId::Eyes1, 1);
  for (AppId appId : {AppId::Eyes1, AppId::Eyes2, AppId::Water, AppId::Orange, AppId::Nesso, AppId::Hello}) {
    cmpHepta.setApp(appId);
    cmpPenta.setApp(appId);
    for (uint32_t t = 2000; t <= 2200; t += 50) {
      cmpHepta.renderDisplays(heptaBuf, heptaCtrl, offPad, t);
      cmpPenta.renderDisplays(pentaBuf, pentaCtrl, offPad, t);
      for (int slot = 0; slot < 5; ++slot) {
        assert(std::memcmp(heptaBuf[slot], pentaBuf[slot], kMonoBytes) == 0);
      }
      if (appId != AppId::Hello) {
        // Mouths continue looping autonomously across all ordinary apps without cropped 128x64 scenes.
        assert(std::memcmp(heptaBuf[5], heptaBuf[6], kMouthMonoBytes) != 0);
      }
    }
  }

  // In Menu: eyes 0..4 render full 128x64 Menu identically to Penta; mouths continue autonomous loop
  // with compact MENU indicator (NOT cropped 128x64 menu!).
  cmpHepta.menu.openMenu();
  cmpPenta.menu.openMenu();
  cmpHepta.renderDisplays(heptaBuf, heptaCtrl, offPad, 2300);
  cmpPenta.renderDisplays(pentaBuf, pentaCtrl, offPad, 2300);
  for (int slot = 0; slot < 5; ++slot) {
    assert(std::memcmp(heptaBuf[slot], pentaBuf[slot], kMonoBytes) == 0);
  }
  assert(std::memcmp(heptaBuf[5], heptaBuf[0], kMouthMonoBytes) != 0);
  assert(std::memcmp(heptaBuf[5], heptaBuf[6], kMouthMonoBytes) != 0);

  // Performance toggle hides mouth overlay without resetting mouth phase or altering y>=13 geometry.
  cmpHepta.setApp(AppId::Eyes1);
  uint8_t mouthHeaderOn[kMaxDisplays][kMonoBytes] = {};
  uint8_t mouthHeaderOff[kMaxDisplays][kMonoBytes] = {};
  cmpHepta.renderDisplays(mouthHeaderOn, heptaCtrl, offPad, 2400);
  const uint32_t phaseBeforePerf = cmpHepta.mouth1.phaseMs();
  cmpHepta.togglePerformance();
  cmpHepta.renderDisplays(mouthHeaderOff, heptaCtrl, offPad, 2400);
  assert(cmpHepta.mouth1.phaseMs() == phaseBeforePerf);
  for (int y = 13; y < 32; ++y) {
    for (int x = 0; x < 128; ++x) {
      assert(mouthPixel(mouthHeaderOn[5], x, y) == mouthPixel(mouthHeaderOff[5], x, y));
      assert(mouthPixel(mouthHeaderOn[6], x, y) == mouthPixel(mouthHeaderOff[6], x, y));
    }
  }

  // Five + ch2 only (HexaOled): Mouth1 absent, slot 5 preserves Mouth2 role (+3100ms offset!).
  Sh1106MuxController ch2OnlyCtrl = makeHexaController(2);
  XiaoQwiicApp ch2OnlyApp(AppId::Eyes1, 1);
  uint8_t ch2OnlyBuf[kMaxDisplays][kMonoBytes] = {};
  ch2OnlyApp.renderDisplays(ch2OnlyBuf, ch2OnlyCtrl, offPad, 1000);
  assert(ch2OnlyApp.mouth2.phaseMs() == kMouth2PhaseOffsetMs);
  assert(std::memcmp(ch2OnlyBuf[5], heptaBuf[5], kMouthMonoBytes) != 0);

  // uint32_t millis wraparound safety across 0xFFFFFFFF -> 0x00000000 for both mouths.
  XiaoQwiicApp wrapMouthApp(AppId::Eyes1, 1);
  uint32_t wrapT = 0xFFFFF800u;
  uint32_t prevPhase1 = 0;
  bool wrappedMouth1 = false;
  for (int step = 0; step < 220; ++step) {
    wrapMouthApp.renderDisplays(heptaBuf, heptaCtrl, offPad, wrapT);
    if (step > 0 && wrapMouthApp.mouth1.phaseMs() < prevPhase1) {
      wrappedMouth1 = true;
    }
    prevPhase1 = wrapMouthApp.mouth1.phaseMs();
    assert(((wrapMouthApp.mouth1.phaseMs() + kMouth2PhaseOffsetMs) % kMouthCycleMs) ==
           wrapMouthApp.mouth2.phaseMs());
    wrapT += 50u;
  }
  assert(wrappedMouth1);

  // 3. Complete worst-case 7-slot telemetry (UINT32_MAX counters on all 7 slots + gamepad + IMU):
  //    status, displays, mouth, and hw pages MUST all fit strictly < 1024 bytes without truncation!
  for (uint8_t i = 0; i < 7; ++i) {
    heptaCtrl.displayStats[i].initialized = (i != 3);
    heptaCtrl.displayStats[i].frameAttempts = 4000000000u + i;
    heptaCtrl.displayStats[i].framesOk = 3999999000u + i;
    heptaCtrl.displayStats[i].i2cErrors = 99999999u;
    heptaCtrl.displayStats[i].consecutiveErrors = (i == 3) ? 255 : 0;
  }
  heptaCtrl.swapped = true;
  heptaCtrl.stats.initialized = true;
  heptaCtrl.stats.frameAttempts = 4294967295u;
  heptaCtrl.stats.framesOk = 4294967290u;
  heptaCtrl.stats.i2cErrors = 699999993u;

  SeesawGamepadController maxPad;
  maxPad.discovery.status = GamepadDiscoveryStatus::UniqueGamepad;
  maxPad.discovery.hasSelected = true;
  maxPad.discovery.selected = {GamepadLocation::MuxChannel, 0x70, 3, 0x50, 5743, 0x88};
  maxPad.stats.connected = true;
  maxPad.input.x = 1023;
  maxPad.input.y = 1023;
  maxPad.input.buttons = 0xffffffffu;
  maxPad.stats.samples = 4294967295u;
  maxPad.stats.errors = 4294967295u;
  maxPad.input.lastSampleMs = 0;

  Lsm6ds3trcImuController maxImu;
  maxImu.discovery.status = ImuDiscoveryStatus::UniqueImu;
  maxImu.discovery.hasSelected = true;
  maxImu.discovery.selected = {ImuLocation::MuxChannel, 0x70, 4, 0x6A, 0x6A};
  maxImu.stats.connected = true;
  maxImu.stats.samples = 4294967295u;
  maxImu.stats.errors = 4294967295u;
  maxImu.stats.staleTimeouts = 4294967295u;

  feather_water::Telemetry tel;
  auto pumpCheck = [&](const char* label) {
    FakePort p;
    tel.pump(p);
    if (p.out.size() >= 1024) {
      std::fprintf(stderr, "Telemetry page %s exceeded 1024: %zu\n", label, p.out.size());
    }
    assert(p.out.size() > 50 && p.out.size() < 1024);
    return p.out;
  };

  formatStatusReport(tel, cmpHepta, heptaCtrl, maxPad, maxImu, 2000000000u);
  const std::string stOut = pumpCheck("status-7");
  assert(stOut.find("I2C status=hepta_oled displays=7 swap=1") != std::string::npos);
  assert(stOut.find("EYES slots=0..4") != std::string::npos);
  assert(stOut.find("DISP idx=5 side=mouth1 loc=0x70:ch4:0x3c ssd 128x32") != std::string::npos);
  assert(stOut.find("DISP idx=6 side=mouth2 loc=0x70:ch2:0x3c ssd 128x32") != std::string::npos);
  assert(stOut.find("MOUTH1 phase=") != std::string::npos);
  assert(stOut.find("XFER ") != std::string::npos);

  formatDisplaysReport(tel, heptaCtrl);
  const std::string dispOut = pumpCheck("displays-7");
  assert(dispOut.find("DISPS status=hepta_oled displays=7 ready=0x77 swap=1") != std::string::npos);
  assert(dispOut.find("DISP idx=0 side=right loc=0x70:ch0:0x3c sh1106 128x64/8p/1024B") != std::string::npos);
  assert(dispOut.find("DISP idx=3 side=fourth loc=0x70:ch1:0x3c ssd1306 128x64/8p/1024B") != std::string::npos);
  assert(dispOut.find("DISP idx=4 side=fifth loc=0x70:ch6:0x3c ssd1306 128x64/8p/1024B") != std::string::npos);
  assert(dispOut.find("DISP idx=5 side=mouth1 loc=0x70:ch4:0x3c ssd1306 128x32/4p/512B") != std::string::npos);
  assert(dispOut.find("DISP idx=6 side=mouth2 loc=0x70:ch2:0x3c ssd1306 128x32/4p/512B") != std::string::npos);

  formatMouthReport(tel, cmpHepta, heptaCtrl);
  const std::string mouthOut = pumpCheck("mouth-7");
  assert(mouthOut.find("MOUTH cycle_ms=9000 offset2_ms=3100") != std::string::npos);
  assert(mouthOut.find("MOUTH1 present=1 idx=5 loc=0x70:ch4:0x3c") != std::string::npos);
  assert(mouthOut.find("MOUTH2 present=1 idx=6 loc=0x70:ch2:0x3c") != std::string::npos);

  formatHwReport(tel, heptaCtrl, maxPad, maxImu);
  const std::string hwOut = pumpCheck("hw-7");
  assert(hwOut.find("DISP idx=5 side=mouth1 loc=0x70:ch4:0x3c drv=ssd1306 128x32 col=0") != std::string::npos);
  assert(hwOut.find("DISP idx=6 side=mouth2 loc=0x70:ch2:0x3c drv=ssd1306 128x32 col=0") != std::string::npos);
  assert(hwOut.find("CAPS bat_gauge=0") != std::string::npos);
}

}  // namespace

int main() {
  testLegacyDisplayMemoryBitLayout();
  testOverlayTwoRowsAndPerformanceToggleDoesNotResetEyes();
  testHelloWorldBorderAndMetadata();
  testSerialCommandsAndStatusReporting();
  testGamepadControlsNeutralIdleAndDisconnectResetInScene();
  testDualOledOnePosePerFrameWinkPokePupilShiftOverlayAndSwap();
  testHeldStickWaitsForReleaseAfterAppSwitch();
  testAllRunnableAppsMirroringWaterImuOrangeNessoAndNoLeak();
  testTripleOledIndependentThirdDreamyEyeAndStability();
  testTripleOledMirroredAppsMenuAndHello();
  testQuadAndPentaIndependentFourthFifthEyesAndTelemetryBudget();
  testHeptaTwoMouthsLoopOffsetBoundsIndependenceAndTelemetry();
  std::puts("PASS SH1106/SSD1306-32/64 page bit layout, 2-row haloed overlay, Performance toggle, all runnable apps, IMU Water/Faces, hepta/hexa/penta/quad/triple/dual/single scenes, two autonomous mouths, swap, gamepad controls, and paged serial diagnostics");
  return 0;
}
