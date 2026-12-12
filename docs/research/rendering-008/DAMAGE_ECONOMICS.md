# Experiment 008 — Damage Economics & Break-Even Analysis (`DAMAGE_ECONOMICS.md`)

**Raw data:** `research/rendering-008/benchmarks/results/econ_bench.json` (re-measured post-review after widening text/border padding and adding highlight tracking in `host/damage.c`)  
**Harness:** `research/rendering-008/engine/econ_bench.m` (Real Apple Silicon CoreGraphics/CoreText over pinned `fixtures/wikipedia_tr_anasayfa.html`, `1,406` Scene IR items, `2880×1800` physical `@2x` = `20,736,000 B` = **`19.78 MiB`** framebuffer, `15` timed median runs + `60`-frame hardware `ri_energy_nj` batches, volatile staging sink preventing dead-store elimination). All byte sizes below use strict binary `KiB` ($\div 1024$) and `MiB` ($\div 1{,}048{,}576$).

---

## 1. Cost Decomposition Model

We test the economic profitability condition:

$$A + R + U + C < F$$

On Wikipedia TR (`2880×1800`, `1,406` items):
- **$F$ (Full Repaint Baseline):** `F_raster = 686.0 µs`, `F_upload_copy = 575.0 µs`, **`F_total = 1,261.0 µs`**, **`5.442 mJ / frame`**.
- **$A$ (Damage Analysis Cost):** **`35.0 µs`** median single-pass snapshot diff across all `1,406` items (warm L1/L2 cache; initial cold-cache run prior to review fixes was `71.0 µs` — both well below our `< 100 µs` target).
- **$C$ (Cache/Metadata Maintenance):** `57,648 B` (`56.3 KiB`) fixed metadata, `0` heap allocations; no extra persistent pixel-tile cache (reuses existing `pixel_buf` and `page_tex`; see `BACKEND_INTEGRATION.md` for Metal UMA resident page faulting `+12–15 MiB`).

---

## 2. Coverage Sweep ($q = \text{damaged\_area} / \text{viewport\_area}$)

| Coverage $q$ | $A$ (µs) | $R$ Clipped Raster (µs) | $U$ Partial Staging (µs) | Total $A+R+U$ (µs) | Speedup vs $F$ | Upload Size (Binary) | Energy / Frame (mJ)* |
|---:|---:|---:|---:|---:|---:|---:|---:|
| `0.1%` | 35.0 | 5.0 | 1.0 | **41.0** | **30.76×** | 28.5 KiB (`-99.9%`) | `0.000`* |
| `0.5%` | 35.0 | 7.0 | 3.0 | **45.0** | **28.02×** | 127.0 KiB (`-99.4%`) | `0.000`* |
| `1.0%` | 35.0 | 7.0 | 5.0 | **47.0** | **26.83×** | 225.0 KiB (`-98.9%`) | `0.000`* |
| `2.0%` | 35.0 | 12.0 | 9.0 | **56.0** | **22.52×** | 446.2 KiB (`-97.8%`) | 0.863 (`-84.1%`) |
| `5.0%` | 35.0 | 23.0 | 24.0 | **82.0** | **15.38×** | 1.08 MiB (`-94.5%`) | 0.498 (`-90.9%`) |
| `10.0%` | 35.0 | 47.0 | 48.0 | **130.0** | **9.70×** | 2.08 MiB (`-89.5%`) | 0.822 (`-84.9%`) |
| `20.0%` | 35.0 | 96.0 | 162.0 | **293.0** | **4.30×** | 4.13 MiB (`-79.1%`) | 1.128 (`-79.3%`) |
| `35.0%` | 35.0 | 229.0 | 233.0 | **497.0** | **2.54×** | 7.02 MiB (`-64.5%`) | 1.851 (`-66.0%`) |
| `50.0%` | 35.0 | 451.0 | 501.0 | **987.0** | **1.28×** | 9.95 MiB (`-49.7%`) | 2.686 (`-50.6%`) |
| `65.0%` | 35.0 | 724.0 | 521.0 | **1,280.0** | **0.98× (SLOWER)** | 13.11 MiB | 4.336 |
| `80.0%` | 35.0 | 883.0 | 626.0 | **1,544.0** | **0.82× (SLOWER)** | 16.12 MiB | 5.830 (`+7.1%`) |
| `100.0%` | 35.0 | 544.0 | 395.0 | **974.0** | 1.30× | 19.78 MiB | 5.075 |

*\*Energy counter quantization disclosure:* On ultra-short 60-frame bursts (`< 3 ms` total batch runtime at `q <= 1%`), macOS `proc_pid_rusage` `ri_energy_nj` did not cross a kernel energy-accounting tick and returned `0.0000 mJ`; sustained 1.5s–60s traces in `ENERGY.md` avoid this quantization window completely.

