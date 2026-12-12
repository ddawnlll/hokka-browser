# Experiment 006 — Results

Baseline SHA `d541c3c233ca939c8fe0342a0a5f201ca0e4d52b` · branch
`research/state-006` · Apple M3 Pro, 18 GiB, macOS 26.1.

## Answers in order of the brief

1. **Baseline (§1)**: Goose logical core for a large tracked page is
   ≤0.54 MB; process physical is ~9.9 MiB JS-free and ~92.4 MiB with a
   JS-heap workload on the same DOM. Ledger tab GPU bytes in existing
   benches are simulated (4–8 MiB per registered tab) — physical is flat
   in tab count. Full breakdown: MEMORY_BREAKDOWN.md.
2. **Ladder (§2)**: mapped in REPRESENTATION_LADDER.md. Only ACTIVE,
   PARKED(partial) and DISCARDED truly exist; FROZEN-as-suspension does
   not; ON DISK is not hibernation by the brief's definition.
3. **006.1 PARKED (§3)**: implemented minimally — Freeze releases the
   derived semantic tree/text (rebuilt on demand from retained DOM);
   Scene IR preserved per [M:I9]. Portal: −34,600 logical B (6.4% of
   core logical, ~0.04% of JS-heavy physical), 100/100 cycles OK, mean
   cycle 116 µs, zero RSS growth. Honest scale: small.
4. **006.2 V8 gate (§4)**: **negative result.** No live-isolate
   checkpoint/suspension exists in V8 136/rusty_v8 136 public API;
   startup snapshots and value serialization do not cover live state;
   low-memory GC reclaims unreachable garbage only (probe: total heap
   −73% when half the graph was dead; live set retained in full).
   Approach D stopped per brief. Details: V8_FEASIBILITY.md.
5. **006.3 State semantics (§5)**: declared subset verified (graph,
   closure, cycle, WeakMap, ArrayBuffer, promise, no-script-rerun,
   Goose scene/semantic). Unsupported: synthetic event dispatch,
   JS-set form value, and unprobed features listed in STATE_SEMANTICS.md.
6. **006.4 Algebra (§6)**: Lean model proves representation +
   reconstruction correctness iff validity holds, budget preservation,
   refusal safety, hysteresis; necessity theorem shows lossiness when
   validity fails. Abstract only. PROOF_AUDIT.md.
7. **Economics (§7)**: synthetic regret study — LRU ≈ density (median
   optimal, tail regret ~22 MB-eq mean), threshold worse, with accepted
   caveats (oracle-assisted walk; age↔p degeneracy). No policy
   implemented. RESOURCE_ECONOMICS.md.
8. **Multi-tab (§8) / cross-browser (§9)**: BLOCKED (architecture /
   platform), documented, not faked. MULTI_TAB_BENCHMARKS.md,
   CROSS_BROWSER.md.
9. **Targets (§10)**: H1 partial, H2 rejected, H3 blocked, H4
   PARKED-only supported, H5 partial (synthetic), H6 CPU-cost supported,
   energy blocked. The ≥30% multi-tab target is untestable until
   per-tab documents exist.

## Bottom line

Hokka should **not** be marketed as supporting live JavaScript
hibernation. The valuable, honest result is architectural: the next
increment is per-tab Engines/isolates (monograph §6.1 target), after
which PARKED can be measured per tab and Approach A/B can be evaluated
for real. Until then, tab switching is discard-and-reload wearing a
ledger.

## Changes in this PR

- `core/lifecycle.goose`: Freeze (PARKED) releases semantic/sem_text,
  sets `semantic_dirty`; header invariants updated; sleep-background
  non-release documented.
- `cli/hokka_cli.c`: `--park-cycles` mode.
- `host/v8-host/src/lib.rs`: `test_parked_isolate_low_memory_probe`.
- `research/state-006/`: measurement + policy scripts, raw data, charts,
  Lean formal model. `docs/research/state-006/`: this document set.
