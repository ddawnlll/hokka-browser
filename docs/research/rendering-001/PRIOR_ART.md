# Prior Art Investigation — Web Rendering Architectures

This document surveys the actual rendering architectures of major production and research browser engines using primary sources, comparing them against Hokka's implemented and proposed rendering designs.

---

## 1. Chromium (RenderingNG / Blink / `cc` / Viz / Skia Graphite & Dawn)
- **Primary sources:** Chromium RenderingNG Architecture Docs (`developer.chrome.com/docs/chromium/renderingng`), BlinkNG & PaintNG (`chromium.googlesource.com`), Skia Graphite + Dawn announcement (`blog.google` / Skia docs).
- **Pipeline:**
  1. **Blink (Renderer Main Thread):** DOM → ComputedStyle → LayoutNG (`LayoutObject` + immutable `PhysicalFragment` tree) → Paint (`PaintController` records `cc::DisplayItemList` + **Property Trees**: Transform, Clip, Effect, Scroll).
  2. **`cc` (Renderer Compositor Thread):** Splits display lists into `PictureLayer`s, tiles layers into GPU/CPU raster tasks, rasters via Skia into GPU textures (`GpuMemoryBuffer` / `SharedImage`), and submits `viz::CompositorFrame` (containing `viz::RenderPass` and `viz::DrawQuad` lists + `TransferableResource`s) over Mojo IPC.
  3. **`Viz` (Dedicated Sandboxed GPU Process):** `SurfaceAggregator` merges `CompositorFrame`s from all out-of-process iframes and browser UI; `SkiaRenderer` replays `DrawQuad`s through **Skia Graphite** (on Apple Silicon macOS) → **Dawn (WebGPU)** → **Metal**.
- **Key properties:**
  - **Compositor-driven scrolling & animation:** Scroll and transform/opacity animations mutate Property Tree nodes on the compositor thread without touching Blink main thread.
  - **Damage tracking & tile caching:** Partial invalidation updates only dirty `DisplayItem` chunks and dirty raster tiles.
  - **Resource lifetime & memory pressure:** `viz::DisplayResourceProvider` + `cc::TileManager` enforce memory budgets and evict off-screen/low-priority tiles under `MemoryPressureListener`.
  - **Security:** Full site isolation + dedicated GPU process; untrusted renderer processes never talk directly to Metal drivers.

## 2. Firefox (Gecko / WebRender)
- **Primary sources:** Mozilla Hacks / WebRender Architecture (`hacks.mozilla.org`, `github.com/servo/webrender`, `searchfox.org` Gecko `gfx/wr/`).
- **Pipeline:**
  1. **Gecko (Content Process):** DOM + Stylo (parallel Rust CSS) → Frame Tree → Gecko Display List → serialized `webrender_api::BuiltDisplayList` sent via IPC to the Compositor/GPU process.
  2. **WebRender (Compositor/GPU Process):**
     - **Scene Builder thread:** Converts `BuiltDisplayList` into a **retained internal scene** (`Scene` / `SpatialTree` / `ClipTree` / `PrimitiveStore` stored in flat contiguous arenas/vectors).
     - **Frame Builder thread:** Performs visibility culling, **Picture Caching** (automatically groups static subtrees into cached texture tiles so scrolling/small invalidations only re-composite or re-raster dirty slices), batching, and texture atlas allocation.
     - **Renderer thread:** Executes instanced GPU draw calls (OpenGL / Direct3D via ANGLE / Metal via WebRender or SwGL fallback).
- **Key observation for Hokka:** WebRender already uses a retained flat primitive store, explicit spatial/clip indices (no implicit canvas state stack), visibility culling, draw-call batching, glyph/texture atlases, and on-demand rendering! Originally WebRender re-drew everything every frame (no picture caching), and **had to add Picture Caching** specifically to avoid excessive GPU power/time on scrolling and small invalidations.

## 3. WebKit / Safari (CoreAnimation / Remote Layer Tree / GPU Process)
- **Primary sources:** WebKit Blog ("WebKit's GPU Process", `webkit.org`), WebKit source (`Source/WebCore/platform/graphics/displaylists/`, `Source/WebKit/WebProcess/WebPage/RemoteLayerTree/`).
- **Pipeline:**
  1. **WebContent Process (Sandboxed):** DOM + RenderTree + Layout → `GraphicsLayer` tree + `WebCore::DisplayList::DisplayList` (recorded via `DisplayListRecorder`) + `RemoteLayerTreeTransaction` sent over Mach IPC.
  2. **GPU Process (Sandboxed):** Replays `DisplayList`s via CoreGraphics/Metal into `IOSurface`-backed tile textures; manages `CAContext` / `CALayer` hierarchy (`RemoteLayerTreeHost`).
  3. **WindowServer / CoreAnimation:** Composites `CALayer`s directly in hardware with zero-copy `IOSurface` sharing, asynchronous scrolling (`ScrollingTree`), and native macOS memory pressure (`DISPATCH_SOURCE_TYPE_MEMORYPRESSURE` / `WebPageProxy` process suspension).

## 4. Servo
- **Primary sources:** `servo.org` architecture docs, `github.com/servo/servo`.
- **Pipeline:** Constellation → Script/Layout threads (Stylo + Layout 2020) → `webrender_api::DisplayList` → WebRender (GPU). Uses **Vello** (compute-shader and CPU/hybrid sparse-strips) for Canvas 2D.

## 5. Ladybird
- **Primary sources:** `ladybird.org`, `github.com/LadybirdBrowser/ladybird` (`Libraries/LibWeb/Painting/`).
- **Pipeline:** `WebContent` process builds `Layout::Node` tree → `Painting::Paintable` tree → `DisplayList` (flat command stream) → `Skia` (`Metal` on macOS, `Vulkan` on Linux) into `IOSurface` backing stores shipped to the `UI` / `Compositor` process.

## 6. Vello & Vello Sparse Strips (`linebender`)
- **Primary sources:** Raph Levien's *"Potato: A hybrid CPU/GPU 2D renderer design"*, `github.com/linebender/vello`, Linebender blog.
- **Architecture:** Originally pure GPU compute-shader 2D vector pipeline (`vello`). Evolved into **Sparse Strips** (`vello_common` + `vello_cpu` / `vello_hybrid`): CPU-side path flattening and spatial strip/tile binning paired with compact GPU strip rasterization via `wgpu` (vertex/fragment, no compute shader requirement). Directly relevant to Hokka's `R16` / SVG / path plans.

## 7. Academic Rendering Research Cited in Monograph
- **µSkia (Kulkarni, Whiting, Panchekha — OOPSLA 2026):** Formalizes Skia's stateful canvas/layer/filter semantics in Lean to prove rewrite rules and optimize Chrome's recorded Skia command streams.
- **Windfoil (DesLauriers — 2026):** Closed-form box-filtered winding number for quadratic Bézier contours in a WebGPU fragment shader.