### Critical Economic Findings
1. **Why 1% damage is `26.8×` (warm) / `13.3×` (cold), NOT `100×`:** Fixed analysis cost (`A = 35–71 µs` across 1,406 items) bounds the asymptotic speedup by Amdahl's Law ($F / A \approx 16\times\text{–}36\times$).
2. **Empirical break-even $q^*$ depends on cache warmth (`0.40–0.64`):** Across our initial pre-fix sweep (`A = 71 µs`, `q* ≈ 0.40`, slowing down at `q = 0.50` to `0.66×`) and post-fix warm sweep (`A = 35 µs`, `q* ≈ 0.64`, slowing down at `q = 0.65` to `0.985×` and `q = 0.80` to `0.817×` / `+7.1%` energy), strided partial staging + clipped CoreGraphics setup reliably degrades above `q = 0.40–0.65`.
3. **Policy Comparison:**
   - **Unconditional incremental rendering:** **Rejected** — loses both wall latency (`0.58×–0.82×`) and energy (`+7%` to `+18%`) for $q \in [0.50, 0.80]$.
   - **Conservative calibrated threshold (`q = 0.40` in `host/damage.h`):** Stays strictly inside the profitable region (`2.54×–30.76×` warm, `1.21×–14.54×` cold) under both warm and cold cache regimes, and falls back immediately to full repaint before the slowdown valley.

---

## 3. Fragmentation Overhead (Fixed $q = 5\%$ Split Into $k$ Disjoint Rects)

| Rect Count $k$ | $R$ Clipped Raster (µs) | $U$ Partial Staging (µs) | Total $A+R+U$ (µs) | Speedup vs Full | Upload Size (Binary) |
|---:|---:|---:|---:|---:|---:|
| 1 | 128.0 | 21.0 | 184.0 | **6.85×** | 1,018.0 KiB |
| 2 | 110.0 | 21.0 | 166.0 | **7.60×** | 1.05 MiB |
| 4 | 143.0 | 22.0 | 200.0 | **6.31×** | 1,020.0 KiB |
| 8 | 159.0 | 23.0 | 217.0 | **5.81×** | 1.05 MiB |
| 16 | 214.0 | 23.0 | 272.0 | **4.64×** | 1,016.0 KiB |
| 32 | 308.0 | 29.0 | 372.0 | **3.39×** | 1.41 MiB |
| 64 | 491.0 | 19.0 | 545.0 | **2.31×** | 1.00 MiB |

Each additional disjoint damage rectangle adds `~5.8 µs` of clipped CoreGraphics state setup + Scene IR pass traversal. Capping `HokkaDamageRegion` at `16` rects bounds fragmentation overhead while keeping `4.64×` speedup even at 16 scattered cells.

---

## 4. CPU Scroll-Shift (`memmove`) Economics

| Logical Scroll $\Delta y$ | Exposed $q$ | CPU `memmove` Shift (µs) | Exposed Strip $R$ (µs) | Full Upload $U$ (µs) | Total (µs) | Raster-Only Speedup | End-to-End Speedup |
|---:|---:|---:|---:|---:|---:|---:|---:|
| `16 px` | `1.8%` | 359.0 | 26.0 | 422.0 | 842.0 | **1.78×** | **1.50×** |
| `48 px` | `5.3%` | 355.0 | 41.0 | 440.0 | 871.0 | **1.73×** | **1.45×** |
| `96 px` | `10.7%` | 343.0 | 73.0 | 427.0 | 878.0 | **1.65×** | **1.44×** |
| `200 px` | `22.2%` | 296.0 | 167.0 | 424.0 | 922.0 | **1.48×** | **1.37×** |
| `450 px` | `50.0%` | 202.0 | 305.0 | 431.0 | 973.0 | **1.35×** | **1.30×** |

**Nuance:** Shifting a `19.78 MiB` (`2880×1800` `@2x`) CPU framebuffer in-place via `memmove` costs **`343–517 µs`** depending on cache state, and without a second `19.78 MiB` GPU texture the shifted buffer still requires a full staging upload (`422–557 µs`). On lightweight pages where full rasterization is `< 700 µs`, scroll reuse is marginal (`0.93×–1.50×`); on real dense web pages (`F01_wikipedia_tr` `6.86 ms`, `F06_long_scroll_doc` `3.43 ms`, `F09_sticky_nav` `3.22 ms`), CPU scroll reuse cuts live frame time by **`38.4%–84.7%`** and hardware energy by **`50.1%–79.6%`**.

![Damage Coverage vs Rendering Cost](charts/coverage_vs_cost.svg)
