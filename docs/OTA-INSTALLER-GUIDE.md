# OpenToy Student Browser USB Installer & Signed Device-Pull OTA Guide

**Public Student URL:** https://yury-g.github.io/OpenToy-Coursework/installer/  
**Related Guides:** [Interactive Viewers](INTERACTIVE-VIEWERS.md) · [OTA Readiness](OTA-READINESS.md) · [OTA Bench Record](OTA-BENCH-RECORD.md) · [Command Deck Readiness](COMMAND-DECK-READINESS.md) · [Recovery](RECOVERY.md)

---

## 1. Security & Separation of Operations

1. **USB Identification & Bounded App-Slot Transport (`esptool-js@0.7.1`, Production Writes Disabled):**
   - Top-level HTTPS Web Serial connects over USB, queries fresh running firmware identity (`?`), and checks explicitly observed `boardId`, `revision`, `chip`, `layoutId`, and `appSlotOffset` (never synthesized from board names or USB VID/PID).
   - Behind the fail-closed release gate, [esptool_adapter.js](../installer/lib/esptool_adapter.js) integrates pinned same-origin `esptool-js@0.7.1` ([Apache-2.0](../installer/vendor/esptool-js/LICENSE.txt), [provenance](../installer/vendor/esptool-js/PROVENANCE.json)) using `ESPLoader.writeFlash({ eraseAll: false, flashSize: 'keep' })` and `ESPLoader.readFlash(...)`.
   - Before any write byte, the adapter enforces: (a) reviewed private backup/recovery confirmation, (b) fresh firmware identity, (c) production-tier ECDSA P-256 signature & SHA-256 (rejecting CI fixtures on hardware), (d) USB VID/PID & MAC continuity into ROM stub, (e) ROM `getSecurityInfo()` check (`SECURE_BOOT_EN`, `SECURE_DOWNLOAD_ENABLE`, `DIS_USB`, flash encryption rejected), and (f) installed `0x8000` partition-table SHA-256 digest, app-partition type (`0x00`), label, offset (`>= 0x10000`), and capacity match. Full erase and non-app writes are impossible.
   - After flashing, it verifies exact byte-for-byte & SHA-256 `readFlash` match, issues `hard_reset`, verifies fresh post-boot board+version, and marks any post-intent disconnect/mismatch as `failed_post_intent_unknown_recovery` (`recoveryRequired: true`, automatic write retry disabled).
   - **First Profile & Remaining Blockers:** `waveshare-1.85c-rev2` (`ESP32-S3`, `USB-Serial/JTAG` `303A:1001`, verified `0x8000` partition-table SHA-256 `290d1cd80e9e1e4f00f0f82f893f7ec675db596c03f2af0da0ac0e43cc796c63`, 1-slot `factory@0x10000`) is the first enrolled browser transport profile; macOS `hard_reset` port re-enumeration, installed v1.0.0 serial identity tokens, and publishing a qualified production firmware release remain pending (public writes stay disabled). Signed CI fixtures, compile-only builds, simulations, and prior CLI installs do not count as browser flash or end-to-end OTA.
2. **Pending Transient Local Wi-Fi Setup:** Wi-Fi provisioning (`OT_WIFI_OPEN` → Base64-framed `OT_WIFI_SET <reqId> <b64Ssid> <b64Pass>` → `OK OT_WIFI_PROVISIONED req=<reqId>`) stays disabled unless the connected device explicitly confirms provisioning capability, clears secrets when unavailable or echoed, and never stores credentials in Web Storage or telemetry logs.
3. **Signed Device-Pull OTA (`shared/opentoy_ota`):** Qualified 2-slot boards pull signed manifests and firmware over HTTPS with pinned CA/trust bundle TLS (no `setInsecure()` or null bundle), redirects disabled, canonical parsed URL + path validation, bounded connect/read-idle/overall deadlines, internal `SignedManifestVerifier` verification (`mbedtls_pk_verify`) binding target/layout/artifact before writing to `esp_ota_get_next_update_partition`, retry from byte zero, and fail-closed `BoardHealthAdapter` checks before `esp_ota_mark_app_valid_cancel_rollback()`. `OpenToyOtaAgent.ino` is a compile-only reference agent until wired into a real board application.
4. **Trust Tier Separation:** Pre-production CI test keys (`trustTier: "ci-test"`) verify the same-origin WebCrypto pipeline in tests and second-computer checks, and are strictly **rejected** for production hardware flashing (`allowCiTestKeys: false`).

---

## 2. Exact Board Compatibility & Qualification Matrix

