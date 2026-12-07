# Independent Skeptical Review (`rendering-002`)

This review attempts to invalidate Experiment 002's conclusions, surface alternative explanations, and enforce strict claim discipline.

## 1. Challenge to "Spatial Compositing Fusion is Universally Faster"
- **Skeptical objection:** The supplied prototype (`research/rendering-002/prototype/`) only tested `rgba32Float` at `1280x800` and `2560x1600` and showed a `2.0x–2.2x` speedup. Does fusion still win at `rgba8Unorm` (standard 8-bit SDR browser compositing), at `640x400`, or on `100` overlapping rectangles?
- **Evidence check (`baseline_runs.json`, `scc_runs.json`, N=7 launches x 30 frames):**
  - At `1280x800 d=8 rgba8Unorm`: `compute_multipass_tight` (**0.2918 ms**) and `renderpass_multipass_opt` (**0.4845 ms**) are **3.2× and 1.9× faster** than `compute_fused` (**0.9380 ms**)!
  - At `640x400 d=8 rgba32Float`: `compute_multipass_tight` (**0.4820 ms**) and Hokka SCC `multipass` (**0.5110 ms**) beat `fused` (**0.6941 ms** / **0.6270 ms**).
  - At `1280x800` with `100` overlapping rects (`wide_overlap_100`): `fused` (**2.8734 ms**) and `multipass` (**2.8792 ms**) tie.
- **Verdict:** **Objection upheld.** Fusion is **not** universally faster on GPU time. It wins on GPU time specifically when intermediate surfaces exceed on-chip SLC/tile cache capacity (`rgba32Float` at `1280x800`–`2560x1600`, `2.0x–2.5x` faster). On `rgba8Unorm` or small viewports, SLC-resident multipass wins on GPU time, while fusion's advantage is **zero intermediate scratch allocation** and **2× lower 8-bit quantization error** (`0.0020` vs `0.0044`).

## 2. Challenge to "Zero Intermediate Textures = Zero GPU Memory"
- **Skeptical objection:** Does eliminating `338–551 MiB` of logical scratch allocations actually reduce process `phys_footprint`, or does Metal driver overhead dominate?
- **Evidence check (`scc_runs.json` `task_vm_info.phys_footprint` in isolated processes):**
  - On `nested_d8_2560x1600`: `multipass` `phys_footprint` delta = **595.3 MiB** vs `fused` = **281.1 MiB** (**-314.2 MiB real physical savings**).
  - On `nested_d16_2560x1600`: `multipass` `phys_footprint` delta = **808.5 MiB** vs `fused` = **281.0 MiB** (**-527.5 MiB real physical savings**).
  - However, `fused` still incurs **140–281 MiB** of `phys_footprint` delta (Metal device/pipeline/output texture residency), and `renderpass_multipass_opt` / `tile_local_renderpass` incur ~100 MiB more driver overhead than compute pipelines.
- **Verdict:** **Partial objection upheld, core hypothesis supported.** Zero intermediate textures does not mean zero GPU memory, **but** the real `phys_footprint` savings (`-314 MiB` to `-527 MiB` at 2K `rgba32Float`) are large and directly track the eliminated scratch textures.

## 3. Challenge to "Hokka SCC Compiler Overhead & SoA Confounding"
- **Skeptical objection:** Does the Spatial Compositing Compiler's CPU cost negate GPU savings, and was SoA mixed into the fusion comparison?
- **Evidence check:** Both `Fusion ON` and `Fusion OFF` execute the **exact same `SccPlan`** compiled from `eng.scene` (`compileUs = 5.4–7.1 us` AoS). SoA (`scc_compile_soa`) was measured separately and reduces CPU compile time from `6.2 us` to `3.3 us` (~3 us/frame) independent of fusion.
- **Verdict:** **Objection refuted.** SoA is cleanly separated and CPU compile cost (< 7 us) is negligible (< 0.3% of a 2.5 ms GPU frame).

## 4. Challenge to "4-Browser Footprint Comparison"
- **Skeptical objection:** Comparing `Hokka.app` against Safari, Chrome, and Firefox conflates rendering architecture with process-isolation scope.
- **Evidence check:** `Hokka.app` runs single-process without site isolation or GPU process sandboxing (#19).
- **Verdict:** **Objection upheld.** Browser footprint numbers are strictly scoped to *"single-process developer preview on supported common CSS subset"* and cannot be cited as whole-browser parity.
