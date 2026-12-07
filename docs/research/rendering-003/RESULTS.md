# Experiment 003 — Quantitative Results (`rendering-003`)

**Machine:** Apple M3 Pro (`Mac15,6`, 18 GiB RAM), macOS 26.1 (`25B78`, `arm64`), **AC Power (`lowpowermode = 0`)**.  
**Protocol:** `N = 7` independent launches × `30` measured frames per launch, rotated execution order, CPU scalar parity gate on every run.

---

## 1. Track A & B: Algebraic Reduction & Parametric Evaluation (`bench_003_summary.txt`)

| Workload (`W×H`, `rgba32Float`) | `orig_scc` GPU (IQR) | `ar_scc` GPU (IQR) | `tile_local` / `parametric` | Ops (`in → out`) | Reductions / Trade-Offs |
|---|---:|---:|---:|---:|---|
| `W02_deep_d8_2560x1600` | 5.6211 ms (0.3632) | **2.8785 ms** (0.0809) | 2.8673 ms (`tile_local`) | `48 → 32` | `flat=8` (`G_a(G_b(X))`); **1.95× faster** |
| `W02_deep_d16_2560x1600` | 11.3226 ms (0.4398) | **4.9148 ms** (0.4010) | 5.0528 ms (`tile_local`) | `96 → 64` | `flat=16`; **2.30× faster** |
| `W02_deep_d32_2560x1600` | 7.0797 ms (0.1448) | 7.1804 ms (0.3099) | **6.9566 ms** (`tile_local`) | `128 → 108` | Non-reducible chain: tie (`~0.7 us` compile delta) |
| `W03_param_d32_2560x1600` | — | 7.0453 ms (0.5505) | **2.1654 ms** (`parametric`) | `128 → 108` | **3.25× faster/frame**, `16.553 ms` prepass (break-even **4 frames**), `+125.0 MiB` K/V (`+129.1 MiB` `fp_delta`) |
| `W07_occlusion_100_1280x800` | 5.0000 ms (0.6242) | **0.1341 ms** (0.0077) | — | `101 → 1` | `R5` + `R3` occlusion; **37.3× faster** |
| `W12_adversarial_100_1280x800` | 4.1416 ms (0.5945) | 2.7366 ms (0.1030) | **2.5265 ms** (`tile_local`) | `102 → 74` | `occ=28`; **1.51×–1.64× faster** |

## 2. Adaptive Execution Planner (`R6`, `eval_planner.py`)
- **Accuracy vs Offline Oracle:** `3/4` (**75.0%**).
- **Avoided Regression:** On `1280×800 d=8 rgba8Unorm`, planner selects `MATERIALIZED` (**0.4151 ms**) over `FUSED` (**0.9867 ms**, **2.38×** saved).
- **Observed Regret:** On `1280×800 100-rect` overlap, planner selects `FUSED` (**2.7366 ms**) vs oracle `TILE_LOCAL` (**2.5265 ms**) — **8.3% regret (`0.2102 ms`)**.

## 3. Incremental Monoid Tree (`R9`, `ar_scc_unit_tests.c`)
- `N = 512` leaves, `50` random single-leaf updates: **`9` recombinations/update** (`log2(512)`), max FP32 drift `< 1e-5` vs sequential `evalStack`.

## 4. Track C: Cross-Browser Comparison (`N = 7` Rotated Launches, AC Power)
See `CROSS_BROWSER.md` and `raw/browser_runs.json` (updated upon completion of `run_browsers_003.py`).
