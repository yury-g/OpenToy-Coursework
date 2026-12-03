#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Generate deterministic HOST_SIMULATED PNG/GIF media from canonical Vibes C++ engine."""
from __future__ import annotations

import os
import shlex
import struct
import subprocess
import tempfile
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = ROOT.parents[1]
OUT_DIR = ROOT / "docs/images"

CPP_DUMP = r"""
#include "VibesApp.h"
#include "VibesEngine.h"
#include <cstdint>
#include <cstdio>
#include <vector>

using namespace vibes_app;
using dither_gallery::AlgorithmId;
using dither_gallery::DisplayFrame;
using dither_gallery::kHeight;
using dither_gallery::kWidth;

static void writeFrameGray(FILE* fp, const DisplayFrame& f) {
  std::vector<uint8_t> row(kWidth);
  for (int y = 0; y < kHeight; ++y) {
    for (int x = 0; x < kWidth; ++x) {
      row[x] = f.isWhite(x, y) ? 242u : 18u;
    }
    std::fwrite(row.data(), 1, kWidth, fp);
  }
}

int main(int argc, char** argv) {
  if (argc < 2) return 1;
  FILE* fp = std::fopen(argv[1], "wb");
  if (!fp) return 2;

  VibesEngine engine;
  if (!engine.init(kWidth, kHeight, 0x561B3501u)) return 3;
  VibesApp app;
  app.reset(100, 0x561B3501u);
  DisplayFrame frame{};
  VibesSnapshot snap{};

  // 1. Hero frame: Moire + Bayer4 Live with overlay
  app.enterLiveMode();
  app.selectSceneIndex(8);
  app.selectAlgorithmIndex(size_t(AlgorithmId::Bayer4));
  app.takeSnapshot(140, snap);
  VibesApp::syncEngine(snap, engine);
  engine.step(200);
  renderVibesFrame(snap, engine, frame);
  writeFrameGray(fp, frame);

  // 2. Lenticular conceptual model frame (Mode 1 interlaced prep)
  app.selectSceneIndex(11);
  app.selectAlgorithmIndex(size_t(AlgorithmId::Threshold));
  app.setParamValue(2, 1);
  app.takeSnapshot(180, snap);
  VibesApp::syncEngine(snap, engine);
  engine.step(40);
  renderVibesFrame(snap, engine, frame);
  writeFrameGray(fp, frame);

  // 3..14: All 12 scenes cleanly without HUD for 4x3 contact sheet
  app.setOverlayVisible(false);
  for (size_t s = 0; s < catalog::kSceneCount; ++s) {
    app.selectSceneIndex(s);
    app.selectAlgorithmIndex(size_t(AlgorithmId::Bayer4));
    app.takeSnapshot(200 + uint32_t(s * 40), snap);
    VibesApp::syncEngine(snap, engine);
    for (int k = 0; k < 5; ++k) engine.step(40);
    renderVibesFrame(snap, engine, frame);
    writeFrameGray(fp, frame);
  }

  // 15..30: 16 demo GIF frames cycling Browse -> Moire -> Wave Interf -> Lissajous -> Lenticular -> Info
  app.setOverlayVisible(true);
  for (int i = 0; i < 16; ++i) {
    if (i < 2) {
      app.enterBrowseMode();
      app.selectSceneIndex(8);
    } else if (i < 6) {
      app.enterLiveMode();
      app.selectSceneIndex(8);
    } else if (i < 9) {
      app.selectSceneIndex(9);
    } else if (i < 12) {
      app.selectSceneIndex(10);
    } else if (i < 14) {
      app.selectSceneIndex(11);
      app.setParamValue(0, (i == 12) ? 15 : 85);
    } else {
      app.openInfo();
    }
    app.takeSnapshot(1000 + uint32_t(i * 120), snap);
    VibesApp::syncEngine(snap, engine);
    engine.step(80);
    renderVibesFrame(snap, engine, frame);
    writeFrameGray(fp, frame);
  }

  std::fclose(fp);
  return 0;
}
"""


