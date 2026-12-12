#!/usr/bin/env python3
"""Stage and compile Ws7AppSuite for Waveshare ESP32-S3-Touch-LCD-7 VER1.2 (SKU 27078)."""
from __future__ import annotations

import argparse
import hashlib
import pathlib
import shutil
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parents[4]
APP_SUITE_DIR = ROOT / "projects" / "waveshare-7" / "app-suite" / "firmware" / "Ws7AppSuite"
DELSARTE_DIR = ROOT / "projects" / "waveshare-7" / "delsarte-loop" / "firmware" / "Waveshare7DelsarteLoop"
RLCD_BASE = ROOT / "projects" / "waveshare-rlcd-4.2" / "firmware"
DG_ENGINE = ROOT / "projects" / "dither-gallery" / "engine"
VIBES_ENGINE = ROOT / "projects" / "vibes" / "engine"
ANIM_ROOT = ROOT / "projects" / "animatronic-eyes"

WS7_FQBN = (
    "esp32:esp32:esp32s3:FlashSize=16M,FlashMode=dio,PSRAM=opi,"
    "PartitionScheme=huge_app,CDCOnBoot=default,USBMode=hwcdc"
)
WS7_APP0_MAX_BYTES = 0x300000  # 3,145,728 B huge_app slot at 0x10000
EXPECTED_HDR = bytes.fromhex("e906024f")

SHARED_ANIM_HEADERS = [
    ANIM_ROOT / "shared" / "opentoy" / "Protocol.h",
    ANIM_ROOT / "shared" / "opentoy" / "FaceProtocol.h",
    ANIM_ROOT / "shared" / "opentoy" / "EyePixels.h",
    ANIM_ROOT / "shared" / "TinyFont3x5.h",
    ANIM_ROOT / "shared" / "Telemetry.h",
    ANIM_ROOT / "firmware" / "AnimatronicEyes" / "Controls.h",
    ANIM_ROOT / "firmware" / "AnimatronicEyes" / "Personality.h",
    ANIM_ROOT / "firmware" / "AnimatronicEyes" / "Companion.h",
    ANIM_ROOT / "firmware" / "NessoEyes" / "Idle.h",
    ANIM_ROOT / "firmware" / "NessoEyes" / "Presentation.h",
    ANIM_ROOT / "firmware" / "NessoEyes" / "TouchReaction.h",
]


def copy_tree_headers(src: pathlib.Path, dst: pathlib.Path, *, skip_names: set[str] | None = None) -> None:
    skip_names = skip_names or set()
    for p in sorted(src.rglob("*")):
        if p.is_dir():
            continue
        if p.suffix in {".ino", ".cpp"} or p.name in skip_names:
            continue
        rel = p.relative_to(src)
        target = dst / rel
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(p, target)


def stage_sketch(stage_dir: pathlib.Path) -> pathlib.Path:
    sketch_dir = stage_dir / "Ws7AppSuite"
    if sketch_dir.exists():
        shutil.rmtree(sketch_dir)
    sketch_dir.mkdir(parents=True, exist_ok=True)

    for item in sorted(APP_SUITE_DIR.iterdir()):
        if item.is_file():
            shutil.copy2(item, sketch_dir / item.name)

    copy_tree_headers(
        RLCD_BASE / "RlcdSuite",
        sketch_dir / "rlcd_suite",
        skip_names={"RlcdSuite.ino", "RlcdSuiteMain.cpp", "SuiteAudioGate.h", "SuiteBattery.h"},
    )
    for subdir in ("audio", "controls", "core", "panel", "renderer"):
        copy_tree_headers(RLCD_BASE / "RoadChase" / subdir, sketch_dir / "rc" / subdir)
    shutil.copy2(RLCD_BASE / "RoadChase" / "Metadata.h", sketch_dir / "rc" / "Metadata.h")

    eyes_dst = sketch_dir / "eyes"
    eyes_dst.mkdir(parents=True, exist_ok=True)
    for eye_hdr in ("Display.h", "NativeEyes.h", "Metadata.h", "Battery.h"):
        shutil.copy2(RLCD_BASE / "RlcdEyes" / eye_hdr, eyes_dst / eye_hdr)

    copy_tree_headers(DG_ENGINE, sketch_dir / "dg")
    copy_tree_headers(VIBES_ENGINE, sketch_dir / "vibes")

    ws7_delsarte_dst = sketch_dir / "ws7_delsarte"
    ws7_delsarte_dst.mkdir(parents=True, exist_ok=True)
    shutil.copy2(DELSARTE_DIR / "Ws7DelsarteLogic.h", ws7_delsarte_dst / "Ws7DelsarteLogic.h")
    shutil.copy2(DELSARTE_DIR / "ws7_delsarte_pack.h", ws7_delsarte_dst / "ws7_delsarte_pack.h")

    for hdr in SHARED_ANIM_HEADERS:
        shutil.copy2(hdr, sketch_dir / hdr.name)

    return sketch_dir


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build-path", type=pathlib.Path, required=True, help="Private build output dir")
    parser.add_argument("--stage-only", action="store_true", help="Only stage sketch headers without compiling")
    args = parser.parse_args()

    build_path = args.build_path.resolve()
    build_path.mkdir(parents=True, exist_ok=True)
    sketch_dir = stage_sketch(build_path / "_staged")
    print(f"Staged sketch: {sketch_dir}")
    if args.stage_only:
        return 0

    bin_out = build_path / "out"
    bin_out.mkdir(parents=True, exist_ok=True)
    cmd = [
        "arduino-cli",
        "compile",
        "--build-property", "compiler.cpp.extra_flags=-O3",
        "--fqbn",
        WS7_FQBN,
        "--build-path",
        str(build_path / "arduino_build"),
        "--output-dir",
        str(bin_out),
        str(sketch_dir),
    ]
    print("+", " ".join(cmd))
    subprocess.run(cmd, check=True)

    app_bin = bin_out / "Ws7AppSuite.ino.bin"
    if not app_bin.exists():
        raise FileNotFoundError(f"Missing compiled binary: {app_bin}")
    raw = app_bin.read_bytes()
    size_bytes = len(raw)
    hdr = raw[:4]
    sha256 = hashlib.sha256(raw).hexdigest()
    print(f"APP_BIN={app_bin}")
    print(f"SIZE={size_bytes} / {WS7_APP0_MAX_BYTES} ({100.0 * size_bytes / WS7_APP0_MAX_BYTES:.1f}%)")
    print(f"HEADER_MAGIC={hdr.hex()} expected={EXPECTED_HDR.hex()}")
    print(f"SHA256={sha256}")
    if size_bytes > WS7_APP0_MAX_BYTES:
        print("ERROR: binary exceeds huge_app 0x300000 slot!", file=sys.stderr)
        return 2
    if hdr != EXPECTED_HDR:
        print("ERROR: unexpected ESP32-S3 DIO/OPI/80MHz image header!", file=sys.stderr)
        return 3
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
