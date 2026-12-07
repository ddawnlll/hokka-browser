# Mathematical Specification — Affine Transmittance Algebra (`rendering-003`)

## 1. Domain & Operators
For a single normalized SDR color channel `c` and shared transmittance `tau`:
- **Transfer:** `L = (c, tau) ∈ ℝ × ℝ`
- **Valid SDR Domain (`Valid`):** `0 ≤ tau ≤ 1 ∧ 0 ≤ c ≤ 1 - tau`
- **Vector RGBA (`TransferRGBA`):** `(r, g, b, tau)` with `ValidRGBA` requiring `0 ≤ tau ≤ 1` and `0 ≤ channel ≤ 1 - tau` for each `channel ∈ {r, g, b}`.
- **Identity:** `I = (0, 1)`
- **Source-Over Composition (front over back):** `compose(A, B) = (A.c + A.tau * B.c, A.tau * B.tau)`
- **Backdrop Application:** `applyTransfer(L, bg) = L.c + L.tau * bg`
- **Isolated Group Opacity:** `G_a(L) = (a * L.c, 1 - a * (1 - L.tau))`
- **Primitive Sample:** `primitive(rgb, alpha, cov) = (rgb * alpha * cov, 1 - alpha * cov)`

## 2. Supported CSS Fragment & External Semantics
- **Modeled:** Normal `source-over` premultiplied compositing, isolated group `opacity`, overlapping/disjoint rectangles, rectangular clips, rounded-rect SDF coverage, and single-parameter dynamic opacity (`K + a*V`).
- **Explicitly Unmodeled (External / Fallback):** Floating-point rounding (IEEE-754 FP32/FP16), sRGB↔linear transfer functions, non-`source-over` blend modes, backdrop-filter, blur/shadows, text glyphs (`SCENE_TEXT`), and decoded images (`SCENE_IMAGE`). Any Scene IR item outside the modeled fragment fails closed to `AR_SCC_EXEC_MATERIALIZED`.
