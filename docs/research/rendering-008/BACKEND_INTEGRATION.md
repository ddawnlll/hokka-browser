# Experiment 008 — Incremental Renderer Integration (`BACKEND_INTEGRATION.md`)

## 1. Architectural Overview (Zero Duplicate Scene IR, Single Retained Backing Texture)

The Experiment 008 vertical slice keeps Hokka's single authoritative Goose Scene IR `[M:Y5]`, one-way host boundary `[M:Y8]`, and existing backend waterfall `[M:HOKKA_BACKEND]` without introducing a rendering router or tile-based pixel cache. It reuses the existing `page_tex` texture handle (`RenderAttachment | TextureBinding | CopyDst`) without allocating a second GPU texture; note that actively faulting `page_tex` on Apple Silicon UMA adds `+12.1–15.3 MiB` to resident `peak_fp_mb` compared to direct-to-swapchain GPU AR-SCC (bounded to one viewport backing surface):

```
Goose Scene IR (authoritative) + core/image.c monotonic generations
  │
  ▼
host/damage.c — Backend-independent conservative damage analysis
  │  • Single-pass 96-bit FNV-1a snapshot diff (1,800-item cap, 57,648 B <= 64 KiB, 0 allocs)
  │  • Exact-integer physical scroll delta validation (fractional -> FULL_REPAINT)
  │  • Fixed/sticky overlay old-shifted U new bounds
  │  • Empirically calibrated fallback threshold (q >= 0.40 -> FULL_REPAINT)
  │
  ├──▶ [CG / CPU Path]  macos/wgpu_renderer.m + host/scene_painter.c
  │      • In-place BGRA8 scroll shift (`hokka_damage_scroll_shift_bgra`) when scrolling
  │      • Clipped redraw (`hokka_paint_scene_clipped`) in canonical paint order per rect
  │      • Partial staging copy + `CopyBufferToTexture` sub-rects into persistent `page_tex`
  │      • Full blit of valid `page_tex` onto freshly acquired swapchain (`WGPUSurfaceTexture`)
  │
  └──▶ [GPU AR-SCC Path]  host/ar_scc.c + host/wgpu_present.c
         • Valid algebraic reduction (R1–R6) on eligible scenes
         • Retained `page_tex` (`RenderAttachment | TextureBinding | CopyDst`, 0 extra VRAM)
         • `WGPULoadOp_Load` + hardware `wgpuRenderPassEncoderSetScissorRect` per damage rect
         • Full blit of valid `page_tex` onto freshly acquired swapchain
```

---

## 2. Files Added / Modified

| File | Responsibility | Key Invariant |
|---|---|---|
| `core/image.h`, `core/image.c` | Monotonic `hokka_image_generation(img_id)` & `hokka_image_table_generation()` bumped on adopt/replace/evict/clear. | Eliminates `rgba_ptr` pointer-aliasing reuse after free/realloc. |
| `host/damage.h`, `host/damage.c` | Portable leaf-C `HokkaDamageRegion` (16-rect), `HokkaDamageTracker` (`_Static_assert <= 64 KiB`), single-pass `hokka_damage_analyze_scene()`, `hokka_damage_scroll_shift_bgra()`. | Zero OS headers, zero heap allocations, fail-closed on any uncertainty. |
| `host/scene_painter.h`, `host/scene_painter.c` | Added `hokka_paint_scene_clipped()` reusing the exact same traversal, visibility rules, and `HokkaScenePainter` vtable (zero ABI break for Windows/Linux/CLI). | Evaluates all intersecting primitives (including enclosing opacity groups) strictly in canonical paint order. |
| `host/wgpu_present.h`, `host/wgpu_present.c` | Added `page_tex_valid` tracking, `WGPUTextureUsage_RenderAttachment` on existing `page_tex` (0 extra VRAM), `hokka_wgpu_present_pixels_damaged()` (256B-aligned partial staging & sub-rect `CopyBufferToTexture`), and `hokka_wgpu_present_ar_scc_damaged()` (hardware scissor pass + blit). | Never assumes newly acquired swapchain textures preserve prior frames; invalidates `page_tex_valid` on resize/outdated/lost. |
| `macos/wgpu_renderer.m`, `macos/build-macos-app.sh` | Wired `HOKKA_DAMAGE=1`, `HOKKA_DAMAGE_THRESHOLD`, image generation validation in `cached_cg_image`, and `cpu_buf_stale` guard across GPU↔CG mode transitions. | Invalidates tracker on resize, image cache clear, or failed present. |

---

## 3. Explicit Separation of the Four Damage Layers

| Damage Layer | Implemented Mechanism | Measured Benefit | Safety Boundary |
|---|---|---|---|
| **1. Raster Damage** ($D_{\text{raster}}$) | `hokka_paint_scene_clipped()` on retained CPU `pixel_buf` + `memmove` scroll shift. | `4.0×–18.3×` wall speedup on low-damage UI/text/opacity updates; `1.1×–1.4×` raster speedup on scroll strips (bounded by `memmove` cost). | Re-evaluates all intersecting primitives in canonical paint order; never draws only the mutated node. |
| **2. Texture Upload Damage** ($D_{\text{upload}}$) | 256B-aligned partial staging pack + `CopyBufferToTexture` sub-rects into persistent `page_tex`. | Cuts upload bytes by `94.5%–99.9%` on low-damage non-scroll frames (`19.78 MiB → 28.5–225 KiB`); `U_us` drops from `575 µs → 1–24 µs`. | Falls back to full upload on scroll (to avoid a second full-viewport GPU texture) or if `page_tex_valid == 0`. |
| **3. Compositor Damage** ($D_{\text{comp}}$) | `WGPULoadOp_Load` + hardware `SetScissorRect` on retained `page_tex` for WGSL AR-SCC fragment shader. | Cuts Metal GPU execution time on `F10_animated_opacity` (`q=2.48%`) from **`58.4 ms → 7.76 ms` (`7.53×` GPU speedup)**. | Full clear + render when `!page_tex_valid`, scroll, or `q >= 0.40`. |
| **4. Presentation Damage** ($D_{\text{present}}$) | Fullscreen blit of valid `page_tex` to freshly acquired `WGPUSurfaceTexture` (`WGPULoadOp_Clear`). | Zero stale-swapchain artifacts across triple-buffered Metal swapchain rotation or `Outdated`/`Lost` events. | Deliberately **never** assumes swapchain image preservation (see Lean `invalid_swapchain_counterexample`). |
