# Memory-vs-Latency Pareto Analysis (`rendering-004`)

Raw data: `research/rendering-004/benchmarks/results/phase8_pareto.json`, `phase4_60s_stability.json`.  
Charts: [memory_latency_pareto.svg](charts/memory_latency_pareto.svg), [footprint_vs_time.svg](charts/footprint_vs_time.svg).

## 1. Bounded Spatial Band Cache Sweep (`0 KiB` – `512 KiB`, `N = 3` per point)
All cache budgets strictly enforce `[M:I1]`, `[M:I3]`, `[M:I5]`, `[M:I9]` (bounded bytes, LRU eviction, zero pixel-surface retention).

| Workload | Budget | p95 Frame (ms) | Median CPU (µs) | Cache Hits | Misses | Evictions | Cache Used (B) | Peak FP (MiB) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| **W03** (deep opacity) | **0 KiB** (stateless C) | **7.75** | **366** | 0 | 0 | 0 | **0** | 317.6 |
| | 4 KiB | 7.73 | 422 | 574 | 7 | 4 | 3,816 | 317.3 |
| | 16 KiB | 7.91 | 400 | 571 | 7 | 0 | 13,896 | 317.3 |
| | 64 KiB | 7.92 | 408 | 592 | 5 | 0 | 13,896 | 317.1 |
| | 256 KiB | 7.96 | 402 | 590 | 7 | 0 | 13,896 | 317.7 |
| | 512 KiB | 7.74 | 390 | 578 | 7 | 0 | 13,896 | 317.1 |
| **W05** (occluded) | **0 KiB** (stateless C) | **7.51** | **335** | 0 | 0 | 0 | **0** | 317.6 |
| | 4 KiB | 7.61 | 393 | 758 | 10 | 0 | 3,456 | 316.7 |
| | 16 KiB | 8.01 | 390 | 759 | 8 | 0 | 3,456 | 317.8 |
| | 64 KiB | 7.79 | 373 | 748 | 9 | 0 | 3,456 | 317.4 |
| **W10** (thrash) | **0 KiB** (stateless C) | **8.73** | **454** | 0 | 0 | 0 | **0** | 316.5 |
| | 4 KiB (thrashing!) | 12.15 | 487 | **0** | **338** | **337** | 2,448 | 317.1 |
| | 16 KiB | 9.83 | 498 | 337 | 6 | 2 | 15,480 | 317.1 |
| | **64 KiB** | **8.08** | **442** | 334 | 7 | 0 | 63,072 | 316.9 |
| | 256 KiB | 11.75 | 421 | 333 | 7 | 0 | 100,584 | 318.0 |
| | 512 KiB | 10.24 | 495 | 334 | 7 | 0 | 100,584 | 316.9 |

## 2. Pareto Frontier Findings
1. **Zero-retention stateless AR-SCC (`0 KiB`) sits on or dominates the Pareto frontier** for `W03` and `W05`: it achieves the lowest CPU time (`335–366 µs`), lowest/tied p95 latency (`7.51–7.75 ms`), highest presented frame rate (`160–241` frames/3s vs `144–185` cached), and `0 B` retained cache memory — directly validating `[M:I1]` ("The default state is letting go") and `[M:I9]` ("The scene persists; pixels are disposable").
2. **Under-provisioned caches actively hurt:** At `4 KiB` on `W10`, the band cache thrashes (`0` hits, `337` evictions) and degrades p95 latency from `8.73 ms` to `12.15 ms` (`+39%` worse).
3. **Process footprint is swapchain-bound, not compiler-cache-bound:** Across all budgets (`0–512 KiB`), `Hokka.app` peak `phys_footprint` stays flat at `~317 MiB` during active 120 Hz GPU scrolling and settles cleanly back to `91.7–93.0 MiB` within 5 seconds of idle recovery (60-second stability test, zero memory leak).
