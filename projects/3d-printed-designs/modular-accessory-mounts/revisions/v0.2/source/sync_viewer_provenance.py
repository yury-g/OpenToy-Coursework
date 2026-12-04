#!/usr/bin/env python3
"""Write deterministic `viewer/provenance.json` mapping all `/modmount/` runtime assets to canonical SHA-256s."""

from __future__ import annotations

import hashlib
import json
from pathlib import Path

REV_DIR = Path(__file__).resolve().parent.parent
MOD_DIR = REV_DIR.parent.parent
WORK_ROOT = MOD_DIR.parents[2]
VIEWER_DIR = MOD_DIR / "viewer"


def sha256_file(p: Path) -> str:
    return hashlib.sha256(p.read_bytes()).hexdigest()


def main() -> None:
    VIEWER_DIR.mkdir(parents=True, exist_ok=True)
    tracked_files = [
        REV_DIR / "cad" / "modmount_v02.scad",
        REV_DIR / "cad" / "parameters_v02.json",
        REV_DIR / "part-ids.json",
        MOD_DIR / "source" / "vendor" / "LEGO.scad",
        *sorted((REV_DIR / "print").glob("*.stl")),
        *sorted((REV_DIR / "print").glob("*.3mf")),
        *sorted((REV_DIR / "cad" / "sim").glob("*.stl")),
    ]
    source_sha256 = {
        str(p.relative_to(WORK_ROOT)): sha256_file(p) for p in tracked_files
    }
    prov = {
        "schema": "opentoy-viewer-provenance-v1",
        "viewer": "modmount",
        "design_release": "0.2.0",
        "part_revision": "R2",
        "interface_version": "opentoy-modmount-v0.1",
        "threejs_version": "0.185.1",
        "sourceSha256": source_sha256,
    }
    out = VIEWER_DIR / "provenance.json"
    out.write_text(json.dumps(prov, indent=2) + "\n")
    print(f"Wrote {out.relative_to(WORK_ROOT)} ({len(source_sha256)} tracked files)")


if __name__ == "__main__":
    main()
