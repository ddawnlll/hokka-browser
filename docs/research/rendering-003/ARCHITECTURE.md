# Architecture — Experiment 003 (`rendering-003`)

## Pipeline
`HTML/CSS → Layout (core/layout.goose) → Single Scene IR (eng.scene) → Spatial Analysis & Algebraic Reduction (host/ar_scc.c) → Execution Planner (R6) → Metal / CoreGraphics+wgpu_present`

## Invariant Compliance
- **Y5 (No duplicate persistent display list):** `eng.scene` (`SceneItem[>..]`) is the sole persistent Scene IR. `ArSccPlan` is a transient per-frame stack struct.
- **Y8 (One-way host boundary):** `ar_scc.c` reads `hokka_scene_count()` / `hokka_scene_item()` one-way; Goose never calls back into C/Metal.
- **I3 / I6 / I8 / I9 / I10:** Explicit resource accounting (`coeffAllocBytes`, `phys_footprint`), compact indexed `SceneItem`, measurement-driven `R6` planner, discardable scratch, and independent C/Python/Lean judges.

## Hokka.app Integration (`HOKKA_AR_SCC=1`)
- `macos/wgpu_renderer.m` checks `HOKKA_AR_SCC=1` (opt-in flag; default production path remains intact).
- When enabled and `!plan.has_unsupported`, `Hokka.app` executes the algebraically reduced `ArSccPlan` (`R1–R5` pruned/occluded/flattened/folded ops); unsupported items (text/images) fail closed to `hokka_paint_visible_scene_offset()`.
- **Gap disclosure:** `Hokka.app`'s live window presenter still rasterizes via CoreGraphics into `pixel_buf` + `wgpu_present.c`; GPU-side `ar_scc_exec.metal` kernels (`ar_scc_fused`, `ar_scc_parametric_eval`, `ar_fs_tile_local`, `ar_scc_front_to_back_certified`) run in the standalone Metal runner (`ar_scc_runner.m`) and are not yet wired into `wgpu_present.c`'s live swapchain pass.
