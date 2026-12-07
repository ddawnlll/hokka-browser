# Lean 4 Proof & Axiom Audit (`rendering-004`)

- **Toolchain:** `leanprover/lean4:v4.19.0` (`Lean 4.19.0`, `Mathlib v4.19.0`)
- **Project:** `research/rendering-004/formal/` (`ARSC.{Core,Compiler,Quantization,VectorAndTree,Scroll}`, `Audit.lean`, `check.sh`)
- **Audit Log:** `research/rendering-004/formal/proof-audit.txt`
- **Result:** **38 / 38 declarations kernel-verified** (`Build completed successfully.`), zero `sorry`, zero `admit`, zero `sorryAx`, zero custom axioms. Every theorem depends solely on standard Lean 4 axioms `[propext, Classical.choice, Quot.sound]`.

## Experiment 004 New Declarations (`ARSC/Scroll.lean`, 15 declarations)
1. `ARSC.scroll_translation_equivariance` — `[propext, Classical.choice, Quot.sound]`
2. `ARSC.reduceScroll_sound` — `[propext, Classical.choice, Quot.sound]`
3. `ARSC.reduceScroll_equivariant` — `[propext, Classical.choice, Quot.sound]`
4. `ARSC.evalScroll_dep_invariant` — `[propext, Classical.choice, Quot.sound]`
5. `ARSC.cached_region_reuse_sound` — `[propext, Classical.choice, Quot.sound]`
6. `ARSC.invalidation_sound` — `[propext, Classical.choice, Quot.sound]`
7. `ARSC.conservative_spatial_pruning` — `[propext, Classical.choice, Quot.sound]`
8. `ARSC.newly_exposed_region_exact` — `[propext, Classical.choice, Quot.sound]`
9. `ARSC.monoid_tree_update_sound` — `[propext, Classical.choice, Quot.sound]`
10. `ARSC.subpixel_scroll_counterexample` — `[propext, Classical.choice, Quot.sound]`
11. `ARSC.changed_clip_counterexample` — `[propext, Classical.choice, Quot.sound]`
12. `ARSC.newly_visible_content_counterexample` — `[propext, Classical.choice, Quot.sound]`
13. `ARSC.fixed_overlay_not_equivariant` — `[propext, Classical.choice, Quot.sound]`
14. `ARSC.changed_backdrop_counterexample` — `[propext, Classical.choice, Quot.sound]`
15. `ARSC.stale_swapchain_counterexample` — `[propext, Classical.choice, Quot.sound]`

*(Plus all 23 carried-forward declarations from Experiment 003 in `ARSC.{Core,Compiler,Quantization,VectorAndTree}`.)*

## Scope Reminder
Formal verification proves semantic correctness within the exact-real model (`ℝ`) for the modeled fragment (`reduceScroll` models literal folding `R5`, not `R1–R4` or band-clipping in C). It does not establish floating-point bit-identity, GPU throughput, or browser-level performance.
