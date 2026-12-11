# Experiment 008 — Bit-Exact Differential Testing & WPT Verification (`DIFFERENTIAL_TESTS.md`)

**Raw data:** `research/rendering-008/benchmarks/results/diff_test.json`  
**Harnesses:**
1. `research/rendering-008/engine/diff_test.c` (compiled with `-O2 -Wall -Wextra -fsanitize=address,undefined` — ASan + UBSan clean).
2. `research/rendering-008/engine/live_scene_diff.c` (linked directly against production `host/damage.c`, `host/scene_painter.c`, `core/image.c`, and Goose `build/libhokka_core.a`).

---

## 1. Summary Verdict

| Suite | Transitions / Steps | Byte Mismatches (`memcmp`) | Soundness Violations ($D \not\subseteq \hat{D}$) | Oracle Negative Controls Caught |
|---|---:|---:|---:|---:|
| Randomized multi-frame chains (`seed=0xE008202612345678`, 120 chains × 100 steps) | `12,000` | **`0`** | **`0`** | `5 / 5` |
| Adversarial & held-out multi-frame chains (40 chains × 50 steps) | `2,000` | **`0`** | **`0`** | — |
| Live Hokka Core + `host/damage.c` + 7 real fixtures + 8 upstream WPT CSS reftests + live DOM mutation + highlight set/move/clear + subpixel drift + image generation test | `126` | **`0`** | **`0`** | — |
| **Total** | **`14,126`** | **`0`** | **`0`** | **`5 / 5`** |

All `W × H × 4` output bytes are compared via full-buffer `memcmp` after **every single transition** against an independent full-frame canonical evaluator using identical integer-exact premultiplied `RGBA8` arithmetic (`over_chan8(s, d, sa) = min(255, s + (d * (255 - sa) + 127) / 255)`).

---

## 2. Per-Mutation-Class Breakdown (`diff_test.c`, 14,000 Transitions)

