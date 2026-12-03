#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Compile RlcdSuite v0.2.8 (RoadChase + Eyes 1 + Dither Gallery + Vibes + Qwiic Accessories) for Waveshare ESP32-S3-RLCD-4.2."""
import argparse
import shutil
import subprocess
import tempfile
from pathlib import Path

FQBN = (
    'esp32:esp32:esp32s3:'
    'FlashSize=16M,FlashMode=qio,PSRAM=opi,CDCOnBoot=cdc,USBMode=hwcdc,PartitionScheme=app3M_fat9M_16MB'
)


def main() -> None:
  parser = argparse.ArgumentParser(description=__doc__)
  parser.add_argument('--build-path', type=Path, required=True)
  parser.add_argument('--revision', default='local')
  parser.add_argument('--opt', choices=('O3', 'O2', 'Os'), default='O3')
  parser.add_argument('--cli', default='arduino-cli')
  args = parser.parse_args()

  root = Path(__file__).resolve().parents[1]
  checkout = root.parents[1]
  build = args.build_path.resolve()
  if build.is_relative_to(checkout):
    parser.error('Build output must be outside the Git checkout')
  if not args.revision.replace('-', '').replace('.', '').isalnum():
    parser.error('Invalid revision')

  build.mkdir(parents=True, exist_ok=True)
  rc_root = root / 'firmware/RoadChase'
  eyes_rlcd_root = root / 'firmware/RlcdEyes'
  eyes_root = root.parent / 'animatronic-eyes'
  dg_engine = root.parent / 'dither-gallery/engine'
  vibes_engine = root.parent / 'vibes/engine'

  with tempfile.TemporaryDirectory(prefix='rlcd-suite-', dir=build.parent) as tmp:
    sketch = Path(tmp) / 'RlcdSuite'
    shutil.copytree(root / 'firmware/RlcdSuite', sketch)

    # Stage ST7305 vendor driver at sketch root so arduino-cli compiles ST7305_U8g2.cpp once.
    for drv_file in ('ST7305_U8g2.h', 'ST7305_U8g2.cpp'):
      shutil.copy2(rc_root / drv_file, sketch / drv_file)

    # Stage header-only RoadChase modules under rc/ preserving relative includes.
    rc_dst = sketch / 'rc'
    rc_dst.mkdir()
    shutil.copy2(rc_root / 'Metadata.h', rc_dst / 'Metadata.h')
    for subdir in ('audio', 'controls', 'core', 'panel', 'renderer'):
      shutil.copytree(rc_root / subdir, rc_dst / subdir)

    # Stage RlcdEyes presentation & battery headers under eyes/ (without competing Board.cpp / Rlcd.cpp).
    eyes_dst = sketch / 'eyes'
    eyes_dst.mkdir()
    for eye_hdr in ('Display.h', 'NativeEyes.h', 'Metadata.h', 'Battery.h'):
      shutil.copy2(eyes_rlcd_root / eye_hdr, eyes_dst / eye_hdr)

    # Stage portable header-only Dither Gallery engine under dg/.
    dg_dst = sketch / 'dg'
    dg_dst.mkdir()
    for dg_hdr in dg_engine.glob('*.h'):
      shutil.copy2(dg_hdr, dg_dst / dg_hdr.name)

    # Stage portable header-only Vibes engine under vibes/.
    vibes_dst = sketch / 'vibes'
    vibes_dst.mkdir()
    for vb_hdr in vibes_engine.glob('*.h'):
      shutil.copy2(vb_hdr, vibes_dst / vb_hdr.name)

    # Stage shared Animatronic Eyes & OpenToy headers at sketch root (canonical build pattern).
    for folder, names in [
        ('shared/opentoy', ['Protocol.h', 'FaceProtocol.h', 'EyePixels.h']),
        ('shared', ['TinyFont3x5.h', 'Telemetry.h']),
        ('firmware/AnimatronicEyes', ['Controls.h', 'Personality.h', 'Companion.h']),
        ('firmware/NessoEyes', ['Idle.h', 'Presentation.h', 'TouchReaction.h']),
    ]:
      for name in names:
        shutil.copy2(eyes_root / folder / name, sketch / name)

    (sketch / 'BuildRevision.h').write_text(
        '#define OPENTOY_BUILD_REV "' + args.revision + '"\n',
        encoding='utf-8',
    )
    opt_flag = f'-{args.opt}'
    subprocess.run(
        [
            args.cli,
            'compile',
            '--fqbn',
            FQBN,
            '--build-property',
            f'compiler.optimization_flags={opt_flag}',
            '--build-property',
            f'compiler.optimization_flags.release={opt_flag}',
            '--build-path',
            str(build),
            str(sketch),
        ],
        check=True,
    )


if __name__ == '__main__':
  main()
