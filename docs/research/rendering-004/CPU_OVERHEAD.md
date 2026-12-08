# CPU Overhead & Critical-Path Breakdown (`rendering-004`)

Raw data: `research/rendering-004/benchmarks/results/phase3_cpu_overhead.json`, `instrumentation_overhead.json`, `summary_stats_004.json`.  
Charts: [cpu_gpu_critical_path.svg](charts/cpu_gpu_critical_path.svg), [frame_time_distribution.svg](charts/frame_time_distribution.svg), [compiler_vs_gpu_savings.svg](charts/compiler_vs_gpu_savings.svg).

## 1. Instrumentation Overhead (Measured Separately)
Comparing `HOKKA_TRACE_RENDER=0` vs `1` (`N=3` each, `gpu_arscc`):
- `W03`: `p95 = 8.50 ms` (`trace=0`) vs `7.93 ms` (`trace=1`), `frames = 170.0` vs `170.0` (noise-level difference; zero frame-rate impact).
- `W05`: `p95 = 7.23 ms` (`trace=0`) vs `7.57 ms` (`trace=1`), `frames = 248.0` vs `248.0` (`+0.34 ms` p95, `0` dropped frames).

## 2. Controlled 5-Configuration Comparison (`N = 7` Rotated Launches, 3s Active Scroll)
All four GPU configurations run the **identical** live `Hokka.app` WebGPU/Metal WGSL pipeline (`fs_ar_scc`); CoreGraphics (`cg`) is reported separately so GPU migration is never conflated with algebraic reduction. CPU thread time, wall latency, and async GPU queue completion are reported separately.

| Workload | Config | Out Ops | Compile CPU (µs) | Total CPU (µs) | Poll-Delayed GPU Queue Residency (ms, Async*) | CPU Submit p95 (ms, 95% CI†) | Presented Frames (3s / Eff. FPS) | Peak FP (MiB) |
|---|---|---:|---:|---:|---:|---|---:|---:|
| **W03** (deep opacity) | `cg` (baseline) | — | 0.0 | 94,232.8 | 92.52 | 97.93 [96.57–98.14] | 32 (10.7 FPS) | 312.0 |
| | `A: gpu_raw` | 504 | 11.9 | 669.8 | 63.86 | 9.72 [8.44–12.65] | 90 (30.0 FPS) | 316.9 |
| | `B: gpu_scc` | 16 | 8.5 | 432.8 | 34.01 | 8.07 [7.83–8.94] | 162 (54.0 FPS) | 316.8 |
| | `C: gpu_arscc` | 16 | 9.0 | 453.0 | 34.03 | 8.55 [7.97–8.70] | 160 (53.3 FPS) | 316.9 |
| | `D: cached` | 32 | 15.2 | 611.2 | 38.27 | 7.60 [7.52–9.10] | 144 (48.0 FPS) | 317.2 |
| **W05** (occluded) | `cg` (baseline) | — | 0.0 | 5,361.8 | 4.52 | 7.03 [6.57–8.33] | 358 (119.3 FPS) | 286.2 |
| | `A: gpu_raw` | 744 | 187.9 | 818.1 | 161.45 | 8.59 [7.54–9.84] | 38 (12.7 FPS) | 317.0 |
| | `B: gpu_scc` | 93 | 16.1 | 655.4 | 67.72 | 9.99 [9.09–11.70] | 86 (28.7 FPS) | 317.2 |
| | `C: gpu_arscc` | **3** | **18.1** | **447.4** | **21.54** | **7.57 [7.30–7.72]** | **241 (80.3 FPS)** | 316.6 |
| | `D: cached` | 7 | 16.0 | 454.0 | 29.44 | 7.83 [7.56–7.98] | 185 (61.7 FPS) | 316.7 |
| **W06** (alternating) | `cg` (baseline) | — | 0.0 | 11,774.2 | 11.48 | 12.76 [12.40–12.80] | 251 (83.7 FPS) | 274.1 |
| | `A: gpu_raw` | 288 | 7.9 | 496.7 | 68.14 | 9.18 [7.68–11.44] | 85 (28.3 FPS) | 316.6 |
| | `B: gpu_scc` | 24 | 6.8 | 444.6 | 35.96 | 7.55 [7.42–7.97] | 151 (50.3 FPS) | 316.4 |
| | `C: gpu_arscc` | 24 | 6.7 | 402.6 | 35.88 | 7.77 [7.60–8.36] | 151 (50.3 FPS) | 316.6 |
| | `D: cached` | 45 | 10.7 | 509.1 | 42.99 | 7.82 [7.55–8.01] | 130 (43.3 FPS) | 316.6 |
| **W10** (thrash) | `cg` (baseline) | — | 0.0 | 2,350.1 | 4.86 | 8.05 [4.50–8.30] | 357 (119.0 FPS) | 289.6 |
| | `A: gpu_raw` | 1200 | 580.2 | 1,115.7 | 257.45 | 10.46 [8.69–17.36] | 25 (8.3 FPS) | 317.8 |
| | `B: gpu_scc` | 98 | 18.6 | 488.0 | 67.61 | 8.02 [7.85–9.89] | 86 (28.7 FPS) | 316.7 |
| | `C: gpu_arscc` | 98 | 34.0 | 493.0 | 67.62 | 8.18 [7.63–8.61] | 86 (28.7 FPS) | 316.9 |
| | `D: cached` | 160 | 27.5 | 504.5 | 71.56 | 9.40 [9.08–10.41] | 81 (27.0 FPS) | 317.9 |
| **W11** (flat) | `cg` (baseline) | — | 0.0 | 2,058.7 | 4.92 | 4.35 [3.29–8.56] | 359 (119.7 FPS) | 292.5 |
| | `A: gpu_raw` | 240 | 28.8 | 601.8 | 78.81 | 8.95 [8.11–9.19] | 74 (24.7 FPS) | 316.0 |
| | `B: gpu_scc` | 28 | 6.9 | 469.9 | 40.21 | 8.34 [8.19–9.33] | 138 (46.0 FPS) | 316.1 |
| | `C: gpu_arscc` | 28 | 8.2 | 433.2 | 40.63 | 9.17 [8.33–9.52] | 137 (45.7 FPS) | 316.7 |
| | `D: cached` | 44 | 10.8 | 525.9 | 56.72 | 7.55 [7.32–7.86] | 102 (34.0 FPS) | 317.2 |

