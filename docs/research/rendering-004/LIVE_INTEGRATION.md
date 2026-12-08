# Live GPU Vertical Slice (`rendering-004`)

## 1. Phase 0 Gap Confirmation
At pinned baseline `35a15245e76b14e6864fb561734b402f339ac1b8` (`main`), `macos/wgpu_renderer.m` compiled `ArSccPlan` when `HOKKA_AR_SCC=1` but still rasterized every op via CoreGraphics (`cg_draw_rect`, `cg_begin_group`, `cg_end_group`) into a CPU BGRA8 bitmap (`r->pixel_buf`) and uploaded that bitmap to `wgpu_present`. The Metal shaders in `research/rendering-003/engine/ar_scc_exec.metal` ran only in the standalone runner.

## 2. Minimal Native GPU Vertical Slice Implemented
Without adding a new renderer framework or violating Goose `v2026.5`, `[M:Y5]` (one authoritative Scene IR), `[M:Y8]` (one-way host boundary), or `#19` security posture:

- **`host/wgpu_present.{h,c}`:** Added a native WGSL AR-SCC fragment render pipeline (`vs_ar_scc` / `fs_ar_scc`) directly on the existing `WGPUDevice`/`WGPUQueue`/`WGPUSurface` (Metal backend via `wgpu-native v29.0.1.1`). Persistent bounded buffers (`ar_ops_buf` for up to `4096` `ArSccOpGPU` records = `320 KiB`, `ar_uni_buf` = `48 B`) eliminate per-frame allocations and CPU pixel-buffer uploads.
- **`host/ar_scc.{h,c}`:** Added `AR_SCC_RETAINED_CACHE` (`ArSccBandCache`, `256 px` document-Y spatial bands, strict byte budget, LRU eviction, full-scene FNV-1a dependency signature validation) plus separated `CLOCK_MONOTONIC` wall time and `CLOCK_THREAD_CPUTIME_ID` CPU thread time instrumentation.
- **`macos/wgpu_renderer.{h,m}`:** Added independent mode selection via `HOKKA_RENDER_MODE`:
  - `cg` — CoreGraphics product baseline
  - `gpu_raw` (Config A) — `AR_SCC_FUSION` only, live WGSL GPU shader
  - `gpu_scc` (Config B) — `AR_SCC_FUSION | AR_SCC_SPATIAL_PRUNE | AR_SCC_LEGAL_FLATTEN`, live WGSL GPU shader
  - `gpu_arscc` (Config C) — full R1–R5 + R6 adaptive planner, stateless per-frame, live WGSL GPU shader
  - `gpu_arscc_cached` (Config D) — full R1–R5 + R6 + bounded spatial band cache (`HOKKA_AR_SCC_CACHE_KB`), live WGSL GPU shader
- **Fail-closed fallback:** Any frame containing `SCENE_TEXT`, `SCENE_IMAGE`, depth > 64, ops > 4096, or `scroll_x != 0` falls back cleanly to CoreGraphics (`hokka_paint_visible_scene_offset` -> `hokka_wgpu_present_pixels`), increments `cg_fallback_frames`, and logs the exact `reason`.

## 3. Live Trace Evidence (Backend Proof)
Eligible pure rect/group scroll frame (`W03` / `c2_scroll_opacity`, `HOKKA_RENDER_MODE=gpu_arscc`):
```
[hokka-trace] frame=29 mode=gpu_arscc backend=wgpu_ar_scc fallback=0 reason=none scroll_y=1440.00 in_ops=321 out_ops=30 pruned=38 id=0 occ=0 flat=2 fold=0 compile_wall_us=4.0 compile_cpu_us=3.7 upload_us=52.0 encode_us=121.0 submit_us=33.0 present_us=5.0 gpu_exec_us=29945.0 wall_us=6152.0 cpu_us=196.4
[hokka-backend-summary] mode=gpu_arscc total_frames=161 gpu_ar_scc_frames=161 cg_frames=0 fb_disabled=0 fb_unsupported=0 fb_depth=0 fb_ops=0 fb_scroll_x=0
```

Unsupported text frame (`welcome.html` / `W12`, `HOKKA_RENDER_MODE=gpu_arscc`):
```
[hokka-trace] frame=238 mode=gpu_arscc backend=cg_fallback fallback=1 reason=unsupported_text scroll_y=341.40 in_ops=59 out_ops=4 txt=40 img=0 compile_wall_us=3.0 cg_raster_us=3070.0 present_us=5191.0 gpu_exec_us=3120.0 wall_us=8265.0 cpu_us=3644.6
[hokka-backend-summary] mode=gpu_arscc total_frames=238 gpu_ar_scc_frames=0 cg_frames=238 fb_disabled=0 fb_unsupported=238
```

## 4. Verification Gates
- `make citations`: **688/688** verified against `docs/monograph.md`.
- `python3 judges/security_sandbox_judge.py`: **ALL PASS** (`SEC-1` Darwin sandbox, `SEC-2` URL schemes, `SEC-3` hostile 1500-depth HTML, `SEC-4` JS-OFF default posture while `#19` remains open).
- `./macos/build-macos-app.sh`: zero warnings, ad-hoc signed `arm64` Mach-O, smoke-check + V8 DOM smoke-check PASS.
