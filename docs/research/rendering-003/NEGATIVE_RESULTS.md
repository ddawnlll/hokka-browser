# Negative Results & Falsified Hypotheses (`rendering-003`)

1. **Rejected Unsafe Optimization — Naive `T < 1/512` Early Termination (`R7`):**
   - Formally disproved by `half_step_counterexample` in Lean (`ARSC/Quantization.lean`) and verified in `ar_scc_unit_tests.c` (`c = 0.4995`, `tau = 0.001 < 1/512` flips UNORM8 `127 → 128`).
2. **Rejected Universal Fusion Claim (`rgba8Unorm` at `1280×800`):**
   - Even on AC Power (`lowpowermode=0`), `compute_multipass_tight` (**0.4151 ms**) and `renderpass_multipass_opt` (**0.5562 ms**) beat `compute_fused` (**0.9867 ms**) by **2.38×** and **1.77×** on `1280×800 d=8 rgba8Unorm`.
3. **Non-Reducible Deep Chain (`W02_deep_d32_2560x1600`):**
   - When nested opacity groups have no adjacent constant geometry or single-child wrappers, `ar_scc` (**7.1804 ms**) ties `orig_scc` (**7.0797 ms**) — algebraic reduction adds `~0.7 us` CPU compile time with no GPU gain.
4. **Parametric `K + a*V` Memory Trade-Off (`W03_param_d32_2560x1600`):**
   - `parametric` achieves **3.25×** faster per-frame GPU time (`2.1654 ms` vs `7.0453 ms`) with a `4`-frame break-even (`16.553 ms` prepass), **at the cost of `+125.0 MiB` dense K/V textures (`+129.1 MiB` `phys_footprint`)**.
5. **Adaptive Planner Regret (`W12_adversarial_100_1280x800`):**
   - `eval_planner.py` shows `3/4` (`75%`) oracle accuracy and `8.3%` (`0.2102 ms`) regret on `100-rect` overlap because `select_exec_mode` capped `TILE_LOCAL` at `op_count <= 64` while `tile_local` (`2.5265 ms`) beat `ar_scc` (`2.7366 ms`).
6. **Battery/LPM vs AC Power Discrepancy on `640×400`:**
   - In Exp 002 (Battery + LPM=1), `multipass` (`0.5110 ms`) beat `fused` (`0.6270 ms`) at `640×400 d=8`. On AC Power (`lowpowermode=0`), `fused` (`0.1566 ms`) beat `multipass` (`0.3410 ms`) by `2.18×`.