## 3. Key Findings & Break-Even Analysis
*Notes on measurement definitions:* `Poll-Delayed GPU Queue Residency` (`on_work_done`) measures wall time from `wgpuQueueSubmit` until `hokka_wgpu_poll()` fires on a subsequent frame (e.g., `92.5 ms` on `W03 cg` reflects 1-frame CPU rasterization delay before polling, not a 92.5 ms GPU blit). `CPU Submit p95` (`benchFrameTimesMs`) measures synchronous `hokka_renderer_draw_at` duration on non-stalled frames; **actual scroll smoothness is governed by `Presented Frames / Eff. FPS`**.

1. **Stateless AR-SCC (`Config C`) CPU cost is negligible (`6.7–34.0 µs`), but only beats `Config B` (`gpu_scc`) on `W05`:** Compiling per frame from Scene IR uses less CPU than `gpu_raw` (`Config A`) on `W05` (`18.1 µs` vs `187.9 µs`) and `W10` (`34.0 µs` vs `580.2 µs`), boosting presented frame rate by `1.8×–6.3×` over `Config A`. However, compared against Exp 002's `Config B` (`gpu_scc`), `Config C` matches `Config B` on `W03`/`W06`/`W10`/`W11` (all 95% CIs overlap, with `+2.5%` p95 noise regression on `W11`), and beats `Config B` only on `W05` (`241` vs `86` frames via R3 exact occlusion) — where `cg` still beats both (`358` frames, `119.3 FPS`).
2. **Spatial band caching (`Config D`) loses to stateless `Config C` on every tested workload:** Full-scene FNV-1a dependency hashing + 256 px band splitting duplicates ops crossing band boundaries (`3 → 7` on `W05`, `16 → 32` on `W03`, `98 → 160` on `W10`), **reducing** presented FPS by `6%–25%` (`241 → 185` on `W05`, `137 → 102` on `W11`).
3. **Full-screen fragment loop vs CoreGraphics (`cg`):** CoreGraphics beats `gpu_arscc` in actual presented FPS on **`W05` (`119.3` vs `80.3 FPS`), `W06` (`83.7` vs `50.3 FPS`), `W10` (`119.0` vs `28.7 FPS`), and `W11` (`119.7` vs `45.7 FPS`)**. Only on deeply nested opacity groups (`W03`: `10.7 FPS` CG vs `53.3 FPS` AR-SCC; `W08`: `17.08 ms` CG vs `7.52 ms` AR-SCC) does the current live WGSL fragment loop beat CoreGraphics. Note also that `plan.mode` (`R6`) and `safe_early_exit` (`R7`) are currently unwired in `wgpu_present.c`.
