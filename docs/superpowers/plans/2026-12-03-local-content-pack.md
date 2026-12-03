# Local Content-Pack Preview Implementation Plan

> **For agentic workers:** Use the existing authorized native Google route for one finite implementation after explicit shared-worker release. No parallel implementation agents. Coordinator performs independent verification; if executing locally under an authorized fallback, use `superpowers:executing-plans` task by task.

**Goal:** Load and validate a small user-selected still-image pack locally in a browser, with usable built-in fallback and a demonstrated loaded-tab offline path.

**Architecture:** A standalone linked utility in the existing Pages export, separate from Vibes engines/WASM/runtime. A pure manifest/file validator produces bounded grayscale buffers; the UI consumes only fully validated packs and renders text as text.

**Tech stack:** ES modules, File/Blob, Web Crypto SHA-256, Canvas2D, Node built-in test runner, Python fixture generator, existing Chrome browser-test tooling; no new runtime dependencies.

**Spec:** [Local content-pack pilot](../../LOCAL-CONTENT-PACK-PILOT.md). Read it first; exact v1 fields, limits, privacy and offline semantics are normative for this pilot.

## Global constraints and start gate

- Draft only. No implementation or queued acquisition until the operator's frozen performance review passes and the shared worker is explicitly released. A free filesystem is not a worker release.
- Start execution in a new isolated branch/worktree from then-current public main. Preserve any incoming performance/WASM changes. Record the exact base and verify that publication helpers have not changed.
- No hardware/USB/serial, card formatting/filesystem/SD drivers, firmware, updater, recording, audio/video, browser-to-device interface or account/upload work.
- Do not edit Vibes/Gallery engines, bridge, generated metadata, WASM or animation loop. No copyrighted clips/assets. Use only the generated fixtures in the spec.
- Schema `opentoy.content-pack/v1`, consumer `opentoy-pack-preview` version1; 1–8 raw gray8 images, maximum400×300, manifest32,768 bytes, total selected1,048,576 bytes; exact field/path/hash rules from the spec.
- Work package contains only public source and this narrow brief, not chat history, private records, backups, identities or workspace context. Preserve the configured native execution preset. Return `RESULT.md` outside tracked source with evidence and limits.

## Review focus

1. Same-name files from different folders: reject ambiguity before any payload read (Task1).
2. Manifest text masquerading as HTML/URLs: literal text, no request or active markup (Tasks1/2).
3. Selection replaced/cleared while hashing: stale results cannot reactivate content (Task2).
4. Offline use mistaken for offline reload: test the initialized tab with blocked network; report reload limitation (Task3).
5. Aggregate memory growth after repeated selections: count/byte preflight and generation disposal, with bounded retained state (Tasks1/2).

## Task 1 — Format validator and owned fixtures

**Create:** `projects/content-pack-preview/{README.md,viewer/pack-format.mjs,tools/generate_fixtures.py,tests/pack-format.test.mjs,fixtures/generated/opentoy-pack.json,fixtures/generated/ramp.gray8,fixtures/generated/checker.gray8}`.

**Interfaces:** `validatePack(files, {digest, readBytes}) -> Promise<{manifest, assets}>`, where `files` is an array of File-like `{name,size}` records, `readBytes(file)` returns Uint8Array, and `digest(bytes)` returns lowercase SHA-256 hex. Assets include validated metadata and pixel bytes. Failures return/throw a structured `{code, file?, message}` validation error; programming errors must not masquerade as successful validation. The browser supplies File.arrayBuffer/Web Crypto adapters; tests supply deterministic adapters and read counters.

