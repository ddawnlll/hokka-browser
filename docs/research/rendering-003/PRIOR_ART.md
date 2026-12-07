# Prior Art Investigation (`rendering-003`)

We classify every technique used in Experiment 003 honestly — **no first-in-the-world claims** are made for Porter–Duff algebra, opacity flattening, render-pass merging, pixel-local compositing, or segment-tree monoid reductions.

| Technique | Primary Prior Art & Implementations | Classification in Exp 003 |
|---|---|---|
| **Affine Transmittance & Porter–Duff** | Porter & Duff (SIGGRAPH 1984); Blinn's compositing algebra; premultiplied over as affine monoid `(c, τ)`. | **Known technique** |
| **Opacity Flattening & Render-Pass Merging** | Chromium RenderingNG (`cc::SurfaceAggregator`, `RenderPass` merging); Mozilla/Servo WebRender (`picture.rs`, `batch.rs`); WebKit `GraphicsLayerCA` (`allowsGroupOpacity`). | **Existing browser implementation** |
| **Pixel-Local / Tile-Local Compositing** | Linebender Vello & Piet-GPU (`ptcl` + `fine.wgsl`); Rive Renderer (PLS / Metal `[[color(0)]]`); Apple Silicon TBDR programmable blending. | **Known technique / Existing engine** |
| **Skia Ganesh & Graphite** | Skia `GrRenderTask` / Graphite `DrawPass` with tight scissor bounds and `ResourceProvider` aliasing. | **Existing engine** |
| **Incremental Monoid Reduction Tree** | Standard parallel-prefix / segment-tree monoid decomposition; Incremental UI/layout engines (Salsa, Adapton). | **Known technique applied to compositing** |
| **Parametric Partial Evaluation (`K + aV`)** | Partial evaluation / symbolic rendering; affine opacity factorization for single dynamic group. | **New integration in Hokka SCC** |
| **Lean 4 Verified Compositing Rewrites + Counterexamples** | Formal verification of compilers (CompCert, CakeML) and shader/graphics models; Lean 4 / Mathlib kernel checks linked to `ar_scc.c` preconditions. | **New integration for CSS compositing subset** |
| **Adaptive Execution Planner (`R6`)** | Cost-based hybrid rasterization/compositing planners (e.g., Skia/WebRender batching heuristics). | **New integration in Hokka** |
