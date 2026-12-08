# Independent Skeptical Review — Experiment 004 (`research/rendering-004`)

**Role:** Independent Skeptical Reviewer (defending Criticisms 1 & 2, separate subagent session `fc762914-b462-49c0-bcce-cebc680387bc`)  
**Scope Audited:** `host/ar_scc.h`, `host/ar_scc.c`, `host/wgpu_present.c`, `macos/wgpu_renderer.m`, `macos/main.m`, `research/rendering-004/formal/ARSC/Scroll.lean`, `research/rendering-004/browser/run_browsers_004.py`, raw JSON results, and Experiment 004 reports.

---

## Executive Verdict: **APPROVED WITH CONDITIONS**

The authors deserve credit for rejecting **H5**, documenting **Config D**'s failure, disclosing `#19` single-process confounding, and acknowledging that `Hokka.app` trails Safari/Chrome/Firefox in active-scroll FPS on `W03`. However, a line-by-line audit of the C/Objective-C implementation, Lean proofs, and raw traces uncovered metric conflations, unwired optimizations, real compiler bugs, and overstated claims that required remediation.

### Defense of the Two Original Criticisms
1. **Criticism 1 (CPU overhead / cache management eliminates GPU savings during scroll):** Partially vindicated — and stronger than initially reported. While stateless compilation (`Config C`) is cheap (`6.7–34.0 µs`), naive band caching (`Config D`) actively regresses every workload (`-6%` to `-25%` FPS) due to full-scene FNV-1a hashing and cross-band op duplication. Once standard viewport culling (`R1`) and Exp 002's `R4` (`Config B`) are separated from Exp 003/004's new algebraic rules (`Config C`), `Config C` beats both `Config B` and baseline CoreGraphics (`cg`) on **0 of 5** Phase 3 workloads.
2. **Criticism 2 (Advantage over mature browsers, especially Safari/WebKit, is negligible):** Strongly supported. On realistic web pages (`W01`, `W12`, `W13`), AR-SCC has **0.0% algebraic reduction** and **100% CoreGraphics fallback**. On compositing-heavy `W03`, `Hokka.app` (`wgpu_ar_scc`) delivers only **51.4 FPS** (slower than Safari's 60 Hz cap and <43% of Chrome/Firefox's 120 Hz). Even the remaining memory advantage (`291–318 MiB` vs Safari `422–492 MiB`) is heavily confounded by Hokka's single-process architecture (`#19`, 1 proc vs Safari's 14 procs), and on `W03` Safari's 95% CI lower bound (`327.0 MiB`) is within `9.4 MiB` (`2.9%`) of Hokka (`317.6 MiB`).

---

## Key Audit Findings & Conditions for Approval

1. **Source Code & Unwired Features:** `Hokka.app` genuinely executes `fs_ar_scc` on Metal via `wgpu-native`, but `plan.mode` (`R6`) and `safe_early_exit` (`R7`) are unwired in `wgpu_present.c`. Two real bugs were found in `host/ar_scc.c`: (a) `R2`/`R4a` left-shifts did not decrement `match_idx` of shifted nested groups; (b) `compute_scene_signature()` omitted `clip_{x,y,w,h}_g`.
2. **CPU/GPU Accounting:** `gpu_exec_us` (`on_work_done`) measures poll-delayed GPU queue residency (`92.5 ms` for a `cg` blit on `W03`), not isolated GPU execution time. On `W06`, `cg` achieved `83.7 FPS` (`251` frames) vs `gpu_arscc`'s `50.3 FPS` (`151` frames) — the initial claim that AR-SCC beat CG on `W06` was **REJECTED**.
3. **Cross-Browser Metric Conflation:** Placing Hokka's synchronous CPU submit time (`benchFrameTimesMs`, omitting stalled ticks) in the same columns as Safari/Chrome/Firefox inter-frame `rAF` intervals was **REJECTED**. Effective inter-frame interval (`5000 / frames`) must be reported separately (`19.46 ms` for Hokka on `W03`). Whole-desktop `screencapture -x` `stddev > 2.0` on `run == 0` only is a weak non-blank screen check, not a per-window pixel-diff gate.
4. **Lean Scope & Counterexample Fix:** `reduceScroll` formalizes literal folding (`R5`), not `R1–R4` or band caching; `fixed_overlay_not_equivariant` had a `dx=0` vs `dx=2` vector mismatch.
5. **Statistical Uncertainty:** Several Phase 3 95% CIs overlap (`W03`, `W06`, `W11`), Safari's `W03` peak footprint CI is wide (`[327.0, 509.2] MiB`), and `N=3` sub-experiments (overhead, Pareto) lack formal 95% CIs.

---

## Author Remediation Log (All 5 Conditions Satisfied)

- **Condition 1 (Fixed):** Updated `CROSS_BROWSER.md` and `CPU_OVERHEAD.md` to separate Effective Frame Interval (`5000/fr`) from Hokka CPU submit p95, retracted the `W06` CG-vs-AR-SCC claim, and relabeled `gpu_exec_ms` as poll-delayed GPU queue residency.
- **Condition 2 (Fixed):** Downgraded **H1** in `RESULTS.md` from `Supported` to `Partially supported`, explicitly disclosing `Config C` vs `Config B` + `cg` (0/5 wins over both) and `+2.5%` `W11` p95 regression.
- **Condition 3 (Fixed):** Patched `match_idx` decrement in `host/ar_scc.c` (`R2`/`R4a`), added `clip_{x,y,w,h}_g` to `compute_scene_signature()`, documented unwired `R6`/`R7` in `CPU_OVERHEAD.md`, and rebuilt `Hokka.app` with zero warnings.
- **Condition 4 (Fixed):** Fixed `shiftScroll θ 2 10` in `research/rendering-004/formal/ARSC/Scroll.lean` and explicitly documented `reduceScroll`'s `R5`-only scope in `SCROLL_SEMANTICS.md`.
- **Condition 5 (Fixed):** Downgraded the screenshot check description in `CORRECTNESS.md` to accurately reflect `run == 0` whole-desktop non-blank capture.
