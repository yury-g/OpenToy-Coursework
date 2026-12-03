#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Deterministically render an animated GIF tour from the canonical C++ Waveshare 1.47B Scene.h renderers.

Uses pure Python 3 stdlib (zero Pillow/external dependencies) and host C++17 compiler.
Does not access hardware or serial ports.
"""
from __future__ import annotations

import argparse
import os
import shutil
import struct
import subprocess
import tempfile
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[3]
WS147B_ROOT = REPO_ROOT / "projects/waveshare-1.47b"
EYES_ROOT = REPO_ROOT / "projects/animatronic-eyes"
DEFAULT_OUT = WS147B_ROOT / "previews/waveshare-1.47b-tour.gif"

CPP_HARNESS = r"""
#include "Scene.h"
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <vector>

using namespace ws147b;

namespace {
void setImu(Qmi8658Adapter& imu, float ax, float ay, float az, float gx, uint32_t nowMs) {
  imu.state.present = true;
  imu.state.hasSample = true;
  imu.state.address = 0x6b;
  imu.state.whoAmI = 0x05;
  imu.state.revision = 0x7c;
  imu.state.lastSampleMs = nowMs;
  imu.state.ax = ax;
  imu.state.ay = ay;
  imu.state.az = az;
  imu.state.gx = gx;
  ++imu.state.samples;
}

void emitFrame(std::ofstream& out, const std::vector<uint16_t>& fb, uint16_t delayCs) {
  out.write(reinterpret_cast<const char*>(&delayCs), sizeof(uint16_t));
  out.write(reinterpret_cast<const char*>(fb.data()),
            static_cast<std::streamsize>(fb.size() * sizeof(uint16_t)));
}
}  // namespace

