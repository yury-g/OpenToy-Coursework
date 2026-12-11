#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""OFFLINE DRY-RUN ONLY — Source-backed 16 MiB partition migration planner for Waveshare 7" V1.2.

IMPORTANT: This tool is STRICTLY an offline dry-run verifier (`livePreflightImplemented=False`).
It does NOT talk to serial/USB hardware and MUST NOT be treated as a live flasher.
Before any future hardware write, live qualification must freshly read and verify 0x8000 (table),
0xe000 (otadata), and 0x400000..0x700000 (all-0xFF candidate app1) directly on silicon.

Reference ESP-IDF v5.5.4 OTA slot selection:
  https://github.com/espressif/esp-idf/blob/v5.5.4/components/bootloader_support/src/bootloader_utility.c#L354-L439
"""
from __future__ import annotations

import argparse
import hashlib
import json
import struct
import zlib
from dataclasses import dataclass
from pathlib import Path
from typing import Any

FLASH_16MB_BYTES = 16 * 1024 * 1024
PT_OFFSET = 0x8000
PT_SIZE = 0x1000
PT_MAGIC = 0x50AA
MD5_MAGIC = 0xEBEB
OTADATA_OFFSET = 0xE000
OTADATA_SIZE = 0x2000
OTADATA_SECTOR_SIZE = 0x1000
APP_ALIGNMENT = 0x10000
SECTOR_ALIGNMENT = 0x1000

INSTALLED_5ENTRY_TABLE_SHA256 = "c798c1173b1d0175c33f06340268885c4385ff5129206d90bda416ad99ea8ddd"
EXPECTED_CANDIDATE_TABLE_SHA256 = "066653740872ecc2af4e6ebd026eade6c170ac0a58c5ed802834f4afbbc9ef50"

# ESP-IDF esp_ota_img_states_t values
OTA_IMG_NEW = 0x00000000
OTA_IMG_PENDING_VERIFY = 0x00000001
OTA_IMG_VALID = 0x00000002
OTA_IMG_INVALID = 0x00000003
OTA_IMG_ABORTED = 0x00000004
OTA_IMG_UNDEFINED = 0xFFFFFFFF

OTA_STATE_NAMES = {
    OTA_IMG_NEW: "NEW",
    OTA_IMG_PENDING_VERIFY: "PENDING_VERIFY",
    OTA_IMG_VALID: "VALID",
    OTA_IMG_INVALID: "INVALID",
    OTA_IMG_ABORTED: "ABORTED",
    OTA_IMG_UNDEFINED: "UNDEFINED",
}

TYPE_NAMES = {
    0x00: "app",
    0x01: "data",
}
SUBTYPE_NAMES = {
    (0x00, 0x00): "factory",
    (0x00, 0x10): "ota_0",
    (0x00, 0x11): "ota_1",
    (0x01, 0x00): "ota",
    (0x01, 0x02): "nvs",
    (0x01, 0x03): "coredump",
    (0x01, 0x82): "spiffs",
}
TYPE_FROM_NAME = {v: k for k, v in TYPE_NAMES.items()}
SUBTYPE_FROM_NAME = {v: k[1] for k, v in SUBTYPE_NAMES.items()}


@dataclass(frozen=True)
class PartitionEntry:
    name: str
    ptype: int
    subtype: int
    offset: int
    size: int
    flags: int = 0

    @property
    def end(self) -> int:
        return self.offset + self.size


EXPECTED_CANDIDATE_ENTRIES = [
    PartitionEntry("nvs", 0x01, 0x02, 0x9000, 0x5000, 0),
    PartitionEntry("otadata", 0x01, 0x00, 0xE000, 0x2000, 0),
    PartitionEntry("app0", 0x00, 0x10, 0x10000, 0x300000, 0),
    PartitionEntry("spiffs", 0x01, 0x82, 0x310000, 0xE0000, 0),
    PartitionEntry("coredump", 0x01, 0x03, 0x3F0000, 0x10000, 0),
    PartitionEntry("app1", 0x00, 0x11, 0x400000, 0x300000, 0),
]


def esp_otadata_crc32(ota_seq: int) -> int:
    """ESP-IDF bootloader_common.c esp_rom_crc32_le(UINT32_MAX, &ota_seq, 4)."""
    return zlib.crc32(struct.pack("<I", ota_seq), 0xFFFFFFFF) & 0xFFFFFFFF


def inspect_otadata_preflight(
    otadata_bytes: bytes,
    old_app_count: int = 1,
    new_app_count: int = 2,
) -> dict[str, Any]:
    """Decode both 4 KiB otadata sectors and reject unsafe sequences/states under ESP-IDF v5.5.4."""
    reasons: list[str] = []
    if len(otadata_bytes) != OTADATA_SIZE:
        return {"ok": False, "reasons": [f"otadata must be {OTADATA_SIZE} B, got {len(otadata_bytes)} B"], "sectors": []}
    if old_app_count < 1 or new_app_count < 1:
        return {"ok": False, "reasons": ["Invalid app slot count"], "sectors": []}

    sectors: list[dict[str, Any]] = []
    valid_boot_candidates: list[dict[str, Any]] = []

    for idx in range(2):
        sec = otadata_bytes[idx * OTADATA_SECTOR_SIZE : (idx + 1) * OTADATA_SECTOR_SIZE]
        ota_seq, _label, ota_state, crc = struct.unpack_from("<I20sII", sec, 0)
        rest_all_ff = sec[32:] == (b"\xff" * (OTADATA_SECTOR_SIZE - 32))
        all_ff = sec == (b"\xff" * OTADATA_SECTOR_SIZE)
        expected_crc = esp_otadata_crc32(ota_seq)
        crc_ok = crc == expected_crc
        seq_active = ota_seq not in (0, 0xFFFFFFFF)
        state_name = OTA_STATE_NAMES.get(ota_state, f"UNKNOWN(0x{ota_state:08x})")
        sector_valid = seq_active and crc_ok and rest_all_ff
        sec_info = {
            "sector": idx,
            "allFf": all_ff,
            "otaSeq": ota_seq,
            "otaState": state_name,
            "otaStateRaw": f"0x{ota_state:08x}",
            "crcOk": crc_ok,
            "restAllFf": rest_all_ff,
            "validBootRecord": sector_valid,
        }
        sectors.append(sec_info)

        if all_ff:
            continue
        if ota_seq == 0:
            # Blank/unused slot 0 marker (as observed in retained factory sector 1: seq=0, state=0xFFFFFFFF, crc=0xFFFFFFFF).
            if ota_state not in (OTA_IMG_UNDEFINED, OTA_IMG_VALID):
                reasons.append(f"otadata sector {idx} has ota_seq=0 with non-idle state {state_name}")
            if not rest_all_ff:
                reasons.append(f"otadata sector {idx} has unexpected trailing non-0xFF bytes")
            continue
        if not crc_ok or not rest_all_ff:
            reasons.append(f"otadata sector {idx} has invalid CRC/padding (seq=0x{ota_seq:x}, crc_ok={crc_ok})")
            continue
        if ota_state not in (OTA_IMG_UNDEFINED, OTA_IMG_VALID):
            reasons.append(f"otadata sector {idx} has unsettled/invalid state {state_name} (seq={ota_seq})")
            continue
        valid_boot_candidates.append(sec_info)

    if valid_boot_candidates:
        selected = max(valid_boot_candidates, key=lambda s: s["otaSeq"])
        seq = selected["otaSeq"]
        old_slot = (seq - 1) % old_app_count
        new_slot = (seq - 1) % new_app_count
        if old_slot != new_slot:
            reasons.append(
                f"otadata seq={seq} changes active slot modulo app_count: old_slot=ota_{old_slot} vs new_slot=ota_{new_slot}"
            )
    else:
        selected = None
        old_slot = 0
        new_slot = 0
        if any(not s["allFf"] and s["otaSeq"] != 0 for s in sectors):
            reasons.append("No valid otadata boot record found despite non-blank otadata sector")

    return {
        "ok": len(reasons) == 0,
        "reasons": reasons,
        "reference": "esp-idf v5.5.4 bootloader_utility.c#L354-L439",
        "selectedSector": selected["sector"] if selected else None,
        "selectedSeq": selected["otaSeq"] if selected else None,
        "oldAppSlot": f"ota_{old_slot}",
        "newAppSlot": f"ota_{new_slot}",
        "sectors": sectors,
    }


def parse_partition_csv(csv_text: str) -> list[PartitionEntry]:
    entries: list[PartitionEntry] = []
    for raw_line in csv_text.splitlines():
        line = raw_line.split("#", 1)[0].strip()
        if not line:
            continue
        parts = [p.strip() for p in line.split(",")]
        if len(parts) < 5:
            raise ValueError(f"Malformed CSV partition row: {raw_line!r}")
        name = parts[0]
        type_s, sub_s, off_s, sz_s = parts[1], parts[2], parts[3], parts[4]
        flags_s = parts[5] if len(parts) > 5 and parts[5] else "0"
        if type_s not in TYPE_FROM_NAME:
            raise ValueError(f"Unsupported partition type {type_s!r}")
        ptype = TYPE_FROM_NAME[type_s]
        if sub_s in SUBTYPE_FROM_NAME:
            subtype = SUBTYPE_FROM_NAME[sub_s]
        elif sub_s.startswith("0x"):
            subtype = int(sub_s, 16)
        else:
            raise ValueError(f"Unsupported partition subtype {sub_s!r}")
        entries.append(
            PartitionEntry(
                name=name,
                ptype=ptype,
                subtype=subtype,
                offset=int(off_s, 0),
                size=int(sz_s, 0),
                flags=int(flags_s, 0),
            )
        )
    return entries


def encode_partition_table(entries: list[PartitionEntry]) -> bytes:
    if len(entries) > 95:
        raise ValueError("Too many partition entries (>95)")
    buf = bytearray(b"\xff" * PT_SIZE)
    pos = 0
    raw_entries = bytearray()
    for ent in entries:
        align = APP_ALIGNMENT if ent.ptype == 0x00 else SECTOR_ALIGNMENT
        if ent.size == 0 or (ent.offset % align) != 0 or (ent.size % SECTOR_ALIGNMENT) != 0:
            raise ValueError(f"Unaligned or empty partition {ent.name}: off=0x{ent.offset:x} size=0x{ent.size:x}")
        name_b = ent.name.encode("ascii")[:16].ljust(16, b"\x00")
        rec = struct.pack("<HBBII16sI", PT_MAGIC, ent.ptype, ent.subtype, ent.offset, ent.size, name_b, ent.flags)
        buf[pos : pos + 32] = rec
        raw_entries.extend(rec)
        pos += 32

    md5_digest = hashlib.md5(raw_entries).digest()
    md5_rec = struct.pack("<H", MD5_MAGIC) + (b"\xff" * 14) + md5_digest
    buf[pos : pos + 32] = md5_rec
    return bytes(buf)


def parse_partition_table_binary(raw: bytes) -> tuple[list[PartitionEntry], bool]:
    if len(raw) != PT_SIZE:
        raise ValueError(f"Partition table must be {PT_SIZE} bytes, got {len(raw)}")
    entries: list[PartitionEntry] = []
    raw_entries = bytearray()
    md5_ok = False
    for off in range(0, 0xC00, 32):
        rec = raw[off : off + 32]
        magic = struct.unpack_from("<H", rec, 0)[0]
        if magic == 0xFFFF:
            if rec == b"\xff" * 32:
                break
            raise ValueError(f"Corrupt erased partition slot at +0x{off:x}")
        if magic == MD5_MAGIC:
            expected_md5 = rec[16:32]
            md5_ok = hashlib.md5(raw_entries).digest() == expected_md5
            if not md5_ok:
                raise ValueError("Partition table MD5 checksum mismatch")
            break
        if magic != PT_MAGIC:
            raise ValueError(f"Unexpected partition magic 0x{magic:04x} at +0x{off:x}")
        _, ptype, subtype, p_off, p_sz, name_b, flags = struct.unpack("<HBBII16sI", rec)
        name = name_b.split(b"\x00", 1)[0].decode("ascii", errors="strict")
        entries.append(PartitionEntry(name=name, ptype=ptype, subtype=subtype, offset=p_off, size=p_sz, flags=flags))
        raw_entries.extend(rec)
    return entries, md5_ok


def validate_migration_plan(
    flash_image: bytes,
    target_entries: list[PartitionEntry],
    *,
    expected_source_pt_sha256: str | None = INSTALLED_5ENTRY_TABLE_SHA256,
    expected_candidate_pt_sha256: str | None = EXPECTED_CANDIDATE_TABLE_SHA256,
) -> dict[str, Any]:
    reasons: list[str] = []
    if len(flash_image) != FLASH_16MB_BYTES:
        reasons.append(f"Flash capacity mismatch: got {len(flash_image)} B, expected {FLASH_16MB_BYTES} B (16 MiB)")
        return {"ok": False, "executionMode": "offline-dry-run-only", "livePreflightImplemented": False, "reasons": reasons}

    src_pt_bytes = flash_image[PT_OFFSET : PT_OFFSET + PT_SIZE]
    src_pt_sha = hashlib.sha256(src_pt_bytes).hexdigest()
    if expected_source_pt_sha256 and src_pt_sha != expected_source_pt_sha256:
        reasons.append(f"Source partition table SHA-256 mismatch: got {src_pt_sha}, expected {expected_source_pt_sha256}")

    try:
        src_entries, md5_ok = parse_partition_table_binary(src_pt_bytes)
        if not md5_ok:
            reasons.append("Source partition table lacks valid MD5 record")
    except ValueError as exc:
        reasons.append(f"Failed to parse source partition table: {exc}")
        return {"ok": False, "executionMode": "offline-dry-run-only", "livePreflightImplemented": False, "reasons": reasons}

    # Check non-overlapping ordered target entries within flash bounds.
    ordered = sorted(target_entries, key=lambda e: e.offset)
    for idx, ent in enumerate(ordered):
        align = APP_ALIGNMENT if ent.ptype == 0x00 else SECTOR_ALIGNMENT
        if ent.offset < 0x9000 or ent.end > len(flash_image):
            reasons.append(f"Partition {ent.name} out of flash bounds (0x{ent.offset:x}..0x{ent.end:x})")
        if (ent.offset % align) != 0 or (ent.size % SECTOR_ALIGNMENT) != 0 or ent.size == 0:
            reasons.append(f"Invalid alignment/size for {ent.name} (off=0x{ent.offset:x}, size=0x{ent.size:x})")
        if idx + 1 < len(ordered) and ent.end > ordered[idx + 1].offset:
            reasons.append(
                f"Partition overlap: {ent.name} ends at 0x{ent.end:x} > {ordered[idx + 1].name} at 0x{ordered[idx + 1].offset:x}"
            )

    # Every original partition must remain at identical type, subtype, offset, size, and flags.
    target_by_name = {e.name: e for e in target_entries}
    for old in src_entries:
        cur = target_by_name.get(old.name)
        if cur != old:
            reasons.append(f"Original partition {old.name} would be altered or dropped (old={old}, new={cur})")

    new_entries = [e for e in target_entries if e not in src_entries]
    for new_ent in new_entries:
        region = flash_image[new_ent.offset : new_ent.end]
        non_ff = len(region) - region.count(0xFF)
        if non_ff != 0:
            reasons.append(
                f"Destination {new_ent.name} (0x{new_ent.offset:x}..0x{new_ent.end:x}) is non-blank ({non_ff} non-0xFF bytes)"
            )

    cand_pt_bytes = encode_partition_table(target_entries)
    cand_pt_sha = hashlib.sha256(cand_pt_bytes).hexdigest()
    if expected_candidate_pt_sha256 and cand_pt_sha != expected_candidate_pt_sha256:
        reasons.append(
            f"Candidate partition table SHA-256 mismatch: got {cand_pt_sha}, expected {expected_candidate_pt_sha256}"
        )

    old_ota_apps = sum(1 for e in src_entries if e.ptype == 0x00 and 0x10 <= e.subtype < 0x20)
    new_ota_apps = sum(1 for e in target_entries if e.ptype == 0x00 and 0x10 <= e.subtype < 0x20)
    otadata_bytes = flash_image[OTADATA_OFFSET : OTADATA_OFFSET + OTADATA_SIZE]
    ota_preflight = inspect_otadata_preflight(otadata_bytes, old_app_count=max(old_ota_apps, 1), new_app_count=max(new_ota_apps, 1))
    if not ota_preflight["ok"]:
        reasons.extend(ota_preflight["reasons"])

    highest_end = max(e.end for e in target_entries)
    upper_non_ff = len(flash_image[highest_end:]) - flash_image[highest_end:].count(0xFF)

    return {
        "ok": len(reasons) == 0,
        "executionMode": "offline-dry-run-only",
        "livePreflightImplemented": False,
        "reasons": reasons,
        "sourceTableSha256": src_pt_sha,
        "candidateTableSha256": cand_pt_sha,
        "candidateTableBytes": cand_pt_bytes,
        "otadataPreflight": ota_preflight,
        "preservedEntries": [e.name for e in src_entries],
        "addedEntries": [e.name for e in new_entries],
        "writableRegions": [{"offset": f"0x{PT_OFFSET:x}", "size": PT_SIZE, "purpose": "partition-table"}],
        "upperPreservedBytesNonFf": upper_non_ff,
    }


def simulate_staged_migration(
    flash_image: bytes,
    target_entries: list[PartitionEntry],
    *,
    expected_source_pt_sha256: str | None = INSTALLED_5ENTRY_TABLE_SHA256,
    expected_candidate_pt_sha256: str | None = EXPECTED_CANDIDATE_TABLE_SHA256,
) -> dict[str, Any]:
    plan = validate_migration_plan(
        flash_image,
        target_entries,
        expected_source_pt_sha256=expected_source_pt_sha256,
        expected_candidate_pt_sha256=expected_candidate_pt_sha256,
    )
    if not plan["ok"]:
        return {
            "ok": False,
            "executionMode": "offline-dry-run-only",
            "livePreflightImplemented": False,
            "stage": "prewrite_gate",
            "reasons": plan["reasons"],
            "otadataPreflight": plan.get("otadataPreflight"),
        }

    orig_sha = hashlib.sha256(flash_image).hexdigest()
    staged_pt = bytes(flash_image[PT_OFFSET : PT_OFFSET + PT_SIZE])
    staged_otadata = bytes(flash_image[OTADATA_OFFSET : OTADATA_OFFSET + OTADATA_SIZE])

    migrated = bytearray(flash_image)
    cand_pt = plan["candidateTableBytes"]
    migrated[PT_OFFSET : PT_OFFSET + PT_SIZE] = cand_pt

    before_pt_ok = migrated[:PT_OFFSET] == flash_image[:PT_OFFSET]
    after_pt_ok = migrated[PT_OFFSET + PT_SIZE :] == flash_image[PT_OFFSET + PT_SIZE :]
    parsed_new, md5_ok = parse_partition_table_binary(bytes(migrated[PT_OFFSET : PT_OFFSET + PT_SIZE]))

    recovered = bytearray(migrated)
    recovered[PT_OFFSET : PT_OFFSET + PT_SIZE] = staged_pt
    recovered[OTADATA_OFFSET : OTADATA_OFFSET + OTADATA_SIZE] = staged_otadata
    rollback_sha = hashlib.sha256(recovered).hexdigest()

    ok = before_pt_ok and after_pt_ok and md5_ok and (parsed_new == target_entries) and (rollback_sha == orig_sha)
    return {
        "ok": ok,
        "executionMode": "offline-dry-run-only",
        "livePreflightImplemented": False,
        "stage": "simulated_complete",
        "originalImageSha256": orig_sha,
        "migratedImageSha256": hashlib.sha256(migrated).hexdigest(),
        "rollbackRestoredSha256": rollback_sha,
        "sourceTableSha256": plan["sourceTableSha256"],
        "candidateTableSha256": plan["candidateTableSha256"],
        "otadataPreflight": plan["otadataPreflight"],
        "beforePtPreserved": before_pt_ok,
        "afterPtPreserved": after_pt_ok,
        "upperNonFfPreserved": plan["upperPreservedBytesNonFf"],
        "parsedTargetNames": [e.name for e in parsed_new],
    }


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="cmd", required=True)

    p_gen = sub.add_parser("generate-table", help="Compile CSV partition table to 4096-byte ESP-IDF binary")
    p_gen.add_argument("--csv", type=Path, required=True)
    p_gen.add_argument("--out", type=Path, required=True)

    p_dry = sub.add_parser("dry-run-image", help="OFFLINE DRY-RUN ONLY: validate & simulate migration on a 16 MiB backup")
    p_dry.add_argument("--csv", type=Path, required=True)
    p_dry.add_argument("--image", type=Path, required=True)
    p_dry.add_argument("--source-pt-sha256", default=INSTALLED_5ENTRY_TABLE_SHA256)
    p_dry.add_argument("--candidate-pt-sha256", default=EXPECTED_CANDIDATE_TABLE_SHA256)

    args = parser.parse_args()
    entries = parse_partition_csv(args.csv.read_text(encoding="utf-8"))

    if args.cmd == "generate-table":
        table_bytes = encode_partition_table(entries)
        cand_sha = hashlib.sha256(table_bytes).hexdigest()
        if cand_sha != EXPECTED_CANDIDATE_TABLE_SHA256:
            raise SystemExit(
                f"Refusing non-canonical candidate table: got {cand_sha}, expected {EXPECTED_CANDIDATE_TABLE_SHA256}"
            )
        args.out.parent.mkdir(parents=True, exist_ok=True)
        args.out.write_bytes(table_bytes)
        print(
            json.dumps(
                {
                    "ok": True,
                    "executionMode": "offline-dry-run-only",
                    "livePreflightImplemented": False,
                    "out": str(args.out),
                    "byteLength": len(table_bytes),
                    "sha256": cand_sha,
                    "entries": [e.name for e in entries],
                },
                indent=2,
            )
        )
        return 0

    img = args.image.read_bytes()
    sim = simulate_staged_migration(
        img,
        entries,
        expected_source_pt_sha256=args.source_pt_sha256 or None,
        expected_candidate_pt_sha256=args.candidate_pt_sha256 or None,
    )
    print(json.dumps(sim, indent=2))
    return 0 if sim["ok"] else 2


if __name__ == "__main__":
    raise SystemExit(main())
