# The Algebra of Pixels

Reducing the work of web rendering, and proving which computations can be removed.

Hokka Engineering · December 7, 2026 · Research draft

While investigating Hokka’s memory use, we found that a short scrolling test could nearly triple the browser’s physical footprint. We wanted to know how much of this cost came from representing intermediate images, and how much of the computation could be simplified before it reached the GPU.

Across three experiments we implemented a fused compositor, added algebraic reductions, and used Lean 4 to check selected transformations. In a deliberately reducible depth-16 fixture, GPU execution time fell from 11.32 to 4.91 ms. But the same approach sometimes lost to other execution paths, and our first parametric prototype consumed another 125 MiB of coefficient textures.

This post describes the techniques, the evidence for them, and the gaps between the formal model and a production browser.

## Why reduce compositing?

An almost empty Hokka window used roughly 101 MiB of physical footprint in our first investigation. A short active scrolling test approached 290 MiB. The document was small; the rendering and presentation resources surrounding it were not. [[1]](https://github.com/ddawnlll/hokka-browser/pull/114)

At 2560 × 1600, one RGBA32Float surface has a logical size of 62.5 MiB. This is before alignment, driver resources or presentation buffers. Some CSS effects require intermediate results, but not every intermediate result must exist as a full texture.

Experiment 002 explored a Spatial Compositing Compiler (SCC). For suitable source-over and isolated opacity groups, it keeps intermediate values within a pixel-local GPU program rather than writing a sequence of surfaces.

#### Two ways to evaluate a compositing expression

Illustration: Multipass materializes three intermediate surfaces; fused evaluation keeps eligible values local and writes the final output.

**Figure 1.** Illustration of the execution model. Actual renderers may reuse surfaces, merge passes, or retain cached outputs; fusion is not required for every scene.

#### Memory attributed to the experimental renderer

| Workload | Method | Value (MiB) |
| --- | --- | --- |
| Depth 8 | Reference multipass | 595.3 |
| Depth 8 | Fused SCC | 281.1 |
| Depth 16 | Reference multipass | 808.5 |
| Depth 16 | Fused SCC | 281.0 |

**Figure 2.** Physical-footprint deltas, not total browser memory. 2560 × 1600, RGBA32Float, Apple M3 Pro, battery / Low Power Mode on. Depth 16: 527.5 MiB lower delta against the specific multipass reference; logical scratch allocation fell from 551.39 MiB to zero. This is not a universal memory advantage over optimized resource-reusing or tile-local renderers. Source: [Experiment 002 — Pixels as Programs](https://github.com/ddawnlll/hokka-browser/pull/122).

The same approach can lose on smaller surfaces. Our AC-power reproduction found that the optimized multipass baseline took 0.4151 ms for a 1280 × 800 RGBA8 scene, while fused compute took 0.9867 ms. We have not measured hardware counters to establish the cause. Fusion is a choice, not a requirement. [[5]](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/EXPERIMENT_002_COMPARISON.md)

#### A smaller output format reverses the result

| Workload | Method | Value (ms) |
| --- | --- | --- |
| 1280 × 800 · RGBA8 · depth 8 | Optimized multipass | 0.4151 |
| 1280 × 800 · RGBA8 · depth 8 | Fused compute | 0.9867 |

**Figure 3.** Median GPU time in the AC-power reproduction of Experiment 002. Optimized multipass is 2.38× faster. The cache explanation is a hypothesis; GPU counters were not collected. [Source and reproduction](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/EXPERIMENT_002_COMPARISON.md).

## Compositing as algebra

Our next step was to stop treating compositing solely as a stream of draw calls. A premultiplied source-over layer can be represented by an affine transfer *L* = (*c*, τ), where *c* is premultiplied color and τ = 1 − α is transmittance. Its effect on the backdrop *x* is:

T_L(x) = c + τx

For A in front of B, the composed transfer is

A ∘ B = (c_A + τ_A c_B, τ_A τ_B)

It is associative, with identity (0, 1), but not commutative. Paint order is preserved. When τ_A = 0, the opaque foreground absorbs the contribution of everything behind it. The mathematics follows established Porter–Duff compositing, not a new blending law. [[18]](https://doi.org/10.1145/800031.808606) [[19]](https://www.w3.org/TR/compositing-1/)

For an isolated group, opacity *a* is applied after its children are composited:

G_a(c, τ) = (ac, 1 − a(1 − τ))

G_a(G_b(X)) = G_(ab)(X)

This lets us collapse certain nested operations. It does not let us distribute opacity across arbitrary overlapping children. The compiler must establish the conditions for a transformation before applying it.

#### Why group opacity cannot always be flattened

Illustration: Two overlapping black rectangles at 50 percent group opacity remain equally dark in the intersection; applying 50 percent to each rectangle makes the intersection 75 percent black.

**Figure 4.** Overlapping children produce a darker intersection when opacity is incorrectly distributed. This is a counterexample, not a benchmark. Source: [Lean theorem inventory](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/THEOREMS.md).

## Verifying the transformations

Experiment 003 introduces Lean 4 and Mathlib to specify a limited compositing language, a reference optimizer, bytecode evaluation and ordered reduction trees. The recorded Lean 4.19.0 audit lists 23 declarations, with no `sorryAx` or custom domain-specific axioms. [[6]](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/raw/proof-audit.txt) [[7]](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/THEOREMS.md) [[23]](https://lean-lang.org/doc/reference/latest/)

#### What the reference compiler proof establishes

Illustration: Original and reduced expressions are evaluated in the same environment. Lean checks equality of the model outputs.

**Figure 5.** The theorem `reduce_sound` proves equality in the exact model. Finite-precision implementation, layout and coverage are outside this proof.

`composeRGBA_assoc`
:   Associativity over exact arithmetic.

`reduce_sound`
:   Semantic preservation of the reference optimizer.

`exec_compileExpr`
:   Reference bytecode execution equivalence.

`parametric_exact`
:   Single-opacity affine factorization.

`treeEval_eq_evalStack`
:   Ordered tree and sequential evaluation agree.

`certified_early_exit`
:   Monotone quantization interval theorem.

```
theorem compose_assoc (a b c : Transfer) :
    compose (compose a b) c =
    compose a (compose b c) := by
  ext <;> simp [compose] <;> ring
```

These are proofs about the specified mathematical model. They are not proofs of the C/Goose compiler, the Metal shader, floating-point rounding or the entire CSS standard. Spatial pruning and dependency skipping rely on external preconditions; geometric coverage and the production implementation of those checks are not proved end to end.

We also found an incorrect optimization. If a front-to-back pass has remaining transmittance below 1/512, the remaining contribution might appear too small to affect an 8-bit output. Yet 0.4995 plus 0.001 crosses the 127/128 rounding boundary. The shortcut is invalid.

#### The counterexample: a small contribution can change a pixel

Illustration: A normalized value of 0.4995 quantizes to 127; adding 0.001 crosses the boundary at 0.5000, quantizing to 128.

**Figure 6.** The formal counterexample uses a local model of the UNORM8 boundary. The demo uses round-to-nearest on normalized positive values. Source: [Reference quantization proofs](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/research/rendering-003/formal/ARSC/Quantization.lean).

A valid alternative is to bound the final channel between *c* and *c* + τ, for a normalized tail in [0, 1]. If a monotone quantizer Q maps both endpoints to the same code, every intermediate value has that code:

Q(c) = Q(c + τ) ⇒ Q(c + τu) = Q(c),   0 ≤ u ≤ 1

Actual GPU use requires conservative finite-precision bounds, a compatible output color pipeline and valid coverage assumptions. The proof is a safety criterion, not a claim that every shader implements it correctly. [[8]](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/research/rendering-003/formal/ARSC/Quantization.lean) [[16]](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/NUMERICAL_ERROR.md)

## What changed in the GPU experiments

AR-SCC lowers Hokka’s scene into a transient reduced plan. The research runner compares the same underlying fused execution path with algebraic reductions disabled or enabled. The benchmark also includes a fragment-based path labeled tile-local, which uses the reduced plan. [[9]](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/host/ar_scc.c) [[10]](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/research/rendering-003/engine/ar_scc_runner.m) [[11]](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/research/rendering-003/benchmarks/run_benchmarks_003.py)

Apple M3 Pro, 18 GiB; macOS 26.1; AC power, Low Power Mode off; 7 independent launches × 30 frames; RGBA32Float. GPU times are not browser frame times.

#### Reducible groups are cheaper to evaluate

| Workload | Method | Value (ms) |
| --- | --- | --- |
| Depth 8 · reducible | Original SCC | 5.6211 |
| Depth 8 · reducible | AR-SCC | 2.8785 |
| Depth 8 · reducible | Tile-local | 2.8673 |
| Depth 16 · reducible | Original SCC | 11.3226 |
| Depth 16 · reducible | AR-SCC | 4.9148 |
| Depth 16 · reducible | Tile-local | 5.0528 |
| Depth 32 · less reducible | Original SCC | 7.0797 |
| Depth 32 · less reducible | AR-SCC | 7.1804 |
| Depth 32 · less reducible | Tile-local | 6.9566 |

**Figure 7.** Median GPU execution time (lower is better), not end-to-end frame time. Depth 8 and 16 deliberately contain redundant nested groups; depth 32 is a different, less reducible fixture. Original SCC and AR-SCC use the same fused kernel with different reduction flags. Tile-local is the runner’s fragment path, not a claim against every tile-based renderer. Source: [Experiment 003 — raw GPU timing summary](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/raw/bench_003_summary.txt), [Metal benchmark runner](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/research/rendering-003/engine/ar_scc_runner.m), [Benchmark fixture generator](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/research/rendering-003/benchmarks/run_benchmarks_003.py). [Download chart data (CSV)](data/experiment-003-summary.csv).

Depth 16 drops from 96 operations to 64 and from 11.3226 ms to 4.9148 ms: a 2.30× median speedup over unreduced SCC. Depth 32 loses approximately 1.4%, despite having fewer operations. Its spatial work and shader cost still matter.

Timing variability also matters. At depth 16, the median of per-launch p95 values is 8.4687 ms for AR-SCC and 6.2493 ms for the tile-local path. The small median advantage over tile-local does not establish overall superiority. [[4]](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/raw/bench_003_summary.txt)

#### Eliminating hidden work

| Workload | Method | Value (ms) |
| --- | --- | --- |
| 100 hidden rectangles | Original SCC | 5.0000 |
| 100 hidden rectangles | AR-SCC | 0.1341 |
| 100 overlapping rectangles | Original SCC | 4.1416 |
| 100 overlapping rectangles | AR-SCC | 2.7366 |
| 100 overlapping rectangles | Tile-local | 2.5265 |

**Figure 8.** The occlusion fixture intentionally contains 100 identically sized hidden rectangles. Constant folding and occlusion together reduce 101 operations to one; 37.3× is the ratio against unreduced SCC, not against a mature browser’s occlusion implementation. Source: [Experiment 003 — raw GPU timing summary](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/raw/bench_003_summary.txt), [Benchmark fixture generator](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/research/rendering-003/benchmarks/run_benchmarks_003.py).

Crucially, the depth-8 and depth-16 AR-SCC tests report the same physical-footprint delta as original SCC: 305.1 MiB. The occlusion case also stays at 164.2 MiB. The new algebraic pass demonstrated reduced computation, not additional measured memory savings in these configurations.

The runner checks 129 sampled pixels against a CPU evaluator of the generated plan at its initial opacity. That establishes limited backend parity; it cannot by itself detect every incorrect compiler rewrite or prove full-image equivalence across animations. The project also reports 10 local WPT-style tests and 20 seeded differential tests passing, not a full upstream WPT pass. [[10]](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/research/rendering-003/engine/ar_scc_runner.m) [[17]](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/CORRECTNESS.md)

## When only one parameter changes

Suppose the contents of an isolated group are fixed and its opacity *a* is the only changing variable. Let A represent the layers above, G the group, and B the resolved background below. Then

F(a) = cA + τA[acG + (1 − aαG)B]

F(a) = K + aV

with K = cA + τAB and V = τA(cG − αGB). Once K and V are available, the per-pixel expression no longer traverses the original group depth. The mathematical equivalence is checked by Lean. [[7]](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/THEOREMS.md)

#### Parametric evaluation trades memory for GPU time

| Workload | Method | Value (ms) |
| --- | --- | --- |
| GPU time · depth 32 | AR-SCC | 7.0453 |
| GPU time · depth 32 | Parametric | 2.1654 |

| Workload | Method | Value (MiB) |
| --- | --- | --- |
| Physical-footprint delta | AR-SCC | 305.1 |
| Physical-footprint delta | Parametric | 434.2 |

**Figure 9.** The reported 3.25× per-frame timing ratio and GPU-only four-frame break-even are exploratory: only the parametric path varied opacity during timing, and there is no optimized retained-compositing animation baseline in this test. The extra measured physical-footprint delta is 129.1 MiB. Source: [Experiment 003 — raw GPU timing summary](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/raw/bench_003_summary.txt), [Metal benchmark runner](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/research/rendering-003/engine/ar_scc_runner.m), [Benchmark fixture generator](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/research/rendering-003/benchmarks/run_benchmarks_003.py).

Dense K and V textures reintroduce the resource cost that motivated SCC. A compact spatial coefficient representation is our next hypothesis, not a result. We want to represent regions of identical coefficients once, rather than storing identical values at every pixel.

#### The representation we want to investigate

Illustration: Dense coefficient pairs store repeated values at every pixel. A spatial representation might share three pairs across three regions.

**Illustrative payload:** at 2560 × 1600, two RGBA32Float coefficients per pixel cost 125 MiB. If 1,000 distinct region programs could each share one 32-byte pair, those pairs would occupy 31.25 KiB before geometry, lookup and cache costs.

**Figure 10.** Illustrative lower-level payload arithmetic only. Assumes each region is represented by a single pair and excludes geometry, lookup indices, per-region metadata, transitions, caches, the output buffer and driver memory. No sparse implementation or measured saving yet.

## Updating an ordered composition

The associative operation allows an ordered reduction tree. If the intermediate transfers are retained, updating one leaf only requires recomputing its ancestors. The reference tree’s equivalence to sequential composition is checked in Lean. [[7]](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/THEOREMS.md)

#### An ordered reduction tree

Illustration: Eight leaves in an ordered balanced reduction tree; a change to leaf six updates only its three ancestors.

**512 leaves:** 511 sequential combinations versus 9 ancestor recombinations after one leaf update. This is an operation count, not a whole-frame timing.

**Figure 11.** A balanced tree of 512 pointwise operators used nine recombinations for each of 50 randomized leaf updates in the C prototype, with observed FP32 drift below 10⁻⁵. The diagram shows eight leaves for readability. Counts exclude spatial indexing, per-pixel evaluation and storage. Source: [Experiment 003 — raw GPU timing summary](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/raw/bench_003_summary.txt), [Lean theorem inventory](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/THEOREMS.md).

This is an opportunity for sparse updates, not a measured 56.8× rendering speedup. Extending the data structure to arbitrary 2D regions with bounded memory remains unresolved.

## What we know about browser memory

We collected physical-footprint snapshots from Hokka, Safari, Chrome and Firefox on two local HTML fixtures. The results are useful for understanding the current product footprint, but they do not establish equivalent rendering work.

#### Exploratory memory snapshots of four browsers

| Workload | Method | Value (MiB) |
| --- | --- | --- |
| Nested opacity fixture | Hokka | 102.64 |
| Nested opacity fixture | Safari | 244.88 |
| Nested opacity fixture | Chrome | 459.79 |
| Nested opacity fixture | Firefox | 918.65 |
| Scrollable fixture · no active scroll | Hokka | 103.81 |
| Scrollable fixture · no active scroll | Safari | 409.32 |
| Scrollable fixture · no active scroll | Chrome | 481.54 |
| Scrollable fixture · no active scroll | Firefox | 836.70 |

**Figure 12.** Physical footprint medians, seven rotated launches, AC power. Hokka is single-process; Safari, Chrome and Firefox use multiple processes and security boundaries. The harness does not verify equal viewports or visual output, and does not inject an active scroll trajectory. These are snapshots, not a scrolling performance test. Source: [Browser measurement harness](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/research/rendering-003/browser/run_browsers_003.py), [Browser memory report](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/CROSS_BROWSER.md).

Hokka’s experimental Metal kernels are not yet wired to its live window swapchain. The app executes the reduced CPU plan through CoreGraphics, with fallback. Therefore the browser measurements cannot be attributed to GPU AR-SCC. The browser harness also records failed footprint queries as zero, another reason to treat the comparison as exploratory. [[12]](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/research/rendering-003/browser/run_browsers_003.py) [[15]](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/INDEPENDENT_REVIEW.md)

Modern engines have long optimized retained compositing, occlusion and resource reuse. Chromium RenderingNG, Firefox WebRender and Vello’s GPU work are relevant prior art. We claim no first-in-the-world technique. Our research contribution is the integration of explicit compositing semantics, selected Lean proofs and measured execution strategies in Hokka. [[18]](https://doi.org/10.1145/800031.808606) [[19]](https://www.w3.org/TR/compositing-1/) [[20]](https://developer.chrome.com/docs/chromium/renderingng-architecture) [[21]](https://mozillagfx.wordpress.com/2018/11/02/webrender-picture-caching/) [[22]](https://raphlinus.github.io/rust/graphics/gpu/2022/02/24/piet-gpu-clipping.html)

## What remains to be measured

Our strongest result so far is that selected redundant computations can be reduced without changing the exact reference semantics, and that the resulting GPU program can be measurably cheaper. The next question is whether these gains survive in a complete rendering path.

### Reducing GPU work

We measured a 1.95–2.30× median GPU speedup on deliberately reducible depth-8 and depth-16 fixtures. We need to learn how often such reductions occur in realistic pages, using independent held-out workloads and optimized retained baselines.

### Reducing coefficient memory

Spatial sharing may replace dense K/V storage where geometry permits. We have not measured that saving. A useful implementation must account for the index, invalidation, cache and fallback costs.

### Frame pacing and energy

Pointwise tree updates require logarithmically many recombinations, but end-to-end spatial updates remain unmeasured. Fewer intermediate allocations might also reduce traffic or power; hardware counters and energy measurements are required before making either claim.

The adaptive planner is another open task: the reported 3/4 choices are hard-coded in an evaluation script, not predictions from a planner executed against unseen workloads. We should measure actual decisions and their regret under explicit memory and correctness constraints. [[14]](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/research/rendering-003/benchmarks/eval_planner.py)

Before claiming browser-level gains, we need live GPU integration, upstream WPT coverage, complete-image and animated parity checks, equivalent viewports and verified active input trajectories, plus robust process attribution. Numerical soundness must connect exact algebra to finite-precision implementation.

Three experiments have moved us from memory attribution to GPU-local execution, then to a compositing language with formally checked reductions. The remaining challenge is to keep that mathematics compact enough for a real browser.

## References and reproduction

All Hokka measurement and proof links below identify the original research or the pinned Experiment 003 commit `20ea01d`. The figures use reported results; they have not been independently rerun for this article.

1. [Experiment 001 — Rendering Investigation](https://github.com/ddawnlll/hokka-browser/pull/114)
2. [Experiment 002 — Pixels as Programs](https://github.com/ddawnlll/hokka-browser/pull/122)
3. [Experiment 003 — The Algebra of Pixels](https://github.com/ddawnlll/hokka-browser/pull/123)
4. [Experiment 003 — raw GPU timing summary](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/raw/bench_003_summary.txt)
5. [AC-power reproduction of Experiment 002](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/EXPERIMENT_002_COMPARISON.md)
6. [Lean proof and axiom audit (raw)](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/raw/proof-audit.txt)
7. [Lean theorem inventory](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/THEOREMS.md)
8. [Reference quantization proofs](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/research/rendering-003/formal/ARSC/Quantization.lean)
9. [CPU compiler implementation](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/host/ar_scc.c)
10. [Metal benchmark runner](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/research/rendering-003/engine/ar_scc_runner.m)
11. [Benchmark fixture generator](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/research/rendering-003/benchmarks/run_benchmarks_003.py)
12. [Browser measurement harness](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/research/rendering-003/browser/run_browsers_003.py)
13. [Browser memory report](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/CROSS_BROWSER.md)
14. [Planner evaluation script](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/research/rendering-003/benchmarks/eval_planner.py)
15. [Independent review](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/INDEPENDENT_REVIEW.md)
16. [Numerical error analysis](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/NUMERICAL_ERROR.md)
17. [Correctness report](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/CORRECTNESS.md)
18. [Porter & Duff, Compositing Digital Images (1984)](https://doi.org/10.1145/800031.808606)
19. [W3C Compositing and Blending Level 1](https://www.w3.org/TR/compositing-1/)
20. [Chromium RenderingNG architecture](https://developer.chrome.com/docs/chromium/renderingng-architecture)
21. [Mozilla WebRender — Picture Caching](https://mozillagfx.wordpress.com/2018/11/02/webrender-picture-caching/)
22. [piet-gpu / Vello — clipping](https://raphlinus.github.io/rust/graphics/gpu/2022/02/24/piet-gpu-clipping.html)
23. [Lean language reference](https://lean-lang.org/doc/reference/latest/)
24. [Experiment 003 — raw GPU benchmark runs](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/raw/bench_003_runs.json)
