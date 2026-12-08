# Experiment 004 — Experimental Protocol (`rendering-004`)

**Preregistered prior to executing Phase 3–8 measurements.**

## 1. Hardware & Environmental Controls
- **Machine:** Apple M3 Pro (`Mac15,6`, 18 GiB unified RAM), macOS 26.1 (`25B78`, `arm64`).
- **Power:** AC Power, Low Power Mode disabled (`lowpowermode = 0`).
- **Display:** Built-in Liquid Retina XDR (`3024×1964` Retina, ProMotion; actual display refresh rate and backing scale factor recorded per run in `env_manifest.json`).
- **Repetitions:** Minimum `N = 7` independent launches per primary configuration in balanced/rotated execution order with paired workloads.

## 2. Controlled Hokka Configurations (Phase 3)
All four GPU configurations execute on the same live `Hokka.app` WebGPU/Metal swapchain pipeline (`host/wgpu_present.c` WGSL `fs_ar_scc`), differing only by compiler/cache flags:
- **Config A (`gpu_raw`):** `AR_SCC_FUSION` only (no R1–R5 algebraic reductions, no cache).
- **Config B (`gpu_scc`):** `AR_SCC_FUSION | AR_SCC_SPATIAL_PRUNE | AR_SCC_LEGAL_FLATTEN` (Exp 002 SCC).
- **Config C (`gpu_arscc`):** Full R1–R5 + R6 adaptive planner, stateless per-frame compilation (no cache).
- **Config D (`gpu_arscc_cached`):** Full R1–R5 + R6 + bounded retained spatial band cache (`HOKKA_AR_SCC_CACHE_KB`, default `64 KiB`, swept `0..512 KiB` in Phase 8) with FNV-1a dependency validation.
- **Product Baseline (`cg`):** Existing CoreGraphics CPU rasterizer + `hokka_wgpu_present_pixels`.

Unsupported ops (`SCENE_TEXT`, `SCENE_IMAGE`, depth > 64, ops > 4096, `scroll_x != 0`) fail closed to CoreGraphics and are explicitly counted (`fallback=1`, `reason=...`).

## 3. Timing & Memory Accounting
- **CPU thread time (`CLOCK_THREAD_CPUTIME_ID`)**, **wall time (`CLOCK_MONOTONIC`)**, and **GPU queue execution time (`submit → on_work_done` and standalone Metal `GPUStartTime/GPUEndTime`)** are recorded separately and **never summed as serial durations**.
- **Memory:** `phys_footprint` and `RSS` are recorded separately via `task_vm_info` / macOS `footprint -j` across the full process tree (including WebKit/Chrome/Firefox child processes). Missing measurements are recorded as `null`, never `0`.
- **Instrumentation overhead:** Measured separately by comparing `HOKKA_TRACE_RENDER=0` vs `HOKKA_TRACE_RENDER=1`.

## 4. Scroll Workload Matrix (W01–W13)
Fixed before inspecting results; no workload is discarded if Hokka loses:
- `W01` Long static text document (`8000+ px`)
- `W02` Image-heavy article with verified local lazy-loaded PNGs
- `W03` Deep nested-opacity scrollable composition (pure rect/group, GPU-eligible)
- `W04` Sticky navigation + fixed overlays over scrolling cards
- `W05` Occluded content revealed by scrolling (60+ occluded rects/band, GPU-eligible)
- `W06` Fast alternating-direction scroll over multi-band opacity stacks (GPU-eligible)
- `W07` Subpixel scroll (`13.37 px/tick`) + rounded-rect / transformed geometry (GPU-eligible)
- `W08` Active scroll + `rAF` dynamic opacity animation (`HOKKA_JS=1`)
- `W09` Active scroll + periodic DOM mutations (`HOKKA_JS=1`)
- `W10` Adversarial cache-thrashing workload (1200+ overlapping translucent rects, GPU-eligible)
- `W11` Flat, non-reducible document (zero algebraic opportunity, GPU-eligible)
- `W12` Independently authored realistic web page (layout, typography, cards, images, tables)
- `W13` Pinned real-world website snapshot (`wikipedia_tr_anasayfa.html`)

## 5. Cross-Browser Protocol & Automatic Correctness Gate (Phase 6)
- Real native macOS apps: Safari/WebKit, Google Chrome, Mozilla Firefox, `Hokka.app`.
- Identical local HTTP server HTML/CSS/JS/assets, identical starting scroll `y=0`, controlled programmatic scroll trajectory AND native `CGEvent` wheel scroll trajectory (reported separately), normal browser sandboxing untouched.
- **Automatic Correctness Gate:** (1) non-blank rendered screenshot (variance > threshold), (2) expected document geometry & scroll offset progression verified, (3) resource load completeness verified, (4) checkpoint screenshot similarity check (SSIM/MAD within preregistered tolerance, flagging architectural text/layout differences honestly). Any failed gate invalidates the corresponding performance claim.
