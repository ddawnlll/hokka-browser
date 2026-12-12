# Experiment 008 follow-up — Damage analyzer v2 (`DAMAGE_V2.md`)

**Code:** `host/damage.{h,c}` (v2), `research/rendering-008/engine/damage_bench.c`, `research/rendering-008/engine/damage_fuzz.c`
**Raw data:** `research/rendering-008/benchmarks/results/damage_v2_bench_{v1,v2,v2_moves}.jsonl`, `damage_v2_frames_*.csv`, `damage_v2_fuzz.txt`, environment in `damage_v2_env.json`
**Base:** PR #215 head `64c2e106` (v1 = `host/damage.c` at that SHA)

Experiment 008 left five measured gaps in v1 (`NEGATIVE_RESULTS.md` §7, §8, `LIMITATIONS.md` §2): positional diffing overestimates mid-list inserts and deletes, every off-screen text run is re-hashed on every frame, documents past 1,800 items always repaint in full, any selection or DevTools highlight change repaints in full, and an overflowing region collapses to one box. v2 removes all five without changing the public API or the 64 KiB budget, and adds an opt-in pixel move.

---

## 1. What changed

| v1 | v2 | Why it is still sound |
|---|---|---|
| Snapshot of **every** Scene IR item (cap 1,800) | Snapshot of **visible tokens** only (cap 1,000; densest fixture uses 324) | An item whose footprint misses the viewport paints no viewport pixel. |
| Byte-at-a-time FNV over every text run, every frame | Text hashed only for visible items, 8 bytes per step | Same keys, fewer bytes. Each mixing step is a bijection, so a single changed word cannot collide. |
| Positional diff: item *i* vs item *i* | Order-preserving two-pointer match with a bounded resync window | Any non-crossing match of equal tokens is sound: a pixel outside the damage sees the same tokens in the same order in both frames. |
| Opacity groups compared positionally | Group **begin and end** are tokens; the end token's footprint is the whole group | If a child changes group, an unmatched bracket damages the group's bounds. |
| Selection / highlight change → full repaint | Overlays are tokens painted last | Diffed like any other token. |
| Overflow → one bounding box | Merge only when waste ≤ ~1 % of the viewport; overflow merges the cheapest pair; exact union area | Rects may overlap; every consumer repaints a rect idempotently. |
| — | **Pixel move** (opt-in `tracker->allow_moves`): content that slid by an integer offset is copied, not repainted | A token's shape key includes its sub-pixel phase; static tokens over the copy must paint one constant colour at both ends of the copy, or the copy is trimmed until they do; deleted tokens under the copy source are damaged where they land. |

`sizeof(HokkaDamageTracker)` = 64,040 B (≤ 65,536, `_Static_assert`). Zero heap allocations; about 22 KiB of stack during analysis.

## 2. Results (Linux x86-64 VM, real Goose core, CPU reference painter)

Host: Intel Xeon @ 2.30 GHz, 2 vCPU, GCC 13.3 `-O2 -march=native`; viewport 1020×800 at scale 1; 24 frames per workload; analysis time is the median of 5 dry runs per frame. **This is not the M3 Pro and not CoreGraphics:** absolute times differ from `DAMAGE_ECONOMICS.md`, only the v1/v2 ratios carry over.

| Workload | Items | Analysis p50 v1 → v2 (µs) | Painted area v1 → v2 | v2 + move | Full frames v1 → v2 (+move) |
|---|---:|---:|---:|---:|---:|
| F01 Wikipedia TR scroll | 1,434 | 54.3 → **17.6** | 9.0 % → 9.0 % | 9.0 % | 1 → 1 |
| F02 docs scroll | 682 | 37.0 → **9.5** | 9.0 % → 9.0 % | 9.0 % | 1 → 1 |
| F03 GitHub UI | 233 | 12.2 → **6.8** | 0.7 % → 0.7 % | 0.7 % | 0 → 0 |
| F06 long doc scroll | 720 | 76.0 → **8.8** | 9.0 % → 9.0 % | 9.0 % | 1 → 1 |
| F07 text editor | 37 | 4.0 → 2.3 | 8.2 % → **4.2 %** | 4.2 % | 1 → 0 |
| F09 sticky scroll | 282 | 24.6 → **4.1** | 9.0 % → 9.0 % | 9.0 % | 1 → 1 |
| F10 animated opacity | 324 | 6.7 → 9.0 | 2.3 % → 2.3 % | 2.3 % | 0 → 0 |
| F12 rapid layout mutation | 58 | 2.9 → 2.2 | 100 % → 100 % | **13.1 %** (85 % copied) | 24 → 24 (**0**) |
| F14 adversarial 64 cells | 64 | 3.1 → 5.7 | 100 % → **20.7 %** | 20.7 % | 24 → **0** |
| F15 36 opacity groups | 216 | 5.7 → 8.6 | 100 % → 100 % | 100 % | 24 → 24 |
| X02 editor: insert line (20.8 px pitch) | 60 | 5.2 → 2.7 | 32.0 % → 32.0 % | 32.0 % (move refused: fractional offset) | 3 → 3 |
| X03 selection drag | 682 | 35.5 → **9.6** | 100 % → **1.4 %** | 1.4 % | 24 → **0** |
| X04 long article scroll | 2,401 | 0.1* → 26.7 | 100 % → **9.0 %** | 9.0 % | 24 → **1** |
| X05 long article edit | 2,397 | 0.1* → 26.4 | 100 % → **18.2 %** | 18.2 % | 24 → **3** |
| X06 editor: insert line (20 px pitch) | 84 | 7.9 → 2.9 | 35.9 % → 35.9 % | **3.7 %** (23.7 % copied) | 4 → 4 (**0**) |

