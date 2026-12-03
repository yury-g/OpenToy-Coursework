#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Compile canonical Waveshare 1.47B C++ Scene/AppMenu/ButtonInput headers to WebAssembly."""
from __future__ import annotations

import argparse
import hashlib
import json
import os
import shutil
import shlex
import subprocess
import tempfile
from pathlib import Path

WASM_DIR = Path(__file__).resolve().parent
REPO_ROOT = WASM_DIR.parents[2]
WS147B_ROOT = REPO_ROOT / "projects/waveshare-1.47b"
EYES_ROOT = REPO_ROOT / "projects/animatronic-eyes"

EXPORTED_FUNCTIONS = ",".join(
    [
        "_sim_init",
        "_sim_reset_hardware",
        "_sim_set_boot_pressed",
        "_sim_inject_tap",
        "_sim_inject_hold",
        "_sim_step",
        "_sim_render_now",
        "_sim_set_imu",
        "_sim_trigger_shake",
        "_sim_shortcut_app",
        "_sim_shortcut_persona",
        "_sim_shortcut_action",
        "_sim_rgba_ptr",
        "_sim_rgb565_ptr",
        "_sim_width",
        "_sim_height",
        "_sim_state_json",
        "_sim_catalog_json",
    ]
)

EXPORTED_RUNTIME_METHODS = "HEAPU8,UTF8ToString"


def stage_deps(repo: Path, inc_root: Path) -> dict[Path, Path]:
    original_paths = {}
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
            original_paths[(dst_dir / name).resolve()] = (src_dir / name).resolve()
    return original_paths


def sha256_file(path: Path) -> tuple[int, str]:
    raw = path.read_bytes()
    return len(raw), hashlib.sha256(raw).hexdigest()


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--out-dir",
        type=Path,
        default=WASM_DIR,
        help="Destination directory for ws147b_sim.js, ws147b_sim.wasm, and provenance JSON",
    )
    parser.add_argument(
        "--assertions",
        action="store_true",
        help="Build debug/assertion-checked profile instead of release -O3 -flto",
    )
    args = parser.parse_args()

    emxx = os.environ.get("EMXX") or shutil.which("em++")
    if not emxx:
        raise SystemExit(
            "em++ not found on PATH. Activate an isolated Emscripten SDK first, e.g.:\n"
            "  EMSDK_QUIET=1 source /path/to/emsdk/emsdk_env.sh\n"
            "  python3 devices/waveshare-1.47b/wasm/build_wasm.py"
        )

    out_dir = args.out_dir.resolve()
    out_dir.mkdir(parents=True, exist_ok=True)

    ver_line = subprocess.check_output([emxx, "--version"], text=True).splitlines()[0].strip()

    with tempfile.TemporaryDirectory(prefix="ws147b-wasm-") as tmp:
        tmp_path = Path(tmp)
        inc_deps = tmp_path / "inc"
        original_paths = stage_deps(REPO_ROOT, inc_deps)
        dep_path = tmp_path / "sources.d"

        includes = [
            WS147B_ROOT / "firmware/Waveshare147b",
            inc_deps,
            EYES_ROOT / "firmware/AnimatronicEyes",
            EYES_ROOT / "firmware/NessoEyes",
            EYES_ROOT / "shared/opentoy",
            EYES_ROOT / "shared",
        ]

        obj_path = tmp_path / "ws147b_sim.o"
        js_path = out_dir / "ws147b_sim.js"
        wasm_path = out_dir / "ws147b_sim.wasm"

        opt_flags = ["-g", "-sASSERTIONS"] if args.assertions else ["-O3", "-flto"]
        compile_cmd = [
            emxx,
            "-c",
            "-MMD", "-MF", str(dep_path),
            str(WASM_DIR / "ws147b_sim.cpp"),
            "-o",
            str(obj_path),
            "-std=c++17",
            *(["-O3", "-flto"] if not args.assertions else ["-g"]),
            "-Wall",
            "-Wextra",
            "-Werror",
            f"-ffile-prefix-map={REPO_ROOT}=.",
            f"-ffile-prefix-map={tmp_path}=.",
            *[f"-I{inc}" for inc in includes],
        ]
        subprocess.run(compile_cmd, check=True)

        link_cmd = [
            emxx,
            str(obj_path),
            "-o",
            str(js_path),
            *opt_flags,
            "-sSTRICT",
            "-sEXPORT_ES6",
            "-sENVIRONMENT=web,worker",
            "-sALLOW_MEMORY_GROWTH",
            f"-sEXPORTED_FUNCTIONS={EXPORTED_FUNCTIONS}",
            f"-sEXPORTED_RUNTIME_METHODS={EXPORTED_RUNTIME_METHODS}",
        ]
        subprocess.run(link_cmd, check=True)
        wasm_path.chmod(0o644)
        dep_text = dep_path.read_text().replace(chr(92) + chr(10), " ").partition(":")[2]
        source_hashes = {}
        for dep in shlex.split(dep_text):
            path = Path(dep).resolve()
            path = original_paths.get(path, path)
            if path.is_relative_to(REPO_ROOT):
                source_hashes[str(path.relative_to(REPO_ROOT))] = sha256_file(path)[1]
        source_hashes[str(Path(__file__).resolve().relative_to(REPO_ROOT))] = sha256_file(Path(__file__))[1]
        source_hashes = dict(sorted(source_hashes.items()))

    if not args.assertions:
        js_bytes, js_sha = sha256_file(js_path)
        wasm_bytes, wasm_sha = sha256_file(wasm_path)
        prov = {
            "artifact": "Waveshare 1.47B canonical Scene.h WebAssembly simulation bridge",
            "license": "MIT",
            "compiler": ver_line,
            "reproduce_command": "python3 devices/waveshare-1.47b/wasm/build_wasm.py",
            "contains_firmware_binary_or_keys": False,
            "sources": list(source_hashes),
            "sourceSha256": source_hashes,
            "runtimeLicenses": "RUNTIME-LICENSES.txt",
            "outputs": {
                "ws147b_sim.js": {"bytes": js_bytes, "sha256": js_sha},
                "ws147b_sim.wasm": {"bytes": wasm_bytes, "sha256": wasm_sha},
            },
        }
        (out_dir / "provenance.json").write_text(json.dumps(prov, indent=2) + "\n", encoding="utf-8")
        print(f"Built ws147b_sim.wasm ({wasm_bytes} bytes) and ws147b_sim.js ({js_bytes} bytes)")
    else:
        print(f"Built assertion-checked debug WASM in {out_dir}")

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
