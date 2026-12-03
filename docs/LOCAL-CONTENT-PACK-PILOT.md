# Local content-pack browser pilot

December 3, 2026 — **proposed; no loader implemented or SD hardware qualified.** This is the bounded browser precursor to [optional local storage](LOCAL-STORAGE.md), not a firmware updater. Implementation waits for the active performance source freeze, independent browser/core acceptance and explicit native-worker release. Performance review takes precedence.

## Existing source and delivery

Audited public main `e91c7a7`:

- [`projects/vibes/viewer/app.js`](../projects/vibes/viewer/app.js) creates the WASM engine, renders native 400×300 frames and owns animation/presentation accounting. Catalog/provenance arrives through the bridge. There is no local-file loader, upload path or service worker in this viewer.
- [`projects/vibes/wasm/vibes_sim.cpp`](../projects/vibes/wasm/vibes_sim.cpp) exposes procedural scene controls and RGBA output, not arbitrary image input. Adding assets directly would expand the renderer contract and overlap active performance work.
- [`tools/build_interactive_viewers.py`](../tools/build_interactive_viewers.py) exports self-contained viewers, verifies WASM provenance and local links; the Pages root redirects to the repository README. [`tests/vibes_viewer_test.py`](../tests/vibes_viewer_test.py) covers metadata/source hashes and export paths. There are currently 15 viewer pages.
- [`MAINTAINER.md`](../library/visual-techniques/MAINTAINER.md) separates implementation capability from deployment evidence. A browser pack must not promote any SD/device status or imply permission to redistribute reference artwork.

## Chosen small boundary

Use a linked **Local pack preview** utility at `/content-packs/`, sourced under `projects/content-pack-preview/`, through the same Pages pipeline. Its README is the guide; it is not another homepage. Link from the Vibes README and the storage guide initially, leaving Vibes runtime files unchanged. Built-in generated ramp/checker stills remain available in the utility; a separate link opens the procedural Vibes app.

Alternatives considered: integrating a new Vibes image scene would touch the frozen renderer and timing loop; archives or image-decoder libraries add decompression/format complexity. Defer both. The pilot uses raw grayscale stills with exact byte counts and no compression. It previews content, not hardware motion, dithering, SD performance or electronics.

Flow: built-in examples → **Choose pack files** → validate → browse stills and plain-text credits → **Return to built-in examples**. Select `opentoy-pack.json` and its named image files together with an ordinary multiple-file picker. No directory traversal, directory permission, account, upload, automatic source-link fetching or saved file handles. Cancel keeps the current view; failed validation presents actionable errors and leaves the prior valid/built-in view usable. A valid replacement becomes active atomically. Returning to built-ins clears retained pack buffers and selection state.

## Proposed v1 manifest and compatibility

The root object has exactly `schema`, `compatibility`, `id`, `title`, `assets`. `schema` is `opentoy.content-pack/v1`; compatibility is exactly `{ "consumer": "opentoy-pack-preview", "version": 1 }`. This qualifies only the browser consumer, never an RLCD firmware version or filesystem. Future hardware consumers need separately versioned parsers and measured limits.

Each asset has exactly `id`, `file`, `format`, `width`, `height`, `bytes`, `sha256`, `title`, `author`, `license`, `source`. All are required. `format` is `gray8`: one unsigned byte per pixel, row-major from top left, 0 black and 255 white. `bytes` equals width × height and actual file size. `sha256` is 64 lowercase hex digits over the exact payload bytes. Hashes detect inconsistency; an editable manifest is not an authenticity signature or license verification.

| Boundary | Pilot rule |
|---|---|
| Selection | 2–9 files; one exact `opentoy-pack.json` plus 1–8 assets; reject duplicates, extra/unlisted files and missing files |
| Total selected bytes | At most 1,048,576, checked from File sizes before reading any payload |
| Manifest | At most 32,768 bytes; strict UTF-8, valid JSON, required fields/types, no extra fields; errors stop activation |
| IDs | 1–48 lowercase ASCII letters/digits/underscore/hyphen, beginning with a letter/digit; asset IDs unique |
| Filenames | Asset ID-style basename plus `.gray8`; at most 54 ASCII characters; case-sensitive exact match; no slash, backslash, dot segments, percent encoding, URL schemes, query, NUL or absolute paths |
| Dimensions | Integer width 1–400, height 1–300; at most 120,000 pixels/bytes per asset; exact length required |
| Text | Title ≤80, author ≤120, license ≤80, source ≤512 Unicode code points; nonempty, no control characters; display via `textContent`, never HTML |
| Unsupported | Any other schema/consumer/version/format, including firmware, scripts, SVG, PNG/JPEG, audio/video, archives and remote asset URLs |

Validate file count/sizes/names, parse the bounded manifest, validate types/compatibility/paths/dimensions, then sequentially read and hash payloads. Render only after every file passes. Track load generations so an older async result cannot overwrite a newer selection or resurrect a pack after Return. Retain at most one active validated pack and one bounded replacement under validation; release obsolete references. Run at most one validation/read/hash task at a time; newer selections replace a single pending selection rather than launching parallel reads. Check cancellation between awaits, and discard completed stale work. No Blob image URLs or browser image decoders are needed: expand gray bytes directly into a bounded canvas ImageData.

Use `File`/`Blob` access from the [W3C File API](https://www.w3.org/TR/FileAPI/) and SHA-256 through [`SubtleCrypto.digest`](https://www.w3.org/TR/webcrypto/#SubtleCrypto-method-digest). Serve over the existing HTTPS Pages site or localhost; report unavailable file/hash APIs explicitly. No dependency installation is required. These upstream specifications describe mechanisms; supported browser behavior still needs actual tests.

## Fixtures and acceptance

Generate two original 400×300 fixtures deterministically: a horizontal grayscale ramp and an 8-pixel checker. A small Python generator writes raw bytes, real hashes and provenance (`OpenToy generated fixture`, MIT); source and generated pack are public. No photos, portraits, clips, third-party artwork, personal files or hidden metadata. Built-in stills must match the same formulas. Invalid cases are bounded test mutations rather than a large checked-in corpus.

Required cases: valid/ reordered file selection; absent manifest/payload; duplicate file/ID, extra file, traversal/absolute/encoded paths; wrong schema/consumer/version/format; malformed UTF-8/JSON or types; zero/negative/noninteger/oversized dimensions; length/hash mismatch; limits at and just above count/manifest/total/pixel bounds; untrusted text displayed literally; read failure; canceled/replaced selection; Return during pending validation; repeated loading without retained stale pack state.

Browser acceptance must choose files through the real input, browse both assets/credits, fail a malformed pack without losing fallback, Return, use keyboard/pointer and a 390-pixel viewport. After utility initialization, block all network access, load a user-selected fixture, browse and return to built-ins, then load another fixture. Assert no requests arise from selection, asset display or provenance. Also demonstrate continued use when networking is disabled after a successful load. No service worker, IndexedDB or offline-reload claim in this pilot; page reload clears the selected pack.

Status/evidence stages: draft format → host validator/fixtures tested → browser tested → published preview. **SD driver/card/filesystem/firmware install and physical acceptance stay untested.** The finite implementation returns exact changed paths, source commit, fixture hashes, test commands, browser evidence and unresolved limits. See the [implementation handoff](superpowers/plans/2026-12-03-local-content-pack.md).
