# Experiment 008 — Preregistered Hypotheses & Decision Criteria (`rendering-008`)

**Status:** Preregistered before primary measurements  
**Pinned Baseline SHA:** `d541c3c233ca939c8fe0342a0a5f201ca0e4d52b` (`main`, branch `research/rendering-008`)  
**Scope:** Strictly within Hokka's rendering engine (Scene IR analysis, portable damage tracking, clipped redraw, scroll reuse, partial texture upload, and AR-SCC interaction). No learned router, no new browser architecture, no tab hibernation system, and no duplicate persistent Scene IR `[M:Y5]`.

---

## 1. Research Question

Can Hokka formally identify and eliminate unnecessary pixel recalculation through sound damage propagation without introducing excessive metadata, unbounded pixel retention, or CPU overhead that erases the rendering win?

- **The Algebra of Pixels** (Experiments 002–004) reduces the computation required to evaluate a pixel.
- **The Algebra of Damage** (Experiment 008) reduces the number of pixels requiring evaluation.

---

## 2. Preregistered Hypotheses

| ID | Statement | Primary Falsification / Rejection Condition |
|---|---|---|
| **H1 (Formal & Bit-Exact Soundness)** | Conservative damage propagation satisfies $D(S, S') \subseteq \hat{D}(S, S')$ in Lean 4 (zero `sorry`/custom axioms) and achieves **0 byte mismatches** across $\ge 10{,}000$ deterministic randomized transitions, adversarial edge cases, repeated multi-frame chains, and applicable WPT reftests against an independent full-frame reference. | Any unexplained byte mismatch on a supported transition or any unverified axiom/proof gap. |
| **H2 (Bounded CPU & Metadata Cost)** | A fixed-capacity minimal damage representation keeps damage analysis **p95 < 100 µs** on reference workloads and metadata **$\le$ 64 KiB** with **0 per-frame heap allocations**, outperforming or matching more complex representations without unbounded retained-surface growth. | Analysis p95 $\ge$ 100 µs on reference workloads, metadata > 64 KiB, or complex representation fails to beat a bounded rectangle list. |
| **H3 (Low-Damage Critical-Path Speedup)** | On representative low-damage workloads (hover, text caret/edit, chat message append, small widget animation, steady integer scroll with overlap reuse), damage-aware incremental rendering reduces rendering critical-path latency by **$\ge 20\%$** ($A + R + U + C < 0.80 \cdot F$) without regressing full-damage workloads materially (**$< 5\%$** regression at $q = 1.0$). | Critical-path reduction < 20% on representative low-damage workloads, or full-damage regression $\ge 5\%$. |
| **H4 (Orthogonality with Algebra of Pixels)** | In the 2×2 ablation (`{Full, Damage} × {AR-SCC off, AR-SCC on}`) on the same backend under strict integer/canonical rounding semantics, damage elimination and algebraic reduction contribute independently on eligible scenes, and damage elimination provides measurable benefit even on text/image-heavy scenes where Experiment 004 found 0% AR-SCC eligibility. | Damage elimination provides no benefit on text/image scenes, or breaks/interferes with AR-SCC correctness or performance on eligible scenes without a clear cost-model guard. |
| **H5 (Real-Web, Memory & Energy Economics)** | On realistic pinned web pages and 60-second active-scroll traces ($\ge 7$ independent runs), incremental rendering reduces repainted pixels and upload bytes, maintains bounded retained-surface memory without unbounded growth across recovery cycles, and achieves measurable energy/CPU-time reduction at equivalent visual quality and presentation rate. | Retained-surface memory erases Hokka's memory advantage, or energy/CPU cost fails to decrease (or regresses) on real-web traces. |

---

## 3. Preregistered Acceptance & Rejection Thresholds

| Metric | Target | Rejection / Simplification Rule |
|---|---|---|
| Differential suite mismatches ($\ge 10{,}000$ transitions) | `0` | Any failure blocks acceptance; fix root cause and rerun affected measurements. |
| Lean 4 proof audit (`sorry`, `admit`, `sorryAx`, custom axioms) | `0` | Only standard axioms (`propext`, `Classical.choice`, `Quot.sound`) allowed. |
| Damage analysis latency (p95, reference workloads) | `< 100 µs` | Reject representations exceeding budget unless clearly amortized. |
| Damage metadata footprint | `≤ 64 KiB` | Fixed-capacity structs; fall back to bounding rect or full viewport on overflow. |
| Retained surface growth (60s scroll + recovery) | `0` unbounded growth | Single viewport-sized backing surface max (zero multi-tile pyramid). Reject if memory cost breaks Hokka's memory constraints. |
| Low-damage critical-path reduction | `≥ 20%` | Report honest negative result if overhead ($A + U + C$) consumes savings. |
| Full-damage ($q = 1.0$) regression | `< 5%` | Must fall back early when $q > q_{\text{break-even}}$. |
| Representation complexity | Simplest winner | If a coarse bitset or complex structure does not materially beat a bounded rectangle list, remove it from the integration path. |

---

## 4. Non-Claims & Negative-Result Commitment

- These targets are research criteria, not promised outcomes.
- Any negative result (e.g., high-fragmentation damage losing to full repaint, swapchain acquisition overhead dominating partial upload on UMA, or fractional scroll forcing full repaint) will be documented prominently in `NEGATIVE_RESULTS.md` and `RESULTS.md`.
- Synthetic benchmarks and real-web benchmarks will be kept strictly separate.
