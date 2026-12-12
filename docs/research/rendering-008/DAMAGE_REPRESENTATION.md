# Experiment 008 — Minimal Damage Representation Analysis (`DAMAGE_REPRESENTATION.md`)

**Raw data:** `research/rendering-008/benchmarks/results/rep_bench.json`  
**Harness:** `research/rendering-008/engine/rep_bench.c` (`1440×900` viewport, `1,296,000` pixels, `2,000` iterations per representation/workload, zero heap allocations per frame).

---

## 1. Representations Compared

| ID | Representation | Metadata Bytes | Per-Frame Heap Allocs | Update Complexity | Overflow Fallback |
|---|---|---:|---:|---|---|
| **A** | Full viewport (`RepFull`) | `12 B` | `0` | $O(1)$ | Always full |
| **B** | Single bounding rect (`RepBBox`) | `28 B` | `0` | $O(1)$ | Always 1 union rect |
| **C-8** | Bounded rect list (`cap=8`) | `152 B` | `0` | $O(K)$ merge, $O(K^2)$ coalesce | Coalesce / BBox |
| **C-16** | Bounded rect list (`cap=16`) | `280 B` | `0` | $O(K)$ merge, fast $O(K)$ collapse in `host/damage.c` | BBox / full threshold |
| **C-32** | Bounded rect list (`cap=32`) | `536 B` | `0` | $O(K)$ merge | BBox / full threshold |
| **D-64** | Coarse 64×64px dirty bitset (metadata only, **no pixel tiles**) | `72 B` | `0` | $O(\text{tiles touched})$ + scan runs | Full bitset |
| **D-32** | Coarse 32×32px dirty bitset (metadata only, **no pixel tiles**) | `192 B` | `0` | $O(\text{tiles touched})$ + scan runs | Full bitset |

---

## 2. Measured Overestimation, Update Time & Raster Work Avoided

| Workload | Input Rects | Exact Union $q$ | B: Single BBox ($q$ / CPU) | C-16: 16-Rect List ($q$ / CPU) | D-64: 64px Bitset ($q$ / CPU) | D-32: 32px Bitset ($q$ / CPU) |
|---|---:|---:|---:|---:|---:|---:|
| `caret_blink` | 1 | `0.003%` | `0.003%` (`6 ns`) | **`0.003%` (`6 ns`)** | `0.63%` (`24 ns`, `204.8×`) | `0.16%` (`48 ns`, `51.2×`) |
| `hover_pair` | 2 | `0.78%` | `0.91%` (`14 ns`) | **`0.78%` (`16 ns`)** | `2.53%` (`56 ns`, `3.25×`) | `1.42%` (`100 ns`, `1.83×`) |
| `opposite_corners` | 2 | `0.55%` | `94.30%` (`14 ns`, `171.3×`) | **`0.55%` (`15 ns`)** | `1.42%` (`36 ns`, `2.58×`) | `1.11%` (`65 ns`, `2.01×`) |
| `scroll_sticky_nav` | 3 | `16.89%` | `100.00%` (`24 ns`, `5.92×`) | **`16.89%` (`32 ns`)** | `21.78%` (`482 ns`) | `21.78%` (`1222 ns`) |
| `chat_append` | 4 | `4.62%` | `5.93%` (`18 ns`) | **`4.62%` (`24 ns`)** | `9.17%` (`110 ns`) | `7.59%` (`406 ns`) |
| `moderate_12_cells` | 12 | `2.28%` | `44.31%` (`84 ns`, `19.4×`) | **`2.28%` (`124 ns`)** | `11.38%` (`73 ns`) | `7.59%` (`92 ns`) |
| `adversarial_64_scattered` | 64 | `0.71%` | `93.28%` (`160 ns`) | `88.85%` (`12.6 µs`*) | `21.18%` (`164 ns`, 49 runs) | `8.22%` (`197 ns`, 70 runs) |
| `heavy_200_rects` | 200 | `33.48%` | `96.79%` (`561 ns`) | `96.79%` (`9.1 µs`*) | `89.28%` (`926 ns`) | `68.19%` (`1377 ns`) |

*\*Note on overflow optimization:* In `rep_bench.c`, `C-16` used $O(K^2)$ waste-minimizing pairwise coalescing on overflow, which spent `12.6 µs` on `adversarial_64_scattered` and still collapsed to `88.85%`. In production `host/damage.c`, we replaced $O(K^2)$ overflow coalescing with $O(K)$ collapse to a single conservative bounding box (which immediately trips the `q >= 0.40` full-repaint fallback in `< 300 ns`).

---

## 3. Selection Decision (Ponytail & Phase 008.9 Criterion)

1. **Rejected — Representation B (`Single BBox`):** Catastrophically overestimates `opposite_corners` (`0.55% → 94.3%`) and completely destroys sticky-nav scroll reuse (`16.89% → 100.0%`).
2. **Rejected — Representation D (`Coarse Dirty Bitset`):** Overestimates every common low-damage workload by `1.3×–204.8×` (`caret_blink` `204.8×`, `hover_pair` `3.25×`, `moderate_12_cells` `5.0×`) and spends `482–1222 ns` scanning bitset runs on scroll strips (vs `32 ns` for `C-16`). Although `D-32` retains lower pixel area on `adversarial_64_scattered` (`8.22%` vs `88.85%`), it emits `70` disjoint clipped passes — and Phase 008.6 proves that `32–64` clipped Scene IR passes substantially erode speedup due to draw-call and Scene IR traversal overhead. Per Phase 008.9 (*"If a complex damage representation does not materially outperform a simple rectangle list, remove it"*), the bitset is **not** integrated into production.
3. **Selected — Representation C-16 (`HokkaDamageRegion`, `cap=16`, `280 B`):**
   - **1.000× exact (0% overestimation)** across all 6 realistic UI workloads (`caret_blink`, `hover_pair`, `opposite_corners`, `scroll_sticky_nav`, `chat_append`, `moderate_12_cells`).
   - **`6–124 ns`** update cost, zero heap allocations, L1-cache resident (`280 B` for the rect list; `57,648 B = 56.3 KiB` total for `HokkaDamageTracker` including the 1,800-item Scene IR snapshot — verified at compile time with `_Static_assert(sizeof(HokkaDamageTracker) <= 65536)`).

![Minimal Damage Representations](charts/metadata_overhead.svg)
