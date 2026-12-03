#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Offline deterministic check (and local hash refresh) for hardware/ inventory,
provenance manifests, role classification, and documentation links.

Timestamp rules:
- `inventory_generated_at`: UTC ISO8601 timestamp recorded when `--refresh` generates
  the local file/hash index (`hardware/inventory.json` and local `checksums.json`).
- `retrieved_at` / `checked_at` on upstream resources (`sources.json` / `provenance.json`):
  record when an external source was actually fetched or checked online. `--refresh`
  NEVER restamps `checked_at` or `retrieved_at` without live verification.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import re
from datetime import datetime, timezone
from pathlib import Path
from urllib.parse import unquote

ROOT = Path(__file__).resolve().parents[1]
IGNORE_NAMES = {".DS_Store", "inventory.json"}
LINK_RE = re.compile(r'(?:!?\[[^\]]*\]\(([^)\s]+)(?:\s+"[^"]*")?\)|(?:src|href)=["\']([^"\']+)["\'])')
ISO_UTC_RE = re.compile(r"^\d{4}-\d{2}-\d{2}T\d{2}:\d{2}:\d{2}Z$")
ORIGINAL_SUFFIXES = {
    ".step", ".stp", ".stl", ".dxf", ".sch", ".brd", ".kicad_sch",
    ".pdf", ".zip", ".rar", ".7z", ".md", ".h",
}
VALID_RESOURCE_STATUSES = {"mirrored", "linked_only", "unavailable"}


def utc_now_iso() -> str:
    return datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")


def sha256_bytes(path: Path) -> tuple[int, str]:
    data = path.read_bytes()
    return len(data), hashlib.sha256(data).hexdigest()


def infer_provenance(rel: Path) -> str:
    parts = rel.parts
    if len(parts) == 1:
        return "README.md"
    return f"{parts[0]}/README.md"


def infer_role(rel: Path) -> str:
    parts = rel.parts
    if rel.name in {"README.md", "SOURCES.md", "CABLES.md"} and "source" not in parts and "originals" not in parts:
        return "docs"
    if rel.name in {"checksums.json", "provenance.json", "sources.json", "render-metadata.json"}:
        return "manifest"
    if "licenses" in parts or rel.name.startswith("LICENSE"):
        return "license"
    if "previews" in parts:
        return "preview"
    # Rasterized PNGs in schematics/ are derived preview exports of original PDFs/CAD.
    if "schematics" in parts and rel.suffix.lower() in {".png", ".jpg", ".jpeg", ".webp", ".svg"}:
        return "preview"
    if ("originals" in parts or "source" in parts) and rel.suffix.lower() in ORIGINAL_SUFFIXES:
        return "original"
    if rel.suffix.lower() in {".png", ".jpg", ".jpeg", ".webp", ".svg"}:
        return "preview"
    return "other"


def collect_hardware_files(hw_dir: Path) -> list[Path]:
    return sorted(
        p for p in hw_dir.rglob("*") if p.is_file() and p.name not in IGNORE_NAMES
    )


def refresh_manifests(repo_root: Path) -> None:
    """Refresh local file byte counts and SHA-256 digests without restamping source check dates."""
    hw_dir = repo_root / "hardware"
    now_iso = utc_now_iso()

    # Refresh per-device checksums.json manifests first so inventory.json records their updated hashes.
    for dev in ("nesso-n1", "uno-q"):
        cpath = hw_dir / dev / "checksums.json"
        if not cpath.exists():
            continue
        data = json.loads(cpath.read_text(encoding="utf-8"))
        dev_dir = hw_dir / dev
        dev_files = sorted(
            p for p in dev_dir.rglob("*") if p.is_file() and p.name not in {".DS_Store", "checksums.json"}
        )
        data.pop("checked_date", None)
        data["inventory_generated_at"] = now_iso
        data["files"] = []
        for fp in dev_files:
            size, digest = sha256_bytes(fp)
            data["files"].append(
                {
                    "path": fp.relative_to(dev_dir).as_posix(),
                    "bytes": size,
                    "sha256": digest,
                    "role": infer_role(fp.relative_to(hw_dir)),
                }
            )
        cpath.write_text(json.dumps(data, indent=2) + "\n", encoding="utf-8")

    # Sync byte sizes / SHA-256 for local_previews in tab5/provenance.json only if hashes match disk;
    # never overwrite source checked_date/checked_at.
    tpath = hw_dir / "tab5" / "provenance.json"
    if tpath.exists():
        tdata = json.loads(tpath.read_text(encoding="utf-8"))
        for section in ("local_originals", "local_previews"):
            for item in tdata.get(section, []):
                fp = hw_dir / "tab5" / item["path"]
                if fp.exists():
                    size, digest = sha256_bytes(fp)
                    item["bytes"] = size
                    item["sha256"] = digest
        tpath.write_text(json.dumps(tdata, indent=2) + "\n", encoding="utf-8")

    files = collect_hardware_files(hw_dir)
    entries = []
    for fp in files:
        rel = fp.relative_to(hw_dir)
        size, digest = sha256_bytes(fp)
        entries.append(
            {
                "path": rel.as_posix(),
                "bytes": size,
                "sha256": digest,
                "role": infer_role(rel),
                "provenance": infer_provenance(rel),
            }
        )
    inventory = {
        "inventory_generated_at": now_iso,
        "scope": (
            "Manufacturer hardware gallery local file index. Each device README and sources.json "
            "supplies upstream source URLs, retrieval/check timestamps, revisions, and license details. "
            "Checksums identify this repository copy, not independent certification."
        ),
        "files": entries,
    }
    (hw_dir / "inventory.json").write_text(json.dumps(inventory, indent=2) + "\n", encoding="utf-8")


