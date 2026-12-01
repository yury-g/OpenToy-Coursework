#!/usr/bin/env python3
"""Stage canonical OpenToy Eyes dependencies and compile xiao-qwiic-oled outside Git."""
import argparse
from pathlib import Path
import shutil
import subprocess
import tempfile

FQBN = 'esp32:esp32:XIAO_ESP32S3:USBMode=hwcdc,CDCOnBoot=default,PartitionScheme=default_8MB'


def main():
  p = argparse.ArgumentParser(description=__doc__)
  p.add_argument('--mode', choices=('hello', 'curious'), required=True)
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

  mode_flag = 0 if a.mode == 'hello' else 1
  eyes = repo / 'projects/animatronic-eyes'

  with tempfile.TemporaryDirectory(prefix=f'xiao-qwiic-{a.mode}-', dir=build.parent) as temp:
    sketch = Path(temp) / 'XiaoQwiicOled'
    shutil.copytree(root / 'firmware/XiaoQwiicOled', sketch)
    for group, names in [
        ('firmware/NessoEyes', ['TouchReaction.h', 'Idle.h', 'Presentation.h']),
        ('firmware/AnimatronicEyes', ['Companion.h', 'Controls.h', 'Personality.h']),
        ('shared/opentoy', ['Protocol.h', 'FaceProtocol.h', 'EyePixels.h']),
        ('shared', ['TinyFont3x5.h', 'Telemetry.h']),
    ]:
      for name in names:
        shutil.copy2(eyes / group / name, sketch / name)

    cmd = [a.cli]
    if a.config_file:
      cmd += ['--config-file', str(a.config_file.resolve())]
    subprocess.run(
        cmd + [
            'compile',
            '--fqbn',
            FQBN,
            '--build-property',
            f'compiler.cpp.extra_flags=-std=gnu++17 -DXIAO_QWIIC_DEFAULT_MODE={mode_flag}',
            '--build-path',
            str(build),
            str(sketch),
        ],
        check=True,
    )


if __name__ == '__main__':
  main()
