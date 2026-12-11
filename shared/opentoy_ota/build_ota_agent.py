#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Stage shared OpenToy OTA headers externally and compile OpenToyOtaAgent; never uploads."""
from __future__ import annotations

import argparse
import hashlib
import shutil
import subprocess
import tempfile
from pathlib import Path

FQBNS = {
    "arduino-nesso-n1": "esp32:esp32:arduino_nesso_n1:PartitionScheme=app3M_fat9M_16MB",
    "waveshare-1.47b": "esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,USBMode=hwcdc,CDCOnBoot=cdc,PartitionScheme=app3M_fat9M_16MB",
}


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--target", choices=sorted(FQBNS), required=True)
    parser.add_argument("--output-dir", type=Path, required=True)
    parser.add_argument("--cli", default="/opt/homebrew/bin/arduino-cli")
    args = parser.parse_args()

    ota_root = Path(__file__).resolve().parent
    repo_root = ota_root.parents[1]
    out_dir = args.output_dir.resolve()
    if out_dir.is_relative_to(repo_root):
        parser.error("--output-dir must be outside the Git repository")
    out_dir.mkdir(parents=True, exist_ok=True)

    with tempfile.TemporaryDirectory(prefix=f"ota-{args.target}-", dir=out_dir.parent) as td:
        sketch = Path(td) / "OpenToyOtaAgent"
        sketch.mkdir(parents=True)
        shutil.copy2(ota_root / "examples/OpenToyOtaAgent/OpenToyOtaAgent.ino", sketch / "OpenToyOtaAgent.ino")
        shutil.copy2(ota_root / "OtaPolicy.h", sketch / "OtaPolicy.h")
        shutil.copy2(ota_root / "Esp32HttpsOtaAdapter.h", sketch / "Esp32HttpsOtaAdapter.h")

        subprocess.run(
            [
                args.cli,
                "compile",
                "--fqbn",
                FQBNS[args.target],
                "--build-property",
                "compiler.cpp.extra_flags=-std=gnu++17",
                "--output-dir",
                str(out_dir),
                str(sketch),
            ],
            check=True,
        )

    bin_path = out_dir / "OpenToyOtaAgent.ino.bin"
    sha = hashlib.sha256(bin_path.read_bytes()).hexdigest()
    print(f"BUILT {args.target}: size={bin_path.stat().st_size} B sha256={sha}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
