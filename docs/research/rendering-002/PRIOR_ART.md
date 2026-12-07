# Prior Art — Pixel-Local & Spatial Compositing (`rendering-002`)

This experiment **does not claim first-in-the-world status**. Compiling or fusing compositing trees into tile-local or pixel-local GPU execution is a well-established family of techniques across browsers, 2D vector engines, and TBDR GPU architectures:

1. **Servo / Mozilla WebRender (Batching, Picture Caching, Tile-Local Alpha):**
   - WebRender (`webrender/src/picture.rs`, `batch.rs`) builds a spatial picture tree from the display list, computes tight bounding rects for `opacity` / stacking contexts, flattens trivial single-child opacity, and avoids offscreen render targets when primitives can be alpha-modulated directly. For nested overlapping opacity, WebRender materializes offscreen render targets into a shared texture atlas (`RenderTargetPool`) and batches draws.
2. **Chromium RenderingNG & Skia Graphite / Ganesh:**
   - Chromium's `cc` / Viz compositor (`SurfaceAggregator`, `DelegatedFrameHost`) performs **render-pass merging / opacity flattening** when a `RenderPass` has a single non-overlapping quad or can be folded into its parent, and uses `Skia` (`GrRenderTask` / Graphite `DrawPass`) with resource aliasing (`ResourceProvider`) and tight scissor/render-pass bounds.
3. **WebKit / CoreAnimation (macOS / iOS):**
   - WebKit's `GraphicsLayerCA` delegates opacity and clipping to CoreAnimation (`CALayer.allowsGroupOpacity`), which either flattens single-leaf layers or renders overlapping subtrees into `IOSurface` backing stores / Metal render passes on TBDR GPUs.
4. **Linebender Vello & Piet-GPU (Compute-First 2D Vector Compositing):**
   - Vello (`linebender/vello`) compiles 2D scenes into per-tile command lists (`ptcl`) in compute shaders (`fine.wgsl`), evaluating nested clips, blends, and opacity stacks in **thread-local registers / shared memory** without per-group offscreen textures. Hokka's `scc_fused` kernel is structurally closest to a simplified, rect/rounded-rect-only subset of Vello's `fine` stage without Vello's tile-binning (`coarse`) stage.
5. **Rive Renderer (PLS / Pixel-Local Storage & Raster Ordering):**
   - Rive's GPU renderer uses **Pixel-Local Storage (PLS)** / Metal `[[color(0)]]` programmable blending / raster order groups to composite vector paths and clips in tile memory without round-tripping intermediate surfaces to DRAM.
6. **Apple Silicon TBDR & Metal Tile Shading / Programmable Blending:**
   - Apple GPUs (M1–M4) are Tile-Based Deferred Renderers (TBDR). Multiple color attachments (`[[color(0..N)]]`) and `storageMode = .memoryless` allow fragment shaders to hold intermediate group colors in on-chip tile memory, and Metal `MTLHeap` / `renderpass` attachments benefit from hardware SLC residency for small/8-bit targets.

**What Experiment 002 specifically tests:** Whether lowering Hokka's existing persistent Scene IR (`eng.scene`, without a second persistent display list [M:Y5]) via a transient Spatial Compositing Compiler (`scc_compiler.c`) into pixel-local Metal execution beats a tight-bounds, resource-reused multipass baseline on Apple M3 Pro — and **where it loses**.