\* v1 does no analysis on X04/X05: past 1,800 items it marks the surface invalid and repaints every frame.

All workloads are in `damage_v2_bench_*.jsonl`; on F04, F05, F08, F11, F13 and X01 the painted area is identical and analysis time moves by at most 1.2 µs. F10/F15 are 2–3 µs slower: they keep 216–324 visible tokens and v2 does one extra pass over them.

## 3. Soundness evidence

| Check | Frames | Mismatches |
|---|---:|---:|
| `damage_bench` (21 workloads × 24 frames, v1 / v2 / v2+move) | 1,512 | **0** |
| `damage_fuzz` random DOM mutations, v2 (seeds 101–104, 301–302) | 13,500 | **0** |
| `damage_fuzz` with moves (seeds 201–204, 401–402; 727 move frames) | 13,500 | **0** |
| PR #215 `live_scene_diff.c` on Linux, v2 (WPT files absent here: 54 steps) | 54 | **0** |
| ASan + UBSan: bench (21 workloads) + fuzz (640 frames) | 1,144 | **0**, no sanitizer reports |

The fuzzer mutates text, style (colour, integer and fractional sizes, opacity 0 / 0.5, border, radius, margin), inserts and removes nodes, scrolls by integer and fractional deltas, drags selections and moves the DevTools highlight, and compares every incremental frame byte-for-byte with a full repaint.

## 4. Findings outside the analyzer

1. **The reference painter was not translation-invariant.** Integer scroll reuse needs an item shifted by *k* pixels to paint exactly the same pixels shifted by *k*. Two f32 effects break that by one pixel row: summing `y + h` in f32 (F06, scroll 120 → 160), and `host/scene_painter.c` passing `it.y_g - scroll_y` as f32, which rounds for items above the viewport (6.8 − 28 in fuzz seed 104). Anti-aliased rasterizers (CoreGraphics) are insensitive to such 1e-6 px shifts; hard-edged CPU painters are not. `damage_bench.c` computes edges in double with a 1e-4 px snap. `live_scene_diff.c` has the same f32 sum and is lucky with its scroll values. A painter API that passes document coordinates plus a double scroll offset would remove the issue at the source.
2. **`hokka_image_adopt()` is declared in `core/image.h` but defined only on macOS.** Linux has the same logic as the static `adopt_decoded_rgba()`. `live_scene_diff.c` links on Linux only with a shim.
3. **Moves need whole-pixel offsets.** F07 lines are 20.8 px tall, so inserting a line moves the lines below by a fractional offset and v2 correctly refuses to copy them. Pixel-snapping block positions in layout would make such moves copyable; that is a layout decision, not an analyzer one.

## 5. Limitations / BLOCKED

- **macOS (M3 Pro, CoreGraphics, WebGPU): BLOCKED here.** No v2 numbers on the Experiment 008 hardware. The macOS renderer needs no change for v2 (same API). Moves stay off (`allow_moves = 0`) until `macos/wgpu_renderer.m` applies `has_move` (one `hokka_damage_move_bgra` call after the scroll shift, plus uploading `move_dest`); the WebGPU AR-SCC path cannot copy within `page_tex` and keeps moves off.
- **Windows / Linux native shells:** not run.
- **Formal:** the Lean development in `research/rendering-008/formal/` models v1. The order-preserving token match, the group-end token and the move rule are argued in the `host/damage.c` header and checked empirically (§3), not kernel-verified.
- The harness painter approximates glyphs with a dot pattern that overhangs its box by 3–4 px; the analyzer's glyph pads (32 px X, max(8, 0.4·font) Y) were not re-calibrated.

## 6. Reproduce

## 7. Post-review fixes (macOS verification, 2026-12-12)

