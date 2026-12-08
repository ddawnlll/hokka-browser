# Experiment 001 — Experimental Protocol

**Experiment ID:** `rendering-001`  
**Baseline Commit SHA:** `accb4a324da7b9e91dd0f87969f090500bd20cab`  
**Research Branch:** `research/rendering-001`  

## 1. Ground Rules & Methodology

1. **Production code immutability:** Production source in `core/`, `host/`, `macos/`, `cli/` is not rewritten during baseline collection. Any optional diagnostic or microbenchmark prototype lives under `research/rendering-001/prototypes/` or behind explicit opt-in flags.
2. **Physical machine execution:** All GUI, GPU, presentation, and memory benchmarks run locally on the physical Apple M3 Pro macOS 26.1 machine documented in `ENVIRONMENT.json`.
3. **GUI-to-GUI and Engine-to-Engine separation:**
   - **Browser-level comparison:** `Hokka.app` (native AppKit + Metal + `wgpu-native`) is compared against `Google Chrome.app`, `Firefox.app`, and `Safari.app` using clean profiles, no extensions, identical local HTTP server URLs, and equivalent viewport sizes (`1280×800` logical / `2560×1600` @2× physical where supported).
   - **Engine-level / Microbenchmark comparison:** `build/hokka` CLI, `HokkaScenePainter`, and isolated prototypes (`R16`) are reported in a separate engine-level section and never presented as browser-wide superiority.
4. **Execution hygiene:**
   - No concurrent performance benchmarks on the same machine.
   - Browser execution order is rotated across trials (e.g., Hokka → Chrome → Firefox → Safari, then shifted).
   - Cold-start and warm-state measurements are separated.
   - Primary controlled configurations target ≥ 3 warm-up runs and ≥ 10 measured runs where practical; sustained 60s scroll runs use ≥ 3 trials per browser/configuration with full sample reporting.
   - Outliers are never hidden; all individual samples, median (`p50`), `p95`, `p99` (for frame timing), and spread (min/max/IQR) are preserved in `raw/`.
5. **Security & feature disclosure:**
   - `Hokka.app` currently runs single-process with JS OFF by default (unless `HOKKA_JS=1` is set) and lacks per-site/GPU process isolation (#19).
   - Chrome, Firefox, and Safari run with full multi-process sandboxing, site isolation, and JS enabled by default.
   - Any comparison where security isolation or feature support differs is explicitly annotated and restricted in conclusions.

## 2. Correctness Gate (Precedes Performance)

Before any performance number is accepted for a fixture (`R01`–`R14`):
1. Verify HTTP 200 delivery from the local deterministic server.
2. Capture visual screenshots of `Hokka.app` (and Chrome/Firefox/Safari where automated) and inspect layout, text, images, borders, clipping, and scroll position.
3. Verify DOM/layout/Scene IR invariants (`hokka --semantic` / `hokka --render-ppm` / WPT reftest parity where applicable).
4. If Hokka lacks a required feature (e.g. CSS Grid, `::before`/`::after`, `<canvas>` 2D, WebGL, WebGPU, `<video>`), mark the workload **Unsupported** or **Partially Supported** and exclude any "faster because work was skipped" artifact.

## 3. Memory Measurement Protocol (macOS)

On macOS (`arm64`, `vmmap`/`footprint`/`ps`/`TASK_VM_INFO`):
- Collect the **entire process tree** for each browser (main/UI process + WebContent/Renderer + GPU/Metal + Networking/Utility helpers).
- For Safari/WebKit, account for `Safari` + `com.apple.WebKit.WebContent` + `com.apple.WebKit.GPU` + `com.apple.WebKit.Networking` processes spawned during the test window (measuring clean-profile delta or isolated process-tree/pid-group attribution and documenting any shared system daemon ambiguity).
- Distinguish:
  - **Physical Footprint** (`footprint` / `phys_footprint` from Mach `TASK_VM_INFO`): primary macOS metric for dirty + compressed + IOKit/Metal/IOSurface allocations attributed to the process.
  - **RSS** (`ps -o rss=`): resident set size; **never** blindly summed across shared memory without noting shared-page double counting.
  - **Private / Dirty / Compressed / IOKit-Metal**: extracted from `footprint` and `vmmap --summary`.
  - **Hokka Resource Ledger** (`hokka_ledger_total_bytes()`): internal accounting (`core_dom_bytes`, `core_text_css_bytes`, `core_ir_bytes`, `image_bytes`, `gpu_surface_bytes`), explicitly compared against external `footprint` / `vmmap` to expose unaccounted allocations.

## 4. Workload Suite (`R01`–`R16`)

| ID | Workload | Primary Question |
|----|----------|------------------|
| `R01` | Empty viewport | Cold startup, idle footprint, zero-idle-frame verification |
| `R02` | Typography-heavy (1k, 10k, 100k words; Latin, Turkish, German, CJK, Arabic) | Shaping, Scene IR scaling, scroll cost, correctness |
| `R03` | Long document scaling | DOM/Layout/Scene IR/GPU memory vs document height; offscreen GPU allocation check |
| `R04` | Geometry stress (100, 1k, 10k, 100k rects w/ borders, radius, gradients, clips) | Scene size, CPU raster vs GPU cost, frame latency |
| `R05` | Continuous scrolling (slow/normal/fast; 8s & 60s; #60 fixtures) | Baseline, peak, steady, 1s/5s/30s recovery, frame-time p50/p95/p99 |
| `R06` | Small invalidation (blinking cursor / timer / button on complex static page) | Full vs partial layout/scene/raster cost; direct scene vs raster cache trade-off |
| `R07` | Dynamic DOM (style-only, layout-affecting, paint-only JS mutations) | Mutation throughput & partial invalidation behavior |
| `R08` | CSS transforms & animation | Compositor-only vs layout/paint work; stacking/clipping correctness |
| `R09` | Layer explosion | Surface allocations, intermediate render targets, memory vs stacking contexts |
| `R10` | Images & decoding (oversized, native, repeated, offscreen) | Decoded image memory, CGImage/texture cache, 64 MiB cap |
| `R11` | SVG & vector graphics | Path/gradient/stroke support, CPU/GPU cost, correctness |
| `R12` | Memory pressure & reclamation | Controlled pressure, `trim_memory()`, tab freeze/discard, restoration latency |
| `R13` | Tab lifecycle (1, 5, 10, 25, 50, 100 tabs) | Foreground/background/frozen/on-disk footprint & restore latency |
| `R14` | External surfaces (Canvas 2D, Video, WebGL, WebGPU) | Feature support & security boundary audit |
| `R15` | Presentation isolation (#60 follow-up) | Breakdown of CPU raster, staging, `page_tex`, `CAMetalLayer`, Metal driver memory |
| `R16` | Rendering backend microbenchmark | Isolated prototypes: current CPU+WebGPU bridge vs Direct WGSL vs Direct Metal vs Selective Cache |
