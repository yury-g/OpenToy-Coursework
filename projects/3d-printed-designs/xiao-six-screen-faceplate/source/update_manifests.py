#!/usr/bin/env python3
"""Deterministic SHA-256 manifest regenerator and cross-report consistency / privacy verifier
for projects/3d-printed-designs/xiao-six-screen-faceplate/.

Usage:
  python3 projects/3d-printed-designs/xiao-six-screen-faceplate/source/update_manifests.py
  python3 projects/3d-printed-designs/xiao-six-screen-faceplate/source/update_manifests.py --check
"""

from __future__ import annotations

import argparse
import hashlib
import json
import zipfile
from datetime import datetime, timezone
from pathlib import Path

PROJ_DIR = Path(__file__).resolve().parent.parent
REPO_ROOT = PROJ_DIR.parents[2]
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

    # 1. Verify verification/sha256.json matches all live files
    assert SHA_MANIFEST.exists(), f"Missing {SHA_MANIFEST}"
    sha_doc = json.loads(SHA_MANIFEST.read_text(encoding="utf-8"))
    live_entries = collect_project_files()
    live_map = {e["path"]: (e["sha256"], e["bytes"]) for e in live_entries}
    rec_map = {e["path"]: (e["sha256"], e["bytes"]) for e in sha_doc["files"]}
    assert live_map == rec_map, (
        f"sha256.json out of sync with disk! diff_keys={set(live_map.keys()) ^ set(rec_map.keys())}, "
        f"mismatched={[k for k in live_map if rec_map.get(k) != live_map[k]]}"
    )

    # 2. Verify geometry-verification.json & part-ids.json STL and CAD hashes
    geom_doc = json.loads((VERIFY_DIR / "geometry-verification.json").read_text(encoding="utf-8"))
    ids_doc = json.loads((VERIFY_DIR / "part-ids.json").read_text(encoding="utf-8"))
    assert geom_doc["scad_source"]["sha256"] == live_map["cad/xiao_six_screen_faceplate.scad"][0]
    assert geom_doc["parameters_json"]["sha256"] == live_map["cad/parameters.json"][0]
    for pid, mrec in geom_doc["exported_meshes"].items():
        stl_rel = mrec["stl_file"]
        assert mrec["sha256"] == live_map[stl_rel][0], f"geometry-verification.json stale hash for {stl_rel}"
        assert ids_doc["parts"][pid]["sha256"] == live_map[stl_rel][0], f"part-ids.json stale hash for {stl_rel}"

    # 3. Verify slicer-verification.json, text-legibility-and-toolpaths.json, and print/u1-sliced/u1-sliced-manifest.json
    slicer_doc = json.loads((VERIFY_DIR / "slicer-verification.json").read_text(encoding="utf-8"))
    text_doc = json.loads((VERIFY_DIR / "text-legibility-and-toolpaths.json").read_text(encoding="utf-8"))
    u1_man_path = PROJ_DIR / "print" / "u1-sliced" / "u1-sliced-manifest.json"
    u1_man = json.loads(u1_man_path.read_text(encoding="utf-8"))

    assert u1_man["source_hashes"]["cad/xiao_six_screen_faceplate.scad"] == live_map["cad/xiao_six_screen_faceplate.scad"][0]
    assert u1_man["source_hashes"]["cad/parameters.json"] == live_map["cad/parameters.json"][0]
    assert u1_man["source_hashes"]["verification/geometry-verification.json"] == live_map["verification/geometry-verification.json"][0]

    for plate_name, pm in slicer_doc["portable_geometry_only_3mf_plates"].items():
        assert pm["sha256"] == live_map[pm["file"]][0], f"Stale portable 3MF hash for {plate_name}"

    for u1_name, urec in u1_man["plates"].items():
        rel_u1 = urec["saved_file"]
        assert urec["sha256"] == live_map[rel_u1][0], f"Stale saved U1 .gcode.3mf hash for {rel_u1}"
        assert urec["source_portable_geometry_3mf_sha256"] == live_map[urec["source_portable_geometry_3mf"]][0]

    for _, sheet_rec in text_doc["rendered_toolpath_preview_sheets"].items():
        s_rel = sheet_rec["file"]
        assert sheet_rec["sha256"] == live_map[s_rel][0], f"Stale toolpath sheet hash for {s_rel}"

    # 4. Privacy & MD5 audit across all project files (including inside .3mf and .gcode.3mf zip containers)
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
            "project": "xiao-six-screen-faceplate",
            "part_revision": "R1",
            "physical_status": "not_tested_unprinted",
            "file_count": len(entries),
            "files": entries,
        }
        SHA_MANIFEST.write_text(json.dumps(doc, indent=2) + "\n", encoding="utf-8")
        print(f"Updated {SHA_MANIFEST.relative_to(REPO_ROOT)} ({len(entries)} tracked files).")

    summary = verify_cross_manifests_and_privacy()
    print(
        f"[PASS] All cross-report SHA-256 hashes, MD5 checksums, and privacy audits passed "
        f"({summary['verified_files']} files, {summary['verified_3mf_and_gcode_3mf_archives']} 3MF/.gcode.3mf containers)."
    )


if __name__ == "__main__":
    main()
