// SPDX-License-Identifier: MIT
#include "Scene.h"
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

using namespace ws147b;

namespace {

void setFakeImu(Qmi8658Adapter& imu, float ax, float ay, float az, float gx, uint32_t nowMs) {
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
  ++imu.state.samples;
}

void writeRawRgb565(const std::filesystem::path& outPath, const std::vector<uint16_t>& fb) {
  std::ofstream ofs(outPath, std::ios::binary);
  ofs.write(reinterpret_cast<const char*>(fb.data()),
            static_cast<std::streamsize>(fb.size() * sizeof(uint16_t)));
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 2) {
    std::fprintf(stderr, "Usage: %s <out_dir>\n", argv[0]);
    return 1;
  }
  const std::filesystem::path outDir(argv[1]);
  std::filesystem::create_directories(outDir);

  std::vector<uint16_t> fb(kPixelCount, 0);
  DiagnosticsSnapshot diag;
  diag.lcdConfigured = true;
  diag.spiClockHz = kSpiClockHz;
  diag.frames = 120;
  diag.buttonShort = 3;
  diag.buttonLong = 1;

  // 1. Eyes1 (Curious)
  {
    Scene scene(AppId::Eyes1, 1);
    Qmi8658Adapter imu;
    for (uint32_t t = 50; t <= 450; t += 50) scene.stepAndRender(fb.data(), imu, diag, t);
    writeRawRgb565(outDir / "eyes1-curious.raw", fb);
  }

  // 2. Common Menu (Root)
  {
    Scene scene(AppId::Eyes1, 1);
    Qmi8658Adapter imu;
    setFakeImu(imu, -0.05f, 0.02f, -0.99f, 0.0f, 500);
    scene.menu.openMenu();
    scene.stepAndRender(fb.data(), imu, diag, 500);
    writeRawRgb565(outDir / "menu-root.raw", fb);
  }

  // 3. Eyes2 (Doodle)
  {
    Scene scene(AppId::Eyes2, 1);
    Qmi8658Adapter imu;
    for (uint32_t t = 16; t <= 1800; t += 32) scene.stepAndRender(fb.data(), imu, diag, t);
    writeRawRgb565(outDir / "eyes2-doodle.raw", fb);
  }

  // 4. Gravity Water (tilted right & slightly shaken)
  {
    Scene scene(AppId::Water, 1);
    Qmi8658Adapter imu;
    uint32_t t = 100;
    for (int i = 0; i < 65; ++i) {
      t += 16;
      setFakeImu(imu, -0.45f, 0.72f, -0.50f, i == 30 ? 280.0f : 5.0f, t);
      scene.stepAndRender(fb.data(), imu, diag, t);
    }
    writeRawRgb565(outDir / "water.raw", fb);
  }

  // 5. Orange Face (happy smile/gaze)
  {
    Scene scene(AppId::Orange, 1);
    Qmi8658Adapter imu;
    scene.triggerTickle(0x010u, 200);
    for (uint32_t t = 200; t <= 500; t += 30) {
      setFakeImu(imu, -0.25f, 0.35f, -0.90f, 0.0f, t);
      scene.stepAndRender(fb.data(), imu, diag, t);
    }
    writeRawRgb565(outDir / "orange-face.raw", fb);
  }

  // 6. Nesso Face
  {
    Scene scene(AppId::Nesso, 1);
    Qmi8658Adapter imu;
    scene.triggerTickle(0x001u, 200);
    for (uint32_t t = 200; t <= 500; t += 30) {
      setFakeImu(imu, 0.0f, 0.0f, -1.0f, 0.0f, t);
      scene.stepAndRender(fb.data(), imu, diag, t);
    }
    writeRawRgb565(outDir / "nesso-face.raw", fb);
  }

  // 7. Hello / Hardware Diagnostic
  {
    Scene scene(AppId::Hello, 1);
    Qmi8658Adapter imu;
    setFakeImu(imu, 0.02f, -0.01f, -1.00f, 0.0f, 1200);
    scene.stepAndRender(fb.data(), imu, diag, 1200);
    writeRawRgb565(outDir / "hello-diag.raw", fb);
  }

  return 0;
}
