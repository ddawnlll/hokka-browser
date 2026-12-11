# Experiment 006 — Lean Proof Audit

Command (from `research/state-006/formal/`): `./check.sh`
(Lean 4.36.0; elaborates `StateAlgebra.lean`, then prints axiom
dependencies via `Audit.lean`; fails if `sorryAx` appears).
No `sorry`, `admit`, or custom axioms are used in the model.

Raw `#print axioms` output:

```
'representation_correctness' does not depend on any axioms
'reconstruction_correctness' does not depend on any axioms
'parked_lossy_when_invalid' does not depend on any axioms
'parked_cost_le_full' does not depend on any axioms
'accepted_fits_budget' depends on axioms: [propext]
'refused_keeps_old' does not depend on any axioms
'accepted_only_if_beneficial' does not depend on any axioms
'thaw_blocks_immediate_refreeze' does not depend on any axioms
'refreeze_eventually_allowed' does not depend on any axioms
```

Interpretation: seven theorems depend on no axioms; `accepted_fits_budget`
depends only on `propext` (standard Lean axiom, not a custom assumption).
What is proved is stated precisely in FORMAL_MODEL.md — abstract
properties only, explicitly not Goose/V8/OS behavior and not arbitrary
JavaScript heap restoration.