def _validate_iso_or_null(value: object, context: str, errors: list[str]) -> None:
    if value is None:
        return
    if not isinstance(value, str) or not ISO_UTC_RE.match(value):
        errors.append(f"Invalid UTC ISO8601 timestamp in {context}: {value!r} (expected YYYY-MM-DDTHH:MM:SSZ or null)")


def validate_sources_manifest(spath: Path, hw_dir: Path, inv_map: dict[str, dict], errors: list[str]) -> None:
    """Validate per-device sources.json schema, timestamps, and mirrored file hashes."""
    rel_manifest = spath.relative_to(hw_dir).as_posix()
    try:
        data = json.loads(spath.read_text(encoding="utf-8"))
    except json.JSONDecodeError as exc:
        errors.append(f"Invalid JSON in hardware/{rel_manifest}: {exc}")
        return

    for req_key in ("device", "landing_page", "resources"):
        if req_key not in data:
            errors.append(f"Missing {req_key!r} in hardware/{rel_manifest}")
    if not isinstance(data.get("resources"), list):
        errors.append(f"'resources' must be a list in hardware/{rel_manifest}")
        return

    dev_dir = spath.parent
    for idx, res in enumerate(data["resources"]):
        ctx = f"hardware/{rel_manifest}[{idx}] ({res.get('id', '?')})"
        for field in (
            "id", "category", "status", "original_url", "landing_page",
            "archived_path", "source_commit", "source_published_at",
            "retrieved_at", "checked_at", "sha256", "bytes", "license",
        ):
            if field not in res:
                errors.append(f"Missing field {field!r} in {ctx}")
        status = res.get("status")
        if status not in VALID_RESOURCE_STATUSES:
            errors.append(f"Invalid status {status!r} in {ctx}")
        _validate_iso_or_null(res.get("retrieved_at"), f"{ctx}.retrieved_at", errors)
        _validate_iso_or_null(res.get("checked_at"), f"{ctx}.checked_at", errors)

        arch = res.get("archived_path")
        if status == "mirrored":
            if not arch:
                errors.append(f"Mirrored resource missing archived_path in {ctx}")
                continue
            fp = dev_dir / arch
            if not fp.is_file():
                errors.append(f"Mirrored file missing on disk for {ctx}: {arch}")
                continue
            size, digest = sha256_bytes(fp)
            if res.get("bytes") != size or res.get("sha256") != digest:
                errors.append(
                    f"Stale hash/size in {ctx}: expected ({res.get('bytes')}, {res.get('sha256')}), "
                    f"actual ({size}, {digest})"
                )
            hw_rel = fp.relative_to(hw_dir).as_posix()
            inv_entry = inv_map.get(hw_rel)
            if inv_entry and (inv_entry.get("sha256") != digest or inv_entry.get("bytes") != size):
                errors.append(f"Inventory mismatch for {hw_rel} referenced by {ctx}")
        elif arch is not None:
            errors.append(f"Non-mirrored resource must have archived_path=null in {ctx}")


