# Experiment 006.2 — V8 Preservation Feasibility (primary research gate)

Question: can a live tab's execution state be preserved across memory
reclamation without modifying V8? **Answer: No — not with the V8 136 /
rusty_v8 136 embedding Hokka uses, and not without suspending the
no-fork constraint.** H2 is therefore rejected; see NEGATIVE_RESULTS.md.

## What Hokka actually embeds (inspected, not assumed)

- rusty_v8 `=136.0.0` (`host/v8-host/Cargo.toml`), V8 `v136.0.0`
  (`toolchain/v8-version.txt`), staticlib via `scripts/install-v8.sh`.
- Exactly one isolate: `ACTIVE_VM: RefCell<Option<ActiveVm>>`
  (thread-local) in `host/v8-host/src/lib.rs`. Each
  `hokka_v8_run_document_scripts` call `drop_active_vm()` (dispose:
  `OwnedIsolate` drop → exit+dispose), creates a fresh isolate+context,
  runs all page scripts, drains microtasks/timers.
- DOM wrappers hold only 64-bit Goose generational handles (`__h`) —
  no shadow DOM on the V8 side ([M:HANDLE], `host/hokka_v8.h`).
- Existing memory APIs used: `get_heap_statistics`
  (`hokka_v8_heap_stats`), `low_memory_notification`
  (`hokka_v8_low_memory_notification`, called by macOS/Windows/Linux
  shells under memory pressure), watchdog `terminate_execution`.

## Empirical probe (this PR, `test_parked_isolate_low_memory_probe`)

Script builds `window.__live` (100k objects) + `window.__garbage`
(100k objects). After dropping `__garbage` references and calling
`hokka_v8_low_memory_notification()`:

- total heap: 51,019,776 → 13,582,336 B (−73%)
- used heap: 25,115,320 → 12,238,912 B
- live graph, closure counter, cyclic ref, WeakMap entry, ArrayBuffer
  contents, promise result all intact afterwards; page scripts did not
  rerun (`__runs == 1`).

**Crucial caveat:** the reclaimed memory was *unreachable garbage*. A
real frozen tab's heap is mostly live (closures, DOM wrappers, caches
the page itself retains). Low-memory GC cannot shrink the live set;
the retained 12.2 MB in the probe is the floor for that graph, and a
real tab keeps its isolate at that size ×1 tab. Approach B buys
garbage collection, not suspension.

## API surface (rusty_v8 136 sources inspected in the cargo registry)

- `SnapshotCreator` exists (`src/snapshot.rs`): builds a *startup*
  blob (default context + optional data) consumed when a **new** isolate
  is created. It snapshots a prepared template heap, not an arbitrary
  live isolate with page state, registered host bindings in use, pending
  microtasks/timers, or external references. Using it would speed cold
  start; it cannot checkpoint a running tab.
- `ValueSerializer`/`ValueDeserializer` exist: host-mediated encoding
  of JS *values* (structured-clone style). Closures, prototypes with
  host objects, WeakMap/WeakSet entries, DOM wrappers holding Goose
  handles, pending promises/timers, and module state are not values it
  can round-trip. Serializing "the heap" is not an API.
- No `Isolate::serialize/deserialize`, no isolate suspension/resume,
  no heap-image export in the public rusty_v8 API. Raw heap bytes are
  not relocatable (compressed pointers, handles, code objects, external
  backing stores) — compressing them does not yield a restorable form.
- `Isolate::new` accepts startup snapshot data and external references;
  our bindings (`install_dom_bindings`) are installed per-context at
  runtime, which is exactly the state a snapshot cannot capture
  mid-flight.

## Approaches A–E verdict

| Approach | Verdict |
|---|---|
| A. Normal inactive isolate (per-tab isolate, kept resident) | Feasible & already the monograph target (§6.1; Beyin light-tab numbers: 10 isolates 86.59 MiB, disposing 8 → 40.06 MiB). **Not current code** (one shared isolate). Memory saving: none until disposed — it *is* the ACTIVE cost, per tab. |
| B. Suspended isolate + supported memory reduction | Partially feasible: low-memory notification reclaims unreachable objects only (probe above). No suspension primitive; isolate still resident at live-set size. |
| C. Parked tab retaining V8+DOM | DOM retained in Goose (PARKED, this PR). V8 retained only until next navigation; macOS tab switch reloads and disposes. C across tab switches = A (needs per-tab isolates). |
| D. Compressed/checkpointed representation | **Infeasible without forking/modifying V8.** No checkpoint API; startup snapshots and value serialization do not cover live isolate state (above). Per brief: stop this path, document limitation. |
| E. Discard + reload | Current tab-switch behavior. Portal reload ≈ 21 ms (`--lifecycle-bench restore_ms`). Conventional baseline, not innovation. |

OS-assisted reclamation (page compression/swap of anonymous heap pages)
is orthogonal: the OS may compress cold heap pages, but Hokka neither
controls nor can promise it, and it does not create a *representation*
the browser can restore deterministically. Not claimed.