- [ ] Write failing Node tests pinning the spec's valid case, all size/path/type/schema/hash failures and pre-read count/total rejection. Assert zero payload reads for rejected preflight inputs. Test duplicate names independent of file order and rejection of unknown fields.
- [ ] Run `node --test projects/content-pack-preview/tests/pack-format.test.mjs`; record expected initial failure.
- [ ] Implement minimal validator and deterministic generator. Ramp byte at (x,y) is floor(255*x/399); checker is255 when `(floor(x/8)+floor(y/8))%2==1`, otherwise0. Use real payload hashes, required credits and MIT attribution.
- [ ] Run generator twice into separate temporary directories and compare bytes/hashes; run validator tests. Confirm limit values at equality and one above. Commit only source/tests/owned fixtures after review.

## Task 2 — Local browser flow and export

**Create:** `projects/content-pack-preview/viewer/{index.html,app.mjs,styles.css}` and `projects/content-pack-preview/tests/browser.test.mjs`.
**Modify:** `tools/build_interactive_viewers.py`, `.github/workflows/publish-viewers.yml`, and add `tests/content_pack_viewer_test.py`. Link the utility from `projects/vibes/README.md` and `docs/LOCAL-STORAGE.md` only after it works.

**Interfaces:** UI passes the selected FileList to Task1's validator, using a monotonically increasing load generation. Return/new selection invalidates pending work. Permit one validation task in flight and one latest pending selection, preflighted before retention; replace pending requests rather than launching parallel reads. A successful current-generation result atomically replaces the active pack. Canvas reads validated gray8 bytes only; built-ins use the generator formulas. No renderer-core dependency or changes.

- [ ] Write failing browser cases for actual multiple-file selection, readable credits, cancel/read error, invalid replacement preserving prior view, new selection superseding a delayed hash, and Return during pending validation. Delay a read, submit many replacements and assert maximum concurrent validation/read tasks is1 and only the latest selection can activate. Test keyboard/pointer and narrow layout.
- [ ] Implement Choose files, status/errors, previous/next asset and Return to built-ins. Do not use `innerHTML` for pack text, fetch asset paths, store file handles or persist pack contents. Error messages describe missing/malformed files without exposing absolute paths.
- [ ] Export `/content-packs/` with only its self-contained runtime files and clearly licensed fixtures if downloadable; handle `.gray8` narrowly rather than broadening all export extensions. Add workflow path/test coverage and README source links. Pages root remains the GitHub redirect.
- [ ] Run Node tests, new export tests and `python3 -m unittest discover -s tests -p '*test.py'`; verify every previous viewer remains exported and all local links resolve. Commit the reviewed coherent browser slice.

## Task 3 — Offline/privacy gate and publication

**Modify:** new utility README/tests, pilot status only. No SD/device promotion.

- [ ] After app initialization, deny all network requests, select valid local files, browse metadata/assets, return to built-ins, and load again. Repeat after disabling networking only after successful loading. Assert no selection/content/credit-triggered requests; no persistent storage changes. Do not count initial page delivery as a content upload.
- [ ] Exercise a malicious-looking text fixture and all format-error classes; repeated pack loads must release obsolete buffers/state. Capture sanitized generated-fixture screenshots at native resolution and390px width. Report available browser/test versions and any untargeted browser limits.
- [ ] Independent coordinator reviews the diff, source privacy, all tests, offline behavior and browser visuals. Recheck existing Vibes WASM provenance; no artifact regeneration expected.
- [ ] Open a reviewed PR, wait for relevant CI, merge under existing publication authorization, verify Pages asset hashes and local selection on published utility. Mark only host/browser/published preview evidence. Keep SD/hardware and reload-offline untested. Link source, guide and live utility; report remaining device consumer/SD work.

## Bounded exit / ownership

If the performance source is not frozen/accepted or no explicit runner release exists, stop at this handoff and report that dependency. Do not queue a waiter that can seize the runner unexpectedly. After release, send one finite native request for Tasks1–2 and test preparation; coordinator owns Task3 acceptance/publication. A format/API blocker returns a concrete report instead of expanding into archives, image libraries or firmware. No need to ask the owner to operate routine browser tests.