def encode_png(w: int, h: int, gray: bytes) -> bytes:
    raw = bytearray()
    for y in range(h):
        raw.append(0)
        raw.extend(gray[y * w:(y + 1) * w])
    compressed = zlib.compress(bytes(raw), level=6)

    def chunk(tag: bytes, payload: bytes) -> bytes:
        crc = zlib.crc32(tag + payload) & 0xFFFFFFFF
        return struct.pack(">I", len(payload)) + tag + payload + struct.pack(">I", crc)

    ihdr = struct.pack(">IIBBBBB", w, h, 8, 0, 0, 0, 0)
    return b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", ihdr) + chunk(b"IDAT", compressed) + chunk(b"IEND", b"")


def build_grid_png(panels: list[bytes], cols: int, rows: int, w: int = 400, h: int = 300) -> bytes:
    sw, sh = w * cols, h * rows
    out = bytearray(sw * sh)
    for idx, p in enumerate(panels[: cols * rows]):
        ox = (idx % cols) * w
        oy = (idx // cols) * h
        for y in range(h):
            dst = (oy + y) * sw + ox
            src = y * w
            out[dst:dst + w] = p[src:src + w]
    return encode_png(sw, sh, bytes(out))


def encode_gif(w: int, h: int, frames: list[bytes], delay_cs: int = 35) -> bytes:
    header = b"GIF89a" + struct.pack("<HHBBB", w, h, 0x80, 0, 0) + bytes([18, 22, 26, 242, 244, 238])
    netscape = b"\x21\xff\x0bNETSCAPE2.0\x03\x01\x00\x00\x00"
    parts = [header, netscape]
    for frame in frames:
        gce = b"\x21\xf9\x04\x04" + struct.pack("<H", delay_cs) + b"\x00\x00"
        img_desc = b"\x2c" + struct.pack("<HHHHB", 0, 0, w, h, 0x00)
        indices = bytes(1 if px >= 128 else 0 for px in frame)
        # LZW min code size = 2 (palette indices 0, 1)
        lzw = bytearray([2])
        # Uncompressed clear-code chunking (valid LZW stream with 3-bit codes)
        bits = 0
        nbits = 0
        block = bytearray()

        def emit(code: int, width: int):
            nonlocal bits, nbits
            bits |= code << nbits
            nbits += width
            while nbits >= 8:
                block.append(bits & 0xFF)
                bits >>= 8
                nbits -= 8
                if len(block) == 255:
                    lzw.append(255)
                    lzw.extend(block)
                    block.clear()

        emit(4, 3)  # CLEAR
        for idx, b in enumerate(indices):
            emit(b, 3)
            if (idx + 1) % 3 == 0:
                emit(4, 3)
        emit(5, 3)  # EOI
        if nbits > 0:
            block.append(bits & 0xFF)
        if block:
            lzw.append(len(block))
            lzw.extend(block)
        lzw.append(0)
        parts.extend([gce, img_desc, bytes(lzw)])
    parts.append(b"\x3b")
    return b"".join(parts)


def main() -> int:
    OUT_DIR.mkdir(parents=True, exist_ok=True)
    cxx = shlex.split(os.environ.get("CXX", "clang++"))
    with tempfile.TemporaryDirectory(prefix="vibes-media-") as tmp:
        tmp_path = Path(tmp)
        cpp = tmp_path / "dump.cpp"
        bin_path = tmp_path / "dump"
        raw_path = tmp_path / "frames.bin"
        cpp.write_text(CPP_DUMP, encoding="utf-8")
        includes = [
            f"-I{ROOT / 'engine'}",
            f"-I{REPO_ROOT / 'projects/dither-gallery/engine'}",
            f"-I{REPO_ROOT / 'projects/animatronic-eyes/shared'}",
        ]
        subprocess.run([*cxx, "-std=c++14", "-O2", *includes, str(cpp), "-o", str(bin_path)], check=True)
        subprocess.run([str(bin_path), str(raw_path)], check=True)
        raw = raw_path.read_bytes()

    frame_bytes = 400 * 300
    frames = [raw[i * frame_bytes:(i + 1) * frame_bytes] for i in range(30)]
    (OUT_DIR / "vibes-hero.png").write_bytes(encode_png(400, 300, frames[0]))
    (OUT_DIR / "vibes-lenticular-model.png").write_bytes(encode_png(400, 300, frames[1]))
    (OUT_DIR / "vibes-contact-sheet.png").write_bytes(build_grid_png(frames[2:14], 4, 3))
    (OUT_DIR / "vibes-demo.gif").write_bytes(encode_gif(400, 300, frames[14:30], 35))
    print("Generated 4 HOST_SIMULATED media assets under projects/vibes/docs/images/")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
