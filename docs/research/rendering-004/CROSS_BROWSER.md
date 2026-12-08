# Real Native Cross-Browser Scroll Comparison (`rendering-004`)

Raw data: `research/rendering-004/browser/results/cross_browser_004.json`, `summary_stats_004.json`.  
Screenshots: `research/rendering-004/browser/screenshots/{W03,W05,W12}_{safari,chrome,firefox,hokka}.png`.  
Charts: [cross_browser_latency.svg](charts/cross_browser_latency.svg), [cross_browser_footprint.svg](charts/cross_browser_footprint.svg).

## 1. Test Configuration
- **Machine:** Apple M3 Pro (`Mac15,6`, 18 GiB RAM), macOS 26.1 (`25B78`, `arm64`), AC Power (`lowpowermode = 0`), Liquid Retina XDR (`3024×1964`, 120 Hz ProMotion).
- **Applications:** Native macOS Safari/WebKit, Google Chrome, Mozilla Firefox, and `Hokka.app` (`HOKKA_RENDER_MODE=gpu_arscc`), all with default browser security sandboxing untouched.
- **Design:** `N = 7` independent launches per browser × `3` workloads (`W03`, `W05`, `W12`) in rotated execution order (`84/84` runs passed automatic correctness gate).
- **Scroll Method Disclosure (Reported Separately):**
  - **Safari, Chrome, Firefox:** Programmatic `requestAnimationFrame` + `window.scrollTo` active scroll (5.0 s) over local HTTP server. Note: Safari defaults to 60 Hz `rAF` throttling on macOS (`~17 ms` cadence, `300` frames/5s), whereas Chrome and Firefox run `rAF` at 120 Hz (`~8.33 ms`, `600` frames/5s).
  - **`Hokka.app`:** Native 120 Hz `--scroll-bench 5.0` driving `applyScrollDeltaY` directly through `HokkaCanvasView` and `hokka_renderer_draw_at` (measuring actual `hokka_wgpu_present_*` presentation).

## 2. Quantitative Results (`N = 7` Rotated Launches, Medians & 95% Bootstrap CIs)

> **Metric Separation Notice (per Independent Review):** Safari/Chrome/Firefox `rAF p50/p95` measures **inter-frame presentation interval** (`ts - lastT`). `Hokka.app`'s `benchFrameTimesMs` measures **synchronous CPU submit duration** on non-stalled ticks (omitting ticks throttled by the 2-slot GPU queue). To prevent apples-to-oranges comparison, **Effective Inter-Frame Interval (`5000 ms / Presented Frames`)** is reported in its own column for every browser.

| Workload | Browser | Procs | Eff. Frame Interval (ms, `5000/fr`) | rAF p95 / Hokka CPU Submit p95 (ms, 95% CI) | Presented Frames (5s) | Peak `phys_footprint` (MiB, 95% CI) | Settled FP (MiB) | Peak RSS (MiB) |
|---|---|---:|---:|---|---:|---|---:|---:|
| **W03** (deep opacity) | **Safari/WebKit** | 14 | 16.67 | rAF 17.00 [17.0–18.0] | 300 (60.0 FPS) | 422.2 [327.0–509.2] | 322.9 | 829.0 |
| | **Chrome** | 12 | 8.33 | rAF 9.10 [8.8–9.2] | 600 (120.0 FPS) | 445.9 [445.2–446.6] | 326.2 | 1066.6 |
| | **Firefox** | 10 | 8.33 | rAF 8.34 [8.3–8.5] | 600 (120.0 FPS) | 942.1 [932.8–950.5] | 751.4 | 1680.0 |
| | **Hokka.app** (`wgpu_ar_scc`) | 1 | **19.46** | CPU 8.14 [7.8–12.2] | **257 (51.4 FPS)** | **317.6 [317.0–317.9]** | **92.0** | **124.6** |
| **W05** (occluded) | **Safari/WebKit** | 14 | 16.61 | rAF 18.00 [18.0–18.0] | 301 (60.2 FPS) | 491.7 [403.3–501.6] | 409.4 | 859.0 |
| | **Chrome** | 12 | 8.33 | rAF 9.80 [9.5–10.0] | 600 (120.0 FPS) | 418.9 [417.4–423.4] | 318.6 | 1073.1 |
| | **Firefox** | 10 | 8.36 | rAF 8.46 [8.4–8.9] | 598 (119.6 FPS) | 935.2 [924.7–942.2] | 746.1 | 1692.3 |
| | **Hokka.app** (`wgpu_ar_scc`) | 1 | **12.72** | CPU 7.89 [7.4–8.0] | **393 (78.6 FPS)** | **318.0 [317.7–318.5]** | **92.1** | **125.5** |
| **W12** (realistic web) | **Safari/WebKit** | 14 | 16.61 | rAF 18.00 [18.0–18.0] | 301 (60.2 FPS) | 423.1 [404.2–490.9] | 369.2 | 834.7 |
| | **Chrome** | 12 | 8.33 | rAF 9.80 [9.7–9.9] | 600 (120.0 FPS) | 439.5 [430.2–486.3] | 331.0 | 1060.2 |
| | **Firefox** | 10 | 8.36 | rAF 8.58 [8.4–8.7] | 598 (119.6 FPS) | 954.8 [946.4–969.2] | 745.4 | 1697.7 |
| | **Hokka.app** (`cg_fallback`!) | 1 | **8.35** | CPU 7.93 [4.9–8.4] | **599 (119.8 FPS)** | **290.7 [290.2–297.7]** | **119.5** | **145.7** |

## 3. Honest Interpretation & Architectural Caveats
1. **Smoothness / Frame Throughput:** On `W03` (deep nested opacity), `Hokka.app` (`wgpu_ar_scc`) presents **`257` frames/5s (`51.4 FPS`)** — **slower than Safari (`300`, 60 FPS), Chrome (`600`, 120 FPS), and Firefox (`600`, 120 FPS)**! Why? Because `fs_ar_scc` executes a per-pixel loop over all 16 viewport ops at full Retina `2×` resolution inside one fragment pass (`~34 ms` async GPU queue), whereas WebKit/Blink/Gecko cache rasterized tiles and composite on GPU at 60–120 Hz. On `W05` (occluded), `Hokka.app` reaches `393` frames/5s (`78.6 FPS` — faster than Safari's 60 Hz cap, still behind Chrome/Firefox 120 Hz). On `W12`, Hokka hits `599` frames/5s (`119.8 FPS`), but via **CoreGraphics fallback**, not AR-SCC!
2. **Memory (`phys_footprint`):** Hokka uses **`24.8%–35.3%` lower peak `phys_footprint`** (`290.7–318.0 MiB` vs Safari's `422.2–491.7 MiB`) and **`67.6%–77.5%` lower settled `phys_footprint`** (`92.0–119.5 MiB` vs Safari's `322.9–409.4 MiB`).
3. **Critical Architectural Limitation:** Safari (`14` processes), Chrome (`12`), and Firefox (`10`) pay multi-process site-isolation, GPU-process sandboxing, extensions, and full web-platform memory costs that single-process `Hokka.app` (`#19` open) does not yet pay. **We explicitly do NOT claim algorithmic superiority over WebKit from whole-browser footprint differences.**
