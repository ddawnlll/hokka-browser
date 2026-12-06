# Article Data & Publication Eligibility (`ARTICLE_DATA.md`)

**Target Article:** *Re-designing Web Rendering* (Do not publish yet; `READY FOR RESEARCH-IN-PROGRESS ARTICLE ONLY`).

## 1. Claims Safe to Publish (Directly Supported by Reproducible Evidence)
1. **Direct Layout → Scene IR eliminates DisplayList serialization in a single-process engine:** Verified in `core/layout.goose` + `host/scene_painter.c`; 100,000 `inline-block` rects occupy `9.92 MiB` (`104 B/item`) in `eng.scene` (`raw/engine_scaling.json`).
2. **Hokka's current macOS renderer is a CPU CoreGraphics/CoreText + WebGPU fullscreen-blit bridge, not GPU-native primitive execution:** Verified in `macos/wgpu_renderer.m` and `host/wgpu_present.c`.
3. **On macOS `footprint -j`, `Hokka.app` (single-process, JS OFF) uses 89.8–118.0 MiB vs Chrome 158 (256.4–300.6 MiB), Safari 26.1 (247.8–279.9 MiB), and Firefox 161 (885.0–1,066.3 MiB) on static/scroll workloads — narrowing to 209.2 MiB vs Chrome's 481.8 MiB when `HOKKA_JS=1` is enabled (`R06`):** Verified in `raw/gui_cross_browser.csv` with explicit security-isolation caveat.
4. **Summing `ps` RSS across multi-process browsers over-counts shared macOS frameworks by 2×–3.7× compared to Mach `footprint`:** Verified in `raw/gui_cross_browser.csv` (e.g., Chrome `R01`: `1,105.6 MiB` RSS vs `294.0 MiB` `footprint`).
5. **The ~287–291 MB scroll peak in `Hokka.app` (#60 follow-up) is dominated by `178.0 MB` transient Metal/wgpu-native `unmapped (graphics)` memory, `37.9 MB` `IOSurface` triple-buffered drawables, and `12.5 MB` CPU `pixel_buf`:** Verified in `traces/fp_*.json`.
6. **In isolated `R16` microbenchmarks on Apple M3 Pro, Direct WGSL instanced SDF rects (`1.59–8.57 ms`) outperform CPU CoreGraphics + upload (`17.39–289.52 ms`) by 8×–205×, while `cached_texture_blit` (`1.42–2.21 ms`) outperforms direct WGSL on static `N=1,000` scenes:** Verified in `raw/r16_microbench.jsonl`.

## 2. Interesting but Unproven Hypotheses (Discuss as Open Research)
- Whether Direct WGSL + a GPU glyph atlas in `Hokka.app` will preserve sub-160 MiB `phys_footprint` during 120 Hz scrolling under real multi-tab workloads.
- Whether `SceneItem` converted to SoA + dirty-range layout patching yields measurable cache/memory wins on dynamic DOM updates (`R07`).
- Whether Windfoil / Vello Sparse Strips outperform CoreText/Skia for full SVG (`R11`) inside `webgpu.h`.

## 3. Claims We Must Not Make
- **Do NOT claim** Hokka invented retained scene rendering, GPU rendering, damage tracking, culling, or tab freezing (WebRender, RenderingNG, and WebKit already implement these).
- **Do NOT claim** Hokka renders scenes on the GPU today (production `Hokka.app` rasters on CPU via CoreGraphics/CoreText).
- **Do NOT claim** Hokka uses 100× less RAM than Chrome/Firefox in GUI browsing (that ratio came from headless CLI RSS vs multi-process GUI RSS).
- **Do NOT claim** `SceneItem` is SoA or that the 1 GiB multi-tab contract is experimentally proven.
- **Do NOT claim** tile/picture caching is obsolete (`R16` proved `cached_texture_blit` is 5× faster than direct WGSL at `N=1,000` static rects).

## 4. Visualization Dataset Index (`docs/research/rendering-001/`)
- `charts/gui_footprint_comparison.svg` — Native GUI `footprint -j` across `Hokka.app`, Safari, Chrome, Firefox (`raw/gui_cross_browser.json`).
- `charts/r16_backend_comparison.svg` — `R16` CPU CG vs Direct WGSL vs Cached Blit (`raw/r16_microbench.jsonl`).
- `charts/scene_ir_scaling.svg` — `R04` Actual `104 B/item` vs Ledger `76 B/item` (`raw/engine_scaling.json`).
- `raw/hokka_gui_bench.json` + `traces/fp_*.json` — `Hokka.app` scroll & `R15` Mach VM category breakdowns.
- `screenshots/` — Correctness gate captures (`R01`, `R02`, `R05`, `R06`, `R10`).
