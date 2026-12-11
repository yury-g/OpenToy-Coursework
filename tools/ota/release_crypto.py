#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Deterministic ECDSA P-256 release manifest signing and strict policy verification.

Signs canonical UTF-8 JSON (excluding 'signature') with OpenSSL ECDSA P-256 + SHA-256
and encodes the signature as raw 64-byte IEEE P1363 (r || s) Base64 so browsers
(SubtleCrypto ECDSA P-256), Python/OpenSSL, and ESP32 mbedTLS verify identical bytes.
"""
from __future__ import annotations

import argparse
import base64
import hashlib
import json
import os
import re
import subprocess
import tempfile
from dataclasses import dataclass, field
from pathlib import Path
from typing import Any
from urllib.parse import urlparse

SCHEMA_VERSION = "opentoy.release.v1"
ALGORITHM = "ecdsa-p256-sha256"
CHANNELS = {"classroom-pinned", "stable", "experimental"}
TRUST_TIERS = {"ci-test", "production"}
DEFAULT_ALLOWED_ORIGINS = {
    "https://yury-g.github.io/OpenToy-Coursework/installer/releases/",
    "https://yury-g.github.io/OpenToy-Coursework/releases/",
    "https://github.com/yury-g/OpenToy-Coursework/releases/",
}
REPO_URL = "https://github.com/yury-g/OpenToy-Coursework"
_BAD_PCT_RE = re.compile(r"%(?:2e|2f|5c|00)", re.IGNORECASE)


def is_url_in_allowlist(url: str, allowed_origins: set[str] | list[str] | tuple[str, ...] | None = None) -> bool:
    """Strictly validate canonical HTTPS release URL against host + path prefix rules."""
    if not isinstance(url, str) or not url.startswith("https://"):
        return False
    if any(ch.isspace() or ord(ch) < 0x20 or ord(ch) == 0x7F for ch in url):
        return False
    if "\\" in url or "?" in url or "#" in url or _BAD_PCT_RE.search(url):
        return False
    rest = url[len("https://") :]
    slash_idx = rest.find("/")
    if slash_idx <= 0:
        return False
    raw_authority = rest[:slash_idx]
    if "@" in raw_authority or ":" in raw_authority:
        return False
    try:
        parsed = urlparse(url)
    except Exception:
        return False
    if parsed.scheme.lower() != "https" or parsed.username or parsed.password or parsed.port is not None:
        return False
    if not parsed.hostname or parsed.query or parsed.fragment or parsed.params:
        return False
    host = parsed.hostname.lower()
    path = parsed.path or ""
    if not path.startswith("/") or "//" in path:
        return False
    segments = path.split("/")[1:]
    if not segments or segments[-1] == "" or any(seg in {"", ".", ".."} for seg in segments):
        return False

    rules = allowed_origins if allowed_origins is not None else DEFAULT_ALLOWED_ORIGINS
    for prefix in rules:
        if not isinstance(prefix, str) or not prefix.startswith("https://"):
            continue
        p = urlparse(prefix)
        if p.scheme.lower() != "https" or not p.hostname or p.port is not None or p.username or p.password:
            continue
        rule_path = p.path or "/"
        if not rule_path.endswith("/"):
            rule_path += "/"
        if host == p.hostname.lower() and path.startswith(rule_path) and len(path) > len(rule_path):
            return True
    return False


def canonicalize_manifest(manifest: dict[str, Any]) -> bytes:
    unsigned = {k: v for k, v in manifest.items() if k != "signature"}
    return json.dumps(unsigned, sort_keys=True, separators=(",", ":"), ensure_ascii=False).encode("utf-8")


def _b64u_encode(raw: bytes) -> str:
    return base64.urlsafe_b64encode(raw).rstrip(b"=").decode("ascii")


def _b64u_decode(text: str) -> bytes:
    pad = "=" * ((4 - (len(text) % 4)) % 4)
    return base64.urlsafe_b64decode(text + pad)


def der_to_p1363(der_sig: bytes) -> bytes:
    """Convert ASN.1 DER ECDSA signature (r, s) to fixed 64-byte IEEE P1363 r || s."""
    if len(der_sig) < 8 or der_sig[0] != 0x30:
        raise ValueError("Invalid DER ECDSA sequence")
    idx = 2 if der_sig[1] < 0x80 else 2 + (der_sig[1] & 0x7F)
    if idx >= len(der_sig) or der_sig[idx] != 0x02:
        raise ValueError("Missing DER integer for r")
    r_len = der_sig[idx + 1]
    r_bytes = der_sig[idx + 2 : idx + 2 + r_len]
    idx = idx + 2 + r_len
    if idx + 2 > len(der_sig) or der_sig[idx] != 0x02:
        raise ValueError("Missing DER integer for s")
    s_len = der_sig[idx + 1]
    s_bytes = der_sig[idx + 2 : idx + 2 + s_len]
    r_int = int.from_bytes(r_bytes, "big")
    s_int = int.from_bytes(s_bytes, "big")
    return r_int.to_bytes(32, "big") + s_int.to_bytes(32, "big")


def p1363_to_der(raw_sig: bytes) -> bytes:
    """Convert fixed 64-byte IEEE P1363 r || s to ASN.1 DER ECDSA signature."""
    if len(raw_sig) != 64:
        raise ValueError("Expected 64-byte P1363 ECDSA signature")

    def _enc_int(val_bytes: bytes) -> bytes:
        stripped = val_bytes.lstrip(b"\x00") or b"\x00"
        if stripped[0] & 0x80:
            stripped = b"\x00" + stripped
        return b"\x02" + bytes([len(stripped)]) + stripped

    seq = _enc_int(raw_sig[:32]) + _enc_int(raw_sig[32:])
    return b"\x30" + bytes([len(seq)]) + seq


def _spki_pem_to_jwk(pub_pem: str) -> dict[str, Any]:
    out = subprocess.check_output(
        ["openssl", "ec", "-pubin", "-outform", "DER"],
        input=pub_pem.encode("utf-8"),
        stderr=subprocess.DEVNULL,
    )
    # P-256 uncompressed point starts after SPKI header: last 65 bytes must be 0x04 || X(32) || Y(32).
    if len(out) < 65 or out[-65] != 0x04:
        raise ValueError("Unexpected EC public key DER encoding; expected uncompressed P-256 point")
    x = out[-64:-32]
    y = out[-32:]
    return {
        "kty": "EC",
        "crv": "P-256",
        "x": _b64u_encode(x),
        "y": _b64u_encode(y),
        "ext": True,
        "key_ops": ["verify"],
    }


def _jwk_to_uncompressed_bytes(jwk: dict[str, Any]) -> bytes:
    if jwk.get("kty") != "EC" or jwk.get("crv") != "P-256":
        raise ValueError("Only P-256 EC JWKs are supported")
    x = _b64u_decode(jwk["x"])
    y = _b64u_decode(jwk["y"])
    if len(x) != 32 or len(y) != 32:
        raise ValueError("Invalid P-256 JWK coordinate lengths")
    return b"\x04" + x + y


def _uncompressed_to_spki_pem(raw_point: bytes) -> str:
    # RFC 5480 P-256 SubjectPublicKeyInfo ASN.1 DER prefix (26 bytes) + BIT STRING payload (65 bytes)
    prefix = bytes.fromhex("3059301306072a8648ce3d020106082a8648ce3d030107034200")
    spki_der = prefix + raw_point
    b64 = base64.encodebytes(spki_der).decode("ascii")
    return f"-----BEGIN PUBLIC KEY-----\n{b64}-----END PUBLIC KEY-----\n"


def _is_inside_git_repo(path: Path) -> bool:
    cur = path.resolve()
    for parent in [cur, *cur.parents]:
        if (parent / ".git").exists():
            return True
    return False


def generate_keypair(priv_out: Path, pub_out: Path, key_id: str, trust_tier: str) -> dict[str, Any]:
    if trust_tier not in TRUST_TIERS:
        raise ValueError(f"Unsupported trust tier: {trust_tier}")
    if _is_inside_git_repo(priv_out):
        raise ValueError(f"Refusing to write private signing key inside a Git checkout: {priv_out}")
    priv_out.parent.mkdir(parents=True, exist_ok=True)
    pub_out.parent.mkdir(parents=True, exist_ok=True)
    priv_pem = subprocess.check_output(
        ["openssl", "ecparam", "-name", "prime256v1", "-genkey", "-noout"],
        text=True,
        stderr=subprocess.DEVNULL,
    )
    priv_out.write_text(priv_pem)
    os.chmod(priv_out, 0o600)
    pub_pem = subprocess.check_output(
        ["openssl", "ec", "-pubout"],
        input=priv_pem,
        text=True,
        stderr=subprocess.DEVNULL,
    )
    pub_jwk = _spki_pem_to_jwk(pub_pem)
    entry = {
        "keyId": key_id,
        "algorithm": ALGORITHM,
        "trustTier": trust_tier,
        "jwk": pub_jwk,
        "spkiPem": pub_pem.strip(),
    }
    pub_out.write_text(json.dumps(entry, indent=2) + "\n")
    return entry


def sign_manifest(manifest: dict[str, Any], priv_pem_path: Path) -> dict[str, Any]:
    canonical = canonicalize_manifest(manifest)
    with tempfile.NamedTemporaryFile("wb", delete=False) as tf:
        tf.write(canonical)
        tmp_msg = Path(tf.name)
    try:
        der_sig = subprocess.check_output(
            ["openssl", "dgst", "-sha256", "-sign", str(priv_pem_path), str(tmp_msg)],
            stderr=subprocess.DEVNULL,
        )
    finally:
        tmp_msg.unlink(missing_ok=True)
    p1363_sig = der_to_p1363(der_sig)
    signed = dict(manifest)
    signed["signature"] = base64.b64encode(p1363_sig).decode("ascii")
    return signed


def verify_ecdsa_p256_signature(canonical: bytes, signature_b64: str, key_entry: dict[str, Any]) -> bool:
    try:
        raw_sig = base64.b64decode(signature_b64, validate=True)
        der_sig = p1363_to_der(raw_sig)
        if "jwk" in key_entry:
            pub_pem = _uncompressed_to_spki_pem(_jwk_to_uncompressed_bytes(key_entry["jwk"]))
        elif "spkiPem" in key_entry:
            pub_pem = key_entry["spkiPem"] + "\n"
        else:
            return False
    except Exception:
        return False

    with tempfile.TemporaryDirectory(prefix="opentoy-verify-") as td:
        td_path = Path(td)
        pub_p = td_path / "pub.pem"
        sig_p = td_path / "sig.der"
        msg_p = td_path / "msg.json"
        pub_p.write_text(pub_pem)
        sig_p.write_bytes(der_sig)
        msg_p.write_bytes(canonical)
        proc = subprocess.run(
            ["openssl", "dgst", "-sha256", "-verify", str(pub_p), "-signature", str(sig_p), str(msg_p)],
            capture_output=True,
            text=True,
        )
        return proc.returncode == 0


@dataclass
class VerificationResult:
    ok: bool
    reasons: list[str] = field(default_factory=list)


def verify_manifest(
    manifest: dict[str, Any],
    trust_store: dict[str, Any],
    *,
    allow_ci_keys: bool = False,
    allow_experimental: bool = False,
    pinned_release_id: str | None = None,
    expected_target: dict[str, Any] | None = None,
    allowed_origins: set[str] | None = None,
    artifact_bytes: bytes | None = None,
) -> VerificationResult:
    reasons: list[str] = []
    if manifest.get("schemaVersion") != SCHEMA_VERSION:
        reasons.append(f"Unsupported schemaVersion: {manifest.get('schemaVersion')!r}")

    channel = manifest.get("channel")
    if channel not in CHANNELS:
        reasons.append(f"Unsupported channel: {channel!r}")
    elif channel == "experimental" and not allow_experimental:
        reasons.append("Experimental channel requires explicit user opt-in")

    if pinned_release_id and manifest.get("releaseId") != pinned_release_id:
        reasons.append(f"Release ID {manifest.get('releaseId')!r} does not match pinned {pinned_release_id!r}")

    target = manifest.get("target") or {}
    artifact = manifest.get("artifact") or {}
    prov = manifest.get("provenance") or {}
    sec = manifest.get("security") or {}

    if sec.get("algorithm") != ALGORITHM:
        reasons.append(f"Unsupported security algorithm: {sec.get('algorithm')!r}")

    key_id = sec.get("keyId")
    trusted_keys = {k["keyId"]: k for k in trust_store.get("keys", []) if "keyId" in k}
    key_entry = trusted_keys.get(key_id)
    if key_entry is None:
        reasons.append(f"Untrusted or unknown keyId: {key_id!r}")
    else:
        tier = key_entry.get("trustTier")
        if tier != sec.get("trustTier"):
            reasons.append("Manifest trustTier does not match trust store key tier")
        if tier == "ci-test" and not allow_ci_keys:
            reasons.append("CI test key rejected when allow_ci_keys is disabled")
        sig = manifest.get("signature", "")
        if not verify_ecdsa_p256_signature(canonicalize_manifest(manifest), sig, key_entry):
            reasons.append("ECDSA P-256 signature verification failed")

    # Release URL origin + constrained path allowlist check (HTTPS canonical URL only)
    url = str(artifact.get("url", ""))
    origins = allowed_origins if allowed_origins is not None else DEFAULT_ALLOWED_ORIGINS
    if not is_url_in_allowlist(url, origins):
        reasons.append(f"Artifact URL outside canonical HTTPS release allowlist: {url!r}")

    # Size & slot bounds check
    byte_len = artifact.get("byteLength")
    slot_size = target.get("appSlotSize")
    if not isinstance(byte_len, int) or byte_len < 256:
        reasons.append(f"Invalid artifact byteLength: {byte_len!r}")
    elif not isinstance(slot_size, int) or byte_len > slot_size:
        reasons.append(f"Oversize artifact ({byte_len} B) exceeds target appSlotSize ({slot_size} B)")

    if not re.fullmatch(r"[0-9a-f]{64}", str(artifact.get("sha256", ""))):
        reasons.append("Invalid artifact sha256 format")

    if prov.get("repository") != REPO_URL:
        reasons.append(f"Unexpected provenance repository: {prov.get('repository')!r}")

    # Expected hardware target check (requires explicit confirmed device identity)
    if expected_target is not None:
        if not expected_target.get("boardId") or not expected_target.get("revision") or not expected_target.get("layoutId"):
            reasons.append("Missing confirmed boardId/revision/layoutId in expected_target")
        else:
            for field_name in ("boardId", "revision", "chip", "layoutId", "appSlotOffset"):
                if target.get(field_name) != expected_target.get(field_name):
                    reasons.append(
                        f"Target mismatch on {field_name}: manifest={target.get(field_name)!r} vs device={expected_target.get(field_name)!r}"
                    )
            if expected_target.get("requireDualSlotOta") and not target.get("dualSlotOta"):
                reasons.append("Manifest target does not support dual-slot OTA")

    # Optional concrete artifact bytes verification
    if artifact_bytes is not None:
        if len(artifact_bytes) != byte_len:
            reasons.append(f"Truncated or mismatched binary length: got={len(artifact_bytes)} expected={byte_len}")
        actual_sha = hashlib.sha256(artifact_bytes).hexdigest()
        if actual_sha != artifact.get("sha256"):
            reasons.append(f"Artifact SHA-256 mismatch: got={actual_sha} expected={artifact.get('sha256')}")
        expected_magic = int(str(artifact.get("imageMagic", "0xe9")), 16)
        if len(artifact_bytes) < 1 or artifact_bytes[0] != expected_magic:
            reasons.append(f"Invalid ESP image magic byte: got=0x{artifact_bytes[0]:02x} expected=0x{expected_magic:02x}")

    return VerificationResult(ok=len(reasons) == 0, reasons=reasons)


def make_ci_fixture(out_dir: Path, key_id: str = "opentoy-ci-fixture-2026-12") -> None:
    """Create a deterministic dummy ESP-header binary, signed manifest, and public trust store.

    Temporary signing key stays strictly in tempfile and is deleted immediately after signing.
    """
    out_dir.mkdir(parents=True, exist_ok=True)
    bin_path = out_dir / "ci-fixture/opentoy-ci-fixture.bin"
    manifest_path = out_dir / "ci-fixture/manifest.json"
    trust_path = out_dir / "trust-keys.json"
    bin_path.parent.mkdir(parents=True, exist_ok=True)

    # 512-byte synthetic ESP32-C6 header-shaped payload (never bootable firmware)
    payload = bytearray(b"\xe9\x04\x02\x20" + b"OPENTOY-CI-FIXTURE-DO-NOT-FLASH-")
    payload.extend(b"\xa5" * (512 - len(payload)))
    bin_bytes = bytes(payload)
    bin_path.write_bytes(bin_bytes)
    sha = hashlib.sha256(bin_bytes).hexdigest()

    with tempfile.TemporaryDirectory(prefix="opentoy-ci-key-") as td:
        priv_p = Path(td) / "ci-priv.pem"
        pub_tmp = Path(td) / "ci-pub.json"
        pub_entry = generate_keypair(priv_p, pub_tmp, key_id=key_id, trust_tier="ci-test")

        trust_store = {
            "schemaVersion": "opentoy.trust-keys.v1",
            "note": "Public verifying keys only. Private signing keys never enter Git.",
            "keys": [pub_entry],
        }
        trust_path.write_text(json.dumps(trust_store, indent=2) + "\n")

        manifest = {
            "schemaVersion": SCHEMA_VERSION,
            "releaseId": "ci-fixture-nesso-0.0.1-test",
            "channel": "classroom-pinned",
            "version": "0.0.1-cifixture",
            "publishedAt": "2026-12-11T00:00:00Z",
            "target": {
                "boardId": "arduino-nesso-n1",
                "revision": "TPX00227-rev1",
                "chip": "esp32c6",
                "usbRoute": "usb-serial-jtag",
                "layoutId": "app3M_fat9M_16MB",
                "appSlotOffset": "0x10000",
                "appSlotSize": 3145728,
                "dualSlotOta": True,
                "requiresBootloaderRollback": True,
                "assetCompat": "ota-ci-fixture-v1",
            },
            "artifact": {
                "url": "https://yury-g.github.io/OpenToy-Coursework/installer/releases/ci-fixture/opentoy-ci-fixture.bin",
                "byteLength": len(bin_bytes),
                "sha256": sha,
                "imageMagic": "0xe9",
                "flashMode": "dio",
            },
            "provenance": {
                "repository": REPO_URL,
                "commit": "aa2256eb3c2ff529ea01def3b8a9bd4d430f43ee",
                "fqbn": "esp32:esp32:arduino_nesso_n1:PartitionScheme=app3M_fat9M_16MB",
                "sdkVersion": "arduino-esp32-3.3.10",
                "sourcePaths": ["shared/opentoy_ota/examples/OpenToyOtaAgent/OpenToyOtaAgent.ino"],
                "verificationStage": "ci-fixture",
            },
            "security": {
                "algorithm": ALGORITHM,
                "keyId": key_id,
                "trustTier": "ci-test",
            },
        }
        signed = sign_manifest(manifest, priv_p)
        manifest_path.write_text(json.dumps(signed, indent=2) + "\n")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="cmd", required=True)

    kg = sub.add_parser("keygen")
    kg.add_argument("--priv-out", type=Path, required=True)
    kg.add_argument("--pub-out", type=Path, required=True)
    kg.add_argument("--key-id", required=True)
    kg.add_argument("--trust-tier", choices=sorted(TRUST_TIERS), default="production")

    sg = sub.add_parser("sign")
    sg.add_argument("--manifest", type=Path, required=True)
    sg.add_argument("--priv-key", type=Path, required=True)
    sg.add_argument("--out", type=Path, required=True)

    vf = sub.add_parser("verify")
    vf.add_argument("--manifest", type=Path, required=True)
    vf.add_argument("--trust-keys", type=Path, required=True)
    vf.add_argument("--artifact", type=Path)
    vf.add_argument("--allow-ci-keys", action="store_true")
    vf.add_argument("--allow-experimental", action="store_true")

    fx = sub.add_parser("make-ci-fixture")
    fx.add_argument("--out-dir", type=Path, required=True)

    args = parser.parse_args()
    if args.cmd == "keygen":
        generate_keypair(args.priv_out, args.pub_out, args.key_id, args.trust_tier)
        print(f"Generated ECDSA P-256 keypair {args.key_id} ({args.trust_tier})")
        return 0
    if args.cmd == "sign":
        manifest = json.loads(args.manifest.read_text())
        signed = sign_manifest(manifest, args.priv_key)
        args.out.write_text(json.dumps(signed, indent=2) + "\n")
        print(f"Signed {args.out}")
        return 0
    if args.cmd == "verify":
        manifest = json.loads(args.manifest.read_text())
        trust = json.loads(args.trust_keys.read_text())
        art = args.artifact.read_bytes() if args.artifact else None
        res = verify_manifest(
            manifest,
            trust,
            allow_ci_keys=args.allow_ci_keys,
            allow_experimental=args.allow_experimental,
            artifact_bytes=art,
        )
        if res.ok:
            print("VERIFY_OK")
            return 0
        for r in res.reasons:
            print(f"REJECT: {r}")
        return 1
    if args.cmd == "make-ci-fixture":
        make_ci_fixture(args.out_dir)
        print(f"Created CI fixture under {args.out_dir}")
        return 0
    return 2


if __name__ == "__main__":
    raise SystemExit(main())
