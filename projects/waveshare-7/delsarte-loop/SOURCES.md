# Waveshare 7" Delsarte Giant Eye — Artwork & Source Attribution

All runtime artwork assets compiled into `ws7_delsarte_pack.h` are offline and derived directly from public-domain 19th-century source material:

- **Primary Plate (7-inch High-Detail Master):**
  - **Work:** Genevieve Stebbins, *Delsarte System of Dramatic Expression*, Part II, *Chart VIII: Attitudes of the Eyeball*, printed p. 142
  - **Publisher / Year:** New York: Edgar S. Werner, 1886 (illustrator undocumented / uncertain in the 1886 edition)
  - **Repository / Scan:** University of Toronto / Robarts Library copy via the Internet Archive ([`delsartesystemof00stebuoft`](https://archive.org/details/delsartesystemof00stebuoft), leaf 162, `2174 × 3158` JP2 source: [`delsartesystemof00stebuoft_0162.jp2`](https://archive.org/download/delsartesystemof00stebuoft/delsartesystemof00stebuoft_jp2.zip/delsartesystemof00stebuoft_jp2%2Fdelsartesystemof00stebuoft_0162.jp2))
  - **Mirrored Crop:** [`artwork/delsarte-1886-toronto-chart-viii-normo.png`](artwork/delsarte-1886-toronto-chart-viii-normo.png) (`383 × 189` px lossless grayscale crop from `(919, 1436, 1302, 1625)`, `32,140 B`, SHA-256 `35cde744b097352559c6b5dcbd440682256fc27927465d1148c1a4b09250ee92`)
  - **License:** Public Domain

- **Shared Nine-Gaze Registration Reference:**
  - `projects/reterminal-e1002/delsarte-loop/artwork/delsarte-1886-eyeball-plate.jpg` (`582 × 765`) via [`delsarte_giant_eye_master.py`](../../reterminal-e1002/delsarte-loop/tools/delsarte_giant_eye_master.py) defines the canonical nine gaze anchors (`NINE_GAZES`), clockwise transition sequence (`CLOCKWISE_TIMELINE_INDICES`), and registered sclera aperture polygon (`SCLERA_POLYGON_CROP`).
  - The Toronto `383 × 189` scan crop is registered onto that exact canonical coordinate frame (`NCC = 0.8506`) without altering E1002, Nesso N1, or Waveshare 1.85C artwork or generating synthetic engraving strokes.
