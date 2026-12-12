# Experiment 008 — Consolidated Results & Preregistered Verdicts (`RESULTS.md`)

**Title:** The Algebra of Damage — Formally Verified Incremental Rendering Under Bounded Resource Costs  
**Pinned Baseline SHA:** `d541c3c233ca939c8fe0342a0a5f201ca0e4d52b` (`main`, branch `research/rendering-008`)  
**Hardware:** Apple M3 Pro (`Mac15,6`, 18 GiB RAM), macOS 26.1 (`25B78`, `arm64`), 120 Hz ProMotion XDR display.

---

## 1. Executive Answer

**Yes — with clear, empirically bounded limits.** Formally justified conservative damage propagation eliminates **96.9%–97.0%** of repainted pixels on 60-second active web scroll traces, reduces live `Hokka.app` rendering critical-path latency by **36.5%–96.3%** across 10 of 11 low/moderate-damage real-web and interactive workloads, reduces WebGPU Metal AR-SCC GPU execution time by **86.7% (`58.4 ms → 7.76 ms`)**, and cuts Apple Silicon hardware process energy (`ri_energy_nj`) by **50.1%–86.4%** across real-web and interactive traces (including **`-67.3%` to `-79.6%`** over 60 seconds of continuous 120 Hz scrolling) — all within **`56.3 KiB`** of fixed metadata, **zero per-frame heap allocations**, a single reused viewport backing surface (adding `+12.1–15.3 MiB` resident `peak_fp_mb` when faulted on Metal UMA, with zero multi-tile growth), and **zero byte mismatches across `14,126` differential transitions**.

Crucially, Experiment 008 also proves **where damage propagation does NOT win**:
- Unconditional partial redraw becomes **slower** than full repaint above **`q* ≈ 0.40–0.64`** (depending on cache warmth, due to strided partial staging + clipped CG setup), requiring a conservative `q = 0.40` fallback threshold.
- Global layout reflows (`F12_rapid_layout_mut`) add **`+9.4%`** wall overhead (`1.65 → 1.81 ms`), and fullscreen animations (`F13`) add **`+4.1%`**.
- On two large text-heavy documents (`F01_wikipedia_tr` `122 µs`, `F06_long_scroll_doc` `173 µs`), per-scroll UTF-8 text hashing exceeds the `100 µs` damage-analysis p95 target until Goose exposes a monotonic `scene_revision` counter.
- Native Windows and Linux validation remain **BLOCKED** pending execution on those operating systems.

---

## 2. Preregistered Hypothesis & Acceptance Verdicts

