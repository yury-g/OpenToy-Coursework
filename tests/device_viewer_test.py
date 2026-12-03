# SPDX-License-Identifier: MIT
"""Automated tests for the reusable OpenToy Three.js device viewer and Waveshare 1.47B WASM bridge."""
from __future__ import annotations

import hashlib
import json
import math
import os
import re
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DEV_DIR = ROOT / "devices/waveshare-1.47b"
SHARED_DIR = ROOT / "devices/shared"

SIM_BRIDGE_TEST_CPP = r"""
#include <cassert>
#include <cstdint>
#include <cstring>
#include <string>

extern "C" {
void sim_init(int bootHeldAtReset);
void sim_reset_hardware(int bootHeldAtReset);
void sim_set_boot_pressed(int pressed);
void sim_inject_tap();
void sim_inject_hold();
int sim_step(uint32_t deltaMs);
void sim_render_now();
void sim_set_imu(int online, float tiltX, float tiltY);
void sim_trigger_shake();
void sim_shortcut_app(int appId);
void sim_shortcut_persona(int personaId);
void sim_shortcut_action(int actionId);
const uint8_t* sim_rgba_ptr();
const uint16_t* sim_rgb565_ptr();
int sim_width();
int sim_height();
const char* sim_state_json();
const char* sim_catalog_json();
}

static bool hasField(const char* json, const char* needle) {
  return std::strstr(json, needle) != nullptr;
}

int main() {
  assert(sim_width() == 320);
  assert(sim_height() == 172);

  // 1. Canonical catalog metadata from firmware headers
  const std::string cat = sim_catalog_json();
  assert(cat.find("\"version\":\"0.1.0\"") != std::string::npos);
  assert(cat.find("\"created\":\"2026-12-02\"") != std::string::npos);
  assert(cat.find("\"batteryText\":\"BAT --\"") != std::string::npos);
  assert(cat.find("\"RETURN TO PLAY\"") != std::string::npos);
  assert(cat.find("\"NEARBY BUDDY N/A\"") != std::string::npos);
  assert(cat.find("\"CAMERA EYE N/A\"") != std::string::npos);

  // 2. Normal boot & RGB565 -> RGBA8888 exact pixel conversion
  sim_init(0);
  assert(hasField(sim_state_json(), "\"appShort\":\"EYES1\""));
  assert(hasField(sim_state_json(), "\"personaName\":\"CURIOUS\""));
  assert(hasField(sim_state_json(), "\"headerVisible\":true"));
  assert(hasField(sim_state_json(), "\"buttonBootIgnored\":false"));

  const uint16_t* fb565 = sim_rgb565_ptr();
  const uint8_t* rgba = sim_rgba_ptr();
  for (int i = 0; i < 320 * 172; ++i) {
    const uint16_t c = fb565[i];
    assert(rgba[i * 4 + 0] == uint8_t(((c >> 11) & 31u) * 255u / 31u));
    assert(rgba[i * 4 + 1] == uint8_t(((c >> 5) & 63u) * 255u / 63u));
    assert(rgba[i * 4 + 2] == uint8_t((c & 31u) * 255u / 31u));
    assert(rgba[i * 4 + 3] == 255u);
  }

  // 3. < 30 ms bounce rejected; short < 800 ms taps cycle all 6 apps
  sim_set_boot_pressed(1);
  assert(sim_step(20) == 0);
  sim_set_boot_pressed(0);
  assert(sim_step(50) == 0);
  assert(hasField(sim_state_json(), "\"activeApp\":0"));

  const char* expectedApps[6] = {"EYES2", "WATER", "ORANGE", "NESSO", "HELLO", "EYES1"};
  for (int i = 0; i < 6; ++i) {
    sim_set_boot_pressed(1);
    assert(sim_step(120) == 0);  // > 30 ms debounce, < 800 ms hold
    sim_set_boot_pressed(0);
    const int ev = sim_step(50);
    assert(ev == 1);  // ShortPress on debounced release
    std::string pat = std::string("\"appShort\":\"") + expectedApps[i] + "\"";
    assert(hasField(sim_state_json(), pat.c_str()));
  }

  // 4. Hold >= 800 ms opens Menu once and is strictly release-gated
  sim_set_boot_pressed(1);
  const int holdEv = sim_step(860);
  assert(holdEv == 2);
  assert(hasField(sim_state_json(), "\"menuPage\":\"ROOT\""));
  assert(hasField(sim_state_json(), "\"focus\":0"));
  // Continuing to hold must not repeat LongHold
  assert(sim_step(1000) == 0);
  // Releasing must not emit ShortPress or move focus off 0
  sim_set_boot_pressed(0);
  assert(sim_step(60) == 0);
  assert(hasField(sim_state_json(), "\"menuPage\":\"ROOT\""));
  assert(hasField(sim_state_json(), "\"focus\":0"));

  // 5. Navigate APPS -> unavailable app detail card -> BACK via BOOT taps/holds
  sim_inject_tap();
  assert(sim_step(140) == 1);  // Focus 1 = APPS
  assert(hasField(sim_state_json(), "\"focus\":1"));
  sim_inject_hold();
  assert(sim_step(920) == 2);  // Enter APPS submenu
  assert(hasField(sim_state_json(), "\"menuPage\":\"APPS\""));

  // Move 6 taps from index 0 to index 6 (first unavailable app: nearby-buddy)
  for (int i = 0; i < 6; ++i) {
    sim_inject_tap();
    assert(sim_step(140) == 1);
  }
  assert(hasField(sim_state_json(), "\"focus\":6"));
  sim_inject_hold();
  assert(sim_step(920) == 2);
  assert(hasField(sim_state_json(), "\"detailCatalogIdx\":0"));
  assert(hasField(sim_state_json(), "\"unavailableId\":\"nearby-buddy\""));
  assert(hasField(sim_state_json(), "\"unavailableReason1\":\"NO BLE PEER OR\""));

  // Hold on BACK returns from detail card to APPS index 6
  sim_inject_hold();
  assert(sim_step(920) == 2);
  assert(hasField(sim_state_json(), "\"detailCatalogIdx\":-1"));
  assert(hasField(sim_state_json(), "\"focus\":6"));

  // 6. Performance mode hides overlay without breaking restore hold
  sim_shortcut_app(2);  // Water
  sim_set_imu(1, 0.65f, 0.35f);
  sim_step(320);
  sim_shortcut_action(5);  // Toggle Performance ON
  assert(hasField(sim_state_json(), "\"headerVisible\":false"));
  assert(hasField(sim_state_json(), "\"performanceMode\":true"));

  // Hold >= 800 ms restores overlay and opens Menu without cycling app on release
  sim_set_boot_pressed(1);
  assert(sim_step(860) == 2);
  sim_set_boot_pressed(0);
  assert(sim_step(60) == 0);
  assert(hasField(sim_state_json(), "\"headerVisible\":true"));
  assert(hasField(sim_state_json(), "\"menuPage\":\"ROOT\""));
  assert(hasField(sim_state_json(), "\"activeApp\":2"));

  // 7. Orientation ROT1 <-> ROT3 and IMU offline 0g
  sim_shortcut_action(6);
  assert(hasField(sim_state_json(), "\"orientation\":\"ROT3\""));
  sim_set_imu(0, 0.5f, 0.5f);
  assert(hasField(sim_state_json(), "\"imuOnline\":false"));
  assert(hasField(sim_state_json(), "\"imuStatus\":\"offline\""));

  // 8. Hardware RESET boundary & Boot-Held GPIO0 gate preservation
  sim_reset_hardware(1);  // BOOT held across hardware reset
  assert(hasField(sim_state_json(), "\"activeApp\":0"));
  assert(hasField(sim_state_json(), "\"playing\":true"));
  assert(hasField(sim_state_json(), "\"buttonBootIgnored\":true"));
  // Holding across >= 800 ms while boot-gated must NOT open menu
  assert(sim_step(1100) == 0);
  assert(hasField(sim_state_json(), "\"playing\":true"));
  assert(hasField(sim_state_json(), "\"buttonLong\":0"));
  // Releasing clears boot-held gate without emitting ShortPress
  sim_set_boot_pressed(0);
  assert(sim_step(60) == 0);
  assert(hasField(sim_state_json(), "\"buttonBootIgnored\":false"));
  assert(hasField(sim_state_json(), "\"activeApp\":0"));
  assert(hasField(sim_state_json(), "\"buttonShort\":0"));

  // Fresh tap after release now cycles normally to EYES2
  sim_inject_tap();
  assert(sim_step(140) == 1);
  assert(hasField(sim_state_json(), "\"activeApp\":1"));

  return 0;
}
"""


