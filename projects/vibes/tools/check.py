#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Host verification suite for The Vibes Are People OpenToy project."""
from __future__ import annotations

import hashlib
import json
import os
import shlex
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = ROOT.parents[1]


def main() -> int:
    # 1. Validate catalog, schema, devices, and deterministic metadata header
    subprocess.run([sys.executable, str(REPO_ROOT / "library/visual-techniques/tools/validate_catalog.py")], check=True)

    # 2. Run C++14 ASan/UBSan host engine, benchmark, UI/pagination, and WASM-bridge tests
    cxx = shlex.split(os.environ.get("CXX", "clang++"))
    with tempfile.TemporaryDirectory(prefix="vibes-host-tests-") as tmp:
        tmp_path = Path(tmp)
        for name in ("vibes_engine_test.cpp", "vibes_ui_test.cpp"):
            exe = tmp_path / name.replace(".cpp", "")
            subprocess.run(
                [
                    *cxx,
                    "-std=c++14",
                    "-Wall",
                    "-Wextra",
                    "-Werror",
                    "-fsanitize=address,undefined",
                    "-O2",
                    str(ROOT / "tests" / name),
                    "-o",
                    str(exe),
                ],
                check=True,
            )
            subprocess.run([str(exe)], check=True)

        # Compile and exercise wasm/vibes_sim.cpp natively under ASan/UBSan
        bridge_driver = tmp_path / "bridge_driver.cpp"
        bridge_driver.write_text(
            r"""
#include <cassert>
#include <cstring>
#include <string>
extern "C" {
int vibes_init(int w, int h);
void vibes_step(unsigned dt);
const unsigned char* vibes_rgba_ptr();
void vibes_set_mode(int mode);
void vibes_select_scene(int idx);
void vibes_select_algo(int idx);
void vibes_set_param(int idx, int val);
void vibes_open_info();
void vibes_info_page(int d);
void vibes_return_back();
const char* vibes_state_json();
const char* vibes_catalog_json();
const char* vibes_info_pages_json(int cols, int rows);
}
int main() {
  assert(vibes_init(400, 300) == 1);
  assert(vibes_rgba_ptr() != nullptr);
  std::string cat = vibes_catalog_json();
  assert(cat.find("\"id\":\"lenticular\"") != std::string::npos);
  vibes_set_mode(1);
  vibes_select_scene(11);
  vibes_select_algo(3);
  vibes_set_param(0, 75);
  vibes_step(40);
  vibes_open_info();
  std::string pages = vibes_info_pages_json(40, 10);
  assert(pages.find("US1128979A") != std::string::npos);
  vibes_info_page(1);
  vibes_return_back();
  std::string st = vibes_state_json();
  assert(st.find("\"sceneId\":\"lenticular\"") != std::string::npos);
  return 0;
}
""",
            encoding="utf-8",
        )
        bridge_exe = tmp_path / "bridge_driver"
        includes = [
            f"-I{ROOT / 'engine'}",
            f"-I{REPO_ROOT / 'projects/dither-gallery/engine'}",
            f"-I{REPO_ROOT / 'projects/animatronic-eyes/shared'}",
        ]
        subprocess.run(
            [
                *cxx,
                "-std=c++17",
                "-Wall",
                "-Wextra",
                "-Werror",
                "-fsanitize=address,undefined",
                "-g",
                *includes,
                str(ROOT / "wasm/vibes_sim.cpp"),
                str(bridge_driver),
                "-o",
                str(bridge_exe),
            ],
            check=True,
        )
        subprocess.run([str(bridge_exe)], check=True)
        print("PASS vibes_sim.cpp native C++17 ASan/UBSan bridge smoke test")
        fps_exe = tmp_path / "bridge_fps"
        subprocess.run([
            *cxx, "-std=c++17", "-Wall", "-Wextra", "-Werror", "-O2",
            "-fsanitize=address,undefined", *includes,
            str(ROOT / "wasm/vibes_sim.cpp"), str(ROOT / "tests/vibes_bridge_test.cpp"),
            "-o", str(fps_exe),
        ], check=True)
        subprocess.run([str(fps_exe)], check=True)
        print("PASS browser submission clock, FPS isolation and static/hold bridge tests")

    # 3. Verify static WASM provenance & hashes
    prov_path = ROOT / "viewer/wasm/provenance.json"
    prov = json.loads(prov_path.read_text(encoding="utf-8"))
    if prov.get("contains_firmware_binary_or_keys") is not False:
        raise SystemExit("Invalid contains_firmware_binary_or_keys flag")
    for rel, expected in prov["sourceSha256"].items():
        actual = hashlib.sha256((REPO_ROOT / rel).read_bytes()).hexdigest()
        if actual != expected:
            raise SystemExit(f"Stale WASM source {rel}; rebuild projects/vibes/wasm/build_wasm.py")
    for fname, meta in prov["outputs"].items():
        fpath = ROOT / "viewer/wasm" / fname
        raw = fpath.read_bytes()
        if len(raw) != meta["bytes"] or hashlib.sha256(raw).hexdigest() != meta["sha256"]:
            raise SystemExit(f"WASM output digest mismatch: {fname}")
    print("PASS Vibes WASM provenance & source hashes verified")

    # 4. Verify generated media exists & no private host paths leaked
    for media in ("vibes-hero.png", "vibes-lenticular-model.png", "vibes-contact-sheet.png", "vibes-demo.gif"):
        if not (ROOT / "docs/images" / media).is_file():
            raise SystemExit(f"Missing generated preview media: {media}")

    private_prefix = b"/" + b"Users/"
    for fp in ROOT.rglob("*"):
        if fp.is_file() and fp.suffix not in {".png", ".gif", ".wasm"}:
            if private_prefix in fp.read_bytes():
                raise SystemExit(f"Private host path leaked into {fp.relative_to(REPO_ROOT)}")
    print("PASS all Vibes host checks, WASM provenance, and leak scan")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
