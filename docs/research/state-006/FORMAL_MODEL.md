# Experiment 006.4 — Formal Model (abstract algebra of state)

Location: `research/state-006/formal/` (Lean 4.36.0, no Mathlib).
Run: `research/state-006/formal/check.sh` → `proof-audit.txt`
(reproduced in PROOF_AUDIT.md).

## Model

- `State` S = (authoritative, derived). Authoritative = DOM/JS state
  that cannot be recomputed; derived = caches (semantic tree, layout
  products) that are a function of it.
- `observable O(S) = S.authoritative` — observation never reads derived.
- `Repr` R ∈ { `parked auth`, `full S` }; encoding E = `encodeParked`
  (drop derived); decoding D = rebuild derived via `rebuild`, or restore
  verbatim for `full`.
- `Valid(S) := S.derived = rebuild S.authoritative` — the contract that
  derived data really is reconstructible (in Hokka: `ensure_semantic`
  and layout rebuild from the retained DOM).
- `memCost M`: parked = authoritative component; full = both.
- Transition: `transition budget transient target` accepts iff
  `M(target) + transient ≤ budget`; `applyTransition` keeps the old
  representation on refusal. Hysteresis: cooldown counter blocks
  immediate refreeze (`canFreeze`), `tick` decrements.

## Proved (kernel-checked, audit in PROOF_AUDIT.md)

1. **Representation correctness**: `O(D(E(S))) = O(S)`. Note honestly:
   this is near-definitional — `observable` is *defined* on the
   authoritative component and `encodeParked` retains exactly that
   component, so the hypothesis `Valid` is unused here. The substantive
   content is #2/#3, where validity decides losslessness.
2. **Reconstruction correctness**: `D(E(S)) = S` for valid S.
3. **Necessity**: if ¬Valid(S) then `D(E(S)) ≠ S` — parking is lossy
   exactly when the validity contract fails. This is the formal reason
   FROZEN/HIBERNATED cannot be claimed for state whose derived fraction
   is not a function of retained authoritative state (e.g. live JS heap
   closures are authoritative, not derived — they cannot be dropped).
4. **Budget preservation**: accepted transitions satisfy
   `M(target)+transient ≤ budget` (transient included; nothing is
   released before retirement in the model).
5. **Transition safety**: refused transitions return the old
   representation unchanged.
6. **Economic predicate (not wired in)**: `beneficial saving cost`
   unfolds to `saving > cost`, but `transition` does **not** call it —
   acceptance in the model is budget-only. The brief's
   benefit-exceeds-cost rule is therefore a modeled contract for a
   future policy, *not* a proved property of `transition`. (Reviewer
   catch; corrected here.)
7. **Hysteresis (single-step)**: cooldown 1 blocks freeze; after one
   `tick` it allows it. This shows the counter mechanism works for one
   cycle; a general no-oscillation theorem over traces is not proved.

## What this does NOT prove

These are theorems about the abstract functions. They do not prove that
Goose arrays actually release pages (`clear()` retains capacity; only
Discard+`trim_memory()` returns pages — measured in MEMORY_BREAKDOWN),
that V8 GC shrinks live heaps (it does not — V8_FEASIBILITY.md), or that
arbitrary JavaScript heap restoration is possible (it is not, §4). The
bridge to implementation is empirical (CORRECTNESS.md), not formal.
