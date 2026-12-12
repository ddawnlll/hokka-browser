# Experiment 006.7 — Resource Economics (one small policy, honestly evaluated)

Model per tab i, representation j ∈ {ACTIVE, PARKED, DISCARDED}:
retained `M(i,j)`, latency `L(i,j)`, transition+restore cost `C(i,j)`,
activation probability `p(i)` (decays with age), expected benefit
`(M(i,ACTIVE) − M(i,j)) − C(i,j) − p(i)·penalty(L(i,j))`, subject to
`Σ M(i,j) ≤ budget` and PARKED `L ≤ 100 ms`. Offline optimum: exact
Pareto-frontier DP (no discretization). Policies share one walk
(apply per-tab best improving downgrade in priority order, then
force-downgrade in that order until budget met) and differ only in order:

- **LRU**: oldest first.
- **Threshold**: improving downgrades only for tabs idle > 10 min
  (force pass still allowed for feasibility).
- **Density**: order by (benefit gain)/(bytes saved) of best downgrade.

## Synthetic results (300 instances × 12 tabs, seed 20260811)

This is a synthetic regret study, not a workload measurement. Raw:
`research/state-006/raw/policy_summary.json`, `policy_regret.csv`.
Chart: `research/state-006/charts/policy_regret.svg`.

| Policy | Optimal in | Median regret | Mean abs regret | p95 abs (where measured) |
|---|---|---|---|---|
| LRU | 173/294 | 0% | 22,021 KiB-eq | — (see JSON) |
| Density | 173/294 | 0% | 22,886 KiB-eq | — |
| Threshold 10 min | 8/294 | 31.4% | 70,643 KiB-eq | — |

Percentile regret (%) explodes when optimal benefit ≈ 0, so absolute
KiB-eq regret is the primary metric. Reading: LRU and density are
median-optimal and indistinguishable in this synthetic model; the tail
(budget-binding instances) is where both lose to the offline optimum.
A fixed 10-minute threshold is clearly worse.

Reviewer caveats (accepted): (a) `p(i)` is a deterministic function of
age in the generator, so LRU order and density order coincide almost by
construction — this study cannot distinguish them; (b) the shared walk
applies each tab's *benefit-best* improving downgrade, i.e. policies are
oracle-assisted orderings, not implementable estimators. Density greedy
is not claimed optimal in general (indivisible tabs). Treat results as
"ordering matters less than eligibility" evidence only.

## Decision (per brief: keep the simpler implementation)

No economic policy is implemented in the browser in Exp 006. The
current shell policy (freeze on switch, sleep-all action, OS memory
pressure → low-memory notification) is LRU-like already. If a policy
is added later, the only defensible starting point from this study is
LRU order + hysteresis cooldown (formalized in FORMAL_MODEL.md) —
with the caveat above that the synthetic generator cannot separate
LRU from density. Real activation traces are required before choosing. Transition peaks `M_peak = M_live + M_new + M_transient`
are modeled in the Lean budget check; measured PARKED transition adds
no allocation (clear + rebuild), so peak ≈ active in Exp 006.
