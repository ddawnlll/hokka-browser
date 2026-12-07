# Independent Skeptical Review (`rendering-003`)

This review directly interrogates the 15 skeptical questions in §15 of the Experiment 003 directive.

1. **Do the Lean theorems prove anything useful or merely restate assumptions?**
   - *Assessment:* `compose_assoc`, `opaque_absorbs`, `opacity_nested`, `flatten_overlap_counterexample`, `parametric_exact`, `certified_early_exit`, `half_step_counterexample`, `exec_compileExpr`, and `treeEval_eq_evalStack` are nontrivial algebraic and structural theorems. However, `prune_empty_sample` and `skip_equal_output` are conditional on external geometry/dependency hypotheses (`s i = identity`, `eval s₁ = eval s₂`), which are checked conservatively in C (`ar_scc.c`) rather than proven end-to-end over HTML/CSS layout.
2. **Are theorem preconditions enforced by the compiler?**
   - *Assessment:* Yes for `R2` (`a<=0`/`a>=1`), `R3` (`a>=1 && radius==0 && clip covers`), `R4` (disjointness or single-child nested group), and `R5` (exact same geometry, `radius==0`, same scope).
3. **Do real-number proofs imply floating-point equivalence?**
   - *Assessment:* **No.** Disclosed in `NUMERICAL_ERROR.md` and `LIMITATIONS.md`; IEEE-754 behavior is bounded empirically (`<= 1e-7` in `rgba32Float`, `<= 1e-5` in monoid tree).
4. **Did we preserve CSS compositing semantics?**
   - *Assessment:* Yes within the modeled fragment (`source-over`, isolated `opacity`, rectangular clips, rounded-rect SDF); unsupported features fail closed to `AR_SCC_EXEC_MATERIALIZED`.
5. **Is the reference baseline deliberately weakened?**
   - *Assessment:* **No.** We tested against tight-bounds ping-pong compute, fixed-function hardware-blended renderpass with tight scissor rects, and Apple Silicon TBDR tile-local fragment passes. At `1280×800 d=8 rgba8Unorm`, the baseline beats `compute_fused` by `2.38×`.
6. **Does AR-SCC relocate GPU work to CPU?**
   - *Assessment:* `ar_scc_compile_scene` takes **`8.0–30.6 µs`** on CPU while saving **`2.8–6.4 ms`** on GPU (`>100×` net positive).
7. **Do coefficient representations consume more memory than intermediate surfaces?**
   - *Assessment:* **Yes on `W03_param_d32_2560x1600`:** dense `K` and `V` textures allocate **`125.0 MiB`** (`+129.1 MiB` `phys_footprint`), which is larger than 2 ping-pong `rgba32Float` surfaces (`62.5 MiB`)! It trades memory for `3.25×` per-frame GPU speedup after a 4-frame break-even.
8. **Do incremental trees introduce excessive storage?**
   - *Assessment:* `2 * cap * 16 B` = `16 KiB` for `N=512` scalar/pointwise transfers, negligible on CPU; however, extending per-leaf `Transfer` to arbitrary 2D spatial regions without dense textures remains an open scaling question.
9. **Does the adaptive planner overfit?**
   - *Assessment:* Partially. Its `op_count <= 64` threshold for `TILE_LOCAL` missed `100-rect` (`8.3%` regret), demonstrating it is a simple heuristic, not a tuned oracle.
10. **Is Hokka performing the same work as Chrome/Firefox?**
    - *Assessment:* Only on the supported common subset (`c1_nested_opacity`, `c2_scroll_opacity`); full web pages with unsupported CSS (`backdrop-filter`, complex SVG/WebGL) are excluded.
11. **Are browser memory differences explained by isolation/features?**
    - *Assessment:* **Yes, substantially.** `Hokka.app` is single-process without site isolation or GPU process sandboxing (#19).
12. **Are previous results reproducible?**
    - *Assessment:* Mostly yes, with an important environmental finding: `640×400 d=8` flipped from `0.81×` (Battery/LPM=1) to `2.18×` (AC/LPM=0), while `rgba8Unorm` (`2.38×` multipass win) and `2560×1600` (`2.27×–2.65×` fused win) reproduced cleanly.
13. **Are energy/traffic claims supported?**
    - *Assessment:* Privileged `powermetrics` energy was not measured and is explicitly marked **Not measured**.
14. **Is the contribution novel?**
    - *Assessment:* No first-in-the-world claim is made; Porter–Duff algebra, opacity flattening, and PLS/Vello-style fusion are known. The contribution is their **unified integration with Lean 4 kernel proofs, counterexample-driven safety gates, and honest empirical falsification**.
15. **Are negative results prominently disclosed?**
    - *Assessment:* Yes (`NEGATIVE_RESULTS.md`, `LIMITATIONS.md`, `RESULTS.md`).

**Verdict:** **APPROVED FOR RESEARCH-IN-PROGRESS PR** (no unresolved correctness blockers; live `Hokka.app` Metal swapchain wiring and sparse `K+aV` coefficients remain documented future work).
