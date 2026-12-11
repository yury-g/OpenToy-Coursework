#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Stage Waveshare 7" Delsarte OTA candidate with shared OTA headers externally and compile ESP32-S3.

Never uploads to hardware and refuses to write binaries or read private enrollment headers inside Git.
"""
from __future__ import annotations

import argparse
import hashlib
import shutil
import subprocess
import tempfile
from pathlib import Path

FQBN = "esp32:esp32:esp32s3:FlashSize=16M,FlashMode=dio,PSRAM=opi,PartitionScheme=huge_app,CDCOnBoot=default,USBMode=hwcdc"
EXTRA_CPP_FLAGS = "-std=gnu++17"
APP_SLOT_MAX_BYTES = 3145728


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output-dir", type=Path, required=True)
    parser.add_argument("--cli", default="/opt/homebrew/bin/arduino-cli")
    parser.add_argument(
        "--private-enrollment",
        type=Path,
        default=None,
        help="Optional out-of-Git Ws7OtaPrivateEnrollment.h header (never inside repo)",
    )
    args = parser.parse_args()

    tool_dir = Path(__file__).resolve().parent
    fw_dir = tool_dir.parent / "firmware/Waveshare7DelsarteLoop"
    repo_root = tool_dir.parents[3]
    ota_dir = repo_root / "shared/opentoy_ota"
    out_dir = args.output_dir.resolve()
    if out_dir.is_relative_to(repo_root):
        parser.error("--output-dir must be outside the Git repository")
    if args.private_enrollment is not None:
        priv_hdr = args.private_enrollment.resolve()
        if priv_hdr.is_relative_to(repo_root):
            parser.error("--private-enrollment must be outside the Git repository")
        if not priv_hdr.is_file():
            parser.error(f"Missing private enrollment header: {priv_hdr}")

    out_dir.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="ws7-delsarte-ota-", dir=out_dir.parent) as td:
        sketch = Path(td) / "Waveshare7DelsarteLoop"
        sketch.mkdir(parents=True)
        for name in (
            "Waveshare7DelsarteLoop.ino",
            "Ws7DelsarteLogic.h",
            "Ws7OtaBridge.h",
            "ws7_delsarte_pack.h",
        ):
            shutil.copy2(fw_dir / name, sketch / name)
        shutil.copy2(ota_dir / "OtaPolicy.h", sketch / "OtaPolicy.h")
        shutil.copy2(ota_dir / "Esp32HttpsOtaAdapter.h", sketch / "Esp32HttpsOtaAdapter.h")
        if args.private_enrollment is not None:
            shutil.copy2(args.private_enrollment.resolve(), sketch / "Ws7OtaPrivateEnrollment.h")

        subprocess.run(
            [
                args.cli,
                "compile",
                "--fqbn",
                FQBN,
                "--build-property",
                f"compiler.cpp.extra_flags={EXTRA_CPP_FLAGS}",
                "--output-dir",
                str(out_dir),
                str(sketch),
            ],
            check=True,
        )

    bin_path = out_dir / "Waveshare7DelsarteLoop.ino.bin"
    raw = bin_path.read_bytes()
    size = len(raw)
    if size > APP_SLOT_MAX_BYTES:
        raise SystemExit(f"ERROR: Waveshare7DelsarteLoop.ino.bin ({size} B) exceeds 3 MiB slot ({APP_SLOT_MAX_BYTES} B)")
    hdr = raw[:4].hex()
    if hdr != "e906024f":
        raise SystemExit(f"ERROR: unexpected ESP32-S3 header {hdr} (expected e906024f for FlashMode=dio)")
    sha = hashlib.sha256(raw).hexdigest()
    print(f"BUILT ws7-delsarte-ota: fqbn={FQBN} size={size} B ({size / APP_SLOT_MAX_BYTES * 100:.1f}%) hdr={hdr} sha256={sha}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
