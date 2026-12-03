#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Reproduce historical host evidence without changing the current checkout."""
import argparse
import base64
import hashlib
import json
import os
from pathlib import Path
import shlex
import struct
import subprocess
import tempfile
import zlib

SOURCE = "e60b53d59dddd6660aed1e6ca72f64e68f8a17a6"
HERE = Path(__file__).resolve().parent
REPO = HERE.parents[3]
HEADERS = [
    "projects/vibes/engine/" + name + ".h"
    for name in ("VibesEngine", "VibesMetadata", "VibesCatalogGenerated")
] + [
    "projects/dither-gallery/engine/" + name + ".h"
    for name in ("DitherAlgorithms", "DitherEffects", "DitherEngine", "DitherMetadata")
]


def png(width, height, pixels):
    def chunk(kind, data):
        return (struct.pack(">I", len(data)) + kind + data
                + struct.pack(">I", zlib.crc32(kind + data) & 0xffffffff))
    scanlines = b"".join(b"\0" + pixels[y * width:(y + 1) * width]
                         for y in range(height))
    return (b"\x89PNG\r\n\x1a\n"
            + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 0, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(scanlines, 9)) + chunk(b"IEND", b""))


def make_panel(out):
    pixels = bytearray(1200 * 1200)
    for row, algorithm in enumerate((1, 3, 5, 8)):
        raw = (out / f"scene8-algo{algorithm}.raw").read_bytes()
        assert len(raw) == 3 * 400 * 300
        for col in range(3):
            for y in range(300):
                src = raw[col * 120000 + y * 400:col * 120000 + (y + 1) * 400]
                start = (row * 300 + y) * 1200 + col * 400
                pixels[start:start + 400] = bytes(242 if p else 18 for p in src)
    encoded = base64.b64encode(png(1200, 1200, pixels)).decode("ascii")
    rows = "".join(f'<text x="12" y="{235 + i * 300}">{label}</text>'
                   for i, label in enumerate(("Bayer 4x4", "Floyd", "Stochastic", "Threshold")))
    svg = f'''<svg xmlns="http://www.w3.org/2000/svg" width="1380" height="1330" viewBox="0 0 1380 1330">
<title>Host Moire comparison: before, after, changed pixels</title>
<desc>Four algorithms at identical motion steps. Each image cell is native 400 by 300. White in the XOR column means a changed pixel. This is not a physical display photograph.</desc>
<rect width="1380" height="1330" fill="#f2f2f2"/>
<g fill="#121212" font-family="sans-serif" font-size="18">
<text x="12" y="26">HOST SIMULATION - Moire, same geometry and 40 ms step; no overlays</text>
<text x="160" y="58">Before (step 11)</text><text x="560" y="58">After (step 12)</text>
<text x="960" y="58">XOR - white = changed</text>{rows}
<text x="12" y="1302">Source e60b53d - native 400 x 300 per cell - digital temporal evidence, not optical flicker evidence</text>
</g><image x="160" y="76" width="1200" height="1200" style="image-rendering:pixelated" href="data:image/png;base64,{encoded}"/>
</svg>'''
    (out / "moire-before-after-xor.svg").write_text(svg, encoding="utf-8")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True,
                        help="New empty output directory; keep generated binaries outside Git")
    args = parser.parse_args()
    out = args.output.resolve()
    if out.exists() and any(out.iterdir()):
        parser.error("Output directory must be empty")
    out.mkdir(parents=True, exist_ok=True)
    cxx = shlex.split(os.environ.get("CXX", "clang++"))
    hashes = {}
    with tempfile.TemporaryDirectory(prefix="vibes-temporal-") as scratch:
        temp = Path(scratch)
        for relative in HEADERS:
            data = subprocess.check_output(["git", "show", f"{SOURCE}:{relative}"], cwd=REPO)
            target = temp / relative
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes(data)
            hashes[relative] = hashlib.sha256(data).hexdigest()
        for name, result in (("check", "results.txt"), ("scenes", "scenes.csv"), ("motion", "motion.csv")):
            binary = temp / name
            subprocess.run([
                *cxx, "-std=c++14", "-O2", "-fsanitize=address,undefined",
                "-I" + str(temp / "projects/vibes/engine"),
                "-I" + str(temp / "projects/dither-gallery/engine"),
                str(HERE / (name + ".cpp")), "-o", str(binary),
            ], check=True)
            command = [str(binary)] + ([str(out)] if name == "scenes" else [])
            output = subprocess.check_output(command)
            (out / result).write_bytes(output)
        make_panel(out)
    # Host/compiler and FP differences may affect exact historical counts. Do not
    # silently overwrite committed results or present another run as the original.
    metadata = {"source": SOURCE, "sourceSha256": hashes, "seed": "0x561B3501",
                "step_ms": 40, "transitions": 24, "width": 400, "height": 300,
                "compiler": subprocess.check_output([*cxx, "--version"]).decode().splitlines()[0],
                "flags": ["-std=c++14", "-O2", "-fsanitize=address,undefined"],
                "hardware_access": False}
    (out / "provenance.json").write_text(json.dumps(metadata, indent=2) + "\n")
    print("Completed historical host comparison; inspect results and provenance in the output directory.")


if __name__ == "__main__":
    main()
