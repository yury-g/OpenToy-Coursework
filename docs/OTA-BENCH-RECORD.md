# OTA qualification record — copy before testing

Template created 2026-12-03. **All results start NOT RUN.** Procedure: [OTA readiness](OTA-READINESS.md).

Keep raw device identity, credentials, firmware backups and logs private. Publish only sanitized results and source/build references.

## Session

- Started/ended (ISO 8601 including timezone):
- Operator / exclusive device ownership confirmed:
- Board model and hardware revision:
- Private enrollment record reference (not the credential or raw device ID):
- Current app/version/source commit:
- Candidate app/version/source commit and image SHA256:
- Core/SDK/toolchain versions:
- Actual flash capacity and partition-table digest:
- Application slot offsets/capacities and candidate size:
- Installed bootloader digest and rollback configuration evidence:
- Transport/authentication/provisioning design revision:
- Private known-good backup and USB restoration evidence:
- Startup checks, timeout/watchdog and confirmation point:
- Persistent-data compatibility / rollback policy:

## Results

| Test | Result: NOT RUN / PASS / FAIL / BLOCKED / N/A with reason | Timestamp and evidence reference |
| --- | --- | --- |
| Exact target and USB recovery | NOT RUN | |
| Normal A → B → A | NOT RUN | |
| Wrong board / oversize / authentication rejection | NOT RUN | |
| Corrupt / truncated / malformed rejection | NOT RUN | |
| Network loss / sender crash / timeout and retry | NOT RUN | |
| Controlled transfer / activation power interruption | NOT RUN | |
| Startup failure and watchdog rollback | NOT RUN | |
| Good candidate confirmation and cold boot | NOT RUN | |
| Persistent data compatibility | NOT RUN | |
| Update-mode entry/exit/radio state | NOT RUN | |
| Ten-update sequence and final post-fault update | NOT RUN | |
| Display, controls and app regression | NOT RUN | |
| Optical and physical acceptance | NOT RUN | |

## Outcome

- Attempt count / failures / retries (include every attempt):
- Build, transfer, reboot and reconnect times (separate measurements):
- Final running app/version/hash and active slot:
- Recovery used and unresolved defects:
- Qualification scope (exact board/build/transport; no family-wide inference):
- Current device owner and whether serial/USB sessions are closed:
- Next action:
