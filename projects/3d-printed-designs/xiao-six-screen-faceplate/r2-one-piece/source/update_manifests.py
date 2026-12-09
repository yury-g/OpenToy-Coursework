#!/usr/bin/env python3
"""Deterministic SHA-256 manifest regenerator and cross-report consistency / privacy verifier
for projects/3d-printed-designs/xiao-six-screen-faceplate/r2-one-piece/.

Usage:
  python3 projects/3d-printed-designs/xiao-six-screen-faceplate/r2-one-piece/source/update_manifests.py
  python3 projects/3d-printed-designs/xiao-six-screen-faceplate/r2-one-piece/source/update_manifests.py --check
"""

from __future__ import annotations

import argparse
import hashlib
import json
import zipfile
from datetime import datetime, timezone
from pathlib import Path

PROJ_DIR = Path(__file__).resolve().parent.parent
REPO_ROOT = PROJ_DIR.parents[3]
VERIFY_DIR = PROJ_DIR / "verification"
SHA_MANIFEST = VERIFY_DIR / "sha256.json"


def sha256_file(p: Path) -> str:
    return hashlib.sha256(p.read_bytes()).hexdigest()


def collect_project_files() -> list[dict]:
    entries: list[dict] = []
    for p in sorted(PROJ_DIR.rglob("*")):
        if not p.is_file() or "__pycache__" in p.parts or p.name == ".DS_Store" or p == SHA_MANIFEST:
            continue
        rel = p.relative_to(PROJ_DIR).as_posix()
        entries.append(
            {
                "path": rel,
                "sha256": sha256_file(p),
                "bytes": p.stat().st_size,
            }
        )
    return entries


def verify_cross_manifests_and_privacy() -> dict:
    home_tok = "/" + "Users/"
    var_tok = "/" + "var/folders/"
    priv_tok = "/" + "private/var/"
    user_tok = Path.home().name

    assert SHA_MANIFEST.exists(), f"Missing {SHA_MANIFEST}"
    sha_doc = json.loads(SHA_MANIFEST.read_text(encoding="utf-8"))
    live_entries = collect_project_files()
    live_map = {e["path"]: (e["sha256"], e["bytes"]) for e in live_entries}
    rec_map = {e["path"]: (e["sha256"], e["bytes"]) for e in sha_doc["files"]}
    assert live_map == rec_map, (
        f"sha256.json out of sync with disk! diff_keys={set(live_map.keys()) ^ set(rec_map.keys())}, "
        f"mismatched={[k for k in live_map if rec_map.get(k) != live_map[k]]}"
    )

    geom_doc = json.loads((VERIFY_DIR / "geometry-verification.json").read_text(encoding="utf-8"))
    strain_doc = json.loads((VERIFY_DIR / "strain-and-clearance-report.json").read_text(encoding="utf-8"))
    slicer_doc = json.loads((VERIFY_DIR / "slicer-verification.json").read_text(encoding="utf-8"))
    u1_man = json.loads((PROJ_DIR / "print" / "u1-sliced" / "u1-sliced-manifest.json").read_text(encoding="utf-8"))

    scad_sha = live_map["cad/xiao_six_screen_onepiece.scad"][0]
    param_sha = live_map["cad/parameters.json"][0]
    stl_sha = live_map["print/xiao_six_screen_onepiece.stl"][0]

    assert geom_doc["scad_sha256"] == scad_sha
    assert geom_doc["parameters_sha256"] == param_sha
    assert geom_doc["mesh_verification"]["sha256"] == stl_sha
    assert geom_doc["mesh_verification"]["shells"] == 1
    assert strain_doc["scad_sha256"] == scad_sha
    assert strain_doc["stl_sha256"] == stl_sha

    assert u1_man["source_hashes"]["cad/xiao_six_screen_onepiece.scad"] == scad_sha
    assert u1_man["source_hashes"]["cad/parameters.json"] == param_sha
    assert u1_man["source_hashes"]["print/xiao_six_screen_onepiece.stl"] == stl_sha
    assert u1_man["source_hashes"]["verification/geometry-verification.json"] == live_map["verification/geometry-verification.json"][0]

    pm = slicer_doc["portable_geometry_only_3mf_plate"]
    assert pm["object_count"] == 1 and pm["sha256"] == live_map[pm["file"]][0]

    sm = slicer_doc["saved_machine_specific_u1_plate"]
    assert sm["placed_object_count"] == 1 and sm["sha256"] == live_map[sm["saved_file"]][0]

    for _, srec in slicer_doc["rendered_gcode_preview_sheets"].items():
        assert srec["sha256"] == live_map[srec["file"]][0], f"Stale G-code preview hash for {srec['file']}"

    zip_containers_checked = 0
    for e in live_entries:
        p = PROJ_DIR / e["path"]
        if p.suffix in (".md", ".json", ".scad", ".py", ".txt"):
            t = p.read_text(encoding="utf-8")
            for bad in (home_tok, var_tok, priv_tok):
                assert bad not in t, f"Forbidden private path {bad!r} found in {e['path']}"
        elif p.name.endswith(".3mf"):
            zip_containers_checked += 1
            with zipfile.ZipFile(p, "r") as zf:
                names = set(zf.namelist())
                for zi in zf.infolist():
                    zt = zf.read(zi.filename).decode("utf-8", errors="replace")
                    for bad in (home_tok, var_tok, priv_tok, user_tok, "printhost_apikey", "access_code"):
                        assert not (bad and bad in zt), f"Forbidden token {bad!r} in {e['path']}:{zi.filename}"
                if "Metadata/plate_1.gcode" in names:
                    gc_b = zf.read("Metadata/plate_1.gcode")
                    md5_s = zf.read("Metadata/plate_1.gcode.md5").decode("utf-8").strip()
                    assert md5_s == hashlib.md5(gc_b).hexdigest().upper(), f"MD5 mismatch inside {e['path']}"

    return {
        "verified_files": len(live_entries),
        "verified_3mf_and_gcode_3mf_archives": zip_containers_checked,
    }


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("--check", action="store_true", help="Verify manifests without writing sha256.json")
    args = ap.parse_args()

    if not args.check:
        entries = collect_project_files()
        doc = {
            "generated_at_utc": datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
            "project": "xiao-six-screen-faceplate-r2-one-piece",
            "part_revision": "R2",
            "printed_part_count": 1,
            "loose_fasteners_or_clamps": 0,
            "physical_status": "not_tested_unprinted",
            "file_count": len(entries),
            "files": entries,
        }
        SHA_MANIFEST.write_text(json.dumps(doc, indent=2) + "\n", encoding="utf-8")
        print(f"Updated {SHA_MANIFEST.relative_to(REPO_ROOT)} ({len(entries)} tracked files).")

    summary = verify_cross_manifests_and_privacy()
    print(
        f"[PASS] All R2 cross-report SHA-256 hashes, MD5 checksums, 1-object invariants, and privacy audits passed "
        f"({summary['verified_files']} files, {summary['verified_3mf_and_gcode_3mf_archives']} 3MF/.gcode.3mf containers)."
    )


if __name__ == "__main__":
    main()
