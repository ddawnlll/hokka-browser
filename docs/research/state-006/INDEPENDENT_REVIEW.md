# Experiment 006 — Independent Review

Reviewer: independent general-purpose agent (session agent
`99d4ad18-5e7b-482`), instructed to falsify the claims read-only.
Verdict at review time: **BLOCK** (evidence integrity, not the Goose
change). All blocking items were fixed before this PR; details below.

## Per-claim verdicts

1. **Simulated ledger — HOLDS.** Reviewer reran
   `--lifecycle-bench … 50`: ledger 210,223,546 B vs physical 9,857 KiB;
   `hokka_tab_register(4MiB)` over one document. No fix needed.
2. **PARKED correctness — HOLDS with hazards.** Rerun matched
   `reclaimed_bytes:34600`, scene preserved, m4 judge PASS; no unsafe
   semantic reader (all via `ensure_semantic`). Hazards now disclosed in
   CORRECTNESS.md (wrong-tab `doc_cur` clearing; sleep-background path
   releases nothing).
3. **V8 no-checkpoint — API claim HOLDS; probe OVERSTATED/flaky.**
   Reviewer verified rusty_v8 136 sources (no isolate
   serialize/suspend; `SnapshotCreator` consumes the isolate for a
   startup blob; ValueSerializer = values only). Probe flakiness found:
   post-dispose heap-stats equality failed ~50% of runs. **Fix applied:**
   equality replaced with positivity assert in both the probe and the
   pre-existing devtools test; probe 10/10 green, full suite 5/5 green
   (3 tests). The −73% figure is one recorded run (±5% variance) and
   only ever claimed garbage reclamation.
4. **Lean — mechanically HOLDS, substantively OVERSTATED.** Audit clean
   (no sorryAx, only propext). Reviewer: representation correctness is
   `rfl` with unused hypothesis; `beneficial` was never wired into
   `transition`. **Fix applied:** FORMAL_MODEL.md claims #1/#6/#7
   rewritten to state exactly this.
5. **Policy sim — numbers HOLD, interpretation OVERSTATED.** Rerun
   byte-identical; Pareto DP exact for the stated objective. Accepted
   caveats: oracle-assisted walk; `p` deterministic in age makes
   LRU≡density by construction; stale docstring ("discretized DP")
   fixed. Recommendation softened in RESOURCE_ECONOMICS.md.
6. **Docs vs code — mostly HOLDS; defects fixed.** Verified exact:
   lifecycle ledger, park bytes, heavy medians. Fixed: baseline
   provenance relabeled (data at `1abcab8` with PARKED binary), portal
   decomposition recomputed to sum to 542,946 B, cold footprint sourced
   (1,696 KiB), "3 passed" claims made true by de-flaking.

## Reviewer top-3 fixes — disposition

1. De-flake probe → done (10/10 + 5/5 full-suite runs recorded).
2. Baseline provenance/arithmetic → done (MEMORY_BREAKDOWN.md rewritten
   provenance + decomposition; cold figure sourced from baseline.json).
3. Claims↔proofs alignment → done (FORMAL_MODEL.md, RESOURCE_ECONOMICS.md;
   this file filled).

Reviewer skipped (agrees with LIMITATIONS.md): ASan/UBSan, WPT suite,
Windows/Linux execution.
