#!/usr/bin/env python3
"""Compile Inkplate2DitherDemo for Soldered Inkplate 2 into an external build directory.

This script builds only and NEVER uploads or erases flash.
"""
from __future__ import annotations

import argparse
import hashlib
import os
import platform
import shutil
import subprocess
import sys
from pathlib import Path

PROJ = Path(__file__).resolve().parents[1]
SKETCH_DIR = PROJ / "firmware" / "Inkplate2DitherDemo"
FQBN = "Inkplate_Boards:esp32:Inkplate2:PartitionScheme=huge_app"


def find_arm64_esptool_dir() -> Path | None:
    """On Apple Silicon macOS, Inkplate_Boards 8.1.0 bundles x86_64 esptool; use arm64 if available."""
    if platform.system() != "Darwin" or platform.machine() != "arm64":
        return None
    base = Path.home() / "Library" / "Arduino15" / "packages" / "esp32" / "tools" / "esptool_py"
    if not base.exists():
        return None
    for candidate in sorted(base.iterdir(), reverse=True):
        exe = candidate / "esptool"
        if exe.is_file():
            out = subprocess.check_output(["file", str(exe)], text=True)
            if "arm64" in out:
                return candidate
    return None


def main() -> int:
    parser = argparse.ArgumentParser(description="Compile an Inkplate 2 sketch externally (no upload).")
    parser.add_argument(
        "--sketch",
        default="Inkplate2PrintGallery",
        choices=["Inkplate2PrintGallery", "Inkplate2DelsarteEyes", "Inkplate2DitherDemo"],
        help="Firmware sketch folder under projects/inkplate-2/firmware/.",
    )
    parser.add_argument(
        "--build-path",
        type=Path,
        default=PROJ.parents[2] / "inkplate2-build",
        help="External build output directory outside the Git repository.",
    )
    parser.add_argument(
        "--esptool-dir",
        type=Path,
        default=None,
        help="Optional override directory containing a native esptool binary.",
    )
    args = parser.parse_args()

    sketch_dir = PROJ / "firmware" / args.sketch
    build_dir = args.build_path.resolve()
    if PROJ.parents[1] in build_dir.parents or build_dir == PROJ.parents[1]:
        raise SystemExit(f"Refusing to place build output inside the Git repo: {build_dir}")

    build_dir.mkdir(parents=True, exist_ok=True)
    cmd = [
        "arduino-cli",
        "compile",
        "--fqbn",
        FQBN,
        "--build-path",
        str(build_dir),
    ]

    esptool_dir = args.esptool_dir or find_arm64_esptool_dir()
    if esptool_dir is not None:
        cmd.extend(["--build-property", f"tools.esptool_py.path={esptool_dir}"])

    cmd.append(str(sketch_dir))

    env = os.environ.copy()
    if platform.system() == "Darwin" and Path("/Library/Developer/CommandLineTools").exists():
        env.setdefault("DEVELOPER_DIR", "/Library/Developer/CommandLineTools")

    print("Running:", " ".join(cmd))
    subprocess.run(cmd, check=True, env=env)

    app_bin = build_dir / f"{args.sketch}.ino.bin"
    if not app_bin.is_file():
        raise SystemExit(f"Expected compiled binary missing: {app_bin}")
    digest = hashlib.sha256(app_bin.read_bytes()).hexdigest()
    print(f"Built {app_bin.name}: {app_bin.stat().st_size} bytes, sha256={digest}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
