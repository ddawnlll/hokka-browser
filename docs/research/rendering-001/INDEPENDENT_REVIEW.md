# Independent Skeptical Review (`rendering-001`)

This review attempts to invalidate the study's major conclusions, surface alternative explanations, and enforce strict claim discipline.

## 1. Challenge to `Hokka.app` Memory Advantage (101 MiB vs 271–894 MiB)
- **Skeptical objection:** `Hokka.app` is a single-process binary with JS disabled by default, no per-site process isolation, no GPU process sandbox, no extensions, no WebGL/WebGPU/Video, and no service workers. Comparing it directly to Chrome (12 processes) or Firefox (10 processes) is **not** an apples-to-apples rendering comparison.
- **Evidence check:** When V8 is merely enabled (`HOKKA_JS=1` on `R06`), `Hokka.app` `phys_footprint` jumps from ~101 MiB to **209–269 MiB** — already **57–74% of Safari's entire multi-process footprint** (366 MiB) and **43–56% of Chrome's** (482 MiB), *before* Hokka even adds per-site or GPU process isolation (#19).
- **Verdict:** **Objection upheld.** Any published memory comparison must explicitly restrict the claim to *"single-process developer preview without site/GPU isolation"* and show the `HOKKA_JS=1` numbers prominently.

## 2. Challenge to "Direct Scene IR Eliminates DisplayList Overhead" (H1)
- **Skeptical objection:** `core/layout.goose:2377` calls `eng.scene.clear()` and rebuilds the entire scene on every layout pass, and `eng.scene` is AoS (104 B/item) rather than SoA. Furthermore, Hokka's `macos/wgpu_renderer.m` traverses `eng.scene` via `scene_painter.c` and creates `NSAttributedString` + `CTLineRef` per visible text item on every frame.
- **Verdict:** **Objection upheld.** Hokka eliminates a *DisplayList serialization boundary*, which is real, but it has not yet achieved incremental dirty-range scene patching or SoA layout.

## 3. Challenge to `R16` Microbenchmark (8×–205× Speedup)
- **Skeptical objection:** `R16` only tested rounded/bordered rectangles, not text shaping/glyph atlases, complex clipping, or alpha-blended layers. Moreover, in `N=10,000`, `direct_wgsl_instanced` ran *after* `N=1,000` had warmed GPU clocks (`1.41 ms` vs `8.57 ms` at `N=1,000`).
- **Verdict:** **Objection partially upheld.** The 8×–11× speedup at `N=100` and `N=1,000` is real (CPU `CGPathCreateWithRoundedRect` + `CopyBufferToTexture` is genuinely slow), but the 205× ratio at `N=10,000` reflects GPU clock warm-up + CPU quadratic/linear scaling. Both `direct_wgsl_instanced` and `cached_texture_blit` beat CPU CG decisively, and `cached_texture_blit` (`1.70 ms` at `N=1,000`) proves static raster caching is faster than re-executing 1,000 SDFs every frame.

## 4. Challenge to `R15` Presentation Isolation
- **Skeptical objection:** Is `178.0 MB` `Owned physical footprint (unmapped) (graphics)` a bug in `wgpu_present.c` or Apple's Metal/wgpu-native baseline?
- **Evidence check:** In `R16` (`r16_microbench.m`, which has zero AppKit, zero V8, zero Goose, and only `wgpu-native` + Metal offscreen textures), `phys_footprint` was **229–245 MB**. This independently confirms that `wgpu-native` + Apple Metal driver allocations account for ~180–230 MB of transient/driver `phys_footprint`, though `Hokka.app`'s `scroll-bench` peak of 287–291 MB also includes `IOSurface` triple-buffering (37.9 MB) and `pixel_buf` (12.5 MB).
