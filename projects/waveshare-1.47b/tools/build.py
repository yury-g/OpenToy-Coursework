#!/usr/bin/env python3
"""Stage canonical OpenToy dependencies externally and compile Waveshare147b; never upload/flash."""
import argparse
from pathlib import Path
import shutil
import subprocess
import tempfile

FQBN = (
    'esp32:esp32:esp32s3:'
    'FlashSize=16M,PSRAM=opi,USBMode=hwcdc,CDCOnBoot=cdc,PartitionScheme=app3M_fat9M_16MB'
)


def stage_dependencies(repo: Path, sketch: Path) -> None:
  eyes = repo / 'projects/animatronic-eyes'
  for group, names in [
      ('firmware/NessoEyes', ['TouchReaction.h', 'Idle.h', 'Presentation.h']),
      ('firmware/AnimatronicEyes', ['Companion.h', 'Controls.h', 'Personality.h']),
      ('shared/opentoy', ['Protocol.h', 'FaceProtocol.h', 'EyePixels.h', 'DoodleProtocol.h', 'DoodlePixels.h']),
      ('shared', ['TinyFont3x5.h', 'Telemetry.h']),
  ]:
    for name in names:
      shutil.copy2(eyes / group / name, sketch / name)

  staged_map = [
      (repo / 'projects/gravity-water/firmware/GravityWaterNesso/src/fluid',
       sketch / 'deps/fluid', ['Particles.h', 'Gravity.h', 'Motion.h']),
      (repo / 'projects/gravity-water/firmware/GravityWaterNesso',
       sketch / 'deps/water', ['NessoPixels.h']),
      (repo / 'projects/orange-face/firmware/OrangeFace',
       sketch / 'deps/orange', ['Reactions.h', 'Orientation.h']),
      (repo / 'projects/nesso-n1/firmware/NessoFace',
       sketch / 'deps/nesso', ['Reactions.h', 'Orientation.h']),
      (repo / 'projects/waveshare-1.69/firmware/Curious169',
       sketch / 'deps/imu', ['Qmi8658.h']),
  ]
  for src_dir, dst_dir, names in staged_map:
    dst_dir.mkdir(parents=True, exist_ok=True)
    for name in names:
      shutil.copy2(src_dir / name, dst_dir / name)

  shutil.copy2(repo / 'LICENSE', sketch / 'LICENSE-OpenToy.txt')
  shutil.copy2(eyes / 'LICENSE', sketch / 'LICENSE-AnimatronicEyes.txt')


def main() -> None:
  p = argparse.ArgumentParser(description=__doc__)
  p.add_argument('--build-path', type=Path, required=True)
  p.add_argument('--config-file', type=Path)
  p.add_argument('--cli', default='arduino-cli')
  a = p.parse_args()

  root = Path(__file__).resolve().parents[1]
  repo = root.parents[1]
  build = a.build_path.resolve()
  if build.is_relative_to(repo):
    p.error('Build output must be outside the repository')
  build.mkdir(parents=True, exist_ok=True)

  with tempfile.TemporaryDirectory(prefix='ws147b-build-', dir=build.parent) as temp:
    sketch = Path(temp) / 'Waveshare147b'
    shutil.copytree(root / 'firmware/Waveshare147b', sketch)
    stage_dependencies(repo, sketch)

    cmd = [a.cli]
    if a.config_file:
      cmd += ['--config-file', str(a.config_file.resolve())]
    subprocess.run(
        cmd + [
            'compile',
            '--fqbn',
            FQBN,
            '--build-property',
            'compiler.cpp.extra_flags=-std=gnu++17',
            '--build-path',
            str(build),
            str(sketch),
        ],
        check=True,
    )


if __name__ == '__main__':
  main()
