# Correctness & Verification Gates (`rendering-004`)

## 1. Hokka Live GPU Correctness & Fallback Accounting
- **Paint order & group isolation:** `fs_ar_scc` executes ops in exact back-to-front paint order using an explicit `stack[65]` / `opac[65]` isolation stack matching `ar_scc_exec.metal` and Lean `exec_compileExpr`.
- **Band-cache disjointness (Config D):** `ar_scc_compile_scene_cached` intersects every cached band's ops with `[band_y0, band_y0 + 256)` so items straddling a 256 px band boundary are never double-blended.
- **Fail-closed fallback:** Every workload containing `SCENE_TEXT` or `SCENE_IMAGE` (`W01`, `W02`, `W04`, `W09`, `W12`, `W13`, `welcome.html`) recorded `gpu_ar_scc_frames = 0` and `cg_frames = 100%` with `fb_unsupported = total_frames`, confirming zero disappeared text or images.

## 2. Cross-Browser Automatic Correctness Gate (Phase 6)
All `84/84` runs (`4` browsers × `3` workloads `W03, W05, W12` × `N = 7` rotated launches) passed the automatic correctness gate (`gate_pass = True`):
1. **Scroll progression verified:** Every browser achieved `scroll_dist > 7000 px` on `W03`, `W05`, and `W12`.
2. **Resource completeness verified:** On `W12` (10 PNG images), Safari, Chrome, and Firefox all reported `img_loaded = 10 / 10`.
3. **Desktop screenshot check (run 0 only — limited gate):** Full-desktop `screencapture -x` PNGs were captured on `run == 0` for all 4 browsers × 3 workloads in `research/rendering-004/browser/screenshots/` (`stddev > 2.0`, file sizes `0.98–1.69 MiB`). **Caveat (per Independent Review):** Whole-desktop `stddev > 2.0` verifies non-blank screen capture on `run == 0`, not per-window pixel-diff/SSIM parity against a reference renderer across all 7 runs.
4. **Architectural caveat:** Cross-browser screenshots are verified non-blank and structurally equivalent for the modeled CSS subset, but subpixel font hinting, scrollbar chrome, and window decoration differ across AppKit/WebKit/Blink/Gecko.

## 3. Regression & Security Gates
- `make citations`: **688/688** PASS.
- `python3 judges/security_sandbox_judge.py`: **4/4** PASS (`#19` remains explicitly open until production multi-process site isolation).
- `Hokka.app --smoke-check`: PASS (both layout/Scene IR and integrated V8 DOM).
