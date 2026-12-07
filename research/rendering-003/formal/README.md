# Hokka — Experiment 003: Algebra of Pixels

**Status: proposed formal specification and proof scripts, not kernel-checked in the authoring environment.** Lean is absent and network DNS was unavailable. Do not call this a verified renderer until the build and audit succeed. No proof placeholders or custom axioms have been deliberately added.

## Reproduce

Use Elan (https://lean-lang.org/install/). The project pins Lean and Mathlib v4.19.0 as a reproducible starting point, not as a claim that this is the latest release. On a networked Mac or Linux machine:

```sh
lake update
lake exe cache get
bash check.sh
```

Commit the generated `lake-manifest.json` with the final reviewed PR. Preserve the exact toolchain version, build logs and `proof-audit.txt`. Review the axioms listed in the audit; normal Lean/mathlib foundations (e.g. propext, Quot.sound, Classical.choice where used) are different from `sorryAx` or project-specific assumed theorems. Check every theorem, not only the aggregate build exit status.

## Mathematical semantics and scope

One premultiplied SDR color channel `c` and shared transmittance `tau` form a transfer `T(x)=c+tau*x`. RGB is the pointwise application to three channels with shared tau; output alpha is `1-tau` for a transparent backdrop. Exact real arithmetic, one fixed compositing color space at a time, normal source-over, isolated group opacity, pointwise samples. No assumption that all CSS compositing uses linear RGB. Geometry, sampling, transforms, clips, image resources, filters, output encoding and framebuffer ownership are external semantics here. The physical validity predicate bounds an SDR channel. This model does not prove a WGSL implementation, CSS conformance, sRGB conversion or floating-point error bounds.

| Rule | Lean declaration / status |
|---|---|
| R1 Spatial pruning | `prune_empty_sample`: conditional on a sample being identity. Bounding/support analyzer not yet verified. |
| R2 Identity and opacity | `identity_left`, `identity_right`, `opacity_zero`, `opacity_one`, `opacity_identity` |
| R3 Exact occlusion | `opaque_absorbs`, `region_occlusion`: conditional on exact zero transmittance |
| R4 Group flattening | `flatten_disjoint`, `region_flatten`, `opacity_nested`; overlapping case disproved by `flatten_overlap_counterexample` |
| R5 Constant folding | `compose_assoc`, `foldOver_sound`, `foldGroup_sound`, `reduce_sound` for the included expression reducer (only constant folding) |
| R6 Execution selection | Open: prove each direct/fused/tile/materialized interpreter refines reference semantics; measure cost selection separately |
| R7 Proven skip | `quantized_interval`, `certified_early_exit`, `skip_equal_output`; dependency analysis, numerical interval implementation and retained-output validity remain open |
| Parametric opacity | `parametric_exact`: fixed above/below/group contents and backdrop, one varying opacity |
| Ordered reduction | `stack_append`: monoid decomposition; balanced update complexity and cache validity not yet formalized |

The `half_step_counterexample` uses rational arithmetic and the local boundary at 0.5 for the 127/128 UNORM8 transition. A residual smaller than half a quantization step can cross that boundary. The safe criterion requires equality of encoded lower and upper bounds, with monotonic encoding and conservative bounds. It must cover every output channel, alpha, color-space conversion and numerical errors in an implementation. Dithering, HDR, cross-channel gamut mapping and nonlinear filters require additional treatment.

## Empirical hypotheses (not Lean theorems)

- H1: Parametric evaluation reduces per-frame execution cost for held-out workloads with stable geometry and one changing opacity; include coefficient construction, storage and amortization.
- H2: Algebraic reduction reduces work without increasing total physical footprint unacceptably; measure compiler time and GPU execution together.
- H3: Spatially shared coefficients beat dense coefficient textures on suitable CSS scenes; include region/index metadata, dynamic transforms, fragmentation and adversarial overlap.
- H4: Cost-based selection improves the memory/time Pareto frontier over fixed strategies. Compare optimized fixed-function, tile-local, multipass, retained compositor, SCC and AR-SCC. Use identical output semantics, precision, GPU, fixtures and verified trajectories. Publish losses and uncertainty.

## Next proof milestones

1. Formalize a vector-valued transfer with a shared alpha; prove valid-domain closure and all scalar lemmas lift.
2. Specify a supported subset of CSS paint, coverage, clip intersection, transform and isolation semantics independently of the optimizer; prove conservative support and dependency analysis. Products of independently averaged coverage values are not in general exact coverage of intersections.
3. Extend `reduce` to R1–R5, with checkable premises; prove the full optimizer correct against an independent reference. Exact-real associativity alone does not permit arbitrary IEEE-754 reassociation.
4. Define bytecode interpreter and prove compiler/interpreter equivalence including stack bounds, group semantics and order. Add ordered incremental tree update invariant and prove operation bounds with explicit assumptions.
5. Model target arithmetic, rounding, output encoding and conservative intervals. Prove early exit and skips sound against actual target semantics. Test GPU compiler/backend with independent differential tests and upstream WPT reftests.
6. Integrate into Hokka; fail closed to a valid fallback when a rule is not established. Keep a separate experimental flag. Lean is a mathematical oracle, not the production rendering runtime.

Do not present proof count, end-to-end verification, novelty or performance claims before the corresponding evidence exists.
