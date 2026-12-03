#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Compile VibesRlcd for Waveshare ESP32-S3-RLCD-4.2 outside Git; never uploads or touches partitions."""
from __future__ import annotations

import argparse
import shutil
import subprocess
import tempfile
from pathlib import Path

FQBN = (
    "esp32:esp32:esp32s3:"
    "FlashSize=16M,FlashMode=qio,PSRAM=opi,CDCOnBoot=cdc,USBMode=hwcdc,PartitionScheme=app3M_fat9M_16MB"
)


def main() -> None:
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--build-path", type=Path, required=True)
    p.add_argument("--revision", default="local")
    p.add_argument("--opt", choices=("O3", "O2", "Os"), default="O3")
    p.add_argument("--cli", default="arduino-cli")
    args = p.parse_args()

    root = Path(__file__).resolve().parents[1]
    checkout = root.parents[1]
    build = args.build_path.resolve()
    if build.is_relative_to(checkout):
        p.error("Build output must be outside the Git checkout")
    if not args.revision.replace("-", "").replace(".", "").isalnum():
        p.error("Invalid revision")

    build.mkdir(parents=True, exist_ok=True)
    shared_dir = root.parent / "animatronic-eyes/shared"
    dg_engine = root.parent / "dither-gallery/engine"
    dg_fw = root.parent / "dither-gallery/firmware/DitherGallery"
    vibes_engine = root / "engine"

    with tempfile.TemporaryDirectory(prefix="vibes-rlcd-", dir=build.parent) as tmp:
        sketch = Path(tmp) / "VibesRlcd"
        shutil.copytree(root / "firmware/VibesRlcd", sketch)
        for hdr in dg_engine.glob("*.h"):
            shutil.copy2(hdr, sketch / hdr.name)
        for hdr in vibes_engine.glob("*.h"):
            shutil.copy2(hdr, sketch / hdr.name)
        for drv in ("Controllers.h", "ST7305_U8g2.h", "ST7305_U8g2.cpp", "LICENSE.vendor"):
            shutil.copy2(dg_fw / drv, sketch / drv)
        for header in ("TinyFont3x5.h", "Telemetry.h"):
            shutil.copy2(shared_dir / header, sketch / header)
        (sketch / "BuildRevision.h").write_text(
            '#define OPENTOY_BUILD_REV "' + args.revision + '"\n',
            encoding="utf-8",
        )
        opt_flag = f"-{args.opt}"
        subprocess.run(
            [
                args.cli,
                "compile",
                "--fqbn",
                FQBN,
                "--build-property",
                f"compiler.optimization_flags={opt_flag}",
                "--build-property",
                f"compiler.optimization_flags.release={opt_flag}",
                "--build-path",
                str(build),
                str(sketch),
            ],
            check=True,
        )


if __name__ == "__main__":
    main()
