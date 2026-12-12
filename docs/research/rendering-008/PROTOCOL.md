# Experiment 008 — Baseline Audit & Experimental Protocol (`rendering-008`)

**Pinned Baseline SHA:** `d541c3c233ca939c8fe0342a0a5f201ca0e4d52b`  
**Branch:** `research/rendering-008`  
**Platform:** Apple M3 Pro (`Mac15,6`, 18 GiB unified RAM), macOS 26.1 (`25B78`, `arm64`), 120 Hz ProMotion XDR display  
**Toolchain:** Goose `v2026.5` (pinned in `toolchain/goose-version.txt`), Lean 4 (`v4.19.0` / `v4.36.0`), Apple Clang (`xcrun clang`), `wgpu-native v29.0.1.1`, V8 (`rusty_v8 136`).

---

## 1. Phase 008.0 — Audited Baseline Pipeline

Direct inspection of the repository at `d541c3c233ca939c8fe0342a0a5f201ca0e4d52b` establishes the exact pre-experiment pipeline:

| Component | File(s) | What IS Implemented | What is NOT Implemented |
|---|---|---|---|
| **Goose DOM & Layout** | `core/dom.goose`, `core/types.goose`, `core/layout.goose` | Coarse document booleans (`scene_dirty`, `style_dirty`, `semantic_dirty`), `semantic_epoch: u64`, generational DOM handles (`dom_slot`, `dom_gen`). `layout_document()` clears and rebuilds the entire flat `eng.scene` array and sorts by z-order. | No per-primitive or spatial damage region computation; no scene diffing; no incremental layout. |
| **Resource Table** | `core/image.h`, `core/image.c` | Bounded 128-slot `DecodedImage` table with 64 MiB byte budget, pin/unpin refcounts, `hokka_image_evict`, `hokka_image_replace_rgba`. | No monotonic per-image generation counter (`macos/wgpu_renderer.m` keys `CGImageRef` cache on `(img_id, rgba_ptr, w, h)`, which can alias if heap addresses reuse). |
| **Scene Painter** | `host/scene_painter.h`, `host/scene_painter.c` | **Visibility culling** (`y + h < -4 \|\| y > vh + 4`, X pad 4px/32px, empty clip rejection) and **draw-on-demand** (`[M:I9]`). Calls `clear_canvas(ctx, canvas_bg, vw, vh)` over the entire viewport on every draw. | **No incremental rasterization**, no dirty-rect clipping, no scroll-blit reuse. |
| **SCC / AR-SCC** | `host/scc_compiler.c`, `host/ar_scc.c` | Stateless algebraic reduction (`R1`–`R5`, `R6` planner, `R9` monoid tree) and Exp 004's 256px spatial band **bytecode** cache validated by full-scene FNV-1a hash (`compute_scene_signature`). | Band cache caches bytecode ops, not pixels; `SCENE_TEXT` and `SCENE_IMAGE` fail closed (`has_unsupported = 1`). |
| **WebGPU Presenter** | `host/wgpu_present.c`, `host/hokka_backend.c` | 2-slot persistent `MapWrite\|CopySrc` staging ring, `page_tex` (`BGRA8Unorm`), fullscreen blit shader (`kBlitWGSL`), fullscreen AR-SCC fragment shader (`kArSccWGSL`). | Always copies full `staging_bytes` (`bytes_per_row * height_px`), always copies full `w × h` via `CopyBufferToTexture`, always clears swapchain with `WGPULoadOp_Clear` and draws fullscreen triangle. No partial upload sub-rect, no scissor/damage rect. |
| **Native Shells** | `macos/wgpu_renderer.m`, `windows/wgpu_renderer.cpp`, `linux/hokka_linux.c` | macOS retains `pixel_buf` + `CGBitmapContext`; Windows retains WIC bitmap + Direct2D target; Linux paints into Cairo surface. All three obey draw-on-demand (`[M:I9]`). | All three call `clear_canvas` and repaint **100% of the visible viewport** on every invalidation or scroll step. |

### Baseline Pipeline Diagram

```
DOM mutation / scroll event
  → Goose layout_document() [if scene_dirty: full clear + rebuild eng.scene]
  → Shell renderer draw(scroll_x, scroll_y, scale)
      ├─ [cg mode]    clear_canvas(0,0,vw,vh) → hokka_paint_visible_scene (viewport culled, full visible repaint)
      │               → memcpy(full staging_bytes) → CopyBufferToTexture(full w×h)
      │               → WGPULoadOp_Clear + fullscreen blit → wgpuSurfacePresent
      └─ [ar_scc gpu] ar_scc_compile_scene → WriteBuffer(ops)
                      → WGPULoadOp_Clear + fullscreen WGSL fragment eval → wgpuSurfacePresent
```

**Key Distinction:** Hokka already has **draw-on-demand** (zero idle frames) and **visibility culling** (offscreen primitives skipped). Hokka has **zero incremental rasterization**, **zero partial texture upload**, and **zero scroll pixel reuse**.

