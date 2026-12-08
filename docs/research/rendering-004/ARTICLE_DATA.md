# Experiment 004 — Publication / Article Data Reference (`rendering-004`)

All figures below map 1-to-1 to preserved raw JSON/text artifacts in `research/rendering-004/`:

| Claim / Figure | Exact Verified Value | Raw Source |
|---|---|---|
| Live GPU vertical slice verified | `161/161` `wgpu_ar_scc` frames on `W03`; `238/238` `cg_fallback` (`unsupported_text`) on `welcome.html` | `benchmarks/results/phase3_cpu_overhead.json` |
| Stateless AR-SCC compile CPU (`Config C`) | `6.7–34.0 µs` across `W03, W05, W06, W10, W11` | `benchmarks/results/summary_stats_004.json` |
| `W05` Occluded throughput (`Config C` vs `A` vs `B`) | `241` frames/3s (`80.3 FPS`, `3` ops) vs `38` (`12.7 FPS`, `744` ops) vs `86` (`28.7 FPS`, `93` ops) | `benchmarks/results/summary_stats_004.json` |
| `W03` Deep Opacity (`Config C` vs `CG` vs `A`) | `p95 = 8.55 ms` (`160` fr) vs `CG 97.93 ms` (`32` fr) vs `Raw GPU 9.72 ms` (`90` fr) | `benchmarks/results/summary_stats_004.json` |
| Band cache (`Config D`) penalty vs stateless `C` | `-6%` to `-25%` presented FPS (`W05: 241→185`, `W11: 137→102`) due to cross-band op duplication | `benchmarks/results/summary_stats_004.json` |
| 60-second active scroll recovery (`W03`, `W05`, `W12`) | Peak `290–319 MiB` → Settled `91.7–119.4 MiB` within 5 s (zero leak) | `benchmarks/results/phase4_60s_stability.json` |
| Realistic web algebraic opportunity (`W01, W12, W13, welcome`) | `0.0%` R2–R5 reductions; `71.2%–97.4%` `SCENE_TEXT`; `100%` CG fallback | `benchmarks/results/opportunity_census.json` |
| Cross-browser `W03` (`N=7`, `84/84` gate PASS) | Safari `422.2 MiB` / `300` fr; Chrome `445.9 MiB` / `600` fr; Firefox `942.1 MiB` / `600` fr; Hokka `317.6 MiB` / `257` fr | `browser/results/cross_browser_004.json` |
| Cross-browser `W05` (`N=7`) | Safari `491.7 MiB` / `301` fr; Chrome `418.9 MiB` / `600` fr; Firefox `935.2 MiB` / `598` fr; Hokka `318.0 MiB` / `393` fr | `browser/results/cross_browser_004.json` |
| Cross-browser `W12` (`N=7`) | Safari `423.1 MiB` / `301` fr; Chrome `439.5 MiB` / `600` fr; Firefox `954.8 MiB` / `598` fr; Hokka (`cg_fallback`) `290.7 MiB` / `599` fr | `browser/results/cross_browser_004.json` |
