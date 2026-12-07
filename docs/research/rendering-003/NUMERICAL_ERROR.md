# Numerical Error & Quantization Analysis (`rendering-003`)

1. **Real Arithmetic vs IEEE-754:** Lean 4 proofs in `ARSC/Core.lean`, `Compiler.lean`, and `VectorAndTree.lean` operate over exact real numbers `ℝ`. Real-number associativity (`compose_assoc`) does **not** imply bitwise IEEE-754 FP32/FP16 associativity.
2. **Empirical Error Bounds (Measured vs Independent C/Swift CPU Scalar Evaluator):**
   - `rgba32Float`: max channel error across `orig_scc`, `ar_scc`, `tile_local`, `parametric` = **`0.0000000`–`1.19e-7`** (within `1e-4` gate).
   - `rgba16Float`: max channel error = **`0.000486`–`0.000644`** (within `5e-3` gate).
   - `rgba8Unorm`: `compute_fused` / `ar_scc` (FP32 internal accumulation, quantized once at output) = **`0.001960`** vs multipass (8-bit intermediate quantization per pass) = **`0.004062`–`0.004399`**.
3. **R7 Quantization Boundary Counterexample:** `half_step_counterexample` (proven in `ARSC/Quantization.lean` and verified in `ar_scc_unit_tests.c`) demonstrates that `tau = 1/1000 < 1/512` at `c = 999/2000 = 0.4995` crosses the `127/128` UNORM8 rounding boundary (`round(0.4995*255)=127` vs `round(0.5005*255)=128`). Thus naive `T < 1/512` early termination is rejected; only `Q(acc) == Q(acc + T)` (`certified_early_exit`) is sound.
4. **R9 Monoid Tree Reassociation:** `ar_scc_tree_update` (`N=512`, 50 random updates) exhibits `< 1e-5` FP32 drift relative to sequential `evalStack`.
