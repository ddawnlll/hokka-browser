# Hokka v0.6.2 Verification Evidence (Headless Linux)

- **Base commit (Wave A baseline):** `829b668`
- **Candidate `main` HEAD:** `e151ac6` (after PRs #73–#91)
- **Host environment:** Linux `x86_64`, 11 GiB RAM, 6 CPUs
- **Pinned WPT commit:** `7901dcf61875fb2ace4a3cd4e3729c66fc9df06f` (`judges/v062_wpt_manifest.json`)

> **Platform Honesty Notice:** Native macOS (`AppKit` / `Metal` / `CoreText`) and native Windows (`DirectWrite`) builds and runtimes are unavailable on this Linux host and remain **BLOCKED** for native verification (`#20` AppKit main-thread runtime, `#39`, `#40`, `#42`, `#44`, `#60` Metal scroll GPU profiling, `#61`). All headless core, C shaper/image/CLI, and Rust V8 host checks ran on Linux.

## Before & After Headless Screenshots (`900x700` `--render-ppm`)

| Fixture | Before (`829b668`) | After (`e151ac6`) | Observed Changes |
|---------|--------------------|-------------------|------------------|
| `welcome.html` | ![before](before/welcome.png) | ![after](after/welcome.png) | Real HarfBuzz + FreeType typography, unified glyph baseline |
| `wikipedia_wu_wei.html` | ![before](before/wikipedia_wu_wei.png) | ![after](after/wikipedia_wu_wei.png) | Unified font shaping & line-breaking |
| `layout_box_model.html` | ![before](before/layout_box_model.png) | ![after](after/layout_box_model.png) | Per-side borders, real font metrics |
| `wikipedia_portal.html` (`--js`) | ![before](before/wikipedia_portal.png) | ![after](after/wikipedia_portal.png) | Real serif headings, shaped Arabic/Persian (`فارسی`), per-side input borders, button & footer layout |

## Frozen WPT Manifest Comparison (Selected Scope Only — Not Overall Browser Compatibility)

| Suite Category | Baseline (`829b668`) | Candidate (`e151ac6`) | Delta |
|----------------|----------------------|-----------------------|-------|
| Testharness (38 suites, 5,089 subtests) | 3,241 / 5,089 (63.7%) | 3,244 / 5,089 (63.7%) | +3 |
| Reftests (31 suites, 248 tests) | 90 / 248 (36.3%) | 89 / 248 (35.9%) | -1 (see note below) |
| Crashtests (30 tests) | 23 / 30 (76.7%) | 23 / 30 (76.7%) | 0 |

**Note on `regression_gate.py` (`overall_pass=False`):**
1. **`wpt_regression_gate`:** `svg/render/` dropped `7 -> 0` and `css/css-writing-modes/` dropped `4 -> 3` (`abs-pos-replaced-vrl-001.html`). Both were caused by fixing `<svg>` from `display: none` to `display: inline-block` (#54, PR #90): in the baseline, invisible `<svg>` elements caused `blending-svg-*` (`mix-blend-mode: multiply`) and `abs-pos-replaced-vrl-001.html` (`<svg width="300" height="20">`) to pass falsely when neither test nor reference painted `<svg>`.
2. **`perf_ram_regression_gate`:** `Large Docs (40 sections)` FRT p95 moved `473.65ms -> 630.14ms` (+33.0%, +156.49ms) after replacing the 5x7 bitmap font fallback with real HarfBuzz + FreeType glyph shaping and rasterization (#46/#47/#52, PR #84). Meanwhile, `Wikipedia Portal (JS)` improved from `cold=435.60ms / warm_p50=501.03ms / warm_p95=1096.77ms` to `cold=366.69ms / warm_p50=321.76ms / warm_p95=465.22ms` (**-57.6% warm p95**).

## Corpus Benchmark (`judges/bench_browsers.py --corpus`)

| Workload | Baseline Cold / Warm p50 / Warm p95 / Peak | Candidate Cold / Warm p50 / Warm p95 / Peak |
|----------|------------------------------------------|-------------------------------------------|
| Welcome Page | 62.67 / 44.32 / 81.81 ms / 22.0 MiB | 52.03 / 47.45 / 73.24 ms / 21.8 MiB |
| Wikipedia: Wu wei | 58.65 / 35.14 / 45.77 ms / 21.9 MiB | 50.28 / 35.96 / 46.72 ms / 22.1 MiB |
| CSS Box Model | 23.82 / 14.33 / 24.48 ms / 22.0 MiB | 24.95 / 15.67 / 20.70 ms / 21.8 MiB |
| Large Docs (40 sections) | 419.99 / 393.92 / 473.65 ms / 21.9 MiB | 390.05 / 476.59 / 630.14 ms / 22.1 MiB |
| Live JS + Flexbox + WASM | 66.20 / 48.03 / 62.80 ms / 38.8 MiB | 67.86 / 46.80 / 63.84 ms / 38.9 MiB |
| Wikipedia Portal (JS) | 435.60 / 501.03 / 1096.77 ms / 36.2 MiB | 366.69 / 321.76 / 465.22 ms / 36.2 MiB |
