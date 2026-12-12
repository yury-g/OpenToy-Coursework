#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Rebuild the browser suite from the same C++ headers used for the display."""
from pathlib import Path
import hashlib
import json
import os
import shlex
import subprocess
import tempfile

SUITE = Path(__file__).resolve().parents[1]
ROOT = SUITE.parents[2]
OUT = SUITE / 'viewer'
CXX = os.environ.get("EMXX", "em++")
SRC = 'tools/tour_web.cpp'
FLAGS = ['-std=c++17', '-O3', '-DNDEBUG', '-fno-exceptions', '-ffile-prefix-map=' + str(ROOT) + '=.',
         '-sMODULARIZE=1', '-sEXPORT_ES6=1', '-sENVIRONMENT=web', '-sFILESYSTEM=0',
         '-sEXPORTED_RUNTIME_METHODS=HEAPU8,UTF8ToString', '-sINITIAL_MEMORY=33554432', '-sSTACK_SIZE=1048576']

def digest(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()

def main():
    with tempfile.TemporaryDirectory() as td:
        deps = Path(td) / 'tour.d'
        subprocess.run([CXX, *FLAGS, SRC, '-MMD', '-MF', str(deps), '-o', 'viewer/tour-core.js'],
                       check=True, cwd=SUITE)
        files = shlex.split(deps.read_text().replace('\\\n', ' ').split(':', 1)[1])
        sources = {(SUITE / f).resolve() for f in files}
        sources.update([Path(__file__).resolve(), SUITE / SRC])
        obj = {
            "compiler": subprocess.check_output([CXX, '--version'], text=True).splitlines()[0],
            "sourceSha256": {p.relative_to(ROOT).as_posix(): digest(p) for p in sorted(sources)},
            "outputs": {p.name: digest(p) for p in [OUT/'tour-core.wasm', OUT/'tour-core.js']}
        }
        (OUT / 'tour-core.wasm').chmod(0o644)
        (OUT / 'tour-build.json').write_text(json.dumps(obj, indent=2) + '\n')
        print(f"{len(sources)} source files · {obj['outputs']['tour-core.wasm']}")

if __name__ == '__main__':
    main()
