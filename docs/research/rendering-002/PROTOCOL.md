# Experiment 002 — Research Protocol (`rendering-002`)

**Pinned Repository Commit:** `accb4a324da7b9e91dd0f87969f090500bd20cab` (PR #114 `rendering-001` head: `cf5242878647229547a1c51e78e43a64a83401ac`)  
**Research Branch:** `research/rendering-002`  
**Hardware / OS:** Apple M3 Pro (`Mac15,6`, 18 GiB unified memory), macOS 26.1 (`25B78`, `arm64`), Swift 6.2.1 (`swiftlang-6.2.1.4.8`), Battery Power (`lowpowermode = 1`, recorded in `environment.txt`).

## Hypothesis
Compiling CSS compositing (`opacity` groups, overlapping rectangles, rectangular and rounded clips) from Hokka's persistent Scene IR into bounded, pixel-local GPU programs can eliminate intermediate surface allocations and reduce GPU execution time without altering visual semantics — **subject to precision, viewport size, SLC residency, and per-pixel instruction budget.**

## Experimental Controls & Invariants
1. **Architecture Invariants:**
   - **Y5:** Zero duplicate persistent display list. `eng.scene` (`SceneItem[>..]`) remains the single persistent Scene IR; `SccPlan` is a transient per-frame scratch structure.
   - **Y8:** One-way host/trampoline flow; Goose never calls back into C/Metal.
2. **Fair Baselines:**
   - Supplied Metal prototype (`research/rendering-002/prototype/`) preserved unmodified with its raw results.
   - Stronger Metal baselines (`research/rendering-002/baselines/`): `compute_multipass_tight` (tight bounds, 2-texture ping-pong), `renderpass_multipass_opt` (fixed-function hardware blending, tight bounds, scissor rects, 2-texture reuse), `tile_local_renderpass` (single-pass TBDR fragment evaluation), and `compute_fused` (pixel-local).
   - Precision sensitivity: `rgba8Unorm`, `rgba16Float`, `rgba32Float`.
   - Storage sensitivity: `MTLStorageModePrivate` vs `MTLStorageModeShared` (staging readback outside timed region).
3. **Statistical Protocol:**
   - `N = 7` independent process launches per configuration.
   - Rotated execution order on every launch and configuration.
   - `6` warm-up frames + `30` measured frames per launch.
   - Run-level medians, IQR, and p95 reported (not pseudo-independent pooled frames).
   - Physical memory (`task_vm_info.phys_footprint` / `footprint -j`) measured in isolated single-method processes, distinct from logical scratch bytes.
4. **Correctness Gates (Must Pass Before Timing):**
   - Independent Python (`oracle.py`) and C/Swift scalar CPU references.
   - `8/8` WPT-style CSS opacity/clipping reftests (both Fusion ON and Fusion OFF).
   - `20/20` seeded randomized differential tests (`depth = 1..16`), pixel-exact (`diff = 0` in 8-bit PPM, `<= 1e-4` in `rgba32Float`).
5. **Browser Comparison Protocol:**
   - Supported common subset only (`c1_nested_opacity.html`, `c2_scroll_opacity.html`).
   - `Hokka.app` (`HOKKA_JS=1`), `Safari`, `Chrome`, `Firefox` on same Mac, clean profiles, rotated order, `N = 7` independent launches, `footprint -j` process-tree attribution (Safari XPC delta, no double counting).