def stage_firmware_deps(repo: Path, inc_root: Path) -> None:
    staged = [
        (
            repo / "projects/gravity-water/firmware/GravityWaterNesso/src/fluid",
            inc_root / "deps/fluid",
            ["Particles.h", "Gravity.h", "Motion.h"],
        ),
        (
            repo / "projects/gravity-water/firmware/GravityWaterNesso",
            inc_root / "deps/water",
            ["NessoPixels.h"],
        ),
        (
            repo / "projects/orange-face/firmware/OrangeFace",
            inc_root / "deps/orange",
            ["Reactions.h", "Orientation.h"],
        ),
        (
            repo / "projects/nesso-n1/firmware/NessoFace",
            inc_root / "deps/nesso",
            ["Reactions.h", "Orientation.h"],
        ),
        (
            repo / "projects/waveshare-1.69/firmware/Curious169",
            inc_root / "deps/imu",
            ["Qmi8658.h"],
        ),
    ]
    for src_dir, dst_dir, names in staged:
        dst_dir.mkdir(parents=True, exist_ok=True)
        for name in names:
            shutil.copy2(src_dir / name, dst_dir / name)


class DeviceViewerTests(unittest.TestCase):
    def test_manifest_dimensions_uv_and_no_bezel_clipping(self):
        manifest = json.loads((DEV_DIR / "manifest.json").read_text(encoding="utf-8"))
        self.assertEqual(manifest["units"], "mm")
        self.assertEqual(manifest["id"], "waveshare-1.47b")
        self.assertFalse(manifest["capabilities"]["touchscreen"])
        self.assertFalse(manifest["capabilities"]["audio"])
        self.assertFalse(manifest["capabilities"]["camera"])
        self.assertIn("BAT --", manifest["capabilities"]["battery"])

        prov = manifest["provenance"]
        self.assertRegex(prov["dimensionCheckedAt"], r"^\d{4}-\d{2}-\d{2}T\d{2}:\d{2}:\d{2}Z$")
        self.assertEqual(prov["vendorCadArchive"]["status"], "linked_only")

        dims = manifest["sourcedDimensionsMm"]
        self.assertAlmostEqual(dims["pcbLengthX"], 36.37)
        self.assertAlmostEqual(dims["pcbWidthY"], 20.32)
        self.assertAlmostEqual(dims["headerRowSpacingY"], 17.78)
        self.assertAlmostEqual(dims["headerPinPitchX"], 2.54)
        self.assertEqual(dims["headerPinsPerRow"], 9)
        self.assertEqual(dims["mountingThread"], "M2")

        scr = manifest["screen"]
        self.assertFalse(scr["touch"])
        self.assertEqual(scr["nativePortraitPx"], [172, 320])
        self.assertEqual(scr["rendererLandscapePx"], [320, 172])
        self.assertFalse(scr["uv"]["textureFlipY"])

        rot1 = scr["uv"]["orientations"]["ROT1"]
        rot3 = scr["uv"]["orientations"]["ROT3"]
        self.assertEqual(rot1["topLeft"], [0, 0])
        self.assertEqual(rot1["bottomRight"], [1, 1])
        self.assertEqual(rot3["topLeft"], [1, 1])
        self.assertEqual(rot3["bottomRight"], [0, 0])

        # Verify active 32.35 x 17.39 mm screen rectangle lies strictly inside rounded 36.37 x 20.32 mm bezel
        cx, cy, _ = scr["planeTransformMm"]["center"]
        sw, sh = scr["planeTransformMm"]["size"]
        bezel = manifest["geometry"]["displayBezel"]
        hx = bezel["lengthX"] / 2.0
        hy = bezel["widthY"] / 2.0
        r = bezel["cornerRadius"]
        for sx in (cx - sw / 2.0, cx + sw / 2.0):
            for sy in (cy - sh / 2.0, cy + sh / 2.0):
                self.assertLess(abs(sx), hx)
                self.assertLess(abs(sy), hy)
                dx = max(0.0, abs(sx) - (hx - r))
                dy = max(0.0, abs(sy) - (hy - r))
                self.assertLess(
                    math.hypot(dx, dy),
                    r,
                    f"Screen corner ({sx}, {sy}) clips rounded bezel radius {r}",
                )

    def test_export_rejects_stale_renderer_sources(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            (root / "tools").mkdir()
            shutil.copy2(ROOT / "tools/build_interactive_viewers.py", root / "tools")
            provenance = root / "devices/example/wasm/provenance.json"
            provenance.parent.mkdir(parents=True)
            provenance.write_text(json.dumps({"sourceSha256": {"renderer.h": "0" * 64}}))
            (root / "renderer.h").write_text("changed renderer")
            result = subprocess.run([sys.executable, str(root / "tools/build_interactive_viewers.py"),
                                     "--output", str(root / "site")], capture_output=True, text=True)
            self.assertNotEqual(result.returncode, 0)
            self.assertIn("Stale viewer WASM: renderer.h", result.stderr)

    def test_wasm_provenance_and_vendored_three_hashes(self):
        prov = json.loads((DEV_DIR / "wasm/provenance.json").read_text(encoding="utf-8"))
        self.assertFalse(prov["contains_firmware_binary_or_keys"])
        self.assertTrue(prov["sourceSha256"])
        self.assertEqual(set(prov["sources"]), set(prov["sourceSha256"]))
        for rel, expected in prov["sourceSha256"].items():
            self.assertEqual(hashlib.sha256((ROOT / rel).read_bytes()).hexdigest(), expected,
                             f"Stale WASM source: {rel}; rerun build_wasm.py")
        for fname, meta in prov["outputs"].items():
            fpath = DEV_DIR / "wasm" / fname
            self.assertTrue(fpath.is_file(), f"Missing {fpath}")
            raw = fpath.read_bytes()
            self.assertEqual(len(raw), meta["bytes"])
            self.assertEqual(hashlib.sha256(raw).hexdigest(), meta["sha256"])

        third_party = (SHARED_DIR / "vendor/THIRD-PARTY.md").read_text(encoding="utf-8")
        self.assertTrue((SHARED_DIR / "vendor/THREE-LICENSE.txt").is_file())
        matched = 0
        for line in third_party.splitlines():
            m = re.match(r"^\|\s*`([^`]+)`\s*\|\s*`(\d+)`\s*\|\s*`([0-9a-f]{64})`\s*\|", line)
            if m:
                fname, exp_len, exp_sha = m.group(1), int(m.group(2)), m.group(3)
                raw = (SHARED_DIR / "vendor" / fname).read_bytes()
                self.assertEqual(len(raw), exp_len)
                self.assertEqual(hashlib.sha256(raw).hexdigest(), exp_sha)
                matched += 1
        self.assertEqual(matched, 3)

    def test_no_private_paths_or_vendor_cad_in_viewer_files(self):
        scan_roots = [
            ROOT / "devices",
            ROOT / "projects/waveshare-1.47b",
            ROOT / "hardware/waveshare-1.47b",
            ROOT / "docs/INTERACTIVE-VIEWERS.md",
        ]
        forbidden_Exts = {".stp", ".step", ".dwg", ".dxf", ".zip"}
        for base in scan_roots:
            files = [base] if base.is_file() else [p for p in base.rglob("*") if p.is_file()]
            for fp in files:
                if fp.name == ".DS_Store":
                    continue
                private_prefix = b"/" + b"Users/"
                if fp != Path(__file__).resolve():
                    self.assertNotIn(
                        private_prefix,
                        fp.read_bytes(),
                        f"Private host path leaked into {fp.relative_to(ROOT)}",
                    )
                if fp.is_relative_to(ROOT / "devices") or fp.is_relative_to(ROOT / "hardware/waveshare-1.47b"):
                    self.assertNotIn(
                        fp.suffix.lower(),
                        forbidden_Exts,
                        f"Unlicensed CAD/archive file must stay linked-only: {fp.relative_to(ROOT)}",
                    )

    def test_cpp_simulation_bridge_debouncer_menu_and_reset_gate(self):
        cxx = os.environ.get("CXX", "clang++")
        ws_root = ROOT / "projects/waveshare-1.47b"
        eyes_root = ROOT / "projects/animatronic-eyes"
        with tempfile.TemporaryDirectory(prefix="ws147b-bridge-test-") as tmp:
            tmp_path = Path(tmp)
            inc_deps = tmp_path / "inc"
            stage_firmware_deps(ROOT, inc_deps)
            harness_cpp = tmp_path / "bridge_test.cpp"
            harness_cpp.write_text(SIM_BRIDGE_TEST_CPP, encoding="utf-8")
            exe = tmp_path / "bridge_test"

            includes = [
                ws_root / "firmware/Waveshare147b",
                inc_deps,
                eyes_root / "firmware/AnimatronicEyes",
                eyes_root / "firmware/NessoEyes",
                eyes_root / "shared/opentoy",
                eyes_root / "shared",
            ]
            subprocess.run(
                [
                    cxx,
                    "-std=c++17",
                    "-Wall",
                    "-Wextra",
                    "-Werror",
                    "-fsanitize=address,undefined",
                    "-g",
                    *[f"-I{inc}" for inc in includes],
                    str(DEV_DIR / "wasm/ws147b_sim.cpp"),
                    str(harness_cpp),
                    "-o",
                    str(exe),
                ],
                check=True,
            )
            subprocess.run([str(exe)], check=True)

    def test_pages_export_includes_waveshare_viewer_and_rewrites_links(self):
        with tempfile.TemporaryDirectory(prefix="opentoy-pages-test-") as tmp:
            out_dir = Path(tmp) / "site"
            subprocess.run(
                [sys.executable, str(ROOT / "tools/build_interactive_viewers.py"), "--output", str(out_dir)],
                check=True,
            )
            exported_html = out_dir / "devices/waveshare-1.47b/index.html"
            self.assertTrue(exported_html.is_file())
            self.assertTrue((out_dir / "devices/waveshare-1.47b/manifest.json").is_file())
            self.assertTrue((out_dir / "devices/waveshare-1.47b/adapter.js").is_file())
            self.assertTrue((out_dir / "devices/waveshare-1.47b/wasm/ws147b_sim.wasm").is_file())
            self.assertTrue((out_dir / "devices/shared/device-viewer.js").is_file())
            self.assertFalse((out_dir / "devices/waveshare-1.47b/wasm/ws147b_sim.cpp").exists())
            self.assertFalse((out_dir / "devices/waveshare-1.47b/tools").exists())

            html_text = exported_html.read_text(encoding="utf-8")
            self.assertIn(
                "https://github.com/yury-g/OpenToy-Coursework/blob/main/projects/waveshare-1.47b/README.md",
                html_text,
            )
            self.assertIn('href="../../LICENSE.txt"', html_text)


if __name__ == "__main__":
    unittest.main()
