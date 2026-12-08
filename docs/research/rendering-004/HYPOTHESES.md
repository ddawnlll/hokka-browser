# Experiment 004 — Preregistered Hypotheses (`rendering-004`)

**Preregistered prior to executing Phase 3–8 measurements.**  
**Pinned baseline SHA:** `35a15245e76b14e6864fb561734b402f339ac1b8` (`main`, branch `research/rendering-004`).

## Research Objective

Evaluate two core criticisms of Hokka's algebraic rendering architecture (AR-SCC):
1. During scrolling, newly exposed content, spatial subdivision, compilation, invalidation, and cache management may consume enough CPU cycles to eliminate GPU savings.
2. End-to-end performance advantages over mature browser engines—especially Safari/WebKit on Apple Silicon—may be negligible.

## Practical Effect Size & Uncertainty Criteria

- **Meaningful latency win:** ≥ 10% lower p95 frame latency with non-overlapping 95% bootstrap confidence intervals (or clearly separated IQRs across N ≥ 7 independent launches) and **zero correctness regressions**.
- **Meaningful memory win:** ≥ 20% lower peak physical footprint (`phys_footprint`) at comparable scroll smoothness (no > 5% drop in presented frame rate or > 10% regression in p95 frame latency) and **zero correctness regressions**.
- **Verdict categories:** `Supported`, `Partially supported`, `Rejected`, `Inconclusive`, `Not evaluated`.
- Failure to demonstrate superiority is **not** proof of equivalence; wide uncertainty yields `Inconclusive`.

## Hypotheses

| ID | Statement | Primary Evidence Track | Falsification Condition |
|---|---|---|---|
| **H1** | Additional CPU overhead introduced by AR-SCC does not eliminate the measured GPU advantage on eligible scrollable workloads. | Phase 3 (Configs A/B/C/D on live `Hokka.app` GPU path + standalone Metal breakdown) | Net end-to-end latency of Config C/D fails to beat Config A/B by ≥ 10% p95, or added CPU compile/cache time exceeds eliminated GPU time. |
| **H2** | Algebraic reductions remain beneficial across relevant visibility and scroll changes (continuous, alternating, fast, subpixel, dynamic opacity, DOM mutation). | Phase 4 (W01–W13 scroll matrix across speeds, patterns, cold/warm caches) | Reductions fail to preserve ≥ 10% p95 advantage or cause regressions on active-scroll workloads where eligible ops exist. |
| **H3** | Hokka provides a practically meaningful measured advantage over Safari/WebKit on equivalent-work scrollable workloads. | Phase 6 (Native Safari, Chrome, Firefox, Hokka.app under controlled active scroll + correctness gate) | Hokka fails to achieve ≥ 10% lower p95 latency or ≥ 20% lower peak `phys_footprint` at comparable smoothness vs Safari on correctness-verified runs. |
| **H4** | Memory savings do not require sacrificing scroll smoothness or visual correctness. | Phase 8 (Memory-vs-latency Pareto frontier sweeping bounded cache budgets `0 KiB` – `512 KiB`) | Lowering footprint degrades p95 latency > 10%, drops frames, or fails visual correctness gates. |
| **H5** | Realistic web content contains enough reducible operations to justify the architecture. | Phase 5 (Scene IR census across W01–W13 + existing repo/real-world HTML fixtures) | Realistic/real-world fixtures exhibit negligible reducible ops (< 5% of total ops) or trigger near-100% fallback due to unsupported primitives (text/images). |
