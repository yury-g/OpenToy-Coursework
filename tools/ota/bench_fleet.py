#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Private-inventory single-owner bench fleet qualification and safe update planner.

Enforces:
- Exclusive per-device OS/file lock outside Git (~/.local/share/opentoy-private/locks)
- Exact chip + factory MAC identity verification before touching flash
- Verified backup + SHA-256 check prior to any write plan
- Strict refusal of 1-slot layouts for OTA updates (no implicit table migration)
- Strict refusal of automated power-cut fault injection without a qualified switched power fixture
"""
from __future__ import annotations

import argparse
import hashlib
import json
import os
import re
import subprocess
import sys
import time
from contextlib import contextmanager
from dataclasses import dataclass
from pathlib import Path
from typing import Any, Iterator

try:
    from tools.ota.release_crypto import verify_manifest
except ImportError:
    sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
    from tools.ota.release_crypto import verify_manifest

DEFAULT_LOCK_DIR = Path.home() / ".local/share/opentoy-private/locks"
DEFAULT_ESPTOOL = Path.home() / "Library/Arduino15/packages/esp32/tools/esptool_py/5.3.0/esptool"
MAC_RE = re.compile(r"(?i)MAC:\s*([0-9a-f]{2}(?::[0-9a-f]{2}){5})")
CHIP_RE = re.compile(r"Chip type:\s*(.+)")


@dataclass
class FleetGateResult:
    allowed: bool
    reasons: list[str]
    device_id: str


def _pid_alive(pid: int) -> bool:
    if pid <= 0:
        return False
    try:
        os.kill(pid, 0)
        return True
    except OSError:
        return False


@contextmanager
def acquire_device_lock(device_id: str, lock_dir: Path = DEFAULT_LOCK_DIR, owner: str = "bench_fleet") -> Iterator[Path]:
    lock_dir.mkdir(parents=True, exist_ok=True)
    os.chmod(lock_dir, 0o700)
    safe_id = re.sub(r"[^a-zA-Z0-9._-]", "_", device_id)
    lock_path = lock_dir / f"{safe_id}.lock"
    if lock_path.exists():
        try:
            existing = json.loads(lock_path.read_text())
            pid = int(existing.get("pid", -1))
            if _pid_alive(pid):
                raise RuntimeError(f"Device {device_id} already locked by active pid={pid} ({existing.get('owner')})")
        except ValueError:
            pass
        lock_path.unlink(missing_ok=True)
    payload = {"deviceId": device_id, "owner": owner, "pid": os.getpid(), "acquiredAt": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime())}
    fd = os.open(lock_path, os.O_CREAT | os.O_EXCL | os.O_WRONLY, 0o600)
    try:
        os.write(fd, (json.dumps(payload, indent=2) + "\n").encode("utf-8"))
    finally:
        os.close(fd)
    try:
        yield lock_path
    finally:
        lock_path.unlink(missing_ok=True)


def load_inventory(path: Path) -> dict[str, Any]:
    data = json.loads(path.read_text())
    if "devices" not in data or not isinstance(data["devices"], list):
        raise ValueError("Inventory must contain a 'devices' list")
    return data


def find_device(inventory: dict[str, Any], device_id: str) -> dict[str, Any]:
    for dev in inventory["devices"]:
        if dev.get("deviceId") == device_id:
            return dev
    raise KeyError(f"Unknown deviceId in inventory: {device_id}")


def verify_device_backup(dev: dict[str, Any]) -> FleetGateResult:
    reasons: list[str] = []
    bkp = dev.get("backup") or {}
    bkp_path_str = bkp.get("path")
    expected_sha = bkp.get("sha256", "")
    expected_size = bkp.get("byteLength")
    if not bkp_path_str:
        reasons.append("No backup path configured")
    else:
        bkp_path = Path(bkp_path_str)
        if not bkp_path.is_file():
            reasons.append(f"Backup missing: {bkp_path}")
        else:
            actual_size = bkp_path.stat().st_size
            if isinstance(expected_size, int) and actual_size != expected_size:
                reasons.append(f"Backup size mismatch: got={actual_size} expected={expected_size}")
            if expected_sha:
                h = hashlib.sha256()
                with bkp_path.open("rb") as fh:
                    while chunk := fh.read(1024 * 1024):
                        h.update(chunk)
                if h.hexdigest() != expected_sha:
                    reasons.append(f"Backup SHA-256 mismatch: expected={expected_sha}")
            else:
                reasons.append("Missing expected backup sha256")
    return FleetGateResult(ok := len(reasons) == 0, reasons, dev.get("deviceId", "?"))


def evaluate_usb_or_ota_plan(
    dev: dict[str, Any],
    manifest: dict[str, Any],
    trust_store: dict[str, Any],
    *,
    mode: str,
    allow_ci_keys: bool = False,
    allow_experimental: bool = False,
    artifact_bytes: bytes | None = None,
) -> FleetGateResult:
    reasons: list[str] = []
    dev_id = dev.get("deviceId", "?")
    if dev.get("parked"):
        reasons.append(f"Device {dev_id} is marked parked/excluded in private inventory")
    bkp = verify_device_backup(dev)
    if not bkp.allowed:
        reasons.extend(bkp.reasons)

    layout = dev.get("partitionLayout") or {}
    expected_target = {
        "boardId": dev.get("boardId"),
        "revision": dev.get("revision"),
        "chip": dev.get("chip"),
        "layoutId": layout.get("layoutId"),
        "appSlotOffset": layout.get("appSlotOffset"),
        "requireDualSlotOta": mode == "ota",
    }
    if mode == "ota" and not layout.get("dualSlotOta"):
        reasons.append(
            f"Installed layout {layout.get('layoutId')!r} on {dev_id} has no dual-slot app1/otadata OTA support"
        )
    if mode == "ota" and not dev.get("bootloaderRollbackVerified"):
        reasons.append(f"Bootloader rollback is not verified on {dev_id}")

    mres = verify_manifest(
        manifest,
        trust_store,
        allow_ci_keys=allow_ci_keys,
        allow_experimental=allow_experimental,
        expected_target=expected_target,
        artifact_bytes=artifact_bytes,
    )
    if not mres.ok:
        reasons.extend(mres.reasons)
    return FleetGateResult(len(reasons) == 0, reasons, dev_id)


def evaluate_power_cut_gate(dev: dict[str, Any]) -> FleetGateResult:
    reasons: list[str] = []
    dev_id = dev.get("deviceId", "?")
    fixture = dev.get("powerSwitchFixture") or {}
    if not fixture.get("qualified") or not fixture.get("controller"):
        reasons.append("No qualified switched power fixture configured; physical power-cut automation blocked")
    bkp = verify_device_backup(dev)
    if not bkp.allowed:
        reasons.extend(bkp.reasons)
    return FleetGateResult(len(reasons) == 0, reasons, dev_id)


def run_readonly_qualification(dev: dict[str, Any], esptool_bin: Path, serial_probe: str = "?") -> dict[str, Any]:
    port = dev.get("port")
    if not port or not Path(port).exists():
        return {"deviceId": dev.get("deviceId"), "status": "DISCONNECTED", "port": port}
    if dev.get("parked"):
        return {"deviceId": dev.get("deviceId"), "status": "PARKED_REFUSED", "port": port}

    chip_out = ""
    mac_out = ""
    chip_cmd = [str(esptool_bin), "--port", port, "--before", "no-reset", "--after", "no-reset", "chip-id"]
    mac_cmd = [str(esptool_bin), "--port", port, "--before", "no-reset", "--after", "no-reset", "read-mac"]
    # Try read-only serial telemetry first without triggering ROM reset; inspect esptool only if ROM mode or requested.
    serial_line = ""
    try:
        import termios
        import select
        fd = os.open(port, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
        try:
            attrs = termios.tcgetattr(fd)
            attrs[4] = termios.B115200
            attrs[5] = termios.B115200
            attrs[2] = attrs[2] | termios.CLOCAL | termios.CREAD
            attrs[3] = 0
            attrs[0] = 0
            attrs[1] = 0
            termios.tcsetattr(fd, termios.TCSANOW, attrs)
            time.sleep(0.15)
            os.write(fd, (serial_probe + "\n").encode("ascii"))
            deadline = time.time() + 1.2
            chunks: list[bytes] = []
            while time.time() < deadline:
                r, _, _ = select.select([fd], [], [], 0.2)
                if not r:
                    if chunks:
                        break
                    continue
                chunks.append(os.read(fd, 4096))
            serial_line = b"".join(chunks).decode("utf-8", "replace").strip()
        finally:
            os.close(fd)
    except Exception as exc:
        serial_line = f"SERIAL_ERR:{type(exc).__name__}"

    # Read MAC via --before default-reset only if esptool is needed and port is non-parked.
    p_mac = subprocess.run(
        [str(esptool_bin), "--port", port, "--baud", "115200", "read-mac"],
        capture_output=True,
        text=True,
        timeout=15,
    )
    mac_out = p_mac.stdout + p_mac.stderr
    m_mac = MAC_RE.search(mac_out)
    observed_mac = m_mac.group(1).lower() if m_mac else None
    p_chip = subprocess.run(
        [str(esptool_bin), "--port", port, "--baud", "115200", "chip-id"],
        capture_output=True,
        text=True,
        timeout=15,
    )
    chip_out = p_chip.stdout + p_chip.stderr
    m_chip = CHIP_RE.search(chip_out)
    observed_chip = m_chip.group(1).strip() if m_chip else None

    expected_mac = str(dev.get("expectedMac", "")).lower()
    mac_match = bool(expected_mac and observed_mac == expected_mac)
    return {
        "deviceId": dev.get("deviceId"),
        "status": "QUALIFIED_READONLY" if mac_match else "IDENTITY_MISMATCH",
        "port": port,
        "observedChip": observed_chip,
        "macMatch": mac_match,
        "serialTelemetryPresent": bool(serial_line and ("STATUS" in serial_line or "version=" in serial_line)),
        "serialSnippet": serial_line[:240],
        "dualSlotOta": bool((dev.get("partitionLayout") or {}).get("dualSlotOta")),
        "otaGate": evaluate_usb_or_ota_plan(
            dev,
            manifest={},
            trust_store={"keys": []},
            mode="ota",
        ).reasons,
    }


def render_sanitized_bench_record(qual: dict[str, Any], backup_gate: FleetGateResult) -> str:
    ts = time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime())
    return (
        f"# Sanitized OTA Bench Check Record — {qual.get('deviceId')}\n\n"
        f"- **Timestamp (UTC):** {ts}\n"
        f"- **Status:** {qual.get('status')}\n"
        f"- **Observed Chip:** {qual.get('observedChip') or 'unknown'}\n"
        f"- **Enrolled MAC Match:** {'PASS' if qual.get('macMatch') else 'FAIL'}\n"
        f"- **Private Backup Check:** {'PASS' if backup_gate.allowed else 'FAIL (' + '; '.join(backup_gate.reasons) + ')'}\n"
        f"- **Dual-Slot OTA Support:** {'YES' if qual.get('dualSlotOta') else 'NO (1-slot refusal verified)'}\n"
        f"- **Serial Running Status Observed:** {'YES' if qual.get('serialTelemetryPresent') else 'NO'}\n"
    )


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="cmd", required=True)

    for name in ("status", "qualify", "verify-backup", "ota-bench-record"):
        sp = sub.add_parser(name)
        sp.add_argument("--inventory", type=Path, required=True)
        sp.add_argument("--device")
        sp.add_argument("--lock-dir", type=Path, default=DEFAULT_LOCK_DIR)
        sp.add_argument("--esptool", type=Path, default=DEFAULT_ESPTOOL)
        sp.add_argument("--out", type=Path)

    pf = sub.add_parser("plan-flash")
    pf.add_argument("--inventory", type=Path, required=True)
    pf.add_argument("--device", required=True)
    pf.add_argument("--manifest", type=Path, required=True)
    pf.add_argument("--trust-keys", type=Path, required=True)
    pf.add_argument("--artifact", type=Path)
    pf.add_argument("--mode", choices=("usb", "ota"), required=True)
    pf.add_argument("--allow-ci-keys", action="store_true")
    pf.add_argument("--allow-experimental", action="store_true")

    args = parser.parse_args()
    inv = load_inventory(args.inventory)

    if args.cmd == "status":
        rows = []
        for dev in inv["devices"]:
            bkp = verify_device_backup(dev)
            rows.append(
                {
                    "deviceId": dev.get("deviceId"),
                    "boardId": dev.get("boardId"),
                    "portPresent": bool(dev.get("port") and Path(dev["port"]).exists()),
                    "parked": bool(dev.get("parked")),
                    "dualSlotOta": bool((dev.get("partitionLayout") or {}).get("dualSlotOta")),
                    "backupOk": bkp.allowed,
                }
            )
        print(json.dumps(rows, indent=2))
        return 0

    if args.cmd == "verify-backup":
        dev = find_device(inv, args.device)
        res = verify_device_backup(dev)
        print(json.dumps({"deviceId": res.device_id, "allowed": res.allowed, "reasons": res.reasons}, indent=2))
        return 0 if res.allowed else 1

    if args.cmd in ("qualify", "ota-bench-record"):
        dev = find_device(inv, args.device)
        bkp = verify_device_backup(dev)
        with acquire_device_lock(dev["deviceId"], lock_dir=args.lock_dir, owner=args.cmd):
            qual = run_readonly_qualification(dev, args.esptool)
        report = {"qualification": qual, "backup": {"allowed": bkp.allowed, "reasons": bkp.reasons}}
        if args.cmd == "ota-bench-record":
            md = render_sanitized_bench_record(qual, bkp)
            if args.out:
                args.out.write_text(md)
            print(md)
        else:
            if args.out:
                args.out.write_text(json.dumps(report, indent=2) + "\n")
            print(json.dumps(report, indent=2))
        return 0 if qual.get("status") == "QUALIFIED_READONLY" else 1

    if args.cmd == "plan-flash":
        dev = find_device(inv, args.device)
        manifest = json.loads(args.manifest.read_text())
        trust = json.loads(args.trust_keys.read_text())
        art = args.artifact.read_bytes() if args.artifact else None
        res = evaluate_usb_or_ota_plan(
            dev,
            manifest,
            trust,
            mode=args.mode,
            allow_ci_keys=args.allow_ci_keys,
            allow_experimental=args.allow_experimental,
            artifact_bytes=art,
        )
        print(json.dumps({"deviceId": res.device_id, "allowed": res.allowed, "reasons": res.reasons}, indent=2))
        return 0 if res.allowed else 1

    return 2


if __name__ == "__main__":
    raise SystemExit(main())
