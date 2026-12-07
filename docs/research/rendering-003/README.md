# Experiment 003 — The Algebra of Pixels (`rendering-003`)

**Title:** *The Algebra of Pixels: Algebraically Reduced Spatial Compositing with Formal Verification*  
**Branch:** `research/rendering-003` (from `research/rendering-002` `b463d3a`, base `main` `accb4a3`)  
**Previous Experiments:** PR #114 (`rendering-001`), PR #122 (`rendering-002`)

## Key Findings
1. **Lean 4 Formal Verification:** Verified `ARSC` (`Core`, `Compiler`, `Quantization`, `VectorAndTree`) with Lean `v4.19.0` + Mathlib (`lake build` + `Audit.lean`, zero `sorryAx` / custom axioms). Proved associativity, identity, exact occlusion, nested group reduction `G_a(G_b(X)) = G_{a*b}(X)`, disjoint flattening, `K + aV` parametric factorization, bytecode stack-machine equivalence, balanced monoid tree soundness, and certified UNORM8 interval early exit — alongside formal counterexamples rejecting unsafe overlap flattening and `T < 1/512` early termination.
2. **Algebraic Reduction Speedups (AC Power, `N=7 × 30`):**
   - `W02_deep_d16_2560x1600`: `orig_scc` **11.3226 ms** → `ar_scc` **4.9148 ms** (**2.30× faster**, `96→64` ops).
   - `W07_occlusion_100_1280x800`: `orig_scc` **5.0000 ms** → `ar_scc` **0.1341 ms** (**37.3× faster**, `101→1` op).
   - `W03_param_d32_2560x1600`: `ar_scc` **7.0453 ms** → `parametric K+aV` **2.1654 ms** (**3.25× faster**, break-even 4 frames, `+125 MiB` K/V textures).
3. **Adaptive Execution Planner (`R6`):** `3/4` (`75%`) oracle accuracy; avoids the `rgba8Unorm` `compute_fused` regression (**0.4151 ms** multipass vs **0.9867 ms** fused on AC power), with `8.3%` regret on `100-rect` overlap (`2.7366 ms` vs `2.5265 ms` tile-local).
4. **Hokka.app Integration:** `HOKKA_AR_SCC=1` executes `ar_scc_compile_scene` in `macos/wgpu_renderer.m` with fail-closed fallback; `17/17` engine judges + `V0-1..10` + `make macos-app` PASS.