---

## 2. Experimental Design & Accounting Boundaries

### 2.1 Separating Four Damage Layers
Every backend experiment measures and reports four distinct damage domains separately:
1. **Raster damage** ($D_{\text{raster}}$): pixels re-evaluated in the retained CPU surface (or clipped GPU fragment scissor).
2. **Texture upload damage** ($D_{\text{upload}}$): bytes copied from CPU backing to GPU staging and `CopyBufferToTexture` sub-rect extents.
3. **Compositor damage** ($D_{\text{comp}}$): compositing pass coverage / scissor bounds (e.g. AR-SCC fragment evaluation region).
4. **Presentation damage** ($D_{\text{present}}$): swapchain blit/present pass. Because newly acquired swapchain images (`wgpuSurfaceGetCurrentTexture`) are **not** guaranteed to preserve previous frame contents across swapchain rotation/outdated/lost events, presentation blits the full valid retained surface (or respects verified surface validity) and **never** assumes swapchain preservation without explicit proof.

### 2.2 Economics Accounting Boundary
Let:
- $F$: Full repaint critical-path latency (wall time from frame start to presentation/completion).
- $A$: Damage analysis cost (scene snapshot diff + damage union/merging + fallback decision).
- $R$: Damaged-region rendering cost (scroll `memmove`/blit + clipped rasterization of damaged rects in canonical paint order).
- $U$: Additional upload and presentation cost (partial vs full staging copy + GPU `CopyBufferToTexture` + blit/present).
- $C$: Retained-surface / cache maintenance and invalidation cost (snapshot storage, generation checks, surface allocation/retirement).

**Strict timing rule:**
- CPU wall time, CPU thread time (`CLOCK_THREAD_CPUTIME_ID`), and GPU execution time (`submit → onSubmittedWorkDone`) are recorded **separately**.
- Overlapping CPU and GPU work are **never** summed as if serial. Critical-path latency is measured directly end-to-end on the monotonic wall clock.

### 2.3 Correctness & Differential Testing Protocol
- Portable integer-exact CPU reference rasterizer (`RGBA8` premultiplied canonical integer arithmetic with explicit rounding boundaries, identical paint order, clips, rounded rects, text glyph bitmaps, images, isolated opacity groups, masks, box-blur filters, shadows, and backdrop-filter dependencies).
- Differential suite: **$\ge 10{,}000$ deterministic randomized transitions** (fixed PRNG seed for reproducibility) across multi-frame mutation chains (not isolated pairs), covering every required mutation class plus adversarial & held-out cases.
- Byte-for-byte (`memcmp`) comparison over **all** `W × H × 4` output bytes after every single transition.
- Zero unexplained mismatches required (`0 / N`).
- Applicable WPT reftests run through Hokka's existing `judges/wpt_runner.py` and incremental-vs-full comparison.

### 2.4 Real-Web, Memory, Energy & Cross-Browser Protocol
- **Fixtures:** Pinned realistic pages (`wikipedia_tr_anasayfa.html`, `wikipedia_portal.html`, `web_bench_docs.html`, `W01`–`W13` from Exp 004) plus independently authored Experiment 008 fixtures (GitHub-like UI, news/image-heavy, chat stream, long doc, text editor, hover grid, sticky nav, animated opacity, shadows/filters, rapid layout mutations, fullscreen animation, adversarial fragmented damage).
- **Runs:** $\ge 7$ independent runs for every primary configuration; report median, p50, p95, p99, and dispersion (IQR/min-max).
- **Endurance:** 60-second active-scroll workload + repeated settle/recovery cycles measuring `phys_footprint` (`proc_pid_rusage` `ri_phys_footprint`) and retained surface bytes.
- **Energy:** Direct hardware-counter energy/power telemetry where available on macOS (`proc_pid_rusage` `ri_billed_system_time`, `ri_cpu_time`, `ri_energy_nj` via `rusage_info_v6` / `proc_pid_rusage` which works unprivileged per-process on Apple Silicon!), plus wall-clock throughput and idle GPU submission count (`0` idle submissions required). Never fabricate energy numbers; clearly label metric source (`ri_energy_nj` / CPU-time proxy if `ri_energy_nj == 0`).
- **Cross-browser:** Equivalent-work native comparison against Chrome, Firefox, and Safari on the same macOS host with normal security protections preserved, clearly noting single-process vs multi-process architectural differences (`#19`).

### 2.5 Mathematical Reasoning & Independent Verification
- Mathematical derivations and invariants are logged via AvenoxBeyin (`~/Beyin`).
- Formal proofs are kernel-checked by Lean 4 with `#print axioms` audit.
- An independent skeptical reviewer subagent inspects code, Lean proofs, raw data, negative results, and claims before PR creation; any findings that require fixes trigger re-measurement of affected data.
