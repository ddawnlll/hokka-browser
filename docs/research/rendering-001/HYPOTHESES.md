# Experiment 001 — Registered Research Hypotheses

Registered prior to benchmark execution against commit `accb4a324da7b9e91dd0f87969f090500bd20cab`.

## H1 — Representation efficiency
- **Statement:** Writing layout output directly into persistent Scene IR (`eng.scene`) may reduce intermediate allocations, memory duplication, and representation conversion costs compared to maintaining a separate display list + retained scene.
- **Test plan:** Measure actual `sizeof(SceneItem_g)` (note: currently AoS in `core/types.goose`, not SoA as proposed in monograph §10b), `eng.scene` allocation/clear behavior in `core/layout.goose`, and memory scaling across `R02`, `R03`, `R04`.

## H2 — Rendering execution efficiency
- **Statement:** Direct GPU execution of scene primitives may reduce CPU rasterization costs and CPU-to-GPU pixel transfers compared with Hokka's existing CPU bitmap bridge (`macos/wgpu_renderer.m` + `host/wgpu_present.c`).
- **Test plan:** Measure total CPU rasterization time (`rasterize_scene_to_buffer`), `wgpu` staging copy + blit + present time (`hokka_wgpu_present_pixels`), and total frame time in `Hokka.app`, and compare in `R16` against an isolated Direct WGSL / Direct Metal prototype rendering equivalent primitives.
- **Pre-registration note:** Because direct GPU execution of Scene IR primitives is **not implemented** in Hokka `accb4a3`, H2 is tested via `R15`/`R16` prototypes and cannot be claimed as shipped Hokka browser performance.

## H3 — Resource lifetime efficiency
- **Statement:** Disposable pixel resources and explicit resource lifetimes (`TAB_FROZEN` dropping GPU textures while keeping Scene IR; `TAB_ONDISK` + `trim_memory()`) may allow Hokka to reclaim memory quickly without unacceptable reconstruction latency.
- **Test plan:** Measure `R05` post-scroll recovery (1s, 5s, 30s), `R10` image budget reclamation, `R12` memory pressure, and `R13` tab lifecycle freeze/on-disk/restore latency in both CLI (`--lifecycle-bench`) and `Hokka.app` GUI.

## H4 — Predictable resource consumption
- **Statement:** A shared CPU/GPU resource budget (`HOKKA_LEDGER`) may make memory consumption more predictable across workloads and tab counts.
- **Test plan:** Compare `hokka_ledger_total_bytes()` against external macOS `footprint` (`phys_footprint`) and `vmmap` across `R01`–`R15` to measure accounting accuracy, unaccounted driver/AppKit/V8 overhead, and variance. The 1 GiB contract is a design objective, not an experimentally established guarantee.

## H5 — Optimization transparency
- **Statement:** A small, explicit Scene IR may make rendering compiler optimizations easier to isolate, inspect, and validate.
- **Test plan:** Audit which passes exist today (`host/scene_painter.c` viewport culling and empty-clip dead-draw elimination; `core/layout.goose` z-sorting and clip intersection) vs unimplemented passes (occlusion culling, layer flattening, batching, damage tracking, resource lifetime analysis), and measure the implemented culling pass on/off in `R16`.

## H6 — Energy and memory trade-offs
- **Statement:** Direct scene rendering (re-rasterizing visible items on demand) may reduce retained pixel memory while increasing repeated GPU/CPU execution costs on small invalidations (`R06`) and continuous scroll (`R05`).
- **Test plan:** Measure `R06` (small blinking cursor / timer / button on a complex static page) and `R05` across `Hokka.app`, Chrome, Firefox, and Safari to determine when selective raster/picture caching outperforms full-viewport re-rasterization.

## H7 — Architectural simplicity
- **Statement:** A smaller number of representations may reduce implementation complexity.
- **Test plan:** Measure actual LOC, subsystem boundaries, and representation conversions in Hokka (`core/` + `host/` + `macos/`) and evaluate whether complexity is genuinely eliminated or transferred into `core/layout.goose` (in-place scene mutation/sorting/clipping), `macos/wgpu_renderer.m` (per-frame CoreText `NSAttributedString`/`CTLineRef` creation), or deferred features.
