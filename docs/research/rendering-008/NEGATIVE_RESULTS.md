# Experiment 008 — Negative Results (`NEGATIVE_RESULTS.md`)

Experiment 008 explicitly committed to reporting negative results, rejected designs, and cases where incremental damage fails to pay for itself. Below are every measured negative or nuanced outcome across Phases 008.3–008.8.

---

## 1. Coarse Dirty-Region Bitset Rejected (`Phase 008.3`)
- **Finding:** Although a 32px/64px dirty-region bitset uses only `72–192 B` of metadata (zero pixel tiles), it overestimates damage on every realistic low-damage UI pattern by **`1.3×–204.8×`** (`caret_blink` `0.003% → 0.63%`, `hover_pair` `0.78% → 2.53%`, `moderate_12_cells` `2.28% → 11.38%`), and spends `482–1,222 ns` scanning horizontal runs on scroll strips (vs `32 ns` for the 16-rect list).
- **Decision:** Removed from the production integration path per Phase 008.9 (*"If a complex damage representation does not materially outperform a simple rectangle list, remove it"*).

## 2. Single Bounding Rectangle Fails Severely on Disjoint Updates (`Phase 008.3`)
- **Finding:** Representation B (`28 B`) collapses `opposite_corners` from `0.55% → 94.30%` (`171.3×` overestimation) and `scroll_sticky_nav` from `16.89% → 100.00%`, completely erasing incremental gains whenever a sticky header coexists with a bottom scroll strip.

## 3. Unconditional Incremental Redraw Regresses Above $q \approx 0.40\text{–}0.64$ (`Phase 008.6`)
- **Finding:** On Wikipedia TR (`2880×1800` `@2x`, `19.78 MiB` framebuffer), strided row-by-row partial staging copy combined with clipped CoreGraphics setup causes unconditional partial redraw to run slower than full repaint (`0.58×–0.82×` latency, `+7.1%` to `+17.5%` energy) in the high-coverage regime $q \in [0.50, 0.80]$.
- **Fix Applied:** Lowered the default fallback threshold (`HOKKA_DAMAGE_DEFAULT_FALLBACK_RATIO`) from `0.65` to **`0.40`**, staying strictly inside the profitable region across both warm and cold cache regimes.

## 4. 1% Damage Does NOT Yield 100× Speedup (`Phase 008.6`)
- **Finding:** At $q = 1.0\%$ on Wikipedia TR (`1,406` items), incremental rendering achieves **`13.34×`** (not `100×`), capped by Amdahl's Law on fixed snapshot-diff analysis cost (`A = 71 µs`, asymptotic ceiling $F / A \approx 16\times$).

## 5. CPU Scroll-Shift (`memmove`) Breaks Even or Loses on Fast-Rasterizing Pages (`Phase 008.6`)
- **Finding:** Shifting a `20.74 MiB` (`2880×1800`) BGRA8 buffer via `memmove` costs **`430–517 µs`**, and without allocating a second `20.74 MiB` GPU texture, the shifted CPU buffer still performs a full staging upload (`~546 µs`). On lightweight pages where full rasterization already takes `< 700 µs`, scroll reuse yields `0.93×–1.08×` (break-even to `-7%` slower). On real dense web pages (`F01_wikipedia_tr` `6.86 ms`, `F06_long_scroll_doc` `3.43 ms`, `F09_sticky_nav` `3.22 ms`), CPU scroll reuse still delivers **`-38.4%` to `-84.7%`** wall latency reduction and **`-50.1%` to `-78.0%`** energy reduction.

## 6. Global Layout Reflow (`F12_rapid_layout_mut.html`) Regresses Wall p50 by `+9.4%` (`Phase 008.8`)
- **Finding:** When a top banner dynamically changes height every frame, all 28 flow rows below it shift vertically, triggering `q = 1.0` full-repaint fallback every frame. On this fast `1.65 ms` page, damage analysis + fallback bookkeeping adds **`+9.4%`** wall latency (`1,654 µs → 1,810 µs`), though energy was `-10.8%` (`990.6 → 883.4 mJ`).

## 7. Damage Analysis p95 Exceeds 100 µs on Large Text-Heavy Documents (`Phase 008.8`)
- **Finding:** While 12 of 14 workloads meet our preregistered `< 100 µs` analysis p95 target (`2–91 µs`), two large text-heavy documents exceed `100 µs`: `F01_wikipedia_tr.html` (**`122.0 µs`** p95, `1,406` items) and `F06_long_scroll_doc.html` (**`173.0 µs`** p95, `> 1,000` paragraph text items). Hashing UTF-8 text bytes inside every visible/offscreen `SCENE_TEXT` item on every scroll tick dominates this cost — even when `eng.scene_dirty == false` and the Scene IR itself did not change!
- **Clear Next Engineering Improvement:** Exposing a monotonic `scene_revision: u64` from Goose `layout_document()` would let scroll-only frames skip re-hashing unchanged text bytes completely (dropping `F01`/`F06` scroll analysis from `122–173 µs` to `< 5 µs`). We intentionally did not add this mid-experiment so preregistered results remain uncontaminated.

## 8. Positional Scene Diff Overestimates Mid-List Insertions/Deletions (`Phase 008.5`)
- **Finding:** In `diff_test.c`, positional index comparison overestimates `insertion` by `6.35×` and `deletion` by `9.08×` whenever an element is inserted or removed mid-list (shifting tail indices). This preserves 100% soundness (`0` mismatches) in `O(N)` time and `< 58 KiB` memory without hash-table allocations, at the cost of extra repainted area on structural mid-list mutations.

## 9. Retained `page_tex` Blit & Metal UMA Footprint Overhead (`Phase 008.7` & `008.8`)
- **Finding:** On `F15_arscc_full_anim.html` (`q = 100%` fallback), `HOKKA_DAMAGE=1` on `gpu_raw`/`gpu_arscc` renders into retained `page_tex` and then blits to the swapchain (so `page_tex_valid` stays warm), adding `+273–889 µs` CPU encode overhead vs direct-to-swapchain `A/B` (though GPU execution time `56.9 ms` vs `58.6 ms` and energy `643.8 mJ` vs `751.5 mJ` did not regress). In addition, actively faulting `page_tex` on Apple Silicon Metal UMA raises resident `peak_fp_mb` by **`+12.1 to +15.3 MiB`** (`F10`: `323.0 → 336.6 MiB` GPU, `278.6 → 293.9 MiB` CG; 60s `F01`: `316.6 → 330.6 MiB`).
- **60s Tail Spikes:** On 60-second scroll endurance, isolated single-frame `max_ms` spikes rose from `6.75 → 16.10 ms` (`F06`) and `7.16 → 32.26 ms` (`F01`), an open tail-latency investigation item even though median frame latency dropped and energy fell `67.3%–79.6%`.
