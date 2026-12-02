#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Generate deterministic SketchToy PNG previews from production C++ renderer."""
import argparse
import os
import shlex
import struct
import subprocess
import tempfile
import zlib
from pathlib import Path


def write_gray_png(path: Path, width: int, height: int, pixels: bytes) -> None:
  def chunk(tag: bytes, data: bytes) -> bytes:
    crc = zlib.crc32(tag + data) & 0xFFFFFFFF
    return struct.pack('>I', len(data)) + tag + data + struct.pack('>I', crc)

  raw_rows = bytearray()
  for y in range(height):
    raw_rows.append(0)  # Filter type 0 (None)
    raw_rows.extend(pixels[y * width:(y + 1) * width])

  ihdr = struct.pack('>IIBBBBB', width, height, 8, 0, 0, 0, 0)
  idat = zlib.compress(bytes(raw_rows), level=9)
  png = (
      b'\x89PNG\r\n\x1a\n'
      + chunk(b'IHDR', ihdr)
      + chunk(b'IDAT', idat)
      + chunk(b'IEND', b'')
  )
  path.write_bytes(png)


def pgm_to_png(pgm_path: Path, png_path: Path) -> None:
  data = pgm_path.read_bytes()
  idx = 0
  tokens = []
  while len(tokens) < 4:
    while idx < len(data) and data[idx] in b' \t\r\n':
      idx += 1
    if idx < len(data) and data[idx] == ord('#'):
      while idx < len(data) and data[idx] != ord('\n'):
        idx += 1
      continue
    start = idx
    while idx < len(data) and data[idx] not in b' \t\r\n':
      idx += 1
    tokens.append(data[start:idx].decode('ascii'))
  assert tokens[0] == 'P5' and tokens[3] == '255'
  width, height = int(tokens[1]), int(tokens[2])
  pixels = data[idx + 1:]
  assert len(pixels) == width * height
  write_gray_png(png_path, width, height, pixels)


def main() -> None:
  root = Path(__file__).resolve().parents[1]
  checkout = root.parents[1]
  p = argparse.ArgumentParser(description=__doc__)
  p.add_argument('--out-dir', type=Path, default=checkout.parent / 'previews')
  args = p.parse_args()
  out_dir = args.out_dir.resolve()
  if out_dir.is_relative_to(checkout):
    p.error('Preview output must be outside the Git checkout')
  out_dir.mkdir(parents=True, exist_ok=True)

  with tempfile.TemporaryDirectory(prefix='sketchtoy-preview-') as tmp:
    tmp_path = Path(tmp)
    exe = tmp_path / 'sketch_preview'
    cxx = shlex.split(os.environ.get('CXX', 'c++'))
    subprocess.run(
        cxx + ['-std=c++14', '-Wall', '-Wextra', '-Werror', '-O2',
               str(root / 'tools/sketch_preview.cpp'), '-o', str(exe)],
        check=True,
    )
    subprocess.run([str(exe), str(tmp_path)], check=True)
    for pgm in sorted(tmp_path.glob('*.pgm')):
      pgm_to_png(pgm, out_dir / (pgm.stem + '.png'))
  print(out_dir)


if __name__ == '__main__':
  main()
