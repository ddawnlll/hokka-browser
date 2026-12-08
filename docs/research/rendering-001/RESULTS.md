# Experiment 001 — Quantitative Results & Final Research Report

**Commit:** `accb4a324da7b9e91dd0f87969f090500bd20cab`  
**Machine:** Apple M3 Pro (11 CPU, 14 GPU, 18 GiB RAM), macOS 26.1 (`arm64`), 3024×1964 @2× (`lowpowermode=1`, Battery Power)

---

## 1. Native GUI Cross-Browser Comparison (`footprint -j`, Median of 3 Rotated Trials)

> **Security & Feature Scope Disclosure:** `Hokka.app` runs **single-process without per-site or GPU process isolation (#19)** and defaults to **JS OFF** (`HOKKA_JS=1` used only on `R06`). Chrome 158, Firefox 161, and Safari 26.1 run full multi-process sandboxes with JS ON.

| Workload | `Hokka.app` `footprint` (Procs) | `Safari 26.1` `footprint` (Procs) | `Chrome 158` `footprint` (Procs) | `Firefox 161` `footprint` (Procs) |
|---|---:|---:|---:|---:|
| `R01_empty` | **101.47 MiB** (1) | 271.66 MiB (9–14) | 293.98 MiB (12) | 893.96 MiB (9–10) |
| `R02_typo_10k` | **95.06 MiB** (1) | 257.15 MiB (8–9) | 300.58 MiB (11–12) | 932.96 MiB (10) |
| `R05_scroll_text` | **89.81 MiB** (1) | 279.88 MiB (9) | 276.65 MiB (10–12) | 884.99 MiB (9–10) |
| `R06_small_inv` (`HOKKA_JS=1`) | **209.21 MiB** (1) | 365.71 MiB (9) | 481.83 MiB (10–12) | 1,083.18 MiB (10) |
| `R10_images` | **118.00 MiB** (1) | 247.76 MiB (9) | 256.43 MiB (10–11) | 1,066.31 MiB (9–10) |

Raw samples & `ps` RSS comparison: `raw/gui_cross_browser.csv`, `charts/gui_footprint_comparison.svg`.

---

## 2. `Hokka.app` Scroll, Render & Presentation Breakdown (`R05`, `R15`)

Measured via `Hokka.app --scroll-bench` + `HOKKA_PROFILE_RENDER=1` + `footprint -j`:

| Case | Base FP | Peak FP | Recovery FP | Raster p50 | Present p50 | Key `footprint -j` Finding |
|---|---:|---:|---:|---:|---:|---|
| `R01_empty` | 102.05 MB | 102.05 MB | 101.95 MB | 1.77 ms | 8.23 ms | Transient 178.0 MB `unmapped (graphics)` at launch drops to 14.0 MB |
| `R02_typo_10k` | 108.81 MB | 291.50 MB | 119.44 MB | 5.23 ms | 11.48 ms | 178.0 MB `unmapped (graphics)` + 37.9 MB `IOSurface` (3 drawables) |
| `R04_geom_10k` | 103.77 MB | 287.20 MB | 116.55 MB | 11.27 ms | 5.40 ms | Same 178.0 MB Metal/unmapped graphics transient |
| `R05_text_8s` | 103.20 MB | 288.69 MB | 116.52 MB | 4.95 ms | 11.93 ms | `IOSurface` 25.2→37.9 MB; `MALLOC_LARGE` 12.5 MB (`pixel_buf`) |
| `R06_small_inv` (`JS=1`) | 268.89 MB | 433.85 MB | 275.78 MB | 6.50 ms | 10.01 ms | V8 adds 145.9→290.2 MB `untagged (VM_ALLOCATE)` |
| `R10_images` | 130.77 MB | 132.81 MB | 132.31 MB | 8.97 ms | 4.52 ms | `MALLOC_LARGE` +16.0 MB (full 2048×2048 RGBA8 decode) |

**R15 Presentation Isolation Conclusion:** Even after #60 (`accb4a3`), `Hokka.app` still peaks at **~287–291 MB `phys_footprint`** during active scroll on `R02`/`R04`/`R05`. `footprint -j` proves the largest component is **`Owned physical footprint (unmapped) (graphics)` = 178.0 MB** (transient Metal/wgpu-native driver memory), plus **`IOSurface` = 25.2–37.9 MB** (2–3 `CAMetalLayer` drawables), **`IOAccelerator (graphics)` = 26–39 MB**, and **`MALLOC_LARGE` = 12.5 MB** (CPU `pixel_buf`). Notably, `HOKKA_LEDGER` reported 58–70 MB while actual `phys_footprint` was 117–291 MB.

---

## 3. `R16` Isolated Rendering Backend Microbenchmark (2560×1600, Apple M3 Pro)

| Backend | N=100 p50 (p95) | N=1,000 p50 (p95) | N=10,000 p50 (p95) | Footprint |
|---|---:|---:|---:|---:|
| `cpu_cg_wgpu_upload` (current Hokka model) | 17.39 ms (41.67) | 68.85 ms (106.62) | 289.52 ms (546.78) | 243–245 MB |
| `direct_wgsl_instanced` (1 instanced SDF draw) | **1.59 ms** (15.17) | **8.57 ms** (23.18) | **1.41 ms** (3.95) | 229–232 MB |
| `cached_texture_blit` (static cache hit) | **2.21 ms** (8.86) | **1.70 ms** (17.34) | **1.42 ms** (4.04) | 229–232 MB |

---

## 4. Engine-Level Scaling (`build/hokka` CLI, Separated from GUI)

- `R04` (`100` → `100,000` `inline-block` rects): `SceneItem` count scales linearly (`100` → `100,000`), actual Scene IR memory = **10.2 KiB → 10,156.2 KiB (9.92 MiB)** at **104 B/item**, layout time = **0.49 ms → 239.64 ms**, CLI peak RSS = **2.31 → 25.48 MiB**.
- **Correctness Gate Catches:**
  - `layout_flex_row` (`core/layout.goose:1430`) silently caps flex containers at **64 items**.
  - `R02_100k` (100,000 words, Latin/Turkish/German/CJK/Arabic): layout took **12.27 s** (`CoreText` shaping/wrapping bottleneck).
  - `R11` (`<svg><path>`): emitted **`scene_items = 0`** (unsupported).
  - `R14` (`<canvas>` 2D, WebGL, WebGPU): unsupported / disabled.
  - `HOKKA_LEDGER` (`core/lifecycle.goose:189`) undercounts `SceneItem_g` at **76 B** instead of actual **104 B** (-26.9%).

---

## 5. Hypothesis Verdicts (`H1`–`H7`)

| Hypothesis | Verdict | Summary Evidence |
|---|---|---|
| **H1 — Representation efficiency** | **Partially Supported** | Eliminating a separate DisplayList removes one serialization layer (`9.92 MiB` for 100k rects), but `eng.scene` is AoS (104 B/item, not SoA) and `compute_layout` clears & rebuilds the entire scene on every dirty pass. |
| **H2 — Rendering execution efficiency** | **Supported (via R16 prototype); Not Implemented in Hokka** | `R16` proves Direct WGSL instanced execution is **8×–205× faster** than Hokka's CPU CG + upload bridge and drops the 13–14 MB CPU `pixel_buf`. Production `Hokka.app` still uses the CPU CG bridge. |
| **H3 — Resource lifetime efficiency** | **Partially Supported** | `M4-1` (`Active 8.4 MB → Frozen 21.3 KB → Discarded 88 B`) and `R05` post-scroll recovery (`289 MB → 116 MB`) work, but `Hokka.app` only has one shared surface, so `TAB_FROZEN` GPU savings are not yet tested across multi-surface tabs. |
| **H4 — Predictable resource consumption** | **Rejected (as currently implemented)** | `HOKKA_LEDGER` undercounts `SceneItem` (76 vs 104 B) and misses `178 MB` Metal driver memory, `37.9 MB` `IOSurface`, `12.5 MB` `pixel_buf`, and `145–290 MB` V8 `VM_ALLOCATE`. |
| **H5 — Optimization transparency** | **Not Implemented (only basic culling exists)** | Only Y/X viewport culling and empty-clip skip exist in `scene_painter.c`; occlusion, layer flattening, batching, and damage tracking are unimplemented. |
| **H6 — Energy & memory trade-offs** | **Supported** | On `R16` (`N=1,000`), `cached_texture_blit` (`1.70 ms`) beats `direct_wgsl_instanced` (`8.57 ms`) by **5×** on static frames, confirming WebRender's lesson that selective picture/tile caching remains valuable. |
| **H7 — Architectural simplicity** | **Partially Supported** | `scene_painter.c` (83 LOC) + `wgpu_present.c` (461 LOC) is genuinely compact, but complexity shifted into `layout.goose` (2,438 LOC doing in-place z-sort/clipping) and `wgpu_renderer.m` (per-frame `NSAttributedString`/`CTLineRef` creation). |

---

## 6. Direct Answers to the 10 Final Research Questions

1. **What does Hokka actually do differently?** Single-process Goose core writes layout directly into a persistent flat `SceneItem` array (`eng.scene`) without a DisplayList serialization layer, exposes a live user-facing memory ledger, and uses explicit tab Freeze/OnDisk/trim_memory transitions.
2. **Which differences already exist in other engines?** Retained flat primitive stores + spatial/clip indices + GPU batching + culling (Firefox WebRender), draw-on-demand (Chromium/WebRender/WebKit), tab freezing/discarding (Chrome/Firefox/Safari), and WebGPU abstraction (Chrome Skia Graphite + Dawn).
3. **Which differences are measurable today?** Single-process GUI `phys_footprint` (~90–118 MiB JS OFF, ~209 MiB JS ON vs ~256–300 MiB Chrome, ~248–366 MiB Safari, ~885–1,083 MiB Firefox), `R04` Scene IR scaling (104 B/item), and `M4` `trim_memory()` reclamation.
4. **Which differences provide meaningful performance or memory advantages?** Single-process simplicity + no multi-process IPC duplication + JS OFF by default yields ~2.3×–2.9× lower `footprint` than Chrome and ~5×–9× lower than Firefox on supported static/light JS pages.
5. **What does Hokka currently do worse?** CPU CoreGraphics/CoreText rasterization on every scroll frame (`macos/wgpu_renderer.m` creating `CTLineRef` per visible text item per frame, scaling poorly to 10k rects at 289 ms), 12.27 s layout on 100k words (`R02_100k`), full-scene rebuilds on DOM dirty, 64-item flex cap, and missing SVG/Grid/Canvas/Video/WebGL/WebGPU.
6. **What advantages disappear after correcting for missing features or security isolation?** Enabling V8 (`HOKKA_JS=1`) immediately doubles `Hokka.app` `footprint` (102 MiB → 209–269 MiB). Adding per-site + GPU process isolation (#19) will add multi-process baseline + `IOSurface`/IPC overhead, narrowing the remaining ~2.3× gap to Chrome/Safari.
7. **Which architectural hypotheses deserve further implementation?** **H2** (replacing CPU CoreGraphics rasterization with Direct WGSL instanced rects + glyph atlas) and **H6** (adding selective disposable picture/tile caching for scroll and small invalidations).
8. **Is there enough evidence for a meaningful engineering article?** Yes — **as an honest, measurement-driven research-in-progress engineering post**, not as a victory lap.
9. **If so, what is the article's central thesis?** *"Eliminating the display list and enforcing explicit resource lifetimes simplifies the engine core, but on modern macOS, `wgpu-native`/Metal driver memory (~178–230 MB), V8 (`~145 MB`), and CPU CoreText rasterization dominate the real footprint — proving that GPU-native primitive execution and selective disposable caching are required before Scene IR can deliver its promised gains."*
10. **What is the smallest next experiment?** Implement a `Hokka.app` prototype replacing `cg_draw_rect` + `cg_draw_text` with the `R16` Direct WGSL rect pipeline + a disposable glyph atlas, and re-run `R05` and `R06` to measure real `Hokka.app` scroll latency and `phys_footprint`.

## Final Research Verdict

**`READY FOR RESEARCH-IN-PROGRESS ARTICLE ONLY`**