An independent review of this PR (head `0b8c3d3`) found demonstrated correctness holes that the Linux bench cannot see. Fixed in `2f630ab3` (`host/damage.c`, `host/scene_painter.c`, `research/rendering-008/engine/live_scene_diff.c`); the Linux numbers in §2 are unchanged provenance for `0b8c3d3`, and this section is the macOS evidence for `2f630ab3` on top of it:

| Finding | Fix | Demonstration at `0b8c3d3` |
|---|---|---|
| Painter text cull pad (`4 + border`) erased unchanged descender ink inside a damage rect below the box | Text `pad_y = max(8, 0.40·font) + border` in `host/scene_painter.c`; groups cull by scanned descendant margins | 48px/1.0 run + neighbour 10px below recolours: incremental ≠ full (descender rows erased) |
| Analyzer edges in f32: clip edge `275.0` vs real `275.00045` (painter paints row 276, footprint excluded it) | All footprint/uniform/overlay edges in double from f32 inputs, expanded/shrunk by 1 physical pixel; shape phase and `check_reuse` in double | Arithmetic above; f32 clip/edge sums at large offsets |
| Scroll reuse assumed painter translation invariance; f32 painter edges flip rows (y=12.8, h=19.2, scroll 0→28: `ceilf` edge 32→5, expected 4) | Exact-shift gate: reuse refused (full repaint, tokens still committed) when any visible item's f32 painter-model pixel edges do not translate by exactly the scroll delta | Live harness mismatch at scroll 28 (stale white row vs painted red row) |
| Group tokens used bounds+4, undercovering child overhang | END/BEGIN footprints are bounds ∪ descendant footprints | Opacity change with matched child at group edge |
| NaN reaching `(int32_t)floorf(NaN)`; BGRA helper overflow | Double clamps widen on NaN; int64 magnitudes/intervals in BGRA helpers | Latent UB by inspection |

Regression steps for the descender and edge-flip cases are committed in `live_scene_diff.c` (58 steps). Verification on Apple M3 Pro, macOS 26.1 arm64, Apple clang 17.0.0, at `2f630ab3`: `live_scene_diff` 58 steps 0 mismatches; `damage_bench` 21 workloads × {moves off, moves on} 0 mismatches; `damage_fuzz` seeds 101–104, 201–204 (moves), 301–302 (integer), 401 (integer+moves) 0 mismatches; `diff_test` 14,000 transitions 0 mismatches; ASan+UBSan (bench 21 workloads, live 58 steps, fuzz 540 frames) clean on harness+damage objects (core archive uninstrumented); `make citations` PASS (1017). Cost of the gate: scroll workloads with fractional edges take ~1 extra full-repaint frame per 24 (F01/F06/X04 mean painted area 9.0%→12.9%); analysis p50 +0–3 µs (group scans on F10/F15).

Residual limitations, honestly bounded: (1) the gate guarantees pixel-edge translation for hard-edged painters; anti-aliased CoreGraphics coverage can still differ by ≤1/255 on edge pixels when the f32 origin differs from the real origin by ~1e-4 px — invisible, but byte-exactness against CG is not claimed. (2) `damage_bench`/`damage_fuzz` still run scale 1.0 and `scroll_x = 0` only; scale-2 and horizontal reuse are covered by code inspection and the native smoke tests at integration, not by these harnesses. (3) Fuzz seed 402 (integer+moves) aborts on macOS in the pre-existing CoreText shaper (`fatal:` in `core/shaper.c` on a split UTF-8 layout slice, during layout, before any damage code) — recorded as a harness/platform limitation at both `0b8c3d3` and `2f630ab3`, not a damage mismatch. (4) Pixel moves remain disabled in every native renderer (`allow_moves` is set only by the bench/fuzz env gates); native scroll reuse and damage repaint are the only enabled paths. (5) The Lean development still models v1; v2 remains empirical (§5).

---

```sh
make core                                  # Linux: needs libharfbuzz-dev, libfreetype-dev, libpng-dev
cc -O2 -march=native -Ibuild -Ihost -Icore research/rendering-008/engine/damage_bench.c host/damage.c \
   host/scene_painter.c build/libhokka_core.a -lharfbuzz -lfreetype -lpng -lz -lm -o /tmp/damage_bench
/tmp/damage_bench                          # v2; DAMAGE_BENCH_ALLOW_MOVES=1 enables moves
# v1: same command with the PR #215 head damage.{h,c} and -DDAMAGE_BENCH_V1
cc -O2 -march=native -Ibuild -Ihost -Icore -Iresearch/rendering-008/engine research/rendering-008/engine/damage_fuzz.c \
   host/damage.c host/scene_painter.c build/libhokka_core.a -lharfbuzz -lfreetype -lpng -lz -lm -o /tmp/damage_fuzz
/tmp/damage_fuzz 101 15 150                # seed, documents, frames; DAMAGE_FUZZ_INTEGER=1 for whole-pixel layouts
```
