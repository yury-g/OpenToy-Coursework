#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Compile canonical VibesApp + VibesEngine + DitherEngine C++ headers to static WebAssembly."""
from __future__ import annotations

import argparse
import hashlib
import json
import os
import shlex
import shutil
import subprocess
import tempfile
from pathlib import Path

WASM_DIR = Path(__file__).resolve().parent
VIBES_ROOT = WASM_DIR.parent
REPO_ROOT = VIBES_ROOT.parents[1]
DEFAULT_OUT = VIBES_ROOT / "viewer/wasm"

EXPORTED_FUNCTIONS = ",".join(
    [
        "_vibes_init",
        "_vibes_reset",
        "_vibes_step",
        "_vibes_clock",
        "_vibes_present",
        "_vibes_render_now",
        "_vibes_rgba_ptr",
        "_vibes_width",
        "_vibes_height",
        "_vibes_set_mode",
        "_vibes_select_scene",
        "_vibes_select_algo",
        "_vibes_set_param",
        "_vibes_select_param",
        "_vibes_set_playing",
        "_vibes_randomize",
        "_vibes_set_overlay",
        "_vibes_set_autoplay",
        "_vibes_open_info",
        "_vibes_info_page",
        "_vibes_return_back",
        "_vibes_menu_open",
        "_vibes_menu_activate",
        "_vibes_key_event",
        "_vibes_state_json",
        "_vibes_catalog_json",
        "_vibes_info_pages_json",
    ]
)

EXPORTED_RUNTIME_METHODS = "HEAPU8,UTF8ToString"


def sha256_file(path: Path) -> tuple[int, str]:
    raw = path.read_bytes()
    return len(raw), hashlib.sha256(raw).hexdigest()


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out-dir", type=Path, default=DEFAULT_OUT)
    parser.add_argument("--assertions", action="store_true")
    args = parser.parse_args()

    emxx = os.environ.get("EMXX") or shutil.which("em++")
    if not emxx:
        raise SystemExit(
            "em++ not found on PATH. Source Emscripten 7.0.1 first, e.g.:\n"
            "  EMSDK_QUIET=1 source /path/to/emsdk/emsdk_env.sh\n"
            "  python3 projects/vibes/wasm/build_wasm.py"
        )

    out_dir = args.out_dir.resolve()
    out_dir.mkdir(parents=True, exist_ok=True)
    ver_line = subprocess.check_output([emxx, "--version"], text=True).splitlines()[0].strip()

    with tempfile.TemporaryDirectory(prefix="vibes-wasm-") as tmp:
        tmp_path = Path(tmp)
        dep_path = tmp_path / "sources.d"
        includes = [
            VIBES_ROOT / "engine",
            REPO_ROOT / "projects/dither-gallery/engine",
            REPO_ROOT / "projects/animatronic-eyes/shared",
        ]
        obj_path = tmp_path / "vibes_sim.o"
        js_path = out_dir / "vibes_sim.js"
        wasm_path = out_dir / "vibes_sim.wasm"

        opt_flags = ["-g", "-sASSERTIONS"] if args.assertions else ["-O3", "-flto"]
        compile_cmd = [
            emxx,
            "-c",
            "-MMD", "-MF", str(dep_path),
            str(WASM_DIR / "vibes_sim.cpp"),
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

        dep_text = dep_path.read_text().replace("\\\n", " ").partition(":")[2]
        source_hashes = {}
        for dep in shlex.split(dep_text):
            path = Path(dep).resolve()
            if path.is_relative_to(REPO_ROOT):
                source_hashes[str(path.relative_to(REPO_ROOT))] = sha256_file(path)[1]
        source_hashes[str(Path(__file__).resolve().relative_to(REPO_ROOT))] = sha256_file(Path(__file__))[1]
        source_hashes[str((REPO_ROOT / "library/visual-techniques/catalog.json").relative_to(REPO_ROOT))] = sha256_file(
            REPO_ROOT / "library/visual-techniques/catalog.json"
        )[1]
        source_hashes = dict(sorted(source_hashes.items()))

    rt_src = REPO_ROOT / "devices/waveshare-1.47b/wasm/RUNTIME-LICENSES.txt"
    if rt_src.is_file():
        shutil.copy2(rt_src, out_dir / "RUNTIME-LICENSES.txt")

    if not args.assertions:
        js_bytes, js_sha = sha256_file(js_path)
        wasm_bytes, wasm_sha = sha256_file(wasm_path)
        prov = {
            "artifact": "The Vibes Are People OpenToy canonical C++ WebAssembly simulation bridge",
            "license": "MIT",
            "compiler": ver_line,
            "reproduce_command": "python3 projects/vibes/wasm/build_wasm.py",
            "contains_firmware_binary_or_keys": False,
            "sources": list(source_hashes),
            "sourceSha256": source_hashes,
            "runtimeLicenses": "RUNTIME-LICENSES.txt",
            "outputs": {
                "vibes_sim.js": {"bytes": js_bytes, "sha256": js_sha},
                "vibes_sim.wasm": {"bytes": wasm_bytes, "sha256": wasm_sha},
            },
        }
        (out_dir / "provenance.json").write_text(json.dumps(prov, indent=2) + "\n", encoding="utf-8")
        print(f"Built vibes_sim.wasm ({wasm_bytes} bytes) and vibes_sim.js ({js_bytes} bytes)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
