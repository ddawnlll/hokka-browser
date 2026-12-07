# Correctness & Differential Verification (`rendering-003`)

1. **Lean 4 Kernel & Axiom Audit:** See `PROOF_AUDIT.md` and `raw/proof-audit.txt`. Zero `sorryAx` or custom axioms.
2. **Executable R7/R9 Unit Tests (`ar_scc_unit_tests.c`):**
   - `R9` Monoid Tree (`N=512`, 50 random leaf updates): `9` recombinations/update (`log2(512)`), max drift `< 1e-5` vs sequential `evalStack`.
   - `R7` Half-Step Counterexample: `c = 0.4995`, `tau = 0.001 < 1/512` flips UNORM8 `127 → 128` (`q_lo != q_hi`).
3. **WPT-Style CSS Reftests (`10/10 PASS`, `rgba32f` & `rgba8`, `err = 0.0000000`):**
   - Covers `R1` overflow clip pruning, `R2` opacity `0`/`1`, `R3` exact occlusion, `R4a` nested group reduction, `R4b` disjoint flatten, `R5` constant fold, `R7` certified early exit, rounded rects, and group isolation.
4. **Parametric `K + a*V` Parity (`1/1 PASS`, `err = 0.0000000`)** and **Seeded Randomized Differential Tests (`20/20 PASS`, `depth=1..16`, `orig_scc` vs `ar_scc` vs `tile_local` vs CPU reference)**.
5. **Hokka Engine Suite:** `make test` (`17/17` engine judges, `h0`, `m2`, `m3`, `m4`, `security_sandbox`, `v8-judge` `V0-1..10`, `citations` 645/645) and `make macos-app` (`HOKKA_AR_SCC=1` linked) PASS.
