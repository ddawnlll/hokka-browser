# Experiment 006 — Correctness Evidence

## PARKED (Goose) — 100 park/resume cycles

`./build/hokka --park-cycles fixtures/wikipedia_portal.html 100`:

```json
{"cycles":100,"ok":1,"semantic_nodes":760,"scene_items":1153,
 "active_bytes":542946,"parked_bytes":508346,"reclaimed_bytes":34600,
 "cycle_mean_us":116.0,"cycle_worst_us":143.0,
 "rss_start_kib":10001,"rss_end_kib":10001}
```

Per cycle: Freeze → ledger drops by exactly the semantic component;
Active → `hokka_semantic_count()` rebuilds from retained DOM;
assertions each cycle: semantic count == 760, scene count == 1153
(Scene IR preserved [M:I9]), ledger == active value. No RSS growth over
100 cycles (no leak). Exit code 0. Same result on
`wikipedia_wu_wei.html` (reclaimed 2,408 B, mean 4.9 µs).

Known hazard (reviewer): `tab_transition(FROZEN)` clears the semantic
caches of `doc_cur`'s document for any `tid` — in the macOS shell,
freezing a background tab therefore drops the *foreground* document's
derived semantic caches (rebuildable on demand; performance-only, no
observable change). Correct per-tab targeting needs per-tab Engines.

Regression: `judges/m4_lifecycle_judge.py` PASS (unchanged assertions:
frozen < active − 7 MiB simulated GPU, scene > 20 after freeze,
discarded < frozen, budget == 1 GiB).

## V8 retained-isolate state (probe test)

`cargo test --lib` (3 passed, probe run 10/10 green after de-flaking a
post-dispose stats equality; values vary ±5% run to run): heap
51,019,776 → 13,582,336 B total in the recorded run
after garbage drop + low-memory notification; live graph, closure,
cycle, WeakMap, ArrayBuffer, promise result intact; scripts not rerun.
Unsupported items found and recorded: synthetic event dispatch,
JS-set form value (see STATE_SEMANTICS.md).

## Formal

Lean audit clean: no `sorryAx`; see PROOF_AUDIT.md.

## Not verified (explicit)

Repeated activation correctness in the macOS app (tab switch reloads —
by construction cannot regress, but also cannot demonstrate PARKED
resume); ASan/UBSan run over park paths (not run in this session);
WPT suite (existing gate not re-run wholesale). No use-after-free
observed in the cycle test, which is weaker than a sanitizer PASS.
