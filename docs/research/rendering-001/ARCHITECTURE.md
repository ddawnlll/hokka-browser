# Hokka Rendering Architecture Audit (`accb4a3`)

**Audited Commit:** `accb4a324da7b9e91dd0f87969f090500bd20cab`  
**Authoritative Spec:** `docs/monograph.md` (0.5.2)

This document strictly separates what is **implemented and verified** in the codebase from **architectural decisions**, **research hypotheses**, and **unimplemented roadmap features**.

---

## 1. End-to-End Rendering Pipeline (Actual Code at `accb4a3`)

```text
HTML/CSS ──▶ core/html.goose, core/css.goose ──▶ Indexed DOM (eng.nodes, eng.slots, eng.styles)
                                                        │
                                                        ▼
                                            core/layout.goose (compute_layout)
                                            - Clears eng.scene & rebuilds from scratch
                                            - Sorts z-index in-place (insertion sort)
                                            - Clips descendants in-place
                                                        │
                                                        ▼
                                            eng.scene : SceneItem[>..]  (AoS, 104 B/item)
                                                        │
                    ┌───────────────────────────────────┴───────────────────────────────────┐
                    ▼                                                                       ▼
         cli/hokka_cli.c (--render-ppm)                                        macos/wgpu_renderer.m
         Software PPM rasterizer                                               host/scene_painter.c
                                                                               - Y/X viewport cull, empty-clip skip
                                                                               - Calls 7 CG/CT leaf callbacks:
                                                                                 * CGContextFillRect / CGPathCreateWithRoundedRect
                                                                                 * NSAttributedString + CTLineCreateWithAttributedString + CTLineDraw
                                                                                 * CGContextDrawImage (128-slot CGImageRef cache)
                                                                               ──▶ CPU pixel_buf (BGRA8, 256B aligned)
                                                                               ──▶ host/wgpu_present.c
                                                                                   - 2-slot MapWrite|CopySrc staging ring
                                                                                   - CopyBufferToTexture -> page_tex
                                                                                   - Fullscreen 3-vertex triangle WGSL blit -> CAMetalLayer
```

---

## 2. Classification of Capabilities

### A. Implemented & Verified Behavior
1. **Indexed DOM & Generational Handles (`core/dom.goose`, `core/types.goose`):** Contiguous `Node`, `Slot`, `Attr`, `Style` arrays; 64-bit generational handles; `trim_memory()` on `TAB_ONDISK`/`TAB_DISCARDED`.
2. **Direct Layout → `eng.scene` (`core/layout.goose`):** No separate display-list pass (`[M:Y5]`). Layout emits `SCENE_RECT (1)`, `SCENE_TEXT (2)`, `SCENE_IMAGE (3)` directly into `eng.scene`, resolves `position: relative/absolute/fixed` offsets in-place, sorts `z-index` via insertion sort, and intersects `overflow: hidden` clips in-place.
3. **Portable Scene Traversal (`host/scene_painter.c`):** Pure-C traversal of `hokka_scene_item(i)` with Y viewport culling (`[-4, vh+4]`), X text culling (`[-32, vw+32]`), empty-clip dead-draw elimination, and `scroll_y` translation. Zero heap allocations per frame inside `scene_painter.c`.
4. **Draw-on-Demand & Bounded WebGPU Presentation (`macos/main.m`, `host/wgpu_present.c`):** Zero idle GPU frames when nothing changes. Scroll events are coalesced per main-loop turn (`scheduleCoalescedScrollRender`). `wgpu_present.c` bounds in-flight GPU work to `STAGING_SLOTS = 2` using persistent `MapWrite | CopySrc` staging buffers and non-blocking `wgpuDevicePoll`.
5. **Decoded Image Budget (`core/image.c`):** 64-slot table, `4096×4096` max dimension, `64 MiB` total decoded RGBA8 cap, explicit `hokka_image_clear_all()` on navigation.

### B. Implemented but Unverified / With Discrepancies vs Monograph
1. **AoS vs SoA Scene IR (`core/types.goose` vs `docs/monograph.md §10b`):** Monograph §10b specifies SoA arrays (`kind[]`, `bounds[]`, `transform[]`, `clip[]`, `layer[]`, `payload[]`). Actual `core/types.goose` defines a single 104-byte AoS `struct SceneItem` stored in `eng.scene: SceneItem[>..]`.
2. **Full Rebuild vs Dirty-Range Writes (`core/layout.goose:2377`):** Monograph §10b states *"layout writes changed ranges straight into the Scene IR"*. Actual `compute_layout()` executes `eng.scene.clear()` and rebuilds the entire scene on every layout/resize/DOM-dirty pass.
3. **Ledger Struct Size Drift (`core/lifecycle.goose:189`):** `ledger_total_bytes()` multiplies `eng.scene.len * 76`, whereas `sizeof(SceneItem_g)` in `build/hokka_core.h` is **104 bytes** (28 bytes/item undercounted, ~26.9%). It also omits `eng.scene_z`, `wgpu_present` staging/textures, `pixel_buf`, and Metal/CoreGraphics driver memory.
4. **Per-Frame CoreText Allocations (`macos/wgpu_renderer.m:226-265`):** `cg_draw_text` allocates an `NSString`, `NSColor`, `NSDictionary`, `NSAttributedString`, `CTLineRef`, and resolves `CTFontRef` on **every visible text item on every frame**, despite `core/shaper.c` already shaping text during layout.
5. **Decoded Image Resolution (`core/image.c`):** Monograph §10b states *"Images are decoded close to their display size."* Actual `core/image.c` decodes images at full natural resolution (capped at 4096×4096) and scales at draw time via `CGContextDrawImage`.

### C. Unimplemented Roadmap Features (Monograph §10b)
- Direct WGSL primitive execution (`rect`, `glyph run`, `gradient`, `path`, `effect`) — **Not implemented** (current GPU path only blits a CPU-rasterized BGRA8 texture).
- GPU glyph atlas — **Not implemented** (uses CPU CoreText `CTLineDraw` per frame).
- Rendering compiler passes: **Occlusion culling, Layer flattening, Pipeline batching, Damage tracking (partial region redraw), Resource lifetime analysis** — **Not implemented**.
- **Windfoil** closed-form quadratic Bézier WGSL shader — **Not implemented** (SVG rasterizes via AppKit `NSImage` in `core/image.c` or boxes).
- **Canvas 2D, Video (`IOSurface`), WebGL (`ANGLE`), Page WebGPU** — **Not implemented / Disabled**.
- **Per-site & GPU process isolation (#19)** — **Not implemented** (single-process `Hokka.app`).
