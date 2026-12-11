# Experiment 006.3 — Observable State Preservation Contract

Contract: `Resume(Freeze(S)) ≈obs S`, where ≈obs permits lifecycle
callbacks and external-world change, but never silent document reload
or script reinitialization.

## Declared supported subset (verified by tests in this PR)

Verified by `test_parked_isolate_low_memory_probe`
(`host/v8-host/src/lib.rs`) across a low-memory reduction of the
retained isolate, and by `--park-cycles` for Goose-side state:

- JS object identity and graph: live array of 100k objects intact.
- Closures + captured variables: counter closure continues 1→2.
- Prototype chains: implicit (objects traverse normally) — not
  separately probed; recorded as covered-by-graph.
- Cyclic references: `__cyc.self === __cyc` true after.
- WeakMap: entry retrievable after.
- ArrayBuffer/typed arrays: 1024-byte buffer, byte values intact;
  external memory accounting sees the 1024 B backing store.
- Promise/microtask state: `.then` continuation ran during drain (`__pmv==42`).
- No silent reload: page-script run counter stays 1 across parking.
- DOM identity: Goose handles (`__h`) stable (existing devtools test).
- Goose side: Scene IR unchanged across 100 park/resume cycles;
  semantic tree rebuilt identically (count + ledger equality per cycle).

## Unsupported / not evidenced (must stay in safe representations)

- **Event listener firing**: `addEventListener` registers without
  throwing, but synthetic `click()` / `dispatchEvent()` did not fire
  handlers in the probe (dom_api gap, pre-existing). Listener
  preservation across *real* input is therefore unevidenced.
- **Form values set from JS**: `.value = 'x'` from script does not stick
  (reads back the HTML attribute). Shell-set values via Goose form
  handling are a separate path, not probed here.
- Timers beyond drain-time execution, MutationObservers, Workers/
  messaging, WebAssembly state, scroll positions (shell-held `scrollY`),
  selection state, storage beyond the existing snapshot JSON: **not
  probed in Exp 006** — declared unsupported until tested.
- Active media, WebSockets, WebRTC, downloads, background workers:
  exempt by policy; such tabs must be KeepAlive or Discarded, never
  silently parked. (KeepAlive enforcement exists as a state/reason;
  automatic exemption detection is not implemented.)

## WPT

Upstream WPT subsets are exercised by the existing regression gate
(`judges/regression_gate.py`, `make` test targets), not re-run wholesale
for this experiment; the M4 lifecycle judge passes unchanged
(`judges/m4_lifecycle_judge.py`). No WPT PASS is claimed from Exp 006
probes alone.
