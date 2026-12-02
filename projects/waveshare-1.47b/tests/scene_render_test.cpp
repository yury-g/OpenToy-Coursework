// SPDX-License-Identifier: MIT
#include "Scene.h"
#include "SerialControl.h"
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

using namespace ws147b;

namespace {

struct MockSerial {
  bool connected = true;
  int capacity = 64;
  std::string out;
  explicit operator bool() const { return connected; }
  int availableForWrite() const { return capacity; }
  size_t write(const unsigned char* data, size_t n) {
    assert(n <= size_t(capacity));
    out.append(reinterpret_cast<const char*>(data), n);
    capacity -= int(n);
    return n;
  }
};

void setFreshImu(Qmi8658Adapter& imu,
                 float ax,
                 float ay,
                 float az,
                 float gx,
                 float gy,
                 float gz,
                 uint32_t nowMs) {
  imu.state.present = true;
  imu.state.hasSample = true;
  imu.state.address = 0x6b;
  imu.state.whoAmI = 0x05;
  imu.state.revision = 0x7c;
  imu.state.lastSampleMs = nowMs;
  imu.state.ax = ax;
  imu.state.ay = ay;
  imu.state.az = az;
  imu.state.gx = gx;
  imu.state.gy = gy;
  imu.state.gz = gz;
  ++imu.state.samples;
}

int countLitPixels(const std::vector<uint16_t>& buf, int x0, int y0, int x1, int y1) {
  int lit = 0;
  for (int y = y0; y < y1; ++y) {
    for (int x = x0; x < x1; ++x) {
      if (buf[1 + size_t(y) * kWidth + size_t(x)] != 0) ++lit;
    }
  }
  return lit;
}

void testAll6AppsNativeBoundsOverlayAndPerformance() {
  std::vector<uint16_t> guarded(kPixelCount + 2, 0xdead);
  uint16_t* fb = guarded.data() + 1;
  Scene scene(AppId::Eyes1, 1);
  Qmi8658Adapter imu;
  DiagnosticsSnapshot diag;
  diag.lcdConfigured = true;
  diag.frames = 10;

  // 1. Eyes1 full 320x172 pair: both left and right eyes lit, 2-row overlay visible in top 29px, no guard corruption.
  scene.stepAndRender(fb, imu, diag, 100);
  assert(guarded.front() == 0xdead && guarded.back() == 0xdead);
  assert(countLitPixels(guarded, 20, 32, 150, 160) > 500);
  assert(countLitPixels(guarded, 170, 32, 300, 160) > 500);
  // Status overlay top-left ("EYES1 V0.1.0") and top-right ("BAT --") lit.
  assert(countLitPixels(guarded, 6, 4, 100, 15) > 50);
  assert(countLitPixels(guarded, 260, 4, 315, 15) > 20);
  // Row 2 ("2026-12-02" and "CURIOUS") lit without overlapping.
  assert(countLitPixels(guarded, 6, 17, 90, 28) > 40);
  assert(countLitPixels(guarded, 240, 17, 315, 28) > 30);

  // Performance mode hides overlay while keeping eye geometry identical!
  std::vector<uint16_t> withOverlay = guarded;
  scene.menu.enterPerformance();
  scene.stepAndRender(fb, imu, diag, 100);
  assert(countLitPixels(guarded, 6, 4, 315, 28) == 0);  // Overlay completely hidden.
  for (int y = 32; y < 160; ++y) {
    for (int x = 20; x < 300; ++x) {
      assert(guarded[1 + size_t(y) * kWidth + size_t(x)] ==
             withOverlay[1 + size_t(y) * kWidth + size_t(x)]);
    }
  }
  scene.menu.openMenu();
  scene.menu.closeToPlay();

  // 2. Water: full 320x172 canvas, real IMU tilt moves beads edge-to-edge, offline IMU stops gravity,
  // and Performance toggle does NOT reset Water physics!
  scene.menu.selectApp(AppId::Water);
  uint32_t t = 200;
  for (int i = 0; i < 90; ++i) {
    t += 16;
    // Tilt right: rawAy = +1.0 -> mappedAx = +1.0 -> beads move right toward x=320.
    setFreshImu(imu, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, t);
    scene.stepAndRender(fb, imu, diag, t);
  }
  long long sumX = 0;
  for (int i = 0; i < scene.waterParticles.count(); ++i) sumX += scene.waterParticles.particle(i).x;
  const float meanX = float(sumX) / scene.waterParticles.count() / 256.0f;
  assert(meanX > 200.0f);

  const uint32_t stepsBeforePerf = scene.waterSteps_;
  const auto p0Before = scene.waterParticles.particle(0);
  scene.menu.enterPerformance();
  assert(scene.waterSteps_ == stepsBeforePerf);
  assert(scene.waterParticles.particle(0).x == p0Before.x);
  t += 16;
  setFreshImu(imu, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, t);
  scene.stepAndRender(fb, imu, diag, t);
  assert(scene.waterSteps_ == stepsBeforePerf + 1);
  // Check top-left corner has blue gradient background (even without overlay).
  assert(fb[0] != 0x0000);
  assert(guarded.front() == 0xdead && guarded.back() == 0xdead);

  // Offline IMU -> neutral 0g -> pool coasts to sleep.
  imu.state.present = false;
  for (int i = 0; i < 180; ++i) {
    t += 16;
    scene.stepAndRender(fb, imu, diag, t);
  }
  assert(scene.waterParticles.sleeping());

  // 3. Orange & Nesso distinct namespaces and native 320x172 rendering.
  scene.menu.selectApp(AppId::Orange);
  t += 16;
  setFreshImu(imu, 0.0f, 0.0f, 2.2f, 300.0f, 0.0f, 0.0f, t);  // Shake!
  scene.stepAndRender(fb, imu, diag, t);
  assert(scene.orangeReactions.mood(t) == orange_face_canon::Mood::Startled);
  assert(scene.nessoReactions.mood(t) == nesso_face_canon::Mood::Idle);  // Separate namespace!
  assert(fb[kWidth * 80] == colors::kOrangeBg);

  scene.menu.selectApp(AppId::Nesso);
  t += 16;
  setFreshImu(imu, 0.0f, 0.0f, 2.2f, 300.0f, 0.0f, 0.0f, t);
  scene.stepAndRender(fb, imu, diag, t);
  assert(scene.nessoReactions.mood(t) == nesso_face_canon::Mood::Startled);

  // 4. Eyes2 native doodle rendering.
  scene.menu.selectApp(AppId::Eyes2);
  t += 16;
  scene.stepAndRender(fb, imu, diag, t);
  assert(countLitPixels(guarded, 40, 34, 280, 165) > 200);

  // 5. Hello Diagnostic: edge-to-edge cyan border + 8-swatch color bar.
  scene.menu.selectApp(AppId::Hello);
  scene.menu.enterPerformance();  // Check pure Hello canvas border.
  t += 16;
  scene.stepAndRender(fb, imu, diag, t);
  assert(fb[0] == colors::kCyan && fb[kWidth - 1] == colors::kCyan);
  assert(fb[size_t(kHeight - 1) * kWidth] == colors::kCyan);
  assert(fb[kPixelCount - 1] == colors::kCyan);
  // Red swatch at (12, 34) and green swatch at (49, 34).
  assert(fb[34 * kWidth + 12] == rgb565(255, 0, 0));
  assert(fb[34 * kWidth + 49] == rgb565(0, 255, 0));
  assert(guarded.front() == 0xdead && guarded.back() == 0xdead);
}

void testSerialParserAndBoundedPaginatedReports() {
  SerialCommandParser parser;
  assert(parser.feed('?') == SerialCommand::Status);
  assert(parser.feed('p') == SerialCommand::TogglePerformance);

  auto feedWord = [&](const std::string& w) {
    SerialCommand last = SerialCommand::None;
    for (char c : w) last = parser.feed(uint8_t(c));
    return last;
  };
  assert(feedWord("imu\n") == SerialCommand::ImuReport);
  assert(feedWord("apps\n") == SerialCommand::AppsReport);
  assert(feedWord("hw\n") == SerialCommand::HwReport);
  assert(feedWord("menu\n") == SerialCommand::MenuOpen);
  assert(feedWord("next\n") == SerialCommand::MenuNext);
  assert(feedWord("down\n") == SerialCommand::MenuNext);
  assert(feedWord("ok\n") == SerialCommand::MenuSelect);
  assert(feedWord("back\n") == SerialCommand::MenuBack);
  assert(feedWord("dreamy\n") == SerialCommand::PersonaDreamy);
  assert(feedWord("cheeky\n") == SerialCommand::PersonaCheeky);
  assert(feedWord("imurot\n") == SerialCommand::ImuAxisCycle);
  assert(feedWord("orientation\n") == SerialCommand::OrientationToggle);

  // Overflow resilience: long garbage then valid command after newline.
  for (int i = 0; i < 32; ++i) assert(parser.feed('z') == SerialCommand::None);
  assert(feedWord("status\n") == SerialCommand::None);
  assert(feedWord("status\n") == SerialCommand::Status);

  // Verify every telemetry page fits < 1024 bytes with zero dropped lines!
  Scene scene(AppId::Eyes1, 1);
  Qmi8658Adapter imu;
  setFreshImu(imu, 0.0f, 0.0f, -1.0f, 0.0f, 0.0f, 0.0f, 1000);
  DiagnosticsSnapshot diag;
  diag.lcdConfigured = true;
  diag.frames = 123;
  diag.heapFree = 200000;
  diag.psramFree = 8000000;
  diag.buttonShort = 4;
  diag.buttonLong = 2;

  auto drainPage = [&](auto fn) {
    feather_water::Telemetry tel;
    fn(tel);
    MockSerial port;
    port.capacity = 4096;
    tel.pump(port);
    assert(!tel.pending());
    assert(port.out.size() < 1024u);
    return port.out;
  };

  const std::string st = drainPage([&](auto& q) { formatStatusReport(q, scene, imu, diag, 1000); });
  assert(st.find("WS147B app=EYES1") != std::string::npos);
  assert(st.find("version=0.1.0") != std::string::npos);
  assert(st.find("bat=BAT --") != std::string::npos);
  assert(st.find("CMDS ?:status") != std::string::npos);

  const std::string im = drainPage([&](auto& q) { formatImuReport(q, imu, 1000); });
  assert(im.find("IMU_DETAIL status=ok") != std::string::npos);
  assert(im.find("IMU_CFG sda=48 scl=47") != std::string::npos);

  const std::string ap = drainPage([&](auto& q) { formatAppsReport(q, scene); });
  assert(ap.find("RUNNABLE eyes1") != std::string::npos);
  assert(ap.find("UNAVAILABLE id=camera-eye") != std::string::npos);

  const std::string hw = drainPage([&](auto& q) { formatHwReport(q, scene, imu, diag, 1000); });
  assert(hw.find("HW version=0.1.0") != std::string::npos);
  assert(hw.find("CAPS bat_gauge=0 bat_adc_unqualified=1 spk=0 mic=0 touch=0 camera=0 ble=0 wifi=0") !=
         std::string::npos);
}

}  // namespace

int main() {
  testAll6AppsNativeBoundsOverlayAndPerformance();
  testSerialParserAndBoundedPaginatedReports();
  std::puts("PASS waveshare-1.47b native 320x172 rendering, 2-row overlay, Performance preservation, Water/Orange/Nesso/Hello, and <1024B serial pages");
  return 0;
}
