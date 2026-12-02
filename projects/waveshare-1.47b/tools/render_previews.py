#!/usr/bin/env python3
"""Render firmware-generated 320x172 RGB565 previews externally using stdlib PNG."""
import argparse
import os
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile
import zlib


def stage_deps(repo: Path, inc_root: Path) -> None:
  staged = [
      (repo / 'projects/gravity-water/firmware/GravityWaterNesso/src/fluid',
       inc_root / 'deps/fluid', ['Particles.h', 'Gravity.h', 'Motion.h']),
      (repo / 'projects/gravity-water/firmware/GravityWaterNesso',
       inc_root / 'deps/water', ['NessoPixels.h']),
      (repo / 'projects/orange-face/firmware/OrangeFace',
       inc_root / 'deps/orange', ['Reactions.h', 'Orientation.h']),
      (repo / 'projects/nesso-n1/firmware/NessoFace',
       inc_root / 'deps/nesso', ['Reactions.h', 'Orientation.h']),
      (repo / 'projects/waveshare-1.69/firmware/Curious169',
       inc_root / 'deps/imu', ['Qmi8658.h']),
  ]
  for src_dir, dst_dir, names in staged:
    dst_dir.mkdir(parents=True, exist_ok=True)
    for name in names:
      shutil.copy2(src_dir / name, dst_dir / name)


def raw_to_rgb_bytes(raw_path: Path, w: int = 320, h: int = 172) -> bytes:
  data = raw_path.read_bytes()
  expected = w * h * 2
  if len(data) != expected:
    raise ValueError(f'Expected {expected} bytes in {raw_path}, got {len(data)}')
  out = bytearray(w * h * 3)
  pixels = struct.unpack(f'<{w * h}H', data)
  for idx, c in enumerate(pixels):
    o = idx * 3
    out[o] = ((c >> 11) & 31) * 255 // 31
    out[o + 1] = ((c >> 5) & 63) * 255 // 63
    out[o + 2] = (c & 31) * 255 // 31
  return bytes(out)


def write_png(out_path: Path, w: int, h: int, rgb: bytes) -> None:
  stride = w * 3
  scanlines = bytearray((stride + 1) * h)
  for y in range(h):
    dst = y * (stride + 1)
    scanlines[dst] = 0
    scanlines[dst + 1:dst + 1 + stride] = rgb[y * stride:(y + 1) * stride]

  def chunk(tag: bytes, payload: bytes) -> bytes:
    return (
        struct.pack('>I', len(payload))
        + tag
        + payload
        + struct.pack('>I', zlib.crc32(tag + payload) & 0xffffffff)
    )

  ihdr = struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)
  idat = zlib.compress(bytes(scanlines), 6)
  png = b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', ihdr) + chunk(b'IDAT', idat) + chunk(b'IEND', b'')
  out_path.write_bytes(png)


def make_contact_sheet(images: list[tuple[str, bytes]], w: int = 320, h: int = 172) -> tuple[int, int, bytes]:
  cols = 3
  rows = (len(images) + cols - 1) // cols
  pad = 12
  sw = cols * w + (cols + 1) * pad
  sh = rows * h + (rows + 1) * pad
  bg = (17, 22, 27)
  sheet = bytearray(bg * (sw * sh))

  for idx, (_, rgb) in enumerate(images):
    col = idx % cols
    row = idx // cols
    ox = pad + col * (w + pad)
    oy = pad + row * (h + pad)
    for y in range(h):
      src_off = y * w * 3
      dst_off = ((oy + y) * sw + ox) * 3
      sheet[dst_off:dst_off + w * 3] = rgb[src_off:src_off + w * 3]
  return sw, sh, bytes(sheet)


def main() -> None:
  p = argparse.ArgumentParser(description=__doc__)
  p.add_argument('--out-dir', type=Path, required=True)
  a = p.parse_args()

  root = Path(__file__).resolve().parents[1]
  repo = root.parents[1]
  eyes = repo / 'projects/animatronic-eyes'
  out_dir = a.out_dir.resolve()
  if out_dir.is_relative_to(repo):
    p.error('Preview output must be outside the repository')
  out_dir.mkdir(parents=True, exist_ok=True)

  cxx = os.environ.get('CXX', 'g++')
  with tempfile.TemporaryDirectory(prefix='ws147b-prev-') as tmp:
    tmp_path = Path(tmp)
    inc_deps = tmp_path / 'inc'
    stage_deps(repo, inc_deps)
    includes = [
        root / 'firmware/Waveshare147b',
        inc_deps,
        eyes / 'firmware/AnimatronicEyes',
        eyes / 'firmware/NessoEyes',
        eyes / 'shared/opentoy',
        eyes / 'shared',
    ]
    exe = tmp_path / 'preview_frames'
    subprocess.run(
        [
            cxx,
            '-std=c++17',
            '-Wall',
            '-Wextra',
            '-Werror',
            *[f'-I{inc}' for inc in includes],
            str(root / 'tools/preview_frames.cpp'),
            '-o',
            str(exe),
        ],
        check=True,
    )
    raw_dir = tmp_path / 'raw'
    subprocess.run([str(exe), str(raw_dir)], check=True)

    slugs = [
        'eyes1-curious',
        'menu-root',
        'eyes2-doodle',
        'water',
        'orange-face',
        'nesso-face',
        'hello-diag',
    ]
    rendered = []
    for slug in slugs:
      rgb = raw_to_rgb_bytes(raw_dir / f'{slug}.raw')
      write_png(out_dir / f'{slug}.png', 320, 172, rgb)
      rendered.append((slug, rgb))

    sw, sh, sheet_rgb = make_contact_sheet(rendered)
    write_png(out_dir / 'suite-overview.png', sw, sh, sheet_rgb)
    print(f'Wrote {len(slugs)} PNG previews + suite-overview.png to {out_dir}')


if __name__ == '__main__':
  main()
