# Experiment 006 — The Algebra of State (research artifacts)

Branch: `research/state-006` · Baseline SHA: `d541c3c233ca939c8fe0342a0a5f201ca0e4d52b`
Documents: `docs/research/state-006/` (start at RESULTS.md).

| Path | What |
|---|---|
| `measure_baseline.py` | Logical-vs-physical baseline (5 runs/config) → `raw/baseline.json` |
| `raw/heavy_js.html`, `raw/heavy_nojs.html` | Generated paired fixtures (identical DOM, ± JS heap script) |
| `policy_sim.py` | Synthetic policy-regret study vs exact Pareto DP optimum → `raw/policy_*` |
| `make_charts.py` | Dependency-free SVG charts → `charts/` |
| `formal/` | Lean 4.36 abstract state algebra + kernel audit (`check.sh`) |
| `charts/` | tabs_memory, js_heap_dominance, portal_categories, policy_regret (SVG) |

Code changes under test live outside this directory: `core/lifecycle.goose`
(PARKED release), `cli/hokka_cli.c` (`--park-cycles`),
`host/v8-host/src/lib.rs` (probe test). See docs/research/state-006/REPRODUCE.md.
