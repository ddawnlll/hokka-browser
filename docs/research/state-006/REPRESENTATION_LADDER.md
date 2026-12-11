# Experiment 006 — Representation Ladder (mapped to what exists)

Hokka today has ONE Goose `Engine` for the page document (`eng_page`,
plus `eng_chrome`) and ONE V8 isolate (`ACTIVE_VM` in
`host/v8-host/src/lib.rs`). Tabs are `TabRecord` ledger rows
(id/state/reason/gpu_bytes) in `core/types.goose`. Switching tabs in the
macOS shell calls `navigateTo:` — a full reload into the same Engine/isolate
(`drop_active_vm()` disposes the isolate on every
`hokka_v8_run_document_scripts`). The ladder below therefore maps the
experiment's five states onto reality:

| Exp 006 state | Hokka counterpart | Retained | Released | Restores without reload? | Status |
|---|---|---|---|---|---|
| ACTIVE | `TAB_ACTIVE` | DOM, styles, scene, semantic, JS isolate+context, GPU surface estimate | — | — | Implemented |
| PARKED | `TAB_FROZEN` (extended by this PR) | DOM, text/attrs, styles, Scene IR [M:I9], scripts, JS realm (until next navigate) | GPU surface estimate (simulated), **semantic tree+text (derived; rebuilt on demand)** | Scene: yes (never dropped). Semantic: rebuilt in ~116 µs. JS: only until next navigation disposes the isolate | Partially implemented (this PR); per-tab isolation BLOCKED |
| FROZEN (suspended execution) | — | — | — | — | **Not implemented**: no per-tab isolate, no suspension API used. `low_memory_notification` exists but only reclaims unreachable garbage (see V8_FEASIBILITY.md) |
| HIBERNATED | `TAB_ONDISK` is **not** hibernation by Exp 006's definition | URL/title/scroll snapshot file only (CLI bench) | Everything incl. isolate | **No** — restore is navigation/reload (bench `restore_ms` ≈ 21 ms = full reload of portal) | Misnomer risk: rename in UI/docs to avoid implying state preservation |
| DISCARDED | `TAB_DISCARDED` | TabRecord row | All arenas + `trim_memory()` | No (reload) | Implemented (conventional baseline) |

## Consequences

- "Parked tab" today means: the *foreground* document's derived caches
  are dropped when its tab is backgrounded, immediately before another
  document overwrites the single Engine. The saving is real for that
  transition window but there is no retained per-tab state to resume.
- `tabs_sleep_background` deliberately does **not** release semantic
  caches: the single Engine then holds the *active* tab's document, so
  releasing would free the foreground's data. Documented in
  `core/lifecycle.goose`.
- A true PARKED/FROZEN per tab requires per-tab Engines (or records in
  shared arrays keyed by `doc_id`, per AGENTS.md §1) and per-tab
  isolates (monograph §6.1 decision, Beyin `quill-monograph-0.5.2`:
  "independent isolate for every live top-level document/tab" — target
  architecture, not current code). That is a separate, larger experiment.