| Board & Revision | Browser USB Status | Device-Pull OTA Status | Prior CLI Baseline (Not Browser Flash) | Verified Partition Layout | Recovery & Notes |
| --- | --- | --- | --- | --- | --- |
| **Arduino Nesso N1** (`TPX00227-rev1`, `ESP32-C6`) | Read-only preflight only (write transport pending) | `OpenToyOtaAgent` compile-only (`app3M_fat9M_16MB`); live A→B→A pending reconnect | `NessoDelsarteLoop v2.3.0` | **`app3M_fat9M_16MB`** (verified 2-slot `app0`/`app1` 3 MiB each + `otadata`) | [Recovery](RECOVERY.md) / [Nesso Guide](../projects/nesso-n1/README.md) |
| **Waveshare `ESP32-S3-LCD-1.47B`** (`B-variant`) | Read-only preflight only | `OpenToyOtaAgent` compile-only; **blocked on 1-slot installed table** | `Waveshare147b v0.1.0` | Verified `original-full.bin` is **1-slot `huge_app`** (`spiffs` at `0x310000`, no `app1`) | [1.47B Result](../projects/waveshare-1.47b/RESULT.md) (USB table migration required for OTA) |
| **Waveshare `ESP32-S3-RLCD-4.2`** (`WROOM-1-N16R8`) | Read-only preflight only | Pending RLCD owner & live bootloader rollback audit | `RlcdSuite v0.2.9` | Documented **2-slot** (`app0=0x10000/0x330000`, `app1=0x340000/0x330000`) | [RLCD Verification](../projects/waveshare-rlcd-4.2/VERIFICATION.md) (preserve original 2-slot table) |
| **Waveshare `1.85C-BOX-EN` Rev 2** (`ESP32-S3`) | Read-only preflight only; read-only USB bench qualified | **Unsupported (1-slot `factory` layout)** — refused by gate | `WaveshareDelsarteLoop v1.0.0` | Verified **1-slot `factory`** (`0x10000/3 MiB`, no `otadata`/`app1`) | [1.85C Guide](../projects/waveshare-1.85c/README.md) |
| **Waveshare `Touch-LCD-1.69` `V2.1`** (`ESP32-S3`) | Read-only preflight only | **Unsupported** (dual slots & rollback unverified) | `Curious169 0.2.2-dev` (`2.0.17`) | `0x140000` app0 limit documented | [1.69 Guide](../projects/waveshare-1.69/README.md) |
| **Waveshare `Touch-LCD-7` `V1.2`** (SKU `27078`) | Read-only preflight only (write/OTA blocked) | `v1.1.0-ota-rc1` compile-only + offline `ws7_dual_ota_16mb` dry-run; **blocked on 1-slot table, `GPIO8/SDA=0`, & unresolved `H2`/cable** | `Waveshare7DelsarteLoop v1.0.1` | Read-only verified **1-slot `huge_app`** (`spiffs` at `0x310000`, blank `0x400000..0x700000`) | [7-inch Guide](../hardware/waveshare-7/README.md) · [Command Deck](COMMAND-DECK-READINESS.md) |

---

## 3. Second-Computer Smoke Checklist (No Workspace Required)

1. Open **https://yury-g.github.io/OpenToy-Coursework/installer/** directly in desktop Chrome or Edge (`1280×900` or mobile viewport).
2. Confirm top badges show **`Origin: HTTPS verified`** and **`Web Serial: available`**.
3. Click **Run Signed CI Fixture Self-Check** on Tab 1 and verify:
   - Fetches same-origin `releases/trust-keys.json`, `releases/ci-fixture/manifest.json`, and `releases/ci-fixture/opentoy-ci-fixture.bin`.
   - WebCrypto ECDSA P-256 signature + SHA-256 check passes with `allowCiTestKeys=true`.
   - Production gate strictly **rejects** the `ci-test` key (`production_mode_rejected_ci_key=true`), keeping **Browser Write Pending (Read-Only Preflight)** disabled for hardware.
4. Open **Developer Dashboard** → click **Load Simulated OTA Telemetry** → verify purple `SIMULATED · DEMO ONLY` badge & banner clearly separate synthetic telemetry from live serial feeds.
5. Open **Board Matrix & Recovery** → verify Browser USB (`readonly-preflight-only`), Device-Pull OTA (`compile-only` / `unsupported`), and Prior CLI Baseline columns remain cleanly separated.
6. Confirm zero browser DevTools console errors and verify `https://yury-g.github.io/OpenToy-Coursework/source.json` matches the latest `main` commit SHA.
