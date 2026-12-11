# Experiment 006 — Negative Results

1. **No live-JS hibernation (H2 rejected).** V8 136/rusty_v8 136 expose
   no API to checkpoint, serialize, suspend, or relocate a live isolate.
   Startup snapshots (`SnapshotCreator`) capture a prepared template at
   isolate creation; `ValueSerializer` encodes values, not closures,
   host bindings, pending microtasks/timers, or module state. Raw-heap
   compression is unsafe (compressed pointers/handles/code). Per brief,
   this path is stopped; forking V8 would be a separate decision.
2. **Existing lifecycle "savings" are largely simulated.** Freeze drops
   a *registered number* (4–8 MiB/tab), not an allocation. Physical
   footprint is flat across `--lifecycle-bench` tab counts. Any past or
   future claim must separate ledger bytes from `phys_footprint`.
3. **macOS tab switch is reload, not park.** `selectTabAtIndex:` always
   navigates; the isolate is disposed. FROZEN tabs retain no JS state
   across a switch today, regardless of ledger state names.
4. **Derived-cache reclamation is immaterial at process scale.**
   PARKED frees 34,600 B logical on the largest tracked fixture while
   the JS heap alone is ~76 MiB on a JS-heavy page. f≈0.0004 ⇒ S≈0.
5. **Synthetic policy model can be degenerate.** First policy runs had
   discard dominating everything (budget never binding) and a DP
   "optimum" weakened by discretization — both caught and fixed; final
   numbers are labeled synthetic with absolute-regret metrics.
6. **Event/form gaps in dom_api.js** (synthetic dispatch, JS `.value`)
   limit observable-state evidence independent of parking.
