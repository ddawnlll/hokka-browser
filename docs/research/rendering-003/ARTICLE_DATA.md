# Article Dataset (`rendering-003`)

| Category | Source | Claims Permitted |
|---|---|---|
| **Formally Proven (Lean 4 `ℝ`)** | `research/rendering-003/formal/ARSC/*.lean`, `raw/proof-audit.txt` | `compose_assoc`, `identity_left/right`, `opaque_absorbs`, `opacity_nested`, `flatten_disjoint`, `flatten_overlap_counterexample`, `parametric_exact`, `certified_early_exit`, `half_step_counterexample`, `exec_compileExpr`, `treeEval_eq_evalStack`. |
| **Conditional Math Claims** | `ARSC/Compiler.lean`, `RULE_REGISTRY.md` | `prune_empty_sample`, `skip_equal_output` (depend on conservative C precondition checks). |
| **Measured Algorithm Results** | `raw/bench_003_runs.json`, `raw/repro_exp002.json`, `raw/planner_eval.json` | `W02` (`1.95×–2.30×`), `W03` (`3.25×`, `+125 MiB`), `W07` (`37.3×`), `W12` (`1.51×–1.64×`), `R6` (`75%` acc, `8.3%` regret). |
| **Measured Browser Results** | `raw/browser_runs.json` | Single-process `Hokka.app` (`HOKKA_AR_SCC=1`, `HOKKA_JS=1`) vs multi-process Safari/Chrome/Firefox on supported common subset only. |
| **Negative Results** | `NEGATIVE_RESULTS.md` | `rgba8Unorm` 2.38× multipass win, `T < 1/512` counterexample, `W02_deep_d32` tie, `+125 MiB` `K+aV` footprint. |
