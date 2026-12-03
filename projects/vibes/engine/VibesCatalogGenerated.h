// SPDX-License-Identifier: MIT
// GENERATED FILE — DO NOT EDIT BY HAND.
// Source: library/visual-techniques/catalog.json
// Catalog SHA-256: 8f48a71f142ba5368ec527c0fe6170232ed1d07237726abb5abc2079c2a7032e
// Generator: library/visual-techniques/tools/generate_metadata.py
#pragma once

#include <cstddef>
#include <cstdint>

namespace vibes_app {
namespace catalog {

constexpr char kCatalogSchema[] = "opentoy.visual-techniques/v1";
constexpr char kCatalogVersion[] = "0.1.0";
constexpr char kCatalogUpdated[] = "2026-12-03";
constexpr char kCatalogSha256[] = "8f48a71f142ba5368ec527c0fe6170232ed1d07237726abb5abc2079c2a7032e";
constexpr size_t kSceneCount = 12;
constexpr size_t kKernelCount = 9;
constexpr size_t kTotalTechniqueCount = 21;
constexpr size_t kMaxParams = 3;
constexpr size_t kMaxSources = 4;

struct ParamMeta {
  const char* id;
  const char* label;
  int minVal;
  int maxVal;
  int defaultVal;
};

struct SourceMeta {
  const char* shortId;
  const char* title;
  const char* url;
  const char* role;
};

struct TechniqueMeta {
  const char* id;
  const char* name;
  const char* shortName;
  const char* family;
  const char* mechanism;
  const char* teachingNote;
  const char* vibesLink;
  const char* histCredit;
  const char* algoRef;
  const char* implLicense;
  const char* browserStatus;
  const char* rlcdStatus;
  const char* featherStatus;
  bool isGalleryScene;
  uint8_t galleryEffectIndex;
  uint8_t paramCount;
  ParamMeta params[kMaxParams];
  uint8_t sourceCount;
  SourceMeta sources[kMaxSources];
};

struct KernelMeta {
  const char* id;
  const char* name;
  const char* shortName;
  const char* mechanism;
  const char* teachingNote;
  const char* vibesLink;
  const char* histCredit;
  const char* algoRef;
  const char* implLicense;
  uint8_t sourceCount;
  SourceMeta sources[kMaxSources];
};

inline const TechniqueMeta* scenes() {
  static const TechniqueMeta kScenes[12] = {
      {
          "ocean",
          "Ocean Waves",
          "OCEAN",
          "Signal & interference",
          "Superimposes two traveling sine wave components over a vertical horizon threshold, then quantizes the signed height field with the active 1-px dither kernel.",
          "Two-component 1D sine heightfield mapped to grayscale slope rather than fluid shallow-water physics.",
          "https://thevibesarepeople.com/#recipe=Wave+interference",
          "Original scene credited to Yury Gitman, OLED Dither Browser (February 2026); no separate historical inventor attribution is established for this composition.",
          "Yury Gitman, OLED Dither Browser (Feb 2026), ocean scene.",
          "OpenToy DitherEngine (MIT port of owner HTML) reused directly in VibesEngine.",
          "wasm_exact_core",
          "target_built",
          "proposed",
          true,
          0,
          3,
          {
              {"speed", "SPEED", 1, 10, 3},
              {"freq", "FREQ", 1, 20, 5},
              {"amp", "AMP", 1, 32, 16},
          },
          1,
          {
              {"GITMAN-2026", "OLED Dither Browser", "https://b.parsons.edu/~gitmany/lab/dither-contact-v6/", "Original scene code"},
              {"", "", "", ""},
              {"", "", "", ""},
              {"", "", "", ""},
          },
      },
      {
          "plasma",
          "Plasma",
          "PLASMA",
          "Signal & interference",
          "Sums four periodic sine fields along X, Y, diagonal X+Y, and radial distance sqrt(X^2+Y^2), normalized to [0..255] before 1-bit dithering.",
          "Classic demoscene four-sine scalar interference field evaluated at native pixels with precomputed 1024-entry LUT.",
          "https://thevibesarepeople.com/#recipe=Wave+interference",
          "Four-component sine modulation in the 1990s demoscene plasma tradition (distinct from Thomas Young double-slit wave interference).",
          "Yury Gitman, OLED Dither Browser (Feb 2026), plasma scene.",
          "OpenToy DitherEngine (MIT port with guard-free sinLut_ optimization).",
          "wasm_exact_core",
          "target_built",
          "proposed",
          true,
          1,
          2,
          {
              {"speed", "SPEED", 1, 10, 5},
              {"scale", "SCALE", 1, 30, 10},
              {"", "", 0, 0, 0},
          },
          1,
          {
              {"GITMAN-2026", "OLED Dither Browser", "https://b.parsons.edu/~gitmany/lab/dither-contact-v6/", "Original scene code"},
              {"", "", "", ""},
              {"", "", "", ""},
              {"", "", "", ""},
          },
      },
      {
          "noise",
          "Noise Field",
          "NOISE",
          "Sampling, texture & tone",
          "Per-pixel random impulses seeded via deterministic xorshift32 relax exponentially toward a target luminance threshold.",
          "Temporal IIR decay over uncorrelated uniform per-pixel draws (white temporal grain, not gradient Perlin noise).",
          "https://thevibesarepeople.com/#recipe=Poisson-disk+%2F+blue+noise",
          "Original scene credited to Yury Gitman, OLED Dither Browser (February 2026). The port uses deterministic pseudorandom draws for this temporal noise study.",
          "Yury Gitman, OLED Dither Browser (Feb 2026), noise scene.",
          "OpenToy DitherEngine (MIT port using deterministic xorshift32).",
          "wasm_exact_core",
          "target_built",
          "proposed",
          true,
          2,
          2,
          {
              {"threshold", "THRESH", 0, 255, 128},
              {"flicker", "FLICKER", 1, 50, 10},
              {"", "", 0, 0, 0},
          },
          1,
          {
              {"GITMAN-2026", "OLED Dither Browser", "https://b.parsons.edu/~gitmany/lab/dither-contact-v6/", "Original scene code"},
              {"", "", "", ""},
              {"", "", "", ""},
              {"", "", "", ""},
          },
      },
      {
          "rain",
          "Digital Rain",
          "RAIN",
          "Pixels & shaders",
          "Spawns 1-px vertical streak emitters per column, advects luminance downward at integer step speed, and decays trails by 0.8x per step.",
          "Buffer-feedback column decay (not glyph rendering); illustrates feedback buffers and frame-rate-coupled persistence.",
          "https://thevibesarepeople.com/#recipe=Feedback+buffers",
          "Video/raster feedback buffer tradition in Vibes Pixels & shaders family.",
          "Yury Gitman, OLED Dither Browser (Feb 2026), rain scene.",
          "OpenToy DitherEngine (MIT port with proportional 400x300 vertical step).",
          "wasm_exact_core",
          "target_built",
          "proposed",
          true,
          3,
          2,
          {
              {"density", "DENSITY", 1, 20, 5},
              {"speed", "SPEED", 1, 5, 2},
              {"", "", 0, 0, 0},
          },
          2,
          {
              {"GITMAN-2026", "OLED Dither Browser", "https://b.parsons.edu/~gitmany/lab/dither-contact-v6/", "Original scene code"},
              {"VIBES-FEEDBACK", "Vibes Feedback buffers", "https://thevibesarepeople.com/#recipe=Feedback+buffers", "Reference family"},
              {"", "", "", ""},
              {"", "", "", ""},
          },
      },
      {
          "stars",
          "Starfield",
          "STARS",
          "Dynamics & attractors",
          "Advances 2.5D parallax particles horizontally by depth z, draws streak segments from previous to current X, and fades a trails buffer.",
          "Depth-layered horizontal parallax streaks rather than full 3D perspective projection.",
          "https://thevibesarepeople.com/#recipe=Feedback+buffers",
          "Early microcomputer parallax starfield and motion-streak feedback technique.",
          "Yury Gitman, OLED Dither Browser (Feb 2026), stars scene.",
          "OpenToy DitherEngine (MIT port with 400/128 velocity scaling).",
          "wasm_exact_core",
          "target_built",
          "proposed",
          true,
          4,
          3,
          {
              {"speed", "SPEED", 1, 10, 3},
              {"count", "COUNT", 10, 100, 50},
              {"blur", "BLUR", 0, 10, 3},
          },
          1,
          {
              {"GITMAN-2026", "OLED Dither Browser", "https://b.parsons.edu/~gitmany/lab/dither-contact-v6/", "Original scene code"},
              {"", "", "", ""},
              {"", "", "", ""},
              {"", "", "", ""},
          },
      },
      {
          "spiral",
          "Spiral",
          "SPIRAL",
          "Geometry operations",
          "Computes polar angle and isotropic radius around screen center, mapping sin(angle * turns + radius / width - phase) to grayscale.",
          "Continuous polar phase field cached in static stateBuf_ so per-frame updates only evaluate sin LUT.",
          "https://thevibesarepeople.com/#recipe=Superformula+%2F+supershapes",
          "Polar coordinate spiral geometry and radial-phase modulation.",
          "Yury Gitman, OLED Dither Browser (Feb 2026), spiral scene.",
          "OpenToy DitherEngine (MIT port with octant atan2 and cached polar base).",
          "wasm_exact_core",
          "target_built",
          "proposed",
          true,
          5,
          3,
          {
              {"speed", "SPEED", -10, 10, 2},
              {"turns", "TURNS", 1, 10, 3},
              {"width", "WIDTH", 1, 20, 5},
          },
          1,
          {
              {"GITMAN-2026", "OLED Dither Browser", "https://b.parsons.edu/~gitmany/lab/dither-contact-v6/", "Original scene code"},
              {"", "", "", ""},
              {"", "", "", ""},
              {"", "", "", ""},
          },
      },
      {
          "life",
          "Game of Life",
          "LIFE",
          "Growth & simulation",
          "Runs Conway B3/S23 rules on a toroidal 100x75 cell grid (4x4 pixels/cell on 400x300) with probabilistic regeneration and native 1-px phosphor decay.",
          "Toroidal B3/S23 automaton with stochastic spontaneous reseeding (REGEN) and continuous-tone trail buffer.",
          "https://thevibesarepeople.com/#recipe=Cellular+automata+beyond+Life",
          "John Horton Conway designed Game of Life; Martin Gardner published its rules in Scientific American in October 1970. Stephen Wolfram (1983) is related later cellular-automaton research.",
          "Yury Gitman, OLED Dither Browser (Feb 2026), life scene.",
          "OpenToy DitherEngine (MIT port with 100x75 native scaling and 1-px glow dither).",
          "wasm_exact_core",
          "target_built",
          "proposed",
          true,
          6,
          3,
          {
              {"speed", "SPEED", 1, 20, 10},
              {"regen", "REGEN", 0, 50, 5},
              {"glow", "GLOW", 0, 9, 4},
          },
          3,
          {
              {"GITMAN-2026", "OLED Dither Browser", "https://b.parsons.edu/~gitmany/lab/dither-contact-v6/", "Original scene code"},
              {"GARDNER-1970", "Gardner (Oct 1970) Conway Life", "https://www.jstor.org/stable/24927642", "1970 primary SciAm record"},
              {"WOLFRAM-1983", "Wolfram RevModPhys 1983", "https://journals.aps.org/rmp/abstract/10.1103/RevModPhys.55.601", "Related later 1D CA study"},
              {"", "", "", ""},
          },
      },
      {
          "waveform",
          "Waveform",
          "WAVE",
          "Signal & interference",
          "Draws a multi-harmonic oscillating trace into an exponentially decaying persistence buffer with 1-px shoulder anti-aliasing.",
          "Synthetic harmonic sum (two sine waves) with phosphor decay buffer, not real audio ADC input.",
          "https://thevibesarepeople.com/#recipe=Harmonographs+%2F+Lissajous",
          "Cathode-ray oscilloscope persistence and harmonic trace traditions.",
          "Yury Gitman, OLED Dither Browser (Feb 2026), waveform scene.",
          "OpenToy DitherEngine (MIT port with 1-px shoulder brightness).",
          "wasm_exact_core",
          "target_built",
          "proposed",
          true,
          7,
          3,
          {
              {"speed", "SPEED", 1, 20, 5},
              {"amp", "AMP", 10, 100, 50},
              {"decay", "DECAY", 5, 50, 20},
          },
          1,
          {
              {"GITMAN-2026", "OLED Dither Browser", "https://b.parsons.edu/~gitmany/lab/dither-contact-v6/", "Original scene code"},
              {"", "", "", ""},
              {"", "", "", ""},
              {"", "", "", ""},
          },
      },
      {
          "moire",
          "Moiré",
          "MOIRE",
          "Signal & interference",
          "Multiplies or overlays two periodic line/grating fields at slightly differing spacing and relative angle, producing large low-frequency interference bands.",
          "Analytic continuous dual-grating intensity product evaluated at native 400x300 pixels; illustrates geometric beating plus display-grid sampling.",
          "https://thevibesarepeople.com/#recipe=Moir%C3%A9",
          "Carlos Cruz-Diez (1964 Chromointerference); Golan Levin & Tega Brain (Code as Creative Medium exercise); Gene Kogan (2012 Interference, artistic reference only — code lost).",
          "The Vibes Are People dist/notes/techniques/techniques.js (sketch 34) + two-grating geometric superposition.",
          "OpenToy VibesEngine (MIT original implementation grounded in Vibes provenance).",
          "wasm_exact_core",
          "target_built",
          "proposed",
          false,
          255,
          3,
          {
              {"pitch", "PITCH", 4, 24, 9},
              {"angle", "ANGLE", 0, 45, 8},
              {"speed", "SPEED", 0, 10, 2},
          },
          3,
          {
              {"CRUZ-DIEZ-1964", "Chromointerference (1964)", "https://cruz-diez.com/works/chromointerference/", "Official Chromointerference 1964 record"},
              {"LEVIN-BRAIN", "Code as Creative Medium Moire", "https://github.com/golanlevin/exercises/tree/main/02_iteration/14_moire_patterns", "Teaching exercise"},
              {"KOGAN-2012", "Interference (2012, code lost)", "https://genekogan.com/works/interference/", "Artistic reference only"},
              {"", "", "", ""},
          },
      },
      {
          "wave-interference",
          "Wave Interference",
          "INTERF",
          "Signal & interference",
          "Computes constructive and destructive superposition of two coherent circular wave emitters separated horizontally across the canvas.",
          "Two-point monochromatic sinusoidal sum without 1/sqrt(r) attenuation, diffraction boundaries, or physical wave-equation PDE.",
          "https://thevibesarepeople.com/#recipe=Wave+interference",
          "Thomas Young (early 19th-century light interference by wave superposition).",
          "The Vibes Are People dist/notes/techniques/techniques.js (sketch 35) two-source distance superposition.",
          "OpenToy VibesEngine (MIT native 400x300 implementation).",
          "wasm_exact_core",
          "target_built",
          "proposed",
          false,
          255,
          3,
          {
              {"freq", "FREQ", 4, 30, 14},
              {"sep", "SEP", 10, 160, 90},
              {"speed", "SPEED", 0, 10, 3},
          },
          2,
          {
              {"YOUNG-IOP", "IOP Superposition", "https://spark.iop.org/collections/superposition", "Foundational physics"},
              {"VIBES-WAVE", "Vibes Wave interference", "https://thevibesarepeople.com/#recipe=Wave+interference", "Vibes reference study"},
              {"", "", "", ""},
              {"", "", "", ""},
          },
      },
      {
          "lissajous",
          "Lissajous / Harmonograph",
          "LISSAJ",
          "Dynamics & attractors",
          "Traces coupled orthogonal sinusoids x(s) = A*sin(fx*s + phase)*exp(-damp*s), y(s) = B*sin(fy*s)*exp(-damp*s) into a native anti-aliased raster buffer.",
          "Kinematic damped harmonic parameter curve rather than a physical multi-pendulum ODE.",
          "https://thevibesarepeople.com/#recipe=Harmonographs+%2F+Lissajous",
          "Jules Lissajous studied optical vibration curves in the 1850s. The Science Museum documents John Browning's related sympalmograph, c.1877. Teaching reference: Zach Lieberman, ofBook, with edits by tpltnt and Kayla Lewis.",
          "The Vibes Are People dist/notes/techniques/techniques.js (sketch 21) & ofBook animation chapter.",
          "OpenToy VibesEngine (MIT native 400x300 segment-rasterized curve).",
          "wasm_exact_core",
          "target_built",
          "proposed",
          false,
          255,
          3,
          {
              {"fx", "FREQ X", 1, 9, 3},
              {"fy", "FREQ Y", 1, 9, 4},
              {"damp", "DAMP", 0, 20, 4},
          },
          2,
          {
              {"SMG-SYMPALMO", "Science Museum Sympalmograph", "https://collection.sciencemuseumgroup.org.uk/objects/co60446/sympalmograph-in-fitted-box", "Later instrument record (c.1877)"},
              {"OFBOOK-ANIM", "ofBook Animation (Lieberman)", "https://openframeworks.cc/ofBook/chapters/animation.html#lissajous-figures", "Teaching chapter (edits: tpltnt, K. Lewis)"},
              {"", "", "", ""},
              {"", "", "", ""},
          },
      },
      {
          "lenticular",
          "Lenticular (View Model)",
          "LENTIC",
          "Sampling, texture & tone",
          "Models two-view vertical stripe interlacing with exact integer repeat period (fractional midpoint split) and normalized view-mix scanning (0..100%); toggles between view selector, strip prep, and slit barrier.",
          "CONCEPTUAL SCREEN MODEL ONLY: normalized 0..100% view selector is NOT a physical angle in degrees, and an ordinary LCD or RLCD lacks a cylindrical lens array.",
          "https://thevibesarepeople.com/#recipe=Lenticular",
          "Walter Hess (US1128979A, 1912/1915 cylindrical-lens array & subdivided image pair; not sole-inventor claim).",
          "DP Lenticular pitch calibration & Triaxes pitch-test procedure (stripe width matching lens pitch).",
          "OpenToy VibesEngine (MIT conceptual interlacing & view-selector model; physical print test pending).",
          "wasm_conceptual_model",
          "target_built",
          "proposed",
          false,
          255,
          3,
          {
              {"view", "MIX %", 0, 100, 25},
              {"pitch", "PITCH", 2, 24, 8},
              {"mode", "MODE", 0, 2, 0},
          },
          3,
          {
              {"HESS-US1128979A", "Hess US1128979A (1915)", "https://patents.google.com/patent/US1128979A/en", "Patented lens arrangement"},
              {"DP-LENTICULAR", "DP Lenticular FAQ", "https://dplenticular.com/support-service/faq/lenticular-printing/", "Pitch & lamination guide"},
              {"TRIAXES-PITCH", "Triaxes Pitch Test", "https://triaxes.com/docs/Pitch-test-en/Description.html", "Printer calibration procedure"},
              {"", "", "", ""},
          },
      },
  };
  return kScenes;
}

inline const KernelMeta* kernels() {
  static const KernelMeta kKernels[9] = {
      {
          "bayer2",
          "Bayer 2x2",
          "BAYER2",
          "2x2 ordered threshold matrix [0,2; 3,1] comparing (gray / 255) > (v / 3) per pixel.",
          "Preserves exact OLED Dither Browser strict '>' endpoint quirk (gray=255 yields 0 at matrix max 3).",
          "https://thevibesarepeople.com/#recipe=Halftone+systems",
          "Bryce E. Bayer (1973 optimum two-level rendition ordered dispersion matrix).",
          "Yury Gitman, OLED Dither Browser (Feb 2026), bayer2 kernel.",
          "OpenToy DitherAlgorithms.h (MIT port).",
          2,
          {
              {"BAYER-1973", "Bayer (1973) ICC Index", "https://ndlsearch.ndl.go.jp/en/books/R100000136-I1570009749134624128", "Bibliographic index record (not PDF)"},
              {"GITMAN-2026", "OLED Dither Browser", "https://b.parsons.edu/~gitmany/lab/dither-contact-v6/", "Original JS kernel"},
              {"", "", "", ""},
              {"", "", "", ""},
          },
      },
      {
          "bayer4",
          "Bayer 4x4",
          "BAYER4",
          "4x4 dispersed-dot ordered threshold matrix comparing (gray / 255) > (v / 15).",
          "Preserves exact OLED Dither Browser strict '>' endpoint quirk (gray=255 yields 0 at v=15).",
          "https://thevibesarepeople.com/#recipe=Halftone+systems",
          "Bryce E. Bayer (1973 ordered dithering).",
          "Yury Gitman, OLED Dither Browser (Feb 2026), bayer4 kernel; OpenToy FlipCamDither.h.",
          "OpenToy DitherAlgorithms.h (MIT port).",
          2,
          {
              {"BAYER-1973", "Bayer (1973) ICC Index", "https://ndlsearch.ndl.go.jp/en/books/R100000136-I1570009749134624128", "Bibliographic index record (not PDF)"},
              {"GITMAN-2026", "OLED Dither Browser", "https://b.parsons.edu/~gitmany/lab/dither-contact-v6/", "Original JS kernel"},
              {"", "", "", ""},
              {"", "", "", ""},
          },
      },
      {
          "bayer8",
          "Bayer 8x8",
          "BAYER8",
          "8x8 dispersed-dot ordered threshold matrix comparing (gray / 255) > (v / 63).",
          "Preserves exact OLED Dither Browser strict '>' endpoint quirk (gray=255 yields 0 at v=63).",
          "https://thevibesarepeople.com/#recipe=Halftone+systems",
          "Bryce E. Bayer (1973 recursive dispersion matrix).",
          "Yury Gitman, OLED Dither Browser (Feb 2026), bayer8 kernel.",
          "OpenToy DitherAlgorithms.h (MIT port).",
          1,
          {
              {"BAYER-1973", "Bayer (1973) ICC Index", "https://ndlsearch.ndl.go.jp/en/books/R100000136-I1570009749134624128", "Bibliographic index record (not PDF)"},
              {"", "", "", ""},
              {"", "", "", ""},
              {"", "", "", ""},
          },
      },
      {
          "floyd",
          "Floyd-Steinberg",
          "FLOYD",
          "Quantizes row-major pixels at >= 128 and diffuses error to neighbors with weights 7/16 right, 3/16 down-left, 5/16 down, 1/16 down-right.",
          "3-row rolling buffer error diffusion; bit-exact with full-frame Float32 buffer while using zero per-frame heap allocation.",
          "https://thevibesarepeople.com/#recipe=Dithering+as+art",
          "Robert W. Floyd & Louis Steinberg (1976 An Adaptive Algorithm for Spatial Greyscale).",
          "Yury Gitman, OLED Dither Browser (Feb 2026), floyd kernel.",
          "OpenToy DitherAlgorithms.h (MIT rolling-buffer port).",
          1,
          {
              {"FLOYD-1976", "Floyd & Steinberg (1976) Index", "https://isgwww.cs.uni-magdeburg.de/~stefans/npr/entry-Floyd-1976-AAS.html", "Bibliographic index record (not PDF)"},
              {"", "", "", ""},
              {"", "", "", ""},
              {"", "", "", ""},
          },
      },
      {
          "atkinson",
          "Atkinson",
          "ATKINSON",
          "Quantizes at >= 128 and diffuses 6/8 of quantization error equally across six neighbors (two right, three next row, one two rows down).",
          "Discards 25% of error per pixel intentionally, clamping highlight/shadow midtone drift for crisp line art.",
          "https://thevibesarepeople.com/#recipe=Dithering+as+art",
          "The source names this kernel for Bill Atkinson. Computer History Museum documents his authorship of Apple MacPaint and QuickDraw; the six-neighbor diffusion weights here are taken from the credited OLED Dither Browser implementation.",
          "Yury Gitman, OLED Dither Browser (Feb 2026), atkinson kernel.",
          "OpenToy DitherAlgorithms.h (MIT 3-row rolling port).",
          3,
          {
              {"CHM-MACPAINT", "CHM MacPaint & QuickDraw Archive", "https://computerhistory.org/blog/macpaint-and-quickdraw-source-code/", "Institutional source archive and authorship history; not kernel derivation"},
              {"GITMAN-2026", "OLED Dither Browser", "https://b.parsons.edu/~gitmany/lab/dither-contact-v6/", "Original JS kernel"},
              {"FLOYD-1976", "Floyd & Steinberg (1976) Index", "https://isgwww.cs.uni-magdeburg.de/~stefans/npr/entry-Floyd-1976-AAS.html", "Bibliographic index (earlier precedent)"},
              {"", "", "", ""},
          },
      },
      {
          "stochastic",
          "Stochastic",
          "STOCH",
          "Compares normalized pixel gray / 255 against an independent uniform pseudo-random draw per pixel.",
          "White spatial noise threshold using xorshift32; binary output cached while paused so grain stays frozen during menu/overlay redraws.",
          "https://thevibesarepeople.com/#recipe=Dithering+as+art",
          "Uniform random-threshold dithering exercise (Golan Levin / Tega Brain); related broader stochastic sampling theory in Robert L. Cook (ACM TOG 1986).",
          "Yury Gitman, OLED Dither Browser (Feb 2026), stochastic kernel.",
          "OpenToy DitherAlgorithms.h (MIT port with paused cache freeze).",
          3,
          {
              {"LEVIN-DITHER", "Random-dot dithering exercise", "https://github.com/golanlevin/exercises/tree/main/12_image/04_random_dot_dithering", "Teaching exercise"},
              {"COOK-1986", "Cook (1986) ACM TOG 5(1)", "https://doi.org/10.1145/7529.8927", "Related stochastic sampling paper"},
              {"GITMAN-2026", "OLED Dither Browser", "https://b.parsons.edu/~gitmany/lab/dither-contact-v6/", "Original JS kernel"},
              {"", "", "", ""},
          },
      },
      {
          "bluenoise",
          "Blue Noise 8x8",
          "BLUENOISE",
          "Applies an 8x8 threshold table labeled Blue Noise in the original OLED Dither Browser.",
          "SOURCE LABEL QUIRK PRESERVED: matrix preserves verbatim duplicate 4 at (0,2) and (5,7) with 44 omitted; a table name alone does not verify blue-noise spectrum.",
          "https://thevibesarepeople.com/#recipe=Poisson-disk+%2F+blue+noise",
          "Ordered 8x8 threshold table labeled 'Blue Noise' in OLED Dither Browser (distinct from Bridson Poisson-disk / spectral void-and-cluster masks).",
          "Yury Gitman, OLED Dither Browser (Feb 2026), bluenoise 8x8 table (verbatim).",
          "OpenToy DitherAlgorithms.h (MIT verbatim port preserving duplicate 4).",
          2,
          {
              {"GITMAN-2026", "OLED Dither Browser", "https://b.parsons.edu/~gitmany/lab/dither-contact-v6/", "Source 8x8 matrix"},
              {"COOK-1986", "Cook (1986) ACM TOG 5(1)", "https://doi.org/10.1145/7529.8927", "Related spectral sampling context"},
              {"", "", "", ""},
              {"", "", "", ""},
          },
      },
      {
          "halftone",
          "Halftone 8x8",
          "HALFTONE",
          "Clustered-dot 8x8 rank matrix sorted radially from cell center so darker/brighter tones grow/shrink circular dot clusters.",
          "Orthogonal 8x8 radial cluster dot (no angled screen rotation; preserves strict '>' endpoint quirk).",
          "https://thevibesarepeople.com/#recipe=Halftone+systems",
          "Clustered-dot amplitude-modulated print halftone tradition (distinct from Bayer dispersed matrices and Floyd-Steinberg diffusion; grouped in Vibes Halftone systems).",
          "Yury Gitman, OLED Dither Browser (Feb 2026), radial halftone 8x8 matrix.",
          "OpenToy DitherAlgorithms.h (MIT port).",
          2,
          {
              {"GITMAN-2026", "OLED Dither Browser", "https://b.parsons.edu/~gitmany/lab/dither-contact-v6/", "Original JS kernel"},
              {"VIBES-HALFTONE", "Vibes Halftone systems", "https://thevibesarepeople.com/#recipe=Halftone+systems", "Related Vibes taxonomy page"},
              {"", "", "", ""},
              {"", "", "", ""},
          },
      },
      {
          "threshold",
          "128 Threshold",
          "THRESH",
          "Hard 1-bit cutoff outputting 1 where gray >= 128 and 0 otherwise.",
          "Baseline zero-neighborhood quantization for revealing pure contour boundaries without halftoning.",
          "https://thevibesarepeople.com/#recipe=Dithering+as+art",
          "Baseline bi-level quantization prior to spatial halftoning.",
          "Yury Gitman, OLED Dither Browser (Feb 2026), threshold kernel; OpenToy FlipCamDither.h.",
          "OpenToy DitherAlgorithms.h (MIT port).",
          1,
          {
              {"GITMAN-2026", "OLED Dither Browser", "https://b.parsons.edu/~gitmany/lab/dither-contact-v6/", "Original JS kernel"},
              {"", "", "", ""},
              {"", "", "", ""},
              {"", "", "", ""},
          },
      },
  };
  return kKernels;
}

inline const TechniqueMeta& sceneMeta(size_t idx) {
  return scenes()[(idx < kSceneCount) ? idx : 0];
}

inline const KernelMeta& kernelMeta(size_t idx) {
  return kernels()[(idx < kKernelCount) ? idx : 0];
}

}  // namespace catalog
}  // namespace vibes_app
