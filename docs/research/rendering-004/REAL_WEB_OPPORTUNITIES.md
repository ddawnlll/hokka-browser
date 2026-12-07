# Real-World Web Optimization Opportunities (`rendering-004`)

Raw data: `research/rendering-004/benchmarks/results/opportunity_census.json`.  
Chart: [optimization_opportunities.svg](charts/optimization_opportunities.svg).

## 1. Scene IR Census Across W01–W13 and `welcome.html`

| Fixture | Total Items | Rects | Texts | Groups | GPU Eligible? | Avg Out Ops | R1 Pruned | R3 Occluded | R4 Flattened | R5 Folded | C Compile (µs) |
|---|---:|---:|---:|---:|:---:|---:|---:|---:|---:|---:|---:|
| `W01_long_static_text` | 960 | 120 | 840 (87.5%) | 0 | **No** (text) | 4.0 | 928.8 | 0.0 | 0.0 | 0.0 | 4.73 |
| `W02_image_heavy_lazy` | 60 | 20 | 40 (66.7%) | 0 | **No** (text) | 3.2 | 51.8 | 0.0 | 0.0 | 0.0 | 1.48 |
| `W03_deep_nested_opacity` | 504 | 56 | 0 | 224 | **Yes** | 16.0 | 48.0 | 0.0 | **28.0** | 0.0 | 2.50 |
| `W04_sticky_fixed_overlays` | 254 | 52 | 102 (40.2%) | 50 | **No** (text) | 10.2 | 44.2 | 0.0 | 9.8 | 0.0 | 1.90 |
| `W05_occluded_revealed` | 744 | 744 | 0 | 0 | **Yes** | 3.0 | 651.0 | **90.0** | 0.0 | 0.0 | 5.75 |
| `W06_fast_alternating` | 288 | 144 | 0 | 72 | **Yes** | 24.0 | 64.0 | 0.0 | **4.8** | 0.0 | 2.00 |
| `W07_subpixel_transformed` | 180 | 180 | 0 | 0 | **Yes** | 17.2 | 162.8 | 0.0 | 0.0 | 0.0 | 2.06 |
| `W08_scroll_dynamic_opacity` | 128 | 64 | 0 | 32 | **Yes** | 16.0 | 28.0 | 0.0 | 0.0 | 0.0 | 1.84 |
| `W09_scroll_dom_mutations` | 90 | 45 | 45 (50.0%) | 0 | **No** (text) | 5.0 | 80.2 | 0.0 | 0.0 | 0.0 | 1.62 |
| `W10_adversarial_cache_thrash` | 1200 | 1200 | 0 | 0 | **Yes** | 95.0 | 1105.0 | 0.0 | 0.0 | 0.0 | 13.64 |
| `W11_flat_non_reducible` | 240 | 240 | 0 | 0 | **Yes** | 26.0 | 214.0 | 0.0 | 0.0 | 0.0 | 2.52 |
| **`W12_realistic_web_fixture`** | 212 | 61 | **151 (71.2%)** | **0** | **No** (text) | 11.8 | 172.5 | **0.0** | **0.0** | **0.0** | 2.05 |
| **`W13_real_snapshot_wikipedia`** | 1417 | 37 | **1380 (97.4%)** | **0** | **No** (text) | 3.5 | 1355.5 | **0.0** | **0.0** | **0.0** | 4.87 |
| **`welcome.html`** | 59 | 6 | **53 (89.8%)** | **0** | **No** (text) | 4.2 | 14.8 | **0.0** | **0.0** | **0.0** | 1.73 |

## 2. Unvarnished Conclusion
- **Realistic text-dominant web documents (`W01`, `W12`, `W13` Wikipedia TR, `welcome.html`) exhibit `0.0%` algebraic reduction (R2–R5).** Their only active reduction is R1 viewport pruning, which every standard renderer (including `host/scene_painter.c`) already performs.
- Furthermore, because `SCENE_TEXT` (`71.2%–97.4%` of all Scene IR items on realistic pages) and `SCENE_IMAGE` are not yet GPU-rasterized in AR-SCC, **`100%` of realistic web pages fall back to CoreGraphics**.
- **Algebraic reductions (`R3`, `R4`) deliver large gains only on a narrow class of scenes:** deep/nested CSS opacity compositions (`W03`, `W04`, `W06`) and heavily overdrawn opaque-occluded UI layers (`W05`).
- **Implication:** Until Hokka adds GPU glyph/image atlas rendering, AR-SCC cannot justify itself on typical text-and-image web pages; its value is specialized to compositing-heavy UI/app scenes.