int main(int argc, char** argv) {
  if (argc < 2) return 1;
  std::ofstream out(argv[1], std::ios::binary);
  if (!out) return 1;

  std::vector<uint16_t> fb(kPixelCount, 0);
  DiagnosticsSnapshot diag;
  diag.lcdConfigured = true;
  diag.spiClockHz = kSpiClockHz;
  diag.frames = 1;

  // 1. Eyes 1 (Curious: gaze + blink, 4 keyframes)
  {
    Scene scene(AppId::Eyes1, 1);
    Qmi8658Adapter imu;
    setImu(imu, 0.0f, 0.0f, -1.0f, 0.0f, 50);
    const uint32_t times[4] = {200, 650, 1040, 1300};
    uint32_t cur = 0;
    for (int k = 0; k < 4; ++k) {
      while (cur < times[k]) {
        cur += 40;
        setImu(imu, 0.0f, 0.0f, -1.0f, 0.0f, cur);
        scene.stepAndRender(fb.data(), imu, diag, cur);
        ++diag.frames;
      }
      emitFrame(out, fb, k == 3 ? 45 : 18);
    }
  }

  // 2. Common Menu (Root -> focus APPS -> APPS list, 3 keyframes)
  {
    Scene scene(AppId::Eyes1, 1);
    Qmi8658Adapter imu;
    setImu(imu, 0.0f, 0.0f, -1.0f, 0.0f, 500);
    scene.menu.openMenu();
    scene.stepAndRender(fb.data(), imu, diag, 500);
    emitFrame(out, fb, 40);

    scene.menu.nextItem();
    scene.stepAndRender(fb.data(), imu, diag, 650);
    emitFrame(out, fb, 35);

    scene.menu.selectFocused();
    scene.stepAndRender(fb.data(), imu, diag, 850);
    emitFrame(out, fb, 45);
  }

  // 3. Eyes 2 Doodle (idle -> happy smile, 3 keyframes)
  {
    Scene scene(AppId::Eyes2, 1);
    Qmi8658Adapter imu;
    uint32_t cur = 0;
    const uint32_t targets[3] = {480, 1600, 2200};
    for (int k = 0; k < 3; ++k) {
      while (cur < targets[k]) {
        cur += 32;
        setImu(imu, 0.0f, 0.0f, -1.0f, 0.0f, cur);
        scene.stepAndRender(fb.data(), imu, diag, cur);
        ++diag.frames;
      }
      emitFrame(out, fb, k == 2 ? 45 : 20);
    }
  }

  // 4. Gravity Water (400 beads sloshing under simulated QMI8658 tilt + shake, 5 keyframes)
  {
    Scene scene(AppId::Water, 1);
    Qmi8658Adapter imu;
    uint32_t cur = 100;
    for (int step = 1; step <= 75; ++step) {
      cur += 16;
      const float ay = (step < 40) ? 0.72f : -0.68f;
      const float gx = (step == 20 || step == 42) ? 285.0f : 4.0f;
      setImu(imu, -0.42f, ay, -0.55f, gx, cur);
      scene.stepAndRender(fb.data(), imu, diag, cur);
      ++diag.frames;
      if (step == 15 || step == 30 || step == 45 || step == 60 || step == 75) {
        emitFrame(out, fb, step == 75 ? 40 : 14);
      }
    }
  }

  // 5. Orange Face (smile + gaze, 2 keyframes)
  {
    Scene scene(AppId::Orange, 1);
    Qmi8658Adapter imu;
    scene.triggerTickle(0x010u, 200);
    uint32_t cur = 170;
    for (int k = 0; k < 2; ++k) {
      for (int s = 0; s < 8; ++s) {
        cur += 30;
        setImu(imu, -0.25f, k == 0 ? 0.35f : -0.30f, -0.90f, 0.0f, cur);
        scene.stepAndRender(fb.data(), imu, diag, cur);
        ++diag.frames;
      }
      emitFrame(out, fb, k == 1 ? 42 : 22);
    }
  }

  // 6. Nesso Face (2 keyframes)
  {
    Scene scene(AppId::Nesso, 1);
    Qmi8658Adapter imu;
    scene.triggerTickle(0x001u, 200);
    uint32_t cur = 170;
    for (int k = 0; k < 2; ++k) {
      for (int s = 0; s < 8; ++s) {
        cur += 30;
        setImu(imu, 0.0f, 0.0f, -1.0f, 0.0f, cur);
        scene.stepAndRender(fb.data(), imu, diag, cur);
        ++diag.frames;
      }
      emitFrame(out, fb, k == 1 ? 42 : 22);
    }
  }

  // 7. Hello / Hardware Diagnostic (2 keyframes showing moving sweep bar)
  {
    Scene scene(AppId::Hello, 1);
    Qmi8658Adapter imu;
    diag.buttonShort = 5;
    diag.buttonLong = 2;
    setImu(imu, 0.04f, -0.12f, -0.99f, 0.0f, 1200);
    scene.stepAndRender(fb.data(), imu, diag, 1200);
    emitFrame(out, fb, 28);

    setImu(imu, 0.04f, -0.12f, -0.99f, 0.0f, 4400);
    ++diag.frames;
    scene.stepAndRender(fb.data(), imu, diag, 4400);
    emitFrame(out, fb, 55);
  }

  return 0;
}
"""


def stage_deps(repo: Path, inc_root: Path) -> None:
    staged = [
        (
            repo / "projects/gravity-water/firmware/GravityWaterNesso/src/fluid",
            inc_root / "deps/fluid",
            ["Particles.h", "Gravity.h", "Motion.h"],
        ),
        (
            repo / "projects/gravity-water/firmware/GravityWaterNesso",
            inc_root / "deps/water",
            ["NessoPixels.h"],
        ),
        (
            repo / "projects/orange-face/firmware/OrangeFace",
            inc_root / "deps/orange",
            ["Reactions.h", "Orientation.h"],
        ),
        (
            repo / "projects/nesso-n1/firmware/NessoFace",
            inc_root / "deps/nesso",
            ["Reactions.h", "Orientation.h"],
        ),
        (
            repo / "projects/waveshare-1.69/firmware/Curious169",
            inc_root / "deps/imu",
            ["Qmi8658.h"],
        ),
    ]
    for src_dir, dst_dir, names in staged:
        dst_dir.mkdir(parents=True, exist_ok=True)
        for name in names:
            shutil.copy2(src_dir / name, dst_dir / name)


def rgb565_to_rgb24(c: int) -> tuple[int, int, int]:
    r = ((c >> 11) & 31) * 255 // 31
    g = ((c >> 5) & 63) * 255 // 63
    b = (c & 31) * 255 // 31
    return (r, g, b)


# Tiny 3x5 font matching TinyFont3x5.h for the board simulation caption strip
GLYPHS_3X5: dict[str, tuple[int, int, int, int, int]] = {
    "0": (7, 5, 5, 5, 7), "1": (2, 6, 2, 2, 7), "2": (7, 1, 7, 4, 7),
    "3": (7, 1, 7, 1, 7), "4": (5, 5, 7, 1, 1), "5": (7, 4, 7, 1, 7),
    "6": (7, 4, 7, 5, 7), "7": (7, 1, 1, 2, 2), "8": (7, 5, 7, 5, 7),
    "9": (7, 5, 7, 1, 7), "A": (2, 5, 7, 5, 5), "B": (6, 5, 6, 5, 6),
    "C": (3, 4, 4, 4, 3), "D": (6, 5, 5, 5, 6), "E": (7, 4, 6, 4, 7),
    "F": (7, 4, 6, 4, 4), "G": (3, 4, 5, 5, 3), "H": (5, 5, 7, 5, 5),
    "I": (7, 2, 2, 2, 7), "L": (4, 4, 4, 4, 7), "M": (5, 7, 7, 5, 5),
    "N": (5, 7, 7, 7, 5), "O": (2, 5, 5, 5, 2), "P": (6, 5, 6, 4, 4),
    "R": (6, 5, 6, 5, 5), "S": (3, 4, 2, 1, 6), "T": (7, 2, 2, 2, 2),
    "U": (5, 5, 5, 5, 7), "V": (5, 5, 5, 2, 2), "W": (5, 5, 7, 7, 5),
    "X": (5, 5, 2, 5, 5), "Y": (5, 5, 2, 2, 2), ".": (0, 0, 0, 0, 2),
    "-": (0, 0, 7, 0, 0), ":": (0, 2, 0, 2, 0), "/": (1, 1, 2, 4, 4),
    "+": (0, 2, 7, 2, 0), " ": (0, 0, 0, 0, 0),
}


def compose_board_frame(
    fb_u16: tuple[int, ...],
    screen_w: int = 320,
    screen_h: int = 172,
) -> tuple[int, int, list[tuple[int, int, int]]]:
    """Place the 1:1 320x172 firmware screen inside a simplified 1.47B board frame with simulation caption."""
    pad_left = 28
    pad_right = 26
    pad_top = 18
    pad_bot = 28
    out_w = pad_left + screen_w + pad_right
    out_h = pad_top + screen_h + pad_bot

    c_bg = (11, 16, 22)
    c_pcb = (24, 32, 42)
    c_bezel = (14, 19, 25)
    c_usb = (182, 192, 202)
    c_fpc = (198, 114, 40)
    c_boot = (52, 208, 190)
    c_rst = (96, 110, 124)
    c_gold = (210, 168, 68)
    c_label = (154, 176, 194)

    canvas = [c_bg] * (out_w * out_h)

    def fill_rect(x0: int, y0: int, w: int, h: int, col: tuple[int, int, int]) -> None:
        for yy in range(max(0, y0), min(out_h, y0 + h)):
            row = yy * out_w
            for xx in range(max(0, x0), min(out_w, x0 + w)):
                canvas[row + xx] = col

    # USB-C left tab & BOOT/RST edge actuators
    fill_rect(4, pad_top + screen_h // 2 - 26, 12, 52, c_usb)
    fill_rect(pad_left + 32, 3, 22, 6, c_boot)
    fill_rect(pad_left + 32, pad_top + screen_h + 7, 22, 5, c_rst)

    # Rounded PCB silhouette
    bx0, by0, bw, bh = 12, 7, out_w - 20, pad_top + screen_h + 2
    r = 12
    for yy in range(by0, by0 + bh):
        for xx in range(bx0, bx0 + bw):
            dx = 0
            if xx < bx0 + r:
                dx = (bx0 + r) - xx
            elif xx >= bx0 + bw - r:
                dx = xx - (bx0 + bw - r - 1)
            dy = 0
            if yy < by0 + r:
                dy = (by0 + r) - yy
            elif yy >= by0 + bh - r:
                dy = yy - (by0 + bh - r - 1)
            if dx * dx + dy * dy <= r * r:
                canvas[yy * out_w + xx] = c_pcb

    # Folded orange FPC strip & 4 M2 brass standoffs
    fill_rect(15, pad_top + 28, 8, screen_h - 56, c_fpc)
    for sx, sy in [(20, 13), (20, by0 + bh - 14), (bx0 + bw - 8, 13), (bx0 + bw - 8, by0 + bh - 14)]:
        fill_rect(sx - 3, sy - 3, 6, 6, c_gold)

    # Inner dark bezel + 1:1 native 320x172 firmware pixels
    fill_rect(pad_left - 2, pad_top - 2, screen_w + 4, screen_h + 4, c_bezel)
    for py in range(screen_h):
        src_row = py * screen_w
        dst_row = (pad_top + py) * out_w + pad_left
        for px in range(screen_w):
            canvas[dst_row + px] = rgb565_to_rgb24(fb_u16[src_row + px])

    # Honest simulation caption in 3x5 bitmap font along bottom margin
    caption = "SIMULATED C++ SCENE.H  320X172  BOOT TOP / USB-C LEFT"
    cx = 16
    cy = out_h - 11
    for ch in caption:
        rows = GLYPHS_3X5.get(ch, GLYPHS_3X5[" "])
        for ry in range(5):
            bits = rows[ry]
            for rx in range(3):
                if bits & (4 >> rx):
                    canvas[(cy + ry) * out_w + (cx + rx)] = c_label
        cx += 4

    return out_w, out_h, canvas


def lzw_encode_8bit(indices: bytes) -> bytes:
    """Exact GIF89a LZW encoder (bumps code_size when next_code reaches 1 << code_size)."""
    clear_code = 256
    eoi_code = 257

    out_bytes = bytearray()
    bit_buf = 0
    bit_count = 0

    def emit(code: int, width: int) -> None:
        nonlocal bit_buf, bit_count
        bit_buf |= code << bit_count
        bit_count += width
        while bit_count >= 8:
            out_bytes.append(bit_buf & 0xFF)
            bit_buf >>= 8
            bit_count -= 8

    code_size = 9
    next_code = 258
    table: dict[tuple[int, int], int] = {}

    emit(clear_code, code_size)
    if not indices:
        emit(eoi_code, code_size)
        if bit_count:
            out_bytes.append(bit_buf & 0xFF)
        return bytes(out_bytes)

    prefix = indices[0]
    for b in indices[1:]:
        key = (prefix, b)
        hit = table.get(key)
        if hit is not None:
            prefix = hit
        else:
            emit(prefix, code_size)
            if next_code < 4096:
                table[key] = next_code
                if next_code == (1 << code_size) and code_size < 12:
                    code_size += 1
                next_code += 1
            else:
                emit(clear_code, code_size)
                table.clear()
                code_size = 9
                next_code = 258
            prefix = b

    emit(prefix, code_size)
    emit(eoi_code, code_size)
    if bit_count:
        out_bytes.append(bit_buf & 0xFF)
    return bytes(out_bytes)


def pack_subblocks(data: bytes) -> bytes:
    chunks = bytearray()
    for i in range(0, len(data), 255):
        part = data[i : i + 255]
        chunks.append(len(part))
        chunks.extend(part)
    chunks.append(0)
    return bytes(chunks)


def write_gif89a(
    out_path: Path,
    width: int,
    height: int,
    frames_rgb: list[tuple[int, list[tuple[int, int, int]]]],
) -> int:
    # Collect exact colors across all frames; fall back to nearest palette entry if > 256.
    freq: dict[tuple[int, int, int], int] = {}
    for _, pix in frames_rgb:
        for c in pix:
            freq[c] = freq.get(c, 0) + 1

    sorted_colors = [c for c, _ in sorted(freq.items(), key=lambda kv: (-kv[1], kv[0]))]
    palette = sorted_colors[:256]
    while len(palette) < 256:
        palette.append((0, 0, 0))

    color_map: dict[tuple[int, int, int], int] = {c: i for i, c in enumerate(palette)}

    def map_color(c: tuple[int, int, int]) -> int:
        hit = color_map.get(c)
        if hit is not None:
            return hit
        best_i = 0
        best_d = 1 << 30
        for idx, pc in enumerate(palette):
            d = (c[0] - pc[0]) ** 2 + (c[1] - pc[1]) ** 2 + (c[2] - pc[2]) ** 2
            if d < best_d:
                best_d = d
                best_i = idx
        color_map[c] = best_i
        return best_i

    gif = bytearray()
    gif.extend(b"GIF89a")
    # Logical Screen Descriptor: Global Color Table flag=1, color res=7, sort=0, size=7 (256 entries)
    gif.extend(struct.pack("<HHBBB", width, height, 0xF7, 0, 0))
    for r, g, b in palette:
        gif.extend((r, g, b))

    # Netscape 2.0 loop extension (infinite loop = 0)
    gif.extend(b"\x21\xFF\x0BNETSCAPE2.0\x03\x01\x00\x00\x00")

    # Comment extension recording simulation provenance
    comment = b"OpenToy Waveshare 1.47B C++ Scene.h simulation preview (not camera footage)."
    gif.extend(b"\x21\xFE" + pack_subblocks(comment))

    for delay_cs, pix in frames_rgb:
        # Graphic Control Extension: disposal=1 (do not dispose), userInput=0, transparent=0
        gif.extend(struct.pack("<BBBBHB", 0x21, 0xF9, 4, 0x04, delay_cs, 0) + b"\x00")
        # Image Descriptor
        gif.extend(struct.pack("<BHHHHB", 0x2C, 0, 0, width, height, 0))
        idx_bytes = bytes(map_color(c) for c in pix)
        lzw = lzw_encode_8bit(idx_bytes)
        gif.append(8)  # LZW minimum code size
        gif.extend(pack_subblocks(lzw))

    gif.append(0x3B)  # GIF Trailer
    out_path.parent.mkdir(parents=True, exist_ok=True)
    out_path.write_bytes(bytes(gif))
    return len(freq)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, default=DEFAULT_OUT)
    args = parser.parse_args()

    cxx = os.environ.get("CXX", "clang++")
    with tempfile.TemporaryDirectory(prefix="ws147b-gif-") as tmp:
        tmp_path = Path(tmp)
        inc_deps = tmp_path / "inc"
        stage_deps(REPO_ROOT, inc_deps)

        src_cpp = tmp_path / "dump_tour.cpp"
        src_cpp.write_text(CPP_HARNESS, encoding="utf-8")
        exe = tmp_path / "dump_tour"
        raw_bin = tmp_path / "frames.bin"

        includes = [
            WS147B_ROOT / "firmware/Waveshare147b",
            inc_deps,
            EYES_ROOT / "firmware/AnimatronicEyes",
            EYES_ROOT / "firmware/NessoEyes",
            EYES_ROOT / "shared/opentoy",
            EYES_ROOT / "shared",
        ]
        subprocess.run(
            [
                cxx,
                "-std=c++17",
                "-O2",
                "-Wall",
                "-Wextra",
                "-Werror",
                *[f"-I{inc}" for inc in includes],
                str(src_cpp),
                "-o",
                str(exe),
            ],
            check=True,
        )
        subprocess.run([str(exe), str(raw_bin)], check=True)
        blob = raw_bin.read_bytes()

    frame_px = 320 * 172
    record_bytes = 2 + frame_px * 2
    if len(blob) == 0 or len(blob) % record_bytes != 0:
        raise RuntimeError(f"Unexpected dump size: {len(blob)}")

    frame_count = len(blob) // record_bytes
    composed: list[tuple[int, list[tuple[int, int, int]]]] = []
    out_w = out_h = 0
    for i in range(frame_count):
        off = i * record_bytes
        (delay_cs,) = struct.unpack_from("<H", blob, off)
        fb = struct.unpack_from(f"<{frame_px}H", blob, off + 2)
        out_w, out_h, canvas = compose_board_frame(fb)
        composed.append((delay_cs, canvas))

    out_path = args.output.resolve()
    distinct_colors = write_gif89a(out_path, out_w, out_h, composed)
    size_bytes = out_path.stat().st_size
    print(
        f"Wrote {out_path} ({size_bytes} bytes, {frame_count} frames, "
        f"{out_w}x{out_h}, {distinct_colors} exact firmware/board colors)"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
