# Limitations & Threats to Validity (`rendering-003`)

1. **Mathlib Cache Binary on macOS 26.1:** `lake exe cache get` failed because Mathlib's prebuilt `cache` binary lacked the `SG_READ_ONLY` flag required by macOS 26.1 `dyld`. Resolved by building minimal Mathlib dependencies (`Mathlib.Data.Real.Basic`, `Mathlib.Tactic.Ring`, `Mathlib.Tactic.Linarith`, `Mathlib.Tactic.NormNum`) directly from source via `lake build`.
2. **Real Arithmetic vs IEEE-754:** Lean 4 proofs verify exact real arithmetic `ℝ` over the modeled fragment (`Transfer`, `Expr`, `MonoidTree`); IEEE-754 FP32/FP16 rounding and Metal shader compilation are verified empirically via differential tests, not formal machine-code proofs.
3. **Hokka.app Live Swapchain Gap:** `Hokka.app` (`HOKKA_AR_SCC=1`) executes the algebraically reduced `ArSccPlan` via CoreGraphics into `wgpu_present.c`, whereas the Metal compute/tile/parametric kernels (`ar_scc_exec.metal`) run in `ar_scc_runner.m` and are not yet wired into `wgpu_present.c`.
4. **Cross-Browser Isolation Asymmetry:** `Hokka.app` runs single-process without per-site or GPU process isolation (#19); Safari, Chrome, and Firefox run full multi-process sandboxes.
5. **Energy & Hardware Counters:** Privileged GPU energy counters (`powermetrics` requires `sudo`) were not captured; energy is not reported.
6. **Sparse Coefficient Storage:** `parametric` (`K + a*V`) currently uses dense viewport-sized textures; sparse tile-indexed coefficients for multi-parameter scenes remain unimplemented.
