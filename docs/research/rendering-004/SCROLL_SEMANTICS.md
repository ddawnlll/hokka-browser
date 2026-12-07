# Scroll-Dependent Rendering Semantics (`rendering-004`)

Formal model location: `research/rendering-004/formal/ARSC/Scroll.lean` (extending `ARSC.{Core,Compiler,Quantization,VectorAndTree}`).

## 1. Scene Evaluation Model `F(p, θ)`
We model screen-space evaluation at output coordinate `p : Point2` under dependency state `θ : DepState`:
- `θ.scrollX, θ.scrollY : ℝ` — scroll offset
- `θ.vw, θ.vh : ℝ` — viewport dimensions
- `θ.params : Nat → ℝ` — dynamic group opacity / style parameters
- `θ.vpClip : Rect` — viewport clip rectangle
- `θ.resGen : Nat` — resource/DOM mutation generation
- `θ.backdrop : Point2 → ℝ` — underlying backdrop field

## 2. Mathematical Translation vs Actual CSS Scrolling Semantics
Scrolling is **not** universally a pure translation:

| Mechanism | Translation Equivariant? | Modeling in `ARSC/Scroll.lean` |
|---|---|---|
| Document-space geometry (`docSample`, `docClip`) | **Yes** (`ScrollEligible`) | `f (p.1 + θ.scrollX, p.2 + θ.scrollY)` — proved by `scroll_translation_equivariance` |
| `position: fixed` overlays (`fixedSample`) | **No** | `f p` — disproved by `fixed_overlay_not_equivariant` |
| `position: sticky` headers (`stickySample`) | **No** (piecewise clamped) | `f (p.1 + θ.scrollX, max minY (p.2 + θ.scrollY))` — excluded from `ScrollEligible` |
| Viewport-relative clips (`vpClip`) | **No** | `if θ.vpClip.contains p ...` — disproved by `changed_clip_counterexample` |
| Subpixel scrolling & antialiasing | **No** (for pixel-grid caches) | Sharp edge shifted by `0.5 px` changes pixel-center coverage — `subpixel_scroll_counterexample` |
| Newly exposed regions (`VP₂ \ VP₁`) | **Must recompute** | Prior offscreen pruning is unsound once scrolled into view — `newly_visible_content_counterexample` |
| Changed backdrop / DOM mutation / stale swapchain | **Must invalidate** | `changed_backdrop_counterexample`, `stale_swapchain_counterexample` |

## 3. Conditional Theorems Proved
1. **`scroll_translation_equivariance`**: For `ScrollEligible e`, `evalScroll p (shiftScroll θ dx dy) e = evalScroll (translatePt p dx dy) θ e`.
2. **`reduceScroll_sound` & `reduceScroll_equivariant`**: Legal algebraic reductions preserve exact semantics across all `(p, θ)` and commute with scroll translation.
3. **`evalScroll_dep_invariant` & `cached_region_reuse_sound`**: Cached region outputs over `R` may be reused via translation iff `ScrollEligible e` and `DepCompatible θ₁ θ₂` (`params` and `resGen` unchanged).
4. **`invalidation_sound`**: Guarding cache hits on dependency validity guarantees equivalence to fresh evaluation.
5. **`conservative_spatial_pruning`**: Replacing any offscreen sub-expression (identically `identity` on `Viewport θ`) with `.lit identity` is exact on `Viewport θ`.
6. **`newly_exposed_region_exact`**: Partitioning `VP₂` into reused overlap `VP₂ ∩ VP₁` (translated) and newly exposed `VP₂ \ VP₁` (freshly evaluated) equals exact `evalScroll p θ₂ e` on all of `VP₂`.
7. **`monoid_tree_update_sound`**: Updating a single leaf/summary at `path` in `MonoidTree` preserves `treeEval (updateTree t path v) = evalStack (treeLeaves (updateTree t path v))` without re-evaluating unchanged sibling summaries.

## 4. Scope Boundary
Lean proves **semantic soundness within the exact-real model**. Specifically, `reduceScroll` formalizes literal folding (`R5`) and proves it commutes with scroll translation; it does **not** yet formalize `R1–R4` (viewport pruning, `G_0`/`G_1`, opaque occlusion, opacity flattening) or Config D band-clipping end-to-end in C. Lean does **not** prove IEEE-754 floating-point bit-identity, GPU shader throughput, or browser-level latency advantage.