| Mutation Class | Transitions | Mismatches | Actual Changed Pixels $D(S,S')$ | Computed Damage $\hat{D}$ | Overestimation Ratio ($\hat{D}/D$) |
|---|---:|---:|---:|---:|---:|
| `movement` | 807 | 0 | `3.10%` | `5.20%` | `1.68×` |
| `insertion` | 808 | 0 | `3.31%` | `21.03%` | `6.35×` |
| `deletion` | 783 | 0 | `2.13%` | `19.34%` | `9.08×` |
| `color_opacity` | 773 | 0 | `2.33%` | `3.22%` | `1.38×` |
| `transparent_overlap` | 839 | 0 | `4.15%` | `6.03%` | `1.45×` |
| `z_order` | 834 | 0 | `0.57%` | `5.57%` | `9.80×` |
| `clip_change` | 778 | 0 | `1.50%` | `3.83%` | `2.56×` |
| `int_scroll` | 833 | 0 | `90.54%`* | `90.54%`* | `1.00×` |
| `frac_scroll` | 762 | 0 | `8.06%` | `83.64%` | `10.38×` |
| `sticky_fixed_scroll` | 803 | 0 | `29.21%`* | `29.24%`* | `1.00×` |
| `image_replace` | 782 | 0 | `0.66%` | `0.79%` | `1.19×` |
| `text_font_load` | 762 | 0 | `2.91%` | `4.83%` | `1.66×` |
| `resize_dpr` | 790 | 0 | `79.31%` | `87.51%` | `1.10×` |
| `surface_loss` | 798 | 0 | `100.00%` | `100.00%` | `1.00×` |
| `gpu_backpressure` | 848 | 0 | `2.74%` | `6.55%` | `2.39×` |
| `adversarial_heldout` | 2,000 | 0 | `16.86%` | `59.85%` | `3.55×` |

*\*For scroll transitions where viewport content translates across pixels, actual_pct equals the non-reusable exposed/overlay pixel set.*

### Key Observations from Differential Data
- **Positional diff overestimation on mid-list insertion/deletion (`6.35×` / `9.08×`):** Because Hokka's zero-allocation `O(N)` snapshot compares `SceneItem[i]` positionally in canonical paint order, inserting or deleting a node mid-list shifts subsequent indices and conservatively damages shifted tail bounds. This is **100% sound** (0 mismatches) while staying under `64 KiB` and `0` allocations, at the cost of higher overestimation on structural mid-list mutations.
- **Fractional scroll (`10.38×` overestimation by design):** At `dpr=1`, a `0.5 px` scroll conservatively triggers full repaint (`100%` damage), avoiding subpixel sampling drift; at `dpr=2`, a `0.5` logical px scroll equals an exact `1.0` physical px integer shift and is legally reused!
- **Negative-Control Oracle Verification (`5 / 5` caught):** Disabling old-bounds damage, deleted-object damage, blur radius dilation, fractional-scroll fallback, or invalid-swapchain invalidation each immediately produced a non-zero `memcmp` failure, proving the oracle catches subtle single-pixel bugs.
- **Non-Associative `RGBA8` Triplet Preservation:** Adversarial chains explicitly embedded the Lean non-associative witness `⟨255,0,0,255⟩`, `⟨1,0,0,128⟩`, `⟨1,0,0,128⟩` beneath shadows, backdrop blurs, and isolated opacity groups; zero mismatches occurred across 2,000 compound transitions.

---

## 3. Live Hokka Core & Upstream WPT CSS Reftests (`live_scene_diff.c`)

Tested production `host/damage.c` + `host/scene_painter.c` + `core/image.c` + `libhokka_core.a` across:
- **7 pinned repo fixtures:** `welcome.html`, `web_bench_docs.html`, `wikipedia_tr_anasayfa.html`, `layout_box_model.html`, `W01_long_static_text.html`, `W04_sticky_fixed_overlays.html`, `W12_realistic_web_fixture.html`.
- **8 upstream WPT CSS reftests** (`.toolchain/wpt/css/`): `background-clip-color-repaint{,-ref}.html`, `document-canvas-remove-body{,-ref}.html`, `background-attachment-margin-root-001{,-ref}.html`, `block-container-block-end-collapsed-margins-ref.html`, `block-container-non-adjoining-item-ref.html`.
- **Scroll sequence per fixture:** `0 → 32 → 64 → 128 → 128.5 (fractional fallback) → 160 → 96 → 0`.
- **Live DOM mutation test:** Mutating `#box` inline style + text via `hokka_dom_set_attr` + `hokka_dom_set_text` + `hokka_layout` produced **`mut_q = 0.80%` (`0.0080`)** damaged coverage (including conservative CoreText/border padding) with **`0` byte mismatches**.
- **DevTools highlight & subpixel-drift tests:** Verified `hokka_paint_set_highlight` set → move → clear never returns a false `is_no_op` (`0` mismatches), and verified a `0.0005 px` fractional scroll immediately triggers `HOKKA_DAMAGE_FALLBACK_FRACTIONAL_SCROLL` (eliminating cumulative subpixel drift).
- **Image generation test:** Verified `hokka_image_adopt` (`g1 > 0`), `hokka_image_replace_rgba` (`g2 > g1`), and `hokka_image_evict` (`g3 == 0`).
- **Result:** `126 / 126` steps passed with **`0` byte mismatches**, `avg_analysis_us = 13.9 µs`, `sizeof(HokkaDamageTracker) = 57,648 B`.

*(Note on native platform rendering: Bit-exact differential testing isolates compositing and clipped-redraw equivalence using an identical deterministic rasterizer; on native macOS CoreText/CoreGraphics, subpixel glyph anti-aliasing and descender overhang are conservatively guarded by `32 logical px` X and `max(8, 0.40 * font_size)` Y padding in `host/damage.c` matching `host/scene_painter.c`.)*

![Actual vs Conservative Damage](charts/actual_vs_conservative_damage.svg)
