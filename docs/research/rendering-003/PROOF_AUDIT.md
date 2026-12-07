# Proof & Axiom Audit (`rendering-003`)

**Toolchain:** `Lean (version 4.19.0, arm64-apple-darwin23.6.0, commit 6caaee842e94, Release)` / `Lake 5.0.0-6caaee8`  
**Audit Command:** `cd research/rendering-003/formal && bash check.sh`  
**Raw Log:** `docs/research/rendering-003/raw/proof-audit.txt`

## Axiom Summary
All 23 audited declarations in `Audit.lean` depend **exclusively** on the standard Lean/Mathlib foundational axioms:
`[propext, Classical.choice, Quot.sound]`

- `sorryAx` count: **0** (`check.sh` explicitly fails if `sorryAx` appears)
- Custom / undocumented axioms: **0**
- `admit`: **0**

## Scope Boundary
- Theorems prove properties over exact real arithmetic `ℝ` (and `ℚ` for `half_step_counterexample`) within the modeled compositing algebra (`Transfer`, `TransferRGBA`, `Expr`, `Instr`, `MonoidTree`).
- Floating-point rounding, CSS layout/geometry extraction, and Metal shader compilation are outside the Lean kernel model and are verified empirically via differential tests (`CORRECTNESS.md`, `NUMERICAL_ERROR.md`).