| ID | Preregistered Hypothesis / Target | Verdict | Measured Evidence |
|---|---|---|---|
| **H1** | Lean 4 soundness (`0 sorry`/custom axioms) + `0` byte mismatches over $\ge 10{,}000$ randomized transitions & WPT reftests. | **SUPPORTED** | **29/29** Lean 4.19.0 declarations kernel-verified (including non-associative `RGBA8` witness & all 8 unsafe-rule counterexamples, zero `sorryAx`). **`0 / 14,126`** byte mismatches (`12,000` randomized chains + `2,000` adversarial chains under ASan/UBSan + `126` live Hokka Core & upstream WPT CSS reftest steps including highlight & subpixel checks; `5/5` negative oracle caught). |
| **H2** | Analysis p95 `< 100 µs`, metadata `≤ 64 KiB`, `0` allocs, simplest representation wins. | **PARTIALLY SUPPORTED** | Metadata = **`57,648 B` (`56.3 KiB ≤ 64 KiB`, `_Static_assert`)**, `0` heap allocs, 16-rect list (`280 B`) beat single BBox and coarse bitset (bitset removed). Analysis p95 `< 100 µs` on **12 / 14** workloads (`2–91 µs`), but **exceeded `100 µs` on 2 large text documents** (`F01` `122 µs`, `F06` `173 µs`). |
| **H3** | `≥ 20%` lower rendering critical-path cost on low-damage workloads; `< 5%` regression on full-damage (`q=1.0`). | **SUPPORTED** *(with reflow caveat)* | **10 / 11** low/moderate-damage workloads achieved **`-36.5%` to `-96.3%`** wall latency reduction (`F01 -84.7%`, `F03 -94.1%`, `F04 -36.5%`, `F05 -77.0%`, `F06 -57.5%`, `F07 -84.0%`, `F08 -79.0%`, `F09 -38.4%`, `F10 -96.3%`, `F11 -93.2%`; only `F02` docs scroll was `-7.7%` wall / `-74.1%` energy). Full-damage `F13` regressed **`+4.1%` (`< 5%`)**, `F15` CG regressed **`+0.09%`**. Global layout reflow `F12` regressed `+9.4%`. |
| **H4** | Independent contribution in 2×2 `{Full, Damage} × {AR-SCC off, on}` + wins on text/image web pages where AR-SCC has 0% eligibility. | **SUPPORTED** | On `F10` WebGPU Metal: Damage alone cuts GPU time `-86.5%` (`58.4 → 7.86 ms`), Damage + AR-SCC achieves lowest GPU time (`7.76 ms`, `-86.7%`) and lowest energy (`221.1 mJ`, `-33.1%`). On text-heavy `F05_chat_app` (0% AR-SCC eligibility), Damage cuts wall latency `-75.3%` (`2.13 → 0.53 ms`) and energy `-80.1%`. |
| **H5** | Bounded memory across 60s scroll & recovery, measurable hardware energy reduction, zero idle GPU submissions. | **SUPPORTED** *(macOS; Win/Linux BLOCKED; Safari rAF BLOCKED)* | 60s scroll energy dropped **`-79.6%`** (`97.85 → 19.96 J` on `F06`) and **`-67.3%`** (`55.94 → 18.31 J` on `F01`); repainted pixels dropped **`-96.9%` / `-97.0%`**; settled `phys_footprint` remained flat (`118.80 → 119.31 MiB` across 3 recovery cycles); **`0` idle GPU submissions** verified across every run. |

---

## 3. Complementary Roles of Experiments 002–004 and Experiment 008

- **The Algebra of Pixels (Exp 002–004):** Reduces per-pixel compositing work on eligible opacity/compositing scenes, but has `0%` applicability on text/image web pages.
- **The Algebra of Damage (Exp 008):** Reduces the number of pixels evaluated on **both** compositing scenes (`-86.7%` WebGPU Metal time) **and** text/image real-web pages (`-36.5%` to `-94.1%` latency, `-50.1%` to `-86.4%` hardware energy), using `56.3 KiB` of fixed metadata and one bounded retained viewport surface.

---

## 4. Artifact Index

- Preregistration & Protocol: [HYPOTHESES.md](HYPOTHESES.md), [PROTOCOL.md](PROTOCOL.md)
- Formal Semantics & Lean Proof Audit: [DAMAGE_SEMANTICS.md](DAMAGE_SEMANTICS.md), [PROOF_AUDIT.md](PROOF_AUDIT.md)
- Representation & Integration: [DAMAGE_REPRESENTATION.md](DAMAGE_REPRESENTATION.md), [BACKEND_INTEGRATION.md](BACKEND_INTEGRATION.md)
- Correctness & Economics: [DIFFERENTIAL_TESTS.md](DIFFERENTIAL_TESTS.md), [DAMAGE_ECONOMICS.md](DAMAGE_ECONOMICS.md), [ALGEBRA_ABLATION.md](ALGEBRA_ABLATION.md)
- Real-Web, Energy & Limitations: [REAL_WEB_RESULTS.md](REAL_WEB_RESULTS.md), [ENERGY.md](ENERGY.md), [NEGATIVE_RESULTS.md](NEGATIVE_RESULTS.md), [LIMITATIONS.md](LIMITATIONS.md)
- Verification & Reproducibility: [INDEPENDENT_REVIEW.md](INDEPENDENT_REVIEW.md), [REPRODUCE.md](REPRODUCE.md)
- Evidence Charts: `docs/research/rendering-008/charts/*.svg` (7 charts)
