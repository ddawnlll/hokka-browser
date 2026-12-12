# Lean 4 Proof & Axiom Audit (`rendering-008`)

- **Toolchain:** `leanprover/lean4:v4.19.0` (matching `research/rendering-004/formal/lean-toolchain`; zero external Mathlib dependency for sub-2-second offline kernel verification).
- **Project:** `research/rendering-008/formal/` (`Damage.{Core,Integer,Propagation,Counterexamples}`, `Audit.lean`, `check.sh`).
- **Audit Log:** `research/rendering-008/formal/proof-audit.txt`.
- **Result:** **29 / 29 declarations kernel-verified** (`Build completed successfully.`), **0 `sorry`**, **0 `admit`**, **0 `sorryAx`**, **0 custom axioms**. Every declaration depends solely on empty axioms `[]` or standard Lean 4 axioms `[propext, Classical.choice, Quot.sound]`.

---

## 1. Verified Declarations & Axiom Footprint

### Core Damage Semantics (`Damage/Core.lean`)
1. `HokkaDamage.damage_sound` — `[propext, Classical.choice, Quot.sound]`
2. `HokkaDamage.incremental_exact` — `[propext, Classical.choice, Quot.sound]`
3. `HokkaDamage.damage_monotone` — `[]` (axiom-free)
4. `HokkaDamage.full_repaint_sound` — `[]` (axiom-free)
5. `HokkaDamage.damage_union_sound` — `[propext, Classical.choice, Quot.sound]`
6. `HokkaDamage.pointwise_propagation` — `[propext, Classical.choice, Quot.sound]`
7. `HokkaDamage.cache_generation_sound` — `[]` (axiom-free)

### Concrete Integer Lattice & Non-Associative Rounded RGBA8 (`Damage/Integer.lean`)
8. `HokkaDamage.rect_union_contains` — `[propext, Classical.choice, Quot.sound]`
9. `HokkaDamage.rect_inter_iff` — `[propext, Classical.choice, Quot.sound]`
10. `HokkaDamage.rect_dilate_contains` — `[propext, Classical.choice, Quot.sound]`
11. `HokkaDamage.rgba8_over_not_associative` — `[]` (axiom-free concrete witness)
12. `HokkaDamage.evalPaintOrder_congr` — `[]` (axiom-free)

### Damage Propagation & Scroll Reuse (`Damage/Propagation.lean`)
13. `HokkaDamage.move_damage_sound` — `[propext, Classical.choice, Quot.sound]`
14. `HokkaDamage.insert_damage_sound` — `[propext, Classical.choice, Quot.sound]`
15. `HokkaDamage.delete_damage_sound` — `[propext, Classical.choice, Quot.sound]`
16. `HokkaDamage.zorder_swap_damage_sound` — `[propext, Classical.choice, Quot.sound]`
17. `HokkaDamage.clip_change_damage_sound` — `[propext, Classical.choice, Quot.sound]`
18. `HokkaDamage.local_filter_propagation` — `[propext, Classical.choice, Quot.sound]`
19. `HokkaDamage.backdrop_propagation_sound` — `[propext, Classical.choice, Quot.sound]`
20. `HokkaDamage.scroll_reuse_sound` — `[propext]`
21. `HokkaDamage.fixed_overlay_scroll_sound` — `[propext, Classical.choice, Quot.sound]`

### Machine-Checked Counterexamples for Unsafe Rules (`Damage/Counterexamples.lean`)
22. `HokkaDamage.new_bounds_only_counterexample` — `[propext, Quot.sound]`
23. `HokkaDamage.missing_deleted_object_counterexample` — `[propext, Quot.sound]`
24. `HokkaDamage.incorrect_occlusion_counterexample` — `[propext, Quot.sound]`
25. `HokkaDamage.blur_without_expansion_counterexample` — `[propext]`
26. `HokkaDamage.fractional_scroll_counterexample` — `[propext, Quot.sound]`
27. `HokkaDamage.changed_backdrop_counterexample` — `[propext, Classical.choice, Quot.sound]`
28. `HokkaDamage.stale_cached_resource_counterexample` — `[]` (axiom-free)
29. `HokkaDamage.invalid_swapchain_counterexample` — `[]` (axiom-free)

---

## 2. Exactly What IS Proven vs NOT Proven

### Proven
- **Soundness & Exactness without Associativity:** `damage_sound`, `incremental_exact`, `damage_union_sound`, and `pointwise_propagation` hold over arbitrary pixel domains and arbitrary (potentially non-associative) color blending operators.
- **Concrete Non-Associativity Witness:** `rgba8_over_not_associative` proves directly in the Lean kernel that canonical rounded integer Porter-Duff `over` (`(dst * (255 - sa) + 127) / 255`) is **not associative**, justifying why our incremental renderer must evaluate every contributing primitive at damaged pixels strictly in canonical paint order.
- **Concrete Integer Geometry:** Integer half-open rectangle union (`rect_union_contains`), intersection (`rect_inter_iff`), and Chebyshev $L_\infty$ dilation (`rect_dilate_contains`) are proven sound over $\mathbb{Z}^2$.
- **Propagation Rules:** Move/replace (`old ∪ new`), insertion, deletion, adjacent z-order swap (`supp(a) ∩ supp(b)`), clip changes, radius-$k$ local filters (`dilatePred D_in k`), backdrop filters, exact integer scroll reuse over the overlap region (`scroll_reuse_sound`), fixed/sticky overlay double-damaging (`(F - δ) ∪ F`), and generation-gated cache reuse (`cache_generation_sound`).
- **All 8 Unsafe-Rule Counterexamples:** Machine-checked constructive proofs that omitting old bounds, omitting deleted bounds, eliminating damage behind semi-transparent foregrounds, omitting blur radius dilation, treating fractional scroll as integer shift, ignoring backdrop changes, ignoring resource generations, or updating an invalid swapchain all violate exactness.

### Explicitly NOT Proven in Lean
- **C / Objective-C / WGSL implementation equivalence:** The Lean proofs verify the mathematical algebra and discrete integer model; implementation fidelity of the C damage engine and macOS/WebGPU integration is tested empirically via the $\ge 10{,}000$-transition bit-exact differential suite (Phase 008.5), not via a verified C compiler (CompCert/VST).
- **Floating-point & native font rasterizer parity:** Subpixel anti-aliasing differences between CoreText/CoreGraphics and WGSL shaders are outside the discrete integer model; runtime code conservatively snaps bounding boxes outward (`floor` / `ceil` + AA/overhang margin) and falls back to full repaint on fractional scrolls or unsupported features.
- **Performance, memory, or energy claims:** Formal verification proves semantic soundness only; all cost and latency claims come exclusively from measured benchmarks (Phases 008.3, 008.6–008.8).
