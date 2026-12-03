# Original Source Reference — OLED Dither Browser (V6 Dither Contact Sheet)

- **Title:** V6 Dither Contact Sheet / OLED Dither Browser
- **Author:** Yury Gitman (`gitmany@newschool.edu`, Parsons AMT)
- **Original URL:** https://b.parsons.edu/~gitmany/lab/dither-contact-v6/
- **Lab Index URL:** https://b.parsons.edu/~gitmany/lab/
- **Original Date Evidence:** Labeled February 2026 on public lab index (exact original day unknown; HTTP `Last-Modified` observed 2026-12-03: `2026-03-13T21:33:55Z`)
- **Retrieved UTC:** `2026-12-03T12:01:53.870285+00:00`
- **Preserved File:** [`index.html`](index.html) (`sha256: 1e784e051cbd844fbd18848cde05702201b870caeb4cae14afa7858988763635`)
- **Provenance Metadata:** [`provenance.json`](provenance.json)
- **License Notice:** No explicit license notice appears in the retrieved HTML. Original attribution is preserved here and on-device; this port is owner-directed OpenToy work. Do not invent an upstream MIT license for [`index.html`](index.html).
- **Assets:** Self-contained single HTML file with procedural effects only; no student images or external bitmap assets.

## Preserved Original Quirks

The C++ port (`v0.1.0`, `2026-12-03`) intentionally preserves the following behaviors from [`index.html`](index.html):

1. **Ordered Dither Endpoint (`orderedDither`):** Compares `(gray[i] / 255) > (v / mVal)`. Because of strict `>`, even pure white (`gray == 255`) evaluates `1 > 1` as `0` (black) at the maximum matrix cell (`v == mVal`), while `v == 0` with `gray == 0` evaluates `0 > 0` as `0`.
2. **Blue Noise 8x8 Matrix (`bluenoise8`):** Preserves the exact 8x8 matrix verbatim, including the duplicate value `4` at `(y=0, x=2)` and `(y=5, x=7)` (with `44` absent).
3. **Threshold & Error Diffusion Cutoffs:** `threshold`, `floyd`, and `atkinson` quantize with `>= 128`. `atkinson` diffuses `6/8` of the quantization error (`err / 8` to 6 neighbors).
4. **Effect Parameters & FPS:** Preserves all 8 effects (`ocean`, `plasma`, `noise`, `rain`, `stars`, `spiral`, `life`, `waveform`), their exact parameter names, min/max bounds, defaults, `fps`, and `randomizeEffect()` behavior (randomizes all params uniformly in `[min, max]`, calls `init()`, and starts playback if paused).
