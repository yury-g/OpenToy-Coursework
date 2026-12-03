#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Separate-process baseline/candidate review; writes only to a new output directory."""
import argparse, hashlib, json, os, shlex, subprocess
from pathlib import Path
ROOT = Path(__file__).resolve().parent
ap = argparse.ArgumentParser(description=__doc__)
ap.add_argument('--repo', type=Path, required=True)
ap.add_argument('--out', type=Path, required=True)
a = ap.parse_args()
repo, out = a.repo.resolve(), a.out.resolve()
out.mkdir(parents=True, exist_ok=False)
revisions = {'base': 'e91c7a7a262dcde19dbe084f5cb2e7f20a1f89c4',
             'candidate': 'f1ad40ea3075422ef1fd461d0beb2c568f25e050'}
cxx = shlex.split(os.environ.get('CXX', 'clang++'))
flags = ['-std=c++14', '-O3', '-g', '-fsanitize=address,undefined', '-fno-omit-frame-pointer']
for name, rev in revisions.items():
    archive = out / (name + '.tar')
    with archive.open('wb') as f:
        subprocess.run(['git', '-C', str(repo), 'archive', rev, 'projects/dither-gallery'], stdout=f, check=True)
    checkout = out / name
    checkout.mkdir()
    subprocess.run(['tar', '-xf', str(archive), '-C', str(checkout)], check=True)
    include = checkout / 'projects/dither-gallery/engine'
    for tool in ['kernels', 'patterns', 'cache', 'lut_boundary']:
        exe = out / (name + '-' + tool)
        subprocess.run(cxx + flags + ['-I', str(include), str(ROOT / (tool + '.cpp')), '-o', str(exe)], check=True)
        args = [str(exe)]
        if tool in ['kernels', 'patterns']:
            args += [str(out / (name + '-' + tool + '.bin'))]
        subprocess.run(args, check=True)
    archive.unlink()
hashes = {name: hashlib.sha256((out / (name + '-kernels.bin')).read_bytes()).hexdigest() for name in revisions}
assert hashes['base'] == hashes['candidate'], hashes
(out / 'kernel-hashes.json').write_text(json.dumps(hashes, indent=2) + '\n')
subprocess.run([os.environ.get('PYTHON', 'python3'), str(ROOT / 'compare.py')], cwd=out, check=True)
print('Separate-binary kernel/zoom comparison: exact. Pattern metrics:', out / 'pattern-results.json')