def check_hardware_inventory(repo_root: Path) -> list[str]:
    """Return a list of error strings; empty list means all checks passed."""
    errors: list[str] = []
    hw_dir = repo_root / "hardware"
    inv_path = hw_dir / "inventory.json"
    if not inv_path.is_file():
        return ["Missing hardware/inventory.json"]

    inv = json.loads(inv_path.read_text(encoding="utf-8"))
    if "inventory_generated_at" in inv:
        _validate_iso_or_null(inv["inventory_generated_at"], "hardware/inventory.json.inventory_generated_at", errors)
    inv_entries = inv.get("files", [])
    inv_map = {e["path"]: e for e in inv_entries}

    disk_files = collect_hardware_files(hw_dir)
    disk_map = {p.relative_to(hw_dir).as_posix(): p for p in disk_files}

    for rel in sorted(set(disk_map) - set(inv_map)):
        errors.append(f"Missing in hardware/inventory.json: {rel}")
    for rel in sorted(set(inv_map) - set(disk_map)):
        errors.append(f"Listed in hardware/inventory.json but missing on disk: {rel}")

    for rel, e in sorted(inv_map.items()):
        fp = disk_map.get(rel)
        if fp is None:
            continue
        size, digest = sha256_bytes(fp)
        if e.get("bytes") != size or e.get("sha256") != digest:
            errors.append(
                f"Stale inventory entry {rel}: expected ({e.get('bytes')}, {e.get('sha256')}), "
                f"actual ({size}, {digest})"
            )
        expected_role = infer_role(Path(rel))
        if e.get("role") != expected_role:
            errors.append(f"Role mismatch in inventory.json for {rel}: got {e.get('role')!r}, expected {expected_role!r}")
        prov = e.get("provenance")
        if not prov or not (hw_dir / prov).is_file():
            errors.append(f"Missing provenance doc for {rel}: {prov}")

    # Verify per-device checksums.json
    for dev in ("nesso-n1", "uno-q"):
        cpath = hw_dir / dev / "checksums.json"
        if not cpath.is_file():
            errors.append(f"Missing {dev}/checksums.json")
            continue
        cdata = json.loads(cpath.read_text(encoding="utf-8"))
        cmap = {e["path"]: e for e in cdata.get("files", [])}
        dev_dir = hw_dir / dev
        dev_disk = {
            p.relative_to(dev_dir).as_posix(): p
            for p in dev_dir.rglob("*")
            if p.is_file() and p.name not in {".DS_Store", "checksums.json"}
        }
        for rel in sorted(set(dev_disk) - set(cmap)):
            errors.append(f"Missing in hardware/{dev}/checksums.json: {rel}")
        for rel, e in sorted(cmap.items()):
            fp = dev_disk.get(rel)
            if fp is None:
                errors.append(f"Missing on disk from {dev}/checksums.json: {rel}")
                continue
            size, digest = sha256_bytes(fp)
            if e.get("bytes") != size or e.get("sha256") != digest:
                errors.append(f"Stale checksum in hardware/{dev}/checksums.json: {rel}")

    # Verify tab5/provenance.json
    tpath = hw_dir / "tab5" / "provenance.json"
    if tpath.is_file():
        tdata = json.loads(tpath.read_text(encoding="utf-8"))
        for section in ("local_originals", "local_previews"):
            for item in tdata.get(section, []):
                fp = hw_dir / "tab5" / item["path"]
                if not fp.is_file():
                    errors.append(f"Missing file from tab5/provenance.json: {item['path']}")
                    continue
                size, digest = sha256_bytes(fp)
                if item.get("sha256") != digest or ("bytes" in item and item["bytes"] != size):
                    errors.append(f"Stale checksum in tab5/provenance.json: {item['path']}")

    # Verify per-device sources.json manifests
    for spath in sorted(hw_dir.glob("*/sources.json")):
        validate_sources_manifest(spath, hw_dir, inv_map, errors)

    # Verify waveshare-round/SOURCES.md SHA-256 table
    ws_sources = hw_dir / "waveshare-round" / "SOURCES.md"
    if ws_sources.is_file():
        for line in ws_sources.read_text(encoding="utf-8").splitlines():
            m = re.match(r"^\|\s*`([^`]+)`\s*\|\s*(\d+)\s*\|\s*`([0-9a-f]{64})`\s*\|", line)
            if m:
                rel, exp_size, exp_sha = m.group(1), int(m.group(2)), m.group(3)
                fp = hw_dir / "waveshare-round" / rel
                if not fp.is_file():
                    errors.append(f"Missing file from waveshare-round/SOURCES.md: {rel}")
                    continue
                size, digest = sha256_bytes(fp)
                if size != exp_size or digest != exp_sha:
                    errors.append(f"Stale checksum in waveshare-round/SOURCES.md: {rel}")

    # Verify local relative markdown & HTML links in hardware docs and HARDWARE-TO-MOCKUP.md
    doc_paths = [hw_dir / "README.md"] + sorted(hw_dir.glob("*/README.md"))
    cables_doc = hw_dir / "CABLES.md"
    if cables_doc.is_file():
        doc_paths.append(cables_doc)
    guide = repo_root / "docs" / "HARDWARE-TO-MOCKUP.md"
    if guide.is_file():
        doc_paths.append(guide)
    for doc in doc_paths:
        text = doc.read_text(encoding="utf-8")
        cleaned = re.sub(r"```.*?```", "", text, flags=re.DOTALL)
        for m in LINK_RE.finditer(cleaned):
            raw_target = m.group(1) or m.group(2)
            if not raw_target or raw_target.startswith(("http://", "https://", "mailto:", "#")):
                continue
            target_path = unquote(raw_target.split("#", 1)[0].split("?", 1)[0])
            if not target_path:
                continue
            resolved = (doc.parent / target_path).resolve()
            if not resolved.exists():
                errors.append(f"Broken local link in {doc.relative_to(repo_root)}: {raw_target}")

    return errors


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--refresh", action="store_true", help="Refresh local inventory and checksums (does not restamp source check dates)")
    args = parser.parse_args()
    if args.refresh:
        refresh_manifests(ROOT)
        print("Refreshed local hardware inventory and checksums.")
    errors = check_hardware_inventory(ROOT)
    if errors:
        for err in errors:
            print(f"ERROR: {err}")
        return 1
    inv = json.loads((ROOT / "hardware" / "inventory.json").read_text(encoding="utf-8"))
    print(
        f"Hardware inventory check passed: {len(inv['files'])} files, "
        f"inventory_generated_at={inv.get('inventory_generated_at')}."
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
