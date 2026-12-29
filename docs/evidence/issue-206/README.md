# Issue #206 — multi-document judge on Linux + per-document V8 realms & observables

Batch 1 (`f0456a4`, base `c16baab`): `judges/multidoc/two_docs_test.c`
gains a POSIX `private_bytes()` (Private_Clean + Private_Dirty from
`/proc/self/smaps_rollup`) behind the same `#ifdef _WIN32` split, so the
#206 judge now runs on Linux via the new `make multidoc-test` target
(two_docs + core_snapshot fingerprint). `make test` gains `multidoc-test`.
No core behavior change.

Batch 2 (this commit, base `f0456a4`): per-document V8 realm isolation
(stage 4 of #206). `host/v8-host/src/lib.rs` previously held one global
document URL, one navigation epoch, one `RealmState` and one parked
`ActiveVm`, so console eval / trusted clicks / `run_document_scripts`
always ran in whichever realm was parked last — selecting the chrome
Goose document did not give chrome scripts their own realm, and page
globals/`location` could leak across documents. URL, epoch, realm and
parked VM are now `[page, chrome]` slots keyed by
`hokka_doc_current()` (the same selection `hokka_doc_select` drives);
outside values fall back to the page slot. The `#19` fetch
epoch-staleness check, module cache and timers all read the selected
document's slot. New Rust test
`test_v8_realms_isolated_per_document`: the page realm keeps
`window.__page_secret` + `https://page.test/start` across a chrome
switch, the chrome realm sees neither (`typeof` === "undefined",
`hokka://chrome`), and page DOM resolution is unaffected. Header docs
in `host/hokka_js_abi.h` / `host/hokka_v8.h` record the per-document
semantics. No ABI signature change.

Verified locally (Linux, this worktree, base c16baab):
- `make multidoc-test` PASS: page 142 items, chrome 7 items, isolation and
  close verified; 200 chrome load/close cycles growth 0 KiB (private bytes).
- Windows branch compile-checked with `x86_64-w64-mingw32-gcc` (no Windows
  runtime here: run BLOCKED, unchanged from before).
- `python3 judges/regression_gate.py --self-test` PASS.
- `python3 judges/wpt_runner.py --hokka-only --suite url`: 912/915 (99.7%,
  wpt_commit 7901dcf) — identical to the #240 baseline; 3 pre-existing FAILs.
- `make page-click-test` exit 0; citations/l10n/hardcoded-strings OK.

Batch 2 verified locally (Linux, this worktree, base `f0456a4`):
- `cargo test --lib` (host/v8-host, rusty_v8 v136 archive): 6 passed,
  0 failed — including the new
  `test_v8_realms_isolated_per_document` and the pre-existing
  devtools/parked-isolate/policy tests, single-threaded.
- `make core` exit 0; `make multidoc-test` PASS (page 142 items,
  chrome 7, isolation+close, 200 cycles growth 0 KiB; core_snapshot
  hashes unchanged: dom `afd8f0618564a522`, scene `d3bff6648ee843f8`,
  sem `8c4134413dacff63`).
- `make page-click-test` exit 0 (real V8 eval path over the per-document
  slots: CLICKED OK, flex reflow, input value, MessageChannel ping/clone).
- `python3 judges/regression_gate.py --help` exit 0;
  `--self-test` PASS (injected WPT/denominator/FRT/RSS/SHA regressions rejected).
- `python3 judges/wpt_runner.py --hokka-only --suite url`: 912/915
  (99.7%) — identical to the #206 batch-1 / #240 baseline; 3 pre-existing
  FAILs, 0 crashed/timed-out.

Batch 3 (this commit, base `bd70dd3`): per-document host observables.
Batch 2 split URL/epoch/realm/parked VM per document, but console logs,
null-origin hints, heap/storage snapshots and the WPT report stayed
single globals — so selecting the chrome document still read the page's
console/storage (observable leak across the #19 boundary), and page
`run_document_scripts` clears wiped chrome state. `CONSOLE_LOGS`,
`NULL_ORIGINS`, `LAST_HEAP_STATS`, `LAST_STORAGE_JSON` and
`LAST_WPT_REPORT` are now `[page, chrome]` slots (`CONSOLE_LOGS[2]`,
`NULL_ORIGINS[2]`, `LAST_HEAP_STATS[2]`, `LAST_STORAGE_JSONS[2]`,
`LAST_WPT_REPORTS[2]`) keyed by `current_doc_index()`; every reader/
writer (callbacks, `resolve_null_origin`, `push_console_entry`,
`run_document_scripts` clears, `eval_in_realm`, heap/storage exports,
`drop_active_vm`, `ensure_active_vm`) reads/writes only the selected
slot, via `set_last_heap_stats` / `set_last_storage_json` helpers.
No ABI signature change. Extended
`test_v8_realms_isolated_per_document`: page script writes
`localStorage page-key=page-value` + `console.log('page-boot')`; chrome
sees neither in `hokka_v8_console_json`/`hokka_v8_storage_json`, and
`hokka_v8_console_clear()` on chrome leaves the page slot intact.

Batch 3 verified locally (Linux, this worktree, base `bd70dd3`):
- `cargo test --lib` (host/v8-host, rusty_v8 v136): 6 passed, 0 failed,
  warning-free rebuild — incl. extended isolation test.
- `make core` exit 0; `make multidoc-test` PASS (page 142/chrome 7,
  200 cycles growth 0 KiB; core_snapshot hashes unchanged:
  dom `afd8f0618564a522`, scene `d3bff6648ee843f8`, sem `8c4134413dacff63`).
- `make page-click-test` exit 0 (CLICKED OK, flex reflow, MessageChannel).
- `python3 judges/regression_gate.py --help` exit 0; `--self-test` PASS.
- `python3 judges/wpt_runner.py --hokka-only --suite url`: 912/915
  (99.7%) — identical to batch-1/2 baseline; 3 pre-existing FAILs.

Batch 4 (this commit, base `8b8ceda`): host-wide low-memory notification
reaches both parked isolates. Batches 2–3 keyed every V8 observable by
the Goose-selected document, and `hokka_v8_low_memory_notification`
followed the same rule — but its callers are OS memory-pressure handlers
(windows/macos/linux shells), so pressure arriving while chrome was
selected never reclaimed the page isolate's heap (and vice versa), despite
the "isolate(s)" contract. It now iterates both `[page, chrome]` slots,
notifies each parked isolate, and writes each heap snapshot to its own
slot via the new `set_last_heap_stats_at` helper. Entering a parked
isolate runs no script and reads no DOM, so the unselected document is
untouched apart from reclaiming its heap — no cross-document access.
No ABI signature change. Extended `test_v8_realms_isolated_per_document`
(heap phase): page garbage (50k objects) grows the page heap, is dropped,
and low-memory pressure delivered while chrome is selected must still
reclaim the page heap below the garbage peak, with page state intact.

Batch 4 verified locally (Linux, this worktree, base `8b8ceda`):
- `cargo test --lib` (host/v8-host, rusty_v8 v136): 6 passed, 0 failed —
  incl. extended isolation test (heap phase) and the parked-isolate
  low-memory probe. RED before the fix: page heap 1,159,896 -> 7,052,568
  used bytes unreclaimed while chrome selected.
- `make core` exit 0; `make multidoc-test` PASS (page 142/chrome 7,
  200 cycles growth 0 KiB; core_snapshot hashes unchanged:
  dom `afd8f0618564a522`, scene `d3bff6648ee843f8`, sem `8c4134413dacff63`).
- `make page-click-test` exit 0 (CLICKED OK, flex reflow, MessageChannel;
  required a worktree-local `CARGO_TARGET_DIR` rebuild — the shared
  `~/.cache/tetik-target` artifact referenced foreign-tree symbols
  `hokka_doc_encoding`/`hokka_encoding_encode_bytes`; stale
  `build/libhokka_v8.a` also had to be refreshed).
- `python3 judges/regression_gate.py --help` exit 0; `--self-test` PASS.
- `python3 judges/wpt_runner.py --hokka-only --suite url`: 912/915
  (99.7%) — identical to batch-1/2/3 baseline; 3 pre-existing FAILs.

Raw log: raw/judges.log. #206 stays OPEN: the variable-document stage
(records in shared arrays keyed by doc_id for a variable number of
documents) is not done — batches 2–4 complete the two fixed documents'
V8 realms, observables and pressure handling. #243 (iframe
subdocuments) remains blocked on that stage.

Batch 5 (this commit, base `57f3d0e`, judge-first): Scene IR items carry
their owning `doc_id` (stage 2). `SceneItem.pad1` (u16, written 0 at
three mints, never read by any host) becomes `doc_id` — same slot, same
struct size, so no ABI size change. `Engine` gains `doc_id` (set in
`main()`: page `DOC_PAGE`, chrome `DOC_CHROME`, next to the existing
`doc_tag`), and every mint stamps `eng.doc_id`: `emit_rect` /
`emit_text` / `emit_image_src` plus the `SCENE_GROUP_BEGIN`/`END`
wrappers in `finish_stacking_group`. `scene_to_json` mirrors it as
`"doc_id": N`. Hosts that ignore the field are unaffected; the
generated header exposes it as `doc_id_g`. New judge
`judges/multidoc/scene_doc_id_test.c` (RED first: build failure, no
`doc_id_g` member) requires every page item to carry 0 and every chrome
item to carry 1, through both `hokka_scene_item()` and the JSON.

Batch 5 verified locally (Linux, this worktree, base `57f3d0e`):
- `make multidoc-test` PASS: scene_doc_id (page items doc_id 0, chrome
  items doc_id 1), two_docs PASS (page 142/chrome 7, 200 cycles growth
  0 KiB); core_snapshot dom `afd8f0618564a522` and sem `8c4134413dacff63`
  unchanged, scene `d3bff6648ee843f8` -> `4ca1509b333d7406` (moves only
  by the new field).
- `cargo test --lib` 6/6 PASS incl. per-document realm isolation;
  `make page-click-test` exit 0; `make cli` exit 0 (rebuilt against the
  new header); `make citations` PASS (1243); regression_gate `--help`
  exit 0 + `--self-test` PASS; wpt_runner `--hokka-only --suite url`
  912/915 (99.7%, wpt_commit 7901dcf) — identical baseline.

Raw log: raw/judges.log. #206 stays OPEN: stage 3 (close-path
per-document ledger reporting preceding trim) and the variable-document
record stage remain; #243 remains blocked on that stage.

Batch 6 (this commit, base `db95aff`, judge `11f823c`): stage 3 close-path
per-document ledger reporting. `hokka_ledger_doc_bytes(doc_id)` returns one
document's accounted core bytes independent of selection; unknown id or a
closed document (no nodes, only the default style slot) reports 0.
`ledger_to_json` gains `"page_bytes"`; `browser_ui_bytes` routes through
`ledger_doc_bytes(DOC_CHROME)` so the chrome figure is selection-independent
and never double-counted (chrome-selected ledger still reports
`browser_ui_bytes` 0). New judge `judges/multidoc/ledger_doc_bytes_test.c`
was corrected during GREEN: it first asserted chrome bytes in the
chrome-selected JSON, which the no-double-count rule forbids; the check now
pins that rule plus `page_bytes` from either selection.

Batch 6 verified locally (Linux, this worktree, base `11f823c`):
- `make multidoc-test` PASS: ledger_doc_bytes page=39781 chrome=2608 bytes,
  close returns 0, survivor unchanged; two_docs PASS (page 142/chrome 7,
  200 cycles growth 0 KiB); scene_doc_id PASS; core_snapshot unchanged
  (dom `afd8f0618564a522`, scene `4ca1509b333d7406`, sem `8c4134413dacff63`).
- `make page-click-test` exit 0; `make citations` PASS (1249).
- `python3 judges/regression_gate.py --help` exit 0; `--self-test` PASS.
- `python3 judges/wpt_runner.py --hokka-only --suite url`: 912/915 (99.7%,
  wpt_commit 7901dcf) — identical baseline; 3 pre-existing FAILs.

Raw log: raw/judges-batch6.log. #206 stays OPEN: the variable-document
record stage (doc_id records in shared arrays for iframes/DOMParser)
remains; #243 remains blocked on that stage.

Batch 7 (this commit, base `136d6a0`, judge-first): nodes and attributes
report their owning document (stage 1). Handles already carry the
document tag in their top bit, so `hokka_dom_node_doc_id(handle)` and
`hokka_dom_attr_doc_id(handle, idx)` (via the one multiplexed
`hokka_dom_doc_id_query`) resolve the handle in the engine its tag
names — never `doc_cur` — and return DOC_PAGE/DOC_CHROME. Null or
destroyed handles and out-of-range attribute indexes return NONE_U32,
never a neighbouring document's id. No struct grows, so ledger byte
accounting is unchanged. A new judge,
`judges/multidoc/node_doc_id_test.c`, walks both documents' trees and
requires every parser-minted node and attribute to name its own
document, from either selection. Judge correction folded in:
`hokka_dom_create_by_name` takes `sl_u8`, not `char*`.

Batch 7 verified locally (Linux, this worktree, base `136d6a0`):
- `make multidoc-test` PASS: node_doc_id (page nodes/attrs doc 0,
  chrome doc 1, selection-independent; destroyed handle invalid),
  two_docs PASS (page 142/chrome 7, 200 cycles growth 0 KiB),
  scene_doc_id PASS, ledger_doc_bytes PASS (page=39781 chrome=2608);
  core_snapshot unchanged (dom `afd8f0618564a522`, scene
  `4ca1509b333d7406`, sem `8c4134413dacff63`).
- `make page-click-test` exit 0 (CLICKED OK, flex reflow,
  MessageChannel ping/clone); `make citations` PASS (1255).
- `python3 judges/regression_gate.py --help` exit 0; `--self-test` PASS.
- `python3 judges/wpt_runner.py --hokka-only --suite url`: 912/915
  (99.7%, wpt_commit 7901dcf) — identical baseline; 3 pre-existing
  FAILs, 0 crashed/timed-out.

Raw log: raw/judges-batch7.log. #206 stays OPEN: the variable-document
record stage (doc_id records in shared arrays for iframes/DOMParser)
remains; #243 remains blocked on that stage.

Batch 8 (this commit, base `7a93b75`, judge-first): Semantic IR nodes
carry their owning `doc_id` (stage 2, mirroring batch 5). `SemanticNode`
gains `doc_id: u16` between `flags` and `dom_slot` — the exact hole
`flags` + padding left, so the C struct grows by 0 bytes (32 B, ledger
accounting unchanged). Both mints stamp `eng.doc_id` (the Engine root in
`ensure_semantic` and `project_semantic_element`); `semantic_to_json`
mirrors it as `"doc_id": N` per node. `semantic_table` (the TSV bridge
format) is untouched. New judge `judges/multidoc/sem_doc_id_test.c`
parses the emitted JSON text and requires page nodes to name 0 and
chrome nodes to name 1 — and never the other id — from either selection.
Judge correction folded in: none needed; the RED run pre-fix failed all
four legs (exit 1) against a throwaway BUILD_DIR core.

Batch 8 verified locally (Linux, this worktree, base `7a93b75`):
- `make multidoc-test` PASS: sem_doc_id (page nodes doc_id 0, chrome
  nodes doc_id 1, selection-independent), two_docs PASS (page 142/chrome
  7, 200 cycles growth 0 KiB), scene_doc_id PASS, ledger_doc_bytes PASS
  (page=39781 chrome=2608), node_doc_id PASS; core_snapshot unchanged
  except sem (dom `afd8f0618564a522`, scene `4ca1509b333d7406` unchanged,
  sem `8c4134413dacff63` -> `efd68a939062bed7` by the new field).
- `make page-click-test` exit 0 (CLICKED OK, flex reflow,
  MessageChannel ping/clone); `make citations` PASS (1260).
- `python3 judges/regression_gate.py --help` exit 0; `--self-test` PASS.
- `python3 judges/wpt_runner.py --hokka-only --suite url`: 912/915
  (99.7%, wpt_commit 7901dcf) — identical baseline; 3 pre-existing
  FAILs, 0 crashed/timed-out.

Raw logs: raw/judges-batch8.log, raw/judges-batch8-red.log,
raw/judges-batch8-supplementary.log, raw/judges-batch8-wpt.log. #206
stays OPEN: the variable-document record stage (doc_id records in
shared arrays for iframes/DOMParser) remains; #243 remains blocked on
that stage.

Batch 9 (this commit, base `1f6d2e9`, judge-first): `hokka_dom_node_info`
resolves in the handle's document (stage 1, mirroring batch 7).
Batch 7 made a node's owning document reportable without consulting
`doc_cur`, but the tree queries behind it still resolved only in the
selected engine — a page handle read while chrome was selected (or
vice versa) returned 0 or the wrong tree. The export now routes by
the handle's document tag (`handle_doc_id` probe, page then chrome,
the same pattern as `hokka_dom_doc_id_query`); a handle neither
engine owns (null/stale/foreign) reports 0. Handle-returning ops
keep minting in the owning engine, so children and parents carry
the owning document's tag. No signature change; the `__doc` body is
unchanged. New judge `judges/multidoc/node_info_doc_test.c` walks
both trees via ops 2/5/6 from EITHER selection and pins chrome
`#addr` attr count/parent readable from page selection.

Batch 9 verified locally (Linux, this worktree, base `1f6d2e9`):
- `make multidoc-test` PASS: node_info_doc (both trees walkable from
  either selection; null handle 0), two_docs PASS (page 142/chrome
  7, 200 cycles growth 0 KiB), scene_doc_id PASS, ledger_doc_bytes
  PASS (page=39781 chrome=2608), node_doc_id PASS, sem_doc_id PASS;
  core_snapshot unchanged (dom `afd8f0618564a522`,
  scene `4ca1509b333d7406`, sem `efd68a939062bed7`).
- `make page-click-test` exit 0 (CLICKED OK, flex reflow,
  MessageChannel ping/clone); `make citations` PASS (1265).
- `python3 judges/regression_gate.py --help` exit 0; `--self-test` PASS.
- `python3 judges/wpt_runner.py --hokka-only --suite url`: 912/915
  (99.7%, wpt_commit 7901dcf) — identical baseline; 3 pre-existing
  FAILs, 0 crashed/timed-out.

Raw logs: raw/judges-batch9.log, raw/judges-batch9-red.log,
raw/judges-batch9-supplementary.log, raw/judges-batch9-wpt.log. #206
stays OPEN: the variable-document record stage (doc_id records in
shared arrays for iframes/DOMParser) remains; #243 remains blocked on
that stage.

Batch 10 (this commit, base `f2f2905`, judge-first): node reads resolve
in the handle's document; script prims refuse foreign handles (stage 1,
mirroring batch 9). `hokka_dom_get_text`, `hokka_dom_get_attr`,
`hokka_dom_tag_name`, `hokka_dom_is_alive` and `hokka_dom_attr_at` now
route by the handle's document tag (`handle_doc_id` probe, page then
chrome); a handle neither engine owns (null/stale/foreign) reads
empty/0. No signature change; the `__doc` bodies are unchanged.
Security gate: routing alone widens the script surface — the `__hk_*`
FFI globals are script-reachable in every realm and handles are
predictable (`gen|tag<<32|slot`), so a page script enumerating forged
chrome handles would read the privileged document (verified pre-gate:
raw/judges-batch10-forged-pre.log, LEAK slots 0-9 incl. the chrome
secret). `host/js_prims.c` therefore gates every handle-taking prim on
`handle_in_selected_document` (`hokka_dom_node_doc_id` ==
`hokka_doc_current`): reads, mutations, `find_by_id_in`, `data_op` and
`destroy` answer empty/0 for foreign handles in JS, while trusted C
host callers (shell, DevTools) keep the routed core reads. New judges:
`node_read_doc_test.c` (core reads selection-independent; null/stale)
and `v8_forged_handle_test.c` (real page/chrome realms; forged reads
empty, own reads normal). `two_docs_test` is_alive legs updated to the
batch-10 contract (resolve in owning engine + doc_id names).

Batch 10 verified locally (Linux, this worktree, base `f2f2905`):
- RED pre-fix: node_read_doc_test 9 FAIL legs exit 1 (cross-selection
  reads empty; baselines + null/stale pass). Pre-gate forged probe:
  page JS read chrome secret/text/attrs via forged handles (exit 1).
- `make multidoc-test` PASS: node_read_doc (both documents readable
  from either selection; null/stale empty), v8_forged_handle (no leak;
  own-node controls pass both realms), two_docs PASS (page 142/chrome
  7, 200 cycles growth 0 KiB), scene_doc_id PASS, ledger_doc_bytes
  PASS (page=39781 chrome=2608), node_doc_id PASS, sem_doc_id PASS,
  node_info_doc PASS; core_snapshot unchanged (dom `afd8f0618564a522`,
  scene `4ca1509b333d7406`, sem `efd68a939062bed7`).
- `make page-click-test` exit 0 (CLICKED OK, flex reflow,
  MessageChannel ping/clone); `make citations` PASS (1276).
- `python3 judges/regression_gate.py --help` exit 0; `--self-test` PASS.
- `python3 judges/wpt_runner.py --hokka-only --suite url`: 912/915
  (99.7%, wpt_commit 7901dcf) — identical baseline; 3 pre-existing
  FAILs, 0 crashed/timed-out.

Raw logs: raw/judges-batch10.log, raw/judges-batch10-red.log,
raw/judges-batch10-forged-pre.log,
raw/judges-batch10-supplementary.log, raw/judges-batch10-wpt.log. #206
stays OPEN: the variable-document record stage (doc_id records in
shared arrays for iframes/DOMParser) remains; #243 remains blocked on
that stage.

Batch 11 (base `6b3c569`, judge-first): node writes resolve in the
handle's document (stage 1, mirroring batches 9+10). The ten remaining
handle-taking DOM exports — `hokka_dom_set_text`, `hokka_dom_set_attr`,
`hokka_dom_attr_mut`, `hokka_dom_data_op`, `hokka_dom_unlink`,
`hokka_dom_destroy`, `hokka_dom_destroy_children`,
`hokka_dom_find_by_id_in`, `hokka_dom_append_child` and
`hokka_dom_tree_op` — now route by the handle's document tag
(`handle_doc_id` probe, page then chrome); a handle neither engine owns
(null/stale/foreign) answers 0/empty. Tree operations between two
handles resolve parent+child (and a non-null ref) through the new
`handle_pair_doc_id` probe and refuse a mixed-document pair with 0,
changing neither tree. No signature change; the `__doc` bodies are
unchanged; creation/query exports keep following the selection.
Script boundary unchanged: `host/js_prims.c` already gates every
handle-taking prim on the selected document (batch 10), so page JS
forging chrome handles still reads empty and now also writes nothing.

Batch 11 verified locally (Linux, this worktree, base `6b3c569`):
- RED pre-fix: node_write_doc_test 30 FAIL legs exit 1 (every
  cross-selection write mutated nothing; baselines + null/stale +
  mixed-pair refusals pass).
- `make multidoc-test` PASS: node_write_doc (writes land in the
  handle's own document from either selection, verified by routed
  read-backs; mixed pairs refused), v8_forged_handle extended (forged
  writes answer 0/`""`, chrome document byte-identical post-attack),
  two_docs PASS (page 142/chrome 7, 200 cycles growth 0 KiB),
  scene_doc_id PASS, ledger_doc_bytes PASS (page=39781 chrome=2608),
  node_doc_id PASS, sem_doc_id PASS, node_info_doc PASS,
  node_read_doc PASS; core_snapshot unchanged (dom `afd8f0618564a522`,
  scene `4ca1509b333d7406`, sem `efd68a939062bed7`).
- `make page-click-test` exit 0 (CLICKED OK, flex reflow,
  MessageChannel ping/clone); `make citations` PASS (1281).
- `python3 judges/regression_gate.py --help` exit 0; `--self-test` PASS.
- `python3 judges/wpt_runner.py --hokka-only --suite url`: 912/915
  (99.7%, wpt_commit 7901dcf) — identical baseline; 3 pre-existing
  FAILs, 0 crashed/timed-out.

Raw logs: raw/judges-batch11.log, raw/judges-batch11-red.log,
raw/judges-batch11-pageclick.log, raw/judges-batch11-citations.log,
raw/judges-batch11-rg.log, raw/judges-batch11-wpt.log. #206 stays OPEN:
the variable-document record stage (doc_id records in shared arrays
for iframes/DOMParser) remains; #243 remains blocked on that stage.

Batch 12 (base `6e744cf`, judge-first): create_element, listener_add and
semantic refs resolve in the handle's document (stage 1, mirroring
batches 9-11). `hokka_dom_create_element` with a non-zero parent,
`hokka_listener_add`, and `hokka_semantic_resolve_ref` now route by the
handle's document tag (`handle_doc_id` probe, page then chrome); a
handle neither engine owns answers 0. A non-zero parent that is
stale/foreign mints nothing (previously it minted a detached node in
the selected engine); parent 0 keeps minting in the selected document.
Dispatch begin/next/end/abort and `hokka_listener_remove` deliberately
stay selection-bound: frame ids carry no document tag, so a dispatch
must run under its owning selection — the new judge pins both that
cross-registered listeners are delivered by a dispatch in the owning
selection and that `hokka_dispatch_begin` refuses a foreign target.
No signature change. New judge `judges/multidoc/handle_route_doc_test.c`.

Batch 12 verified locally (Linux, this worktree, base `6e744cf`):
- RED pre-fix: handle_route_doc_test 16 FAIL legs exit 1 (cross-selection
  creates minted detached in the selected engine, listener_add and
  semantic refs resolved only under the matching selection).
- `make multidoc-test` PASS: handle_route_doc (creates land in the
  parent's document, listeners register + dispatch-deliver in the owning
  selection, refs resolve in the owning document; null/stale/forged-dead
  refused), v8_forged_handle PASS, two_docs PASS (page 142/chrome 7,
  200 cycles growth 0 KiB), scene_doc_id PASS, ledger_doc_bytes PASS
  (page=39781 chrome=2608), node_doc_id PASS, sem_doc_id PASS,
  node_info_doc PASS, node_read_doc PASS, node_write_doc PASS;
  core_snapshot unchanged (dom `afd8f0618564a522`,
  scene `4ca1509b333d7406`, sem `efd68a939062bed7`).
- `make page-click-test` exit 0 (CLICKED OK, flex reflow,
  MessageChannel ping/clone); `make citations` PASS (1287).
- `python3 judges/regression_gate.py --help` exit 0; `--self-test` PASS.
- `python3 judges/wpt_runner.py --hokka-only --suite url`: 912/915
  (99.7%, wpt_commit 7901dcf) — identical baseline; 3 pre-existing
  FAILs, 0 crashed/timed-out.

Raw logs: raw/judges-batch12.log, raw/judges-batch12-red.log,
raw/judges-batch12-pageclick.log, raw/judges-batch12-citations.log,
raw/judges-batch12-rg.log, raw/judges-batch12-wpt.log. #206 stays OPEN:
the variable-document record stage (doc_id records in shared arrays
for iframes/DOMParser) remains; #243 remains blocked on that stage.

Batch 13 (commits `790874a` RED judge, `99b73c3` + `fe31956` judge
corrections, `6da640b` fix; base `0ab895e`): dispatch begins, frame
steps and listener removal resolve in the owning document (stage 1,
mirroring batches 9-12). Batch 12 deliberately left dispatch
selection-bound because frame/listener ids were untagged sequential
counters minted identically by both engines. Chrome listener and
frame ids now mint with `DOC_CHROME_TAG` set (the stored records keep
the plain per-engine counters; page ids stay plain), so
`hokka_dispatch_begin` routes by its target handle's tag
(`handle_doc_id` probe, page then chrome; a target neither engine
owns answers 0 and begins nothing), `hokka_dispatch_next`/`end` route
by the frame id's tag (delivered chrome listener ids are stamped),
and `hokka_listener_remove` routes by the listener id's tag. Id 0
answers 0 without touching either engine (never minted; no orphan
counted). Interleaved page+chrome frames coexist — each engine's
stack, frozen path and listener scan stay its own, so a trusted host
driver no longer switches selection around dispatch. Abort/depth/
stop/cancel/orphan/default-run reads stay selection-bound (they act
on the selected engine's top frame/counters and take no id or handle
to route by). The dispatch state machine is unchanged. No signature
change. Script boundary unchanged: no `__hk_*` prim exposes dispatch
or listener ids (`host/js_prims.c` has no such prim), so id-tag
routing widens only the trusted C/Rust host surface — no js_prims
gate was needed. New judge `judges/multidoc/dispatch_route_doc_test.c`
(wired into `make multidoc-test`); the batch-12 judge's two
foreign-target-refused legs are superseded by this batch (its
registration legs unchanged).

Batch 13 verified locally (Linux, this worktree, base `790874a`):
- RED pre-fix: dispatch_route_doc_test 17 FAIL legs exit 1
  (cross-selection begins return 0, chrome ids untagged/colliding,
  orphan poll counted in the selected engine).
- `make multidoc-test` PASS: dispatch_route_doc (begins/next/end and
  listener_remove in the owning document from either selection;
  interleaved frames; buried-frame protocol errors counted in the
  owning engine only; null/stale/forged refused), handle_route_doc
  PASS, v8_forged_handle PASS, two_docs PASS (page 142/chrome 7,
  200 cycles growth 0 KiB), scene_doc_id PASS, ledger_doc_bytes PASS
  (page=39781 chrome=2608), node_doc_id PASS, sem_doc_id PASS,
  node_info_doc PASS, node_read_doc PASS, node_write_doc PASS;
  core_snapshot unchanged (dom `afd8f0618564a522`,
  scene `4ca1509b333d7406`, sem `efd68a939062bed7`).
- `make v8-judge` ALL V0 PASS (nested dispatch, live remove/add,
  real TerminateExecution teardown depth=0; tagged ids round-trip
  through the Rust trampoline unchanged for the page document).
- `make page-click-test` exit 0 (CLICKED OK, flex reflow,
  MessageChannel ping/clone); `make citations` PASS (1294).
- `python3 judges/regression_gate.py --help` exit 0; `--self-test`
  PASS.
- `python3 judges/wpt_runner.py --hokka-only --suite url`: 912/915
  (99.7%, wpt_commit 7901dcf) — identical baseline; 3 pre-existing
  FAILs, 0 crashed/timed-out.

Raw logs: raw/judges-batch13.log, raw/judges-batch13-red.log,
raw/judges-batch13-green.log, raw/judges-batch13-core.log,
raw/judges-batch13-pageclick.log, raw/judges-batch13-citations.log,
raw/judges-batch13-rg.log, raw/judges-batch13-wpt.log,
raw/judges-batch13-v8judge.log. #206 stays OPEN: the variable-document
record stage (doc_id records in shared arrays for iframes/DOMParser)
remains; #243 remains blocked on that stage.

Batch 14 (commits `a36294a` RED judge, `eafcf66` judge correction,
fix commit; base `741a673`): dispatch teardown resolves in the frame's
document (stage 1, mirroring batch 13). Batch 13 routed begin/next/end
by handle/id tag but left the teardown half selection-bound: the
saved-depth capture (`hokka_dispatch_depth`), `abort_to(depth)`, stop,
cancel and the orphan/default-run counters all read whichever engine
was selected, so a nested dispatch in document A terminated (V8
`TerminateExecution`, the every-exit-path teardown of [M:DISPATCH_SM])
while document B was selected leaked A's frames and orphaned its
frozen path, and a depth captured under the interrupting selection
named the wrong stack. Batch 14 adds ONE multiplexed export,
`hokka_dispatch_frame_op(op, frame_id, arg)` — Goose exports are
budget-capped, so no new per-verb exports — routing by the frame id's
batch-13 document tag exactly like next/end: op 0 DEPTH and ops
5/6 ORPHANS/DEFAULT_RUNS read the owning engine (frame 0 reads the
selected engine, the legacy capture point); op 1 ABORT_TO tears the
frame's document down to the plain depth in `arg`; op 2 ABORT_FRAME
pops the named top frame (and anything begun inside it) with no
default action, needing no selected-stack depth at all; op 3 STOP /
op 4 CANCEL set stopped/canceled on the named frame — top frame only,
since a listener runs on the top frame and mutating a buried frame
would corrupt the outer dispatch. Frame 0 names no frame: mutating
ops answer 0 and touch neither engine (mirroring batch-13 next(0)/
end(0)); unknown ops answer 0. The dispatch STATE MACHINE is
unchanged (`dispatch_stop`/`dispatch_cancel`/`dispatch_abort_to` keep
their bodies; three top-frame helpers join them in
`core/dispatch.goose`). The legacy exports keep their exact
selection-bound semantics for existing callers — pinned by the judge —
so the Rust trampoline (`host/v8-host/src/main.rs`, judge-only) and
the monograph protocol are untouched; the page-selection path is
identical for page frames, so even a future migration is a drop-in.
No signature change to any existing export. Script boundary
unchanged: no `__hk_*` prim exposes frame ids, and the one real-host
cancel binding keeps the legacy export — routing widens only the
trusted C/Rust host surface (#19). New judge
`judges/multidoc/dispatch_teardown_doc_test.c` (wired into
`make multidoc-test`); a judge correction folded in during GREEN:
four section-entry selection expectations named the wrong previous
document (core behavior was correct throughout; every routing leg
passed).

Batch 14 verified locally (Linux, this worktree, base `741a673`):
- RED pre-fix: `hokka_dispatch_frame_op` undeclared, build exit 2.
- `make multidoc-test` PASS: dispatch_teardown_doc (depth/abort_to/
  abort_frame/stop/cancel/counters in the owning document from either
  selection; buried frames refuse stop/cancel/abort-frame; frame 0 /
  forged / unknown-op refusals mutate nothing; legacy abort_to pinned
  selection-bound), dispatch_route_doc PASS, handle_route_doc PASS,
  v8_forged_handle PASS, two_docs PASS (page 142/chrome 7,
  200 cycles growth 0 KiB), scene_doc_id PASS, ledger_doc_bytes PASS
  (page=39781 chrome=2608), node_doc_id PASS, sem_doc_id PASS,
  node_info_doc PASS, node_read_doc PASS, node_write_doc PASS;
  core_snapshot unchanged (dom `afd8f0618564a522`,
  scene `4ca1509b333d7406`, sem `efd68a939062bed7`).
- `make v8-judge` ALL V0 PASS (nested dispatch, live remove/add,
  real TerminateExecution teardown depth=0 — legacy path unchanged).
- `make page-click-test` exit 0 (CLICKED OK, flex reflow,
  MessageChannel ping/clone); `make citations` PASS (1303).
- `python3 judges/regression_gate.py --help` exit 0; `--self-test`
  PASS.
- `python3 judges/wpt_runner.py --hokka-only --suite url`: 912/915
  (99.7%, wpt_commit 7901dcf) — identical baseline; 3 pre-existing
  FAILs, 0 crashed/timed-out.

Raw logs: raw/judges-batch14.log, raw/judges-batch14-red.log,
raw/judges-batch14-green.log, raw/judges-batch14-route13.log,
raw/judges-batch14-build.log, raw/judges-batch14-pageclick.log,
raw/judges-batch14-citations.log, raw/judges-batch14-rg.log,
raw/judges-batch14-wpt.log, raw/judges-batch14-v8judge.log. #206
stays OPEN: the variable-document record stage (doc_id records in
shared arrays for iframes/DOMParser) remains; #243 remains blocked on
that stage.

Batch 15 (commits `a4b7380` RED judge, fix commit; base `993318d`):
document queries and per-document focus resolve in the named
document without consulting `doc_cur` (stage 1, mirroring batches
7-14). Batches 7-14 routed every handle/id-taking export by its
document tag, but the unrooted document queries
(`hokka_dom_get_by_id`, `hokka_dom_query_selector`,
`hokka_dom_doc_root`, `hokka_dom_create_by_name`,
`hokka_dom_create_node`) still resolved only in the selected
engine — the one query family with no handle to route by — and
per-document focus (`eng.focus_dense` lives in Engine, so focus
itself is already per-document) was readable only under the
owning selection. Two multiplexed exports (Goose exports are
budget-capped, so no per-verb exports): `hokka_dom_doc_query(op,
doc_id, text, kind)` routes by the explicit doc_id — op 0
get-by-id, op 1 selector, op 2 doc_root, op 3 create-by-name,
op 4 create-node (text is the name/data slice; for NODE_TEXT the
name slice carries the character data, pinned via data_op) —
delegating to the existing per-document bodies unchanged;
`hokka_dom_focus_op`/`hokka_dom_focus_op_text` read FOCUSED (op 1)
and VALUE (op 2) in the document `doc_id` names from either
selection, while AT (op 0), KEY (op 3, returns 1 iff the key
submitted) and SUBMIT (op 4) keep legacy selected-document
keyboard semantics (keystrokes carry no document token). Unknown
ops and unknown doc_ids answer 0/"" and mint nothing. The legacy
unrooted/focus exports keep their exact selection-bound semantics
for existing callers (`host/js_prims.c`, shells) — pinned by the
judge. No signature change to any existing export. Script
boundary unchanged: no `__hk_*` prim exposes either new export,
so routing widens only the trusted C/Rust host surface (#19).
New judge `judges/multidoc/doc_query_route_doc_test.c` (wired
into `make multidoc-test`); two judge corrections folded in
during GREEN (both fixture bugs, core behavior correct
throughout, verified by throwaway probes): the page `#addr`
input was picked as the focus target instead of the form's `q`
(fixture now carries `#addr` as a <p>; the form's empty `q` is
the only page input), and create-node text data is asserted via
`data_op` (the name slice carries it for NODE_TEXT).

Batch 15 verified locally (Linux, this worktree, base `993318d`):
- RED pre-fix: `hokka_dom_doc_query`/`hokka_dom_focus_op`/
  `hokka_dom_focus_op_text` undeclared, build exit 1.
- `make multidoc-test` PASS: doc_query_route_doc RESULT PASS
  (routed get-by-id/selector/doc_root/create from either
  selection, misses answer 0, unknown op/doc refusals mint
  nothing, legacy exports pinned selection-bound, FOCUSED/VALUE
  per-document from either selection, KEY under chrome does not
  edit the page input), dispatch_teardown_doc PASS,
  dispatch_route_doc PASS, handle_route_doc PASS,
  v8_forged_handle PASS, two_docs PASS (page 142/chrome 7,
  200 cycles growth 0 KiB), scene_doc_id PASS, ledger_doc_bytes
  PASS (page=39781 chrome=2608), node_doc_id PASS, sem_doc_id
  PASS, node_info_doc PASS, node_read_doc PASS, node_write_doc
  PASS; core_snapshot unchanged (dom `afd8f0618564a522`,
  scene `4ca1509b333d7406`, sem `efd68a939062bed7`).
- `make v8-judge` ALL V0 PASS (nested dispatch, live remove/add,
  real TerminateExecution teardown depth=0 — legacy path
  unchanged).
- `make page-click-test` exit 0 (CLICKED OK, flex reflow,
  MessageChannel ping/clone); `make form-input-test` ALL PASS;
  `make citations` PASS (1311).
- `python3 judges/regression_gate.py --help` exit 0; `--self-test`
  PASS.
- `python3 judges/wpt_runner.py --hokka-only --suite url`:
  912/915 (99.7%, wpt_commit 7901dcf) — identical baseline;
  3 pre-existing FAILs, 0 crashed/timed-out.

Raw logs: raw/judges-batch15.log, raw/judges-batch15-red.log,
raw/judges-batch15-build.log, raw/judges-batch15-build2.log,
raw/judges-batch15-build3.log, raw/judges-batch15-green.log,
raw/judges-batch15-green2.log, raw/judges-batch15-green3.log,
raw/judges-batch15-pageclick.log, raw/judges-batch15-citations.log,
raw/judges-batch15-rg.log, raw/judges-batch15-wpt.log,
raw/judges-batch15-v8judge.log. #206 stays OPEN: the
variable-document record stage (doc_id records in shared arrays
for iframes/DOMParser) remains; #243 remains blocked on that stage.

Batch 16 (commits `2008ab9` RED judge + probe, fix commit; base
`aec2c2f`): per-document state and numeric/text mutations resolve
in the named document without consulting `doc_cur` (stage 1,
mirroring batches 7-15). The unrooted document-state family — counts
(nodes/styles/CSS rules/scripts/ext-CSS/images/font-faces/scene/
semantic), metadata (title/content height/canvas/timings), entry
slices (ext-CSS/script/font/image), CSS append paths, layout,
Scene/Semantic/ledger/dom dumps, and the M4 tab ledger — had no
document token and read only `doc_cur`. Two multiplexed exports
(Goose exports are budget-capped): `hokka_doc_state_op(op,
doc_id, arg1, arg2, arg_bytes)` carries numeric reads (ops 0-8
counts, 9 sleep-background, 10-15 tab register/transition/state/
gpu-bytes/set-reason/set-gpu-bytes, 16-18 stage timings truncated
to u64 microseconds, 19 ledger total, 20 layout, 22 append-css
empty, 23 compact, 24 trim, 25 image-set-meta, 26 canvas color,
27 content height milli-px, 28 script-is-module) delegating to
the existing per-document bodies (`ensure_semantic` before the
semantic count, `ledger_total_bytes`, `hokka_layout__doc`,
`hokka_append_css__doc`, `hokka_compact__doc`, `trim_memory`,
`hokka_image_set_meta__doc`); `hokka_doc_state_op_text(op,
doc_id, arg1, text)` carries slice reads (0 title, 1 ext-CSS
href, 2 script src, 3 script code, 4/5 font-face family/src,
6 image src, 7 scene JSON, 8 semantic JSON, 9 dom dump,
10 ledger JSON, 14 semantic table) plus slice writes (11 css-add,
12 script-set-code returning the boolean as "1"/"0", 13
append-css). Unknown ops/doc_ids answer 0/"" and mutate neither
engine; the legacy selection-bound exports keep their exact
semantics (pinned by the judge). No signature change to any
existing export. Script boundary unchanged: no `__hk_*` prim
exposes either new export, so routing widens only the trusted
C/Rust host surface (#19). New judge
`judges/multidoc/doc_state_route_doc_test.c` (wired into
`make multidoc-test`); judge corrections folded in during GREEN
(fixture bugs, core behavior correct throughout, verified by
throwaway probes preserved at raw/probe-batch16.c): three
`DOC_TAB_GPU_BYTES` calls carried a stray sixth argument, and
the stage-timings section re-parses the page fixture, so the
legacy script-code pin reads the re-parsed `var _x=1;`.

Batch 16 verified locally (Linux, this worktree, base `aec2c2f`):
- RED pre-fix: `hokka_doc_state_op`/`hokka_doc_state_op_text`
  undeclared, build exit 1 (raw/judges-batch16-red.log).
- `make multidoc-test` PASS: doc_state_route_doc RESULT PASS
  (routed counts/metadata/timings/ledger/tab reads and
  layout/css/script writes per document from either selection,
  unknown op/doc refusals mutate nothing, legacy exports pinned
  selection-bound), doc_query_route_doc PASS,
  dispatch_teardown_doc PASS, dispatch_route_doc PASS,
  handle_route_doc PASS, v8_forged_handle PASS, two_docs PASS
  (page 142/chrome 7, 200 cycles growth 0 KiB), scene_doc_id
  PASS, ledger_doc_bytes PASS (page=39781 chrome=2608),
  node_doc_id PASS, sem_doc_id PASS, node_info_doc PASS,
  node_read_doc PASS, node_write_doc PASS; core_snapshot
  unchanged (dom `afd8f0618564a522`, scene `4ca1509b333d7406`,
  sem `efd68a939062bed7`).
- `make v8-judge` ALL V0 PASS (nested dispatch, live remove/add,
  real TerminateExecution teardown depth=0 — legacy path
  unchanged).
- `make page-click-test` exit 0; `make form-input-test` ALL PASS;
  `make citations` PASS (1320).
- `python3 judges/regression_gate.py --help` exit 0; `--self-test`
  PASS.
- `python3 judges/wpt_runner.py --hokka-only --suite url`:
  912/915 (99.7%, wpt_commit 7901dcf) — identical baseline;
  3 pre-existing FAILs, 0 crashed/timed-out.

Raw logs: raw/judges-batch16.log, raw/judges-batch16-red.log,
raw/judges-batch16-build.log, raw/judges-batch16-build2.log,
raw/judges-batch16-build3.log, raw/judges-batch16-multidoc.log,
raw/judges-batch16-supplementary.log, raw/judges-batch16-rg.log,
raw/judges-batch16-wpt.log, raw/probe-batch16.c. #206 stays OPEN:
the variable-document record stage (doc_id records in shared
arrays for iframes/DOMParser) remains; #243 remains blocked on
that stage.

Batch 17 (commits `9f35bb0` RED judge + probe, fix commit; base
`912f82f`): pointer, selection and hit-test resolve in the named
document without consulting `doc_cur` (stage 1, mirroring batches
7-16). Hover (eng.hover_dense) and text selection
(eng.sel_anchor/focus/rects) are per-engine state, but the pointer
family in `core/pointer.goose` — move/leave/needs-layout,
select-click/begin/extend, selection all/clear/rect-count/rect/
text, hit-test owner — resolved only in the selected engine, as did
`hokka_hit_test_href/attr/image` in `hokka.goose`; a trusted host
driver hit-testing the chrome document under page selection
silently got the page's cursor, selection text, or a handle minted
in the wrong engine. Three multiplexed exports (Goose exports are
budget-capped), one per return shape: `hokka_pointer_op(op,
doc_id, arg1, arg2, arg_bytes)` carries the numeric and handle ops
(0 move, 1 leave, 2 needs-layout, 3 select-click with arg_bytes =
click count, 4 begin-select, 5 extend-select, 6 selection-all,
7 selection-clear, 8 rect-count, 10 hit-test-owner; point
coordinates ride arg1/arg2 in milli-pixels) delegating to the
existing per-document bodies unchanged; `hokka_pointer_op_text(op,
doc_id, arg1, arg2, text)` carries href/attr/image slice reads
plus selection text; `hokka_pointer_op_rect(doc_id, idx)` returns
the SelRect by value (signed float geometry cannot ride the u64
multiplex). Unknown ops/doc_ids answer 0/""/zero-rect and mutate
neither engine; the legacy selection-bound exports keep their
exact semantics (pinned by the judge). No signature change to any
existing export. Script boundary unchanged: no `__hk_*` prim
exposes any pointer export (`host/js_prims.c` has no pointer prim
at all, #19) — routing widens only the trusted C/Rust host surface.
New judge `judges/multidoc/pointer_route_doc_test.c` (wired into
`make multidoc-test`); judge corrections folded in during GREEN
(fixture bugs, core behavior correct throughout, verified by a
throwaway probe preserved at raw/probe-batch17.c): an <img> emits
its SCENE_IMAGE item only after the host records decoded meta
(legacy selection-bound `hokka_image_set_meta_decoded` + relayout,
the host decode contract), so the fixture supplies meta before
capturing geometry probes; the needs-layout flag is sticky
`scene_dirty` (consumed by relayout, not by reading), so the leg
consumes the page flag first and pins that a chrome-only hover
move sets only chrome's flag; a plain click collapses
anchor==focus and rebuilds zero rects even on the legacy path, so
the rect leg pins count 0 after begin and >0 after extend.

Batch 17 verified locally (Linux, this worktree, base `912f82f`):
- RED pre-fix: the three exports undeclared, build exit 2
  (raw/judges-batch17-red.log).
- `make multidoc-test` PASS: pointer_route_doc RESULT PASS
  (routed move/href/attr/image and selection writes per document
  from either selection, unknown op/doc refusals mutate nothing,
  legacy exports pinned selection-bound), doc_state_route_doc
  PASS, doc_query_route_doc PASS, dispatch_teardown_doc PASS,
  dispatch_route_doc PASS, handle_route_doc PASS,
  v8_forged_handle PASS, two_docs PASS (page 142/chrome 7,
  200 cycles growth 0 KiB), scene_doc_id PASS, ledger_doc_bytes
  PASS (page=39781 chrome=2608), node_doc_id PASS, sem_doc_id
  PASS, node_info_doc PASS, node_read_doc PASS, node_write_doc
  PASS; core_snapshot unchanged (dom `afd8f0618564a522`,
  scene `4ca1509b333d7406`, sem `efd68a939062bed7`).
- `make v8-judge` ALL V0 PASS; `make page-click-test` exit 0
  (CLICKED OK); `make form-input-test` ALL PASS;
  `make pointer-selection-test` RESULT all checks passed;
  `make citations` PASS (1328).
- `python3 judges/regression_gate.py --help` exit 0; `--self-test`
  PASS.
- `python3 judges/wpt_runner.py --hokka-only --suite url`:
  912/915 (99.7%, wpt_commit 7901dcf) — identical baseline;
  3 pre-existing FAILs, 0 crashed/timed-out.

Raw logs: raw/judges-batch17-red.log, raw/judges-batch17-green.log,
raw/judges-batch17-green2.log, raw/judges-batch17-green3.log,
raw/judges-batch17-green4.log, raw/judges-batch17-multidoc.log,
raw/judges-batch17-supplementary.log, raw/judges-batch17-rg.log,
raw/judges-batch17-wpt.log, raw/probe-batch17.c. #206 stays OPEN:
the variable-document record stage (doc_id records in shared
arrays for iframes/DOMParser) remains; #243 remains blocked on
that stage.

Batch 18 (commits `8ef7510` RED judge + probes, fix commit; base
`c20a467`): document lifecycle resolves in the named document
without consulting `doc_cur` (stage 1, mirroring batches 7-17).
The lifecycle family — `hokka_doc_reset`, `hokka_load_html`,
`hokka_parse_html_only`, `hokka_set_doc_charset`,
`hokka_set_js_enabled`, `hokka_set_preferred_dark`,
`hokka_stress_alloc` — took no handle or id and acted only on the
selected engine, so a trusted host driver rebuilding the chrome
document under page selection silently rebuilt the page. Two
multiplexed exports (Goose exports are budget-capped), one per
input shape: `hokka_doc_lifecycle_op(op, doc_id, arg1, arg2,
arg_bytes)` carries reset (returns 1), load (arg1 = viewport width
milli-px; arg_bytes = 0 performs the empty-source parse whose
bytes ride the text multiplex), parse-only, js-enabled and
preferred-dark flag sets (arg1 = 0/1), and stress-alloc (arg1 =
bytes, returns the stored length), delegating to the existing
per-document bodies unchanged; `hokka_doc_lifecycle_op_text(op,
doc_id, arg1, arg2, text)` carries load/parse source bytes
(returning the boolean scene/node flag as "1"/"0", mirroring the
batch-16 script-set-code convention) and the charset label. Unknown
ops/doc_ids answer 0/"" and mutate neither engine; the legacy
selection-bound exports keep their exact semantics (pinned by the
judge). No signature change to any existing export. Script
boundary unchanged: no `__hk_*` prim exposes either new export,
so routing widens only the trusted C/Rust host surface (#19).
New judge `judges/multidoc/doc_lifecycle_route_doc_test.c`
(wired into `make multidoc-test`); judge corrections folded in
during GREEN (fixture bugs, core behavior correct throughout,
verified by throwaway probes preserved at raw/probe-batch18.c
and raw/probe2-batch18.c): the text multiplex returns a slice,
so call sites pass the length out-param; the batch-16 routed
layout op never recomputes styles, so the dark-canvas leg verifies
via a recompute under each document's own selection; the reset
legs re-establish titled fixtures first (earlier sections had
replaced both documents); an empty numeric load parses to a
4-node skeleton (scene 0), pinned against the legacy count.

Batch 18 verified locally (Linux, this worktree, base `c20a467`):
- RED pre-fix: the two exports undeclared, build exit 2
  (raw/judges-batch18-red.log).
- `make multidoc-test` PASS: doc_lifecycle_route_doc RESULT
  PASS (routed load/parse/reset/js/charset/dark/stress per
  document from either selection, unknown op/doc refusals mutate
  nothing, legacy exports pinned selection-bound),
  pointer_route_doc PASS, doc_state_route_doc PASS,
  doc_query_route_doc PASS, dispatch_teardown_doc PASS,
  dispatch_route_doc PASS, handle_route_doc PASS,
  v8_forged_handle PASS, two_docs PASS (page 142/chrome 7,
  200 cycles growth 0 KiB), scene_doc_id PASS, ledger_doc_bytes
  PASS (page=39781 chrome=2608), node_doc_id PASS, sem_doc_id
  PASS, node_info_doc PASS, node_read_doc PASS, node_write_doc
  PASS; core_snapshot unchanged (dom `afd8f0618564a522`,
  scene `4ca1509b333d7406`, sem `efd68a939062bed7`).
- `make v8-judge` ALL V0 PASS; `make page-click-test` exit 0
  (CLICKED OK); `make form-input-test` ALL PASS;
  `make citations` PASS (1336).
- `python3 judges/regression_gate.py --help` exit 0; `--self-test`
  PASS.
- `python3 judges/wpt_runner.py --hokka-only --suite url`:
  912/915 (99.7%, wpt_commit 7901dcf) — identical baseline;
  3 pre-existing FAILs, 0 crashed/timed-out.

Raw logs: raw/judges-batch18-red.log, raw/judges-batch18-probe.log,
raw/judges-batch18-probe2.log, raw/judges-batch18-build.log,
raw/judges-batch18-build2.log, raw/judges-batch18-build3.log,
raw/judges-batch18-green.log, raw/judges-batch18-green2.log,
raw/judges-batch18-multidoc.log, raw/judges-batch18-citations.log,
raw/judges-batch18-pageclick.log, raw/judges-batch18-forminput.log,
raw/judges-batch18-v8judge.log, raw/judges-batch18-rg.log,
raw/judges-batch18-wpt.log, raw/judges-batch18-wpt.json,
raw/probe-batch18.c, raw/probe2-batch18.c. #206 stays OPEN:
the variable-document record stage (doc_id records in shared
arrays for iframes/DOMParser) remains; #243 remains blocked on
that stage.

Batch 19 (commits `6fef41d` RED judge + probes, fix commit; base
`5d2722d`): Scene IR item/text reads, recompute-and-layout,
trampoline step queue, tab reason and html5lib tree dump resolve
in the named document without consulting `doc_cur` (stage 1,
mirroring batches 7-18). The remaining selection-bound family
whose shape the existing multiplexes could not carry:
`hokka_scene_item` returns a 150-byte SceneItem by value (the
batch-17 `hokka_pointer_op_rect` precedent: one struct multiplex
`hokka_scene_item_op(doc_id, idx)`, zero item for unknown
doc/index); `hokka_scene_text`/`hokka_scene_font_family` read the
selected engine's text buffer; `hokka_recompute_and_layout`
restyled only the selected engine (the batch-18 dark leg had to
recompute under each document's own selection for this reason);
`hokka_step_queue`/`hokka_step`/`hokka_step_arg` addressed only
the selected engine's pending intent; `hokka_tab_reason` read
only the selected tab ledger; `hokka_html5lib_tree_dump`
serialised only the selected engine. Numeric extensions to
`hokka_doc_state_op`: 29 recompute (arg1 = viewport milli-px,
1024.0 when 0), 30 step-queue (arg1 = kind, arg_bytes = arg),
31 step (consume), 32 step-arg (no consume). Text extensions to
`hokka_doc_state_op_text`: 15 scene text, 16 scene font family,
17 tab reason, 18 html5lib tree dump. All delegate to the
existing per-document bodies unchanged. Unknown ops/doc_ids
answer 0/""/zero-item and mutate neither engine; the legacy
selection-bound exports keep their exact semantics (pinned by
the judge). No signature change to any existing export. Script
boundary unchanged: no `__hk_*` prim exposes any of these
exports (verified by grep over host/js_prims.c: 0 hits for
scene_item_op/step-queue/scene-text routing, #19) — routing
widens only the trusted C/Rust host surface. New judge
`judges/multidoc/scene_route_doc_test.c` (wired into
`make multidoc-test`); judge corrections folded in during GREEN
(fixture bugs, core correct throughout, verified by throwaway
probes preserved at raw/probe-batch19.c, raw/probe2-batch19.c,
raw/probe3-batch19.c, raw/probe4-batch19.c): the chrome-before
capture passed a length out-param alongside the call writing it
(C argument evaluation order read the stale 0 — probe4 shows
len=17 with empty bytes), fixed by capturing in two statements;
remaining multi-argument reads (image-set-meta-decoded full
dimensions, image-target-size, url-resolve two-slice shape,
html5lib-tokens state shape, form input_at/key/submit keyboard
path) stay selection-bound by design and are named as the
residue for batch 20.

Batch 19 verified locally (Linux, this worktree, base `5d2722d`):
- RED pre-fix: `hokka_scene_item_op` undeclared, build exit 1
  (raw/judges-batch19-red.log).
- `make multidoc-test` PASS: scene_route_doc RESULT PASS
  (routed item/text/font/recompute/step/tab-reason/tree per
  document from either selection, unknown op/doc refusals mutate
  nothing, legacy exports pinned selection-bound),
  doc_lifecycle_route_doc PASS, pointer_route_doc PASS,
  doc_state_route_doc PASS, doc_query_route_doc PASS,
  dispatch_teardown_doc PASS, dispatch_route_doc PASS,
  handle_route_doc PASS, v8_forged_handle PASS, two_docs PASS
  (page 142/chrome 7, 200 cycles growth 0 KiB), scene_doc_id
  PASS, ledger_doc_bytes PASS (page=39781 chrome=2608),
  node_doc_id PASS, sem_doc_id PASS, node_info_doc PASS,
  node_read_doc PASS, node_write_doc PASS; core_snapshot
  unchanged (dom `afd8f0618564a522`, scene `4ca1509b333d7406`,
  sem `efd68a939062bed7`).
- `make v8-judge` ALL V0 PASS; `make page-click-test` exit 0;
  `make form-input-test` ALL PASS;
  `make pointer-selection-test` RESULT all checks passed;
  `make citations` PASS (1343).
- `python3 judges/regression_gate.py --help` exit 0; `--self-test`
  PASS.
- `python3 judges/wpt_runner.py --hokka-only --suite url`:
  912/915 (99.7%, wpt_commit 7901dcf) — identical baseline;
  3 pre-existing FAILs, 0 crashed/timed-out.

Raw logs: raw/judges-batch19-red.log, raw/judges-batch19-probe.log,
raw/judges-batch19-probe2.log, raw/judges-batch19-probe3.log,
raw/judges-batch19-probe4.log, raw/judges-batch19-build.log,
raw/judges-batch19-build2.log, raw/judges-batch19-build3.log,
raw/judges-batch19-build4.log, raw/judges-batch19-green.log,
raw/judges-batch19-multidoc.log, raw/judges-batch19-citations.log,
raw/judges-batch19-pageclick.log, raw/judges-batch19-forminput.log,
raw/judges-batch19-pointersel.log, raw/judges-batch19-v8judge.log,
raw/judges-batch19-rg.log, raw/judges-batch19-wpt.log,
raw/judges-batch19-wpt.json, raw/probe-batch19.c,
raw/probe2-batch19.c, raw/probe3-batch19.c, raw/probe4-batch19.c.
#206 stays OPEN: the variable-document record stage (doc_id
records in shared arrays for iframes/DOMParser) remains; #243
remains blocked on that stage.

Batch 20 (commits `f33ed36` RED judge + probes, fix commit; base
`b507c56`): the multi-argument residue named by batch 19 resolves
in the named document without consulting `doc_cur` (stage 1,
mirroring batches 7-19). The remaining selection-bound family whose
shape the existing multiplexes could not carry:
`hokka_image_set_meta_decoded` (seven fields) and
`hokka_image_target_size` (idx, nat w/h, viewport, DPR) resolved
only in the selected engine; `hokka_url_resolve(base, rel)` and
`hokka_html5lib_tokens(src, state_id, last_tag)` carry two slices
and write the selected engine's out_buf, so resolving for the other
document required switching selection and clobbered the caller's
pending slice; and the form keyboard path (batch 15 routed only the
focus READS) — `hokka_input_at`/`hokka_input_key`/
`hokka_form_submit` — could not drive the other document's input
without switching. Numeric `hokka_image_op`: 0 SET_META_DECODED
(arg1 = image index, arg2 = failed 0/1, arg_bytes =
img_id<<56 | nat_w<<40 | nat_h<<24 | dec_w<<12 | dec_h — 12-bit
dimension fields, 0..4095, the layout copy cap, so the full decoded
record rides the u64 without loss), 1 TARGET_SIZE (arg1 = index,
arg2 = nat_w<<12 | nat_h, arg_bytes = viewport milli<<32 | DPR
milli-units; 0 viewport -> the body's 900.0 floor). Text
`hokka_doc_url_op_text`: 0 URL_RESOLVE (text = base, text2 = rel),
1 HTML5LIB_TOKENS (text = source, arg1 = state id, text2 = last
tag) — each writing the NAMED document's out_buf. Focus extensions:
`hokka_dom_focus_op` 5 AT_IN_DOC (x/y milli in the named document;
a miss clears only that document's focus) and 6 KEY_IN_DOC (key
code/codepoint in the named document; returns 1 on submit, the op-3
shape), plus `hokka_dom_focus_op_text` 5 SUBMIT_IN_DOC (the named
document's form URL). Ops 0/3/4 keep their exact legacy
selection-bound semantics. All delegate to the existing
per-document bodies unchanged. Unknown ops/doc_ids answer
0/"" and mutate neither engine; the legacy selection-bound exports
keep their exact semantics (pinned by the judge). No signature
change to any existing export. Script boundary unchanged: no
`__hk_*` prim exposes any of these exports (verified by grep over
host/js_prims.c: 0 hits for image_op/doc_url_op/in-doc focus ops,
#19) — routing widens only the trusted C/Rust host surface. New
judge `judges/multidoc/residue_route_doc_test.c` (wired into
`make multidoc-test`); judge corrections folded in during GREEN
(fixture bug, core correct throughout, probes at
raw/probe3-batch20.c, raw/probe4-batch20.c): leg 3's routed chrome
meta + recompute emits chrome's image item and pushes its input
down (centre ~106600 milli-px, probe4), so the chrome AT_IN_DOC leg
and the legacy pin re-read live centres under each selection
instead of reusing load-time points; the legacy AT pin now also
observes page focus staying 1 after AT under chrome and the same
point focusing page under page selection. Probe-verified
discriminators: target sizes page 120x80 vs chrome 160x100, forms
/search?q=hi vs /chrome-search?cq=x, per-engine out_buf isolation
(a page tokens slice keeps its bytes across a chrome url_resolve —
probe2-batch20; one shared buffer would overwrite the head).

Batch 20 verified locally (Linux, this worktree, base `b507c56`):
- RED pre-fix: `hokka_image_op`/`hokka_doc_url_op_text` undeclared,
  build exit 1 (raw/judges-batch20-red.log).
- `make multidoc-test` PASS: residue_route_doc RESULT PASS
  (routed meta/target-size/url/tokens/form per document from either
  selection, unknown op/doc refusals mutate nothing, legacy exports
  pinned selection-bound), scene_route_doc PASS,
  doc_lifecycle_route_doc PASS, pointer_route_doc PASS,
  doc_state_route_doc PASS, doc_query_route_doc PASS,
  dispatch_teardown_doc PASS, dispatch_route_doc PASS,
  handle_route_doc PASS, v8_forged_handle PASS, two_docs PASS
  (page 142/chrome 7, 200 cycles growth 0 KiB), scene_doc_id
  PASS, ledger_doc_bytes PASS (page=39781 chrome=2608),
  node_doc_id PASS, sem_doc_id PASS, node_info_doc PASS,
  node_read_doc PASS, node_write_doc PASS; core_snapshot
  unchanged (dom `afd8f0618564a522`, scene `4ca1509b333d7406`,
  sem `efd68a939062bed7`).
- `make v8-judge` ALL V0 PASS; `make page-click-test` exit 0;
  `make form-input-test` ALL PASS;
  `make pointer-selection-test` RESULT all checks passed;
  `make citations` PASS (1351).
- `python3 judges/regression_gate.py --help` exit 0; `--self-test`
  PASS.
- `python3 judges/wpt_runner.py --hokka-only --suite url`:
  912/915 (99.7%, wpt_commit 7901dcf) — identical baseline;
  3 pre-existing FAILs, 0 crashed/timed-out.

Raw logs: raw/judges-batch20-red.log, raw/judges-batch20-probe.log,
raw/judges-batch20-probe2.log, raw/judges-batch20-probe3.log,
raw/judges-batch20-probe4.log, raw/judges-batch20-build.log,
raw/judges-batch20-build2.log, raw/judges-batch20-core.log,
raw/judges-batch20-green.log, raw/judges-batch20-multidoc.log,
raw/judges-batch20-citations.log, raw/judges-batch20-pageclick.log,
raw/judges-batch20-forminput.log, raw/judges-batch20-pointersel.log,
raw/judges-batch20-v8judge.log, raw/judges-batch20-rg.log,
raw/judges-batch20-wpt.log, raw/judges-batch20-wpt.json,
raw/probe-batch20.c, raw/probe2-batch20.c, raw/probe3-batch20.c,
raw/probe4-batch20.c.
#206 stays OPEN: the variable-document record stage (doc_id
records in shared arrays for iframes/DOMParser) remains; #243
remains blocked on that stage.

Batch 21 (commits `80381d3` RED judge + probe, fix commit; base
`b0674a6`): stage timings resolve losslessly in the named document
(stage 1, mirroring batches 19-20). The last struct-shaped read whose
named-document route was lossy: `hokka_stage_timings()` returns the
selected engine's StageTimings (three f64 microsecond fields) by
value from `doc_cur` only, and the batch-16 numeric route (ops 16-18)
truncates each field to u64, so a host composing both documents under
one selection could not read the other document's triple losslessly
(probe-batch21: page html 40804.425us vs chrome 658.431us; op16 reads
back 40804, discarding the fraction). One struct export
`hokka_stage_timings_op(doc_id)` (scene_item_op precedent; zero triple
for unknown doc_id), delegating to the existing per-document body
unchanged. The batch-16 u64 ops keep their truncating semantics and
the legacy selection-bound export keeps its exact semantics (both
pinned by the judge); no signature change. Script boundary unchanged:
no `__hk_*` prim exposes the new export (grep-verified in
host/js_prims.c: 0 hits, #19). New judge
`judges/multidoc/stage_timings_route_doc_test.c` (wired into
`make multidoc-test`). With this batch every legacy export family has
a named-document route; what remains of #206 stage 1 is the
variable-document record stage (`doc_id` records in shared arrays for
iframes/DOMParser), which #243 waits on.

Batch 21 verified locally (Linux, this worktree, base `b0674a6`):
- RED pre-fix: `hokka_stage_timings_op` undeclared, build exit 2
  (raw/judges-batch21-red.log).
- `make multidoc-test` PASS: stage_timings_route_doc RESULT PASS
  (routed triple exact from either selection incl. fractional
  microseconds, unknown doc answers the zero triple and mutates
  nothing, truncated u64 ops and legacy read pinned selection-bound),
  residue_route_doc PASS, scene_route_doc PASS,
  doc_lifecycle_route_doc PASS, pointer_route_doc PASS,
  doc_state_route_doc PASS, doc_query_route_doc PASS,
  dispatch_teardown_doc PASS, dispatch_route_doc PASS,
  handle_route_doc PASS, v8_forged_handle PASS, two_docs PASS
  (page 142/chrome 7, 200 cycles growth 0 KiB), scene_doc_id PASS,
  ledger_doc_bytes PASS (page=39781 chrome=2608), node_doc_id PASS,
  sem_doc_id PASS, node_info_doc PASS, node_read_doc PASS,
  node_write_doc PASS; core_snapshot unchanged (dom
  `afd8f0618564a522`, scene `4ca1509b333d7406`, sem
  `efd68a939062bed7`).
- `make v8-judge` ALL V0 PASS; `make page-click-test` exit 0;
  `make form-input-test` ALL PASS;
  `make pointer-selection-test` RESULT all checks passed;
  `make citations` PASS (1357).
- `python3 judges/regression_gate.py --help` exit 0; `--self-test`
  PASS.
- `python3 judges/wpt_runner.py --hokka-only --suite url`:
  912/915 (99.7%, wpt_commit 7901dcf) — identical baseline;
  3 pre-existing FAILs, 0 crashed/timed-out.

Raw logs: raw/judges-batch21-red.log, raw/judges-batch21-probe.log,
raw/judges-batch21-build.log, raw/judges-batch21-core.log,
raw/judges-batch21-green.log, raw/judges-batch21-multidoc.log,
raw/judges-batch21-citations.log, raw/judges-batch21-pageclick.log,
raw/judges-batch21-forminput.log, raw/judges-batch21-pointersel.log,
raw/judges-batch21-v8judge.log, raw/judges-batch21-rg.log,
raw/judges-batch21-wpt.log, raw/judges-batch21-wpt.json,
raw/judges-batch21-wpt.html, raw/probe-batch21.c.
#206 stays OPEN: the variable-document record stage (doc_id
records in shared arrays for iframes/DOMParser) remains; #243
remains blocked on that stage.

Batch 22 (commits `84595d3` RED judge, fix commit; base
`68d7897`): content height resolves losslessly in the named document
(stage 1, mirroring batches 19-21). The last float-scalar read whose
named-document route was lossy: `hokka_content_height()` returns the
selected engine's f32 laid-out height by value from `doc_cur` only,
and the batch-16 numeric route (op 27) answers milli-pixels truncated
to u64 (`(eng.content_height * 1000.0) as u64`), so a host composing
both documents under one selection could not read the other
document's height at full f32 precision (a sub-milli-pixel fraction
is discarded by op 27). One float-returning multiplex
`hokka_content_height_op(doc_id)` (stage_timings_op precedent; 0.0
for unknown doc_id), delegating to the existing per-document body
unchanged. The batch-16 op 27 keeps its truncating milli-pixel
semantics and the legacy selection-bound export keeps its exact
semantics (both pinned by the judge); no signature change. Script
boundary unchanged: no `__hk_*` prim exposes the new export
(grep-verified in host/js_prims.c: 0 hits, #19). New judge
`judges/multidoc/content_height_route_doc_test.c` (wired into
`make multidoc-test`). With this batch every float-scalar legacy
read has a lossless named-document route; what remains of #206
stage 1 is the variable-document record stage (`doc_id` records in
shared arrays for iframes/DOMParser), which #243 waits on.

Batch 22 verified locally (Linux, this worktree, base `68d7897`):
- RED pre-fix: `hokka_content_height_op` undeclared, build exit 2
  (raw/judges-batch22-red.log).
- `make multidoc-test` PASS: content_height_route_doc RESULT PASS
  (routed height exact from either selection, unknown doc answers 0.0
  and mutates nothing, truncated op-27 and legacy read pinned
  selection-bound), stage_timings_route_doc PASS,
  residue_route_doc PASS, scene_route_doc PASS,
  doc_lifecycle_route_doc PASS, pointer_route_doc PASS,
  doc_state_route_doc PASS, doc_query_route_doc PASS,
  dispatch_teardown_doc PASS, dispatch_route_doc PASS,
  handle_route_doc PASS, v8_forged_handle PASS, two_docs PASS
  (page 142/chrome 7, 200 cycles growth 0 KiB), scene_doc_id PASS,
  ledger_doc_bytes PASS (page=39781 chrome=2608), node_doc_id PASS,
  sem_doc_id PASS, node_info_doc PASS, node_read_doc PASS,
  node_write_doc PASS; core_snapshot unchanged (dom
  `afd8f0618564a522`, scene `4ca1509b333d7406`, sem
  `efd68a939062bed7`).
- `make v8-judge` ALL V0 PASS; `make page-click-test` exit 0;
  `make form-input-test` ALL PASS;
  `make pointer-selection-test` RESULT all checks passed;
  `make citations` PASS (1363).
- `python3 judges/regression_gate.py --help` exit 0; `--self-test`
  PASS.
- `python3 judges/wpt_runner.py --hokka-only --suite url`:
  912/915 (99.7%, wpt_commit 7901dcf) — identical baseline;
  3 pre-existing FAILs, 0 crashed/timed-out.

Raw logs: raw/judges-batch22-red.log, raw/judges-batch22-build.log,
raw/judges-batch22-green.log, raw/judges-batch22-multidoc.log,
raw/judges-batch22-citations.log, raw/judges-batch22-pageclick.log,
raw/judges-batch22-forminput.log, raw/judges-batch22-pointersel.log,
raw/judges-batch22-v8judge.log, raw/judges-batch22-rg.log,
raw/judges-batch22-wpt.log, raw/judges-batch22-wpt.json,
raw/judges-batch22-wpt.html.
#206 stays OPEN: the variable-document record stage (doc_id
records in shared arrays for iframes/DOMParser) remains; #243
remains blocked on that stage.

Batch 23 (commits `0c65a45` RED judge, fix commit; base
`3043205`): an unparented element mints as the named document's root
(stage 1, mirroring batches 15-22). The last selection-bound mint:
`hokka_dom_create_element(0, tag)` mints only in the selected engine,
and when that engine has no root it stamps the new node as `doc_root`
(`hokka_dom_create_element__doc`) — the only root-stamping mint in
the core. The batch-15 named-document route (`hokka_dom_doc_query`
ops 3/4) mints detached nodes in the named document but never stamps
`doc_root`, so a host driver resetting (or never loading) the chrome
document could not mint its root from either selection without
switching selection (which also clobbers pending slices). One new op
on the existing multiplex, no new export and no signature change:
op 5 CREATE_ELEMENT_ROOT (`kind` = raw u16 tag id, e.g. 9 for div)
delegates to the existing `hokka_dom_create_element__doc(eng, 0,
tag)` body unchanged — mint, tag lookup, doc_root-if-empty — in the
document `doc_id` names from either selection. The legacy
selection-bound export keeps its exact semantics (pinned by the
judge, mirroring the batch-12 parent-0 pin); script boundary
unchanged: no `__hk_*` prim exposes `hokka_dom_doc_query`
(grep-verified in host/js_prims.c: 0 hits, #19). New judge
`judges/multidoc/root_mint_route_doc_test.c` (wired into
`make multidoc-test`). With this batch every legacy export resolves
in its named document; what remains of #206 stage 1 is the
variable-document record stage (`doc_id` records in shared arrays
for iframes/DOMParser), which #243 waits on.

Batch 23 verified locally (Linux, this worktree, base `3043205`):
- RED pre-fix: `hokka_dom_doc_query` op 5 unknown, answers 0;
  root_mint_route_doc RESULT FAIL (9 checks), exit 1
  (raw/judges-batch23-red.log).
- `make multidoc-test` PASS: root_mint_route_doc RESULT PASS
  (routed root mint exact from either selection incl. tag/doc_id/
  doc_root reads, second mint detached and root unmoved, unknown-doc
  refusal mints nothing, legacy parent-0 mint pinned
  selection-bound), content_height_route_doc PASS,
  stage_timings_route_doc PASS, residue_route_doc PASS,
  scene_route_doc PASS, doc_lifecycle_route_doc PASS,
  pointer_route_doc PASS, doc_state_route_doc PASS,
  doc_query_route_doc PASS, dispatch_teardown_doc PASS,
  dispatch_route_doc PASS, handle_route_doc PASS,
  v8_forged_handle PASS, two_docs PASS (page 142/chrome 7, 200
  cycles growth 0 KiB), scene_doc_id PASS, ledger_doc_bytes PASS
  (page=39781 chrome=2608), node_doc_id PASS, sem_doc_id PASS,
  node_info_doc PASS, node_read_doc PASS, node_write_doc PASS;
  core_snapshot unchanged (dom `afd8f0618564a522`, scene
  `4ca1509b333d7406`, sem `efd68a939062bed7`).
- `make v8-judge` ALL V0 PASS; `make page-click-test` exit 0;
  `make form-input-test` ALL PASS;
  `make pointer-selection-test` RESULT all checks passed;
  `make citations` PASS (1369).
- `python3 judges/regression_gate.py --help` exit 0; `--self-test`
  PASS.
- `python3 judges/wpt_runner.py --hokka-only --suite url`:
  912/915 (99.7%, wpt_commit 7901dcf) — identical baseline;
  3 pre-existing FAILs, 0 crashed/timed-out.

Raw logs: raw/judges-batch23-red.log, raw/judges-batch23-build.log,
raw/judges-batch23-green.log, raw/judges-batch23-multidoc.log,
raw/judges-batch23-citations.log, raw/judges-batch23-pageclick.log,
raw/judges-batch23-forminput.log, raw/judges-batch23-pointersel.log,
raw/judges-batch23-v8judge.log, raw/judges-batch23-rg.log,
raw/judges-batch23-wpt.log, raw/judges-batch23-wpt.json,
raw/judges-batch23-wpt.html.
#206 stays OPEN: the variable-document record stage (doc_id
records in shared arrays for iframes/DOMParser) remains; #243
remains blocked on that stage.

Batch 24 (commits `6e811ca` RED judge, fix commit; base
`377983a`): a two-slice node mint resolves in the named document
(stage 1). Batch 23's "every legacy export resolves in its named
document" held at export granularity, not at slice granularity:
`hokka_dom_create_node(kind, name, data)` carries TWO slices and
mints only in the selected engine, and the batch-15 named-document
route (`hokka_dom_doc_query` op 4) has one slice slot and passes
data="" — so for PI/TEXT/COMMENT kinds (whose
`hokka_dom_create_node__doc` body stores only `data`) a
named-document mint silently produced an empty node, and the
script caller that needs both slices
(`createProcessingInstruction` → `__hk_create_node(K_PI, target,
data)`) had no named-document route at all. One new op on the
existing batch-20 two-slice multiplex (`hokka_doc_url_op_text` op 2
CREATE_NODE2, arg1 = node kind, text = name, text2 = data),
delegating to the existing `hokka_dom_create_node__doc` body
unchanged; the multiplex answers the minted handle as decimal
digits over its slice return (the batch-16 op-12 precedent).
The legacy `hokka_dom_create_node` and the batch-15 op-4 route
keep their exact semantics (both pinned by the judge); script
boundary unchanged: no `__hk_*` prim exposes
`hokka_doc_url_op_text` (grep-verified in host/js_prims.c: 0
hits, #19); `hk_js_create_node` keeps the selection-bound export.
New judge `judges/multidoc/create_node2_route_doc_test.c` (wired
into `make multidoc-test`). One judge correction recorded: the
batch-15 judge's op-4 "text node" checks pass kind 1 (ELEMENT,
mislabeled NODE_TEXT in its comment) — at kind 1 the body stores
`name`, which is why those checks pass; the batch-24 pin uses
kind 1 explicitly and does not widen op 4.

Batch 24 verified locally (Linux, this worktree, base `377983a`):
- RED pre-fix: the two-slice multiplex has no create-node op;
  judge build exit 2 (raw/judges-batch24-red.log).
- `make multidoc-test` PASS: create_node2_route_doc RESULT PASS
  (routed PI mints carry name+data in the named document from
  either selection, both PIs keep their own data, two-slice TEXT
  mint carries data, unknown op/doc answers "" and mints nothing,
  legacy create_node and batch-15 op-4 pinned), root_mint_route_doc
  PASS, content_height_route_doc PASS, stage_timings_route_doc
  PASS, residue_route_doc PASS, scene_route_doc PASS,
  doc_lifecycle_route_doc PASS, pointer_route_doc PASS,
  doc_state_route_doc PASS, doc_query_route_doc PASS,
  dispatch_teardown_doc PASS, dispatch_route_doc PASS,
  handle_route_doc PASS, v8_forged_handle PASS, two_docs PASS
  (page 142/chrome 7, 200 cycles growth 0 KiB), scene_doc_id PASS,
  ledger_doc_bytes PASS (page=39781 chrome=2608), node_doc_id PASS,
  sem_doc_id PASS, node_info_doc PASS, node_read_doc PASS,
  node_write_doc PASS; core_snapshot unchanged (dom
  `afd8f0618564a522`, scene `4ca1509b333d7406`, sem
  `efd68a939062bed7`).
- `make v8-judge` ALL V0 PASS; `make page-click-test` exit 0;
  `make form-input-test` ALL PASS;
  `make pointer-selection-test` RESULT all checks passed;
  `make citations` PASS (1375).
- `python3 judges/regression_gate.py --help` exit 0; `--self-test`
  PASS.
- `python3 judges/wpt_runner.py --hokka-only --suite url`:
  912/915 (99.7%, wpt_commit 7901dcf) — identical baseline;
  3 pre-existing FAILs, 0 crashed/timed-out.

Raw logs: raw/judges-batch24-red.log, raw/judges-batch24-build.log,
raw/judges-batch24-multidoc.log, raw/judges-batch24-citations.log,
raw/judges-batch24-pageclick.log, raw/judges-batch24-forminput.log,
raw/judges-batch24-pointersel.log, raw/judges-batch24-v8judge.log,
raw/judges-batch24-rg.log, raw/judges-batch24-wpt.log,
raw/judges-batch24-wpt.json, raw/judges-batch24-wpt.html.
#206 stays OPEN: the variable-document record stage (doc_id
records in shared arrays for iframes/DOMParser) remains; #243
remains blocked on that stage.

Batch 25 (commits `7623891` RED judge, fix commit; base
`be510ba`): an append-css viewport width resolves in the named
document (stage 1). Batch 16's "every legacy export resolves in
its named document" held at export granularity, not at argument
granularity: `hokka_append_css(css, viewport_w)` takes an
explicit width (the Linux and CLI hosts pass the live viewport),
but the batch-16 named-document text route (`hokka_doc_state_op_text`
op 13) carries only the CSS slice and hardcodes the legacy
900.0 floor — a host appending a late sheet to the chrome
document from page selection relayouted it at 900px whatever the
real viewport was, so `@media (max-width:500px)` rules never
fired and width-relative boxes sized to the wrong container.
One new op on the existing text multiplex
(`hokka_doc_state_op_text` op 19 APPEND_CSS_WIDTH,
arg1 = viewport width milli-px, 0 -> the 900.0 floor), delegating
to the existing `hokka_append_css__doc` body unchanged; the
probe-verified discriminator is a long-paragraph fixture loaded
at 1024 (2 items, content height 70.4, max edge ~1008) whose
narrow-media sheet wraps it only at 400px (3 items, edge ~388).
The legacy `hokka_append_css` and batch-16 op 13 keep their
exact semantics (both pinned by the judge); script boundary
unchanged: no `__hk_*` prim exposes `hokka_doc_state_op_text`
(grep-verified in host/js_prims.c: 0 hits, #19). New judge
`judges/multidoc/append_css_width_route_doc_test.c` (wired
into `make multidoc-test`).

Batch 25 verified locally (Linux, this worktree, base `be510ba`):
- RED pre-fix: op 19 unknown -> no wrap, RESULT FAIL exit 1
  (raw/judges-batch25-red.log).
- `make multidoc-test` PASS: append_css_width_route_doc RESULT
  PASS (400px append wraps only the named document from either
  selection — height grows, widest item fits 400px via batch-19
  scene reads, other document pinned; 1024px append keeps the
  load baseline; zero width keeps the 900 floor; unknown
  op/doc answer "" and mutate nothing; legacy append_css and
  op-13 pins hold), all prior route judges PASS, two_docs PASS
  (page 142/chrome 7, 200 cycles growth 0 KiB), v8_forged_handle
  PASS, core_snapshot unchanged (dom `afd8f0618564a522`, scene
  `4ca1509b333d7406`, sem `efd68a939062bed7`).
- `make v8-judge` ALL V0 PASS; `make page-click-test` exit 0;
  `make form-input-test` ALL PASS;
  `make pointer-selection-test` RESULT all checks passed;
  `make citations` PASS (1380).
- `python3 judges/regression_gate.py --help` exit 0; `--self-test`
  PASS.
- `python3 judges/wpt_runner.py --hokka-only --suite url`:
  912/915 (99.7%, wpt_commit 7901dcf) — identical baseline;
  3 pre-existing FAILs, 0 crashed/timed-out.

Raw logs: raw/judges-batch25-red.log,
raw/judges-batch25-multidoc.log, raw/judges-batch25-citations.log,
raw/judges-batch25-pageclick.log, raw/judges-batch25-forminput.log,
raw/judges-batch25-pointersel.log, raw/judges-batch25-v8judge.log,
raw/judges-batch25-rg.log, raw/judges-batch25-wpt.log,
raw/judges-batch25-wpt.json, raw/judges-batch25-wpt.html.
#206 stays OPEN: the variable-document record stage (doc_id
records in shared arrays for iframes/DOMParser) remains; #243
remains blocked on that stage.

Batch 26 (commits `3b03bcd` RED judge, fix commit; base
`4313616`): the full decoded-image record and target-size
operands resolve losslessly in the named document (stage 1).
Batch 23's "every legacy export resolves in its named document"
held at export granularity, not at field granularity:
`hokka_image_op` op 0 packs img_id in 8 bits (104296 -> 104) and
each dimension in 12 bits (5000x4500 -> 904x404; the decoder cap
`HOKKA_MAX_IMG_DIM` 4096 already wraps to 0, refuting the
"layout copy cap" claim in the batch-20 header), and op 1 packs
nat_h in 12 bits (4500 -> 404, spilling into nat_w) with the DPR
truncated to milli-units in 12 bits. A named-document stamp past
the field widths points the scene at the WRONG decoded image —
the host decode router (`cli/hokka_cli.c`) never does this on
the legacy export, which is lossless. Two new ops on the existing
multiplex (no new export, no signature change; ops 0/1 keep
their truncating packed semantics, pinned by the judge, mirroring
batches 22-25): op 2 SET_META_DECODED_FULL (arg1 = image index,
arg2 = failed 0/1, arg_bytes = full u32 img_id in bits 32..63 —
the batch-16 op-25 convention — with nat/dec dims clamped to
8-bit fields in bits 24/16/8/0) and op 3 TARGET_SIZE_FULL
(arg1 = image index, arg2 = nat_w in bits 16..31 / nat_h in
bits 0..15 — 16-bit fields above the 4096 decoder cap and the
16384 layout copy cap — arg_bytes = viewport milli in bits
20..63 (0 -> 900.0 floor) / DPR milli in bits 0..19), delegating
to the existing per-document bodies unchanged. Script boundary
unchanged: no `__hk_*` prim exposes `hokka_image_op`
(grep-verified in host/js_prims.c: 0 hits, #19). New judge
`judges/multidoc/image_full_route_doc_test.c` (wired into
`make multidoc-test`); two judge corrections folded in during
GREEN (fixture bugs, core correct throughout, verified by
throwaway probes preserved at raw/probe-batch26.c): the op-0 pin
box height is 404 (measured), not 405; and the op-2 intrinsic
box is 255x255 (dims clamp to the 8-bit fields), not the legacy
1008x907.2 unclamped box — the widened field is the img_id, the
judge pins both facts.

Batch 26 verified locally (Linux, this worktree, base `4313616`):
- RED pre-fix: ops 2/3 unknown -> no stamp/target, RESULT FAIL
  exit 1 (raw/judges-batch26-red.log).
- `make multidoc-test` PASS: image_full_route_doc RESULT PASS
  (op2 stamps the full img_id in the named document only from
  either selection — 104296/207777 at the clamped 255 box,
  cap dims 4096 keep their fields; op3 names the decode box
  losslessly — 5000x4500 both selections, fractional DPR 1.25
  nat-capped; unknown op/doc answer 0 and mutate nothing;
  legacy exports and batch-20 ops 0/1 pinned), all prior route
  judges PASS, two_docs PASS (page 142/chrome 7, 200 cycles
  growth 0 KiB), v8_forged_handle PASS, core_snapshot unchanged
  (dom `afd8f0618564a522`, scene `4ca1509b333d7406`, sem
  `efd68a939062bed7`).
- `make v8-judge` ALL V0 PASS; `make page-click-test` exit 0;
  `make form-input-test` ALL PASS;
  `make pointer-selection-test` RESULT all checks passed;
  `make citations` PASS (1386).
- `python3 judges/regression_gate.py --help` exit 0; `--self-test`
  PASS.
- `python3 judges/wpt_runner.py --hokka-only --suite url`:
  912/915 (99.7%, wpt_commit 7901dcf) — identical baseline;
  3 pre-existing FAILs, 0 crashed/timed-out.

Raw logs: raw/judges-batch26-red.log,
raw/judges-batch26-multidoc.log, raw/judges-batch26-citations.log,
raw/judges-batch26-pageclick.log, raw/judges-batch26-forminput.log,
raw/judges-batch26-pointersel.log, raw/judges-batch26-v8judge.log,
raw/judges-batch26-rg.log, raw/judges-batch26-wpt.log,
raw/judges-batch26-wpt.json, raw/judges-batch26-wpt.html,
raw/probe-batch26.c.
#206 stays OPEN: the variable-document record stage (doc_id
records in shared arrays for iframes/DOMParser) remains; #243
remains blocked on that stage.

Batch 27 (commits `191aad1` RED judge, fix commit; base `4fa6c39`):
the viewport height resolves in the named document (stage 1).
`Engine.viewport_h` had no writer anywhere in `core/*.goose`, so
vh units, the MQ4 height features and fixed-position ref_h
resolved against the stuck 700.0 default in every document,
whatever the routed width or selection (probe-verified: a 50vh
box measures 350.0 and a fixed bottom bar sits at y=680). The
legacy exports take only a width, and the routed legs mirror
them: batch-18 lifecycle LOAD documents arg1/arg2 as width but
reads only arg1, batch-16 ops 20/29 read only arg1, batch-25
append-width reads only arg1 — the batch-24 lesson at the
argument grain. Missing-operand ops on the existing multiplexes
(no new export, no signature change; width-only legs keep their
exact semantics, pinned by the judge, mirroring batches 22-26):
lifecycle LOAD_HTML_HEIGHT (numeric op 6 / text op 3: arg1 =
width milli 0 -> 900.0, arg2 = height milli 0 -> 700.0 default;
stamps both before styling via a new `hokka_load_html__doc_h`
body — a width-only load leaves the height standing, pinned),
doc-state LAYOUT_HEIGHT op 33 / RECOMPUTE_HEIGHT op 34 (arg1 =
width milli 0 -> 1024.0; arg2 = height milli 0 -> keep current;
a non-zero height forces the restyle vh px values need, since
vh-class units freeze into computed styles at style time),
doc-state-text APPEND_CSS_HEIGHT op 20 (arg1 = height milli — the
text multiplex carries one numeric arg — 0 -> keep current;
append at the current width). All height reads now go through
`viewport_height_px` (stamped height, else the 700.0 default a
width-only load leaves standing). Script boundary unchanged: no
`__hk_*` prim exposes any of these exports (grep-verified in
host/js_prims.c: 0 hits, #19). New judge
`judges/multidoc/viewport_height_route_doc_test.c` (wired into
`make multidoc-test`); two judge corrections folded in during
GREEN (fixture bugs, core correct throughout, verified by
throwaway probes preserved at raw/probe-batch27.c and
raw/probe-batch27c.c): the numeric load empties its target
document so its pin reads scene counts, and baselines after a
1200 leg reload through the routed zero-height load because a
width-only load leaves the stamped height standing by design.

Batch 27 verified locally (Linux, this worktree, base `4fa6c39`):
- RED pre-fix: height ops unknown -> boxes stay 350.0 at the
  stuck 700, RESULT FAIL exit 1, 15 FAIL legs
  (raw/judges-batch27-red.log).
- `make multidoc-test` PASS: viewport_height_route_doc RESULT
  PASS (routed load at 1200 gives a 600.0 50vh box in the named
  document only from either selection — 200 gives 100.0, 0 keeps
  700; width-only loads keep the stamped height; layout_height
  moves the fixed bar to y=1180; recompute_height fires the
  min-height:1000 media rule (123.0) in the named document only;
  append_css_height sizes a late sheet (600.0) named-only;
  unknown op/doc answer 0/"" and mutate nothing; legacy exports
  and batch-18/16/25 width-only legs pinned), all prior route
  judges PASS, two_docs PASS (page 142/chrome 7, 200 cycles
  growth 0 KiB), v8_forged_handle PASS, core_snapshot unchanged
  (dom `afd8f0618564a522`, scene `4ca1509b333d7406`, sem
  `efd68a939062bed7`).
- `make v8-judge` ALL V0 PASS; `make page-click-test` exit 0;
  `make form-input-test` ALL PASS;
  `make pointer-selection-test` RESULT all checks passed;
  `make citations` PASS (1391).
- `python3 judges/regression_gate.py --help` exit 0; `--self-test`
  PASS.
- `python3 judges/wpt_runner.py --hokka-only --suite url`:
  912/915 (99.7%, wpt_commit 7901dcf) — identical baseline;
  3 pre-existing FAILs, 0 crashed/timed-out.

Raw logs: raw/judges-batch27-red.log,
raw/judges-batch27-multidoc.log, raw/judges-batch27-citations.log,
raw/judges-batch27-pageclick.log, raw/judges-batch27-forminput.log,
raw/judges-batch27-pointersel.log, raw/judges-batch27-v8judge.log,
raw/judges-batch27-rg.log, raw/judges-batch27-wpt.log,
raw/judges-batch27-wpt.json, raw/judges-batch27-wpt.html,
raw/probe-batch27.c, raw/probe-batch27c.c.
#206 stays OPEN: the variable-document record stage (doc_id
records in shared arrays for iframes/DOMParser) remains; #243
remains blocked on that stage.

Batch 28 (commits `cb4f1e0` RED judge, fix commit; base `d343828`):
decoded-image dimensions resolve losslessly in the named document
(stage 1). Batch 26 widened only the img_id on `hokka_image_op`
op 2; its four dimensions clamp to 8-bit fields (0..255), so every
real decode (>255 px per axis; decoder cap 4096) stamps a 255x255
record in the named document — the intrinsic box collapses
(probe-batch28 leg B: legacy 5000x4500 -> 1008x907.2, op 2 ->
255x255) and a CSS background's source rect fills the box instead
of the decoded variant's slice (leg F: legacy dec 1000x900 ->
src 40x20 in a 200x100 box; op 2 -> 200x100). One new op on the
existing multiplex (no new export, no signature change; ops 0-3
keep their exact semantics, pinned by the judge incl. by both
prior image judges, mirroring batches 22-27): op 4
SET_META_DECODED_FULL_DIMS (arg1 = image index in bits 0..30 with
the failed flag in bit 31 — the DOC_CHROME_TAG packing idiom; an
index >= 2^31 is out of range in every engine — arg2 = nat_w in
bits 16..31 / nat_h in bits 0..15, 16-bit fields like batch-26
op 3, above the 4096 decoder cap and the 16384 layout cap;
arg_bytes = full u32 img_id in bits 32..63 with dec_w in bits
16..31 / dec_h in bits 0..15), delegating to the existing
`hokka_image_set_meta_decoded__doc` body unchanged. Script
boundary unchanged: no `__hk_*` prim exposes `hokka_image_op`
(grep-verified in host/js_prims.c: 0 image-prim hits, #19). New
judge `judges/multidoc/image_dims_route_doc_test.c` (wired into
`make multidoc-test`); one judge correction folded in during
GREEN (fixture bug, core correct throughout, verified by
throwaway probe preserved at raw/probe-batch28b.c): the leg-6
walker counts the idx-1 item as the first kind-3 item because
idx 0 is unstamped in that fresh fixture (batch 26's walker
counted a stamped idx 0 beside it).

Batch 28 verified locally (Linux, this worktree, base `d343828`):
- RED pre-fix: op 4 unknown -> no stamp, RESULT FAIL exit 1,
  9 FAIL legs (raw/judges-batch28-red.log).
- `make multidoc-test` PASS: image_dims_route_doc RESULT PASS
  (op4 stamps the full record in the named document only from
  either selection — 5000x4500 -> 1008x907.2, 10000x5000 and
  40000x20000 exact at 1008x504, background dec 1000x900 -> src
  40x20, cap dims 4096 at the 6000x5400 CSS box, failed bit does
  not alias the index; unknown op/doc/idx answer 0 and mutate
  nothing; legacy exports and batch-20/26 ops pinned), all prior
  route judges PASS, two_docs PASS (page 142/chrome 7, 200 cycles
  growth 0 KiB), v8_forged_handle PASS, core_snapshot unchanged
  (dom `afd8f0618564a522`, scene `4ca1509b333d7406`, sem
  `efd68a939062bed7`).
- `make v8-judge` ALL V0 PASS; `make page-click-test` exit 0;
  `make form-input-test` ALL PASS;
  `make pointer-selection-test` RESULT all checks passed;
  `make citations` PASS (1397).
- `python3 judges/regression_gate.py --help` exit 0; `--self-test`
  PASS.
- `python3 judges/wpt_runner.py --hokka-only --suite url`:
  912/915 (99.7%, wpt_commit 7901dcf) — identical baseline;
  3 pre-existing FAILs, 0 crashed/timed-out.

Raw logs: raw/judges-batch28-red.log,
raw/judges-batch28-multidoc.log, raw/judges-batch28-citations.log,
raw/judges-batch28-pageclick.log, raw/judges-batch28-forminput.log,
raw/judges-batch28-pointersel.log, raw/judges-batch28-v8judge.log,
raw/judges-batch28-rg.log, raw/judges-batch28-wpt.log,
raw/judges-batch28-wpt.json, raw/judges-batch28-wpt.html,
raw/probe-batch28.c, raw/probe-batch28b.c.
#206 stays OPEN: the variable-document record stage (doc_id
records in shared arrays for iframes/DOMParser) remains; #243
remains blocked on that stage.

Batch 29 (commits `a378ecd` RED judge, fix commit; base `7164706`):
the viewport geometry resolves losslessly in the named document
(stage 1, mirroring batches 21/22). Batch 27 made the viewport pair
a per-document stamped operand (routed loads stamp width+height
before styling), but every legacy surface either writes width only
(`hokka_load_html`/`hokka_layout`/`hokka_recompute_and_layout`/
`hokka_append_css` return scene counts) or reads the SELECTED
document lossily (scene JSON carries `"viewport_w"` truncated to
i32 and no height field at all), so a host composing both documents
under one selection could not read back the geometry it stamped —
fractional widths (1024.5) truncate to 1024 in JSON and heights are
observable only through vh side effects. One new `ViewportSize
{ width_px, height_px }` record (core/types.goose, beside
`StageTimings`/`SelRect`) and one struct-returning multiplex
`hokka_viewport_op(doc_id)` (no new signature change to any existing
export): the named document's exact stamped pair — the height
through `viewport_height_px`, so a width-only document answers its
standing 700.0 default rather than a raw 0.0 — or the zero pair for
an unknown doc_id. No legacy export changes semantics (scene JSON
keeps its pinned i32 width, pinned by the judge). Script boundary
unchanged: no `__hk_*` prim exposes the new export (grep-verified
in host/js_prims.c: 0 hits, #19). New judge
`judges/multidoc/viewport_route_doc_test.c` (wired into
`make multidoc-test`); two judge corrections folded in during GREEN
(fixture bugs, core correct throughout, verified by throwaway probes
preserved at raw/probe-batch29.c and raw/probe-batch29b.c): the vh
fixtures need a `<style>` sheet (probe-batch29: inline `style=` on a
text-bearing div emits no kind-1 rect; the sheet form sizes the box
600.125 at the stamped height and the viewport reads back
1024.5 x 1200.25 exactly), and the width-only leg drives routed
layout op 20 instead of a width-only load (probe-batch29b: a
width-only load — numeric empty-source or text — stamps the width
but emits a skeleton scene, while op 20 re-emits the page scene at
800.0 with the 1200.25 height standing, letting the vh pin read the
relaid box).

Batch 29 verified locally (Linux, this worktree, base `7164706`):
- RED pre-fix: `ViewportSize`/`hokka_viewport_op` undeclared, build
  exit 2 (raw/judges-batch29-red.log).
- `make multidoc-test` PASS: viewport_route_doc RESULT PASS
  (op answers the exact stamped pair in the named document only
  from either selection — page 1024.5x1200.25, chrome 400.75x200.5,
  sub-pixel fractions the i32 JSON field loses; width-only op-20
  relayout moves the width to 800.0 with the height standing;
  unknown doc answers the zero pair and mutates nothing; legacy
  scene-JSON i32 pins and batch-27 vh side effects hold), all
  prior route judges PASS, two_docs PASS (page 142/chrome 7, 200
  cycles growth 0 KiB), v8_forged_handle PASS, core_snapshot
  unchanged (dom `afd8f0618564a522`, scene `4ca1509b333d7406`, sem
  `efd68a939062bed7`).
- `make v8-judge` ALL V0 PASS; `make page-click-test` exit 0;
  `make form-input-test` ALL PASS;
  `make pointer-selection-test` RESULT all checks passed;
  `make citations` PASS (1404).
- `python3 judges/regression_gate.py --help` exit 0; `--self-test`
  PASS.
- `python3 judges/wpt_runner.py --hokka-only --suite url`:
  912/915 (99.7%, wpt_commit 7901dcf) — identical baseline;
  3 pre-existing FAILs, 0 crashed/timed-out.

Raw logs: raw/judges-batch29-red.log, raw/judges-batch29-build.log,
raw/judges-batch29-green.log, raw/judges-batch29-multidoc.log,
raw/judges-batch29-citations.log, raw/judges-batch29-pageclick.log,
raw/judges-batch29-forminput.log, raw/judges-batch29-pointersel.log,
raw/judges-batch29-v8judge.log, raw/judges-batch29-rg.log,
raw/judges-batch29-wpt.log, raw/judges-batch29-wpt.json,
raw/judges-batch29-wpt.html, raw/probe-batch29.c,
raw/probe-batch29.log, raw/probe-batch29b.c, raw/probe-batch29b.log.
#206 stays OPEN: the variable-document record stage (doc_id
records in shared arrays for iframes/DOMParser) remains; #243
remains blocked on that stage.

## Batch 30 — root font size resolves losslessly in the named document

One per-document f32 scalar still had no host read at all:
`Engine.root_font_size` (default 16.0) — the live rem base
`calc_units` hands to length resolution (core/css.goose:98), reset
to 16.0 and restamped from the `<html>` style on every recompute
(core/css.goose:2677, :2885). Unlike content height (batch 22) and
the viewport pair (batch 29) it had no named-document read: a host
composing page+chrome under one selection could only derive it
from a 2rem box's laid-out height. One float-returning multiplex
`hokka_root_font_size_op(doc_id)` (batch-22 precedent, no signature
change to any existing export): the named document's exact stamped
f32 — 16.0 for a never-recomputed document, whose field still holds
the default — or 0.0 for an unknown doc_id. The read cannot ride
the u64 numeric multiplex without loss (a sub-milli root such as
`font-size:16.0009px` truncates under any milli-px encoding).
Script boundary unchanged: no `__hk_*` prim exposes the new export
(grep-verified in host/js_prims.c: 0 hits, #19). New judge
`judges/multidoc/root_font_size_route_doc_test.c` (wired into
`make multidoc-test`); the side-effect discriminator was
probe-verified before the judge was written (raw/probe-batch30.c:
`html{font-size:20.5px}` → 2rem box 41.0 in page, `9.25px` → 18.5
in chrome, default 32.0, and a routed reset closes the named
document back to the 16.0 default).

Batch 30 verified locally (Linux, this worktree, base `188862a`):
- RED pre-fix: `hokka_root_font_size_op` undeclared, build exit 2
  (raw/judges-batch30-red.log).
- `root_font_size_route_doc` RESULT PASS: the routed read names
  page 20.5 / chrome 9.25 from either selection, keeps the
  sub-milli fraction of `16.0009px` (exact f32 vs strtof — a
  milli-px u64 route would answer 16.0 and fail), survives a
  width-only routed relayout with the stamp standing, answers 0.0
  for an unknown doc_id mutating neither root nor nodes, restores
  the 16.0 default after a routed reset (2rem side effect agrees),
  and leaves chrome pinned throughout; batch-29 viewport pair
  pinned untouched.
- `make multidoc-test` PASS: all route judges PASS, two_docs PASS
  (page 142/chrome 7, 200 cycles growth 0 KiB), v8_forged_handle
  PASS, core_snapshot unchanged (dom `afd8f0618564a522`, scene
  `4ca1509b333d7406`, sem `efd68a939062bed7`).
- `make v8-judge` ALL V0 PASS; `make page-click-test` exit 0;
  `make form-input-test` ALL PASS;
  `make pointer-selection-test` RESULT all checks passed;
  `make citations` PASS (1410).
- `python3 judges/regression_gate.py --help` exit 0; `--self-test`
  PASS (raw/judges-batch30-rg-help.log, raw/judges-batch30-rg.log).
- `python3 judges/wpt_runner.py --hokka-only --suite url`:
  912/915 (99.7%, wpt_commit 7901dcf) — identical baseline;
  3 pre-existing FAILs, 0 crashed/timed-out.

Raw logs: raw/judges-batch30-red.log, raw/judges-batch30-build.log,
raw/judges-batch30-multidoc.log, raw/judges-batch30-citations.log,
raw/judges-batch30-pageclick.log, raw/judges-batch30-forminput.log,
raw/judges-batch30-pointersel.log, raw/judges-batch30-v8judge.log,
raw/judges-batch30-rg.log, raw/judges-batch30-rg-help.log,
raw/judges-batch30-cli.log, raw/judges-batch30-wpt.log,
raw/judges-batch30-wpt-url.json, raw/judges-batch30-wpt-url.html,
raw/probe-batch30.c, raw/probe-batch30.log.
#206 stays OPEN: the variable-document record stage (doc_id
records in shared arrays for iframes/DOMParser) remains; #243
remains blocked on that stage.

## Batch 31 — quirks/scripting modes resolve in the named document

Two per-document stamped enums still had no host read at all:
`Engine.quirks` (`QuirksMode`, stamped by
`tb_quirks_for_doctype` from the doctype token — a missing doctype
stamps Quirks, a bare `<!doctype html>` stamps NoQuirks, HTML 4.01
Transitional with a system id stamps LimitedQuirks) and
`Engine.scripting` (`ScriptingMode`, stamped from `js_enabled`
when a document is parsed). A host composing page+chrome under one
selection could only derive them from side effects (selector
case-sensitivity; the `<noscript>` parsed shape). One new numeric
multiplex `hokka_doc_mode_op(op, doc_id)` (batch-22/29/30 argument
grain — a new export, not a widening of the batch-16-pinned
`hokka_doc_state_op`): op 0 = quirks (0 NoQuirks, 1
LimitedQuirks, 2 Quirks — `core/limits.goose` declaration order),
op 1 = scripting (0 Disabled, 1 Enabled — declaration order),
op 2 = the live `js_enabled` arming flag (distinct from op 1
between a routed SET_JS_ENABLED and the re-parse that consumes
it). Unknown doc_id answers all-zeros, unknown op answers 0;
neither mutates either engine. No legacy export exists for these
scalars, so nothing changes semantics. Script boundary unchanged:
no `__hk_*` prim exposes the new export (grep-verified in
host/js_prims.c: 0 hits, #19).

One reset-stamp fix rides along: `dom_reset` restamped quirks but
not scripting, so a closed document kept its last parse's
scripting stamp; it now restamps `ScriptingMode.Disabled`
alongside, mirroring the quirks stamp. The `js_enabled` arming
flag is deliberately NOT cleared (it is host config like
`preferred_dark`, which reset also leaves standing, and the legacy
arm-then-load shell contract depends on it surviving the load's
internal reset) — pinned by the judge. New judge
`judges/multidoc/doc_mode_route_doc_test.c` (wired into
`make multidoc-test`).

Batch 31 verified locally (Linux, this worktree, base `9eb2ca6`):
- RED pre-fix: `hokka_doc_mode_op` implicit declaration, build
  exit 2 (raw/judges-batch31-red.log).
- `doc_mode_route_doc` RESULT PASS: the routed read names
  page NoQuirks/Disabled/armed-0 and chrome Quirks/Enabled/
  armed-1 from either selection, moves only the named document's
  arming flag on a routed SET_JS_ENABLED (stamp stands until a
  re-parse consumes it, then stamps in that document only),
  answers LimitedQuirks/1 for the HTML 4.01 Transitional doctype
  in its own document only, restores Disabled/NoQuirks after a
  routed reset (arming flag standing, pinned), answers all-zeros
  for an unknown doc_id and 0 for an unknown op mutating no mode
  and no nodes, and leaves the batch-29 viewport pair, the
  batch-30 root font read, and the batch-18 routed write's
  pinned return untouched.
- `make multidoc-test` PASS: all route judges PASS, two_docs
  PASS (200 cycles growth 0 KiB), v8_forged_handle PASS,
  core_snapshot unchanged (dom `afd8f0618564a522`, scene
  `4ca1509b333d7406`, sem `efd68a939062bed7`).
- `make v8-judge` ALL V0 PASS; `make page-click-test` exit 0;
  `make form-input-test` ALL PASS;
  `make pointer-selection-test` RESULT all checks passed;
  `make citations` PASS (1416).
- `python3 judges/regression_gate.py --help` exit 0;
  `--self-test` PASS (raw/judges-batch31-rg-help.log,
  raw/judges-batch31-rg.log).
- `python3 judges/wpt_runner.py --hokka-only --suite url`:
  912/915 (99.7%, wpt_commit 7901dcf) — identical baseline;
  3 pre-existing FAILs, 0 crashed/timed-out.

Raw logs: raw/judges-batch31-red.log, raw/judges-batch31-build.log,
raw/judges-batch31-multidoc.log, raw/judges-batch31-citations.log,
raw/judges-batch31-pageclick.log, raw/judges-batch31-forminput.log,
raw/judges-batch31-pointersel.log, raw/judges-batch31-v8judge.log,
raw/judges-batch31-rg.log, raw/judges-batch31-rg-help.log,
raw/judges-batch31-cli.log, raw/judges-batch31-wpt.log,
raw/judges-batch31-wpt-url.json, raw/judges-batch31-wpt-url.html.
#206 stays OPEN: the variable-document record stage (doc_id
records in shared arrays for iframes/DOMParser) remains; #243
remains blocked on that stage.

Batch 32 (commits `c02a953` RED judge, fix commit; base `c177268`):
the live preferred-dark hint resolves in the named document
(stage 1, mirroring batch 31). `Engine.preferred_dark` — the host
dark hint stamped by `hokka_set_preferred_dark` (routed per
document since batch 18, lifecycle op 4) and consumed only when a
page opts into `color-scheme: light dark` — was the last
per-document live hint with no direct read: a host driver composing
page+chrome under one selection could only infer it from the
recomputed canvas (batch-16 op 26), which cannot distinguish
"light" from "never stamped" on a document that does not opt in or
has not recomputed since the stamp. One new op on the existing
batch-31 multiplex (no new export, no signature change; ops 0-2
keep their exact semantics, pinned by the batch-31 judge and
re-pinned here): op 3 answers the named document's live hint
(0/1 — the value the next style recompute will read), or 0 for an
unknown doc_id; unknown ops answer 0; neither mutates either
engine. The hint is host config like `js_enabled` (batch 31):
dom_reset never touches it, so it stands across a routed reset
(pinned). Script boundary unchanged: no `__hk_*` prim exposes
`hokka_doc_mode_op` (grep-verified in host/js_prims.c: 0 hits,
#19). New judge `judges/multidoc/preferred_dark_route_doc_test.c`
(wired into `make multidoc-test`).

Batch 32 verified locally (Linux, this worktree, base `c177268`):
- RED pre-fix: op 3 unknown -> 0 everywhere, RESULT FAIL exit 1,
  12 FAIL legs (raw/judges-batch32-red.log).
- `make multidoc-test` PASS: preferred_dark_route_doc RESULT PASS
  (op 3 names its document from either selection — page 0/chrome 1;
  routed stamps move only the named hint, any-nonzero normalises
  to 1, the stamp alone moves no canvas until a routed recompute;
  unknown doc/op answer 0 and mutate nothing; the hint stands
  across a routed reset; legacy setter pinned selection-bound;
  batch-31 ops re-pinned), all prior route judges PASS, two_docs
  PASS (page 142/chrome 7, 200 cycles growth 0 KiB),
  v8_forged_handle PASS, core_snapshot unchanged (dom
  `afd8f0618564a522`, scene `4ca1509b333d7406`, sem
  `efd68a939062bed7`).
- `make v8-judge` ALL V0 PASS; `make page-click-test` exit 0;
  `make form-input-test` ALL PASS;
  `make pointer-selection-test` RESULT all checks passed;
  `make citations` PASS (1421).
- `python3 judges/regression_gate.py --help` exit 0;
  `--self-test` PASS.
- `python3 judges/wpt_runner.py --hokka-only --suite url`:
  912/915 (99.7%, wpt_commit 7901dcf) — identical baseline;
  3 pre-existing FAILs, 0 crashed/timed-out.

Raw logs: raw/judges-batch32-red.log, raw/judges-batch32-red-build.log,
raw/judges-batch32-green.log, raw/judges-batch32-multidoc.log,
raw/judges-batch32-citations.log, raw/judges-batch32-pageclick.log,
raw/judges-batch32-forminput.log, raw/judges-batch32-pointersel.log,
raw/judges-batch32-v8judge.log, raw/judges-batch32-rg.log,
raw/judges-batch32-rg-help.log, raw/judges-batch32-wpt.log,
raw/judges-batch32-wpt.json, raw/judges-batch32-wpt.html.
#206 stays OPEN: the variable-document record stage (doc_id
records in shared arrays for iframes/DOMParser) remains; #243
remains blocked on that stage.

Batch 33 (commits `a0d87f9` RED judge, fix commit; base `c6e5380`):
the live semantic epoch resolves in the named document (stage 1,
mirroring batches 31-32). `Engine.semantic_epoch` — the Semantic IR
snapshot counter stamped into every `ref_epoch` field
(core/semantic.goose) and consumed by the batch-12 routed
`hokka_semantic_resolve_ref` — had no direct read: a host driver
composing page+chrome under one selection could learn either
epoch only by switching selection and parsing the semantic JSON
(the batch-12 judge's per-selection helper), and a routed
reset/load of the other document advances its epoch underneath a
record the first selection no longer names. One new op on the
existing batch-31 multiplex (no new export, no signature change;
ops 0-3 keep their exact semantics, pinned by the batch-31/32
judges and re-pinned here): op 4 answers the named document's
live epoch, or 0 for an unknown doc_id; unknown ops answer 0;
neither mutates either engine (reading never bumps the epoch —
only `dom_reset` does, +1 per reset in that document only).
Script boundary unchanged: no `__hk_*` prim exposes
`hokka_doc_mode_op` (grep-verified in host/js_prims.c: 0 hits,
#19). New judge
`judges/multidoc/semantic_epoch_route_doc_test.c` (wired into
`make multidoc-test`).

Batch 33 verified locally (Linux, this worktree, base `c6e5380`):
- RED pre-fix: op 4 unknown -> 0 everywhere, RESULT FAIL exit 1,
  13 FAIL legs (raw/judges-batch33-red.log).
- `make multidoc-test` PASS: semantic_epoch_route_doc RESULT PASS
  (op 4 names its document from either selection and agrees with
  each document's routed `ref_epoch` JSON; a routed reset/load
  advances only the named epoch by exactly 1 while the other
  document's epoch and nodes stay pinned; rebuilt refs resolve
  with the new routed epoch from the other selection and the
  stale epoch is refused; unknown doc/op answer 0 and mutate
  nothing; repeated reads never bump; legacy selection-bound
  reset pinned; batch-31/32 ops re-pinned), all prior route
  judges PASS, two_docs PASS (200 cycles growth 0 KiB),
  v8_forged_handle PASS, core_snapshot unchanged (dom
  `afd8f0618564a522`, scene `4ca1509b333d7406`, sem
  `efd68a939062bed7`).
- `make v8-judge` ALL V0 PASS; `make page-click-test` exit 0;
  `make form-input-test` ALL PASS;
  `make pointer-selection-test` RESULT all checks passed;
  `make citations` PASS (1426).
- `python3 judges/regression_gate.py --help` exit 0;
  `--self-test` PASS.
- `python3 judges/wpt_runner.py --hokka-only --suite url`:
  912/915 (99.7%, wpt_commit 7901dcf) — identical baseline;
  3 pre-existing FAILs, 0 crashed/timed-out.

Raw logs: raw/judges-batch33-red.log, raw/judges-batch33-red-build.log,
raw/judges-batch33-green.log, raw/judges-batch33-multidoc.log,
raw/judges-batch33-citations.log, raw/judges-batch33-pageclick.log,
raw/judges-batch33-forminput.log, raw/judges-batch33-pointersel.log,
raw/judges-batch33-v8judge.log, raw/judges-batch33-rg.log,
raw/judges-batch33-rg-help.log, raw/judges-batch33-wpt.log,
raw/judges-batch33-wpt.json, raw/judges-batch33-wpt.html.
#206 stays OPEN: the variable-document record stage (doc_id
records in shared arrays for iframes/DOMParser) remains; #243
remains blocked on that stage.

Batch 34 (commits `4600053` RED judge, fix commit; base `830fc32`):
the live ledger budget resolves in the named document (stage 1,
mirroring batches 31-33). `Engine.budget_bytes` — the 1 GiB Hokka
contract figure [M:0.5.2§6.3] stamped into every ledger JSON
snapshot (core/lifecycle.goose) and the denominator the
per-document accounted bytes (`hokka_ledger_doc_bytes`, stage 3)
clip against — had no direct read: a host driver composing
page+chrome under one selection could learn either budget only
by switching selection and parsing the ledger JSON (the host's
`budget_bytes` settings parsing does exactly that, per
selection). One new op on the existing batch-31 multiplex (no
new export, no signature change; ops 0-4 keep their exact
semantics, pinned by the batch-31/32/33 judges and re-pinned
here): op 5 answers the named document's live budget, or 0 for
an unknown doc_id; unknown ops answer 0; neither mutates either
engine (reading the budget writes nothing). The budget is host
contract config like `js_enabled` (batch 31): dom_reset never
touches it, so it stands at the contract figure across a routed
reset/load and a closed document still reports it (pinned).
Script boundary unchanged: no `__hk_*` prim exposes
`hokka_doc_mode_op` (grep-verified in host/js_prims.c: 0 hits,
#19). New judge `judges/multidoc/budget_bytes_route_doc_test.c`
(wired into `make multidoc-test`).

Batch 34 verified locally (Linux, this worktree, base `830fc32`):
- RED pre-fix: op 5 unknown -> 0 everywhere, RESULT FAIL exit 1,
  7 FAIL legs (raw/judges-batch34-red.log).
- `make multidoc-test` PASS: budget_bytes_route_doc RESULT PASS
  (op 5 names its document from either selection and agrees with
  each document's routed ledger `budget_bytes` JSON; both budgets
  stand at the 1 GiB contract figure across routed resets of
  either document from either selection while accounted bytes
  clip to 0 and the other document stands pinned; unknown doc/op
  answer 0 and mutate nothing; repeated reads never write;
  legacy reset keeps both budgets standing; batch-31/32/33 ops
  re-pinned), all prior route judges PASS, two_docs PASS (200
  cycles growth 0 KiB), v8_forged_handle PASS, core_snapshot
  unchanged (dom `afd8f0618564a522`, scene `4ca1509b333d7406`,
  sem `efd68a939062bed7`).
- `make v8-judge` ALL V0 PASS; `make page-click-test` exit 0;
  `make form-input-test` ALL PASS;
  `make pointer-selection-test` RESULT all checks passed;
  `make citations` PASS (1434).
- `python3 judges/regression_gate.py --help` exit 0;
  `--self-test` PASS.
- `python3 judges/wpt_runner.py --hokka-only --suite url`:
  912/915 (99.7%, wpt_commit 7901dcf) — identical baseline;
  3 pre-existing FAILs, 0 crashed/timed-out.

Raw logs: raw/judges-batch34-red.log, raw/judges-batch34-red-build.log,
raw/judges-batch34-build.log, raw/judges-batch34-green.log,
raw/judges-batch34-multidoc.log, raw/judges-batch34-citations.log,
raw/judges-batch34-pageclick.log, raw/judges-batch34-forminput.log,
raw/judges-batch34-pointersel.log, raw/judges-batch34-v8judge.log,
raw/judges-batch34-rg.log, raw/judges-batch34-rg-help.log,
raw/judges-batch34-wpt.log, raw/judges-batch34-wpt.json,
raw/judges-batch34-wpt.html.
#206 stays OPEN: the variable-document record stage (doc_id
records in shared arrays for iframes/DOMParser) remains; #243
remains blocked on that stage.

Batch 35 (commits `1723efb` RED judge, fix commit; base `e5f2a31`):
the per-document sandbox ceilings resolve in the named document
(stage 1, mirroring batches 31-34). `Engine.limits`
(`SandboxLimits`, core/limits.goose) — the sixteen per-document
resource ceilings (`max_nodes`, `max_attrs`, `max_text_bytes`,
`max_atoms`, `max_depth`, `max_tokens`, `max_css_rules`,
`max_css_decls`, `max_css_bytes`, `max_stylesheets`,
`max_import_depth`, `max_display_cmds`,
`max_display_text_bytes`, `max_layout_boxes`,
`max_layout_lines`, `max_layout_runs`) restamped by
`init_document` on every parse and enforced throughout the
parser, style and semantic walks — had no read at all: a host
driver composing page+chrome under one selection could learn
either ceiling set only by inferring it from parse failures. Sixteen
new ops on the existing batch-31 multiplex (no new export, no
signature change; ops 0-5 keep their exact semantics, pinned by
the batch-31/32/33/34 judges and re-pinned here): ops 6-21 answer
the named document's live ceilings in declaration order, or 0 for
an unknown doc_id; unknown ops answer 0; neither mutates either
engine (reading a ceiling writes nothing). The ceilings are host
contract config like `budget_bytes` (batch 34): `dom_reset` never
touches them and `init_document` restamps the `SandboxLimits
{ .. }` defaults on every parse, so each figure stands at its
default across a routed reset/load and a closed document still
reports its ceilings (pinned). Script boundary unchanged: no
`__hk_*` prim exposes `hokka_doc_mode_op` (grep-verified in
host/js_prims.c: 0 hits, #19). New judge
`judges/multidoc/sandbox_limits_route_doc_test.c` (wired into
`make multidoc-test`).

Batch 35 verified locally (Linux, this worktree, base `e5f2a31`):
- RED pre-fix: ops 6-21 unknown -> 0 everywhere, RESULT FAIL
  exit 1, 35 FAIL legs (raw/judges-batch35-red.log).
- `make multidoc-test` PASS: sandbox_limits_route_doc RESULT PASS
  (ops 6-21 name their document from either selection and stand
  at the sixteen `SandboxLimits { .. }` defaults for both
  documents; ceilings stand across routed resets of either
  document from either selection while accounted bytes clip to
  0 and the other document stands pinned; unknown doc/op answer
  0 and mutate nothing; repeated reads never write; legacy reset
  keeps both ceiling sets standing; batch-31..34 ops re-pinned),
  all prior route judges PASS, two_docs PASS (200 cycles growth
  0 KiB), v8_forged_handle PASS, core_snapshot unchanged (dom
  `afd8f0618564a522`, scene `4ca1509b333d7406`, sem
  `efd68a939062bed7`).
- `make v8-judge` ALL V0 PASS; `make page-click-test` exit 0;
  `make form-input-test` ALL PASS;
  `make pointer-selection-test` RESULT all checks passed;
  `make citations` PASS (1440).
- `python3 judges/regression_gate.py --help` exit 0;
  `--self-test` PASS.
- `python3 judges/wpt_runner.py --hokka-only --suite url`:
  912/915 (99.7%, wpt_commit 7901dcf) — identical baseline;
  3 pre-existing FAILs, 0 crashed/timed-out.

Raw logs: raw/judges-batch35-red.log, raw/judges-batch35-green.log,
raw/judges-batch35-multidoc.log, raw/judges-batch35-citations.log,
raw/judges-batch35-pageclick.log, raw/judges-batch35-forminput.log,
raw/judges-batch35-pointersel.log, raw/judges-batch35-v8judge.log,
raw/judges-batch35-rg.log, raw/judges-batch35-rg-help.log,
raw/judges-batch35-wpt.log, raw/judges-batch35-wpt.json,
raw/judges-batch35-wpt.html.
#206 stays OPEN: the variable-document record stage (doc_id
records in shared arrays for iframes/DOMParser) remains; #243
remains blocked on that stage.

Batch 36 (commits `b6c7b23` RED judge, fix commit; base `1831f91`):
the per-document document metadata resolves in the named document
(stage 1, mirroring batches 31-35). `Engine.doc_meta`
(`DocMeta`, core/types.goose) — the per-document stamped `lang`
(from `<html lang>`), `description` and `robots` (from
`<meta name=... content=...>`) and `canonical` (from
`<link rel=canonical href=...>`) ranges in `text_buf`, stamped by
`record_element_meta` on every parse (core/html.goose) and serialized
into the Semantic IR document record (core/semantic.goose) — had no
named-document read except the title (batch-16 text op 0): a host
driver composing page+chrome under one selection could read either
document's title in place but could learn either document's lang,
description, canonical or robots only by switching selection and
parsing the semantic JSON. Four new ops on the existing batch-16
text multiplex (no new export, no signature change; ops 0-20 keep
their exact semantics, pinned by the batch-16/19/25/27 judges and
re-pinned here for op 0): ops 21-24 answer the named document's
live `lang` / `description` / `canonical` / `robots` slices in
`DocMeta` declaration order, or "" for an unknown doc_id; unknown ops
answer ""; neither mutates either engine (reading a meta slice
writes nothing). An unstamped field holds a zero range and answers
"" — the same empty slice the semantic JSON serializes for it.
`dom_reset` restamps `DocMeta { .. }`, so a closed document answers
"" for every meta slice (pinned). Script boundary unchanged: no
`__hk_*` prim exposes `hokka_doc_state_op_text` (grep-verified in
host/js_prims.c: 0 hits, #19). New judge
`judges/multidoc/doc_meta_route_doc_test.c` (wired into
`make multidoc-test`).

Batch 36 verified locally (Linux, this worktree, base `1831f91`):
- RED pre-fix: ops 21-24 unknown -> "" everywhere, RESULT FAIL
  exit 1, 10 FAIL legs (raw/judges-batch36-red.log).
- `make multidoc-test` PASS: doc_meta_route_doc RESULT PASS
  (ops 21-24 name their document from either selection — page
  en-US / "page description" / https://example.test/page /
  index,follow, chrome tr-TR / "chrome description here" /
  https://example.test/chrome / "" (never stamped) — and agree
  with each document's routed semantic JSON document record;
  meta slices answer "" across routed resets of either document
  from either selection while accounted bytes clip to 0 and the
  other document stands pinned; unknown doc/op answer "" and
  mutate nothing; repeated reads never write; legacy title
  selection-bound semantics and batch-31..35 mode ops re-pinned),
  all prior route judges PASS, two_docs PASS (200 cycles growth
  0 KiB), v8_forged_handle PASS, core_snapshot unchanged (dom
  `afd8f0618564a522`, scene `4ca1509b333d7406`, sem
  `efd68a939062bed7`).
- `make v8-judge` ALL V0 PASS; `make page-click-test` exit 0;
  `make form-input-test` ALL PASS;
  `make pointer-selection-test` RESULT all checks passed;
  `make citations` PASS (1450).
- `python3 judges/regression_gate.py --help` exit 0;
  `--self-test` PASS.
- `python3 judges/wpt_runner.py --hokka-only --suite url`:
  912/915 (99.7%, wpt_commit 7901dcf) — identical baseline;
  3 pre-existing FAILs, 0 crashed/timed-out.

Raw logs: raw/judges-batch36-red.log, raw/judges-batch36-build.log,
raw/judges-batch36-green.log, raw/judges-batch36-green-build.log,
raw/judges-batch36-multidoc.log, raw/judges-batch36-citations.log,
raw/judges-batch36-pageclick.log, raw/judges-batch36-forminput.log,
raw/judges-batch36-pointersel.log, raw/judges-batch36-v8judge.log,
raw/judges-batch36-rg.log, raw/judges-batch36-rg-help.log,
raw/judges-batch36-wpt.log, raw/judges-batch36-wpt.json,
raw/judges-batch36-wpt.html.
#206 stays OPEN: the variable-document record stage (doc_id
records in shared arrays for iframes/DOMParser) remains; #243
remains blocked on that stage.

Batch 37 (commits `76505e8` RED judge, fix commit; base `b110399`):
the per-document transport charset hint resolves in the named
document (stage 1, mirroring batches 31-36). `Engine.doc_charset`
(`u8[>..]`, core/types.goose) — the per-document armed transport
charset label stamped by `hokka_set_doc_charset__doc` (legacy
`hokka_set_doc_charset`, core/hokka.goose) and consumed then
cleared by every `parse_html_into_eng` via `decode_html_to_utf8`
— had a routed write (batch-18 lifecycle text op 2,
`SET_DOC_CHARSET` arms only the named document) but NO
named-document read at all: a host driver composing page+chrome
under one selection could arm either document's hint in place but
could not read it back without switching selection and inferring
the arming from a later decode. One new op on the existing
batch-16 text multiplex (no new export, no signature change; ops
0-24 keep their exact semantics, pinned by the batch-16/19/25/27/36
judges and re-pinned here for ops 0/21): op 25 answers the named
document's live `doc_charset` slice, or "" for an unknown doc_id;
unknown ops answer ""; neither mutates either engine (reading the
hint writes nothing). Unlike the batch-36 meta ranges the hint
lives in its own buffer, not `text_buf`, so it survives the
`dom_reset` restamp: like `budget_bytes` (batch 34) and the
sixteen limits (batch 35) it is host contract config for the next
load — a closed document still reports the hint it was armed
with, and a just-loaded document answers "" because its load
consumed the hint (pinned both ways). Script boundary unchanged:
no `__hk_*` prim exposes `hokka_doc_state_op_text` (grep-verified
in host/js_prims.c: 0 hits, #19). New judge
`judges/multidoc/doc_charset_route_doc_test.c` (wired into
`make multidoc-test`).

Batch 37 verified locally (Linux, this worktree, base `b110399`):
- RED pre-fix: op 25 unknown -> "" everywhere, RESULT FAIL
  exit 1, 9 FAIL legs (raw/judges-batch37-red.log).
- `make multidoc-test` PASS: doc_charset_route_doc RESULT PASS
  (op 25 names its document from either selection — page
  windows-1254 armed from chrome selection, chrome iso-8859-9
  armed from page selection; the batch-18 0xFD load consumes
  page's hint (op 25 "" there, dump carries U+0131) while chrome's
  hint and nodes stand pinned; both hints survive routed resets
  of either document from either selection while accounted bytes
  clip to 0; unknown doc/op answer "" and mutate nothing; repeated
  reads never write; legacy selection-bound setter, legacy and
  routed title/lang, batch-31..36 mode ops re-pinned), all prior
  route judges PASS (23 RESULT PASS legs), two_docs PASS (200
  cycles growth 0 KiB), v8_forged_handle PASS, core_snapshot
  unchanged (dom `afd8f0618564a522`, scene `4ca1509b333d7406`, sem
  `efd68a939062bed7`).
- `make v8-judge` ALL V0 PASS; `make page-click-test` exit 0;
  `make form-input-test` ALL PASS;
  `make pointer-selection-test` RESULT all checks passed;
  `make citations` PASS (1457).
- `python3 judges/regression_gate.py --help` exit 0;
  `--self-test` PASS.
- `python3 judges/wpt_runner.py --hokka-only --suite url`:
  912/915 (99.7%, wpt_commit 7901dcf) — identical baseline;
  3 pre-existing FAILs, 0 crashed/timed-out.

Raw logs: raw/judges-batch37-red.log, raw/judges-batch37-build.log,
raw/judges-batch37-green.log, raw/judges-batch37-green-build.log,
raw/judges-batch37-multidoc.log, raw/judges-batch37-citations.log,
raw/judges-batch37-pageclick.log, raw/judges-batch37-forminput.log,
raw/judges-batch37-pointersel.log, raw/judges-batch37-v8judge.log,
raw/judges-batch37-rg.log, raw/judges-batch37-rg-help.log,
raw/judges-batch37-wpt.log, raw/judges-batch37-wpt.json,
raw/judges-batch37-wpt.html.
#206 stays OPEN: the variable-document record stage (doc_id
records in shared arrays for iframes/DOMParser) remains; #243
remains blocked on that stage.

Batch 38 (commits `945a9e7` RED judge, `3e996d4` judge fix, fix
commit; base `b8c2242`): the per-document canvas-background origin
node resolves in the named document (stage 1, mirroring batches
31-37). `Engine.canvas_bg_node` (`core/types.goose`) — the dense
index `resolve_canvas_background` (core/css.goose, CSS
Backgrounds §2.11.2) stamps on every style recompute: the
`<html>` element when its background wins, else the `<body>`
element when `<html>` is transparent and `<body>` propagates,
else `NONE_U32` — had a routed companion colour (batch-16 op 26)
but NO named-document read of the origin itself: a host composing
page+chrome under one selection could not tell whether a canvas
colour came from `<html>`, from `<body>`, or from the default
(a colour equal to the default reads identically to no
propagation). One new op on the existing batch-31 numeric
multiplex (no new export, no signature change; ops 0-21 keep
their exact semantics, pinned by the batch-31..35 judges and
re-pinned here for ops 0/5): op 22 answers the named document's
origin as a generational handle minted in that document, or 0
when nothing propagated; unknown doc_id/op answer 0 and mutate
neither engine. Unlike the host-config mode ops the origin is
stamped document state, so `dom_reset` clears it (a closed
document answers 0, pinned). Script boundary unchanged: no
`__hk_*` prim exposes `hokka_doc_mode_op` (grep-verified in
host/js_prims.c: 0 hits, #19). New judge
`judges/multidoc/canvas_bg_node_route_doc_test.c` (wired into
`make multidoc-test`).

Batch 38 verified locally (Linux, this worktree, base `b8c2242`):
- RED pre-fix: op 22 unknown -> 0 everywhere, RESULT FAIL
  exit 1, 8 FAIL legs (raw/judges-batch38-red.log).
- `make multidoc-test` PASS: canvas_bg_node_route_doc RESULT PASS
  (op 22 names its document from either selection — page `<body>`
  origin for background:#112233, chrome `<html>` origin for
  background:#445566, minted in their own documents; plain and
  `display:none`-`<html>` documents answer 0 while the survivor
  stands pinned; routed resets clear the origin with accounted
  bytes clipping to 0; unknown doc/op answer 0 and mutate
  nothing; repeated reads never write; legacy selection-bound
  canvas colour, batch-16 colour op 26, batch-31..37 mode/text
  ops re-pinned), all prior route judges PASS (24 RESULT PASS
  legs), two_docs PASS (200 cycles growth 0 KiB),
  v8_forged_handle PASS, core_snapshot unchanged (dom
  `afd8f0618564a522`, scene `4ca1509b333d7406`, sem
  `efd68a939062bed7`).
- `make v8-judge` ALL V0 PASS; `make page-click-test` exit 0;
  `make form-input-test` ALL PASS;
  `make pointer-selection-test` RESULT all checks passed;
  `make citations` PASS (1463).
- `python3 judges/regression_gate.py --help` exit 0;
  `--self-test` PASS.
- `python3 judges/wpt_runner.py --hokka-only --suite url`:
  912/915 (99.7%, wpt_commit 7901dcf) — identical baseline;
  3 pre-existing FAILs, 0 crashed/timed-out.

Raw logs: raw/judges-batch38-red.log, raw/judges-batch38-build.log,
raw/judges-batch38-green.log, raw/judges-batch38-green-build.log,
raw/judges-batch38-multidoc.log, raw/judges-batch38-citations.log,
raw/judges-batch38-pageclick.log, raw/judges-batch38-forminput.log,
raw/judges-batch38-pointersel.log, raw/judges-batch38-v8judge.log,
raw/judges-batch38-rg.log, raw/judges-batch38-rg-help.log,
raw/judges-batch38-wpt.log, raw/judges-batch38-wpt.json,
raw/judges-batch38-wpt.html.
#206 stays OPEN: the variable-document record stage (doc_id
records in shared arrays for iframes/DOMParser) remains; #243
remains blocked on that stage.

Batch 39 (commits `60c1246` RED judge + judge fix, fix commit; base
`9082cd2`): the per-document hovered node resolves in the named
document (stage 1, mirroring batches 31-38). `Engine.hover_dense`
(`core/types.goose`) — the dense index `pointer_set_hover`
(core/pointer.goose) stamps on every routed or legacy move/leave
and `in_hover_chain` (core/dom.goose) walks for `:hover` — had
routed WRITES (batch-17 MOVE/LEAVE ops) but NO named-document
read: a host composing page+chrome under one selection could not
tell whether the other document's `:hover` chain was live or
which element it named without switching selection and
re-deriving it from a restyle. One new op on the existing
batch-17 numeric pointer multiplex (no new export, no signature
change; ops 0-8/10 keep their exact semantics, pinned by the
batch-17 judge and re-pinned here): op 9 — the slot batch 17
explicitly reserved — answers the named document's hovered node
as a generational handle minted in that document, or 0 when
nothing is hovered, the node is dead, or the document is closed;
unknown doc_id/op answer 0 and mutate neither engine. Script
boundary unchanged: no `__hk_*` prim exposes `hokka_pointer_op`
(grep-verified in host/js_prims.c: 0 hits, #19). New judge
`judges/multidoc/hover_node_route_doc_test.c` (wired into
`make multidoc-test`); hover is pinned against the batch-17
hit-owner at the same point (the text scene item's owner, not
the `#id` query handle).

Two judge/implementation corrections found while verifying (the
batch-38 precedent of a separate judge-fix commit applies in
spirit — recorded here honestly): (1) the first judge draft
compared hover against the `#id` query-selector handle, which
names a different slot than the text run's owner — corrected to
the hit-owner pin above; (2) `dom_reset` (core/dom.goose) did
NOT clear `hover_dense`/`hover_rules`/selection state, so a
reloaded document inherited a stale dense index now naming an
unrelated live node (a wrong-document `:hover` chain, and stale
`sel_*` scene indices). The fix clears hover + selection state
in `dom_reset` beside the existing `focus_dense` clear — a
genuine correctness fix exposed by the reload legs.

Batch 39 verified locally (Linux, this worktree, base `9082cd2`):
- RED pre-fix: op 9 unknown -> 0 everywhere, RESULT FAIL
  exit 1, 15 FAIL legs (raw/judges-batch39-red.log).
- `make multidoc-test` PASS: hover_node_route_doc RESULT PASS
  (op 9 names its document from either selection — page/chrome
  hover handles == their hit-owners, minted in their own
  documents; routed LEAVE clears only the named document;
  routed resets + reloads answer 0 until the next move with
  accounted bytes clipping to 0; unknown doc/op answer 0 and
  mutate nothing; repeated reads never write; legacy
  selection-bound moves, batch-17 MOVE/LEAVE/rect/owner ops and
  batch-38 mode op 22 re-pinned), all prior route judges PASS
  (25 RESULT PASS legs), two_docs PASS (200 cycles growth
  0 KiB), v8_forged_handle PASS, core_snapshot unchanged (dom
  `afd8f0618564a522`, scene `4ca1509b333d7406`, sem
  `efd68a939062bed7`).
- `make v8-judge` ALL V0 PASS; `make page-click-test` exit 0;
  `make form-input-test` ALL PASS;
  `make pointer-selection-test` RESULT all checks passed;
  `make citations` PASS (1468).
- `python3 judges/regression_gate.py --help` exit 0;
  `--self-test` PASS.
- `python3 judges/wpt_runner.py --hokka-only --suite url`:
  912/915 (99.7%, wpt_commit 7901dcf) — identical baseline;
  3 pre-existing FAILs, 0 crashed/timed-out.

Raw logs: raw/judges-batch39-red.log, raw/judges-batch39-build.log,
raw/judges-batch39-green.log, raw/judges-batch39-green-build.log,
raw/judges-batch39-multidoc.log, raw/judges-batch39-citations.log,
raw/judges-batch39-pageclick.log, raw/judges-batch39-forminput.log,
raw/judges-batch39-pointersel.log, raw/judges-batch39-v8judge.log,
raw/judges-batch39-rg.log, raw/judges-batch39-rg-help.log,
raw/judges-batch39-wpt.log, raw/judges-batch39-wpt.json,
raw/judges-batch39-wpt.html.
#206 stays OPEN: the variable-document record stage (doc_id
records in shared arrays for iframes/DOMParser) remains; #243
remains blocked on that stage.

Batch 40 (commits `04dafa5` RED judge, fix commit; base `62e00ac`):
the per-document focused node resolves in the named document
(stage 1, mirroring batches 31-39). `Engine.focus_dense`
(`core/types.goose`) — the editable control holding keyboard
focus, stamped by `hokka_input_at__doc` (core/form.goose) on a
click and cleared on a miss, read by the keyboard/value/submit
bodies — had routed WRITES (batch-15 AT_IN_DOC, batch-20
KEY_IN_DOC/SUBMIT_IN_DOC) and a routed boolean (batch-15 op 1
FOCUSED) plus VALUE, but NO named-document read of the focused
node itself: a host composing page+chrome under one selection
could not tell WHICH control in the other document holds focus,
or address it by handle, without switching selection. One new op
on the existing batch-31 u64 numeric multiplex (no new export,
no signature change; ops 0-22 keep their exact semantics, pinned
by the batch-31..38 judges and re-pinned here for ops 0/5):
op 23 answers the named document's focused node as a
generational handle minted in that document, or 0 when no live
editable control holds focus. The handle rides this multiplex
(the batch-38 precedent) because `hokka_dom_focus_op` returns
u32 and cannot carry a 64-bit handle; the body applies the same
`is_live` + `is_editable` gate op 1 uses, so a destroyed or
unlinked control answers 0, and `dom_reset` clears the dense
index, so a closed document answers 0. Unknown doc_id/op answer
0 and mutate neither engine. Script boundary unchanged: no
`__hk_*` prim exposes `hokka_doc_mode_op` (grep-verified in
host/js_prims.c: 0 hits, #19). New judge
`judges/multidoc/focused_node_route_doc_test.c` (wired into
`make multidoc-test`). One judge correction folded in during
GREEN (fixture/API bug, core correct throughout): the judge was
first written against a focus-multiplex op, which cannot carry
the handle; it now pins the batch-38 u64 precedent (op 23).

Batch 40 verified locally (Linux, this worktree, base `62e00ac`):
- RED pre-fix: op 23 unknown -> 0 everywhere, RESULT FAIL
  exit 1, 16 FAIL legs (raw/judges-batch40-red.log).
- `make multidoc-test` PASS: focused_node_route_doc RESULT PASS
  (op 23 names its document from either selection — page `#page-q` /
  chrome `#chrome-q` inputs, minted in their own documents; a
  routed AT_IN_DOC miss clears only the named document; a routed
  KEY_IN_DOC edits only the named value and moves no focus;
  destroying the focused node answers 0 while the survivor stands
  pinned; routed resets + reloads answer 0 until the next click
  with accounted bytes clipping to 0; unknown doc/op answer 0 and
  mutate nothing; repeated reads never write; legacy input_at,
  batch-15/20 focus ops and batch-39 hover op 9 re-pinned), all
  prior route judges PASS (26 RESULT PASS legs), two_docs PASS
  (page 142/chrome 7, 200 cycles growth 0 KiB), v8_forged_handle
  PASS, core_snapshot unchanged (dom `afd8f0618564a522`, scene
  `4ca1509b333d7406`, sem `efd68a939062bed7`).
- `make v8-judge` ALL V0 PASS; `make page-click-test` exit 0;
  `make form-input-test` ALL PASS;
  `make pointer-selection-test` RESULT all checks passed;
  `make citations` PASS (1474).
- `python3 judges/regression_gate.py --help` exit 0;
  `--self-test` PASS.
- `python3 judges/wpt_runner.py --hokka-only --suite url`:
  912/915 (99.7%, wpt_commit 7901dcf) — identical baseline;
  3 pre-existing FAILs, 0 crashed/timed-out.

Raw logs: raw/judges-batch40-red.log, raw/judges-batch40-build.log,
raw/judges-batch40-green.log, raw/judges-batch40-multidoc.log,
raw/judges-batch40-citations.log, raw/judges-batch40-pageclick.log,
raw/judges-batch40-forminput.log, raw/judges-batch40-pointersel.log,
raw/judges-batch40-v8judge.log, raw/judges-batch40-rg.log,
raw/judges-batch40-rg-help.log, raw/judges-batch40-cli.log,
raw/judges-batch40-wpt.log, raw/judges-batch40-wpt.json,
raw/judges-batch40-wpt.html.
#206 stays OPEN: the variable-document record stage (doc_id
records in shared arrays for iframes/DOMParser) remains; #243
remains blocked on that stage.

Batch 41 (commits `ac0cde9` RED judge, fix commit; base `44d3a73`):
the per-document selection-active flag resolves in the named
document (stage 1, mirroring batches 31-40). `Engine.sel_active`
(`bool`, `core/types.goose`) — stamped true by every
selection-begin body (`hokka_pointer_select_click__doc`,
`select_word_at`, `select_section_at`, `hokka_selection_all__doc`
in `core/pointer.goose`) and cleared by `selection_clear` on a
routed SELECTION_CLEAR, a click miss, a reflow, or `dom_reset` —
had routed WRITES (batch-17 SELECT_CLICK/BEGIN/EXTEND/ALL/CLEAR)
plus routed rect-count (op 8) and selected-text (text op 3)
reads, but NO named-document read of the flag itself: the rect
count answers 0 for an active zero-width caret
(`rebuild_sel_rects` pushes no rect when `e <= s`) and the text
answers "" for an empty-but-active selection, so neither
distinguishes "no selection" from "active caret" — a host
composing page+chrome under one selection (e.g. to enable
Copy, or preserve the selection across a reflow) had to switch
selection and probe, and still could not tell. One new op on
the existing batch-17 numeric pointer multiplex (no new export,
no signature change; ops 0-10 keep their exact semantics,
pinned by the batch-17/39 judges and re-pinned here for ops
8/9): op 11 answers the named document's live `sel_active`
(0/1). Unlike the batch-39 hover handle the flag is document
state, not a node gate: destroying the selected text's owner
still answers 1 (the host clears on reflow); only
clear/miss/reset clear it, and `dom_reset` clears the selection
state beside hover/focus (batch-39 fix), so a closed document
answers 0. Unknown doc_id/op answer 0 and mutate neither
engine. Script boundary unchanged: no `__hk_*` prim exposes
`hokka_pointer_op` (grep-verified in `host/js_prims.c`: 0 hits,
#19). New judge
`judges/multidoc/selection_active_route_doc_test.c` (wired into
`make multidoc-test`). Judge slips fixed in-judge during RED
(core correct throughout): the routed `PTR_BEGIN_SELECT` miss
leg was missing its `arg_bytes`, and the text-multiplex pin
needed the `slice_of("")` + len out-param shape.

Batch 41 verified locally (Linux, this worktree, base `44d3a73`):
- RED pre-fix: op 11 unknown -> 0 everywhere, RESULT FAIL
  exit 1, 20 FAIL legs (raw/judges-batch41-red.log).
- `make multidoc-test` PASS: selection_active_route_doc RESULT
  PASS (op 11 answers 1 for an active caret in each document
  from either selection — rect count still 0, which is the
  point; a routed SELECTION_CLEAR and a routed begin-select
  miss each clear only the named document; destroying the
  selected owner leaves the flag at 1 while chrome stands
  pinned; routed resets + reloads answer 0 until the next
  begin-select with accounted bytes clipping to 0; unknown
  doc/op answer 0 and mutate nothing; repeated reads never
  write; legacy begin-select/clear, batch-17 pointer ops,
  batch-39 hover op 9 and batch-40 focused-node op 23
  re-pinned), all prior route judges PASS (27 RESULT PASS
  legs), two_docs PASS (200 cycles growth 0 KiB),
  v8_forged_handle PASS, core_snapshot unchanged (dom
  `afd8f0618564a522`, scene `4ca1509b333d7406`, sem
  `efd68a939062bed7`).
- `make v8-judge` ALL V0 PASS; `make page-click-test` exit 0;
  `make form-input-test` ALL PASS;
  `make pointer-selection-test` RESULT all checks passed;
  `make citations` PASS (1479).
- `python3 judges/regression_gate.py --help` exit 0;
  `--self-test` PASS.
- `python3 judges/wpt_runner.py --hokka-only --suite url`:
  912/915 (99.7%, wpt_commit 7901dcf) — identical baseline;
  3 pre-existing FAILs, 0 crashed/timed-out.

Raw logs: raw/judges-batch41-red.log, raw/judges-batch41-build.log,
raw/judges-batch41-green.log, raw/judges-batch41-green-build.log,
raw/judges-batch41-multidoc.log, raw/judges-batch41-citations.log,
raw/judges-batch41-pageclick.log, raw/judges-batch41-forminput.log,
raw/judges-batch41-pointersel.log, raw/judges-batch41-v8judge.log,
raw/judges-batch41-rg.log, raw/judges-batch41-rg-help.log,
raw/judges-batch41-wpt.log, raw/judges-batch41-wpt.json,
raw/judges-batch41-wpt.html.
#206 stays OPEN: the variable-document record stage (doc_id
records in shared arrays for iframes/DOMParser) remains; #243
remains blocked on that stage.

Batch 42 (commits `728a652` RED judge, fix commit; base `2fc4a94`):
the per-document hover-rules flag resolves in the named
document (stage 1, mirroring batches 31-41). `Engine.hover_rules`
(`bool`, `core/types.goose`) — stamped true by the selector
matcher on any `:hover` pseudo during style recompute
(`core/css.goose`) and consulted by `pointer_set_hover`
(`core/pointer.goose`) so a hover change restyles only when a
`:hover` rule exists; cleared only by `dom_reset` — had routed
hover WRITES (batch-17 MOVE/LEAVE) plus the routed hovered node
(batch-39 op 9), but NO named-document read of the flag itself:
`hokka_pointer_needs_layout` (op 2) answers only after a move,
so a host composing page+chrome under one selection could not
tell whether the other document needs hover restyles on the
next move without switching selection and probing with a move
that itself mutates hover state. One new op on the existing
batch-17 numeric pointer multiplex (no new export, no signature
change; ops 0-11 keep their exact semantics, pinned by the
batch-17/39/41 judges and re-pinned here for ops 2/9/11):
op 12 answers the named document's live `hover_rules` (0/1).
Like op 11 the flag is document state, not a node gate:
destroying the only `:hover`-matched node still answers 1
(only reset/reload restamps it), and `dom_reset` clears it
beside hover/focus/selection, so a closed document answers 0.
Unknown doc_id/op answer 0 and mutate neither engine. Script
boundary unchanged: no `__hk_*` prim exposes `hokka_pointer_op`
(grep-verified in `host/js_prims.c`: 0 hits, #19). New judge
`judges/multidoc/hover_rules_route_doc_test.c` (wired into
`make multidoc-test`). Judge slips fixed in-judge during RED/
GREEN (core correct throughout): the text-multiplex pin needed
the len out-param shape; op 9 was pinned against the hit-owner
(op 10) rather than the `#pagebtn` query handle (batch-39 pin);
the destroy leg's return assertion was dropped (flag assert
kept).

Batch 42 verified locally (Linux, this worktree, base `2fc4a94`):
- RED pre-fix: op 12 unknown -> 0 everywhere, RESULT FAIL
  exit 1, 10 FAIL legs (raw/judges-batch42-red.log).
- `make multidoc-test` PASS: hover_rules_route_doc RESULT
  PASS (op 12 answers page=1/chrome=0 from either selection;
  a routed MOVE stamps op 9 and a routed LEAVE never clear
  either flag; destroying the `:hover` owner leaves the flag
  at 1; routed resets answer 0 with accounted bytes clipping
  to 0, a plain reload answers 0, and an appended `:hover`
  sheet stamps 1 without switching selection; unknown
  doc/op answer 0 and mutate nothing; legacy needs_layout,
  batch-39 hover op 9, batch-40 focused node and batch-41
  sel-active re-pinned), all prior route judges PASS
  (28 RESULT PASS legs), two_docs PASS (200 cycles growth
  0 KiB), v8_forged_handle PASS, core_snapshot unchanged
  (dom `afd8f0618564a522`, scene `4ca1509b333d7406`, sem
  `efd68a939062bed7`).
- `make v8-judge` ALL V0 PASS; `make page-click-test` exit 0;
  `make form-input-test` ALL PASS;
  `make pointer-selection-test` RESULT all checks passed;
  `make citations` PASS (1484).
- `python3 judges/regression_gate.py --help` exit 0;
  `--self-test` PASS.
- `python3 judges/wpt_runner.py --hokka-only --suite url`:
  912/915 (99.7%, wpt_commit 7901dcf) — identical baseline;
  3 pre-existing FAILs, 0 crashed/timed-out.

Raw logs: raw/judges-batch42-red.log, raw/judges-batch42-green.log,
raw/judges-batch42-multidoc.log, raw/judges-batch42-citations.log,
raw/judges-batch42-pageclick.log, raw/judges-batch42-forminput.log,
raw/judges-batch42-pointersel.log, raw/judges-batch42-v8judge.log,
raw/judges-batch42-rg.log, raw/judges-batch42-rg-help.log,
raw/judges-batch42-wpt.log, raw/judges-batch42-wpt.json,
raw/judges-batch42-wpt.html.
#206 stays OPEN: the variable-document record stage (doc_id
records in shared arrays for iframes/DOMParser) remains; #243
remains blocked on that stage.

Batch 43 (commits `80043bc` RED judge, fix commit; base `4b7c2ff`):
the per-document dirty flags resolve in the named document
(stage 1, mirroring batches 31-42). `Engine.scene_dirty` /
`style_dirty` / `semantic_dirty` (`bool`, `core/types.goose`) —
scene stamped true by every DOM/CSS mutation and by style
recompute and cleared only by `layout_document`; style beside it
cleared only by `css_compute_styles`; semantic beside them on
mutation and recompute, cleared only by `ensure_semantic` — had
NO named-document reads at all: scene dirtiness was observable
only through the selection-bound `hokka_pointer_needs_layout`
(pointer op 2) or the coalesce behaviour of a layout/recompute
call, and style/semantic dirtiness only as side effects. A host
composing page+chrome under one selection could not tell whether
the other document needs a relayout, a restyle, or a semantic
rebuild without switching selection and probing — and probing
with a layout (ops 20/29) or semantic (op 8) read consumes the
very flag it meant to observe. Three new ops on the existing
batch-16 numeric document-state multiplex (no new export, no
signature change; ops 0-34 keep their exact semantics, pinned by
the batch-16/19/27 judges and re-pinned here for ops 0/8/20/29):
ops 35/36/37 answer the named document's live `scene_dirty` /
`style_dirty` / `semantic_dirty` (0/1 each). The reads are pure:
none invokes `ensure_semantic` or a layout pass, so repeated
reads never consume a flag (the semantic column stays 1 across
reads — pinned). Unlike the batch-41/42 flags, `dom_reset` STANDS
all three true (a closed document still needs its first
style/layout/semantic pass), so a closed document answers 1/1/1;
a full load answers 0/0/1 (semantic never rebuilt yet). Pointer
op 2 keeps its pinned needs-layout semantics (it reads the same
scene flag under its pointer-family name — re-pinned against op
35). Unknown doc_id/op answer 0 and mutate neither engine. Script
boundary unchanged: no `__hk_*` prim exposes `hokka_doc_state_op`
(grep-verified in `host/js_prims.c`: 0 hits, #19). New judge
`judges/multidoc/dirty_flags_route_doc_test.c` (wired into
`make multidoc-test`). Judge slips: none required — the RED judge
passed GREEN first run; flag transitions were probe-verified
against the pointer-op-2 proxy before pinning (`layout_document`
clears scene only, hence the parse-only + layout leg stands at
0/1/1).

Batch 43 verified locally (Linux, this worktree, base `4b7c2ff`):
- RED pre-fix: ops 35-37 unknown -> 0 everywhere, RESULT FAIL
  exit 1, 21 FAIL legs (raw/judges-batch43-red.log).
- `make multidoc-test` PASS: dirty_flags_route_doc RESULT
  PASS (both documents stand 0/0/1 after load from either
  selection with op 2 agreeing; a routed css-add stands page at
  1/1/1 while chrome stands pinned and the routed recompute
  consumes page to 0/0/1; a routed parse-only stands chrome at
  1/1/1 and the routed layout consumes chrome scene only
  (0/1/1); a legacy multi-doc set_attr on the chrome handle
  dirties only chrome; the routed semantic count consumes page's
  semantic column only (0/0/0); routed resets stand 1/1/1 with
  accounted bytes clipping to 0, reloads answer 0/0/1; unknown
  doc/op answer 0 and mutate nothing; legacy needs_layout,
  batch-41 sel-active, batch-42 hover-rules and batch-40 focused
  node re-pinned), all prior route judges PASS (29 RESULT PASS
  legs), two_docs PASS (200 cycles growth 0 KiB), v8_forged_handle
  PASS, core_snapshot unchanged (dom `afd8f0618564a522`, scene
  `4ca1509b333d7406`, sem `efd68a939062bed7`).
- `make v8-judge` ALL V0 PASS; `make page-click-test` exit 0;
  `make form-input-test` ALL PASS;
  `make pointer-selection-test` RESULT all checks passed;
  `make citations` PASS (1489).
- `python3 judges/regression_gate.py --help` exit 0;
  `--self-test` PASS.
- `python3 judges/wpt_runner.py --hokka-only --suite url`:
  912/915 (99.7%, wpt_commit 7901dcf) — identical baseline;
  3 pre-existing FAILs, 0 crashed/timed-out.

Raw logs: raw/judges-batch43-red.log, raw/judges-batch43-green.log,
raw/judges-batch43-multidoc.log, raw/judges-batch43-citations.log,
raw/judges-batch43-pageclick.log, raw/judges-batch43-forminput.log,
raw/judges-batch43-pointersel.log, raw/judges-batch43-v8judge.log,
raw/judges-batch43-rg.log, raw/judges-batch43-rg-help.log,
raw/judges-batch43-wpt.log, raw/judges-batch43-wpt.json,
raw/judges-batch43-wpt.html.
#206 stays OPEN: the variable-document record stage (doc_id
records in shared arrays for iframes/DOMParser) remains; #243
remains blocked on that stage.

Batch 44 (commits `4eea088` RED judge, fix commit; base
`1940c08`): the per-document selection endpoints resolve in the
named document (stage 1, mirroring batches 39-43).
`Engine.sel_anchor_item/off` and `sel_focus_item/off`
(`u32` each, `core/types.goose`) — stamped by every
selection-begin body and by `hokka_selection_all__doc`, with the
focus pair following `hokka_pointer_extend_select__doc`
(`core/pointer.goose`) — had NO named-document reads: the
batch-17 pointer family routes every selection WRITE (ops 3-7)
and reads the rect count (op 8), the selected text (text op 3)
and since batch 41 the active flag (op 11), but the endpoints
themselves were observable only through the derived rects/text,
which normalize the pair (start/end swapped when focus precedes
anchor), drop zero-width carets (rect count 0), and lose
direction entirely. A host composing page+chrome under one
selection could not tell where the other document's selection
starts or ends, which end is the anchor (the fixed end when
extending), or whether a drag landed backwards — e.g. to
restore or extend the chrome selection while the page is
selected — without switching selection and re-deriving it from
rects/text that cannot represent a caret or a reversed drag.
Four new ops on the existing batch-17 numeric pointer multiplex
(no new export, no signature change; ops 0-12 keep their exact
semantics, pinned by the batch-17/39/41/42 judges and re-pinned
here for ops 4/5/6/8/11): ops 13/14/15/16 answer the named
document's live `sel_anchor_item` / `sel_anchor_off` /
`sel_focus_item` / `sel_focus_off`. The reads are pure and
return the raw fields ungated: `selection_clear` clears only
the flag and rects, leaving the last endpoints standing
(cleared-but-loaded documents still report them; op 11 reads
liveness), while `dom_reset` restamps them to NONE_U32/0 beside
hover/focus/selection (`core/dom.goose`), so a closed document
answers 4294967295/0/4294967295/0. Unknown doc_id/op answer 0
(not the NONE stamp) and mutate neither engine. Script boundary
unchanged: no `__hk_*` prim exposes `hokka_pointer_op`. New
judge `judges/multidoc/selection_endpoint_route_doc_test.c`
(wired into `make multidoc-test`). Judge slips: none required —
the RED judge passed GREEN first run.

Batch 44 verified locally (Linux, this worktree, base
`1940c08`, RED `4eea088`):
- RED pre-fix: ops 13-16 unknown -> 0 everywhere, RESULT FAIL
  exit 1, 11 FAIL legs (raw/judges-batch44-red.log).
- `make multidoc-test` PASS: selection_endpoint_route_doc
  RESULT PASS (both tuples stand at the reset stamp before any
  selection; a routed BEGIN_SELECT stands anchor=focus at each
  document's caret; a far EXTEND_SELECT moves only the focus
  pair with the anchor pinned and chrome pinned; SELECTION_ALL
  stands anchor=(first item,0), focus=(last item,len) per
  document; SELECTION_CLEAR drops the active flag but leaves
  the endpoints standing; routed resets restamp NONE/0/NONE/0
  with accounted bytes clipping to 0, reloads stand at the
  stamp until the next begin-select; unknown doc/op answer 0
  and mutate nothing; legacy begin-select/clear under each
  selection, batch-39 hover op 9, batch-40 focused node,
  batch-41 sel-active op 11 and batch-42 hover-rules op 12
  re-pinned), all prior route judges PASS (30 RESULT PASS
  legs), two_docs PASS (200 cycles growth 0 KiB),
  v8_forged_handle PASS, core_snapshot unchanged (dom
  `afd8f0618564a522`, scene `4ca1509b333d7406`, sem
  `efd68a939062bed7`).
- `make v8-judge` ALL V0 PASS; `make page-click-test` exit 0;
  `make form-input-test` ALL PASS;
  `make pointer-selection-test` RESULT all checks passed;
  `make citations` PASS (1494).
- `python3 judges/regression_gate.py --help` exit 0;
  `--self-test` PASS.
- `python3 judges/wpt_runner.py --hokka-only --suite url`:
  912/915 (99.7%, wpt_commit 7901dcf) — identical baseline;
  3 pre-existing FAILs, 0 crashed/timed-out.

Raw logs: raw/judges-batch44-red.log, raw/judges-batch44-green.log,
raw/judges-batch44-multidoc.log, raw/judges-batch44-citations.log,
raw/judges-batch44-pageclick.log, raw/judges-batch44-forminput.log,
raw/judges-batch44-pointersel.log, raw/judges-batch44-v8judge.log,
raw/judges-batch44-rg.log, raw/judges-batch44-rg-help.log,
raw/judges-batch44-wpt.log, raw/judges-batch44-wpt.json,
raw/judges-batch44-wpt.html.
#206 stays OPEN: the variable-document record stage (doc_id
records in shared arrays for iframes/DOMParser) remains; #243
remains blocked on that stage.

### Batch 45 — trampoline counters resolve in the named document

- New ops 38-40 on `hokka_doc_state_op` answer the named
  document's live `pending_intent` (raw armed kind peeked without
  consuming — 0 = nothing queued, NOT the op-31 derivation),
  `next_lis_id` and `next_frame_id` (plain per-engine counters;
  the routed mints tag chrome's). `dom_reset` restamps all three
  to 0/1/1 (closed document answers 0/1/1); ops 0-37 keep exact
  pinned semantics. No new legacy read export exists for any of
  the three (batch-19 ops 30-32 queue/consume/arg; batch-14 frame
  ops 5/6 read orphans/default-runs), so nothing changes
  semantics. No `__hk_*` prim exposes it (#19).
  Judge: `trampoline_counters_route_doc_test` (both documents
  stand at 0/1/1 after load; routed registration/begin advance
  only the named counter by exactly 1 and mint the pre-read id,
  tagged for chrome; armed intent peeks without disarming and
  falls to idle only after the consuming step; removal/end never
  rewind; legacy selection-bound writes advance the selected
  document only; routed resets restamp 0/1/1 with bytes clipping
  to 0; unknown doc/op answer 0 and mutate nothing; batch-19
  step ops, batch-14 frame counters and batch-43 dirty flags
  re-pinned), all prior route judges PASS (31 RESULT PASS legs),
  two_docs PASS (200 cycles growth 0 KiB), v8_forged_handle PASS,
  core_snapshot unchanged (dom `afd8f0618564a522`, scene
  `4ca1509b333d7406`, sem `efd68a939062bed7`).
- `make v8-judge` ALL V0 PASS; `make page-click-test` exit 0;
  `make form-input-test` ALL PASS;
  `make pointer-selection-test` RESULT all checks passed;
  `make citations` PASS (1501).
- `python3 judges/regression_gate.py --help` exit 0;
  `--self-test` PASS.
- `python3 judges/wpt_runner.py --hokka-only --suite url`:
  912/915 (99.7%, wpt_commit 7901dcf) — identical baseline;
  3 pre-existing FAILs, 0 crashed/timed-out.

Raw logs: raw/judges-batch45-red.log, raw/judges-batch45-green.log,
raw/judges-batch45-multidoc.log, raw/judges-batch45-citations.log,
raw/judges-batch45-pageclick.log, raw/judges-batch45-forminput.log,
raw/judges-batch45-pointersel.log, raw/judges-batch45-v8judge.log,
raw/judges-batch45-rg.log, raw/judges-batch45-rg-help.log,
raw/judges-batch45-wpt.log, raw/judges-batch45-wpt.json,
raw/judges-batch45-wpt.html.
#206 stays OPEN: the variable-document record stage (doc_id
records in shared arrays for iframes/DOMParser) remains; #243
remains blocked on that stage.

### Batch 46 — dispatch counters resolve in the named document

- New ops 41/42 on `hokka_doc_state_op` answer the named
  document's live `orphan_frames` (protocol-error polls: a buried
  next/end poll increments it by 1 in the owning engine) and
  `default_runs` (completed default actions: a normal
  non-canceled end increments it by 1; `core/dispatch.goose`).
  Batch 14 routed them only through the frame-tagged
  `hokka_dispatch_frame_op` (ops 5/6 — frame 0 reads the
  SELECTED engine, any other id routes by its top-bit tag alone)
  or the selection-bound legacy reads, so a host composing both
  documents under one selection needed a live frame id (or a
  selection switch) to name a document's counters; with no
  dispatch in flight there is no token at all. `dom_reset`
  restamps both to 0/0 (closed document answers 0/0); ops 0-40
  keep exact pinned semantics. No `__hk_*` prim exposes it (#19,
  grep-verified in `host/js_prims.c`: 0 hits).
  Judge: `dispatch_counters_route_doc_test` (both documents stand
  at 0/0 after load; a routed end advances only the named
  document's default-runs by exactly 1, mirror image; a canceled
  end advances neither; a buried next-poll and a buried end-poll
  advance only the owning document's orphans by exactly 1 from
  either selection and leave both frames live; repeated reads
  never write; legacy selection-bound ends advance the selected
  document only and the legacy reads agree under their own
  selection; routed resets restamp 0/0 with bytes clipping to 0;
  unknown doc/op answer 0 and mutate nothing; batch-14 frame ops
  4/5/6, batch-43 dirty flags and batch-45 trampoline counters
  re-pinned), all prior route judges PASS (32 RESULT PASS legs),
  two_docs PASS (200 cycles growth 0 KiB), v8_forged_handle PASS,
  core_snapshot unchanged (dom `afd8f0618564a522`, scene
  `4ca1509b333d7406`, sem `efd68a939062bed7`).
- `make v8-judge` ALL V0 PASS; `make page-click-test` exit 0;
  `make form-input-test` ALL PASS;
  `make pointer-selection-test` RESULT all checks passed;
  `make citations` PASS (1508).
- `python3 judges/regression_gate.py --help` exit 0;
  `--self-test` PASS.
- `python3 judges/wpt_runner.py --hokka-only --suite url`:
  912/915 (99.7%, wpt_commit 7901dcf) — identical baseline;
  3 pre-existing FAILs, 0 crashed/timed-out.

Raw logs: raw/judges-batch46-red.log, raw/judges-batch46-build.log,
raw/judges-batch46-green.log, raw/judges-batch46-multidoc.log,
raw/judges-batch46-citations.log, raw/judges-batch46-pageclick.log,
raw/judges-batch46-forminput.log, raw/judges-batch46-pointersel.log,
raw/judges-batch46-v8judge.log, raw/judges-batch46-rg.log,
raw/judges-batch46-rg-help.log, raw/judges-batch46-wpt.log,
raw/judges-batch46-wpt.json, raw/judges-batch46-wpt.html.
#206 stays OPEN: the variable-document record stage (doc_id
records in shared arrays for iframes/DOMParser) remains; #243
remains blocked on that stage.

### Batch 47 — collection counts resolve in the named document

- New ops 43/44/45 on `hokka_doc_state_op` answer the named
  document's live `listeners.len` (registers ever pushed;
  `listener_remove` tombstones, so removed listeners still count
  and the length is monotonic between resets), `tabs.len`
  (dense 1-based lifecycle mints) and `frames.len` (in-flight
  dispatch depth, 0 at rest; `core/types.goose`,
  `core/dispatch.goose`, `core/lifecycle.goose`). Until these ops
  none of the three had a named-document read — only the minted
  ids and the selection-bound `hokka_dispatch_depth` / batch-14
  frame-op 0 pair; probing tabs past their end answers the same
  fallback whatever the document. All three reads are pure.
  Unlike the batch-45/46 counters, `dom_reset` restamps
  listeners/frames to 0 (it clears those arrays) but never
  touches tabs (host lifecycle state outlives documents; a
  closed document still reports its tab count); ops 0-42 keep
  exact pinned semantics. No `__hk_*` prim exposes it (#19,
  grep-verified in `host/js_prims.c`: 0 hits).
  Judge: `collection_counts_route_doc_test` (both documents stand
  at listeners=1/tabs=0/frames=0 after load; routed adds/mints
  advance only the named document's count by exactly 1, mirror
  image; a remove tombstones — count stands, second remove
  answers 0; nested begins stack depth in the target's engine,
  a buried poll moves no depth, `abort_to(0)` under the other
  selection unwinds only the selected engine; repeated reads
  never write; legacy selection-bound adds/mints advance the
  selected document only; routed resets restamp listeners/frames
  to 0 while tabs stand and bytes clip to 0, reloads
  re-register from the fresh stamp; unknown doc/op answer 0 and
  mutate nothing; batch-14 frame op 0, batch-45/46 counters
  re-pinned), all prior route judges PASS (33 RESULT PASS legs),
  two_docs PASS (200 cycles growth 0 KiB), v8_forged_handle PASS,
  core_snapshot unchanged (dom `afd8f0618564a522`, scene
  `4ca1509b333d7406`, sem `efd68a939062bed7`).
- `make v8-judge` ALL V0 PASS; `make page-click-test` exit 0;
  `make form-input-test` ALL PASS;
  `make pointer-selection-test` RESULT all checks passed;
  `make citations` PASS (1514).
- `python3 judges/regression_gate.py --help` exit 0;
  `--self-test` PASS.
- `python3 judges/wpt_runner.py --hokka-only --suite url`:
  912/915 (99.7%, wpt_commit 7901dcf) — identical baseline;
  3 pre-existing FAILs, 0 crashed/timed-out.

Raw logs: raw/judges-batch47-red.log, raw/judges-batch47-build.log,
raw/judges-batch47-green.log, raw/judges-batch47-multidoc.log,
raw/judges-batch47-citations.log, raw/judges-batch47-pageclick.log,
raw/judges-batch47-forminput.log, raw/judges-batch47-pointersel.log,
raw/judges-batch47-v8judge.log, raw/judges-batch47-rg.log,
raw/judges-batch47-rg-help.log, raw/judges-batch47-wpt.log,
raw/judges-batch47-wpt.json, raw/judges-batch47-wpt.html.
#206 stays OPEN: the variable-document record stage (doc_id
records in shared arrays for iframes/DOMParser) remains; #243
remains blocked on that stage.

### Batch 48 — storage lengths resolve in the named document

- New ops 46-56 on `hokka_doc_state_op` answer the named
  document's remaining live storage lengths: `attrs.len`
  (records ever pushed; `set_attr` extends a tail-owning range or
  relocates it, `remove_attr` relocates survivors — monotonic
  between resets), `slots.len` (generational mints), `text_buf.len`
  (append-only arena; layout may reclaim a trailing slice),
  `css_buf.len` (append-only stylesheet arena), `free_slots.len`
  (slots awaiting reuse), `dispatch_path.len` (frozen ancestors;
  0 at rest), `doctypes.len`, `css_layers.len` (re-cleared and
  re-interned by every style recompute),
  `css_var_names.len`/`css_var_vals.len` (lockstep rows),
  `atom_spans.len` (52 seeds + newly interned names)
  (`core/types.goose`, `core/dom.goose`, `core/css.goose`,
  `core/dispatch.goose`, `core/html_dom.goose`). Until these ops
  none of the eleven had a named-document read — ledger bytes fuse
  attrs/slots/text into one figure, path length was frame depth in
  another unit, and layers/vars/atoms/doctypes were observable
  nowhere else. All eleven reads are pure. `dom_reset` restamps
  nine of them to 0 but never the css-var rows (cleared only
  inside `css_compute_styles`), so a closed document keeps
  reporting its last cascade (pinned, not repaired); ops 0-45
  keep exact pinned semantics. No `__hk_*` prim exposes it (#19,
  grep-verified in `host/js_prims.c`: 0 hits).
  Judge: `storage_lengths_route_doc_test` (load stamps per
  document; listener/tab pins move no length; routed set_attr
  tail +1 / same-name +0 records, page relocation +2 (1 copy +
  1 new), atoms pinned (lookup never interns); routed set_text
  text_buf +len with fresh slot +1 (unlink-without-free);
  destroy frees +1, create reuses then mints; dispatch path
  doubles on nesting, pops on end, buried polls move nothing;
  css_add and routed css-add +sheet+1newline in the named
  document only; recomputes re-intern layers/vars; resets restamp
  nine lengths to 0 with css-var rows standing stale, reloads
  re-seed atoms >=52; unknown doc/op answer 0 mutating nothing;
  batch-47 counts re-pinned), all prior route judges PASS
  (34 RESULT PASS legs), two_docs PASS (200 cycles growth 0 KiB),
  v8_forged_handle PASS, core_snapshot unchanged (dom
  `afd8f0618564a522`, scene `4ca1509b333d7406`, sem
  `efd68a939062bed7`).
- `make v8-judge` ALL V0 PASS; `make page-click-test` exit 0;
  `make form-input-test` ALL PASS;
  `make pointer-selection-test` RESULT all checks passed;
  `make citations` PASS (1520).
- `python3 judges/regression_gate.py --help` exit 0;
  `--self-test` PASS.
- `python3 judges/wpt_runner.py --hokka-only --suite url`:
  912/915 (99.7%, wpt_commit 7901dcf) — identical baseline;
  3 pre-existing FAILs, 0 crashed/timed-out.

Raw logs: raw/judges-batch48-red.log, raw/judges-batch48-build.log,
raw/judges-batch48-green.log, raw/judges-batch48-multidoc.log,
raw/judges-batch48-citations.log, raw/judges-batch48-pageclick.log,
raw/judges-batch48-forminput.log, raw/judges-batch48-pointersel.log,
raw/judges-batch48-v8judge.log, raw/judges-batch48-rg.log,
raw/judges-batch48-rg-help.log, raw/judges-batch48-wpt.log,
raw/judges-batch48-wpt.json, raw/judges-batch48-wpt.html.
#206 stays OPEN: the variable-document record stage (doc_id
records in shared arrays for iframes/DOMParser) remains; #243
remains blocked on that stage.

Batch 49 (this commit, bases `ebe6baf`/`628f23a`): ops 57-67 on
`hokka_doc_state_op` answer the named document's second-tier storage
lengths — `grid_text.len` (grid track-list/area-name arena; appended
per applied grid declaration, restamped by `dom_reset` and every
style recompute), `css_var_start.len`/`css_var_end.len` (one window
row per node per recompute; never cleared by `dom_reset`),
`script_flags.len` (one module-bit byte per recorded script, lockstep
with `scripts`), `sem_text.len` (Semantic IR name arena; PURE — never
calls `ensure_semantic`, unlike op 8, so a freshly loaded document
still answers 0 until a semantic consumer builds it),
`sel_rects.len` (selection highlight rectangles, 0 at rest),
`atom_bytes.len` (52 seed bytes plus per-new-name appends),
`atom_buckets.len` (power-of-two atom hash table, seeded at 128),
`layout_text_base`/`layout_text_end` (layout text-reclaim stamps;
restamped by every layout, never by reset) and `base_atom_bytes`
(post-seed custom-atom baseline; never restamped by reset). Until
these ops none of the nine had a named-document read: ledger bytes
fuse grid/semantic text into one figure, script flags and selection
rects were readable only under their own selection, and the rest were
observable nowhere else. All eleven reads are pure; ops 0-56 keep
exact semantics. `dom_reset` restamps six to 0 (grid/flags/sem/sel/
atom_bytes/buckets) but never the css-var windows, the layout stamps
or `base_atom_bytes`, so a closed document keeps reporting those last
values (stale by construction, pinned). No `__hk_*` prim exposes it
(#19, grep-verified host/js_prims.c: 0). New judge
`judges/multidoc/secondary_lengths_route_doc_test.c` (RED
`628f23a`: 10 FAIL legs, exit 1; GREEN after the fix): disjoint grid/
script fixtures per document, windows==nodes after load and after
routed recomputes, flags=2 (module,classic)/1 (classic) with the
batch-16 op-28 and legacy `hokka_script_is_module` reads agreeing,
sem_text 0 fresh then >0 after op 8, selection rects grow/clear under
their own selection and read back from the other, resets restamp six
with windows/layout/base standing stale, reloads re-parse fresh,
unknown doc/op answer 0 mutating nothing, batch-48 lengths and
batch-47 counts re-pinned.

Verified (Linux, bases ebe6baf/628f23a): RED pre-fix RESULT FAIL
exit 1 (10 legs); `secondary_lengths_route_doc` RESULT PASS;
`make multidoc-test` PASS (35 RESULT PASS legs, two_docs 200 cycles
growth 0 KiB, v8_forged_handle PASS, core_snapshot unchanged dom
`afd8f0618564a522` scene `4ca1509b333d7406` sem `efd68a939062bed7`);
`make v8-judge` ALL V0 PASS; `make page-click-test` exit 0;
`make form-input-test` ALL PASS; `make pointer-selection-test` all
checks passed; `make citations` PASS (1525);
`regression_gate --help` exit 0 + `--self-test` PASS; WPT url 912/915
identical baseline (7901dcf), 0 crashed/timed-out. Evidence:
docs/evidence/issue-206/raw/judges-batch49*.log. #206 stays OPEN:
the variable-document record stage remains; #243 blocked on it.
Not pushed to main.

Raw logs: raw/judges-batch49-red.log, raw/judges-batch49-build.log,
raw/judges-batch49-green.log, raw/judges-batch49-multidoc.log,
raw/judges-batch49-citations.log, raw/judges-batch49-pageclick.log,
raw/judges-batch49-forminput.log, raw/judges-batch49-pointersel.log,
raw/judges-batch49-v8judge.log, raw/judges-batch49-rg.log,
raw/judges-batch49-rg-help.log, raw/judges-batch49-wpt.log,
raw/judges-batch49-wpt.json, raw/judges-batch49-wpt.html.

Batch 50 (this commit, bases `5909ec2`/`f2d4dc7`): ops 68-78 on
`hokka_doc_state_op` answer the named document's transient/third-tier
scratch — `scene_z.len` (stacking z side table, lockstep with `scene`
during layout, cleared at every layout's end), `line_items.len`
(atomic line-box items, cleared at every layout's end),
`has_line_baseline` (0/1) and `line_baseline_y` in milli-px (the
op-27 convention; restamped (0,0) at every layout's end, never by
reset), `var_sub_buf.len` (var()-substitution scratch, left holding
the last substituted declaration; never cleared by reset),
`out_buf.len` (shared result buffer; restamped to 0 by reset),
`stress_buf.len` (judged-memory stress allocation; never touched by
reset), `decoded_html.len` (non-UTF-8 decode copy, 0 when borrowed;
written before reset inside `html_parse`), `pending_arg` (PURE
companion of op 38: `step_next` disarms the kind but never clears
the arg, so a consumed intent's arg stands; restamped to 0 by
reset), `tree_depth` (recursion guard, 0 at rest) and `doc_root`
(dense document-node index, NONE_U32 when no document stands;
restamped by reset). Until these ops none of the eleven had a
named-document read. All eleven reads are pure; ops 0-67 keep exact
semantics. `dom_reset` restamps three to 0 (out_buf/pending_arg/
doc_root) but never scene_z/line_items/baseline/var_sub/stress/
decoded/tree_depth, so a closed document keeps reporting those last
values (stale by construction, pinned). No `__hk_*` prim exposes it
(#19, grep-verified host/js_prims.c: 0). New judge
`judges/multidoc/transient_route_doc_test.c` (RED `f2d4dc7`: 24 FAIL
legs, exit 1; GREEN after the fix): layout-transient rests after
loads/recomputes, exact out_buf fills for title/button text from
either selection, pending-arg peek/stand semantics with op-32 and
legacy agreement, exact stress alloc/clear per document, latin-1
decode copy vs borrowed UTF-8, resets restamping three with the
rest standing stale, reloads re-parsing fresh (stress surviving),
unknown doc/op answering 0 mutating nothing, batch-45/47/49 reads
re-pinned at their exact observed roster (intent IDLE, grid 0 on
the no-grid fixture).

Verified (Linux, bases 5909ec2/f2d4dc7): RED pre-fix RESULT FAIL
exit 1 (24 legs); `transient_route_doc` RESULT PASS;
`make multidoc-test` PASS (36 RESULT PASS legs, two_docs 200 cycles
growth 0 KiB, v8_forged_handle PASS, core_snapshot unchanged dom
`afd8f0618564a522` scene `4ca1509b333d7406` sem `efd68a939062bed7`);
`make v8-judge` ALL V0 PASS; `make page-click-test` exit 0;
`make form-input-test` ALL PASS; `make pointer-selection-test` all
checks passed; `make citations` PASS (1531);
`regression_gate --help` exit 0 + `--self-test` PASS; WPT url 912/915
identical baseline (7901dcf), 0 crashed/timed-out. Evidence:
docs/evidence/issue-206/raw/judges-batch50*.log. #206 stays OPEN:
the variable-document record stage remains; #243 blocked on it.
Not pushed to main.

Raw logs: raw/judges-batch50-red.log, raw/judges-batch50-build.log,
raw/judges-batch50-green.log, raw/judges-batch50-multidoc.log,
raw/judges-batch50-citations.log, raw/judges-batch50-pageclick.log,
raw/judges-batch50-forminput.log, raw/judges-batch50-pointersel.log,
raw/judges-batch50-v8judge.log, raw/judges-batch50-rg.log,
raw/judges-batch50-rg-help.log, raw/judges-batch50-wpt.log,
raw/judges-batch50-wpt.json, raw/judges-batch50-wpt.html,
raw/judges-batch50-jsprims-grep.log.

Batch 51 (this commit, bases `cfb6a64`/`283b4f8`): ops 79-88 on
`hokka_doc_state_op` answer the named document's DocMeta
offset/length stamps — `doc_meta.title_off`/`title_len` (first
`<title>` text range in `text_buf`), `lang_off`/`lang_len`
(`<html lang>`), `desc_off`/`desc_len` (`<meta name=description
content>`), `canonical_off`/`canonical_len` (`<link
rel=canonical href>`) and `robots_off`/`robots_len` (`<meta
name=robots content>`), the last four pairs stamped by
`record_element_meta` on every parse. Batches 36/37 already
routed the SLICES (text ops 0/21-24, charset text op 25), but
the live off/len PAIRS were observable nowhere else: `text_buf`
offsets are arena-internal (batch 48 answers only its total
length), so a host composing page+chrome under one selection
could read either document's meta text yet never learn where it
stands in that document's arena. All ten reads are pure; ops
0-78 keep exact semantics. `dom_reset` restamps all ten to 0
(`DocMeta { .. }`), so a closed document answers 0 ten times
over and reloads re-stamp fresh live ranges. No `__hk_*` prim
exposes it (#19, grep-verified host/js_prims.c: 0). New judge
`judges/multidoc/doc_meta_stamps_route_doc_test.c` (RED
`283b4f8`: 8 FAIL legs, exit 1; GREEN after the fix): exact
lengths (16/5/16/25/12 page, 18/5/23/27/0 chrome with unstamped
robots at (0,0)), every range live inside its own arena
(off+len <= op-48 text_buf length), text-op slices byte-agreeing
as oracle, parse-order offset monotonicity, recomputes moving
no stamp, resets restamping all ten in the named document only,
reloads re-stamping fresh, unknown doc/op answering 0 mutating
nothing, batch-16/36/37/48/49/50 reads re-pinned.

Verified (Linux, bases cfb6a64/283b4f8): RED pre-fix RESULT FAIL
exit 1 (8 legs); `doc_meta_stamps_route_doc` RESULT PASS;
`make multidoc-test` PASS (37 RESULT PASS legs, two_docs 200
cycles growth 0 KiB, v8_forged_handle PASS, core_snapshot
unchanged dom `afd8f0618564a522` scene `4ca1509b333d7406` sem
`efd68a939062bed7`); `make v8-judge` ALL V0 PASS (10/10);
`make page-click-test` exit 0; `make form-input-test` ALL PASS;
`make pointer-selection-test` all checks passed; `make
citations` PASS (1537); `regression_gate --help` exit 0 +
`--self-test` PASS; WPT url (--hokka-only) 912/915 identical to
batch-50 baseline (7901dcf; suites differ only in
`hokka_duration_ms`), 0 crashed/timed-out; full
`regression_gate --wpt-baseline batch50 --wpt-candidate
batch51`: wpt_regression_gate PASS, overall FAIL only on
pre-existing m2_net denial-case failures that reproduce
identically on the clean batch-50 base (raw/
judges-batch51-m2net.log) — unrelated to this change; the
batch-50 precedent recorded the self-test line only. Evidence:
docs/evidence/issue-206/raw/judges-batch51*.log. #206 stays
OPEN: the variable-document record stage remains; #243 blocked
on it. Not pushed to main.

Raw logs: raw/judges-batch51-red.log, raw/judges-batch51-build.log,
raw/judges-batch51-multidoc.log, raw/judges-batch51-citations.log,
raw/judges-batch51-page-click.log, raw/judges-batch51-form-input.log,
raw/judges-batch51-pointer-selection.log, raw/judges-batch51-v8judge.log,
raw/judges-batch51-rg.log, raw/judges-batch51-rg-help.log,
raw/judges-batch51-m2net.log, raw/judges-batch51-wpt.log,
raw/judges-batch51-wpt.json, raw/judges-batch51-wpt.html,
raw/judges-batch51-jsprims-grep.log.

Batch 52 (this commit, bases `d785980`/`d01d5a1`): ops 89-94 on
`hokka_doc_state_op` answer the named document's raw dense-index
residue and identity words — `hover_dense` (raw hovered-node
index read by the `:hover` walk; the batch-39 handle form
re-resolves it), `focus_dense` (raw focused-control index; the
batch-40 handle form gates on live+editable), `canvas_bg_node`
(raw canvas-origin index; the batch-38 handle form answers 0 for
none-propagated and for a destroyed origin whose slot was reused),
`viewport_h` milli-px (the RAW stamp; the batch-29 pair answers
the 700.0 fallback for non-positive raw values, and the field's
own type default is 700.0), `doc_tag` (the handle-tag word) and
`doc_id` (stamped on every SceneItem/SemanticNode). All six reads
are pure; ops 0-88 keep exact semantics. `dom_reset` restamps the
three dense fields to NONE_U32 but never touches the identity
words or the raw height, so a closed document keeps answering
those. With this batch every `Engine` field (core/types.goose)
has a named-document read. No `__hk_*` prim exposes it (#19,
grep-verified host/js_prims.c: 0). New judge
`judges/multidoc/doc_residue_route_doc_test.c` (RED `d01d5a1`:
15 FAIL legs, exit 1; GREEN after the fix): raw dense fields
equal handle-form slot words, destroyed-focus/canvas
residue-vs-handle divergence (probe-pinned), raw height 700000
standing / 1200000 routed, identity words (0,0)/(CHROME_TAG,1)
with generation-tagged handle top words, resets restamping the
three dense fields to NONE_U32 in the named document only,
unknown doc/op answering 0 mutating nothing, batch-
16/38/39/40/48/51 reads re-pinned.

Verified (Linux, bases d785980/d01d5a1): RED pre-fix RESULT FAIL
exit 1 (15 legs); `doc_residue_route_doc` RESULT PASS;
`make multidoc-test` PASS (38 RESULT PASS legs, two_docs 200
cycles growth 0 KiB, v8_forged_handle PASS, core_snapshot
unchanged dom `afd8f0618564a522` scene `4ca1509b333d7406` sem
`efd68a939062bed7`); `make v8-judge` ALL V0 PASS (10/10);
`make page-click-test` exit 0; `make form-input-test` ALL PASS;
`make pointer-selection-test` all checks passed; `make
citations` PASS (1543); `regression_gate --help` exit 0 +
`--self-test` PASS; WPT url (--hokka-only) 912/915 identical to
batch-51 baseline (suites differ only in `hokka_duration_ms`),
0 crashed/timed-out; full `regression_gate`: wpt_regression_gate
PASS, overall FAIL only on the pre-existing m2_net denial-case
failure documented since batch 51 — unrelated to this change.
Evidence: docs/evidence/issue-206/raw/judges-batch52*.log.
#206 stays OPEN: the variable-document record stage remains;
#243 blocked on it. Not pushed to main.

Raw logs: raw/judges-batch52-red.log,
raw/judges-batch52-build.log, raw/judges-batch52-multidoc.log,
raw/judges-batch52-citations.log, raw/judges-batch52-misc.log,
raw/judges-batch52-v8judge.log, raw/judges-batch52-rg.log,
raw/judges-batch52-rg-help.log, raw/judges-batch52-wpt.log,
raw/judges-batch52-wpt.json, raw/judges-batch52-wpt.html,
raw/judges-batch52-jsprims-grep.log.

Batch 53 (this commit, bases `c63250f`/`ce760ff`): ops 95-100 on
`hokka_doc_state_op` answer the named document's listener
RECORDS (`Listener` in `eng.listeners`, core/types.goose),
keyed by the record index in arg1 (the batch-16 op-28
script-flags precedent) — op 95 the plain per-engine `id`
(chrome stores plain ids and tags only on the way out, the
batch-13 idiom), op 96 the raw `slot_id`, op 97 the event-kind
word handed to `listener_add`, op 98 `capture`, op 99 `once`,
op 100 the `removed` tombstone. Batch 52 closed the named-
document reads of the `Engine` scalar fields but the records
themselves still had NO read in either document (batch 47
routed only the count, op 43; batch 45 the next-id counter,
op 39), so a host composing page+chrome under one selection
could not audit registrations without dispatching. All six
reads are pure; out-of-range indices (including the at-length
index of a closed document) answer 0 for every field; ops 0-94
keep exact semantics. `dom_reset` clears `eng.listeners` (and
restamps `next_lis_id` to 1), so a closed document answers 0
six times over and reloads re-mint ids from 1 in that document
only. No `__hk_*` prim exposes it (#19, grep-verified
host/js_prims.c: 0). New judge
`judges/multidoc/listener_record_route_doc_test.c` (RED
`ce760ff`: 11 FAIL legs, exit 1; GREEN after the fix): record 0
of each document named (plain id, slot, kind, bubble, live),
capture+once record 1 with PLAIN chrome id 2, routed adds
landing per-document from the opposite selection, tombstone
readable after remove (op 100=1, count stands), destroyed
target keeping its raw slot word (op 96), resets clearing the
named document only with ids re-minting from 1, unknown
doc/op/index answering 0 mutating nothing, batch-16/39/43
reads re-pinned.

Verified (Linux, bases c63250f/ce760ff): RED pre-fix RESULT
FAIL exit 1 (11 legs); `listener_record_route_doc` RESULT PASS;
`make multidoc-test` PASS (39 RESULT PASS legs, two_docs 200
cycles growth 0 KiB on both documents, v8_forged_handle PASS,
core_snapshot unchanged dom `afd8f0618564a522` scene
`4ca1509b333d7406` sem `efd68a939062bed7`); `make v8-judge` ALL
V0 PASS (10/10); `make page-click-test` exit 0; `make
form-input-test` exit 0; `make pointer-selection-test` exit 0;
`make citations` PASS (1549); `regression_gate --help` exit 0 +
`--self-test` PASS; WPT url (--hokka-only) 912/915 identical to
batch-52 baseline (suites differ only in `hokka_duration_ms`),
0 crashed/timed-out. Full `regression_gate` not re-run this
batch (the pre-existing m2_net denial-case failure documented
since batch 51 is unrelated; wpt_regression_gate was PASS at
batch 52).
Evidence: docs/evidence/issue-206/raw/judges-batch53*.log.
#206 stays OPEN: the variable-document record stage remains;
#243 blocked on it. Not pushed to main.

Raw logs: raw/judges-batch53-red.log,
raw/judges-batch53-multidoc.log,
raw/judges-batch53-citations.log,
raw/judges-batch53-v8judge.log, raw/judges-batch53-misc.log,
raw/judges-batch53-rg-help.log, raw/judges-batch53-rg-selftest.log,
raw/judges-batch53-wpt.log, raw/judges-batch53-wpt.json,
raw/judges-batch53-wpt.html, raw/judges-batch53-jsprims-grep.log.

Batch 54 (this commit, bases `fe5018c`/`68dce52`+`fa336a1`): ops
101-111 on `hokka_doc_state_op` answer the named document's
dispatch frame RECORDS (`DispatchFrame` in `eng.frames`,
core/types.goose), keyed by the record index in arg1 (the
batch-16 op-28 / batch-53 precedent) — op 101 the plain
per-engine `frame_id` (chrome stores plain ids and tags only on
the way out, the batch-53 idiom), op 102 the event-kind word
handed to `dispatch_begin`, op 103 the raw `target` slot word,
op 104 `path_start`, op 105 `path_len`, op 106 `path_idx`,
op 107 `phase` (1 capture / 2 target / 3 bubble), op 108
`lis_cursor`, op 109 `lis_limit` (the begin-time listener
snapshot), op 110 `stopped` and op 111 `canceled`. Batch 53
closed the named-document reads of the `Listener` records but
the frame fields behind them still had NO named-document read:
batch 47 routed only the frame count (op 45), batch 45 the
next-frame-id counter (op 40), and the batch-14 frame_op
multiplex answers depth, counters and the mutating teardown
ops — never the stored field words — while probing by
`dispatch_next` itself advances `path_idx`/`phase`/`lis_cursor`,
so a host composing page+chrome under one selection could not
audit either document's in-flight dispatches without disturbing
them. All eleven reads are pure (a read never counts as an
orphan poll); out-of-range indices (including the at-length
index of a closed document) answer 0 for every field; ops
0-100 keep exact semantics. `dom_reset` clears `eng.frames`
(and restamps `next_frame_id` to 1), so a closed document
answers 0 eleven times over and reloads re-mint frame ids from
1 in that document only. No `__hk_*` prim exposes it (#19,
grep-verified host/js_prims.c: 0). New judge
`judges/multidoc/frame_record_route_doc_test.c` (RED `68dce52`:
9 FAIL legs, exit 1; leg 2 amended in `fa336a1` to pin the
probe-observed `dispatch_next` cursor walk — one next() on the
deep-target frame exhausts without delivering the bubble
listener (committed walk behaviour, delivery pinned by
dispatch_route_doc) and moves `lis_cursor` 0->1 / phase into the
exhausted walk, RED log regenerated against the amended judge;
GREEN after the fix): record 0 of each document named (plain
id, kind, target slot, frozen slice, capture start), next-advance
moving only the named document's cursor fields, stop/cancel
stamps readable, nested record 1 with `path_start` past record
0's slice, ends popping cleanly per document, pure-read control
(including orphan counters), resets clearing the named document
only with ids re-minting from 1, unknown doc/op/index answering
0 mutating nothing, batch-16/40/45 reads re-pinned.

Verified (Linux, bases fe5018c/68dce52+fa336a1): RED pre-fix
RESULT FAIL exit 1 (9 legs); `frame_record_route_doc` RESULT
PASS; `make multidoc-test` PASS (40 RESULT PASS legs, two_docs
200 cycles growth 0 KiB, v8_forged_handle PASS, core_snapshot
unchanged dom `afd8f0618564a522` scene `4ca1509b333d7406` sem
`efd68a939062bed7`); `make v8-judge` ALL V0 PASS (10/10; run
with `CARGO_TARGET_DIR` pinned to this worktree's target dir —
the shared default resolves this worktree's `host/v8-host`
manifest against the primary tree's `build/`); `make
page-click-test` exit 0; `make form-input-test` ALL PASS;
`make pointer-selection-test` all checks passed; `make
citations` PASS (1555); `regression_gate --help` exit 0 +
`--self-test` PASS; WPT url (--hokka-only) 912/915 identical to
batch-53 baseline (suites differ only in `hokka_duration_ms`),
0 crashed/timed-out. Full `regression_gate` not re-run this
batch (the pre-existing m2_net denial-case failure documented
since batch 51 is unrelated; wpt_regression_gate was PASS at
batch 52).
Evidence: docs/evidence/issue-206/raw/judges-batch54*.log.
#206 stays OPEN: the variable-document record stage remains;
#243 blocked on it. Not pushed to main.

Raw logs: raw/judges-batch54-red.log,
raw/judges-batch54-multidoc.log,
raw/judges-batch54-citations.log,
raw/judges-batch54-v8judge.log, raw/judges-batch54-misc.log,
raw/judges-batch54-rg-help.log, raw/judges-batch54-rg-selftest.log,
raw/judges-batch54-wpt.log, raw/judges-batch54-wpt.json,
raw/judges-batch54-wpt.html, raw/judges-batch54-jsprims-grep.log,
raw/judges-batch54-frame.log.

## Batch 55 — decoded-image records resolve in named document

Ops 112-118 on `hokka_doc_state_op`, keyed by the record index in
`arg1`: op 112 `images[arg1].img_id` (the full u32 host id the
batch-28 full-dims stamp carries), ops 113/114 `nat_w`/`nat_h`,
ops 115/116 `dec_w`/`dec_h`, op 117 `failed`, op 118 the raw
`dom_dense` (the owning `<img>` dense index stamped at parse; a
CSS background record reads NONE_U32 — the batch-52 raw-residue
idiom). Batch 48 routed only the image count (op 5) and the
batch-16 text multiplex the `src` slice (text op 6), so the
decode stamp was observable only after a mutating
`recompute_and_layout` — the kind-3 SceneItem carries `img_id` at
the laid-out box, and `failed` / `dom_dense` surfaced nowhere.
All seven reads are pure (never a `scene_dirty` stamp);
out-of-range indices — including the at-length index of a closed
document — answer 0 for every field, op 118 included, so a
closed document answers 0 seven times over rather than NONE_U32;
ops 0-111 keep exact semantics. `dom_reset` clears `eng.images`,
so no record stands after a reset and reloads re-register fresh
zero-stamp records in that document only. No `__hk_*` prim
exposes it (#19, grep-verified host/js_prims.c: 0). New judge
`judges/multidoc/image_record_route_doc_test.c` (RED `6bfa8bc`:
16 FAIL legs, exit 1; GREEN after the fix): records 0/1 of each
document named with indices bound to the src slice and owner
slot, fresh zero-stamp records, a batch-28 full-dims stamp
(img_id 104296, 5000x4500) reading back losslessly in the named
document only, the failed stamp readable, the legacy
`hokka_image_set_meta` restamp tracked exactly, a destroyed
owner keeping its raw stamp fields and `dom_dense`, pure-read
control, resets clearing the named document only with fresh
records on reload, unknown doc/op/index answering 0 mutating
nothing, batch-16/48 reads re-pinned.

Verified (Linux, bases 0a232d4/6bfa8bc): RED pre-fix RESULT
FAIL exit 1 (16 legs); `image_record_route_doc` RESULT PASS;
`make multidoc-test` PASS (41 RESULT PASS legs, two_docs 200
cycles growth 0 KiB, v8_forged_handle PASS, core_snapshot
unchanged dom `afd8f0618564a522` scene `4ca1509b333d7406` sem
`efd68a939062bed7`); `make v8-judge` ALL V0 PASS (10/10);
`make page-click-test` exit 0; `make form-input-test` ALL PASS;
`make pointer-selection-test` all checks passed; `make
citations` PASS (1561); `regression_gate --help` exit 0 +
`--self-test` PASS; WPT url (--hokka-only) 912/915 identical to
batch-54 baseline (suites differ only in `hokka_duration_ms`),
0 crashed/timed-out. Full `regression_gate` not re-run this
batch (the pre-existing m2_net denial-case failure documented
since batch 51 is unrelated; wpt_regression_gate was PASS at
batch 52).
Evidence: docs/evidence/issue-206/raw/judges-batch55*.log.
#206 stays OPEN: the variable-document record stage remains;
#243 blocked on it. Not pushed to main.

Raw logs: raw/judges-batch55-red.log,
raw/judges-batch55-multidoc.log,
raw/judges-batch55-citations.log,
raw/judges-batch55-misc.log,
raw/judges-batch55-rg-help.log,
raw/judges-batch55-wpt.log, raw/judges-batch55-wpt.json,
raw/judges-batch55-wpt.html, raw/judges-batch55-jsprims-grep.log,
raw/judges-batch55-image.log.

## Batch 57 — doctype records resolve in named document

Ops 127-132 on `hokka_doc_state_op`, keyed by the record index in
`arg1`: ops 127/128 `doctypes[arg1].name_start`/`name_len`, ops
129/130 `pub_start`/`pub_len`, ops 131/132 `sys_start`/`sys_len`
(the `text_buf` name/public/system slices stamped contiguously,
in that order, by `create_doctype`, core/html_dom.goose; an
absent id stamps length 0 at the append point). Batch 48 routed
only the doctype count (op 52) and no text op answers a doctype
slice, so a host composing page+chrome under one selection
could not audit either document's parsed `<!DOCTYPE ...>`
declaration without switching selection. All six reads are pure
(never a re-parse, never a `scene_dirty` stamp); out-of-range
indices — including the at-length index of a closed document —
answer 0 for every field, so a closed document answers 0 six
times over; ops 0-126 keep exact semantics. `dom_reset` clears
`eng.doctypes`, so no record stands after a reset and reloads
re-parse fresh records in that document only. No `__hk_*` prim
exposes it (#19, grep-verified host/js_prims.c: 0). New judge
`judges/multidoc/doctype_record_route_doc_test.c` (RED `f3b38bb`:
5 FAIL legs, exit 1; judge amended during GREEN review — the
first dom-dump binding leg expected doctype names in the dom/
html5lib dumps, which render neither (core/semantic.goose walks
skip NODE_DOCTYPE text); replaced by exact stamp pins (page
name@0 len4 pub@4 len25 sys@29 len37; chrome name@0 len3 pub@3
len23 sys@26 len0) plus a title-text binding leg, verified by a
throwaway probe of the stock dumps): record 0 of each document
named with lengths/contiguity bound to the fixture doctypes,
selection independence, pure-read control, resets clearing the
named document only with fresh records on reload, unknown
doc/op/index answering 0 mutating nothing, batch-16/48 reads
re-pinned.

Verified (Linux, bases 948c716/f3b38bb): RED judge pre-fix
RESULT FAIL exit 1 (5 legs); `doctype_record_route_doc` RESULT
PASS; `make multidoc-test` PASS (43 RESULT PASS legs, two_docs
200 cycles growth 0 KiB, v8_forged_handle PASS, core_snapshot
unchanged dom `afd8f0618564a522` scene `4ca1509b333d7406` sem
`efd68a939062bed7`); `make v8-judge` ALL V0 PASS (10/10);
`make page-click-test` exit 0; `make form-input-test` ALL PASS;
`make pointer-selection-test` all checks passed; `make
citations` PASS (1571); `regression_gate --help` exit 0 +
`--self-test` PASS; WPT url (--hokka-only) 912/915 identical to
batch-56 baseline, 0 crashed/timed-out. Full `regression_gate`
not re-run this batch (the pre-existing m2_net denial-case
failure documented since batch 51 is unrelated).
Evidence: docs/evidence/issue-206/raw/judges-batch57*.log.
#206 stays OPEN: the variable-document record stage remains;
#243 blocked on it. Not pushed to main.

Raw logs: raw/judges-batch57-red.log,
raw/judges-batch57-multidoc.log, raw/judges-batch57-v8.log,
raw/judges-batch57-misc.log, raw/judges-batch57-rg-help.log,
raw/judges-batch57-rg-selftest.log, raw/judges-batch57-wpt.log,
raw/judges-batch57-wpt.json, raw/judges-batch57-wpt.html,
raw/judges-batch57-jsprims-grep.log,
raw/judges-batch57-doctype.log.

## Batch 58 — Attr-family records resolve in named document

Ops 133-158 on `hokka_doc_state_op`, keyed by the record index in
`arg1`: four ops per Attr family (`name_off`/`name_len`/
`val_off`/`val_len`) for `ext_css` (133-136), `font_faces`
(137-140), `scripts` (141-144), `css_layers` (145-148),
`css_var_names` (149-152) and `css_var_vals` (153-156), plus two
ops (157 `start`, 158 `len`) for `atom_spans`. Batches 16/47/48
routed only the counts (numeric ops 3/4/6/53/54/55/56) and the
batch-16 text multiplex the ext-css href / font-face / script
slices (text ops 1-5); the numeric stamps and the css-layer /
css-var / atom records had no read at all, so a host composing
page+chrome under one selection could not audit either
document's stylesheet links, font faces, scripts, layer names,
custom-property rows, or atom interning without switching
selection. All twenty-six reads are pure (never a re-parse,
never a `scene_dirty` stamp); out-of-range indices — including
the at-length index of a closed document — answer 0 for every
field; ops 0-132 keep exact semantics. `dom_reset` clears
`ext_css`/`font_faces`/`scripts`/`css_layers` and the atom table
(`atom_spans`/`atom_bytes`, re-seeded by the next parse), so
those records vanish on close and reloads re-parse fresh ones
in that document only; the css-var rows are NOT cleared by
`dom_reset` (cleared only inside the style recompute — the
batch-48 residue idiom), so a closed document keeps reporting
its last cascade rows. No `__hk_*` prim exposes it (#19,
grep-verified host/js_prims.c: 0). New judge
`judges/multidoc/attr_record_route_doc_test.c` (RED `d7cc943`:
11 FAIL legs, exit 1; judge amended during GREEN review — the
first reset legs assumed the atom table also keeps batch-48
residue, but probe-verified `dom_reset` clears it (core/dom.goose)
while css-var rows stand; legs re-pinned to the probe truth):
records 0/1 of each document named with lengths, zero stamps,
font-face contiguity and text-slice (text ops 1-5) binding,
lockstep css-var pair, custom atom 52 tail-stamping its name in
`atom_bytes` (op 56 counts 53 per document), selection
independence, pure reads, resets clearing the named document
only with fresh records on reload (css-var residue pinned,
atoms answering 0 until re-seeded), unknown doc/op/index
answering 0 mutating nothing, batch-16/48 reads re-pinned.

Verified (Linux, bases bf657ab/d7cc943): RED judge pre-fix
RESULT FAIL exit 1 (11 legs); `attr_record_route_doc` RESULT
PASS; `make multidoc-test` PASS (44 RESULT PASS legs, two_docs
200 cycles growth 0 KiB, v8_forged_handle PASS, core_snapshot
unchanged dom `afd8f0618564a522` scene `4ca1509b333d7406` sem
`efd68a939062bed7`); `make v8-judge` ALL V0 PASS (10/10);
`make page-click-test` exit 0; `make form-input-test` ALL PASS;
`make pointer-selection-test` all checks passed; `make
citations` PASS (1576); `regression_gate --help` exit 0 +
`--self-test` PASS; WPT url (--hokka-only) 912/915 identical to
batch-57 baseline, 0 crashed/timed-out. Full `regression_gate`
not re-run this batch (the pre-existing m2_net denial-case
failure documented since batch 51 is unrelated).
Evidence: docs/evidence/issue-206/raw/judges-batch58*.log.
#206 stays OPEN: the variable-document record stage remains;
#243 blocked on it. Not pushed to main.

Raw logs: raw/judges-batch58-red.log,
raw/judges-batch58-multidoc.log, raw/judges-batch58-v8.log,
raw/judges-batch58-misc.log, raw/judges-batch58-citations.log,
raw/judges-batch58-rg-help.log,
raw/judges-batch58-rg-selftest.log, raw/judges-batch58-wpt.log,
raw/judges-batch58-wpt.json, raw/judges-batch58-wpt.html,
raw/judges-batch58-jsprims-grep.log,
raw/judges-batch58-attr.log.

## Batch 59 — plain attrs-pool records resolve in named document

The plain `eng.attrs` pool (every parsed element attribute record)
had no named-document field read: batch 48 routed only the pool
length (op 46) and batch 58 routed the Attr-FAMILY sibling arrays,
but the pool records' numeric stamps and the `ns` / `name_atom`
words had no read at all, so a host composing page+chrome could
not audit either document's attribute arena without switching
selection. New ops 159-164 on `hokka_doc_state_op` answer the
named document's pool records keyed by arg1: four ops for
name_off/name_len/val_off/val_len (slices in `text_buf`), op 163
the `ns` AttrNamespace word (0=None), op 164 the raw `name_atom`
(the tree builder interns every name it stamps, so a parsed
well-known record carries its seed index — `id`=0, `class`=1 —
and the custom record the last atom; the NONE_U32 stamp survives
only on a `set_attr` record minted without one). All reads pure
(never a re-parse); out-of-range indices answer 0 for every
field. `dom_reset` clears `eng.attrs`, so a closed document
answers 0 six times over and reloads re-parse fresh records in
that document only. Ops 0-158 keep exact semantics. No `__hk_*`
prim exposes it (#19, grep-verified host/js_prims.c: 0). Judge
amended during GREEN review: the first legs assumed name-before-
value stamps and a raw NONE_U32 name_atom on well-known records;
a probe verified the tree-builder writer stamps value-then-name
(core/html_dom.goose `tb_set_attr`) and interns every name
(core/tb_state.goose), and the legs were re-pinned to that truth.
New judge wired into multidoc-test.

Verified (Linux, bases 9422e8d/78e11f4): RED judge pre-fix RESULT
FAIL exit 1 (6 legs); attr_pool_record_route_doc RESULT PASS;
make multidoc-test PASS (45 RESULT PASS legs, two_docs 200 cycles
growth 0 KiB, v8_forged_handle PASS, core_snapshot unchanged dom
afd8f0618564a522 scene 4ca1509b333d7406 sem efd68a939062bed7);
make v8-judge ALL V0 PASS (10/10); page-click-test exit 0;
form-input-test ALL PASS; pointer-selection-test all checks
passed; citations 1581 PASS; regression_gate --help exit 0 +
--self-test PASS; WPT url (--hokka-only) 912/915 passed, 3 failed,
0 crashed/timed_out — identical counts to batch 58. Full
regression_gate not re-run (pre-existing m2_net denial failure
since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch59*.log.
#206 stays OPEN (variable-document stage remains). Not pushed to
main.

Raw logs: raw/judges-batch59-red.log,
raw/judges-batch59-multidoc.log, raw/judges-batch59-v8.log,
raw/judges-batch59-misc.log, raw/judges-batch59-citations.log,
raw/judges-batch59-rg-help.log,
raw/judges-batch59-rg-selftest.log, raw/judges-batch59-wpt.log,
raw/judges-batch59-wpt.json, raw/judges-batch59-wpt.html,
raw/judges-batch59-jsprims-grep.log, raw/judges-batch59-attr.log.

## Batch 60 — css_var windows resolve in named document

The per-node custom-property windows (`css_var_start` /
`css_var_end`, one row per dense node) had no named-document
value read: batch 49 routed only the window counts (ops
58/59) and batch 58 routed the lockstep name/value rows the
windows index into (ops 149-156), but which dense node owns
which rows had no read at all, so a host composing
page+chrome could not audit either document's custom-property
assignment without switching selection. New ops 165/166 on
`hokka_doc_state_op` answer the named document's
`css_var_start[arg1]` / `css_var_end[arg1]` keyed by the
dense node index in arg1 (dense-keyed like the batch-58
record families, never handle-keyed; op 165 first row, op
166 one past the last, equal for a node that collected none).
Both reads are pure (never a re-cascade); out-of-range
indices answer 0 for both fields. Residue (probe-verified,
core/dom.goose `dom_reset` + core/css.goose
`css_compute_styles`): neither `dom_reset` nor a fresh parse
touches the windows — only the style recompute clears and
restamps them, and a load recomputes the loaded document
only — so a closed document keeps answering its last cascade
windows exactly (the batch-48/49 residue idiom, ops 58/59
keep the last counts while op 0 answers 0) and reloads
restamp that document only. Ops 0-164 keep exact semantics.
No `__hk_*` prim exposes it (#19, grep-verified
host/js_prims.c: 0). Judge amended during GREEN review: the
first legs assumed monotone window sequences; a probe of the
writer (`css_compute_styles`) verified only element nodes
receive a real `[var_start, names.len)` stamp while
non-element nodes keep 0/0 and empty element windows sit at
the current collection point (page rows read 0/0, 0/0, 0/1,
1/1, 1/1, 0/0, ...), so the legs were re-pinned to
well-formedness + a unique non-empty owner window spanning
[0, 1) with batch-58 row lengths binding it. New judge
wired into multidoc-test.

Verified (Linux, bases dbeda13/6c8d151): RED judge pre-fix
RESULT FAIL exit 1 (4 legs); css_var_window_route_doc RESULT
PASS; make multidoc-test PASS (46 RESULT PASS legs, two_docs
200 cycles growth 0 KiB, v8_forged_handle PASS, core_snapshot
unchanged dom afd8f0618564a522 scene 4ca1509b333d7406 sem
efd68a939062bed7); make v8-judge ALL V0 PASS (10/10);
page-click-test exit 0; form-input-test ALL PASS;
pointer-selection-test all checks passed; citations 1586
PASS; regression_gate --help exit 0 + --self-test PASS +
wpt_regression_gate PASS (59->60 baseline/candidate; full
gate overall FAIL only on the pre-existing m2_net denial
failure since batch 51, unrelated); WPT url (--hokka-only)
912/915 passed, 3 failed, 0 crashed/timed_out — identical
counts to batch 59. Evidence:
docs/evidence/issue-206/raw/judges-batch60*.log.
#206 stays OPEN (variable-document stage remains). Not pushed to
main.

Raw logs: raw/judges-batch60-red.log,
raw/judges-batch60-multidoc.log, raw/judges-batch60-v8.log,
raw/judges-batch60-misc.log, raw/judges-batch60-citations.log,
raw/judges-batch60-rg-help.log,
raw/judges-batch60-rg-selftest.log, raw/judges-batch60-wpt.log,
raw/judges-batch60-wpt.json, raw/judges-batch60-wpt.html,
raw/judges-batch60-jsprims-grep.log, raw/judges-batch60-cssvar.log.

## Batch 61 — dispatch-path values resolve in named document

The frozen dispatch-path arena (`dispatch_path`, slot IDs
stamped target->root by `freeze_path`, core/dispatch.goose) had
no named-document value read: batch 48 routed only the arena
length (op 51) and batch 54 the frame words that index into it
(`path_start`/`path_len`/`target`, ops 104/105/103), but which
ancestors a live dispatch froze, in which order, was observable
nowhere, so a host composing page+chrome could not audit either
document's in-flight propagation slice without switching
selection and re-walking the live tree the frozen copy exists
to survive. New op 167 on `hokka_doc_state_op` answers the
named document's `dispatch_path[arg1]` keyed by the absolute
arena index in arg1 (arena-keyed like the batch-58 record
families, never handle-keyed; a frame's slice is
`[frames[i].path_start, +path_len)`). The read is pure (never an
orphan poll, never a frame advance); out-of-range indices —
including the at-length index — answer 0. Lifecycle
(probe-verified, core/dispatch.goose + core/dom.goose
`dom_reset`): `dispatch_begin` appends at the arena end,
`dispatch_end`/`dispatch_abort_to` resize back to the popped
frame's `path_start` (a buried frame keeps its slice under a
nested begin), and `dom_reset` clears outright, so a closed
document answers 0 at every index (op 51 distinguishes that
from a live slot word 0) and reloads re-freeze in that document
only. Ops 0-166 keep exact semantics. No `__hk_*` prim exposes
it (#19, grep-verified host/js_prims.c: 0). Judge amended during
GREEN review: the legacy pin assumed chrome's next-frame id 2,
but chrome was never reset in that leg (second-generation
frame 2 stands, next id 3; page reset+reloaded to frame 1/next
2) — re-pinned to the probe truth. New judge wired into
multidoc-test.

Verified (Linux, bases 70cf76c/6c6291d): RED judge pre-fix RESULT
FAIL exit 1 (8 legs); dispatch_path_route_doc RESULT PASS;
make multidoc-test PASS (47 RESULT PASS legs, two_docs 200
cycles growth 0 KiB, v8_forged_handle PASS, core_snapshot
unchanged dom afd8f0618564a522 scene 4ca1509b333d7406 sem
efd68a939062bed7); make v8-judge ALL V0 PASS (10/10);
page-click-test exit 0; form-input-test ALL PASS;
pointer-selection-test all checks passed; citations 1592 PASS;
regression_gate --help exit 0 + --self-test PASS; WPT url
(--hokka-only) 912/915 passed, 3 failed, 0 crashed/timed_out —
identical totals to batch 60. Full regression_gate not re-run
(pre-existing m2_net denial failure since batch 51, unrelated).
Evidence: docs/evidence/issue-206/raw/judges-batch61*.log.
#206 stays OPEN (variable-document stage remains). Not pushed to
main.

Raw logs: raw/judges-batch61-red.log,
raw/judges-batch61-multidoc.log, raw/judges-batch61-v8.log,
raw/judges-batch61-misc.log, raw/judges-batch61-citations.log,
raw/judges-batch61-rg-help.log,
raw/judges-batch61-rg-selftest.log, raw/judges-batch61-wpt.log,
raw/judges-batch61-wpt.json, raw/judges-batch61-wpt.html,
raw/judges-batch61-jsprims-grep.log,
raw/judges-batch61-dispatchpath.log.

## Batch 62 — slot records resolve in named document

The generational slot records (`slots`, one `Slot { gen, dense,
alive }` per mint) had no named-document value read: batch 48
routed only the pool length (op 47), so a host composing
page+chrome could count either document's slots yet never learn
a slot's generation, dense back-pointer, or liveness — the three
words `resolve_handle`/`destroy_node`/`compact_nodes` adjudicate
every handle with. New ops 168/169/170 on `hokka_doc_state_op`
answer the named document's `slots[arg1].gen` (RAW stored
generation, before doc-tag masking; fresh slots read 1),
`slots[arg1].dense` (RAW back-pointer, NONE_U32 when dead), and
`slots[arg1].alive`, keyed by the record index in arg1
(record-keyed like the batch-53..61 families, never
handle-keyed). The reads are pure (never a resolve, retire, or
compact); out-of-range indices answer 0 for every field, op 169
included (a live dead slot reads NONE_U32; op 47 distinguishes
the two). Lifecycle (probe-verified, core/dom.goose):
`alloc_node` pops a free slot (stamping dense + alive, gen
untouched) or mints gen 1; `destroy_node` sets alive=false,
dense=NONE_U32, gen+=1 and pushes the slot to `free_slots`
(op 50 grows by 1); a fresh mint reuses the freed slot LIFO at
the bumped gen; `compact_nodes` restamps dense on live slots
only; `dom_reset` clears the pool outright, so a closed document
answers 0 three times over and reloads re-mint fresh gen-1
slots in that document only. Ops 0-167 keep exact semantics.
No `__hk_*` prim exposes it (#19, grep-verified
host/js_prims.c: 0). New judge wired into multidoc-test.

Verified (Linux, bases 70b80b0/dd65f62): RED judge pre-fix
RESULT FAIL exit 1 (17 legs); slot_record_route_doc RESULT
PASS; make multidoc-test PASS (48 RESULT PASS legs, two_docs
200 cycles growth 0 KiB, v8_forged_handle PASS, core_snapshot
unchanged dom afd8f0618564a522 scene 4ca1509b333d7406 sem
efd68a939062bed7); make v8-judge ALL V0 PASS (10/10);
page-click-test exit 0; form-input-test ALL PASS;
pointer-selection-test all checks passed; citations 1598
PASS; regression_gate --help exit 0 + --self-test PASS; WPT
url (--hokka-only) 912/915 passed, 3 failed, 0 crashed/
timed_out — identical totals to batch 61. Full
regression_gate not re-run (pre-existing m2_net denial
failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch62*.log. #206 stays
OPEN (variable-document stage remains). Not pushed to main.

Raw logs: raw/judges-batch62-red.log,
raw/judges-batch62-multidoc.log, raw/judges-batch62-v8.log,
raw/judges-batch62-misc.log, raw/judges-batch62-citations.log,
raw/judges-batch62-rg-help.log,
raw/judges-batch62-rg-selftest.log, raw/judges-batch62-wpt.log,
raw/judges-batch62-wpt.json, raw/judges-batch62-wpt.html,
raw/judges-batch62-jsprims-grep.log,
raw/judges-batch62-slotrecord.log,
raw/judges-batch62-forminput.log,
raw/judges-batch62-pageclick.log,
raw/judges-batch62-pointersel.log.

## Batch 63 — free-slot stack values resolve in named document

The generational free-slot stack (`free_slots`, slot ids awaiting
reuse, popped LIFO by `alloc_node`) had no named-document value
read: batch 48 routed only the stack length (op 50) and batch 62
the slot records behind the ids (ops 168-170: gen / dense /
alive), so a host composing page+chrome could count either
document's free slots and inspect any slot's record yet never
learn which slot ids await reuse, nor in which order mints pop
them. New op 171 on `hokka_doc_state_op` answers the named
document's `free_slots[arg1]` keyed by the stack position in
arg1 (position-keyed like the batch-53..62 families, never
handle-keyed; position 0 is the stack bottom, the last position
is the head `alloc_node` pops). The read is pure (never a pop,
push, or mint); out-of-range positions answer 0. Lifecycle
(probe-verified, core/dom.goose): `destroy_node` pushes the
bumped, dead slot id (retiring rather than freeing a slot whose
generation would wrap); `alloc_node` pops the head LIFO at the
bumped generation; `compact_nodes` never touches the stack (a
planted dead slot keeps its position through compaction and
still pops on the next mint); `dom_reset` and tab discard clear
it outright, so a closed document answers 0 at every position
(op 50 distinguishes that from a live stack whose bottom slot
id happens to be 0) and reloads re-parse with an empty stack in
that document only. Ops 0-170 keep exact semantics. No `__hk_*`
prim exposes it (#19, grep-verified host/js_prims.c: 0). New
judge wired into multidoc-test.

Verified (Linux, bases 9ce0762/70d641b): RED judge pre-fix RESULT
FAIL exit 1 (13 legs); free_slot_value_route_doc RESULT PASS;
make multidoc-test PASS (49 RESULT PASS legs, two_docs 200
cycles growth 0 KiB, v8_forged_handle PASS, core_snapshot
unchanged dom afd8f0618564a522 scene 4ca1509b333d7406 sem
efd68a939062bed7); make v8-judge ALL V0 PASS (10/10);
page-click-test exit 0; form-input-test ALL PASS;
pointer-selection-test all checks passed; citations 1604 PASS;
regression_gate --help exit 0 + --self-test PASS; WPT url
(--hokka-only) 912/915 passed, 3 failed, 0 crashed/
timed_out — identical totals to batch 62. Full regression_gate
not re-run (pre-existing m2_net denial failure since batch 51,
unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch63*.log. #206 stays
OPEN (variable-document stage remains). Not pushed to main.

Raw logs: raw/judges-batch63-red.log,
raw/judges-batch63-multidoc.log, raw/judges-batch63-v8.log,
raw/judges-batch63-rg-help.log,
raw/judges-batch63-rg-selftest.log, raw/judges-batch63-wpt.log,
raw/judges-batch63-wpt.json, raw/judges-batch63-wpt.html,
raw/judges-batch63-jsprims-grep.log,
raw/judges-batch63-freeslot.log,
raw/judges-batch63-forminput.log,
raw/judges-batch63-pageclick.log,
raw/judges-batch63-pointersel.log,
raw/judges-batch63-citations.log.

## Batch 64 — image src ranges resolve in named document

The image records' src offset/length pair (`images[arg1].src_off` /
`src_len`, the `text_buf` slice each record's URL lives in) had no
named-document read: batch 55 routed the other seven `ImageMeta`
stamp fields (ops 112-118) and text op 6 the src bytes, but the
live pair — the pair CSS background registration dedupes by
(`css.goose`) and layout matches a style's `bg_img` slice against
(`layout.goose`) — was observable nowhere else, so a host composing
page+chrome could read either document's image URLs yet never
learn where a record's slice stands in that document's arena
(op 48 answers only the total length). New ops 172/173 on
`hokka_doc_state_op` answer the named document's pair keyed by
the record index in arg1 (record-keyed like the batch-53..63
families, never handle-keyed). Both reads are pure; out-of-range
indices answer 0. Lifecycle (probe-verified): parse stamps `<img>`
records with the src attribute's val_off and a val_len truncated
at the first space/comma; `css_compute_styles` registers one
background record per distinct (off, len) pair, so two elements
whose inline styles name one URL keep two records at distinct
offsets (page probe: 152/10 and 162/10, both pagebg.png, dom_dense
NONE_U32); decode stamps never touch the pair; a destroyed owner
keeps it; `dom_reset` clears `eng.images` and `text_buf`
outright, so a closed document answers 0 twice over and reloads
re-stamp fresh ranges in that document only. Ops 0-171 keep exact
semantics. No `__hk_*` prim exposes it (#19, grep-verified
host/js_prims.c: 0). New judge wired into multidoc-test.

Verified (Linux, bases f901556/f93e390): RED judge pre-fix RESULT
FAIL exit 1 (17 legs); image_src_range RESULT PASS;
make multidoc-test PASS (50 RESULT PASS legs, two_docs 200
cycles growth 0 KiB, v8_forged_handle PASS, core_snapshot
unchanged dom afd8f0618564a522 scene 4ca1509b333d7406 sem
efd68a939062bed7); make v8-judge ALL V0 PASS (10/10);
page-click-test exit 0; form-input-test ALL PASS;
pointer-selection-test all checks passed; citations 1610 PASS;
regression_gate --help exit 0 + --self-test PASS; WPT url
(--hokka-only) 912/915 passed, 3 failed, 0 crashed/
timed_out — identical totals to batch 63. Full regression_gate
not re-run (pre-existing m2_net denial failure since batch 51,
unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch64*.log. #206 stays
OPEN (variable-document stage remains). Not pushed to main.

Raw logs: raw/judges-batch64-red.log,
raw/judges-batch64-multidoc.log, raw/judges-batch64-v8.log,
raw/judges-batch64-rg-help.log,
raw/judges-batch64-rg-selftest.log, raw/judges-batch64-wpt.log,
raw/judges-batch64-wpt.json, raw/judges-batch64-wpt.html,
raw/judges-batch64-jsprims-grep.log,
raw/judges-batch64-imgsrc.log,
raw/judges-batch64-forminput.log,
raw/judges-batch64-pageclick.log,
raw/judges-batch64-pointersel.log,
raw/judges-batch64-citations.log.

## Batch 65 — atom bucket values resolve in named document

The open-addressed atom hash table (`atom_buckets`) had no
named-document value read: batch 49 routed only its length
(op 64, power-of-two, seeded to 128) and batch 58 the
`atom_spans` records the bucket words index into (ops
157/158), so a host composing page+chrome under one selection
could count either document's buckets and read its spans yet
never learn which atom id each slot holds — the exact word
`intern_atom`/`lookup_atom` probe (core/html_dom.goose:
FNV-1a home slot, linear probe, the ATOM_NONE empty marker,
rehash at 70% load). New op 174 on `hokka_doc_state_op`
answers the named document's RAW stored word
`atom_buckets[arg1]` keyed by the bucket position in arg1
(position-keyed like the batch-53..64 families, never
handle-keyed): ATOM_NONE (0xFFFFFFFF) for an empty slot, else
the atom id the slot holds — not masked to 0, so a live empty
slot is distinguishable from atom 0 and from a closed
document (length 0, op 64, every position answers 0). The
read is pure (never an intern, probe, or rehash; the
`lookup_atom` walk is not reproduced); out-of-range positions
answer 0. Lifecycle (probe-verified, core/html_dom.goose
`init_document`/`intern_atom`/`atom_bucket_rehash` +
core/dom.goose `dom_reset`): a parse seeds a fresh 128-slot
table (all ATOM_NONE), interns the 52 well-known atoms in seed
order (`id`=0 .. `open`=51, core/atoms.goose), then custom
names in encounter order, each at its FNV-1a home slot probing
forward on collision; crossing 70% load rehashes to double
size in span order; `dom_reset` clears the table outright
(with `atom_spans`/`atom_bytes`), so reloads re-seed fresh
buckets in that document only. Ops 0-173 keep exact semantics.
No `__hk_*` prim exposes it (#19, grep-verified
host/js_prims.c: 0). New judge
`judges/multidoc/atom_bucket_route_doc_test.c` (RED `8406402`:
12 FAIL legs, exit 1; GREEN after the fix): probe-verified
FNV-1a anchors (`id`->slot 96 = atom 0, `class`->slot 127 =
atom 1 in both documents; page-only custom `data-x` -> slot
32 = atom 52, chrome empty there), a census proving each table
a permutation of its document's spans (page 53 / chrome 52
non-empty, each word exactly once, none out of range),
batch-58 span binding (id 0/2, class 2/5, open 420/4, data-x
424/6), selection independence, pure reads, resets clearing
the named document only with fresh re-seeds on reload,
unknown doc/op/index answering 0 mutating nothing,
batch-16/49/58 reads re-pinned. New judge wired into
multidoc-test.

Verified (Linux, bases bbfa5a1/8406402): RED judge pre-fix
RESULT FAIL exit 1 (12 legs); `atom_bucket_route_doc` RESULT
PASS; make multidoc-test PASS (51 RESULT PASS legs, two_docs
200 cycles growth 0 KiB, v8_forged_handle PASS, core_snapshot
unchanged dom afd8f0618564a522 scene 4ca1509b333d7406 sem
efd68a939062bed7); make v8-judge ALL V0 PASS (10/10);
page-click-test exit 0; form-input-test ALL PASS;
pointer-selection-test all checks passed; citations 1615
PASS; regression_gate --help exit 0 + --self-test PASS; WPT
url (--hokka-only) 912/915 passed, 3 failed, 0 crashed/
timed_out — identical totals to batch 64. Full
regression_gate not re-run (pre-existing m2_net denial
failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch65*.log. #206 stays
OPEN (variable-document stage remains). Not pushed to main.

Raw logs: raw/judges-batch65-red.log,
raw/judges-batch65-probe2.log,
raw/judges-batch65-atombucket.log,
raw/judges-batch65-multidoc.log, raw/judges-batch65-v8.log,
raw/judges-batch65-rg-help.log,
raw/judges-batch65-rg-selftest.log, raw/judges-batch65-wpt.log,
raw/judges-batch65-wpt.json, raw/judges-batch65-wpt.html,
raw/judges-batch65-jsprims-grep.log,
raw/judges-batch65-pageclick.log,
raw/judges-batch65-forminput.log,
raw/judges-batch65-pointersel.log,
raw/judges-batch65-citations.log.

## Batch 66 — Semantic IR records resolve in named document

The on-demand Semantic IR records (`semantic`,
`core/semantic.goose`) had no named-document value read: batch
16 routed only their length through op 8 (which BUILDS the IR
as a side effect), batch 49 the `sem_text` name-arena length
(op 61, pure), batch 8 the `doc_id` stamp per record (op 94),
and batch 12/13 the epoch-gated focusable ref resolution, so a
host composing page+chrome under one selection could count
either document's semantic nodes yet never learn a record's
RAW fields without switching selection and re-deriving them
from the selection-bound semantic JSON/table bridges — the
exact words the accessibility walk adjudicates (role, level,
focusable flag, semantic parent index, dom_slot join, name
span, href span, per-record doc_id). New ops 175-184 on
`hokka_doc_state_op` answer `semantic[arg1]` role (the
A11yRole declaration-order word 0=Engine..38=Code — the RAW
word, never the landmark-collapsed JSON vocabulary; Goose
enums do not cast, so the read maps through
`semantic_role_word`), level, the RAW flags bit word (bit 1 =
SEM_FLAG_FOCUSABLE live, never masked), parent (NONE_U32 on
the record-0 Engine node, whose stamp leaves it at the
default — the batch-52 raw-residue idiom), dom_slot, doc_id,
name_off/name_len (record 0: the DocMeta title span in
`text_buf`; later records: the accessible-name span in
`sem_text`), href_off/href_len (a link's href val slice in
`text_buf`, else the default 0/0 stamp), keyed by the record
index in arg1 (record-keyed like the batch-53..65 families,
never handle-keyed). All ten reads are PURE (never an
`ensure_semantic` build — the op-61 precedent: a freshly
loaded document nobody has built yet answers 0 ten times
over at every index); out-of-range indices answer 0 for
every field, op 178 included (a live record-0 parent reads
NONE_U32; op 8 distinguishes the two by length). Lifecycle
(probe-verified, core/semantic.goose
`ensure_semantic`/`project_semantic_element`/
`build_semantic_walk` + core/dom.goose `dom_reset`): a parse
builds the IR lazily on the first consumer; a build clears
`semantic`/`sem_text`, pushes record 0 (Engine, doc_id own,
dom_slot = the doc_root slot, title span, parent NONE_U32),
then pushes one record per projected element in preorder
(generic unfocusable nameless elements contribute none and
their children re-parent to the nearest projected ancestor);
`dom_reset` clears `semantic` outright (with `sem_text`) and
raises `semantic_dirty`/`semantic_epoch`, so a closed
document answers 0 ten times over and reloads re-project on
the next consumer build in that document only. Ops 0-174
keep exact semantics. No `__hk_*` prim exposes it (#19,
grep-verified host/js_prims.c: 0). New judge
`judges/multidoc/semantic_record_route_doc_test.c` (RED
`b41bb61`: 13 FAIL legs, exit 1; GREEN after the fix):
heading levels 1 (page h1) / 2 (chrome h2), focusable-live
link/button flags, per-document href spans (25/27), page-only
button, record-0 Engine pins (parent NONE_U32, title lens
8/10), preorder-forest census (parents precede children,
slots in range, name spans inside `sem_text`, doc_id = own),
fresh-load purity (all-zero reads build nothing, sem_text
stays 0), selection independence, pure-read control, resets
clearing the named document only with re-projection on
reload, unknown doc/op/index answering 0 mutating nothing,
batch-16/49/52 reads re-pinned. New judge wired into
multidoc-test.

Verified (Linux, bases 068499d/b41bb61): RED judge pre-fix
RESULT FAIL exit 1 (13 legs); `semantic_record_route_doc`
RESULT PASS; make multidoc-test PASS (52 RESULT PASS legs,
two_docs 200 cycles growth 0 KiB, v8_forged_handle PASS,
core_snapshot unchanged dom afd8f0618564a522 scene
4ca1509b333d7406 sem efd68a939062bed7); make v8-judge ALL V0
PASS (10/10); page-click-test exit 0; form-input-test ALL
PASS; pointer-selection-test all checks passed; citations
1620 PASS; regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915 passed, 3 failed, 0 crashed/
timed_out — identical totals to batch 65. Full
regression_gate not re-run (pre-existing m2_net denial
failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch66*.log. #206 stays
OPEN (variable-document stage remains). Not pushed to main.

Raw logs: raw/judges-batch66-red.log,
raw/judges-batch66-semrecord.log,
raw/judges-batch66-multidoc.log, raw/judges-batch66-v8.log,
raw/judges-batch66-rg-help.log,
raw/judges-batch66-rg-selftest.log, raw/judges-batch66-wpt.log,
raw/judges-batch66-wpt.json, raw/judges-batch66-wpt.html,
raw/judges-batch66-jsprims-grep.log,
raw/judges-batch66-pageclick.log,
raw/judges-batch66-forminput.log,
raw/judges-batch66-pointersel.log,
raw/judges-batch66-citations.log.

## Batch 67 — computed Style records resolve in named document

The deduplicated computed Style records (`styles`,
`core/css.goose`) had no named-document value read: batch 16
routed only their count (doc-state op 1), so a host composing
page+chrome under one selection could count either document's
computed styles yet never learn a record's fields without
switching selection and re-deriving them from the node-keyed
computed-style text bridge (five summary fields for one node's
record, naming neither the record nor its text/font/bg/flex/
grid slices). New `hokka_style_op(doc_id, idx)` answers the
named document's `styles[idx]` keyed by the record index in
idx (record-keyed like the batch-53..66 families, never
handle-keyed; a by-value struct multiplex after the batch-19
`hokka_scene_item_op` shape, because a 100+ field float record
cannot ride the u64 multiplex without loss). The read is PURE
(never a `css_compute_styles` restyle, intern, or dirty stamp);
an unknown doc_id or out-of-range index answers the fallback
record. FALLBACK DISCIPLINE (probe-verified during GREEN):
`Style { .. }` stamps the DECLARED defaults (block, 16px/400,
opaque black, flex_shrink 1, grid_row_span 1, opacity 1, auto
box), NOT C zeros — unlike SceneItem, whose declared defaults
are 0/-1 — so the fallback is field-identical to the seed/
root record and to a `dom_reset` record 0; only the count
(op 1) separates closed from live. Lifecycle (probe-verified,
core/css.goose `css_compute_styles`/`intern_style` +
core/dom.goose `dom_reset`): loads run the style pass eagerly
(record 0 = root record, later records interned on first use
and shared by equal-styled nodes); `dom_reset` clears `styles`
and re-seeds exactly one default record, so a closed document
answers the seed at index 0 and the fallback (identical shape)
at every later index. Legacy `hokka_style_count` + op 1 keep
exact semantics. No `__hk_*` prim exposes it (#19,
grep-verified host/js_prims.c: 0). New judge
`judges/multidoc/style_record_route_doc_test.c` (RED
`3876e5d`: `hokka_style_op` undeclared, build fails exit 1;
GREEN after the fix): signature-unique census (seed root,
known displays, positive sizes, opaque colors), heading
signatures (page h1 #112233 20px/700, chrome h2 #AABBCC
28px), the flex-vs-block `#uniq` split (#445566 page /
#DDEEFF chrome), the page-only p color, cross-document
absence everywhere, selection independence, pure-read
control, resets restamping the named document only with
restyle on reload, unknown doc/index answering the fallback
record mutating nothing, batch-16 reads re-pinned. Counts
probe-pinned (page 6, chrome 5). Judge amended during GREEN:
first-pass pins assumed a C-zero fallback item; probe2
verified the declared-defaults fallback (field-identical to
the seed), legs re-pinned to the defaulted shape (flex/grid
words included) — no signature legs changed. New judge wired
into multidoc-test.

Verified (Linux, bases d2716ac/3876e5d): RED judge pre-fix
build fail exit 1; `style_record_route_doc` RESULT PASS;
make multidoc-test PASS (53 RESULT PASS legs, two_docs 200
cycles growth 0 KiB, v8_forged_handle PASS, core_snapshot
unchanged dom afd8f0618564a522 scene 4ca1509b333d7406 sem
efd68a939062bed7); make v8-judge ALL V0 PASS (10/10);
page-click-test exit 0; form-input-test ALL PASS;
pointer-selection-test all checks passed; citations 1626
PASS; regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915 passed, 3 failed, 0 crashed/
timed_out — identical totals to batch 66. Full
regression_gate not re-run (pre-existing m2_net denial
failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch67*.log. #206 stays
OPEN (variable-document stage remains). Not pushed to main.

Raw logs: raw/judges-batch67-red.log,
raw/judges-batch67-stylerecord.log,
raw/judges-batch67-multidoc.log, raw/judges-batch67-v8.log,
raw/judges-batch67-rg-help.log,
raw/judges-batch67-rg-selftest.log, raw/judges-batch67-wpt.log,
raw/judges-batch67-wpt.json, raw/judges-batch67-wpt.html,
raw/judges-batch67-jsprims-grep.log,
raw/judges-batch67-pageclick.log,
raw/judges-batch67-forminput.log,
raw/judges-batch67-pointersel.log,
raw/judges-batch67-citations.log,
raw/probe-batch67.c, raw/probe2-batch67.c.

## Batch 68 — DOM Node records resolve in named document

The DOM Node records (`nodes`, `core/types.goose` `struct Node`,
`core/dom.goose` `alloc_node`) had no named-document value read
by dense index: batch 16 routed only their count (doc-state
op 0), and the handle-keyed `hokka_dom_node_info` reports just
seven HANDLE fields (kind + parent/first/last/prev/next handles
+ attr_count) for a resolved live handle, while the tag/style/
text/attr windows and the raw stamps behind them were
reachable only by switching selection and re-deriving them
from handle-keyed text bridges (tag name, text content, attr
enumeration) that never name the record, its slot, its style
index, or its text/attr arena windows. New `hokka_node_op`
answers `nodes[idx]` of the named document on a struct-
returning multiplex (the batch-67 `hokka_style_op` shape; a
20-field record cannot ride the u64 multiplex without loss),
dense-keyed, pure reads (never a resolve, compact, restyle,
or dirty stamp). All fields answer RAW (dense links are
NONE_U32 when absent, never masked to 0; tag_atom/template/
pseudo/doctype stamps answer NONE_U32 when unset). FALLBACK
DISCIPLINE (probe-verified): `Node { .. }` stamps the DECLARED
defaults (NONE_U32 links, zero stamps, Html namespace,
Unknown html_tag), so the fallback is field-identical to a
fresh `alloc_node` record before linking; only the count
(op 0) separates closed from live. Non-text records stamp
text_off NONE_U32 / text_len 0 (probe-verified); only text
nodes carry a real arena window. Lifecycle (probe-verified,
core/dom.goose `alloc_node`/`destroy_node` + `dom_reset`):
mints stamp NONE_U32 links, a fresh slot_id, style_idx 0,
text 0/0, attr_start at the attrs tail, the minted tag/kind,
flags 0; linking stamps parent/sibling dense words in place;
`destroy_node` sets the DEAD flag bit but leaves the record
standing (dead residue still answers by dense index);
`dom_reset` clears `nodes` outright, so a closed document
answers the fallback record at every index. Legacy op 0 +
`hokka_dom_node_info` untouched. No `__hk_*` prim (#19,
grep-verified host/js_prims.c: 0). New judge wired into
multidoc-test.

Verified (Linux, bases b127153/daa0e14): RED pre-fix build
fail exit 1 (`hokka_node_op` undeclared); `node_record_route_doc`
RESULT PASS; make multidoc-test PASS (54 RESULT PASS legs,
two_docs growth 0 KiB, core_snapshot unchanged
afd8f0618564a522/4ca1509b333d7406/efd68a939062bed7); make
v8-judge ALL V0 PASS 10/10 (clean CARGO_TARGET_DIR retry —
stale ~/.cache/tetik-target resolved manifest_dir to
/home/quant/src; fresh target dir passes); page-click exit 0;
form-input ALL PASS; pointer-selection all checks passed;
citations 1633 PASS; regression_gate --help exit 0 +
--self-test PASS; WPT url 912/915, 3 failed, 0
crashed/timed_out (identical to batch 67). Evidence:
docs/evidence/issue-206/raw/judges-batch68*.log. #206 stays
OPEN. Not pushed to main.

Raw logs: raw/judges-batch68-red.log,
raw/judges-batch68-probe.log, raw/probe-batch68.c,
raw/judges-batch68-noderecord.log,
raw/judges-batch68-multidoc.log, raw/judges-batch68-v8.log,
raw/judges-batch68-rg-help.log,
raw/judges-batch68-rg-selftest.log, raw/judges-batch68-wpt.log,
raw/judges-batch68-wpt.json, raw/judges-batch68-wpt.html,
raw/judges-batch68-jsprims-grep.log,
raw/judges-batch68-pageclick.log,
raw/judges-batch68-forminput.log,
raw/judges-batch68-pointersel.log,
raw/judges-batch68-citations.log.

## Batch 69 — TabRecord records resolve in named document

The lifecycle tab records (`tabs`, `core/types.goose` `struct
TabRecord`, `core/lifecycle.goose` `tab_register`/`tab_transition`)
had no named-document record read: batch 47 routed only their
count (doc-state op 44) and batch 16 the id-keyed state/gpu reads
(ops 12/13, whose past-the-end probe answers the same 4/0
fallback as an unknown tab) plus the reason TEXT (text op 17), so
a host composing page+chrome could count tabs and probe them by
id yet never learn a record's stored id, raw reason code, or pad
word, nor distinguish record 0 from "no such tab" without
switching selection. New ops 185-189 on `hokka_doc_state_op`
answer the named document's `tabs[arg1]` keyed by the record
index in arg1 (record-keyed like the batch-53 listener family,
never id-keyed): op 185 the plain per-engine dense `id`, op 186
the RAW `state` word (0 Active / 1 KeepAlive / 2 Frozen / 3
OnDisk / 4 Discarded), op 187 the RAW `reason` code word (0
Front .. 6 SleepAll, never the localized text), op 188 the RAW
`pad1` word (no writer ever stamps it, so it answers 0 on every
minted record — pinned, not repaired), op 189 the RAW
`gpu_bytes` (zeroed by a Frozen/OnDisk/Discarded transition).
All reads are pure (never a register, transition, or restamp);
out-of-range indices answer 0 for every field (op 44
distinguishes an at-length 0 from a live record whose
state/reason/pad words happen to be 0). Lifecycle
(probe-verified): mints push dense 1-based records
(Active/Front, registered gpu bytes); transitions stamp
state+reason and zero gpu on Frozen/OnDisk/Discarded (Frozen
also releases that engine's semantic caches); `dom_reset` never
touches `tabs`, so a closed document answers its records exactly
and reloads continue dense ids in that document only. Legacy
ops 12/13, text op 17 and the selection-bound tab reads
untouched. No `__hk_*` prim (#19, grep-verified host/js_prims.c:
0). New judge wired into multidoc-test.

Verified (Linux, bases 477e45a/813a848): RED pre-fix RESULT FAIL
exit 1 (12 legs); `tab_record_route_doc` RESULT PASS; make
multidoc-test PASS (55 RESULT PASS legs, two_docs growth 0 KiB,
core_snapshot unchanged afd8f0618564a522/4ca1509b333d7406/
efd68a939062bed7); make v8-judge ALL V0 PASS 10/10; page-click
exit 0; form-input ALL PASS; pointer-selection all checks
passed; citations 1639 PASS; regression_gate --help exit 0 +
--self-test PASS; WPT url (--hokka-only) 912/915, 3 failed, 0
crashed/timed_out (identical to batch 68). Full regression_gate
not re-run (pre-existing m2_net denial failure since batch 51,
unrelated). Evidence: docs/evidence/issue-206/raw/judges-
batch69*.log. #206 stays OPEN (variable-document stage remains).
Not pushed to main.

Raw logs: raw/judges-batch69-red.log,
raw/judges-batch69-tabrecord.log, raw/judges-batch69-multidoc.log,
raw/judges-batch69-v8.log, raw/judges-batch69-pageclick.log,
raw/judges-batch69-forminput.log,
raw/judges-batch69-pointersel.log,
raw/judges-batch69-citations.log, raw/judges-batch69-rg-help.log,
raw/judges-batch69-rg-selftest.log, raw/judges-batch69-wpt.log,
raw/judges-batch69-wpt.json, raw/judges-batch69-wpt.html,
raw/judges-batch69-jsprims-grep.log.

## Batch 70 — CSS rule selector/declaration bytes resolve in named document

The CSS rule BYTES (`css_buf` slices, `core/types.goose` `struct
CssRule`, `core/css.goose` `parse_css_range`) had no named-document
slice read: batch 56 routed only their RANGE words (numeric ops
119-122) and batch 48 the arena length (op 49), while the text
multiplex carried ext-css hrefs, script src/code, font-face
family/src and image srcs — so a host composing page+chrome could
read either document's rule ranges yet never learn the selector or
declarations a record carries (the exact bytes `css_compute_styles`
re-reads from `css_buf` under its own selection), nor the
pseudo-stripped selector stamp (`p` for `p::before`, suffix already
trimmed from `sel_len` at parse). New text ops 26/27 on
`hokka_doc_state_op_text` answer the named document's slices keyed
by the rule record index in arg1 (the batch-56 record-keyed
precedent): op 26 `css_buf[sel_off..sel_off+sel_len]`, op 27
`css_buf[decl_off..decl_off+decl_len]` (block interior, braces
excluded). Both reads are pure (never a re-parse); out-of-range
indices and unknown docs answer "". Lifecycle (probe-verified):
loads stamp records over the stylesheet; a routed append-css (text
op 13) re-parses the named document only (appending
`#late{left:2px}` to a 58-byte page arena mints record 3 at range
58/5/64/8, css_buf 74, chrome untouched); `dom_reset` clears
`css_rules` and `css_buf` outright, so a closed document answers
"" at every index and reloads re-parse fresh bytes in that document
only. Text ops 0-25 and numeric ops 2/49/119-122 untouched. No
`__hk_*` prim (#19, grep-verified host/js_prims.c: 0). New judge
wired into multidoc-test.

Verified (Linux, bases 0ba39f5/68783a4): RED pre-fix RESULT FAIL
exit 1; `css_rule_text_route_doc` RESULT PASS; make multidoc-test
PASS (56 RESULT PASS legs, two_docs growth 0 KiB, core_snapshot
unchanged afd8f0618564a522/4ca1509b333d7406/efd68a939062bed7);
make v8-judge ALL V0 PASS 10/10; page-click exit 0; form-input ALL
PASS; pointer-selection all checks passed; citations 1644 PASS;
regression_gate --help exit 0 + --self-test PASS; WPT url
(--hokka-only) 912/915, 3 failed, 0 crashed/timed_out (identical
to batch 69). Full regression_gate not re-run (pre-existing
m2_net denial failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch70*.log. #206 stays OPEN
(variable-document stage remains). Not pushed to main.

Raw logs: raw/judges-batch70-red.log,
raw/judges-batch70-cssruletext.log, raw/judges-batch70-multidoc.log,
raw/judges-batch70-v8.log, raw/judges-batch70-pageclick.log,
raw/judges-batch70-forminput.log, raw/judges-batch70-pointersel.log,
raw/judges-batch70-citations.log, raw/judges-batch70-rg-help.log,
raw/judges-batch70-rg-selftest.log, raw/judges-batch70-wpt.log,
raw/judges-batch70-wpt.json, raw/judges-batch70-wpt.html,
raw/judges-batch70-jsprims-grep.log.

## Batch 71 — doctype name/public/system bytes resolve in named document

The doctype BYTES (`text_buf` slices, `core/types.goose` `struct
DoctypeData`, `core/html_dom.goose` `create_doctype`) had no
named-document slice read: batch 57 routed only their RANGE words
(numeric ops 127-132) and batch 48 the record count (op 52), so a
host composing page+chrome could audit doctype ranges yet never
learn the name, public id, or system id a record carries (the exact
bytes `create_doctype` stamps into `text_buf` and
`tb_quirks_for_doctype` matches against the quirks tables to stamp
`Engine.quirks`). New text ops 28/29/30 on
`hokka_doc_state_op_text` answer `text_buf` slices keyed by doctype
record index (name / public id / system id), pure reads. An absent
id stamps length 0 at parse, so a live record answers "" for that
slice (op 52 distinguishes it from a closed document);
`dom_reset` clears records and `text_buf` outright, so a closed
document answers "" at every index. Text ops 0-27, numeric ops
0/52/127-132 untouched. No `__hk_*` prim (#19, grep-verified).
Wired into multidoc-test.

Verified (Linux, bases d55554c/6ce7b16): RED pre-fix RESULT FAIL
exit 1 (16 legs); doctype_text_route_doc RESULT PASS; multidoc-test
PASS (57 RESULT PASS legs, two_docs growth 0 KiB, core_snapshot
unchanged afd8f0618564a522/4ca1509b333d7406/efd68a939062bed7);
v8-judge ALL V0 PASS 10/10; page-click exit 0; form-input ALL PASS;
pointer-selection all checks passed; citations 1649 PASS;
regression_gate --help exit 0 + --self-test PASS; WPT url
(--hokka-only) 912/915, 3 failed, 0 crashed/timed_out (identical
failed vectors and counts to batch 70; sole JSON diff is
`hokka_duration_ms`). Full regression_gate not re-run (pre-existing
m2_net denial failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch71*.log. #206 stays OPEN
(variable-document stage remains). Not pushed to main.

Raw logs: raw/judges-batch71-red.log,
raw/judges-batch71-doctypetext.log, raw/judges-batch71-multidoc.log,
raw/judges-batch71-v8.log, raw/judges-batch71-pageclick.log,
raw/judges-batch71-forminput.log, raw/judges-batch71-pointersel.log,
raw/judges-batch71-citations.log, raw/judges-batch71-rg-help.log,
raw/judges-batch71-rg-selftest.log, raw/judges-batch71-wpt.log,
raw/judges-batch71-wpt.json, raw/judges-batch71-wpt.html,
raw/judges-batch71-jsprims-grep.log (RED commit).

## Batch 72 — Style slice bytes resolve in named document

The computed Style slice BYTES (`text_buf` font-family /
generated-content / background-image-url slices and `grid_text`
track-list / area-template / area-name slices, `core/types.goose`
`struct Style`, `core/css.goose` `set_font_family` /
`parse_css_content` / `set_bg_image_url` / `store_grid_text`)
had no named-document slice read: batch 67 routed only the
RECORD by value (its off/len words included) and batches 48/49
only the arena lengths (ops 48/57), so a host composing
page+chrome could read either document's style records yet
never learn the family list, generated content, background url,
or grid track/area bytes a record carries (the exact bytes font
shaping, pseudo layout and grid placement re-read from the
arenas under their own selection). New text ops 31-37 on
`hokka_doc_state_op_text` answer those slices keyed by style
record index (31 font-family, 32 content, 33 bg-image url from
`text_buf`; 34 grid columns, 35 grid rows, 36 grid areas, 37
grid-area name from `grid_text`; op 37 the declared name only,
placement resolving in layout), pure reads. A slice the record
never stamped (len 0) answers "" on a live record (op 1
distinguishes it from a closed document); `dom_reset` clears
`styles` (re-seeding one defaults-only record) and both arenas
outright, so a closed document answers "" at every index. Text
ops 0-30, numeric ops 0/1/48/57 untouched. No `__hk_*` prim
(#19, grep-verified). Wired into multidoc-test. Fixture slices
probe-verified before the judge was pinned (page recs 3/4/5/6/8
carry Page Serif, serif / Page Mono / page-before /
10px 20px+5px+"a b" / page-bg.png; chrome counterparts disjoint).

Verified (Linux, bases 86bf894/90e437a): RED pre-fix RESULT FAIL
exit 1 (15 legs); style_text_route_doc RESULT PASS; multidoc-test
PASS (58 RESULT PASS legs, two_docs growth 0 KiB, core_snapshot
unchanged afd8f0618564a522/4ca1509b333d7406/efd68a939062bed7);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (10/10 [PASS] lines);
page-click exit 0; form-input ALL PASS; pointer-selection all
checks passed; citations 1654 PASS; regression_gate --help
exit 0 + --self-test PASS; WPT url (--hokka-only) 912/915,
3 failed, 0 crashed/timed_out (JSON identical to batch 71 modulo
duration keys, verified programmatically). Full regression_gate
not re-run (pre-existing m2_net denial failure since batch 51,
unrelated). Evidence: docs/evidence/issue-206/raw/judges-batch72*.log.
#206 stays OPEN (variable-document stage remains). Not pushed to main.

Raw logs: raw/judges-batch72-red.log,
raw/judges-batch72-styletext.log, raw/judges-batch72-multidoc.log,
raw/judges-batch72-v8.log, raw/judges-batch72-pageclick.log,
raw/judges-batch72-forminput.log, raw/judges-batch72-pointersel.log,
raw/judges-batch72-citations.log, raw/judges-batch72-rg-help.log,
raw/judges-batch72-rg-selftest.log, raw/judges-batch72-wpt.log,
raw/judges-batch72-wpt.json, raw/judges-batch72-wpt.html,
raw/judges-batch72-jsprims-grep.log (RED commit).

## Batch 73 — Attribute-pool name/value bytes resolve in named document

The plain `eng.attrs` pool name/value BYTES (`text_buf` slices,
`core/types.goose` `struct Attr`, stamped value-first by the tree
builder so records stand name-after-value contiguous) had no
named-document slice read: batch 59 routed only the RECORDS by
value (numeric ops 159-164, off/len words included) and batch 48
only the pool length (op 46), so a host composing page+chrome
could read either document's pool records yet never learn the
attribute names/values a record carries (the exact slices the
handle-keyed enumerations answer from the same arena under their
own selection). New text ops 38-39 on
`hokka_doc_state_op_text` answer those slices keyed by pool
record index (38 name, 39 value), pure reads. A slice the record
never stamped (len 0) answers "" on a live record (op 46
distinguishes it from a closed document); `dom_reset` clears
`attrs` and `text_buf` outright, so a closed document answers ""
at every index. Text ops 0-37, numeric ops 0/46/48/159-162
untouched. No `__hk_*` prim (#19, grep-verified). Wired into
multidoc-test.

Verified (Linux, bases 16b640a/0ec82d7): RED pre-fix RESULT FAIL
exit 1 (14 legs); attr_text_route_doc RESULT PASS; multidoc-test
PASS (59 RESULT PASS legs, two_docs growth 0 KiB, core_snapshot
unchanged afd8f0618564a522/4ca1509b333d7406/efd68a939062bed7);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (10/10);
page-click exit 0; form-input ALL PASS; pointer-selection all
checks passed; citations 1659 PASS; regression_gate --help
exit 0 + --self-test PASS; WPT url (--hokka-only) 912/915,
3 failed, 0 crashed/timed_out (JSON identical to batch 72 modulo
duration keys, verified programmatically). Full regression_gate
not re-run (pre-existing m2_net denial failure since batch 51,
unrelated). Evidence: docs/evidence/issue-206/raw/judges-batch73*.log.
#206 stays OPEN (variable-document stage remains). Not pushed to main.

Raw logs: raw/judges-batch73-red.log,
raw/judges-batch73-attrtext.log, raw/judges-batch73-multidoc.log,
raw/judges-batch73-v8.log, raw/judges-batch73-pageclick.log,
raw/judges-batch73-forminput.log, raw/judges-batch73-pointersel.log,
raw/judges-batch73-citations.log, raw/judges-batch73-rg-help.log,
raw/judges-batch73-rg-selftest.log, raw/judges-batch73-wpt.log,
raw/judges-batch73-wpt.json, raw/judges-batch73-wpt.html,
raw/judges-batch73-jsprims-grep.log (RED commit).

## Batch 74 — Remaining slices resolve in named document

Five slice families still had no named-document byte read:
the css-layer NAME (`text_buf` slice of `css_layers[arg1].name_*`,
stamped by `intern_css_layer`), the css-var NAME and VALUE
(`text_buf` slices of the lockstep `css_var_names[arg1].val_*` /
`css_var_vals[arg1].val_*` rows `collect_node_css_vars` stamps —
name_off is a declared 0/0), the atom BYTES (`atom_bytes` slice
of `atom_spans[arg1].start/len`, the exact `atom_slice` answer),
and the node TEXT (`text_buf` slice of `nodes[arg1].text_off/len`,
dense-keyed). Batch 58 routed the layer/var/atom records by
value (numeric ops 145-158), batch 60 the per-node var windows
(ops 165-166), batch 64 the atom-bucket words (op 174), and
batch 68 the node records by value (`hokka_node_op`), so a host
composing page+chrome could audit every range yet never learn
the bytes a record carries without switching selection. New
text ops 40-44 on `hokka_doc_state_op_text` answer those slices
keyed by record index (40 layer name, 41 var name, 42 var value,
43 atom bytes, 44 node text), pure reads. `dom_reset` clears
`css_layers`, the atom table, `nodes` and `text_buf` outright,
so a closed document answers "" at every layer/atom/node index;
the css-var rows survive `dom_reset` (batch-48 residue idiom)
but their `text_buf` does not, so a closed document answers ""
at every var row while numeric ops 54/55 keep the residue
counts. Text ops 0-39, numeric ops 0/48/53-56/63 untouched. No
`__hk_*` prim (#19, grep-verified). Wired into multidoc-test.

Verified (Linux, bases 7189930/f6addbd): RED pre-fix RESULT FAIL
exit 1 (17 legs); remaining_slice_route_doc RESULT PASS;
multidoc-test PASS (60 RESULT PASS legs, core_snapshot unchanged
afd8f0618564a522/4ca1509b333d7406/efd68a939062bed7);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (10/10);
page-click exit 0; form-input ALL PASS; pointer-selection all
checks passed; citations 1664 PASS; regression_gate --help
exit 0 + --self-test PASS; WPT url (--hokka-only) 912/915,
3 failed, 0 crashed/timed_out (JSON identical to batch 73 modulo
duration keys, verified programmatically). Full regression_gate
not re-run (pre-existing m2_net denial failure since batch 51,
unrelated). Evidence: docs/evidence/issue-206/raw/judges-batch74*.log.
#206 stays OPEN (variable-document stage remains). Not pushed to main.

Raw logs: raw/judges-batch74-red.log,
raw/judges-batch74-remainingslice.log, raw/judges-batch74-multidoc.log,
raw/judges-batch74-v8.log, raw/judges-batch74-pageclick.log,
raw/judges-batch74-forminput.log, raw/judges-batch74-pointersel.log,
raw/judges-batch74-citations.log, raw/judges-batch74-rg-help.log,
raw/judges-batch74-rg-selftest.log, raw/judges-batch74-wpt.log,
raw/judges-batch74-wpt.json, raw/judges-batch74-wpt.html,
raw/judges-batch74-jsprims-grep.log (RED commit).

## Batch 75 — Semantic IR name/href slices resolve in named document

The SemanticNode accessible NAME bytes (`sem_text` slice of
`semantic[arg1].name_*` for projected records; `text_buf` slice
of the record-0 Engine node's DocMeta title span — the
dual-arena rule `semantic_to_json`/`semantic_table` apply under
selection) and HREF bytes (`text_buf` slice of
`semantic[arg1].href_*`, a link's href val slice) had no
named-document byte read: batch 66 routed only the RECORDS by
value (numeric ops 175-184, name/href off/len words included)
and batch 49 only the `sem_text` arena length (op 61), and
batches 67-74 routed the Style/v7 records and every other
record slice (rule, doctype, Style, attrs-pool, css-layer,
css-var, atom, node), so a host composing page+chrome could
count either document's records and audit every name/href range
yet never learn the accessible name or link target a record
carries without switching selection. New text ops 45-46 on
`hokka_doc_state_op_text` answer those slices keyed by record
index (45 name — role-word arena select, never `arg1 == 0`;
46 href), pure reads that never `ensure_semantic`-build (a
freshly loaded document answers "" at every index). `dom_reset`
clears `semantic`, `sem_text` and `text_buf` outright, so a
closed document answers "" at every index and reloads
re-project on the next consumer build in that document only.
Text ops 0-44, numeric ops 0/8/61/175-184 untouched. No
`__hk_*` prim (#19, grep-verified). Wired into multidoc-test.

Verified (Linux, bases b881ff7/2c83a2c): RED pre-fix RESULT FAIL
exit 1 (15 legs); semantic_text_route_doc RESULT PASS;
multidoc-test PASS (61 RESULT PASS legs, two_docs growth 0 KiB,
core_snapshot unchanged afd8f0618564a522/4ca1509b333d7406/efd68a939062bed7);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (10/10);
page-click exit 0; form-input ALL PASS; pointer-selection all
checks passed; citations 1669 PASS; regression_gate --help
exit 0 + --self-test PASS; WPT url (--hokka-only) 912/915,
3 failed, 0 crashed/timed_out (JSON identical to batch 74 modulo
duration keys, verified programmatically). Full regression_gate
not re-run (pre-existing m2_net denial failure since batch 51,
unrelated). Evidence: docs/evidence/issue-206/raw/judges-batch75*.log.
#206 stays OPEN (variable-document stage remains). Not pushed to main.

Raw logs: raw/judges-batch75-red.log,
raw/judges-batch75-semtext.log, raw/judges-batch75-multidoc.log,
raw/judges-batch75-v8.log, raw/judges-batch75-pageclick.log,
raw/judges-batch75-forminput.log, raw/judges-batch75-pointersel.log,
raw/judges-batch75-citations.log, raw/judges-batch75-rg-help.log,
raw/judges-batch75-rg-selftest.log, raw/judges-batch75-wpt.log,
raw/judges-batch75-wpt.json, raw/judges-batch75-wpt.html,
raw/judges-batch75-jsprims-grep.log (RED commit).

## Batch 76 — var() substitution scratch bytes resolve in named document

The var() SUBSTITUTION SCRATCH bytes (`var_sub_buf[..]`, the
residue `substitute_vars` leaves standing — it stages each raw
declaration value into the scratch while resolving `var()`
references through it, up to 8 passes, so the buffer holds the
LAST value staged) had no named-document byte read: batch 50
routed only the LENGTH (numeric op 72), and batches 70-75 routed
every record SLICE (rule, doctype, Style, attrs-pool, css-layer,
css-var, atom, node, semantic name/href), so a host composing
page+chrome could measure either document's residue yet never
learn the bytes the cascade staged without switching selection
and re-deriving them from the substitution results themselves.
New text op 47 on `hokka_doc_state_op_text` answers the whole
scratch (arg1 unused — the text-op-0 whole-document precedent),
a pure read that never re-substitutes; an empty scratch (a
cascade that never staged a `var()`-bearing declaration)
answers "". `dom_reset` NEVER clears `var_sub_buf` (the
batch-48/50 residue idiom — cleared only by the next staging
pass; a `var()`-free reload stages nothing and leaves the
previous residue standing), so a closed document keeps
answering its last residue exactly (op 72 pins the length) and
reloads restage fresh bytes in that document only. Text ops
0-46, numeric ops 0/72 untouched. No `__hk_*` prim (#19,
grep-verified). Wired into multidoc-test.

Verified (Linux, bases 5c76fba/684da7c): RED pre-fix RESULT FAIL
exit 1 (18 legs); varsub_route_doc RESULT PASS;
multidoc-test PASS (62 RESULT PASS legs, core_snapshot unchanged
afd8f0618564a522/4ca1509b333d7406/efd68a939062bed7);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (10/10);
page-click exit 0; form-input ALL PASS; pointer-selection all
checks passed; citations 1674 PASS; regression_gate --help
exit 0 + --self-test PASS; WPT url (--hokka-only) 912/915,
3 failed, 0 crashed/timed_out (JSON identical to batch 75 modulo
duration keys, verified programmatically). Full regression_gate
not re-run (pre-existing m2_net denial failure since batch 51,
unrelated). Evidence: docs/evidence/issue-206/raw/judges-batch76*.log.
#206 stays OPEN (variable-document stage remains). Not pushed to main.

Raw logs: raw/judges-batch76a-red.log,
raw/judges-batch76-varsub.log, raw/judges-batch76-multidoc.log,
raw/judges-batch76-v8.log, raw/judges-batch76-pageclick.log,
raw/judges-batch76-forminput.log, raw/judges-batch76-pointersel.log,
raw/judges-batch76-citations.log, raw/judges-batch76-rg-help.log,
raw/judges-batch76-rg-selftest.log, raw/judges-batch76-wpt.log,
raw/judges-batch76-wpt.json, raw/judges-batch76-wpt.html,
raw/judges-batch76a-jsprims-grep.log (RED commit).

## Batch 77 — decoded-html copy bytes resolve in named document

The DECODED-HTML COPY bytes (`decoded_html[..]`, the non-UTF-8
decode buffer `decode_html_to_utf8` fills standing in the
engine — the exact UTF-8 body `html_parse` /
`parse_html_into_eng` consumed when the raw transport bytes
transcoded) had no named-document byte read: batch 50 routed
only the LENGTH (numeric op 75), and batches 70-76 routed every
record SLICE plus the var() substitution scratch, so a host
composing page+chrome could measure either document's copy yet
never learn its bytes without switching selection and
re-deriving them from a second decode of the raw transport
bytes the host may no longer hold. New text op 48 on
`hokka_doc_state_op_text` answers the whole copy (arg1 unused —
the text-op-0 whole-document precedent), a pure read that never
re-decodes; a borrowed valid-UTF-8 buffer leaves the copy EMPTY
(the decode clears before its validity check), answering "".
`dom_reset` NEVER clears `decoded_html` (the batch-50 idiom —
cleared only inside `decode_html_to_utf8` at the next load,
which re-decodes fresh bytes or borrows and leaves it empty),
so a closed document keeps answering its last copy exactly
(op 75 pins the length) and reloads re-decode fresh bytes in
that document only. Text ops 0-47, numeric ops 0/75 untouched.
No `__hk_*` prim (#19, grep-verified). Wired into multidoc-test.

Verified (Linux, bases 6344788/f5787df): RED pre-fix RESULT FAIL
exit 1 (17 legs); decoded_route_doc RESULT PASS; multidoc-test
PASS (63 RESULT PASS legs, core_snapshot unchanged
afd8f0618564a522/4ca1509b333d7406/efd68a939062bed7); v8-judge
ALL V0 REAL-V8 JUDGES PASSED (10/10); page-click exit 0;
form-input ALL PASS; pointer-selection all checks passed;
citations 1679 PASS; regression_gate --help exit 0 + --self-test
PASS; WPT url (--hokka-only) 912/915, 3 failed, 0
crashed/timed_out (JSON identical to batch 76 modulo the
`hokka_duration_ms` key, verified programmatically). Full
regression_gate not re-run (pre-existing m2_net denial failure
since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch77*.log.
#206 stays OPEN (variable-document stage remains). Not pushed to main.

Raw logs: raw/judges-batch77a-red.log,
raw/judges-batch77-decoded.log, raw/judges-batch77-multidoc.log,
raw/judges-batch77-v8.log, raw/judges-batch77-pageclick.log,
raw/judges-batch77-forminput.log, raw/judges-batch77-pointersel.log,
raw/judges-batch77-citations.log, raw/judges-batch77-rg-help.log,
raw/judges-batch77-rg-selftest.log, raw/judges-batch77-wpt.log,
raw/judges-batch77-wpt.json, raw/judges-batch77-wpt.html,
raw/judges-batch77a-jsprims-grep.log (RED commit).

## Batch 78 — stress-buffer bytes resolve in named document

The STRESS-BUFFER bytes (`stress_buf[..]`, the judged-memory
allocation buffer `hokka_stress_alloc__doc` clears then fills
with deterministic bytes (`((i >> 12) & 255)` per index) in the
SELECTED document) had no named-document byte read: batch 50
routed only the LENGTH (numeric op 74), and batches 76-77
routed the var() scratch and decoded-html copy bytes, so a
host composing page+chrome could measure either document's
allocation yet never learn its bytes without switching
selection and re-deriving them. New text op 49 on
`hokka_doc_state_op_text` answers the whole buffer (arg1
unused — the text-op-0 whole-document precedent), a pure read
that never re-allocates; a never-allocated document answers
"". `dom_reset` NEVER clears `stress_buf` (the batch-50 idiom
— cleared only by `hokka_stress_alloc` itself, 0 or the clear
inside the next allocation), so a closed document keeps
answering its last allocation exactly (op 74 pins the length)
and reloads keep the standing buffer. Text ops 0-48, numeric
ops 0/74 untouched. No `__hk_*` prim (#19, grep-verified).
Wired into multidoc-test.

Verified (Linux, bases df34218/f0d8d9f): RED pre-fix RESULT
FAIL exit 1 (20 legs); stress_route_doc RESULT PASS;
multidoc-test PASS (64 RESULT PASS legs, core_snapshot
unchanged); v8-judge ALL V0 REAL-V8 JUDGES PASSED (10/10);
page-click exit 0; form-input ALL PASS; pointer-selection
all checks passed; citations 1684 PASS; regression_gate
--help exit 0 + --self-test PASS; WPT url (--hokka-only)
912/915, 3 failed, 0 crashed/timed_out (JSON identical to
batch 77 modulo the `hokka_duration_ms` key, verified
programmatically). Evidence:
docs/evidence/issue-206/raw/judges-batch78*.log. #206 stays
OPEN (variable-document stage remains). Not pushed to main.

Raw logs: raw/judges-batch78a-red.log,
raw/judges-batch78-stress.log, raw/judges-batch78-multidoc.log,
raw/judges-batch78-v8.log, raw/judges-batch78-pageclick.log,
raw/judges-batch78-forminput.log, raw/judges-batch78-pointersel.log,
raw/judges-batch78-citations.log, raw/judges-batch78-rg-help.log,
raw/judges-batch78-rg-selftest.log, raw/judges-batch78-wpt.log,
raw/judges-batch78-wpt.json, raw/judges-batch78-wpt.html,
raw/judges-batch78a-jsprims-grep.log (RED commit).

## Batch 79 — result-buffer bytes resolve in named document

The RESULT-BUFFER bytes (`out_buf[..]`, the shared result
buffer the selection-bound format exports —
`hokka_dom_dump__doc` via `dom_to_text`,
`hokka_html5lib_tree_dump__doc`, the semantic/scene JSON
bridges, the URL/title/form reads — clear then fill in the
SELECTED document, left standing holding the LAST formatted
result) had no named-document byte read: batch 50 routed
only the standing LENGTH (numeric op 73), and batches 76-78
routed the var() scratch, decoded-html copy and stress-buffer
bytes, so a host composing page+chrome could measure either
document's last result yet never learn its bytes without
switching selection and re-formatting — which itself restamps
the buffer. New text op 50 on `hokka_doc_state_op_text`
answers the whole buffer (arg1 unused — the text-op-0
whole-document precedent), a pure read that never re-formats;
a cleared buffer (fresh load, closed document) answers "".
`dom_reset` CLEARS `out_buf` outright (core/dom.goose — the
mirror image of the batches 76-78 residue buffers, which it
never touches), so a closed document answers "" (op 73 at 0)
and only its next dump restamps fresh bytes in that document.
Text ops 0-49, numeric ops 0/73 untouched. No `__hk_*` prim
(#19, grep-verified). Wired into multidoc-test.

Verified (Linux, bases 08c51e7/a1886fa): RED pre-fix RESULT
FAIL exit 1 (14 legs); outbuf_route_doc RESULT PASS;
multidoc-test PASS (65 RESULT PASS legs, core_snapshot
unchanged); v8-judge ALL V0 REAL-V8 JUDGES PASSED (10/10);
page-click exit 0; form-input ALL PASS; pointer-selection
all checks passed; citations 1689 PASS; regression_gate
--help exit 0 + --self-test PASS; WPT url (--hokka-only)
912/915, 3 failed, 0 crashed/timed_out (JSON identical to
batch 78 modulo the `hokka_duration_ms` key, verified
programmatically). Full regression_gate not re-run
(pre-existing m2_net denial failure since batch 51,
unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch79*.log. #206 stays
OPEN (variable-document stage remains). Not pushed to main.

Raw logs: raw/judges-batch79a-red.log,
raw/judges-batch79-outbuf.log, raw/judges-batch79-multidoc.log,
raw/judges-batch79-v8.log, raw/judges-batch79-pageclick.log,
raw/judges-batch79-forminput.log, raw/judges-batch79-pointersel.log,
raw/judges-batch79-citations.log, raw/judges-batch79-rg-help.log,
raw/judges-batch79-rg-selftest.log, raw/judges-batch79-wpt.log,
raw/judges-batch79-wpt.json, raw/judges-batch79-wpt.html,
raw/judges-batch79a-jsprims-grep.log (RED commit).

## Batch 80 — sem_text arena bytes resolve in named document

The SEMANTIC NAME-ARENA bytes (`sem_text[..]`, the arena
`ensure_semantic` clears then fills by appending each
projected record's accessible name — the exact concatenation
of the non-Engine records' name spans, record 0's title span
living in `text_buf` instead) had no named-document byte
read: batch 49 routed only the standing LENGTH (numeric op
61), batch 75 only the per-record name slices (text op 45),
and batches 76-79 routed the var() scratch, decoded-html
copy, stress and result buffers, so a host composing
page+chrome could measure either document's arena and read
its names one at a time yet never learn the arena's bytes —
offsets, order and gaps included — without switching
selection and re-deriving them record by record. New text
op 51 on `hokka_doc_state_op_text` answers the whole arena
(arg1 unused — the text-op-0 whole-document precedent), a
pure read that never builds (`ensure_semantic` is never
called — the op-61 precedent); a freshly loaded document
nobody has built yet answers "". `dom_reset` CLEARS
`sem_text` outright (core/dom.goose), so a closed document
answers "" (op 61 at 0) and only its next semantic build
restamps fresh bytes in that document. Text ops 0-50,
numeric ops 0/8/61 untouched. No `__hk_*` prim (#19,
grep-verified). Wired into multidoc-test.

Verified (Linux, bases 42719ec/ef7ae62): RED pre-fix RESULT
FAIL exit 1 (14 legs); semarena_route_doc RESULT PASS;
multidoc-test PASS (66 RESULT PASS legs, core_snapshot
unchanged afd8f0618564a522/4ca1509b333d7406/efd68a939062bed7);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (10/10 — plain `make
v8-judge` first hit a stale ~/.cache/tetik-target cargo
cache referencing renamed primitives.c/v8_abi.c, unrelated
to this change; rerun with the worktree target dir passes);
page-click exit 0; form-input ALL PASS; pointer-selection
all checks passed; citations 1694 PASS; regression_gate
--help exit 0 + --self-test PASS; WPT url (--hokka-only)
912/915, 3 failed, 0 crashed/timed_out (JSON identical to
batch 79 modulo the `hokka_duration_ms` key, verified
programmatically). Full regression_gate not re-run
(pre-existing m2_net denial failure since batch 51,
unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch80*.log. #206 stays
OPEN (variable-document stage remains). Not pushed to main.

Raw logs: raw/judges-batch80a-red.log,
raw/judges-batch80-semarena.log, raw/judges-batch80-multidoc.log,
raw/judges-batch80-v8.log, raw/judges-batch80-pageclick.log,
raw/judges-batch80-forminput.log, raw/judges-batch80-pointersel.log,
raw/judges-batch80-citations.log, raw/judges-batch80-rg-help.log,
raw/judges-batch80-rg-selftest.log, raw/judges-batch80-wpt.log,
raw/judges-batch80-wpt.json, raw/judges-batch80-wpt.html,
raw/judges-batch80a-jsprims-grep.log (RED commit).

## Batch 81 — text_buf arena bytes resolve in named document

The DOM TEXT-ARENA bytes (`text_buf[..]`, the arena the
parser, DOM mutation bodies and style collection append
every tag name, text run, attribute name/value, title/meta
span, doctype span and stylesheet token into — the exact
concatenation of every interned byte in append order, the
single arena nearly every other routed slice family indexes)
had no named-document byte read: batch 48 routed only the
standing LENGTH (numeric op 48), batches 70-75 routed only
the record slices pointing into it and batches 76-80 the
whole scratch/result buffers, so a host composing
page+chrome could measure either document's arena and audit
every slice's off/len yet never learn the arena's bytes —
offsets, order and gaps included — without switching
selection and re-deriving them record by record. New text
op 52 on `hokka_doc_state_op_text` answers the whole arena
(arg1 unused — the text-op-0 whole-document precedent), a
pure read that never re-parses or re-interns; unlike
`sem_text` (op 51) no build gate stands in front of it —
every parse appends, so a freshly loaded document answers
its standing arena (byte length == op 48, pinned here).
`dom_reset` CLEARS `text_buf` outright (core/dom.goose), so
a closed document answers "" (op 48 at 0) and only its next
parse restamps fresh bytes in that document. Text ops 0-51,
numeric ops 0/48 untouched. No `__hk_*` prim (#19,
grep-verified). Wired into multidoc-test.

Verified (Linux, bases 6e5ad0b/c0b5ada): RED pre-fix RESULT
FAIL exit 1 (7 legs); textbuf_route_doc RESULT PASS;
multidoc-test PASS (67 RESULT PASS legs, core_snapshot
unchanged afd8f0618564a522/4ca1509b333d7406/efd68a939062bed7);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (10/10);
page-click exit 0; form-input ALL PASS; pointer-selection
all checks passed; citations 1699 PASS; regression_gate
--help exit 0 + --self-test PASS; WPT url (--hokka-only)
912/915, 3 failed, 0 crashed/timed_out (JSON identical to
batch 80 modulo the `hokka_duration_ms` key, verified
programmatically). Full regression_gate not re-run
(pre-existing m2_net denial failure since batch 51,
unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch81*.log. #206 stays
OPEN (variable-document stage remains). Not pushed to main.

Raw logs: raw/judges-batch81a-red.log,
raw/judges-batch81-textbuf.log, raw/judges-batch81-multidoc.log,
raw/judges-batch81-v8.log, raw/judges-batch81-pageclick.log,
raw/judges-batch81-forminput.log, raw/judges-batch81-pointersel.log,
raw/judges-batch81-citations.log, raw/judges-batch81-rg-help.log,
raw/judges-batch81-rg-selftest.log, raw/judges-batch81-wpt.log,
raw/judges-batch81-wpt.json, raw/judges-batch81-wpt.html,
raw/judges-batch81a-jsprims-grep.log (RED commit).

## Batch 82 — css_buf arena bytes resolve in named document

The STYLESHEET-ARENA bytes (`css_buf[..]`, the arena the
parser appends every `<style>` body into and the append-css /
css-add bodies append into — stylesheet bytes plus a trailing
newline per append — the single arena every routed rule
slice indexes and every cascade re-reads) had no
named-document byte read: batch 48 routed only the standing
LENGTH (numeric op 49), batch 56 only the range words and
batch 70 only the per-rule selector/declaration slices
pointing into it, so a host composing page+chrome could
measure either document's arena and audit every slice at its
off/len yet never learn the arena's bytes — the raw
`p::before` spelling a selector slice strips, the `@layer`
wrapper braces a slice excludes, gaps and append order
included — without switching selection and re-deriving them
record by record. New text op 53 on
`hokka_doc_state_op_text` answers the whole arena (arg1
unused — the text-op-0 whole-document precedent), a pure
read that never re-parses; unlike `sem_text` (op 51) no
build gate stands in front of it — every parse appends, so a
freshly loaded document answers its standing arena (byte
length == op 49, page 58 / chrome 42 pinned here).
`dom_reset` CLEARS `css_buf` outright (core/dom.goose), so a
closed document answers "" (op 49 at 0) and only its next
parse restamps fresh bytes in that document. Text ops 0-52,
numeric ops 0/2/49/119-122 untouched. No `__hk_*` prim (#19,
grep-verified). Wired into multidoc-test.

Verified (Linux, bases 790bd66/83b06bb): RED pre-fix RESULT
FAIL exit 1 (14 legs); cssbuf_route_doc RESULT PASS;
multidoc-test PASS (68 RESULT PASS legs, core_snapshot
unchanged afd8f0618564a522/4ca1509b333d7406/efd68a939062bed7);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (10/10);
page-click exit 0; form-input ALL PASS; pointer-selection
all checks passed; citations 1704 PASS; regression_gate
--help exit 0 + --self-test PASS; WPT url (--hokka-only)
912/915, 3 failed, 0 crashed/timed_out (JSON identical to
batch 81 modulo duration keys, verified programmatically).
Full regression_gate not re-run (pre-existing m2_net denial
failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch82*.log. #206 stays
OPEN (variable-document stage remains). Not pushed to main.

Raw logs: raw/judges-batch82a-red.log,
raw/judges-batch82-cssbuf.log, raw/judges-batch82-multidoc.log,
raw/judges-batch82-v8.log, raw/judges-batch82-pageclick.log,
raw/judges-batch82-forminput.log, raw/judges-batch82-pointersel.log,
raw/judges-batch82-citations.log, raw/judges-batch82-rg-help.log,
raw/judges-batch82-rg-selftest.log, raw/judges-batch82-wpt.log,
raw/judges-batch82-wpt.json, raw/judges-batch82-wpt.html,
raw/judges-batch82a-jsprims-grep.log (RED commit).

## Batch 83 — grid_text arena bytes resolve in named document

The GRID-TEXT-ARENA bytes (`grid_text[..]`, the arena
`store_grid_text` appends the trimmed value bytes of every
applied grid declaration into — columns, rows, areas, area
name, with NO separator — the single arena every routed grid
slice indexes and grid placement re-reads) had no
named-document byte read: batch 49 routed only the standing
LENGTH (numeric op 57), batch 67 only the record words and
batch 72 only the per-record grid slices (text ops 34-37)
pointing into it, so a host composing page+chrome could
measure either document's arena and audit every slice's
off/len yet never learn the arena's bytes — declaration
order and tiling included — without switching selection and
re-deriving them record by record. New text op 54 on
`hokka_doc_state_op_text` answers the whole arena (arg1
unused — the text-op-0 whole-document precedent), a pure
read that never restyles; unlike `sem_text` (op 51) no
lazy-build gate stands in front of it — a freshly loaded
document has already cascaded during its load, so it answers
its standing arena (byte length == op 57, page 17 / chrome
13 pinned here; slices tile it at offsets 0/9/12 page,
0/3/10 chrome, probe-verified). `dom_reset` CLEARS
`grid_text` outright (core/dom.goose) and every recompute
restamps it, so a closed document answers "" (op 57 at 0)
and only its next cascade restamps fresh bytes in that
document. Text ops 0-53, numeric ops 0/1/57 untouched. No
`__hk_*` prim (#19, grep-verified). Wired into multidoc-test.

Verified (Linux, bases 15d9d78/0165715): RED pre-fix RESULT
FAIL exit 1 (14 legs); gridbuf_route_doc RESULT PASS;
multidoc-test PASS (69 RESULT PASS legs, core_snapshot
unchanged afd8f0618564a522/4ca1509b333d7406/efd68a939062bed7);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (10/10);
page-click exit 0; form-input ALL PASS; pointer-selection
all checks passed; citations 1709 PASS; regression_gate
--help exit 0 + --self-test PASS; WPT url (--hokka-only)
912/915, 3 failed, 0 crashed/timed_out (JSON identical to
batch 82 modulo duration keys, verified programmatically).
Full regression_gate not re-run (pre-existing m2_net denial
failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch83*.log. #206 stays
OPEN (variable-document stage remains). Not pushed to main.

Raw logs: raw/judges-batch83a-red.log,
raw/judges-batch83-gridbuf.log, raw/judges-batch83-multidoc.log,
raw/judges-batch83-v8.log, raw/judges-batch83-pageclick.log,
raw/judges-batch83-forminput.log, raw/judges-batch83-pointersel.log,
raw/judges-batch83-citations.log, raw/judges-batch83-rg-help.log,
raw/judges-batch83-rg-selftest.log, raw/judges-batch83-wpt.log,
raw/judges-batch83-wpt.json, raw/judges-batch83-wpt.html,
raw/judges-batch83a-jsprims-grep.log (RED commit),
raw/probe-batch83.c.

## Batch 84 — atom_bytes arena bytes resolve in named document

The ATOM-BYTES-ARENA bytes (`atom_bytes[..]`, the arena
`intern_atom` appends each newly interned name's bytes into —
the 52 well-known seeds first at every parse's
`init_document`, then custom names in encounter order, with NO
separator — the single arena every routed atom slice indexes
and `atom_slice` re-reads) had no named-document byte read:
batch 49 routed only the standing LENGTH (numeric op 63),
batch 58 only the span words (ops 157/158), batch 65 only the
bucket words (op 174) and batch 74 only the per-span slices
(text op 43) pointing into it, so a host composing page+chrome
could measure either document's arena and audit every span at
its start/len yet never learn the arena's bytes — intern
order and tiling included — without switching selection and
re-deriving them span by span. New text op 55 on
`hokka_doc_state_op_text` answers the whole arena (arg1
unused — the text-op-0 whole-document precedent), a pure
read that never interns or probes; unlike `sem_text` (op 51)
no lazy-build gate stands in front of it — a freshly loaded
document has already seeded and interned during its parse, so
it answers its standing arena (byte length == op 63, page
440 / chrome 442 pinned here; seed prefix == op 67 at 424 in
both; slices tile it at 53 contiguous spans, custom spans at
424/16 page and 424/18 chrome, probe-verified).
`dom_reset` CLEARS `atom_bytes` outright with
`atom_spans`/`atom_buckets` (core/dom.goose), so a closed
document answers "" (op 63 at 0) and only its next parse
restamps fresh bytes in that document; a routed recompute
re-cascades but never re-interns, so it restands the arena
exactly. Text ops 0-54, numeric ops 0/56/63/67 untouched. No
`__hk_*` prim (#19, grep-verified). Wired into multidoc-test.

Verified (Linux, bases 42272d7/cfb7668): RED pre-fix RESULT
FAIL exit 1 (15 legs); atombuf_route_doc RESULT PASS;
multidoc-test PASS (70 RESULT PASS legs, core_snapshot
unchanged afd8f0618564a522/4ca1509b333d7406/efd68a939062bed7);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (10/10);
page-click exit 0; form-input ALL PASS; pointer-selection
all checks passed; citations 1714 PASS; regression_gate
--help exit 0 + --self-test PASS; WPT url (--hokka-only)
912/915, 3 failed, 0 crashed/timed_out (JSON identical to
batch 83 modulo duration keys, verified programmatically).
Full regression_gate not re-run (pre-existing m2_net denial
failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch84*.log. #206 stays
OPEN (variable-document stage remains). Not pushed to main.

Raw logs: raw/judges-batch84a-red.log,
raw/judges-batch84-atombuf.log,
raw/judges-batch84-multidoc.log, raw/judges-batch84-v8.log,
raw/judges-batch84-pageclick.log,
raw/judges-batch84-forminput.log,
raw/judges-batch84-pointersel.log,
raw/judges-batch84-citations.log,
raw/judges-batch84-rg-help.log,
raw/judges-batch84-rg-selftest.log, raw/judges-batch84-wpt.log,
raw/judges-batch84-wpt.json, raw/judges-batch84-wpt.html,
raw/judges-batch84a-jsprims-grep.log (RED commit),
raw/probe-batch84.c, raw/judges-batch84-probe.log.

## Batch 85 — script_flags bytes resolve in named document

The SCRIPT-FLAGS column (`script_flags[..]`, one `u8` per
recorded script pushed in lockstep with `scripts` by the
parser — 1 when the element's `type` compares
case-insensitively to "module", else 0 — in
`collect_html_resources` / `parse_html_into_eng`,
core/html.goose) had no named-document whole-column read:
batch 16 routed the bits only elementwise (numeric op 28;
the selection-bound `hokka_script_is_module` beside it) and
batch 49 only the standing length (numeric op 60), so a host
composing page+chrome could count either document's flags
and read each bit one at a time yet never learn the column's
bytes — which scripts are modules, in order — without
switching selection and re-deriving them index by index.
New text op 56 on `hokka_doc_state_op_text` answers the
whole column (arg1 unused — the text-op-0 whole-document
precedent), a pure read that never re-parses; a freshly
loaded document has already recorded its scripts during its
parse, so it answers its standing column (byte length ==
op 60, page 4 / chrome 3 pinned here; flags {1,0,1,0} page
over module/classic/MODULE/src and {0,0,1} chrome over
classic/typed/src-module, probe-verified).
`dom_reset` CLEARS `script_flags` outright with `scripts`
(core/dom.goose), so a closed document answers "" (op 60 at
0) and only its next parse restamps fresh bytes in that
document; a routed recompute re-cascades but never
re-records, so it restands the column exactly; a pinned
set-code write (text op 12) swaps code bytes only and moves
no flag byte (probe-verified). Text ops 0-55, numeric ops
0/3/28/60 untouched. No `__hk_*` prim (#19, grep-verified).
Wired into multidoc-test.

Verified (Linux, bases d8626c0/94c9cd8): RED pre-fix RESULT
FAIL exit 1 (16 legs); scriptflags_route_doc RESULT PASS;
multidoc-test PASS (71 RESULT PASS legs, core_snapshot
unchanged afd8f0618564a522/4ca1509b333d7406/efd68a939062bed7);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (10/10);
page-click exit 0; form-input ALL PASS; pointer-selection
all checks passed; citations 1719 PASS; regression_gate
--help exit 0 + --self-test PASS; WPT url (--hokka-only)
912/915, 3 failed, 0 crashed/timed_out (JSON identical to
batch 84 modulo duration keys, verified programmatically).
Full regression_gate not re-run (pre-existing m2_net denial
failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch85*.log. #206 stays
OPEN (variable-document stage remains). Not pushed to main.

Raw logs: raw/judges-batch85a-red.log,
raw/judges-batch85-scriptflags.log,
raw/judges-batch85-multidoc.log, raw/judges-batch85-v8.log,
raw/judges-batch85-pageclick.log,
raw/judges-batch85-forminput.log,
raw/judges-batch85-pointersel.log,
raw/judges-batch85-citations.log,
raw/judges-batch85-rg-help.log,
raw/judges-batch85-rg-selftest.log, raw/judges-batch85-wpt.log,
raw/judges-batch85-wpt.json, raw/judges-batch85-wpt.html,
raw/judges-batch85a-jsprims-grep.log (RED commit),
raw/probe-batch85.c, raw/judges-batch85-probe.log,
raw/cmp-batch85.py.

## Batch 86 — raw viewport_w milli-px resolves in named document

The RAW viewport-width stamp (`Engine.viewport_w`, default
900.0, floored at 900.0 by the legacy load bodies when the
width is <= 64.0, stamped verbatim by routed layout/recompute)
had no named-document milli word: batch 29 routed only the
struct pair `hokka_viewport_op` (width + height through
`viewport_height_px`, whose 700.0 fallback hides a raw
non-positive height stamp — the batch-52 lesson), batch 52
routed the RAW height word (numeric op 92), and the
selection-bound scene JSON carried only the i32-truncated
width of the selected document, so a host composing
page+chrome under one selection could read back the pair it
stamped yet never learn either document's raw width word
without switching selection and reading truncated JSON. New
numeric op 190 on `hokka_doc_state_op` answers
`(eng.viewport_w * 1000.0) as u64` (arg1/arg2/arg_bytes
unused — the op-92 precedent), a pure read that never
relayouts or restamps; a freshly loaded document has already
stamped its width during its load, so it answers its standing
word (page 800000 at legacy 800.0, chrome 1024000 at legacy
1024.0; fractional routed moves 1200250 / 400500, probe-
verified). `dom_reset` never touches `viewport_w` (host
contract config outlives documents — the batch-34
`budget_bytes` idiom; the height twin op 92 behaves
identically), so a closed document keeps answering its last
stamp and only an explicit width-carrying route restamps it
in that document; a sub-64 legacy load stamps the 900.0
floor (900000) in that document only. Numeric ops 0/27/92 and
the batch-29 pair untouched. No `__hk_*` prim (#19,
grep-verified). Wired into multidoc-test.

Verified (Linux, bases b926560/58c5ffd): RED pre-fix RESULT
FAIL exit 1 (22 legs); viewportwidth_route_doc RESULT PASS;
multidoc-test PASS (72 RESULT PASS legs, core_snapshot
unchanged afd8f0618564a522/4ca1509b333d7406/efd68a939062bed7);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (10/10);
page-click exit 0; form-input ALL PASS; pointer-selection
all checks passed; citations 1724 PASS; regression_gate
--help exit 0 + --self-test PASS; WPT url (--hokka-only)
912/915, 3 failed, 0 crashed/timed_out (JSON identical to
batch 85 modulo duration keys, verified programmatically).
Full regression_gate not re-run (pre-existing m2_net denial
failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch86*.log. #206 stays
OPEN (variable-document stage remains). Not pushed to main.

Raw logs: raw/judges-batch86a-red.log,
raw/judges-batch86-viewportwidth.log,
raw/judges-batch86-multidoc.log, raw/judges-batch86-v8.log,
raw/judges-batch86-pageclick.log,
raw/judges-batch86-forminput.log,
raw/judges-batch86-pointersel.log,
raw/judges-batch86-citations.log,
raw/judges-batch86-rg-help.log,
raw/judges-batch86-rg-selftest.log, raw/judges-batch86-wpt.log,
raw/judges-batch86-wpt.json, raw/judges-batch86-wpt.html,
raw/judges-batch86a-jsprims-grep.log (RED commit),
raw/judges-batch86-build.log.

Batch 87 (this commit, bases 7e4ca54/55148ac): the per-document
ledger components on `hokka_doc_state_op` (ops 191-194, numeric).
Batch 16 had routed the per-document ledger TOTAL (op 19) and the
stage-3 `hokka_ledger_doc_bytes` the core total, but the four
components of `engine_core_bytes` (core/lifecycle.goose:
dom nodes*56+slots*12+attrs*16, text text_buf+css_buf+grid_text+
sem_text, ir scene*76+semantic*32+styles*88, image
`adopted_image_bytes`) were serialised only by the
selection-bound ledger JSON (`ledger_to_json`, text op 10 —
restamps the SELECTED document's `out_buf`) or re-derivable from
routed lengths (ops 0/46/47/48/49/57/61, op 1 — but op 8 BUILDS
the IR it counts, and the image figure nowhere else at all). Ops
191-194 answer the four components by DOCUMENT, keyed by nothing
(arg1/arg2/arg_bytes unused, the op-92/op-190 precedent), pure
reads (never a format, build, restamp, or dirty stamp; op 193
counts the STANDING semantic length, never an
`ensure_semantic` build — the op-8 contrast pinned in the
judge). Residue: a closed document answers the raw component
arithmetic (0/0/88/0 for the reset-seeded default style slot)
while `hokka_ledger_doc_bytes` keeps its stage-3 0 on the closed
document (pinned, not repaired). Ops 0-190 untouched. No
`__hk_*` prim (#19, grep-verified). Wired into multidoc-test.

Verified (Linux, bases 7e4ca54/55148ac): RED pre-fix RESULT FAIL
exit 1 (12 legs); ledger_docs_route_doc RESULT PASS;
multidoc-test PASS (73 RESULT PASS legs, core_snapshot unchanged
afd8f0618564a522/4ca1509b333d7406/efd68a939062bed7); v8-judge ALL
V0 REAL-V8 JUDGES PASSED (10/10); page-click exit 0; form-input
ALL PASS; pointer-selection all checks passed; citations 1730
PASS; regression_gate --help exit 0 + --self-test PASS; WPT url
(--hokka-only) 912/915, 3 failed, 0 crashed/timed_out (JSON
identical to batch 86 modulo duration keys, verified
programmatically). Full regression_gate not re-run (pre-existing
m2_net denial failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch87*.log. #206 stays OPEN
(variable-document stage remains). Not pushed to main.

Raw logs: raw/judges-batch87a-red.log,
raw/judges-batch87-ledger.log, raw/judges-batch87-multidoc.log,
raw/judges-batch87-v8.log, raw/judges-batch87-pageclick.log,
raw/judges-batch87-forminput.log,
raw/judges-batch87-pointersel.log,
raw/judges-batch87-citations.log,
raw/judges-batch87-rg-help.log,
raw/judges-batch87-rg-selftest.log, raw/judges-batch87-wpt.log,
raw/judges-batch87-wpt.json, raw/judges-batch87-wpt.html,
raw/judges-batch87a-jsprims-grep.log (RED commit),
raw/judges-batch87-build.log.

## Batch 88 — Attr-family directed fields (ns/name_atom) resolve in named document

The two DIRECTED fields of `Attr` (`ns`, `name_atom`) had
named-document reads only for the plain pool (batch 59,
ops 163/164); batch 58 routed only the four OFFSET fields
(name_off/name_len/val_off/val_len, ops 133-156) of the six
directed siblings (ext_css, font_faces, scripts, css_layers,
css_var_names, css_var_vals), so a host composing page+chrome
under one selection could audit either document's directed
offsets and its plain pool's ns/atom yet never learn a
directed record's namespace or atom without switching
selection. New numeric ops 195-206 on `hokka_doc_state_op`
answer the six (ns, name_atom) pairs keyed by record index
(the batch-16 op-28 / batch-53..87 precedent; record-keyed,
never handle-keyed), pure reads (never an intern or
re-parse): ns as the batch-59 word (None 0 / XLink 1 / Xml 2 /
Xmlns 3 via the new `attr_ns_word` helper beside
`semantic_role_word`), name_atom as the RAW word. Every
reachable directed writer stamps the declared defaults
(probe-verified: scripts in collect_html_resources /
parse_html_into_eng, ext_css in record_element_meta,
font_faces in parse_font_face_src, css_layers in
intern_css_layer, css-var rows in collect_node_css_vars —
core/html.goose, core/css.goose), so live directed records
answer 0 / NONE_U32; the plain pool stands in pinned contrast
inside the judge (parser interns + stamps the xlink ns via
tb_set_attr; set_attr relocates a non-tail window and never
interns an appended name, while an appended SEEDED name
carries its seed atom). Residue: `dom_reset` clears
ext_css/font_faces/scripts/css_layers (directed reads answer
the out-of-range 0) while the css-var rows keep their
batch-48 residue (directed reads still answer 0/NONE_U32 into
the cleared arena). Ops 0-194 untouched. No `__hk_*` prim
(#19, grep-verified). Wired into multidoc-test. An earlier
scene_z/line_items draft was withdrawn before commit: both
families clear at every layout_document end and no routed
export pauses layout mid-pass, so nonzero standing values are
unreachable and a rest-state judge cannot go RED (probe
evidence raw/probe-batch88*.log).

Verified (Linux, bases 6ce84bf/ef7334d): RED pre-fix RESULT
FAIL exit 1 (13 legs, all directed-word legs; pinned
plain-pool/set_attr legs pass pre-fix); attrdirected_route_doc
RESULT PASS; multidoc-test PASS (74 RESULT PASS legs,
core_snapshot unchanged afd8f0618564a522/4ca1509b333d7406/efd68a939062bed7);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (10/10);
page-click exit 0; form-input ALL PASS; pointer-selection
all checks passed; citations 1735 PASS; regression_gate
--help exit 0 + --self-test PASS; WPT url (--hokka-only)
912/915, 3 failed, 0 crashed/timed_out (JSON identical to
batch 87 modulo duration keys, verified programmatically).
Full regression_gate not re-run (pre-existing m2_net denial
failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch88*.log. #206 stays
OPEN (variable-document stage remains). Not pushed to main.

Raw logs: raw/judges-batch88a-red.log,
raw/judges-batch88-attrdirected.log,
raw/judges-batch88-multidoc.log, raw/judges-batch88-v8.log,
raw/judges-batch88-pageclick.log,
raw/judges-batch88-forminput.log,
raw/judges-batch88-pointersel.log,
raw/judges-batch88-citations.log,
raw/judges-batch88-rg-help.log,
raw/judges-batch88-rg-selftest.log, raw/judges-batch88-wpt.log,
raw/judges-batch88-wpt.json, raw/judges-batch88-wpt.html,
raw/judges-batch88a-jsprims-grep.log (RED commit),
raw/judges-batch88-build.log, raw/cmp-batch88.py,
raw/cmp-batch88.log, raw/probe-batch88*.c/log.

## Batch 89 — pure standing semantic count resolves in named document

The STANDING `semantic.len` had no pure named-document read:
batch 16's numeric op 8 CALLS `ensure_semantic` before
answering (restyling when `style_dirty`, re-projecting when
`semantic_dirty`) — the legacy selection-bound
`hokka_semantic_count` likewise — so a host composing
page+chrome under one selection could not ask whether the other
document already holds a built Semantic IR, or how large it
stands, without BUILDING it (restyling, re-projecting and
clearing the very state it wanted to audit). Batch 66's record
fields (ops 175-184), batch 80's name arena (text op 51) and
batch 87's fused IR component (op 193, charging
`semantic.len * 32`) all read the standing length but none
answers it alone. New numeric op 207 on `hokka_doc_state_op`
answers `eng.semantic.len` keyed by nothing (arg1/arg2/
arg_bytes unused — the op-92/op-190 precedent), a PURE read
that never builds, restyles or dirties (the op-61/op-193
precedent; probe-verified: freshly loaded documents stand at
0 with `semantic_dirty` set while op 8 builds page 5 / chrome
3 on the same fixtures; a `set_attr` mutation re-dirties
style+semantic but leaves the standing records/arena intact,
so op 207 answers the stale count until a consumer rebuilds).
`dom_reset` clears `semantic` outright (core/dom.goose), so a
closed document answers 0 (op 37 distinguishes it from a
built document; no writer produces a built-empty table —
`ensure_semantic` always pushes the record-0 Engine node when
a root stands) and only its next consumer build restamps
records in that document. Ops 0-206 untouched (op 8 keeps
BUILDING — pinned, with the legacy count). No `__hk_*` prim
(#19, grep-verified). Wired into multidoc-test.

Verified (Linux, bases 10b96a9/92ec603): RED pre-fix RESULT
FAIL exit 1 (23 legs, all op-207 legs; pinned legs pass);
semcount_route_doc RESULT PASS; multidoc-test PASS (75 RESULT
PASS legs, core_snapshot unchanged
afd8f0618564a522/4ca1509b333d7406/efd68a939062bed7); v8-judge
ALL V0 REAL-V8 JUDGES PASSED (10/10); page-click exit 0;
form-input ALL PASS; pointer-selection all checks passed;
citations 1740 PASS; regression_gate --help exit 0 +
--self-test PASS; WPT url (--hokka-only) 912/915, 3 failed,
0 crashed/timed_out (JSON identical to batch 88 modulo
duration keys, verified programmatically). Full
regression_gate not re-run (pre-existing m2_net denial
failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch89*.log. #206 stays
OPEN (variable-document stage remains). Not pushed to main.

Raw logs: raw/judges-batch89a-red.log,
raw/judges-batch89-semcount.log, raw/judges-batch89-multidoc.log,
raw/judges-batch89-v8.log, raw/judges-batch89-pageclick.log,
raw/judges-batch89-forminput.log, raw/judges-batch89-pointersel.log,
raw/judges-batch89-citations.log, raw/judges-batch89-rg-help.log,
raw/judges-batch89-rg-selftest.log, raw/judges-batch89-wpt.log,
raw/judges-batch89-wpt.json, raw/judges-batch89-wpt.html,
raw/judges-batch89a-jsprims-grep.log (RED commit),
raw/judges-batch89-build.log, raw/cmp-batch89.py,
raw/cmp-batch89.log, raw/probe-batch89.c/log.

## Batch 90 — per-document ledger core total + adopted-image count resolve in named document

The ledger's two headline figures had no read on the batch-16
numeric multiplex: batch 87 routed the four COMPONENTS of
`engine_core_bytes` (ops 191-194), but the core TOTAL rides only
fused op 19 (`ledger_total_bytes`: the selected engine's core +
the chrome document's core + tab GPU bytes — both fused under
page selection, chrome alone under chrome selection) and the
pre-multiplex stage-3 export `hokka_ledger_doc_bytes`, which is
not on the multiplex at all and gates a closed document to 0
(`nodes.len == 0`) while the raw components answer the reset
residue (0/0/88/0, batch 87, deliberately not repaired). New
numeric op 208 on `hokka_doc_state_op` answers that same gated
total in the named document (keyed by nothing — the op-92/op-190
precedent), byte-equal to the op191+192+193+194 sum on a live
document, and op 209 answers the adopted-image COUNT under the
exact `adopted_image_bytes` gate (img_id/nat_w/nat_h nonzero) —
the count twin batch 87 left unanswered, since op 194's bytes
cannot distinguish "none adopted" from "adopted at zero bytes".
Both reads are PURE (never a format, build, restamp, or dirty
stamp; probe-verified: fresh loads answer page 1576 / chrome
1273 with op 193 still charging the unbuilt 516, op-8 builds
restamp to 1674/1370, `hokka_image_set_meta` adoption moves count
and total by exactly the op-194 delta (+1600/+100) in the stamped
document only, out-of-range stamps move nothing, zero-dimension
restamps un-adopt from the count side, `dom_reset` closes to
gated 0 while op 19 still charges the 88-byte residue — pinned,
not repaired). Ops 0-207 untouched (op 19 keeps FUSING — pinned
per selection, with the legacy total export). No `__hk_*` prim
(#19, grep-verified). Wired into multidoc-test.

Verified (Linux, bases c3606c3/9d71714): RED pre-fix RESULT
FAIL exit 1 (25 legs, all op-208/209 legs; pinned legs pass);
ledgercore_route_doc RESULT PASS; multidoc-test PASS (76 RESULT
PASS legs, core_snapshot unchanged
afd8f0618564a522/4ca1509b333d7406/efd68a939062bed7); v8-judge
ALL V0 REAL-V8 JUDGES PASSED (10/10); page-click exit 0;
form-input ALL PASS; pointer-selection all checks passed;
citations 1746 PASS; regression_gate --help exit 0 +
--self-test PASS; WPT url (--hokka-only) 912/915, 3 failed,
0 crashed/timed_out (JSON identical to batch 89 modulo duration
keys, verified programmatically). Full regression_gate not
re-run (pre-existing m2_net denial failure since batch 51,
unrelated). Evidence: docs/evidence/issue-206/raw/judges-batch90*.log.
#206 stays OPEN (variable-document stage remains). Not pushed
to main.

Raw logs: raw/judges-batch90a-red.log,
raw/judges-batch90-ledgercore.log, raw/judges-batch90-multidoc.log,
raw/judges-batch90-v8.log, raw/judges-batch90-pageclick.log,
raw/judges-batch90-forminput.log, raw/judges-batch90-pointersel.log,
raw/judges-batch90-citations.log, raw/judges-batch90-rg-help.log,
raw/judges-batch90-rg-selftest.log, raw/judges-batch90-wpt.log,
raw/judges-batch90-wpt.json, raw/judges-batch90-wpt.html,
raw/judges-batch90a-jsprims-grep.log (RED commit),
raw/judges-batch90-build.log, raw/cmp-batch90.py,
raw/cmp-batch90.log, raw/probe-batch90.c/log.

## Batch 91 — per-document tab GPU total + failed-image count resolve in named document

The ledger's tab GPU-byte figure and the image records' failed
count had no aggregate read on the batch-16 numeric multiplex:
batch 16 routed only the FUSED ledger total (op 19,
`ledger_total_bytes`: the selected engine's core + the chrome
document's core + the SELECTED engine's tab `gpu_bytes` sum —
under page selection the tab term is page's tabs, under chrome
selection chrome's tabs), the id-keyed per-tab probes (op 13,
batch-69 record ops 185-189) and the selection-bound ledger
JSON (`ledger_to_json`, text op 10 — restamping the selected
document's `out_buf`); a host composing page+chrome under one
selection could learn either document's core only by
subtracting a tab figure it could not read per document, and
the failed count was readable only record by record (batch-55
op 117, keyed by index). New numeric op 210 on
`hokka_doc_state_op` answers the standing `tabs[i].gpu_bytes`
sum of the named document (keyed by nothing — the op-92/op-190
precedent), the exact term op 19 folds in for the selected
engine, and op 211 answers the failed-image COUNT under no
gate term (`failed != 0` — the exact word op 117 reports), so a
failed record stamped with adopted-looking dimensions counts
under op 211 AND batch-90 op 209, whose gate has no `failed`
term (pinned overlap, never repaired). Both reads are PURE
(never a register, transition, restamp, format, or dirty
stamp; probe-verified: fresh loads answer 0/0, routed
register/restamp move the total in the stamped document only
(page 1000/2000 registered, restamp to 1500: 3500), freezing
page tab 1 zeroes its bytes (3500 -> 2000, fused op 19 falls
by exactly 1500: 7832 -> 6332 on this judge's fixtures),
routed image-op-4 failed stamps move the count in the stamped
document only (page failed-zero 0 -> 1, an adopted stamp
leaves it, a failed+adopted-shaped restamp leaves it at 1
while op 209 climbs to 2; chrome failed-zero 0 -> 1),
out-of-range stamps move nothing, and `dom_reset` closes the
count side to 0 while the tab total KEEPS its last figure
(tabs outlive documents — the batch-47 idiom; registration
after reset continues dense minting in that document only,
9000/3). Ops 0-209 untouched (op 19 keeps FUSING — pinned per
selection, with the legacy total export; op 19 now decomposes
for either selection as op208(page)+op208(chrome)+op210(page)
under page selection and op208(chrome)+op210(chrome) under
chrome selection). No `__hk_*` prim (#19, grep-verified).
Wired into multidoc-test. One judge correction folded in
during GREEN (fixture bug, core correct throughout, verified
by direct reads of ops 208/19/191-194 on both fixtures): the
judge's titles are each one byte shorter than the probe's, so
the fresh cores stand at page 1363 / chrome 1269 (fused 2632,
pre-freeze 7832) rather than the probe's 1364/1270 (2634/7834).

Verified (Linux, bases 7d4417f/09ce202): RED pre-fix RESULT
FAIL exit 1 (18 legs, all op-210/211 legs + the fresh fused
pin; pinned legs pass); tabgpu_route_doc RESULT PASS;
multidoc-test PASS (77 RESULT PASS legs, core_snapshot
unchanged afd8f0618564a522/4ca1509b333d7406/efd68a939062bed7);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (10/10); page-click
exit 0; form-input ALL PASS; pointer-selection all checks
passed; citations 1754 PASS; regression_gate --help exit 0 +
--self-test PASS; WPT url (--hokka-only) 912/915, 3 failed,
0 crashed/timed_out (JSON identical to batch 90 modulo
duration keys, verified programmatically). Full
regression_gate not re-run (pre-existing m2_net denial
failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch91*.log. #206 stays
OPEN (variable-document stage remains). Not pushed to main.

Raw logs: raw/judges-batch91a-red.log,
raw/judges-batch91-tabgpu.log, raw/judges-batch91-multidoc.log,
raw/judges-batch91-v8.log, raw/judges-batch91-pageclick.log,
raw/judges-batch91-forminput.log, raw/judges-batch91-pointersel.log,
raw/judges-batch91-citations.log, raw/judges-batch91-rg-help.log,
raw/judges-batch91-rg-selftest.log, raw/judges-batch91-wpt.log,
raw/judges-batch91-wpt.json, raw/judges-batch91-wpt.html,
raw/judges-batch91a-jsprims-grep.log (RED commit),
raw/judges-batch91-build.log, raw/cmp-batch91.py,
raw/cmp-batch91.log, raw/probe-batch91.c/log.

## Batch 92 — per-document decoded-image bytes + count resolve in named document

The decoded-image figures had no aggregate read on the batch-16
numeric multiplex: batch 87 routed the natural-dims adopted
bytes (op 194, `nat_w*nat_h*4` under the img_id/nat_w/nat_h gate),
batch 90 its COUNT (op 209) and batch 91 the failed COUNT
(op 211), but neither document's DECODED pixel count
(`dec_w*dec_h*4`, the words ops 115/116 report per record) was
answered anywhere — a host decoding smaller than natural (the
layout copy sizes its box from `dec_w`/`dec_h` when stamped)
could not tell "decoded at natural size" from "decoded smaller"
from op 194 alone, nor "decoded pixels stand" from "adopted at
zero decoded bytes". New numeric op 212 on
`hokka_doc_state_op` answers the sum of `dec_w*dec_h*4` over the
records passing the exact `adopted_image_bytes` gate (NO
`failed` term, NO `dec` term — pinned), and op 213 the count of
gate-passing records whose decoded dims are BOTH nonzero. Both
reads are PURE (never a decode, restamp, format, or dirty
stamp; probe-verified: fresh loads answer 0/0, routed image-op-4
stamps move them in the stamped document only — page adopted
10x40: 1600/1, restamp 20x10: 800/1, restamp nat 20x10 dec 5x8:
160/1 while op 194 stays 800, the nat!=dec discriminator;
failed+adopted-shaped dec 3x7: 244/2 while op 211 1, the
pinned overlap; restamp dec 0x9: 160/1 while op 209 stays 2 and
op 194 stays 900 — dec_h alone does not count; chrome nat 4x4
dec 2x6: 48/1 with op 194 64; out-of-range stamps move nothing;
`dom_reset` clears the records to gated 0/0). Ops 0-211
untouched (op 194 keeps charging natural dims — pinned). No
`__hk_*` prim (#19, grep-verified). Wired into multidoc-test.

Verified (Linux, bases 692bc9d/eab6778): RED pre-fix RESULT
FAIL exit 1 (11 legs, all op-212/213 legs; pinned legs pass);
decimg_route_doc RESULT PASS; multidoc-test PASS (78 RESULT
PASS legs, core_snapshot unchanged
afd8f0618564a522/4ca1509b333d7406/efd68a939062bed7); v8-judge
ALL V0 REAL-V8 JUDGES PASSED (10/10); page-click exit 0;
form-input ALL PASS; pointer-selection all checks passed;
citations 1761 PASS; regression_gate --help exit 0 +
--self-test PASS; WPT url (--hokka-only) 912/915, 3 failed,
0 crashed/timed_out (JSON identical to batch 91 modulo
duration keys, verified programmatically). Full
regression_gate not re-run (pre-existing m2_net denial
failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch92*.log. #206 stays
OPEN (variable-document stage remains). Not pushed to main.

Raw logs: raw/judges-batch92a-red.log,
raw/judges-batch92-decimg.log, raw/judges-batch92-multidoc.log,
raw/judges-batch92-v8.log, raw/judges-batch92-pageclick.log,
raw/judges-batch92-forminput.log, raw/judges-batch92-pointersel.log,
raw/judges-batch92-citations.log, raw/judges-batch92-rg-help.log,
raw/judges-batch92-rg-selftest.log, raw/judges-batch92-wpt.log,
raw/judges-batch92-wpt.json, raw/judges-batch92-wpt.html,
raw/judges-batch92a-jsprims-grep.log (RED commit),
raw/judges-batch92-build.log, raw/cmp-batch92.py,
raw/cmp-batch92.log, raw/probe-batch92.c/log.

## Batch 93 — per-document failed-image bytes (natural + decoded) resolve in named document

The failed-image BYTE figures had no aggregate read on the
batch-16 numeric multiplex: batch 87 routed the natural-dims
adopted bytes (op 194, `nat_w*nat_h*4` under the
img_id/nat_w/nat_h gate), batch 90 its COUNT (op 209), batch
91 the failed COUNT (op 211, `failed != 0` under no other
term) and batch 92 the decoded-dims twins (ops 212/213), but
neither document's FAILED bytes — `nat_w*nat_h*4` /
`dec_w*dec_h*4` summed over the records op 211 counts — was
answered anywhere: a host auditing a failed decode's cost
could count the failed records and walk their per-record
words (ops 113-118) yet never learn how many pixels THIS
document's failed records were stamped at, because op 194's
bytes fuse failed and succeeded records under the adopted
gate (which has NO `failed` term — the pinned overlap) and
op 212 likewise. New numeric ops 214/215 on
`hokka_doc_state_op` answer the natural- and decoded-dims
byte sums over the records passing the exact
`failed_image_count` gate (NO `img_id` term, NO nat term, NO
dec term — pinned). Both reads are PURE (never a decode,
restamp, format, or dirty stamp; probe-verified: fresh loads
answer 0/0, an adopted not-failed stamp leaves them at 0/0
while op 194/212 answer 800/160 — the failed-gate control,
routed image-op-4 stamps otherwise move them in the stamped
document only — page failed nat 5x5 dec 3x7: 100/84 while
op 194/212 answer 900/244, the nat!=dec discriminator and the
pinned overlap; restamp dec 0x9: 100/0 while op 209 stays 2 —
dec_w 0 zeroes the op-215 term only; restamp failed img_id 0
nat 9x1 dec 0x9: 36/0 while op 194 falls to 800 and op 211
stays 1, the img_id separation; restamp idx 0 to failed:
836/160 while op 194/212 stay pinned 800/160; chrome failed
nat 4x4 dec 2x6: 64/48 with op 194/212 at 64/48;
out-of-range stamps move nothing; `dom_reset` clears the
records to gated 0/0). Ops 0-213 untouched (ops 194/212 keep
charging adopted-gate records — pinned). No `__hk_*` prim
(#19, grep-verified). Wired into multidoc-test.

Verified (Linux, bases e924790/985f66b): RED pre-fix RESULT
FAIL exit 1 (10 legs, all op-214/215 legs; fresh/selection/
adopted-control/legacy pins pass); failimg_route_doc RESULT
PASS; multidoc-test PASS (79 RESULT PASS legs, core_snapshot
unchanged afd8f0618564a522/4ca1509b333d7406/
efd68a939062bed7); v8-judge ALL V0 REAL-V8 JUDGES PASSED
(10/10); page-click exit 0; form-input ALL PASS;
pointer-selection all checks passed; citations 1768 PASS;
regression_gate --help exit 0 + --self-test PASS; WPT url
(--hokka-only) 912/915, 3 failed, 0 crashed/timed_out (JSON
identical to batch 92 modulo duration keys, verified
programmatically). Full regression_gate not re-run
(pre-existing m2_net denial failure since batch 51,
unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch93*.log. #206 stays
OPEN (variable-document stage remains). Not pushed to main.

Raw logs: raw/judges-batch93a-red.log,
raw/judges-batch93-failimg.log, raw/judges-batch93-multidoc.log,
raw/judges-batch93-v8.log, raw/judges-batch93-pageclick.log,
raw/judges-batch93-forminput.log, raw/judges-batch93-pointersel.log,
raw/judges-batch93-citations.log, raw/judges-batch93-rg-help.log,
raw/judges-batch93-rg-selftest.log, raw/judges-batch93-wpt.log,
raw/judges-batch93-wpt.json, raw/judges-batch93-wpt.html,
raw/judges-batch93a-jsprims-grep.log (RED commit),
raw/judges-batch93-build.log, raw/cmp-batch93.py,
raw/cmp-batch93.log, raw/probe-batch93.c/log.

## Batch 94 — per-document failed decoded-image count resolves in named document

The failed DECODED-image COUNT had no aggregate read on the
batch-16 numeric multiplex: batch 87 routed the natural-dims
adopted bytes (op 194, `nat_w*nat_h*4` under the
img_id/nat_w/nat_h gate), batch 90 its COUNT (op 209), batch
91 the failed COUNT (op 211, `failed != 0` under no other
term), batch 92 the decoded-dims twins for the ADOPTED family
(ops 212/213) and batch 93 the failed-family BYTES (ops
214/215), but neither document's FAILED decoded count — the
records passing the exact failed gate whose decoded dims are
BOTH nonzero — was answered anywhere: a host auditing a failed
decode's cost could count the failed records (op 211) and sum
their decoded bytes (op 215) yet never distinguish "failed,
decoded pixels stand" from "failed at zero decoded bytes",
because op 215's byte sum gives a zero-width failed record a
zero term indistinguishable from no record, and op 213 counts
only adopted-gate records (a failed record at img_id 0 falls
out of op 213 while still standing decoded). New numeric op
216 on `hokka_doc_state_op` answers the count of records
passing the exact `failed_image_count` gate (NO `img_id` term,
NO nat term — pinned) whose decoded dims are BOTH nonzero —
the count twin of op 215, exactly as op 213 twins op 209 on
the adopted gate. The read is PURE (never a decode, restamp,
format, or dirty stamp; probe-verified: fresh loads answer 0,
an adopted not-failed stamp leaves it at 0 while op 213
answers 1 — the failed-gate control, routed image-op-4 stamps
otherwise move it in the stamped document only — page failed
nat 5x5 dec 3x7: 1 while op 211/214/215 answer 1/100/84 and
op 194/212 answer 900/244, the pinned overlap; restamp dec
0x9: 0 while op 211 stays 1 and op 214 stays 100 — dec_w 0
zeroes the count term only; restamp dec 4x0: 0 while op 211
stays 1 — dec_h 0 likewise; restamp failed img_id 0 nat 9x1
dec 2x3: 1 while op 194 falls to 800 and op 211 stays 1, the
img_id separation; restamp idx 0 to failed: 2 while
op 194/212/213 stay pinned 800/160/1; chrome failed nat 4x4
dec 2x6: 1 with op 194/212 at 64/48; out-of-range stamps move
nothing; `dom_reset` clears the records to gated 0). Ops
0-215 untouched (ops 211/213/215 keep their gates — pinned).
No `__hk_*` prim (#19, grep-verified). Wired into multidoc-test.

Verified (Linux, bases ad0797f/1d4356b): RED pre-fix RESULT
FAIL exit 1 (9 legs, all op-216 legs; fresh/selection/
adopted-control/dec0x9/dec4x0/legacy pins pass);
faildec_route_doc RESULT PASS; multidoc-test PASS (80 RESULT
PASS legs, core_snapshot unchanged
afd8f0618564a522/4ca1509b333d7406/efd68a939062bed7); v8-judge
ALL V0 REAL-V8 JUDGES PASSED (10/10); page-click exit 0;
form-input ALL PASS; pointer-selection all checks passed;
citations 1775 PASS; regression_gate --help exit 0 +
--self-test PASS; WPT url (--hokka-only) 912/915, 3 failed,
0 crashed/timed_out (JSON identical to batch 93 modulo
duration keys, verified programmatically). Full
regression_gate not re-run (pre-existing m2_net denial
failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch94*.log. #206 stays
OPEN (variable-document stage remains). Not pushed to main.

Raw logs: raw/judges-batch94a-red.log,
raw/judges-batch94-faildec.log, raw/judges-batch94-multidoc.log,
raw/judges-batch94-v8.log, raw/judges-batch94-pageclick.log,
raw/judges-batch94-forminput.log, raw/judges-batch94-pointersel.log,
raw/judges-batch94-citations.log, raw/judges-batch94-rg-help.log,
raw/judges-batch94-rg-selftest.log, raw/judges-batch94-wpt.log,
raw/judges-batch94-wpt.json, raw/judges-batch94-wpt.html,
raw/judges-batch94a-jsprims-grep.log (RED commit),
raw/judges-batch94-build.log, raw/cmp-batch94.py,
raw/cmp-batch94.log, raw/probe-batch94.c/log.

## Batch 95 — per-document failed natural-image count resolves in named document

The failed NATURAL-image COUNT had no aggregate read on the
batch-16 numeric multiplex: batch 87 routed the natural-dims
adopted bytes (op 194, `nat_w*nat_h*4` under the
img_id/nat_w/nat_h gate), batch 90 its COUNT (op 209), batch
91 the failed COUNT (op 211, `failed != 0` under no other
term), batch 92 the decoded-dims twins for the ADOPTED family
(ops 212/213), batch 93 the failed-family BYTES (ops 214/215)
and batch 94 the failed family's DECODED count (op 216,
failed gate PLUS both dec dims nonzero), but neither
document's FAILED natural count — the records passing the
exact failed gate whose natural dims are BOTH nonzero — was
answered anywhere: a host auditing a failed decode's cost
could count the failed records (op 211) and sum their natural
bytes (op 214) yet never distinguish "failed, natural dims
stamped" from "failed at zero natural bytes", because op
214's byte sum gives a zero-width failed record a zero term
indistinguishable from no record, and op 209 counts only
adopted-gate records (img_id/nat_w/nat_h nonzero — a failed
record at img_id 0 falls out of op 209 while still standing
at natural dims). New numeric op 217 on
`hokka_doc_state_op` answers the count of records passing
the exact `failed_image_count` gate (NO `img_id` term, NO
dec term — pinned) whose natural dims are BOTH nonzero —
the count twin of op 214, exactly as op 216 twins op 215 on
the decoded dims. The read is PURE (never a decode, restamp,
format, or dirty stamp; probe-verified: fresh loads answer
0, an adopted not-failed stamp leaves it at 0 while op 209
answers 1 — the failed-gate control, routed image-op-4
stamps otherwise move it in the stamped document only —
page failed nat 5x5 dec 3x7: 1 while op 211/214/215/216
answer 1/100/84/1 and op 194/212 answer 900/244, the pinned
overlap; restamp nat 0x5: 0 while op 211 stays 1, op 214
falls to 0, op 215 stays 84 and op 216 stays 1 — nat_w 0
zeroes the count term only, and the record falls out of the
adopted figures with it (op 194/209/212/213 800/1/160/1,
probe-verified); restamp nat 5x0: 0 while op 211 stays 1 —
nat_h 0 likewise; restamp failed img_id 0 nat 9x1 dec 2x3:
1 while op 194 falls to 800 and op 211 stays 1, the img_id
separation; restamp idx 0 to failed: 2 while
op 194/212/213 stay pinned 800/160/1; chrome failed nat 4x4
dec 2x6: 1 with op 194/212 at 64/48; out-of-range stamps
move nothing; `dom_reset` clears the records to gated 0).
Ops 0-216 untouched (ops 209/214/216 keep their gates —
pinned). No `__hk_*` prim (#19, grep-verified). Wired into
multidoc-test.

Verified (Linux, bases 3f557b7/0f03c42): RED pre-fix RESULT
FAIL exit 1 (9 legs, all op-217 legs; fresh/selection/
adopted-control/nat0x5/nat5x0/legacy pins pass);
failnat_route_doc RESULT PASS; multidoc-test PASS (81 RESULT
PASS legs, core_snapshot unchanged
afd8f0618564a522/4ca1509b333d7406/efd68a939062bed7); v8-judge
ALL V0 REAL-V8 JUDGES PASSED (10/10); page-click exit 0;
form-input ALL PASS; pointer-selection all checks passed;
citations 1782 PASS; regression_gate --help exit 0 +
--self-test PASS; WPT url (--hokka-only) 912/915, 3 failed,
0 crashed/timed_out (JSON identical to batch 94 modulo
duration keys, verified programmatically). Full
regression_gate not re-run (pre-existing m2_net denial
failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch95*.log. #206 stays
OPEN (variable-document stage remains). Not pushed to main.

Raw logs: raw/judges-batch95a-red.log,
raw/judges-batch95-failnat.log, raw/judges-batch95-multidoc.log,
raw/judges-batch95-v8.log, raw/judges-batch95-pageclick.log,
raw/judges-batch95-forminput.log, raw/judges-batch95-pointersel.log,
raw/judges-batch95-citations.log, raw/judges-batch95-rg-help.log,
raw/judges-batch95-rg-selftest.log, raw/judges-batch95-wpt.log,
raw/judges-batch95-wpt.json, raw/judges-batch95-wpt.html,
raw/judges-batch95a-jsprims-grep.log (RED commit),
raw/judges-batch95-build.log, raw/cmp-batch95.py,
raw/cmp-batch95.log, raw/probe-batch95.c/log.

## Batch 96 — per-document failed∩adopted image count resolves in named document

The failed∩adopted IMAGE COUNT had no aggregate read on the
batch-16 numeric multiplex: batch 87 routed the natural-dims
adopted bytes (op 194, `nat_w*nat_h*4` under the
img_id/nat_w/nat_h gate), batch 90 its COUNT (op 209), batch
91 the failed COUNT (op 211, `failed != 0` under no other
term), batch 92 the decoded-dims twins for the ADOPTED family
(ops 212/213), batch 93 the failed-family BYTES (ops 214/215),
batch 94 the failed family's DECODED count (op 216, failed
gate PLUS both dec dims nonzero) and batch 95 the failed
family's NATURAL count (op 217, failed gate PLUS both nat dims
nonzero, NO `img_id` term), but neither document's
failed∩adopted count — the records passing BOTH gates at once
— was answered anywhere: a host auditing the batch-91 pinned
overlap could count the failed records (op 211) and the
adopted records (op 209) yet never how many stand under BOTH
gates at once, because op 217 counts a failed record at
img_id 0 indistinguishably from a failed+adopted one (the
failed gate has no `img_id` term) and op 209 counts an adopted
not-failed record indistinguishably (the adopted gate has no
`failed` term) — the intersection is invisible to every prior
count. New numeric op 218 on `hokka_doc_state_op` answers the
count of records passing the exact `failed_image_count` gate
(`failed != 0`) INTERSECTED with the exact
`adopted_image_count` gate (`img_id != 0` AND `nat_w != 0`
AND `nat_h != 0` — NO dec term, pinned). The read is PURE
(never a decode, restamp, format, or dirty stamp;
probe-verified: fresh loads answer 0, an adopted not-failed
stamp leaves it at 0 while op 209 answers 1 — the
failed-term control, routed image-op-4 stamps otherwise move
it in the stamped document only — page failed nat 5x5 dec
3x7 img 9: 1 while op 211/209 answer 1/2 and op 194/212
answer 900/244, the pinned overlap counted for the first
time; restamp failed img_id 0 nat 9x1 dec 2x3: 0 while op
217 stays 1 and op 211 stays 1, the img_id separation;
restamp failed img 4 nat 0x5: 0 while op 211 stays 1 and op
215/216 stay 84/1 — nat_w 0 zeroes the count term,
probe-verified; restamp nat 5x0: 0 — nat_h 0 likewise;
restamp failed img 4 nat 5x5 dec 0x9: 1 while op 216 falls
to 0 and op 215 falls to 0, the dec separation; restamp idx
0 to failed: 2 while op 194/209/212/213 stay pinned
900/2/160/1; chrome failed nat 4x4 dec 2x6: 1 with op
194/212 at 64/48; out-of-range stamps move nothing;
`dom_reset` clears the records to gated 0). Ops 0-217
untouched (ops 209/211/217 keep their gates — pinned). No
`__hk_*` prim (#19, grep-verified). Wired into multidoc-test.

Verified (Linux, bases cf4cd8e/cf9fef8): RED pre-fix RESULT
FAIL exit 1 (9 legs, all op-218 legs; fresh/selection/
adopted-control/img0/nat0/legacy pins pass);
bothimg_route_doc RESULT PASS; multidoc-test PASS (82 RESULT
PASS legs, core_snapshot unchanged
afd8f0618564a522/4ca1509b333d7406/efd68a939062bed7); prior
image-family judges re-run PASS (failimg/faildec/failnat/
decimg); v8-judge ALL V0 REAL-V8 JUDGES PASSED (10/10, local
CARGO_TARGET_DIR — first attempt failed on the shared cache
`~/.cache/tetik-target` referencing renamed host files,
unrelated to this change); page-click exit 0; form-input
ALL PASS; pointer-selection all checks passed; citations
1789 PASS; regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/
timed_out (JSON identical to batch 95 modulo duration keys,
verified programmatically). Full regression_gate not re-run
(pre-existing m2_net denial failure since batch 51,
unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch96*.log. #206 stays
OPEN (variable-document stage remains). Not pushed to main.

Raw logs: raw/judges-batch96a-red.log,
raw/judges-batch96-bothimg.log, raw/judges-batch96-multidoc.log,
raw/judges-batch96-v8.log, raw/judges-batch96-pageclick.log,
raw/judges-batch96-forminput.log, raw/judges-batch96-pointersel.log,
raw/judges-batch96-citations.log, raw/judges-batch96-rg-help.log,
raw/judges-batch96-rg-selftest.log, raw/judges-batch96-wpt.log,
raw/judges-batch96-wpt.json, raw/judges-batch96-wpt.html,
raw/judges-batch96-failimg.log, raw/judges-batch96-faildec.log,
raw/judges-batch96-failnat.log, raw/judges-batch96-decimg.log,
raw/judges-batch96a-jsprims-grep.log (RED commit),
raw/judges-batch96-build.log, raw/cmp-batch96.py,
raw/cmp-batch96.log, raw/probe-batch96.c/log.

## Batch 97 — per-document failed∩adopted decoded-image count resolves in named document

The failed∩adopted DECODED-image COUNT had no aggregate read on
the batch-16 numeric multiplex: batch 87 routed the natural-dims
adopted bytes (op 194, `nat_w*nat_h*4` under the
img_id/nat_w/nat_h gate), batch 90 its COUNT (op 209), batch
91 the failed COUNT (op 211, `failed != 0` under no other
term), batch 92 the decoded-dims twins for the ADOPTED family
(ops 212/213), batch 93 the failed-family BYTES (ops 214/215),
batch 94 the failed family's DECODED count (op 216, failed
gate PLUS both dec dims nonzero), batch 95 the failed family's
NATURAL count (op 217, failed gate PLUS both nat dims nonzero,
NO `img_id` term) and batch 96 the failed∩adopted count
(op 218, failed gate INTERSECTED with the adopted gate — NO dec
term), but neither document's failed∩adopted DECODED count —
the records passing BOTH gates at once AND standing with
nonzero decoded dims — was answered anywhere: a host auditing
the batch-96 pinned overlap could count the failed∩adopted
records (op 218) and the failed decoded records (op 216) yet
never how many stand under BOTH with decoded pixels, because
op 218 counts a failed∩adopted record at dec_w 0
indistinguishably from one with decoded pixels standing (no
dec term) and op 216 counts a failed record at img_id 0 (or
nat_w 0) indistinguishably from a failed+adopted one (the
failed gate has neither an `img_id` term nor a nat term). New
numeric op 219 on `hokka_doc_state_op` answers the count of
records passing the exact `failed_image_count` gate
(`failed != 0`) INTERSECTED with the exact
`adopted_image_count` gate (`img_id != 0` AND `nat_w != 0` AND
`nat_h != 0`) AND the exact decoded-dims terms
(`dec_w != 0` AND `dec_h != 0`). The read is PURE (never a
decode, restamp, format, or dirty stamp; probe-verified:
fresh loads answer 0, an adopted not-failed stamp leaves it
at 0 while op 213 answers 1 — the failed-term control, routed
image-op-4 stamps otherwise move it in the stamped document
only — page failed nat 5x5 dec 3x7 img 9: 1 while op 218/216
answer 1/1 and op 194/212 answer 900/244, the pinned overlap
counted at decoded dims for the first time; restamp failed
img 0 nat 9x1 dec 2x3: 0 while op 216/217 stay pinned 1/1,
the img_id separation; restamp failed img 4 nat 0x5: 0 while
op 211 stays 1 and op 215/216 stay 84/1 — nat_w 0 zeroes the
count term, probe-verified; restamp nat 5x0: 0 — nat_h 0
likewise; restamp failed img 4 nat 5x5 dec 0x9: 0 while op
218 climbs to 1 and op 216 falls to 0 — the dec separation,
dec terms pinned; restamp idx 0 to failed: 1 while op 218
climbs to 2 and op 194/209/212/213 stay pinned 900/2/160/1;
chrome failed nat 4x4 dec 2x6: 1 with op 194/212 at 64/48;
out-of-range stamps move nothing; `dom_reset` clears the
records to gated 0). Ops 0-218 untouched (ops
209/211/213/216/218 keep their gates — pinned). No `__hk_*`
prim (#19, grep-verified). Wired into multidoc-test.

Verified (Linux, bases 5596670/a2d871e): RED pre-fix RESULT
FAIL exit 1 (8 legs, all op-219 legs; fresh/selection/
adopted-control/img0/nat0/dec0x9/legacy pins pass);
bothdec_route_doc RESULT PASS; multidoc-test PASS (83 RESULT
PASS legs, core_snapshot unchanged
afd8f0618564a522/4ca1509b333d7406/efd68a939062bed7); prior
image-family judges re-run PASS (failimg/faildec/failnat/
decimg/bothimg); v8-judge ALL V0 REAL-V8 JUDGES PASSED
(10/10); page-click exit 0; form-input ALL PASS;
pointer-selection all checks passed; citations 1796 PASS;
regression_gate --help exit 0 + --self-test PASS; WPT url
(--hokka-only) 912/915, 3 failed, 0 crashed/timed_out (JSON
identical to batch 96 modulo duration keys, verified
programmatically). Full regression_gate not re-run
(pre-existing m2_net denial failure since batch 51,
unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch97*.log. #206 stays
OPEN (variable-document stage remains). Not pushed to main.

Raw logs: raw/judges-batch97a-red.log,
raw/judges-batch97-bothdec.log, raw/judges-batch97-multidoc.log,
raw/judges-batch97-v8.log, raw/judges-batch97-pageclick.log,
raw/judges-batch97-forminput.log, raw/judges-batch97-pointersel.log,
raw/judges-batch97-citations.log, raw/judges-batch97-rg-help.log,
raw/judges-batch97-rg-selftest.log, raw/judges-batch97-wpt.log,
raw/judges-batch97-wpt.json, raw/judges-batch97-wpt.html,
raw/judges-batch97a-jsprims-grep.log (RED commit),
raw/judges-batch97-bothdec-build.log, raw/cmp-batch97.py,
raw/cmp-batch97.log, raw/probe-batch97.c/log.

## Batch 98 — per-document failed∩adopted natural-image bytes resolve in named document

The failed∩adopted NATURAL-image BYTES had no aggregate read on
the batch-16 numeric multiplex: batch 87 routed the natural-dims
adopted bytes (op 194, `nat_w*nat_h*4` under the
img_id/nat_w/nat_h gate), batch 90 its COUNT (op 209), batch
91 the failed COUNT (op 211, `failed != 0` under no other
term), batch 92 the decoded-dims twins for the ADOPTED family
(ops 212/213), batch 93 the failed-family BYTES (ops 214/215),
batch 94 the failed family's DECODED count (op 216, failed
gate PLUS both dec dims nonzero), batch 95 the failed family's
NATURAL count (op 217, failed gate PLUS both nat dims nonzero,
NO `img_id` term), batch 96 the failed∩adopted count
(op 218, failed gate INTERSECTED with the adopted gate — NO dec
term) and batch 97 its DECODED count (op 219, the same
intersection PLUS both dec dims nonzero), but neither
document's failed∩adopted natural BYTES — the `nat_w*nat_h*4`
cost of the records standing under BOTH gates at once — were
answered anywhere: a host auditing the batch-96 pinned overlap
could count its records (ops 218/219), weigh the failed family
(op 214) and the adopted family (op 194) yet never the
overlap's own natural-dim cost, because op 214 charges a
failed record at img_id 0 indistinguishably (no `img_id`
term) and op 194 charges an adopted not-failed record
indistinguishably (no `failed` term). New numeric op 220 on
`hokka_doc_state_op` answers the sum of `nat_w*nat_h*4` over
records passing the exact `failed_image_count` gate
(`failed != 0`) INTERSECTED with the exact
`adopted_image_count` gate (`img_id != 0` AND `nat_w != 0` AND
`nat_h != 0` — NO dec term). The read is PURE (never a decode,
restamp, format, or dirty stamp; probe-verified: fresh loads
answer 0, an adopted not-failed stamp leaves it at 0 while
op 194 answers 800 — the failed-term control, routed
image-op-4 stamps otherwise move it in the stamped document
only — page failed nat 5x5 dec 3x7 img 9: 100 while op 214
answers 100 and op 194 answers 900, the pinned overlap weighed
at natural dims for the first time; restamp failed img 0
nat 9x1 dec 2x3: 0 while op 214 stays pinned 36 and op 216/217
stay pinned 1/1, the img_id separation; restamp failed img 4
nat 0x5: 0 while op 211 stays 1 and op 215/216 stay 84/1 —
nat_w 0 zeroes the byte term, probe-verified; restamp nat
5x0: 0 — nat_h 0 likewise; restamp failed img 4 nat 5x5 dec
0x9: 100 while op 219 stays pinned 0 and op 218 climbs to 1 —
the dec separation, NO dec term pinned; restamp idx 0 to
failed: 900 while op 194/209/212/213 stay pinned 900/2/160/1;
chrome failed nat 4x4 dec 2x6: 64 with op 194/212 at 64/48;
out-of-range stamps move nothing; `dom_reset` clears the
records to gated 0). Ops 0-219 untouched (ops
194/209/211/214/218/219 keep their gates — pinned). No `__hk_*`
prim (#19, grep-verified). Wired into multidoc-test.

Verified (Linux, bases e6c411c/ed2f585): RED pre-fix RESULT
FAIL exit 1 (9 legs, all op-220 legs; fresh/selection/
adopted-control/img0/nat0/legacy pins pass);
bothnat_route_doc RESULT PASS; multidoc-test PASS (84 RESULT
PASS legs, core_snapshot unchanged
afd8f0618564a522/4ca1509b333d7406/efd68a939062bed7); prior
image-family judges re-run PASS (failimg/faildec/failnat/
decimg/bothimg/bothdec); v8-judge ALL V0 REAL-V8 JUDGES PASSED
(10/10); page-click exit 0; form-input ALL PASS;
pointer-selection all checks passed; citations 1803 PASS;
regression_gate --help exit 0 + --self-test PASS; WPT url
(--hokka-only) 912/915, 3 failed, 0 crashed/timed_out (JSON
identical to batch 97 modulo duration keys, verified
programmatically). Full regression_gate not re-run
(pre-existing m2_net denial failure since batch 51,
unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch98*.log. #206 stays
OPEN (variable-document stage remains). Not pushed to main.

Raw logs: raw/judges-batch98a-red.log,
raw/judges-batch98-bothnat.log, raw/judges-batch98-multidoc.log,
raw/judges-batch98-v8.log, raw/judges-batch98-pageclick.log,
raw/judges-batch98-forminput.log, raw/judges-batch98-pointersel.log,
raw/judges-batch98-citations.log, raw/judges-batch98-rg-help.log,
raw/judges-batch98-rg-selftest.log, raw/judges-batch98-wpt.log,
raw/judges-batch98-wpt.json, raw/judges-batch98-wpt.html,
raw/judges-batch98a-jsprims-grep.log (RED commit),
raw/judges-batch98-bothnat-build.log, raw/cmp-batch98.py,
raw/cmp-batch98.log, raw/probe-batch98.c/log.

## Batch 99 — per-document failed∩adopted decoded-image bytes resolve in named document

The failed∩adopted DECODED-image BYTES had no aggregate read on
the batch-16 numeric multiplex: batch 87 routed the natural-dims
adopted bytes (op 194, `nat_w*nat_h*4` under the
img_id/nat_w/nat_h gate), batch 90 its COUNT (op 209), batch
91 the failed COUNT (op 211, `failed != 0` under no other
term), batch 92 the decoded-dims twins for the ADOPTED family
(ops 212/213), batch 93 the failed-family BYTES (ops 214/215),
batch 94 the failed family's DECODED count (op 216, failed
gate PLUS both dec dims nonzero), batch 95 the failed family's
NATURAL count (op 217, failed gate PLUS both nat dims nonzero,
NO `img_id` term), batch 96 the failed∩adopted count
(op 218, failed gate INTERSECTED with the adopted gate — NO dec
term), batch 97 its DECODED count (op 219, the same
intersection PLUS both dec dims nonzero), batch 98 its
NATURAL BYTES (op 220, `nat_w*nat_h*4` over the same
intersection — NO dec term), but neither document's
failed∩adopted DECODED BYTES — the `dec_w*dec_h*4` cost of the
records standing under BOTH gates at once — were answered
anywhere: a host auditing the batch-96 pinned overlap could
count its decoded subset (op 219), weigh it at natural dims
(op 220), weigh the failed family at decoded dims (op 215) and
the adopted family at decoded dims (op 212) yet never the
overlap's own decoded-dim cost, because op 215 charges a
failed record at img_id 0 indistinguishably (no `img_id`
term) and op 212 charges an adopted not-failed record
indistinguishably (no `failed` term) — the overlap's decoded
bytes were invisible to every prior figure (op 220 weighs the
same records at natural dims, so the twins separate only when
nat != dec). New numeric op 221 on `hokka_doc_state_op`
answers the sum of `dec_w*dec_h*4` over records passing the
exact `failed_image_count` gate (`failed != 0`) INTERSECTED
with the exact `adopted_image_count` gate (`img_id != 0` AND
`nat_w != 0` AND `nat_h != 0` — NO separate dec-nonzero gate
term: a zero decoded dim charges a zero term, exactly as ops
212/215 charge it). The read is PURE (never a decode, restamp,
format, or dirty stamp; probe-verified: fresh loads answer 0,
an adopted not-failed stamp leaves it at 0 while op 212
answers 160 — the failed-term control, routed image-op-4
stamps otherwise move it in the stamped document only — page
failed nat 5x5 dec 3x7 img 9: 84 while op 215 answers 84 and
op 220 answers 100, the pinned overlap weighed at decoded dims
for the first time; restamp failed img 0 nat 9x1 dec 2x3: 0
while op 215 stays pinned 24 and op 216/217 stay pinned 1/1,
the img_id separation; restamp failed img 4 nat 0x5: 0 while
op 211 stays 1 and op 215/216 stay 84/1 — nat_w 0 drops the
record with both parent sums, probe-verified; restamp nat
5x0: 0 — nat_h 0 likewise; restamp failed img 4 nat 5x5 dec
0x9: 0 while op 220 stays pinned 100 and op 218 climbs to 1 —
the byte-twin separation: a zero decoded dim charges a zero
term here while the natural twin stands; restamp idx 0 to
failed: 160 while op 220/194/209/212/213 stay pinned
900/900/2/160/1; chrome failed nat 4x4 dec 2x6: 48 with
op 220/194/212 at 64/64/48; out-of-range stamps move nothing;
`dom_reset` clears the records to gated 0). Ops 0-220
untouched (ops 194/209/211/212/213/214/215/216/218/219/220 keep
their gates — pinned). No `__hk_*` prim (#19,
grep-verified). Wired into multidoc-test.

Verified (Linux, bases 8ee1b5e/c6d0f8e): RED pre-fix RESULT
FAIL exit 1 (8 legs, all op-221 legs; fresh/selection/
adopted-control/img0/nat0/legacy pins pass);
bothdecg_route_doc RESULT PASS; multidoc-test PASS (85
RESULT PASS legs, core_snapshot unchanged
afd8f0618564a522/4ca1509b333d7406/efd68a939062bed7); prior
image-family judges re-run PASS (failimg/faildec/failnat/
decimg/bothimg/bothdec/bothnat); v8-judge ALL V0 REAL-V8
JUDGES PASSED (10/10); page-click exit 0; form-input ALL PASS;
pointer-selection all checks passed; citations 1810 PASS;
regression_gate --help exit 0 + --self-test PASS; WPT url
(--hokka-only) 912/915, 3 failed, 0 crashed/timed_out (JSON
identical to batch 98 modulo duration keys, verified
programmatically). Full regression_gate not re-run
(pre-existing m2_net denial failure since batch 51,
unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch99*.log. #206 stays
OPEN (variable-document stage remains). Not pushed to main.

Raw logs: raw/judges-batch99a-red.log,
raw/judges-batch99-bothdecg.log, raw/judges-batch99-multidoc.log,
raw/judges-batch99-v8.log, raw/judges-batch99-pageclick.log,
raw/judges-batch99-forminput.log, raw/judges-batch99-pointersel.log,
raw/judges-batch99-citations.log, raw/judges-batch99-rg-help.log,
raw/judges-batch99-rg-selftest.log, raw/judges-batch99-wpt.log,
raw/judges-batch99-wpt.json, raw/judges-batch99-wpt.html,
raw/judges-batch99a-jsprims-grep.log (RED commit),
raw/judges-batch99-bothdecg-build.log, raw/cmp-batch99.py,
raw/cmp-batch99.log, raw/probe-batch99.c/log.

## Batch 100 — per-document failed-with-img_id image count resolves in named document

The failed-with-img_id image COUNT had no aggregate read on the
batch-16 numeric multiplex: batch 90 routed the adopted count
(op 209, img_id/nat nonzero), batch 91 the failed count (op 211,
`failed != 0` under no other term), batch 94 the failed family's
DECODED count (op 216, failed gate PLUS both dec dims nonzero),
batch 95 the failed family's NATURAL count (op 217, failed gate
PLUS both nat dims nonzero, NO `img_id` term), batch 96 the
failed∩adopted count (op 218, failed gate INTERSECTED with the
adopted gate — img_id AND both nat dims nonzero, NO dec term),
batch 97 its DECODED count (op 219), batch 98/99 its
natural/decoded BYTES (ops 220/221), but neither document's
failed-with-img_id count — the records passing the failed gate
that ALSO carry a nonzero `img_id`, with NO nat term and NO dec
term — was answered anywhere: a host auditing the failed family
could count its decoded subset (op 216), its natural subset
(op 217) and the full failed∩adopted intersection (op 218) yet
never how many failed records carry an adopted identity at all,
because op 211 counts a failed record at img_id 0
indistinguishably (the failed gate has no `img_id` term), op 217
counts a failed record at img_id 0 with natural dims stamped
(no `img_id` term), op 216 likewise at decoded dims, and op 218
additionally demands both nat dims nonzero — a failed record
carrying an `img_id` at nat_w 0 falls out of op 218 while still
standing here, and a failed record at dec 0x9 falls out of
op 219/op 216 while still standing here (probe-verified). New
numeric op 222 on `hokka_doc_state_op` answers the count of
records passing the exact `failed_image_count` gate
(`failed != 0` — NO nat term, NO dec term, pinned) carrying a
nonzero `img_id` — the identity-dims count twin batch 91/94/95
left unanswered, exactly as op 216 twins the decoded dims and
op 217 the natural dims, and the parent count of op 218. The
read is PURE (never a decode, restamp, format, or dirty stamp;
probe-verified: fresh loads answer 0, an adopted not-failed
stamp leaves it at 0 while op 209 answers 1 — the failed-term
control, routed image-op-4 stamps otherwise move it in the
stamped document only — page failed nat 5x5 dec 3x7 img 9: 1
with op 218 at 1 and op 221 at 84, the pinned overlap counted
on the identity dim for the first time; restamp failed img 0
nat 9x1 dec 2x3: 0 while ops 216/217 stay pinned 1/1 and op 211
stays 1, the img_id separation; restamp failed img 4 nat 0x5:
1 while ops 217/218 stay 0/0 and op 211/215/216 stay 1/84/1 —
nat_w 0 drops the record from the adopted family while this
count stands, probe-verified; restamp nat 5x0: 1 — nat_h 0
likewise; restamp failed img 4 nat 5x5 dec 0x9: 1 while op 219
stays 0 and op 216 falls to 0 — the dec separation, NO dec term
pinned; restamp dec 3x0: 1 likewise; restamp idx 0 to failed:
2 while op 218 climbs to 2 and op 216 stays pinned 1; chrome
failed nat 4x4 dec 2x6: 1 with op 194/212 at 64/48;
out-of-range stamps move nothing; `dom_reset` clears the
records to gated 0). Ops 0-221 untouched (ops
209/211/216/217/218 keep their gates — pinned). No `__hk_*`
prim (#19, grep-verified). Wired into multidoc-test.

Verified (Linux, bases e82d76a/e25cda1): RED pre-fix RESULT
FAIL exit 1 (12 legs, all op-222 legs; fresh/selection/
adopted-control/img0/legacy pins pass);
fimgid_route_doc RESULT PASS; multidoc-test PASS (86
RESULT PASS legs, core_snapshot unchanged
afd8f0618564a522/4ca1509b333d7406/efd68a939062bed7); prior
image-family judges re-run PASS (failimg/faildec/failnat/
decimg/bothimg/bothdec/bothnat/bothdecg); v8-judge ALL V0
REAL-V8 JUDGES PASSED (10/10); page-click exit 0; form-input
ALL PASS; pointer-selection all checks passed; citations 1817
PASS; regression_gate --help exit 0 + --self-test PASS; WPT url
(--hokka-only) 912/915, 3 failed, 0 crashed/timed_out (JSON
identical to batch 99 modulo duration keys, verified
programmatically). Full regression_gate not re-run
(pre-existing m2_net denial failure since batch 51,
unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch100*.log. #206 stays
OPEN (variable-document stage remains). Not pushed to main.

Raw logs: raw/judges-batch100a-red.log,
raw/judges-batch100-fimgid.log, raw/judges-batch100-multidoc.log,
raw/judges-batch100-v8.log, raw/judges-batch100-pageclick.log,
raw/judges-batch100-forminput.log, raw/judges-batch100-pointersel.log,
raw/judges-batch100-citations.log, raw/judges-batch100-rg-help.log,
raw/judges-batch100-rg-selftest.log, raw/judges-batch100-wpt.log,
raw/judges-batch100-wpt.json, raw/judges-batch100-wpt.html,
raw/judges-batch100a-jsprims-grep.log (RED commit),
raw/judges-batch100-fimgid-build.log, raw/cmp-batch100.py,
raw/cmp-batch100.log, raw/probe-batch100.c/log.

### Batch 101 — failed-with-img_id decoded-image count resolves in named document (op 223)

New numeric op 223 on `hokka_doc_state_op` counts records with
failed != 0 AND img_id != 0 AND dec_w != 0 AND dec_h != 0 (NO nat
term) in the named document — the decoded-dims count twin of
batch-100 op 222 (F∧I), exactly as op 219 twins op 218 on the
intersection, standing beside op 216 (F∧D) and op 219 (F∧I∧N∧D):
the {I,D} subset of the failed family. Until op 223 a host
auditing a failed decode's pixels could count the failed decoded
records (op 216), the failed∩adopted decoded records (op 219)
and the failed-with-img_id records (op 222) yet never how many
failed records carry BOTH an adopted identity and decoded pixels
standing, because op 216 counts a failed record at img_id 0
indistinguishably (no `img_id` term), op 222 counts a
failed-with-img_id record at dec_w 0 indistinguishably (no dec
term), and op 219 additionally demands both nat dims nonzero (a
failed-with-img_id record at nat_w 0 with decoded pixels stands
here while falling out of op 219). Probe-verified: fresh 0; page
adopted not-failed: 0 with ops 209/213 pinned 1/1; page failed
nat5x5 dec3x7 img 9: 1 with ops 222/219 at 1/1; failed img0
nat9x1 dec2x3: 0 with ops 216/217 pinned 1/1 (img_id separation);
failed img4 nat0x5 dec3x7: 1 with ops 219/218/217 at 0/0/0 while
op 222/216 stay at 1/1 (nat separation); nat 5x0: 1; failed img4
nat5x5 dec0x9: 0 with ops 222/218/220 pinned 1/1/100 (dec
separation); dec3x0: 0; idx0 restamp failed: 1 with op 222 at 2,
op 219 pinned 1 (idx 1 stands at dec_h 0); chrome failed nat4x4
dec2x6: 1; OOR stamps move nothing; dom_reset gated 0. Ops
0-222 untouched (ops 216/219/222 keep their gates — pinned). No
`__hk_*` prim (#19, grep-verified). Wired into multidoc-test.

Verified (Linux, bases c31ef40/5a6902f): RED pre-fix RESULT FAIL
exit 1 (10 legs, all op-223 legs; fresh/selection/adopted-
control/img0/legacy pins pass); fdecid_route_doc RESULT PASS;
multidoc-test PASS (87 RESULT PASS legs, core_snapshot unchanged
afd8f0618564a522/4ca1509b333d7406/efd68a939062bed7); prior
image-family judges re-run PASS (failimg/faildec/failnat/decimg/
bothimg/bothdec/bothnat/bothdecg/fimgid); v8-judge ALL V0 REAL-V8
JUDGES PASSED (10/10); page-click exit 0; form-input ALL PASS;
pointer-selection all checks passed; citations 1824 PASS;
regression_gate --help exit 0 + --self-test PASS; WPT url
(--hokka-only) 912/915, 3 failed, 0 crashed/timed_out (JSON
identical to batch 100 modulo duration keys, verified
programmatically). Full regression_gate not re-run (pre-existing
m2_net denial failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch101*.log. #206 stays OPEN
(variable-document stage remains). Not pushed to main.

Raw logs: raw/judges-batch101a-red.log,
raw/judges-batch101-fdecid.log, raw/judges-batch101-multidoc.log,
raw/judges-batch101-v8.log, raw/judges-batch101-pageclick.log,
raw/judges-batch101-forminput.log, raw/judges-batch101-pointersel.log,
raw/judges-batch101-citations.log, raw/judges-batch101-rg-help.log,
raw/judges-batch101-rg-selftest.log, raw/judges-batch101-wpt.log,
raw/judges-batch101-wpt.json, raw/judges-batch101-wpt.html,
raw/judges-batch101a-jsprims-grep.log (RED commit),
raw/judges-batch101-fdecid-build.log, raw/cmp-batch101.py,
raw/cmp-batch101.log, raw/probe-batch101.c/log.

### Batch 102 — failed-with-img_id decoded-image bytes resolve in named document (op 224)

New numeric op 224 on `hokka_doc_state_op` sums `dec_w*dec_h*4`
over records with failed != 0 AND img_id != 0 (NO nat term, NO
dec-nonzero term — a zero decoded dim charges a zero term, exactly
as ops 212/215/221 charge it) in the named document — the
decoded-dims byte twin of batch-101 op 223 (F∧I∧D count), exactly
as op 221 twins op 219 on the intersection, standing beside op 215
(failed gate alone) and op 221 (failed∩adopted). Until op 224 a
host auditing a failed decode's pixels could weigh the failed
decoded records (op 215), weigh the failed∩adopted decoded records
(op 221) and count the failed-with-img_id decoded records (op 223)
yet never how many decoded bytes the failed records carrying BOTH
an adopted identity stand at, because op 215 charges a failed
record at img_id 0 indistinguishably (no `img_id` term), op 221
additionally demands both nat dims nonzero (a failed-with-img_id
record at nat_w 0 with decoded pixels stands here while falling
out of op 221), and op 223 counts records without weighing them.
Probe-verified: fresh 0; page adopted not-failed: 0 with ops
209/212/213 pinned 1/160/1; page failed nat5x5 dec3x7 img 9: 84
with ops 215/221 at 84/84; failed img0 nat9x1 dec2x3: 0 with op 215
pinned 24 (img_id separation); failed img4 nat0x5 dec3x7: 84 with
ops 221/220 at 0/0 while op 215/223 stay at 84/1 (nat separation);
nat 5x0: 84; failed img4 nat5x5 dec0x9: 0 with ops 220/222 pinned
100/1 (dec separation, zero term); dec3x0: 0; idx0 restamp failed:
160 with ops 215/221 at 160/160, op 223 pinned 1 (idx 1 stands at
dec_h 0); chrome failed nat4x4 dec2x6: 48; OOR stamps move nothing;
dom_reset gated 0. Ops 0-223 untouched (ops 215/221/223 keep their
gates — pinned). No `__hk_*` prim (#19, grep-verified). Wired into
multidoc-test.

Verified (Linux, bases 7a81894/56607dc): RED pre-fix RESULT FAIL
exit 1 (10 legs, all op-224 legs; fresh/selection/adopted-control/
img0/legacy pins pass); fbdec_route_doc RESULT PASS;
multidoc-test PASS (88 RESULT PASS legs, core_snapshot unchanged
afd8f0618564a522/4ca1509b333d7406/efd68a939062bed7); prior
image-family judges re-run PASS (failimg/faildec/failnat/decimg/
bothimg/bothdec/bothnat/bothdecg/fimgid/fdecid); v8-judge ALL V0
REAL-V8 JUDGES PASSED (10/10); page-click exit 0; form-input ALL
PASS; pointer-selection all checks passed; citations 1831 PASS;
regression_gate --help exit 0 + --self-test PASS; WPT url
(--hokka-only) 912/915, 3 failed, 0 crashed/timed_out (JSON
identical to batch 101 modulo duration keys, verified
programmatically). Full regression_gate not re-run (pre-existing
m2_net denial failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch102*.log. #206 stays OPEN
(variable-document stage remains). Not pushed to main.

Raw logs: raw/judges-batch102a-red.log,
raw/judges-batch102-fbdec.log, raw/judges-batch102-multidoc.log,
raw/judges-batch102-v8.log, raw/judges-batch102-pageclick.log,
raw/judges-batch102-forminput.log, raw/judges-batch102-pointersel.log,
raw/judges-batch102-citations.log, raw/judges-batch102-rg-help.log,
raw/judges-batch102-rg-selftest.log, raw/judges-batch102-wpt.log,
raw/judges-batch102-wpt.json, raw/judges-batch102-wpt.html,
raw/judges-batch102a-jsprims-grep.log (RED commit),
raw/judges-batch102a-build.log, raw/cmp-batch102.py,
raw/cmp-batch102.log, raw/probe-batch102.c/log.

### Batch 103 — failed-with-img_id natural-image bytes resolve in named document (op 225)

New numeric op 225 on `hokka_doc_state_op` sums `nat_w*nat_h*4`
over records with failed != 0 AND img_id != 0 (NO dec term, NO
nat-nonzero term — a zero natural dim charges a zero term,
exactly as ops 214/220 charge it) in the named document — the
natural-dims byte twin of batch-102 op 224 (failed-with-img_id
decoded bytes), exactly as op 220 twins op 221 on the
intersection, standing beside op 214 (failed gate alone) and
op 220 (failed∩adopted). Until op 225 a host auditing a failed
decode's footprint could weigh the failed natural records
(op 214), weigh the failed∩adopted natural records (op 220),
weigh the failed-with-img_id decoded records (op 224) and count
the failed-with-img_id records (op 222) yet never how many
NATURAL bytes the failed records carrying BOTH an adopted
identity stand at, because op 214 charges a failed record at
img_id 0 indistinguishably (no `img_id` term), op 220
additionally demands both nat dims nonzero (a
failed-with-img_id record at nat_w 0 charges a zero term here
while falling out of op 220), and op 224 weighs the same records
at decoded dims (the twins separate only when nat != dec —
every stamp keeps them apart on purpose). Probe-verified:
fresh 0; page adopted not-failed: 0 with ops 209/212/213/214
pinned 1/160/1/0; page failed nat5x5 dec3x7 img 9: 100 with ops
214/220/224 at 100/100/84; failed img0 nat9x1 dec2x3: 0 with
op 214 pinned 36 (img_id separation); failed img4 nat0x5 dec3x7:
0 charging a zero term with ops 220/221 pinned 0/0, op 224/222/223
pinned 84/1/1, op 215/216 pinned 84/1 (nat separation); nat 5x0:
0; failed img4 nat5x5 dec0x9: 100 with ops 224/215 pinned 0/0
(dec separation, NO dec term); dec3x0: 100; idx0 restamp failed:
900 with ops 214/220 pinned 900/900, op 224 pinned 160 (idx 1
stands at dec_h 0 and charges 0 there while charging 100 here);
chrome failed nat4x4 dec2x6: 64 with op 194/212/224 at 64/48/48;
OOR stamps move nothing; dom_reset gated 0. Ops 0-224 untouched
(ops 214/220/224 keep their gates — pinned). No `__hk_*` prim
(#19, grep-verified). Wired into multidoc-test.

Verified (Linux, bases 33f1af1/170e098): RED pre-fix RESULT FAIL
exit 1 (10 legs, all nonzero op-225 legs; fresh/selection/img0/
nat0/unknown pins pass); fnatb_route_doc RESULT PASS;
multidoc-test PASS (89 RESULT PASS legs, core_snapshot unchanged
afd8f0618564a522/4ca1509b333d7406/efd68a939062bed7); prior
image-family judges re-run PASS
(failimg/faildec/failnat/decimg/bothimg/bothdec/bothnat/
bothdecg/fimgid/fdecid/fbdec); v8-judge ALL V0 REAL-V8 JUDGES
PASSED (10/10); page-click exit 0; form-input ALL PASS;
pointer-selection all checks passed; citations 1838 PASS;
regression_gate --help exit 0 + --self-test PASS; WPT url
(--hokka-only) 912/915, 3 failed, 0 crashed/timed_out (JSON
identical to batch 102 modulo duration keys, verified
programmatically). Full regression_gate not re-run (pre-existing
m2_net denial failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch103*.log. #206 stays OPEN
(variable-document stage remains). Not pushed to main.

Raw logs: raw/judges-batch103a-red.log,
raw/judges-batch103-fnatb.log, raw/judges-batch103-multidoc.log,
raw/judges-batch103-v8.log, raw/judges-batch103-pageclick.log,
raw/judges-batch103-forminput.log, raw/judges-batch103-pointersel.log,
raw/judges-batch103-citations.log, raw/judges-batch103-rg-help.log,
raw/judges-batch103-rg-selftest.log, raw/judges-batch103-wpt.log,
raw/judges-batch103-wpt.json, raw/judges-batch103-wpt.html,
raw/judges-batch103a-jsprims-grep.log (RED commit),
raw/judges-batch103a-build.log, raw/cmp-batch103.py,
raw/cmp-batch103.log, raw/probe-batch103.c/log.

### Batch 104 — failed-with-img_id natural-image count resolve in named document (op 226)

New numeric op 226 on `hokka_doc_state_op` counts records with
failed != 0 AND img_id != 0 AND nat_w != 0 AND nat_h != 0 (NO dec
term) in the named document — the natural-dims count twin of
batch-101 op 223 (failed-with-img_id decoded count), exactly as
op 217 twins op 216 on the failed gate, standing beside op 222
(parent count), op 225 (byte twin) and op 218 (same gate by
intersection — pinned equality). Until op 226 a host auditing a
failed decode could count the failed-with-img_id records
(op 222), count the failed-with-img_id decoded records (op 223),
weigh the failed-with-img_id natural records (op 225) and count
the failed-intersect-adopted records (op 218) yet never how many
failed-with-img_id records stand at natural dims, because op 222
keeps a failed-with-img_id record at nat_w 0 standing (NO nat
term), op 223 additionally demands both decoded dims nonzero (a
failed-with-img_id record at dec_w 0 falls out of op 223 while
standing here), and op 218 is the same gate reached by
intersection. Probe-verified: fresh 0; page adopted not-failed: 0
with ops 209/212/213/217 pinned 1/160/1/0; page failed nat5x5
dec3x7 img 9: 1 with ops 222/223/225 at 1/1/100; failed img0
nat9x1 dec2x3: 0 with op 217 pinned 1 (img_id separation); failed
img4 nat0x5 dec3x7: 0 with ops 222/223 pinned 1/1, op 218 pinned
0 (nat separation); nat 5x0: 0; failed img4 nat5x5 dec0x9: 1 with
ops 223/224 pinned 0/0 (dec separation, NO dec term); dec3x0: 1;
idx0 restamp failed: 2 with op 223 pinned 1 (idx 1 stands at
dec_h 0 — falls out of op 223 while standing here); chrome failed
nat4x4 dec2x6: 1; OOR stamps move nothing; dom_reset gated 0.
Ops 0-225 untouched (ops 217/218/222/223/225 keep their gates —
pinned). No `__hk_*` prim (#19, grep-verified). Wired into
multidoc-test.

Verified (Linux, bases 7cd745b/e586e2f): RED pre-fix RESULT FAIL
exit 1 (10 legs, all nonzero op-226 legs; fresh/selection/img0/
nat0/unknown pins pass); fnatc_route_doc RESULT PASS;
multidoc-test PASS (90 RESULT PASS legs, core_snapshot unchanged
afd8f0618564a522/4ca1509b333d7406/efd68a939062bed7); prior
image-family judges re-run PASS
(failimg/faildec/failnat/decimg/bothimg/bothdec/bothnat/
bothdecg/fimgid/fdecid/fbdec/fnatb); v8-judge ALL V0 REAL-V8
JUDGES PASSED (10/10); page-click exit 0; form-input ALL PASS;
pointer-selection all checks passed; citations 1845 PASS;
regression_gate --help exit 0 + --self-test PASS; WPT url
(--hokka-only) 912/915, 3 failed, 0 crashed/timed_out (JSON
identical to batch 103 modulo duration keys, verified
programmatically). Full regression_gate not re-run (pre-existing
m2_net denial failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch104*.log. #206 stays OPEN
(variable-document stage remains). Not pushed to main.

Raw logs: raw/judges-batch104a-red.log,
raw/judges-batch104-fnatc.log, raw/judges-batch104-multidoc.log,
raw/judges-batch104-v8.log, raw/judges-batch104-pageclick.log,
raw/judges-batch104-forminput.log, raw/judges-batch104-pointersel.log,
raw/judges-batch104-citations.log, raw/judges-batch104-rg-help.log,
raw/judges-batch104-rg-selftest.log, raw/judges-batch104-wpt.log,
raw/judges-batch104-wpt.json, raw/judges-batch104-wpt.html,
raw/judges-batch104a-jsprims-grep.log (RED commit),
raw/judges-batch104a-build.log, raw/cmp-batch104.py,
raw/cmp-batch104.log, raw/probe-batch104.c/log.

Batch 105 (commits `3eb1452` RED judge, fix commit; base `918ca5a`):
failed-with-img_id BOTH-dims image count resolves in the named
document. New numeric op 227 on `hokka_doc_state_op` counts
`failed != 0 AND img_id != 0 AND nat_w != 0 AND nat_h != 0 AND
dec_w != 0 AND dec_h != 0` records (the both-dims count twin of
batch-104 op 226 / batch-101 op 223, exactly as op 219 twins
op 218; the exact gate of `failed_adopted_decoded_image_count`
op 219 — pinned equality on every stamp). Until op 227 a host
auditing a failed decode could count the failed-with-img_id
records (op 222), the failed-with-img_id decoded records
(op 223), the failed-with-img_id natural records (op 226) and
the failed∩adopted decoded records (op 219) yet never how
many failed-with-img_id records stand at BOTH natural and
decoded dims — op 223 keeps a failed-with-img_id record at
nat_w 0 standing (NO nat term), op 226 keeps a record at
dec_w 0 standing (NO dec term), and op 219 is the same gate
reached by intersection. Pure, keyed by nothing. Probe-verified:
fresh 0; page adopted not-failed: 0 with ops 209/212/213/217
pinned 1/160/1/0; page failed nat5x5 dec3x7 img 9: 1 with ops
223/226 at 1/1; failed img0 nat9x1 dec2x3: 0 with op 217 pinned
1 (img_id separation); failed img4 nat0x5 dec3x7: 0 with ops
222/223 pinned 1/1, op 219 pinned 0 (nat separation); nat 5x0:
0; failed img4 nat5x5 dec0x9: 0 with ops 222/226 pinned 1/1
(dec separation); dec3x0: 0; idx0 restamp failed: 1 with op 226
pinned 2 (idx 1 at dec_h 0 falls out); chrome failed nat4x4
dec2x6: 1; OOR stamps move nothing; dom_reset gated 0. Ops
0-226 untouched. No `__hk_*` prim (#19, grep-verified). Wired
into multidoc-test.

Verified (Linux, bases 918ca5a/3eb1452): RED pre-fix RESULT
FAIL exit 1 (8 legs); fnatd_route_doc RESULT PASS;
multidoc-test PASS (91 RESULT PASS legs, core_snapshot
unchanged afd8f0618564a522/4ca1509b333d7406/efd68a939062bed7);
prior image-family judges re-run PASS
(failimg/faildec/failnat/decimg/bothimg/bothdec/bothnat/
bothdecg/fimgid/fdecid/fbdec/fnatb/fnatc); v8-judge ALL V0
REAL-V8 JUDGES PASSED (10/10; run with this worktree's own
CARGO_TARGET_DIR — the shell's shared tetik-target cache holds
a stale build.rs that names deleted host/primitives.c +
host/v8_abi.c, so a plain `make v8-judge` fails to compile
the C units; unchanged tree, unrelated to this batch);
page-click exit 0; form-input ALL PASS; pointer-selection
all checks passed; citations 1852 PASS; regression_gate
--help exit 0 + --self-test PASS; WPT url (--hokka-only)
912/915, 3 failed, 0 crashed/timed_out (JSON identical to
batch 104 modulo duration keys, verified programmatically).
Full regression_gate not re-run (pre-existing m2_net denial
failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch105*.log. #206 stays
OPEN. Not pushed to main.

Raw logs: raw/judges-batch105a-red.log,
raw/judges-batch105-fnatd.log, raw/judges-batch105-multidoc.log,
raw/judges-batch105-v8.log, raw/judges-batch105-pageclick.log,
raw/judges-batch105-forminput.log, raw/judges-batch105-pointersel.log,
raw/judges-batch105-citations.log, raw/judges-batch105-rg-help.log,
raw/judges-batch105-rg-selftest.log, raw/judges-batch105-wpt.log,
raw/judges-batch105-wpt.json, raw/judges-batch105-wpt.html,
raw/judges-batch105a-jsprims-grep.log (RED commit),
raw/judges-batch105a-build.log, raw/cmp-batch105.py,
raw/cmp-batch105.log, raw/probe-batch105.c/log.
raw/judges-batch105-<family>.log (13 prior-family re-runs).

Batch 106 (commits `9707e3f` RED judge, fix commit; base `c98eb85`):
failed-with-img_id BOTH-dims NATURAL-image bytes resolve in the
named document. New numeric op 228 on `hokka_doc_state_op` sums
`nat_w*nat_h*4` over records with `failed != 0 AND img_id != 0
AND nat_w != 0 AND nat_h != 0 AND dec_w != 0 AND dec_h != 0`
(the both-dims natural-bytes twin of batch-105 op 227, exactly
as op 225 twins op 226; same gate as op 220/op 227 — pinned
equality of the gate). Until op 228 a host auditing a failed
decode could count the failed-with-img_id both-dims records
(op 227), weigh the failed-with-img_id natural records
(op 225) and weigh the failed∩adopted natural records
(op 220) yet never how many NATURAL bytes the
failed-with-img_id records standing at BOTH dims weigh —
op 225 demands no dec term (a record at dec_w 0 still charges
there while falling here — the dec separation). Pure, keyed
by nothing. Probe-verified: fresh 0; page adopted not-failed:
0 with ops 209/212/213 pinned 1/160/1; page failed nat5x5
dec3x7 img 9: 100 with ops 220/225/227 at 100/100/1; failed
img0 nat9x1 dec2x3: 0 with op 214 pinned 36 (img_id
separation); failed img4 nat0x5 dec3x7: 0 with op 224 pinned
84 (nat separation); nat 5x0: 0; failed img4 nat5x5 dec0x9: 0
with ops 220/225 pinned 100/100 (dec separation); dec3x0: 0
with op 225 pinned 100; idx0 restamp failed: 800 with op 225
pinned 900 (idx 1 at dec_h 0 falls out); chrome failed nat4x4
dec2x6: 64; OOR stamps move nothing; dom_reset gated 0. Ops
0-227 untouched. No `__hk_*` prim (#19, grep-verified). Wired
into multidoc-test.

Verified (Linux, bases c98eb85/9707e3f): RED pre-fix RESULT
FAIL exit 1 (8 legs); fnate_route_doc RESULT PASS;
multidoc-test PASS (92 RESULT PASS legs, core_snapshot
unchanged afd8f0618564a522/4ca1509b333d7406/efd68a939062bed7);
prior image-family judges re-run PASS
(failimg/faildec/failnat/decimg/bothimg/bothdec/bothnat/
bothdecg/fimgid/fdecid/fbdec/fnatb/fnatc); v8-judge ALL V0
REAL-V8 JUDGES PASSED (10/10; run with this worktree's own
CARGO_TARGET_DIR=/tmp/hokka106-cargo — a plain make v8-judge
can pick up a stale shared target cache);
page-click exit 0; form-input ALL PASS; pointer-selection
all checks passed; citations 1859 PASS; regression_gate
--help exit 0 + --self-test PASS; WPT url (--hokka-only)
912/915, 3 failed, 0 crashed/timed_out (JSON identical to
batch 105 modulo duration keys, verified programmatically).
Full regression_gate not re-run (pre-existing m2_net denial
failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch106*.log. #206 stays
OPEN. Not pushed to main.

Raw logs: raw/judges-batch106a-red.log,
raw/judges-batch106-fnate.log, raw/judges-batch106-multidoc.log,
raw/judges-batch106-v8.log, raw/judges-batch106-pageclick.log,
raw/judges-batch106-forminput.log, raw/judges-batch106-pointersel.log,
raw/judges-batch106-citations.log, raw/judges-batch106-rg-help.log,
raw/judges-batch106-rg-selftest.log, raw/judges-batch106-wpt.log,
raw/judges-batch106-wpt.json, raw/judges-batch106-wpt.html,
raw/judges-batch106a-jsprims-grep.log (RED commit),
raw/judges-batch106a-build.log, raw/cmp-batch106.py,
raw/cmp-batch106.log, raw/probe-batch106.c/log.
raw/judges-batch106-<family>.log (13 prior-family re-runs).

Batch 107 (commits `e847fb9` RED judge, fix commit; base `cc9b0e6`):
failed-with-img_id BOTH-dims DECODED-image bytes resolve in the
named document. New numeric op 229 on `hokka_doc_state_op` sums
`dec_w*dec_h*4` over records with `failed != 0 AND img_id != 0
AND nat_w != 0 AND nat_h != 0 AND dec_w != 0 AND dec_h != 0`
(the both-dims decoded-bytes twin of batch-106 op 228, exactly
as op 224 twins op 225; same gate as op 227/op 228/op 221 —
pinned equality of the gate). Until op 229 a host auditing a
failed decode could count the failed-with-img_id both-dims
records (op 227), weigh the failed-with-img_id both-dims
natural records (op 228) and weigh the failed∩adopted decoded
records (op 221) yet never how many DECODED bytes the
failed-with-img_id records standing at BOTH dims weigh as the
identity-gated family read — op 224 demands no nat term (a
record at nat_w 0 still charges there while falling here —
the nat separation). Pure, keyed by nothing. Probe-verified:
fresh 0; page adopted not-failed: 0 with ops 209/212/213
pinned 1/160/1; page failed nat5x5 dec3x7 img 9: 84 with ops
221/224/228 at 84/84/100; failed img0 nat9x1 dec2x3: 0 with op
215 pinned 24 (img_id separation); failed img4 nat0x5 dec3x7:
0 with op 224 pinned 84 (nat separation); nat 5x0: 0; failed
img4 nat5x5 dec0x9: 0 with op 225 pinned 100 (dec separation);
dec3x0: 0 with op 225 pinned 100; idx0 restamp failed: 160
with op 224 pinned 160 and op 228 pinned 800 (idx 1 at dec_h 0
falls out); chrome failed nat4x4 dec2x6: 48; OOR stamps move
nothing; dom_reset gated 0. Ops 0-228 untouched. No `__hk_*`
prim (#19, grep-verified). Wired into multidoc-test.

Verified (Linux, bases cc9b0e6/e847fb9): RED pre-fix RESULT
FAIL exit 1 (8 legs); fnatf_route_doc RESULT PASS;
multidoc-test PASS (93 RESULT PASS legs, core_snapshot
included in the run);
prior image-family judges re-run PASS
(failimg/faildec/failnat/decimg/bothimg/bothdec/bothnat/
bothdecg/fimgid/fdecid/fbdec/fnatb/fnatc/fnatd/fnate);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (10/10; run with this
worktree's own CARGO_TARGET_DIR=/tmp/hokka107-cargo — a plain
make v8-judge picks up a stale shared target cache);
page-click exit 0; form-input ALL PASS; pointer-selection
all checks passed; citations 1866 PASS; regression_gate
--help exit 0 + --self-test PASS; WPT url (--hokka-only)
912/915, 3 failed, 0 crashed/timed_out (JSON identical to
batch 106 modulo duration keys, verified programmatically).
Full regression_gate not re-run (pre-existing m2_net denial
failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch107*.log. #206 stays
OPEN. Not pushed to main.

Raw logs: raw/judges-batch107a-red.log,
raw/judges-batch107-fnatf.log (in multidoc log),
raw/judges-batch107-multidoc.log,
raw/judges-batch107-v8.log, raw/judges-batch107-pageclick.log,
raw/judges-batch107-forminput.log, raw/judges-batch107-pointersel.log,
raw/judges-batch107-citations.log, raw/judges-batch107-rg-help.log,
raw/judges-batch107-rg-selftest.log, raw/judges-batch107-wpt.log,
raw/judges-batch107-wpt.json, raw/judges-batch107-wpt.html,
raw/judges-batch107a-jsprims-grep.log (RED commit),
raw/judges-batch107a-build.log, raw/cmp-batch107.py,
raw/cmp-batch107.log, raw/probe-batch107.c/log.
raw/judges-batch107-<family>.log (15 prior-family re-runs).

Batch 108 (commits `ffcfb56` RED judge, fix commit; base `0e6f3ec`):
adopted BOTH-dims NATURAL-image bytes resolve in the named
document. New numeric op 230 on `hokka_doc_state_op` sums
`nat_w*nat_h*4` over records with `img_id != 0 AND nat_w != 0
AND nat_h != 0 AND dec_w != 0 AND dec_h != 0` (the both-dims
natural-bytes twin of batch-92 op 213's gate charging natural
bytes, exactly as op 228 twins op 227 inside the failed family;
NO failed term). Until op 230 a host auditing a document's
adopted pixel footprint could weigh the adopted records
(op 194 — NO dec term: a record at dec_w 0 still charges there
while falling here — the dec separation), weigh the adopted
decoded pixels (op 212) and count the both-dims adopted records
(op 213) yet never how many NATURAL bytes the adopted records
standing at BOTH dims weigh as the adopted-family read — op 228
weighs the same both-dims gate at natural dims only when the
record ALSO failed (the failed term — pinned separation: the
adopted not-failed control weighs here at 800 while op 228
stands at 0). Pure, keyed by nothing. Probe-verified: fresh 0;
page idx 0 adopted not-failed nat20x10 dec5x8 img7: 800 with
ops 194/212/209/213 pinned 800/160/1/1 (the failed-term
control); idx 1 failed nat5x5 dec3x7 img9: 900 with op 194/212
pinned 900/244 (the failed record weighs identically); failed
img0 nat9x1 dec2x3: 800 with op 194 pinned 800 (img_id
separation); failed img4 nat0x5 dec3x7: 800 (nat_w 0 drops the
record from ops 194/212 identically — shared nat terms); nat
5x0: 800; failed img4 nat5x5 dec0x9: 800 WHILE op 194 climbs to
900 (dec separation); dec3x0: 800 likewise; idx0 restamp
failed: 800 unmoved while ops 211/222 climb (the failed-toggle
control); chrome failed nat4x4 dec2x6: 64; OOR stamps move
nothing; dom_reset gated 0. Ops 0-229 untouched. No `__hk_*`
prim (#19, grep-verified). Wired into multidoc-test.

Verified (Linux, bases 0e6f3ec/ffcfb56): RED pre-fix RESULT
FAIL exit 1 (15 legs); adonatb_route_doc RESULT PASS;
multidoc-test PASS (94 RESULT PASS legs, core_snapshot
included in the run);
prior image-family judges re-run PASS
(decimg/failimg/faildec/failnat/bothimg/bothdec/bothnat/
bothdecg/fimgid/fdecid/fbdec/fnatb/fnatc/fnatd/fnate/fnatf);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (10/10; run with this
worktree's own CARGO_TARGET_DIR=/tmp/hokka108-cargo);
page-click exit 0; form-input ALL PASS; pointer-selection
exit 0; citations 1873 PASS; regression_gate --help exit 0 +
--self-test PASS; WPT url (--hokka-only) 912/915, 3 failed,
0 crashed/timed_out (JSON identical to batch 107 modulo
duration keys, verified programmatically).
Full regression_gate not re-run (pre-existing m2_net denial
failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch108*.log. #206 stays
OPEN. Not pushed to main.

Raw logs: raw/judges-batch108a-red.log,
raw/judges-batch108-adonatb.log (in multidoc log),
raw/judges-batch108-multidoc.log,
raw/judges-batch108-v8.log, raw/judges-batch108-pageclick.log,
raw/judges-batch108-forminput.log, raw/judges-batch108-pointersel.log,
raw/judges-batch108-citations.log, raw/judges-batch108-rg-help.log,
raw/judges-batch108-rg-selftest.log, raw/judges-batch108-wpt.log,
raw/judges-batch108-wpt.json, raw/judges-batch108-wpt.html,
raw/judges-batch108a-jsprims-grep.log (RED commit),
raw/judges-batch108a-build.log, raw/cmp-batch108.py,
raw/cmp-batch108.log, raw/probe-batch108.c/log.
raw/judges-batch108-<family>.log (16 prior-family re-runs).

Batch 109 (commits `e638c9a` RED judge, fix commit; base `9b4ead4`):
adopted BOTH-dims DECODED-image bytes resolve in the named
document. New numeric op 231 on `hokka_doc_state_op` sums
`dec_w*dec_h*4` over records with `img_id != 0 AND nat_w != 0
AND nat_h != 0 AND dec_w != 0 AND dec_h != 0` (the both-dims
decoded-bytes twin of batch-108 op 230, exactly as op 229 twins
op 228 inside the failed family; NO failed term). Until op 231
a host auditing how many decoded pixels THIS document's
adopted records stand at both-dims could weigh the adopted
records (op 194), weigh the adopted decoded pixels (op 212 —
NO dec-nonzero terms: a record at dec_w 0 charges a zero term
there while falling here — the dec separation), count the
both-dims adopted records (op 213) and weigh the both-dims
adopted records at natural dims (op 230) yet never how many
DECODED bytes the adopted records standing at BOTH dims weigh
as the adopted-family read — op 229 weighs the same both-dims
gate at decoded dims only when the record ALSO failed (the
failed term — pinned separation: the adopted not-failed
control weighs here at 160 while op 229 stands at 0). Pure,
keyed by nothing. Probe-verified: fresh 0; page idx 0 adopted
not-failed nat20x10 dec5x8 img7: 160 with ops 212/230 pinned
160/800; idx 1 failed nat5x5 dec3x7 img9: 244 with op 212/230
pinned 244/900; failed img0 nat9x1 dec2x3: 160 (img_id
separation); failed img4 nat0x5 dec3x7: 160 (shared nat terms
with ops 194/212); nat 5x0: 160; failed img4 nat5x5 dec0x9:
160 while op 212 stands at 160 on idx 0 alone (dec separation);
dec3x0: 160 likewise; idx0 restamp failed: 160 unmoved while
ops 211/222 climb; chrome failed nat4x4 dec2x6: 48; OOR stamps
move nothing; dom_reset gated 0. Ops 0-230 untouched. No
`__hk_*` prim (#19, grep-verified). Wired into multidoc-test.

Verified (Linux, bases 9b4ead4/e638c9a): RED pre-fix RESULT
FAIL exit 1 (14 legs); adodedb_route_doc RESULT PASS;
multidoc-test PASS (95 RESULT PASS legs, core_snapshot
included in the run);
prior image-family judges re-run PASS
(decimg/failimg/faildec/failnat/bothimg/bothdec/bothnat/
bothdecg/fimgid/fdecid/fbdec/fnatb/fnatc/fnatd/fnate/fnatf/
adonatb);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (10/10; run with this
worktree's own CARGO_TARGET_DIR=/tmp/hokka109-cargo);
page-click exit 0; form-input ALL PASS; pointer-selection
exit 0; citations 1880 PASS; regression_gate --help exit 0 +
--self-test PASS; WPT url (--hokka-only) 912/915, 3 failed,
0 crashed/timed_out (JSON identical to batch 108 modulo
duration keys, verified programmatically).
Full regression_gate not re-run (pre-existing m2_net denial
failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch109*.log. #206 stays
OPEN. Not pushed to main.

Raw logs: raw/judges-batch109a-red.log,
raw/judges-batch109-adodedb.log (in multidoc log),
raw/judges-batch109-multidoc.log,
raw/judges-batch109-v8.log, raw/judges-batch109-pageclick.log,
raw/judges-batch109-forminput.log, raw/judges-batch109-pointersel.log,
raw/judges-batch109-citations.log, raw/judges-batch109-rg-help.log,
raw/judges-batch109-rg-selftest.log, raw/judges-batch109-wpt.log,
raw/judges-batch109-wpt.json, raw/judges-batch109-wpt.html,
raw/judges-batch109a-jsprims-grep.log (RED commit),
raw/judges-batch109a-build.log, raw/cmp-batch109.py,
raw/cmp-batch109.log, raw/probe-batch109.c/log.
raw/judges-batch109-<family>.log (17 prior-family re-runs).

Batch 110 (commits `509a8c4` RED judge, fix commit; base `8bfdc33`):
failed BOTH-dims image count resolves in the named document.
New numeric op 232 on `hokka_doc_state_op` counts records with
`failed != 0 AND nat_w != 0 AND nat_h != 0 AND dec_w != 0 AND
dec_h != 0` (the both-dims count twin of batch-94 op 216 /
batch-95 op 217 on the failed gate, exactly as op 227 twins
op 223/op 226 inside the failed-with-img_id family; NO img_id
term). Until op 232 a host auditing a failed decode could
count the failed records (op 211), the failed-decoded records
(op 216 — NO nat term: a record at nat_w 0 stands there while
falling here — the nat separation), the failed-natural records
(op 217 — NO dec term: a record at dec_w 0 stands there while
falling here — the dec separation) and the failed-with-img_id
both-dims records (op 227 — the img_id term: a failed record
at img_id 0 falls out of op 227 while standing here — the
img_id separation) yet never how many failed records stand at
BOTH natural and decoded dims. Pure, keyed by nothing.
Probe-verified: fresh 0; page adopted not-failed: 0 with op
213 pinned 1 (failed-term control); page failed nat5x5 dec3x7
img9: 1 with ops 216/217/227 pinned 1; failed img0 nat9x1
dec2x3: 1 while op 227 falls to 0 (img_id separation); failed
img4 nat0x5 dec3x7: 0 with op 216 pinned 1 (nat separation);
nat 5x0: 0; failed img4 nat5x5 dec0x9: 0 with op 217 pinned 1
(dec separation); dec3x0: 0; idx0 restamp failed: 1 with op
227 pinned 1; chrome failed nat4x4 dec2x6: 1; OOR stamps move
nothing; dom_reset gated 0. Ops 0-231 untouched. No `__hk_*`
prim (#19, grep-verified). Wired into multidoc-test.

Verified (Linux, bases 8bfdc33/509a8c4): RED pre-fix RESULT
FAIL exit 1 (9 legs); fbothc_route_doc RESULT PASS;
multidoc-test PASS (96 RESULT PASS legs, core_snapshot
included in the run);
prior image-family judges re-run PASS
(decimg/failimg/faildec/failnat/bothimg/bothdec/bothnat/
bothdecg/fimgid/fdecid/fbdec/fnatb/fnatc/fnatd/fnate/fnatf/
adonatb/adodedb);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (10/10; run with this
worktree's own CARGO_TARGET_DIR=build/cargo110 — /tmp is a
full tmpfs on this host, so the per-batch /tmp dirs were
retired);
page-click exit 0; form-input ALL PASS; pointer-selection
exit 0; citations 1887 PASS; regression_gate --help exit 0 +
--self-test PASS; WPT url (--hokka-only) 912/915, 3 failed,
0 crashed/timed_out (JSON identical to batch 109 modulo
duration keys, verified programmatically).
Full regression_gate not re-run (pre-existing m2_net denial
failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch110*.log. #206 stays
OPEN. Not pushed to main.

Raw logs: raw/judges-batch110a-red.log,
raw/judges-batch110-fbothc.log (in multidoc log),
raw/judges-batch110-multidoc.log,
raw/judges-batch110-v8.log, raw/judges-batch110-pageclick.log,
raw/judges-batch110-forminput.log, raw/judges-batch110-pointersel.log,
raw/judges-batch110-citations.log, raw/judges-batch110-rg-help.log,
raw/judges-batch110-rg-selftest.log, raw/judges-batch110-wpt.log,
raw/judges-batch110-wpt.json, raw/judges-batch110-wpt.html,
raw/judges-batch110a-jsprims-grep.log (RED commit),
raw/judges-batch110a-build.log, raw/cmp-batch110.py,
raw/cmp-batch110.log, raw/probe-batch110.c/log.
raw/judges-batch110-<family>.log (18 prior-family re-runs).

Batch 111 (commits `68ed132` RED judge, fix commit; base `93e8b75`):
failed BOTH-dims NATURAL-image bytes resolve in named document.
New numeric op 233 on `hokka_doc_state_op` sums `nat_w*nat_h*4`
over records with `failed != 0 AND nat_w != 0 AND nat_h != 0 AND
dec_w != 0 AND dec_h != 0` (the natural-bytes twin of batch-110
op 232 on the failed gate, exactly as op 228 twins op 227 inside
the failed-with-img_id family; NO img_id term). Until op 233 a
host auditing a failed decode could weigh the failed records at
natural dims (op 214 — NO dec terms: a record at dec_w 0 still
charges there while falling here — the dec separation), weigh
the failed-with-img_id both-dims records at natural dims (op
228 — the img_id term: a failed record at img_id 0 charges here
while falling there — the img_id separation) and count the
failed both-dims records (op 232) yet never how many NATURAL
bytes the failed records standing at BOTH dims weigh. Pure,
keyed by nothing. Probe-verified: fresh 0; page adopted
not-failed: 0 with op 214 pinned 0 / op 230 pinned 800
(failed-term control); page failed nat5x5 dec3x7 img9: 100 with
ops 214/228 pinned 100/100; failed img0 nat9x1 dec2x3: 36 while
op 228 falls to 0 (img_id separation); failed img4 nat0x5
dec3x7: 0 with op 224 pinned 84 (nat separation); nat 5x0: 0;
failed img4 nat5x5 dec0x9: 0 with op 225 pinned 100 (dec
separation); dec3x0: 0; idx0 restamp failed: 800 with op 228
pinned 800; chrome failed nat4x4 dec2x6: 64; OOR stamps move
nothing; dom_reset gated 0. Ops 0-232 untouched. No `__hk_*`
prim (#19, grep-verified). Wired into multidoc-test.

Verified (Linux, bases 93e8b75/68ed132): RED pre-fix RESULT
FAIL exit 1 (9 legs); fbothn_route_doc RESULT PASS;
multidoc-test PASS (97 RESULT PASS legs, core_snapshot
included in the run); prior image-family judges re-run PASS
(decimg/failimg/faildec/failnat/bothimg/bothdec/bothnat/
bothdecg/fimgid/fdecid/fbdec/fnatb/fnatc/fnatd/fnate/fnatf/
adonatb/adodedb/fbothc); v8-judge ALL V0 REAL-V8 JUDGES PASSED
(10/10; run with this worktree's own
CARGO_TARGET_DIR=build/cargo110 — /tmp is a full tmpfs on this
host, so the per-batch /tmp dirs were retired); page-click exit
0; form-input ALL PASS; pointer-selection exit 0; citations
1894 PASS; regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(JSON identical to batch 110 modulo duration keys, verified
programmatically). Full regression_gate not re-run (pre-existing
m2_net denial failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch111*.log. #206 stays
OPEN. Not pushed to main.

Raw logs: raw/judges-batch111a-red.log,
raw/judges-batch111-fbothn.log (in multidoc log),
raw/judges-batch111-multidoc.log,
raw/judges-batch111-v8.log, raw/judges-batch111-pageclick.log,
raw/judges-batch111-forminput.log, raw/judges-batch111-pointersel.log,
raw/judges-batch111-citations.log, raw/judges-batch111-rg-help.log,
raw/judges-batch111-rg-selftest.log, raw/judges-batch111-wpt.log,
raw/judges-batch111-wpt.json, raw/judges-batch111-wpt.html,
raw/cmp-batch111.py, raw/cmp-batch111.log, raw/probe-batch111.c/log.
raw/judges-batch111-<family>.log (19 prior-family re-runs).

Batch 112 (commits `ba92f3b` RED judge, fix commit; base `225a636`):
failed BOTH-dims DECODED-image bytes resolve in named document.
New numeric op 234 on `hokka_doc_state_op` sums `dec_w*dec_h*4`
over records with `failed != 0 AND nat_w != 0 AND nat_h != 0 AND
dec_w != 0 AND dec_h != 0` (the decoded-bytes twin of batch-111
op 233 on the failed gate, exactly as op 229 twins op 228 inside
the failed-with-img_id family; NO img_id term). Until op 234 a
host auditing a failed decode could weigh the failed records at
decoded dims (op 215 — NO nat terms: a record at nat_w 0 still
charges there while falling here — the nat separation), weigh
the failed-with-img_id both-dims records at decoded dims (op
229 — the img_id term: a failed record at img_id 0 charges here
while falling there — the img_id separation), weigh the failed
both-dims records at natural dims (op 233) and count the failed
both-dims records (op 232) yet never how many DECODED bytes the
failed records standing at BOTH dims weigh. Pure, keyed by
nothing. Probe-verified: fresh 0; page adopted not-failed: 0
with op 215 pinned 0 / op 231 pinned 160 (failed-term control);
page failed nat5x5 dec3x7 img9: 84 with ops 215/229/233 pinned
84/84/100; failed img0 nat9x1 dec2x3: 24 while op 229 falls to
0 (img_id separation); failed img4 nat0x5 dec3x7: 0 with op
224 pinned 84 (nat separation); nat 5x0: 0; failed img4 nat5x5
dec0x9: 0 with op 225 pinned 100 (dec separation); dec3x0: 0;
idx0 restamp failed: 160 with op 229 pinned 160; chrome failed
nat4x4 dec2x6: 48; OOR stamps move nothing; dom_reset gated 0.
Ops 0-233 untouched. No `__hk_*` prim (#19, grep-verified).
Wired into multidoc-test.

Verified (Linux, bases 225a636/ba92f3b): RED pre-fix RESULT
FAIL exit 1 (9 legs); fbothd_route_doc RESULT PASS;
multidoc-test PASS (98 RESULT PASS legs, core_snapshot
included in the run); prior image-family judges re-run PASS
(decimg/failimg/faildec/failnat/bothimg/bothdec/bothnat/
bothdecg/fimgid/fdecid/fbdec/fnatb/fnatc/fnatd/fnate/fnatf/
adonatb/adodedb/fbothc/fbothn); v8-judge ALL V0 REAL-V8 JUDGES
PASSED (10/10; run with this worktree's own
CARGO_TARGET_DIR=build/cargo110 — /tmp is a full tmpfs on this
host, so the per-batch /tmp dirs were retired); page-click
exit 0; form-input ALL PASS; pointer-selection exit 0;
citations 1901 PASS; regression_gate --help exit 0 +
--self-test PASS; WPT url (--hokka-only) 912/915, 3 failed,
0 crashed/timed_out (JSON identical to batch 111 modulo
duration keys, verified programmatically). Full
regression_gate not re-run (pre-existing m2_net denial failure
since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch112*.log. #206 stays
OPEN. Not pushed to main.

Raw logs: raw/judges-batch112a-red.log,
raw/judges-batch112-fbothd.log (in multidoc log),
raw/judges-batch112-multidoc.log,
raw/judges-batch112-v8.log, raw/judges-batch112-pageclick.log,
raw/judges-batch112-forminput.log, raw/judges-batch112-pointersel.log,
raw/judges-batch112-citations.log, raw/judges-batch112-rg-help.log,
raw/judges-batch112-rg-selftest.log, raw/judges-batch112-wpt.log,
raw/judges-batch112-wpt.json, raw/judges-batch112-wpt.html,
raw/cmp-batch112.py, raw/cmp-batch112.log, raw/probe-batch112.c/log.
raw/judges-batch112-<family>.log (20 prior-family re-runs).

Batch 113 (commits `f604b83` RED judge, fix commit; base `0decec3`):
failed DECODED-gated NATURAL-image bytes resolve in named document.
New numeric op 235 on `hokka_doc_state_op` sums `nat_w*nat_h*4`
over records with `failed != 0 AND dec_w != 0 AND dec_h != 0` (the
natural-bytes twin of batch-94 op 216 on the failed gate, exactly
as op 214 twins op 211; NO img_id term, NO nat-nonzero terms).
Until op 235 a host auditing a failed decode could weigh the
failed records at natural dims (op 214 — NO dec terms: a record
at dec_w 0 still charges there at 100 while falling here — the
dec separation), weigh the failed both-dims records at natural
dims (op 233 — both nat-nonzero terms: a record at nat_w 0
charges a zero term here while falling there — the nat
separation), weigh the failed-with-img_id decoded records at
natural dims (op 225 — the img_id term: a failed record at
img_id 0 charges here at 36 while falling there — the img_id
separation) and count the failed decoded records (op 216) yet
never how many NATURAL bytes the failed records standing decoded
weigh. Pure, keyed by nothing. Probe-verified: fresh 0; page
adopted not-failed: 0 with op 214 pinned 0 / op 230 pinned 800
(failed-term control); page failed nat5x5 dec3x7 img9: 100 with
ops 214/215/216 pinned 100/84/1; failed img0 nat9x1 dec2x3: 36
while op 225 falls to 0 (img_id separation); failed img4 nat0x5
dec3x7: 0 charging a zero term with op 216 pinned 1 / op 224
pinned 84 (nat separation); nat 5x0: 0; failed img4 nat5x5
dec0x9: 0 with op 214 pinned 100 (dec separation); dec3x0: 0;
idx0 restamp failed: 800 with op 214 pinned 900 (idx 1 at
dec_h 0 falls out); chrome failed nat4x4 dec2x6: 64; OOR stamps
move nothing; dom_reset gated 0. Ops 0-234 untouched. No
`__hk_*` prim (#19, grep-verified). Wired into multidoc-test.

Verified (Linux, bases 0decec3/f604b83): RED pre-fix RESULT
FAIL exit 1 (9 legs); fdecnat_route_doc RESULT PASS;
multidoc-test PASS (99 RESULT PASS legs, core_snapshot
included in the run); prior image-family judges re-run PASS
(decimg/failimg/faildec/failnat/bothimg/bothdec/bothnat/
bothdecg/fimgid/fdecid/fbdec/fnatb/fnatc/fnatd/fnate/fnatf/
adonatb/adodedb/fbothc/fbothn/fbothd — 21); v8-judge ALL V0
REAL-V8 JUDGES PASSED (10/10; run with this worktree's own
CARGO_TARGET_DIR=build/cargo110 — /tmp is a full tmpfs on this
host, so the per-batch /tmp dirs were retired); page-click
exit 0; form-input ALL PASS; pointer-selection exit 0;
citations 1908 PASS; regression_gate --help exit 0 +
--self-test PASS; WPT url (--hokka-only) 912/915, 3 failed,
0 crashed/timed_out (JSON identical to batch 112 modulo
duration keys, verified programmatically). Full
regression_gate not re-run (pre-existing m2_net denial failure
since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch113*.log. #206 stays
OPEN. Not pushed to main.

Raw logs: raw/judges-batch113a-red.log,
raw/judges-batch113-fdecnat.log (in multidoc log),
raw/judges-batch113-multidoc.log,
raw/judges-batch113-v8.log, raw/judges-batch113-pageclick.log,
raw/judges-batch113-forminput.log, raw/judges-batch113-pointersel.log,
raw/judges-batch113-citations.log, raw/judges-batch113-rg-help.log,
raw/judges-batch113-rg-selftest.log, raw/judges-batch113-wpt.log,
raw/judges-batch113-wpt.json, raw/judges-batch113-wpt.html,
raw/cmp-batch113.py, raw/cmp-batch113.log, raw/probe-batch113.c/log.
raw/judges-batch113-<family>.log (21 prior-family re-runs).

Batch 114 (commits `6349ad2` RED judge, fix commit; base `23e3df0`):
failed DECODED-gated DECODED-image bytes resolve in named document.
New numeric op 236 on `hokka_doc_state_op` sums `dec_w*dec_h*4`
over records with `failed != 0 AND dec_w != 0 AND dec_h != 0` (the
decoded-bytes twin of batch-113 op 235 on the decoded gate; NO
img_id term, NO nat-nonzero terms). Until op 236 a host auditing a
failed decode could weigh the failed records at decoded dims (op
215 — NO dec-nonzero terms: a record at dec_w 0 charges a zero
term there while falling here — the dec separation), weigh the
failed both-dims records at decoded dims (op 234 — both
nat-nonzero terms: a record at nat_w 0 still charges its decoded
bytes here in full while falling there — the nat separation),
weigh the failed-with-img_id decoded records at decoded dims (op
224 — the img_id term: a failed record at img_id 0 charges here
at 24 while falling there — the img_id separation), weigh the
failed records standing decoded at NATURAL dims (op 235) and
count the failed decoded records (op 216) yet never how many
DECODED bytes the failed records standing decoded weigh. Pure,
keyed by nothing. Probe-verified: fresh 0; page adopted
not-failed: 0 with op 215 pinned 0 / op 231 pinned 160
(failed-term control); page failed nat5x5 dec3x7 img9: 84 with
ops 215/235 pinned 84/100; failed img0 nat9x1 dec2x3: 24 while op
224 falls to 0 (img_id separation); failed img4 nat0x5 dec3x7: 84
standing in full with op 216 pinned 1 / op 224 pinned 84 while op
234 falls to 0 (nat separation); nat 5x0: 84 likewise; failed
img4 nat5x5 dec0x9: 0 with op 214 pinned 100 (dec separation);
dec3x0: 0; idx0 restamp failed: 160 with op 215 pinned 160 / op
235 pinned 800 (idx 1 at dec_h 0 falls out); chrome failed nat4x4
dec2x6: 48; OOR stamps move nothing; dom_reset gated 0. Ops
0-235 untouched. No `__hk_*` prim (#19, grep-verified). Wired into
multidoc-test.

Verified (Linux, bases 23e3df0/6349ad2): RED pre-fix RESULT FAIL
exit 1 (11 legs); fdecdec_route_doc RESULT PASS; multidoc-test
PASS (100 RESULT PASS legs, core_snapshot included in the run);
prior image-family judges re-run PASS
(decimg/failimg/faildec/failnat/bothimg/bothdec/bothnat/
bothdecg/fimgid/fdecid/fbdec/fnatb/fnatc/fnatd/fnate/fnatf/
adonatb/adodedb/fbothc/fbothn/fbothd/fdecnat — 22); v8-judge ALL
V0 REAL-V8 JUDGES PASSED (10/10; run with this worktree's own
CARGO_TARGET_DIR=build/cargo110 — /tmp is a full tmpfs on this
host, so the per-batch /tmp dirs were retired); page-click exit
0; form-input ALL PASS; pointer-selection exit 0; citations 1915
PASS; regression_gate --help exit 0 + --self-test PASS; WPT url
(--hokka-only) 912/915, 3 failed, 0 crashed/timed_out (JSON
identical to batch 113 modulo duration keys, verified
programmatically). Full regression_gate not re-run (pre-existing
m2_net denial failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch114*.log. #206 stays OPEN.
Not pushed to main.

Raw logs: raw/judges-batch114a-red.log,
raw/judges-batch114-fdecdec.log (in multidoc log),
raw/judges-batch114-multidoc.log,
raw/judges-batch114-v8.log, raw/judges-batch114-pageclick.log,
raw/judges-batch114-forminput.log, raw/judges-batch114-pointersel.log,
raw/judges-batch114-citations.log, raw/judges-batch114-rg-help.log,
raw/judges-batch114-rg-selftest.log, raw/judges-batch114-wpt.log,
raw/judges-batch114-wpt.json, raw/judges-batch114-wpt.html,
raw/cmp-batch114.py, raw/cmp-batch114.log, raw/probe-batch114.c/log.
raw/judges-batch114-<family>.log (22 prior-family re-runs).

Batch 115 (commits `198c416` RED judge, fix commit; base `9f746ee`):
failed NATURAL-gated DECODED-image bytes resolve in named document.
New numeric op 237 on `hokka_doc_state_op` sums `dec_w*dec_h*4`
over records with `failed != 0 AND nat_w != 0 AND nat_h != 0` (the
decoded-charge twin of batch-96 op 217 on the natural gate; NO
img_id term, NO dec-nonzero terms — the natural-charge twin
would be value-identical to op 214, so the decoded charge is the
first real cell). Until op 237 a host auditing a failed decode
could count the failed natural records (op 217), weigh the
failed records at decoded dims (op 215 — NO nat-nonzero terms:
a record at nat_w 0 still charges its decoded bytes there at 84
while falling here — the nat separation), weigh the failed
both-dims records at decoded dims (op 234 — both dec-nonzero
terms: a record at dec_w 0 charges a zero term here while
falling there — the dec separation), weigh the failed-with-
img_id decoded records at decoded dims (op 224 — the img_id
term: a failed record at img_id 0 charges here at 24 while
falling there — the img_id separation), weigh the failed
records standing decoded at decoded dims (op 236 — both
dec-nonzero terms likewise: a record at nat_w 0 stands there
at 84 while falling here) and weigh the failed records at
natural dims (op 214) yet never how many DECODED bytes the
failed records standing natural weigh under the
failed-plus-natural gate alone. Pure, keyed by nothing.
Probe-verified: fresh 0; page adopted not-failed: 0 with op 215
pinned 0 / op 231 pinned 160 (failed-term control); page failed
nat5x5 dec3x7 img9: 84 with ops 215/236 pinned 84/84; failed
img0 nat9x1 dec2x3: 24 while op 224 falls to 0 (img_id
separation); failed img4 nat0x5 dec3x7: 0 with op 216 pinned 1
/ op 224 pinned 84 while op 236 stands at 84 (nat separation);
nat 5x0: 0 likewise; failed img4 nat5x5 dec0x9: 0 charging a
zero term with op 217 pinned 1 / op 214 pinned 100 while op 236
falls to 0 (dec separation); dec3x0: 0 likewise; idx0 restamp
failed: 160 with op 215 pinned 160 / op 236 pinned 160 (idx 1
at dec_h 0 also passes charging a zero term); chrome failed
nat4x4 dec2x6: 48; OOR stamps move nothing; dom_reset gated 0.
Ops 0-236 untouched. No `__hk_*` prim (#19, grep-verified). Wired
into multidoc-test.

Verified (Linux, bases 9f746ee/198c416): RED pre-fix RESULT FAIL
exit 1 (9 legs); fnatdec_route_doc RESULT PASS; multidoc-test
PASS (101 RESULT PASS legs, core_snapshot included in the run);
prior image-family judges re-run PASS
(decimg/failimg/faildec/failnat/bothimg/bothdec/bothnat/
bothdecg/fimgid/fdecid/fbdec/fnatb/fnatc/fnatd/fnate/fnatf/
adonatb/adodedb/fbothc/fbothn/fbothd/fdecnat/fdecdec — 23);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (10/10; run with this
worktree's own CARGO_TARGET_DIR=build/cargo110); page-click
exit 0; form-input ALL PASS; pointer-selection exit 0;
citations 1922 PASS; regression_gate --help exit 0 + --self-test
PASS; WPT url (--hokka-only) 912/915, 3 failed, 0
crashed/timed_out (JSON identical to batch 114 modulo duration
keys, verified programmatically). Full regression_gate not
re-run (pre-existing m2_net denial failure since batch 51,
unrelated). Evidence: docs/evidence/issue-206/raw/judges-batch115*.log.
#206 stays OPEN. Not pushed to main.

Raw logs: raw/judges-batch115a-red.log,
raw/judges-batch115-fnatdec.log (in multidoc log),
raw/judges-batch115-multidoc.log,
raw/judges-batch115-v8.log, raw/judges-batch115-pageclick.log,
raw/judges-batch115-forminput.log, raw/judges-batch115-pointersel.log,
raw/judges-batch115-citations.log, raw/judges-batch115-rg-help.log,
raw/judges-batch115-rg-selftest.log, raw/judges-batch115-wpt.log,
raw/judges-batch115-wpt.json, raw/judges-batch115-wpt.html,
raw/cmp-batch115.py, raw/cmp-batch115.log, raw/probe-batch115.c/log.
raw/judges-batch115-<family>.log (23 prior-family re-runs).

Batch 116 (commits `78f5726` RED judge, fix commit; base `73e4c21`):
failed-with-img_id DECODED-gated NATURAL-image bytes resolve in
named document. New numeric op 238 on `hokka_doc_state_op` sums
`nat_w*nat_h*4` over records with
`failed != 0 AND img_id != 0 AND dec_w != 0 AND dec_h != 0` (the
natural-bytes twin of `failed_id_decoded_image_count` op 223;
NO nat-nonzero terms — a zero natural dim charges a zero term,
exactly as op 225 charges it; the decoded-charge twin inside the
family is op 239, next). Until op 238 a host auditing a failed
decode could count the failed natural records (op 217), weigh
the failed records at decoded dims (op 215), weigh the failed
records standing decoded at natural dims (op 235 — NO img_id
term: a failed record at img_id 0 charges its natural bytes
there at 36 while falling here — the img_id separation), weigh
the failed-with-img_id records at natural dims (op 225 — NO
dec-nonzero terms: a record at dec_w 0 still charges its natural
bytes there at 100 while falling here — the dec separation),
weigh the failed-with-img_id records at decoded dims (op 224),
weigh the failed records standing natural at decoded dims
(op 237) and weigh the failed records at natural dims (op 214)
yet never how many NATURAL bytes the failed-with-img_id records
standing decoded weigh under the failed-with-img_id gate plus
the decoded terms alone, because op 235 demands no img_id term,
op 225 demands no dec-nonzero terms, op 228 additionally demands
both natural dims nonzero, and op 224 charges decoded dims
instead. Pure, keyed by nothing.
Probe-verified: fresh 0; page adopted not-failed: 0 with op 225
pinned 0 / op 231 pinned 160 (failed-term control); page failed
nat5x5 dec3x7 img9: 100 with ops 225/235 pinned 100/100; failed
img0 nat9x1 dec2x3: 0 while op 235 stands at 36 (img_id
separation); failed img4 nat0x5 dec3x7: 0 charging a zero term
with op 216 pinned 1 / op 224 pinned 84 while op 236 stands at
84 (nat separation); nat 5x0: 0 likewise; failed img4 nat5x5
dec0x9: 0 with op 225 pinned 100 (dec separation); dec3x0: 0
likewise; idx0 restamp failed: 800 with op 225 pinned 900 / op
235 pinned 800 (idx 1 at dec_h 0 falls out); chrome failed nat4x4
dec2x6: 64; OOR stamps move nothing; dom_reset gated 0. Ops
0-237 untouched. No `__hk_*` prim (#19, grep-verified). Wired
into multidoc-test.

Verified (Linux, bases 73e4c21/78f5726): RED pre-fix RESULT FAIL
exit 1 (8 legs); fiddecnat_route_doc RESULT PASS; multidoc-test
PASS (102 RESULT PASS legs, core_snapshot included in the run —
batch 115's "101 RESULT PASS" was that batch's own claim and
this run's count is the higher one, fresh-counted);
prior image-family judges re-run PASS
(decimg/failimg/faildec/failnat/bothimg/bothdec/bothnat/
bothdecg/fimgid/fdecid/fbdec/fnatb/fnatc/fnatd/fnate/fnatf/
adonatb/adodedb/fbothc/fbothn/fbothd/fdecnat/fdecdec/fnatdec —
24);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (10/10; run with this
worktree's own CARGO_TARGET_DIR=build/cargo110); page-click
exit 0; form-input ALL PASS; pointer-selection exit 0;
citations 1929 PASS; regression_gate --help exit 0 + --self-test
PASS; WPT url (--hokka-only) 912/915, 3 failed, 0
crashed/timed_out (JSON identical to batch 115 modulo duration
keys, verified programmatically). Full regression_gate not
re-run (pre-existing m2_net denial failure since batch 51,
unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch116*.log.
#206 stays OPEN. Not pushed to main.

Raw logs: raw/judges-batch116a-red.log,
raw/judges-batch116-fiddecnat.log (in multidoc log),
raw/judges-batch116-multidoc.log,
raw/judges-batch116-v8.log, raw/judges-batch116-pageclick.log,
raw/judges-batch116-forminput.log, raw/judges-batch116-pointersel.log,
raw/judges-batch116-citations.log, raw/judges-batch116-rg-help.log,
raw/judges-batch116-rg-selftest.log, raw/judges-batch116-wpt.log,
raw/judges-batch116-wpt.json, raw/judges-batch116-wpt.html,
raw/cmp-batch116.py, raw/cmp-batch116.log, raw/probe-batch116.c/log.
raw/judges-batch116-<family>.log (24 prior-family re-runs).

Batch 117 (commits `7041c36` RED judge, fix commit; base `f38f80f`):
failed-with-img_id DECODED-gated DECODED-image bytes resolve in
named document. New numeric op 239 on `hokka_doc_state_op` sums
`dec_w*dec_h*4` over records with
`failed != 0 AND img_id != 0 AND dec_w != 0 AND dec_h != 0` (the
decoded-bytes twin of `failed_id_decoded_natural_image_bytes`
op 238; NO nat-nonzero terms — a record at nat_w 0 still
charges its decoded bytes here in full while falling out of
op 229). Until op 239 a host auditing a failed decode could
count the failed-with-img_id decoded records (op 223), weigh
the failed-with-img_id records at decoded dims (op 224 — NO
dec-nonzero terms: a record at dec_w 0 charges a zero term
there while falling here), weigh the failed-with-img_id
records standing decoded at natural dims (op 238 — the
natural charge: the same records weigh 100 there while
weighing 84 here), weigh the failed records standing decoded
at decoded dims (op 236 — NO img_id term: a failed record at
img_id 0 charges its decoded bytes there at 24 while falling
here), weigh the failed-with-img_id both-dims records at
decoded dims (op 229 — both nat-nonzero terms additionally)
and weigh the failed records at decoded dims (op 215) yet
never how many DECODED bytes the failed-with-img_id records
standing decoded weigh under the failed-with-img_id gate plus
the decoded terms alone, because op 224 demands no
dec-nonzero terms, op 238 charges natural dims instead,
op 236 demands no img_id term, and op 229 additionally
demands both natural dims nonzero. Pure, keyed by nothing.
Probe-verified: fresh 0; page adopted not-failed: 0 with
op 224 pinned 0 / op 231 pinned 160 (failed-term control);
page failed nat5x5 dec3x7 img9: 84 with ops 224/236 pinned
84/84 and op 238 pinned 100; failed img0 nat9x1 dec2x3: 0
while op 236 stands at 24 (img_id separation); failed img4
nat0x5 dec3x7: 84 in full with op 224 pinned 84 while op 229
falls to 0 and op 238 stands at 0 (nat separation); nat 5x0:
84 likewise; failed img4 nat5x5 dec0x9: 0 with op 224 at 0
while op 225 pinned 100 (dec separation); dec3x0: 0 likewise;
idx0 restamp failed: 160 with ops 224/236 pinned 160/160 and
op 238 pinned 800 (idx 1 at dec_h 0 falls out); chrome failed
nat4x4 dec2x6: 48; OOR stamps move nothing; dom_reset gated
0. Ops 0-238 untouched. No `__hk_*` prim (#19,
grep-verified). Wired into multidoc-test.

Verified (Linux, bases f38f80f/7041c36): RED pre-fix RESULT
FAIL exit 1 (10 legs); fiddecdec_route_doc RESULT PASS;
multidoc-test PASS (103 RESULT PASS legs, core_snapshot
included in the run, fresh-counted); prior image-family
judges re-run PASS
(decimg/failimg/faildec/failnat/bothimg/bothdec/bothnat/
bothdecg/fimgid/fdecid/fbdec/fnatb/fnatc/fnatd/fnate/fnatf/
adonatb/adodedb/fbothc/fbothn/fbothd/fdecnat/fdecdec/fnatdec/
fiddecnat — 25);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (10/10; run with this
worktree's own CARGO_TARGET_DIR=build/cargo110); page-click
exit 0; form-input ALL PASS; pointer-selection exit 0;
citations 1936 PASS; regression_gate --help exit 0 +
--self-test PASS; WPT url (--hokka-only) 912/915, 3 failed, 0
crashed/timed_out (JSON identical to batch 116 modulo
duration keys, verified programmatically). Full
regression_gate not re-run (pre-existing m2_net denial
failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch117*.log.
#206 stays OPEN. Not pushed to main.

Raw logs: raw/judges-batch117a-red.log,
raw/judges-batch117-fiddecdec.log (in multidoc log),
raw/judges-batch117-multidoc.log,
raw/judges-batch117-v8.log, raw/judges-batch117-pageclick.log,
raw/judges-batch117-forminput.log, raw/judges-batch117-pointersel.log,
raw/judges-batch117-citations.log, raw/judges-batch117-rg-help.log,
raw/judges-batch117-rg-selftest.log, raw/judges-batch117-wpt.log,
raw/judges-batch117-wpt.json, raw/judges-batch117-wpt.html,
raw/cmp-batch117.py, raw/cmp-batch117.log, raw/probe-batch117.c/log.
raw/judges-batch117-<family>.log (25 prior-family re-runs).

Batch 118 (commits `6577204` RED judge, fix commit; base `137377c`):
failed-with-img_id NATURAL-gated DECODED-image bytes resolve in
named document. New numeric op 240 on `hokka_doc_state_op` sums
`dec_w*dec_h*4` over records with
`failed != 0 AND img_id != 0 AND nat_w != 0 AND nat_h != 0` (the
decoded-bytes twin of `failed_natural_decoded_image_bytes`
op 237; NO dec-nonzero terms — a record at dec_w 0 charges a
zero term here while falling out of op 229/op 239). Until
op 240 a host auditing a failed decode could count the
failed-with-img_id natural records (op 226), weigh the
failed-with-img_id records at decoded dims (op 224 — NO
nat-nonzero terms: a record at nat_w 0 charges its decoded
bytes there in full while falling here), weigh the failed
records standing natural at decoded dims (op 237 — NO img_id
term: a failed record at img_id 0 charges its decoded bytes
there at 24 while falling here), weigh the failed-with-img_id
records standing decoded at decoded dims (op 239 — the
decoded gate: a record at dec_w 0 falls there while charging
a zero term here), weigh the failed-with-img_id both-dims
records at decoded dims (op 229 — dec-nonzero terms
additionally) and weigh the failed records at decoded dims
(op 215) yet never how many DECODED bytes the
failed-with-img_id records standing natural weigh under the
failed-with-img_id gate plus the natural terms alone, because
op 224 demands no nat-nonzero terms, op 237 demands no
img_id term, op 239 demands decoded-nonzero terms instead of
natural terms, and op 229 additionally demands both decoded
dims nonzero. Pure, keyed by nothing.
Probe-verified: fresh 0; page adopted not-failed: 0 with
op 224 pinned 0 / op 231 pinned 160 (failed-term control);
page failed nat5x5 dec3x7 img9: 84 with ops 237/239 pinned
84/84; failed img0 nat9x1 dec2x3: 0 while op 237 stands at
24 (img_id separation); failed img4 nat0x5 dec3x7: 0 with
op 224 pinned 84 and op 239 pinned 84 (nat separation);
nat 5x0: 0 likewise; failed img4 nat5x5 dec0x9: 0 charging
a zero term with op 239/229 falling to 0 while op 225 pinned
100 (dec separation); dec3x0: 0 likewise; idx0 restamp
failed: 160 with op 238 pinned 800 (idx 1 at dec_h 0 charging
a zero term here); chrome failed nat4x4 dec2x6: 48; OOR
stamps move nothing; dom_reset gated 0. Ops 0-239 untouched.
No `__hk_*` prim (#19, grep-verified). Wired into
multidoc-test.

Verified (Linux, bases 137377c/6577204): RED pre-fix RESULT
FAIL exit 1 (8 legs); fidnatdec_route_doc RESULT PASS;
multidoc-test PASS (104 RESULT PASS legs, core_snapshot
included in the run, fresh-counted); prior image-family
judges re-run PASS
(decimg/failimg/faildec/failnat/bothimg/bothdec/bothnat/
bothdecg/fimgid/fdecid/fbdec/fnatb/fnatc/fnatd/fnate/fnatf/
adonatb/adodedb/fbothc/fbothn/fbothd/fdecnat/fdecdec/fnatdec/
fiddecnat/fiddecdec — 26);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (10/10; run with this
worktree's own CARGO_TARGET_DIR=build/cargo110); page-click
exit 0; form-input ALL PASS; pointer-selection exit 0;
citations 1943 PASS; regression_gate --help exit 0 +
--self-test PASS; WPT url (--hokka-only) 912/915, 3 failed, 0
crashed/timed_out (JSON identical to batch 117 modulo
duration keys, verified programmatically). Full
regression_gate not re-run (pre-existing m2_net denial
failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch118*.log.
#206 stays OPEN. Not pushed to main.

Raw logs: raw/judges-batch118a-red.log,
raw/judges-batch118-fidnatdec.log (in multidoc log),
raw/judges-batch118-multidoc.log,
raw/judges-batch118-v8.log, raw/judges-batch118-pageclick.log,
raw/judges-batch118-forminput.log, raw/judges-batch118-pointersel.log,
raw/judges-batch118-citations.log, raw/judges-batch118-rg-help.log,
raw/judges-batch118-rg-selftest.log, raw/judges-batch118-wpt.log,
raw/judges-batch118-wpt.json, raw/judges-batch118-wpt.html,
raw/cmp-batch118.py, raw/cmp-batch118.log, raw/probe-batch118.c/log,
raw/run-batch118-phase1.py, raw/run-batch118-phase2.py.
raw/judges-batch118-<family>.log (26 prior-family re-runs).

## Batch 119 — failed natural-gated natural bytes resolve in named document

New numeric op 241 on `hokka_doc_state_op` sums `nat_w*nat_h*4`
over failed records whose natural dims are BOTH nonzero — NO
img_id term, NO dec-nonzero terms (the exact gate of op 217
plus the natural charge; the natural-charge twin of batch-115
op 237 on the same F-family gate). Until op 241 a host auditing
a failed decode could weigh the failed records at natural dims
(op 214 — NO nat-nonzero terms: a record at nat_w 0 charges a
zero term there while falling here), weigh the failed records
standing natural at decoded dims (op 237 — the decoded charge:
the same records weigh 84 there while weighing 100 here),
weigh the failed-with-img_id records standing natural at
natural dims (op 225 — the img_id term: a failed record at
img_id 0 still weighs its natural bytes here in full while
falling out of op 225), weigh the failed both-dims records at
natural dims (op 233 — dec-nonzero terms additionally: a
failed record at dec_w 0 drops out of op 233 while weighing
its natural bytes here in full) and count the failed natural
records (op 217) yet never how many NATURAL bytes the failed
records standing natural weigh under the failed gate plus the
natural terms alone, because op 214 demands no nat-nonzero
terms, op 237 charges decoded dims instead, op 225 demands an
img_id term, and op 233 additionally demands both decoded
dims nonzero. Pure, keyed by nothing.
Probe-verified: fresh 0; page adopted not-failed: 0 with
op 224 pinned 0 / op 231 pinned 160 (failed-term control);
page failed nat5x5 dec3x7 img9: 100 with ops 214/225/233 pinned
100/100/100 and op 237 pinned 84; failed img0 nat9x1 dec2x3:
36 in full while op 225 falls to 0 with op 214 pinned 36
(img_id separation, inverted); failed img4 nat0x5 dec3x7: 0
with op 214 charging a zero term and op 239 pinned 84 (nat
separation); nat 5x0: 0 likewise; failed img4 nat5x5 dec0x9:
100 in full with op 233 falling to 0 while op 225 pinned 100
(dec separation, inverted); dec3x0: 100 likewise; idx0 restamp
failed: 900 with op 233 pinned 800 (idx 1 at dec_h 0 still
weighing its natural bytes here in full), op 214 pinned 900,
op 240 pinned 160; chrome failed nat4x4 dec2x6: 64; OOR
stamps move nothing; dom_reset gated 0. Ops 0-240 untouched.
No `__hk_*` prim (#19, grep-verified). Wired into
multidoc-test.

Verified (Linux, bases 1efcd23/2919673): RED pre-fix RESULT
FAIL exit 1 (11 legs); fnatnatb_route_doc RESULT PASS;
multidoc-test PASS (105 RESULT PASS legs, core_snapshot
included in the run, fresh-counted); prior image-family
judges re-run PASS
(decimg/failimg/faildec/failnat/bothimg/bothdec/bothnat/
bothdecg/fimgid/fdecid/fbdec/fnatb/fnatc/fnatd/fnate/fnatf/
adonatb/adodedb/fbothc/fbothn/fbothd/fdecnat/fdecdec/fnatdec/
fiddecnat/fiddecdec/fidnatdec — 27);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (10/10; run with this
worktree's own CARGO_TARGET_DIR=build/cargo110); page-click
exit 0; form-input ALL PASS; pointer-selection exit 0;
citations 1950 PASS; regression_gate --help exit 0 +
--self-test PASS; WPT url (--hokka-only) 912/915, 3 failed, 0
crashed/timed_out (JSON identical to batch 118 modulo
duration keys, verified programmatically). Full
regression_gate not re-run (pre-existing m2_net denial
failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch119*.log.
#206 stays OPEN. Not pushed to main.

Raw logs: raw/judges-batch119a-red.log,
raw/judges-batch119-fnatnatb.log (in multidoc log),
raw/judges-batch119-multidoc.log,
raw/judges-batch119-v8.log, raw/judges-batch119-pageclick.log,
raw/judges-batch119-forminput.log, raw/judges-batch119-pointersel.log,
raw/judges-batch119-citations.log, raw/judges-batch119-rg-help.log,
raw/judges-batch119-rg-selftest.log, raw/judges-batch119-wpt.log,
raw/judges-batch119-wpt.json, raw/judges-batch119-wpt.html,
raw/cmp-batch119.py, raw/cmp-batch119.log, raw/probe-batch119.c/log,
raw/run-batch119-phase1.py, raw/run-batch119-phase2.py.
raw/judges-batch119-<family>.log (27 prior-family re-runs).

## Batch 120 — failed-with-img_id natural-gated natural bytes resolve in named document

New numeric op 242 on `hokka_doc_state_op` sums `nat_w*nat_h*4`
over failed records carrying a nonzero `img_id` whose natural
dims are BOTH nonzero — NO dec-nonzero terms (the exact gate of
op 226 plus the natural charge; the natural-charge twin of
batch-118 op 240 on the same FI+nat gate). Until op 242 a host
auditing a failed decode could weigh the failed-with-img_id
records at natural dims (op 225 — NO nat-nonzero terms: a record
at nat_w 0 charges a zero term there while falling here), weigh
the failed records standing natural at natural dims (op 241 —
NO img_id term: a failed record at img_id 0 weighs its natural
bytes there in full at 36 while falling here), weigh the
failed-with-img_id records standing natural at decoded dims
(op 240 — the decoded charge: the same records weigh 84 there
while weighing 100 here), weigh the failed-with-img_id both-dims
records at natural dims (op 228 — dec-nonzero terms additionally:
a failed record at dec_w 0 drops out of op 228 while weighing
its natural bytes here in full) and count the
failed-with-img_id natural records (op 226) yet never how many
NATURAL bytes the failed-with-img_id records standing natural
weigh under the failed-with-img_id gate plus the natural terms
alone, because op 225 demands no nat-nonzero terms, op 241
demands no img_id term, op 240 charges decoded dims instead, and
op 228 additionally demands both decoded dims nonzero. Pure,
keyed by nothing.
Probe-verified: fresh 0; page adopted not-failed: 0 with
op 225 pinned 0 / op 231 pinned 160 (failed-term control);
page failed nat5x5 dec3x7 img9: 100 with ops 225/241 pinned
100/100 and op 240 pinned 84; failed img0 nat9x1 dec2x3: 0
while op 241 stands at 36 (img_id separation); failed img4
nat0x5 dec3x7: 0 with op 225 charging a zero term, op 214 at 0
and op 239 pinned 84 (nat separation); nat 5x0: 0 likewise;
failed img4 nat5x5 dec0x9: 100 in full with op 228 falling to 0
while op 225 pinned 100 (dec separation); dec3x0: 100 likewise;
idx0 restamp failed: 900 with op 228 pinned 800 (idx 1 at
dec_h 0 still weighing its natural bytes here in full),
op 225 pinned 900, op 240 pinned 160; chrome failed nat4x4
dec2x6: 64; OOR stamps move nothing; dom_reset gated 0. Ops
0-241 untouched. No `__hk_*` prim (#19, grep-verified). Wired
into multidoc-test.

Verified (Linux, bases 80ac772/f527257): RED pre-fix RESULT
FAIL exit 1 (10 legs); fidnatnatb_route_doc RESULT PASS;
multidoc-test PASS (106 RESULT PASS legs, core_snapshot
included in the run, fresh-counted); prior image-family
judges re-run PASS
(decimg/failimg/faildec/failnat/bothimg/bothdec/bothnat/
bothdecg/fimgid/fdecid/fbdec/fnatb/fnatc/fnatd/fnate/fnatf/
adonatb/adodedb/fbothc/fbothn/fbothd/fdecnat/fdecdec/fnatdec/
fiddecnat/fiddecdec/fidnatdec/fnatnatb — 28);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (10/10; run with this
worktree's own CARGO_TARGET_DIR=build/cargo110); page-click
exit 0; form-input ALL PASS; pointer-selection exit 0;
citations 1957 PASS; regression_gate --help exit 0 +
--self-test PASS; WPT url (--hokka-only) 912/915, 3 failed, 0
crashed/timed_out (JSON identical to batch 119 modulo
duration keys, verified programmatically). Full
regression_gate not re-run (pre-existing m2_net denial
failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch120*.log.
#206 stays OPEN. Not pushed to main.

Raw logs: raw/judges-batch120a-red.log,
raw/judges-batch120-fidnatnatb.log (in multidoc log),
raw/judges-batch120-multidoc.log,
raw/judges-batch120-v8.log, raw/judges-batch120-pageclick.log,
raw/judges-batch120-forminput.log, raw/judges-batch120-pointersel.log,
raw/judges-batch120-citations.log, raw/judges-batch120-rg-help.log,
raw/judges-batch120-rg-selftest.log, raw/judges-batch120-wpt.log,
raw/judges-batch120-wpt.json, raw/judges-batch120-wpt.html,
raw/cmp-batch120.py, raw/cmp-batch120.log, raw/probe-batch120.c/log,
raw/run-batch120-phase1.py, raw/run-batch120-phase2.py.
raw/judges-batch120-<family>.log (28 prior-family re-runs).

## Batch 121 — with-img_id image count resolves in named document

New numeric op 243 on `hokka_doc_state_op` counts records
carrying a nonzero `img_id` — NO failed term, NO
nat-nonzero terms, NO dec-nonzero terms (the identity-gate
parent of batch-90 op 209 and batch-100 op 222). Until
op 243 a host auditing image adoption could count the
adopted records (op 209 — nat-nonzero terms: a record at
nat_w 0 still carries its img_id here while falling out
of op 209), count the failed records (op 211 — the failed
term: a failed record at img_id 0 counts there while
falling here), count the failed-with-img_id records
(op 222 — ALSO the failed term: an adopted not-failed
record counts here at once while op 222 stands at 0),
count the failed-with-img_id decoded records (op 223) and
count the failed-with-img_id natural records (op 226)
yet never how many records carry a nonzero `img_id`
under no other gate term, because op 209 additionally
demands both natural dims nonzero, op 211 counts the
failed term instead, and op 222 demands the failed term
too. Pure, keyed by nothing.
Probe-verified: fresh 0; page adopted not-failed img7:
1 with op 209 pinned 1, op 211/222 pinned 0/0;
page idx1 failed img9: 2 with op 209/222 pinned 2/1;
failed img0: 1 (idx 1 falls, adopted idx 0 stands) with
op 211/209 pinned 1/1; failed img4 nat0x5: 2 in full
with op 218 at 0 and op 222 pinned 1; nat 5x0: 2
likewise; failed img4 dec0x9: 2 in full with op 213
pinned 1; dec3x0: 2 likewise; idx0 restamp failed: 2
(failed toggle moves nothing) with op 211/222 pinned
2/2; chrome failed img11: 1; OOR stamps move nothing;
dom_reset gated 0. Ops 0-242 untouched.
No `__hk_*` prim (#19, grep-verified). Wired into
multidoc-test.

Verified (Linux, bases 2b621d4/0b190d2): RED pre-fix
RESULT FAIL exit 1 (14 legs); imgidcnt_route_doc RESULT
PASS; multidoc-test PASS (107 RESULT PASS legs,
core_snapshot included in the run, fresh-counted);
prior image-family judges re-run PASS (29, incl.
fidnatnatb); v8-judge ALL V0 REAL-V8 JUDGES PASSED
(10/10; run with this worktree's own
CARGO_TARGET_DIR=build/cargo110); page-click exit 0;
form-input ALL PASS; pointer-selection exit 0;
citations 1964 PASS; regression_gate --help exit 0 +
--self-test PASS; WPT url (--hokka-only) 912/915,
3 failed, 0 crashed/timed_out (JSON identical to
batch 120 modulo duration keys, verified
programmatically). Full regression_gate not re-run
(pre-existing m2_net denial failure since batch 51,
unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch121*.log.
#206 stays OPEN. Not pushed to main.

Raw logs: raw/judges-batch121a-red.log,
raw/judges-batch121-imgidcnt.log (in multidoc log),
raw/judges-batch121-multidoc.log,
raw/judges-batch121-v8.log, raw/judges-batch121-pageclick.log,
raw/judges-batch121-forminput.log, raw/judges-batch121-pointersel.log,
raw/judges-batch121-citations.log, raw/judges-batch121-rg-help.log,
raw/judges-batch121-rg-selftest.log, raw/judges-batch121-wpt.log,
raw/judges-batch121-wpt.json, raw/judges-batch121-wpt.html,
raw/cmp-batch121.py, raw/cmp-batch121.log, raw/probe-batch121.c/log,
raw/run-batch121-phase1.py, raw/run-batch121-phase2.py.
raw/judges-batch121-<family>.log (29 prior-family re-runs).

## Batch 122 — with-img_id natural bytes resolve in named document

New numeric op 244 on `hokka_doc_state_op` sums
RGBA8 natural-pixel bytes (nat_w*nat_h*4) over the
records carrying a nonzero `img_id` — NO failed term, NO
nat-nonzero terms, NO dec-nonzero terms (the
identity-gate parent of batch-90 op 194 and batch-103
op 225; byte twin of batch-121 op 243). Until op 244 a
host auditing image adoption could weigh the adopted
records (op 194 — nat-nonzero terms: a record at nat_w 0
charges a zero term here while falling out of op 194),
count the with-img_id records (op 243 — the same stamps
count 2 there while weighing 900 here), weigh the
failed-with-img_id records (op 225 — ALSO the failed
term: an adopted not-failed record weighs here at once
at 800 while op 225 stands at 0) and weigh the failed
records at natural dims (op 214 — the failed term, NO
img_id term: a failed record at img_id 0 weighs 36 there
while falling here) yet never how many natural bytes the
records carrying a nonzero `img_id` weigh under no other
gate term, because op 194 additionally demands both
natural dims nonzero, op 243 counts records instead, and
op 225 demands the failed term too. Pure, keyed by
nothing.
Probe-verified: fresh 0; page adopted not-failed img7:
800 with op 194 pinned 800, op 211/222 pinned 0/0;
page idx1 failed img9: 900 with op 194/222 pinned 900/1;
failed img0: 800 (idx 1 falls at img_id 0, adopted idx 0
stands at 800) with op 214/241 pinned 36/36 and op 194
pinned 800; failed img4 nat0x5: 800 in full (idx 1
charges a zero term) with op 225/218 pinned 0/0; nat 5x0:
800 likewise; failed img4 dec0x9: 900 in full with
op 228 pinned 0 and op 225 pinned 100; dec3x0: 900
likewise; idx0 restamp failed: 900 (failed toggle moves
nothing) with op 211/222 pinned 2/2; chrome failed img11:
64; OOR stamps move nothing; dom_reset gated 0. Ops
0-243 untouched. No `__hk_*` prim (#19,
grep-verified). Wired into multidoc-test.

Verified (Linux, bases f677cba/9e0faf1): RED pre-fix
RESULT FAIL exit 1 (14 legs); idnatb_route_doc RESULT
PASS; multidoc-test PASS (108 RESULT PASS legs,
core_snapshot included in the run, fresh-counted);
prior image-family judges re-run PASS (30, incl.
imgidcnt); v8-judge ALL V0 REAL-V8 JUDGES PASSED
(10/10; run with this worktree's own
CARGO_TARGET_DIR=build/cargo110); page-click exit 0;
form-input ALL PASS; pointer-selection exit 0;
citations 1971 PASS; regression_gate --help exit 0 +
--self-test PASS; WPT url (--hokka-only) 912/915,
3 failed, 0 crashed/timed_out (JSON identical to
batch 121 modulo duration keys, verified
programmatically). Full regression_gate not re-run
(pre-existing m2_net denial failure since batch 51,
unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch122*.log.
#206 stays OPEN. Not pushed to main.

Raw logs: raw/judges-batch122a-red.log,
raw/judges-batch122-idnatb.log (in multidoc log),
raw/judges-batch122-multidoc.log,
raw/judges-batch122-v8.log, raw/judges-batch122-pageclick.log,
raw/judges-batch122-forminput.log, raw/judges-batch122-pointersel.log,
raw/judges-batch122-citations.log, raw/judges-batch122-rg-help.log,
raw/judges-batch122-rg-selftest.log, raw/judges-batch122-wpt.log,
raw/judges-batch122-wpt.json, raw/judges-batch122-wpt.html,
raw/cmp-batch122.py, raw/cmp-batch122.log, raw/probe-batch122.c/log,
raw/run-batch122-phase1.py, raw/run-batch122-phase2.py.
raw/judges-batch122-<family>.log (30 prior-family re-runs).

## Batch 123 — with-img_id decoded bytes resolve in named document

New numeric op 245 on `hokka_doc_state_op` sums
RGBA8 decoded-pixel bytes (dec_w*dec_h*4) over the
records carrying a nonzero `img_id` — NO failed term, NO
nat-nonzero terms, NO dec-nonzero terms (the
identity-gate parent of batch-92 op 212 and batch-102
op 224; decoded twin of batch-122 op 244). Until op 245 a
host auditing image adoption could weigh the adopted
records at decoded dims (op 212 — nat-nonzero terms: a
record at nat_w 0 still carries its decoded pixels here
while falling out of op 212), count the with-img_id
records (op 243 — the same stamps count 2 there while
weighing 244 here), weigh the with-img_id records at
natural dims (op 244 — the same stamps weigh 900 there
while weighing 244 here), weigh the failed-with-img_id
records at decoded dims (op 224 — ALSO the failed term:
an adopted not-failed record weighs here at once at 160
while op 224 stands at 0) and weigh the failed records
at decoded dims (op 215 — the failed term, NO img_id
term: a failed record at img_id 0 weighs 24 there while
falling here) yet never how many decoded bytes the
records carrying a nonzero `img_id` weigh under no other
gate term, because op 212 additionally demands both
natural dims nonzero, op 243 counts records instead,
op 244 charges natural dims, and op 224 demands the
failed term too. Pure, keyed by nothing.
Probe-verified: fresh 0; page adopted not-failed img7:
160 with op 212 pinned 160, op 211/224 pinned 0/0;
page idx1 failed img9: 244 with op 212/222 pinned 244/1;
failed img0: 160 (idx 1 falls at img_id 0, adopted idx 0
stands at 160) with op 215 pinned 24 and op 212 pinned
160; failed img4 nat0x5: 244 in full with op 212 pinned
160 and op 221 pinned 0; nat 5x0: 244 likewise with
op 224 pinned 84; failed img4 dec0x9: 160 (idx 1 charges
a zero term) with op 229/224 pinned 0/0; dec3x0: 160
likewise with op 244 pinned 900; idx0 restamp failed:
160 (failed toggle moves nothing) with op 211/222
pinned 2/2; chrome failed img11: 48; OOR stamps move
nothing; dom_reset gated 0. Ops 0-244 untouched. No
`__hk_*` prim (#19, grep-verified). Wired into
multidoc-test.

Verified (Linux, bases fa29c77/a17af9c): RED pre-fix
RESULT FAIL exit 1 (14 legs); iddecb_route_doc RESULT
PASS; multidoc-test PASS (109 RESULT PASS legs,
core_snapshot included in the run, fresh-counted);
prior image-family judges re-run PASS (31, incl.
idnatb); v8-judge ALL V0 REAL-V8 JUDGES PASSED
(10/10; run with this worktree's own
CARGO_TARGET_DIR=build/cargo110); page-click exit 0;
form-input ALL PASS; pointer-selection exit 0;
citations 1978 PASS; regression_gate --help exit 0 +
--self-test PASS; WPT url (--hokka-only) 912/915,
3 failed, 0 crashed/timed_out (JSON identical to
batch 122 modulo duration keys, verified
programmatically). Full regression_gate not re-run
(pre-existing m2_net denial failure since batch 51,
unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch123*.log.
#206 stays OPEN. Not pushed to main.

Raw logs: raw/judges-batch123a-red.log,
raw/judges-batch123-iddecb.log (in multidoc log),
raw/judges-batch123-multidoc.log,
raw/judges-batch123-v8.log, raw/judges-batch123-pageclick.log,
raw/judges-batch123-forminput.log, raw/judges-batch123-pointersel.log,
raw/judges-batch123-citations.log, raw/judges-batch123-rg-help.log,
raw/judges-batch123-rg-selftest.log, raw/judges-batch123-wpt.log,
raw/judges-batch123-wpt.json, raw/judges-batch123-wpt.html,
raw/cmp-batch123.py, raw/cmp-batch123.log, raw/probe-batch123.c/log,
raw/run-batch123-phase1.py, raw/run-batch123-phase2.py.
raw/judges-batch123-<family>.log (31 prior-family re-runs).

## Batch 124 — with-img_id decoded count resolves in named document

New numeric op 246 on `hokka_doc_state_op` counts the
records carrying a nonzero `img_id` at BOTH decoded dims
(img_id!=0 AND dec_w!=0 AND dec_h!=0) — NO failed term, NO
nat-nonzero terms (the decoded-dims count twin of batch-123
op 245's img_id-only gate; exactly as batch-101 op 223
twins op 216 on the failed gate). Until op 246 a host
auditing image adoption could count the with-img_id
records (op 243 — NO dec terms: a record at dec_w 0 still
counts there while falling here), count the adopted
records at both dims (op 213 — nat terms TOO: a record at
nat_w 0 still counts here while falling out of op 213),
count the failed decoded-with-img_id records (op 223 —
the failed term TOO: an adopted not-failed record counts
here at once while op 223 stands at 0), count the failed
decoded records (op 216 — the failed term, NO img_id term:
a failed record at img_id 0 counts there while falling
here) and weigh the with-img_id records at decoded dims
(op 245 — bytes instead of records: the same stamps weigh
160 there while counting 1 here) yet never how many
records carry a nonzero `img_id` at both decoded dims
under no other gate term. Pure, keyed by nothing.
Probe-verified: fresh 0; page adopted not-failed img7:
1 with op 213 pinned 1, op 211/223 pinned 0/0; page idx1
failed img9: 2 with op 213/223 pinned 2/1; failed img0:
1 (idx 1 falls at img_id 0, adopted idx 0 stands) with
op 216 pinned 1 and op 223 pinned 0; failed img4 nat0x5:
2 in full with op 213 pinned 1 and op 223 pinned 1;
nat 5x0: 2 likewise with op 213 pinned 1; failed img4
dec0x9: 1 (idx 1 falls) with op 223 pinned 0 and op 243
pinned 2; dec3x0: 1 likewise with op 245 pinned 160;
idx0 restamp failed: 1 (failed toggle moves nothing;
idx 0 counts at dec 5x8, idx 1 falls at dec_h 0) with
op 211/222 pinned 2/2 and op 213/223 pinned 1/1;
chrome failed img11: 1; OOR stamps move nothing;
dom_reset gated 0. Ops 0-245 untouched. No `__hk_*` prim
(#19, grep-verified). Wired into multidoc-test.

Verified (Linux, bases 8f96f71/076076a): RED pre-fix
RESULT FAIL exit 1 (14 legs, zero-figure legs pass
pre-fix by construction); iddecc_route_doc RESULT
PASS; multidoc-test PASS (110 RESULT PASS legs,
core_snapshot included in the run, fresh-counted);
prior image-family judges re-run PASS (32, incl.
iddecb); v8-judge ALL V0 REAL-V8 JUDGES PASSED (10/10;
run with this worktree's own
CARGO_TARGET_DIR=build/cargo110); page-click exit 0;
form-input ALL PASS; pointer-selection exit 0;
citations 1985 PASS; regression_gate --help exit 0 +
--self-test PASS; WPT url (--hokka-only) 912/915,
3 failed, 0 crashed/timed_out (JSON identical to
batch 123 modulo duration keys, verified
programmatically). Full regression_gate not re-run
(pre-existing m2_net denial failure since batch 51,
unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch124*.log.
#206 stays OPEN. Not pushed to main.

## Batch 136 — unfailed decoded bytes resolve in named document

New numeric op 258 on `hokka_doc_state_op` sums
RGBA8 decoded-pixel bytes (dec_w*dec_h*4) over the
records whose host decode stamp did not fail
(`failed == 0`) — NO img_id term, NO nat-nonzero terms,
NO dec-nonzero terms (the decoded-bytes twin of batch-135
op 257's unfailed natural bytes; the complement twin of
`failed_image_decoded_bytes` op 215). Until op 258 a host
auditing image adoption could count the unfailed records
(op 256 — a fresh record counts there at once at 2/1 while
this sum stands at 0/0), weigh the unfailed records at
natural dims (op 257 — the natural twin: the same stamps
weigh 800 there while weighing 160 here), weigh ALL
decoded bytes (op 250 — the ungated parent: once any record
stands failed at nonzero decoded dims, op 250 stands at
244 total while this sum stands at 160), weigh the FAILED
decoded bytes (op 215 — the complement itself: this sum
resolves op 258 + op 215 == op 250 on every stamp, pinned
160+84==244 with one record failed at 3x7, 160+24==184 at
img_id 0, 160+0==160 at dec_w 0, 0+160==160 with both
failed, and 0+48==48 in chrome), and weigh the adopted
decoded bytes (op 212 — the adopted idx 0 weighs the same
160 here at once, pinned overlap; a failed record
restamped to img_id 0 still weighs there at 24 while
falling here) yet never how many decoded bytes stand
UNFAILED under no other term, because op 250 weighs the
failed records too, op 215 weighs the failed complement,
op 257 charges natural dims, op 212 demands an img_id and
nonzero natural dims, and op 256 counts without weighing.
Pure, keyed by nothing.

Probe-verified: fresh 0/0 (op 256 at 2/1); idx0 adopted
not-failed: 160 with op 212 pinned 160, op 215 pinned 0,
op 250 pinned 160, op 257 pinned 800 (charge separation);
idx1 failed img9 nat5x5 dec3x7: 160 still with op 212
pinned 244, op 215 pinned 84, op 250 pinned 244 (partition
160+84==244); failed img0 nat9x1 dec2x3: 160 still with
op 215 pinned 24, op 250 pinned 184 (partition
160+24==184); failed img4 nat0x5 / nat5x0: 160 still with
op 215 pinned 84; failed img4 dec0x9 / dec3x0: 160 still
with op 215 pinned 0, op 250 pinned 160 (partition
160+0==160); idx0 restamp failed: 0 (every record failed)
with op 215 pinned 160, op 250 pinned 160 (partition
0+160==160), op 257 pinned 0; chrome failed img11 nat4x4
dec2x6: 0 with op 215 pinned 48, op 250 pinned 48
(partition 0+48==48); OOR stamps move nothing; dom_reset
gated 0, reload restores the zero charge with op 256 back
to 2. Ops 0-257 untouched. No `__hk_*` prim (#19,
grep-verified: 0 matches for hokka_doc_state_op in
host/js_prims.c). Wired into multidoc-test.

Verified (Linux, bases 1e602ab/c629fc1): RED pre-fix
RESULT FAIL exit 1 (7 legs); unfaileddecb_route_doc
RESULT PASS; multidoc-test PASS (122 RESULT PASS legs,
core_snapshot included); prior image-family judges
re-run PASS (44, incl. unfailednb); v8-judge ALL V0
REAL-V8 JUDGES PASSED (own CARGO_TARGET_DIR=build/cargo136);
page-click exit 0; form-input ALL PASS; pointer-selection
RESULT all checks passed; citations 2069 PASS;
regression_gate --help exit 0 + --self-test PASS; WPT
url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(JSON identical to batch 135 modulo duration/time keys,
verified programmatically). Full regression_gate not
re-run (pre-existing m2_net denial failure since batch
51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch136*.log.
#206 stays OPEN. Not pushed to main.

Raw logs: raw/judges-batch136a-red.log,
raw/judges-batch136-unfaileddecb.log (in multidoc log),
raw/judges-batch136-multidoc.log,
raw/judges-batch136-v8.log, raw/judges-batch136-pageclick.log,
raw/judges-batch136-forminput.log, raw/judges-batch136-pointersel.log,
raw/judges-batch136-citations.log, raw/judges-batch136-rg-help.log,
raw/judges-batch136-rg-selftest.log, raw/judges-batch136-wpt.log,
raw/judges-batch136-wpt.json, raw/judges-batch136-wpt.html,
raw/cmp-batch136.py, raw/cmp-batch136.log, raw/probe-batch136.c/log,
raw/run-batch136-phase1.py, raw/run-batch136-phase2.py.
raw/judges-batch136-<family>.log (44 prior-family re-runs).

## Batch 137 — unfailed decoded count resolve in named document

New numeric op 259 on `hokka_doc_state_op` counts the records
whose host decode stamp did not fail (`failed == 0`) at nonzero
decoded dims (`dec_w != 0 && dec_h != 0`) — NO img_id term, NO
nat-nonzero terms (the decoded-count twin of batch-134 op 256's
unfailed count; the complement twin of
`failed_decoded_image_count` op 216). Until op 259 a host
auditing image adoption could count the unfailed records
(op 256 — a fresh record counts there at once at 2/1 while this
count stands at 0/0 — the dims separation), weigh the unfailed
records at decoded dims (op 258 — the byte twin: the same
stamps weigh 160 there while counting 1 here), count ALL
records at decoded dims (op 251 — the ungated parent: once any
record stands failed at decoded dims, op 251 stands at 2 total
while this count stands at 1), count the FAILED records at
decoded dims (op 216 — the complement itself: this count
resolves op 259 + op 216 == op 251 on every stamp, pinned
1+1==2 with one record failed at dec 3x7, 1+0==1 at dec_w 0,
0+1==1 with idx 0 restamped failed, and 0+1==1 in chrome), and
count the adopted records at decoded dims (op 213 — the
adopted idx 0 counts the same 1 here at once, pinned overlap;
a failed record restamped to img_id 0 still counts there under
op 216 while falling here) yet never how many records stand
UNFAILED at decoded dims under no other term, because op 251
counts the failed records too, op 216 counts the failed
complement, op 213 demands an img_id and nonzero natural dims,
op 256 asks for no decoded dims, and op 258 weighs decoded
bytes instead of counting records. Pure, keyed by nothing.

Probe-verified: fresh 0/0 (op 256 at 2/1); idx0 adopted
not-failed: 1 with op 213 pinned 1, op 216 pinned 0, op 251
pinned 1 (partition 1+0==1), op 258 pinned 160; idx1 failed
img9 nat5x5 dec3x7: 1 still with op 216 pinned 1, op 251
pinned 2 (partition 1+1==2); failed img0 nat9x1 dec2x3: 1
still with op 216 pinned 1; failed img4 nat0x5 / nat5x0: 1
still with op 216 pinned 1; failed img4 dec0x9 / dec3x0: 1
still with op 216 pinned 0, op 251 pinned 1 (partition
1+0==1); idx0 restamp failed: 0 (no record stands unfailed at
decoded dims) with op 216 pinned 1, op 251 pinned 1
(partition 0+1==1), op 258 pinned 0; chrome failed img11
nat4x4 dec2x6: 0 with op 216 pinned 1, op 251 pinned 1
(partition 0+1==1); OOR stamps move nothing; dom_reset gated
0, reload restores the zero count with op 256 back to 2.
Ops 0-258 untouched. No `__hk_*` prim (#19,
grep-verified: 0 matches for hokka_doc_state_op in
host/js_prims.c). Wired into multidoc-test.

Verified (Linux, bases 7828a50/51d9767): RED pre-fix
RESULT FAIL exit 1 (7 legs); unfaileddecc_route_doc
RESULT PASS; multidoc-test PASS (123 RESULT PASS legs,
core_snapshot included); prior image-family judges
re-run PASS (45, incl. unfaileddecb); v8-judge ALL V0
REAL-V8 JUDGES PASSED (own CARGO_TARGET_DIR=build/cargo137);
page-click exit 0; form-input ALL PASS; pointer-selection
RESULT all checks passed; citations 2076 PASS;
regression_gate --help exit 0 + --self-test PASS; WPT
url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(JSON identical to batch 136 modulo duration/time keys,
verified programmatically). Full regression_gate not
re-run (pre-existing m2_net denial failure since batch
51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch137*.log.
#206 stays OPEN. Not pushed to main.

Raw logs: raw/judges-batch137a-red.log,
raw/judges-batch137-unfaileddecc.log (in multidoc log),
raw/judges-batch137-multidoc.log,
raw/judges-batch137-v8.log, raw/judges-batch137-pageclick.log,
raw/judges-batch137-forminput.log, raw/judges-batch137-pointersel.log,
raw/judges-batch137-citations.log, raw/judges-batch137-rg-help.log,
raw/judges-batch137-rg-selftest.log, raw/judges-batch137-wpt.log,
raw/judges-batch137-wpt.json, raw/judges-batch137-wpt.html,
raw/cmp-batch137.py, raw/cmp-batch137.log, raw/probe-batch137.c/log,
raw/run-batch137.py.
raw/judges-batch137-<family>.log (45 prior-family re-runs).

## Batch 138 — unfailed natural count resolve in named document

New numeric op 260 on `hokka_doc_state_op` counts the records
whose host decode stamp did not fail (`failed == 0`) at nonzero
natural dims (`nat_w != 0 && nat_h != 0`) — NO img_id term, NO
dec-nonzero terms (the natural-count twin of batch-134 op 256's
unfailed count; the complement twin of
`failed_natural_image_count` op 217). Until op 260 a host
auditing image adoption could count the unfailed records
(op 256 — a fresh record counts there at once at 2/1 while this
count stands at 0/0 — the dims separation), weigh the unfailed
records at natural dims (op 257 — the byte twin: the same
stamps weigh 800 there while counting 1 here), count the
unfailed records at decoded dims (op 259 — the dec twin: the
adopted idx 0 counts the same 1 here at once — pinned overlap;
separated structurally by the nat terms here against the dec
terms there), count ALL records at natural dims (op 252 — the
ungated parent: once any record stands failed at natural dims,
op 252 stands at 2 total while this count stands at 1), count
the FAILED records at natural dims (op 217 — the complement
itself: this count resolves op 260 + op 217 == op 252 on every
stamp, pinned 1+1==2 with one record failed at nat 5x5,
1+0==1 at nat_w 0, 0+2==2 with idx 0 restamped failed, and
0+1==1 in chrome), and count the adopted records (op 209 — the
adopted idx 0 counts the same 1 here at once, pinned overlap;
a failed record restamped to img_id 0 still counts there under
op 217 while falling here) yet never how many records stand
UNFAILED at natural dims under no other term, because op 252
counts the failed records too, op 217 counts the failed
complement, op 209 demands an img_id, op 256 asks for no
natural dims, and op 257 weighs natural bytes instead of
counting records. Pure, keyed by nothing.

Probe-verified: fresh 0/0 (op 256 at 2/1); idx0 adopted
not-failed: 1 with op 209 pinned 1, op 217 pinned 0, op 252
pinned 1 (partition 1+0==1), op 257 pinned 800; idx1 failed
img9 nat5x5 dec3x7: 1 still with op 217 pinned 1, op 252
pinned 2 (partition 1+1==2); failed img0 nat9x1 dec2x3: 1
still with op 217 pinned 1; failed img4 nat0x5 / nat5x0: 1
still with op 217 pinned 0, op 252 pinned 1 (partition
1+0==1); failed img4 dec0x9 / dec3x0: 1 still with op 217
pinned 1, op 252 pinned 2 (partition 1+1==2); idx0 restamp
failed: 0 (no record stands unfailed at natural dims) with op
217 pinned 2, op 252 pinned 2 (partition 0+2==2), op 257 pinned
0; chrome failed img11 nat4x4 dec2x6: 0 with op 217 pinned 1,
op 252 pinned 1 (partition 0+1==1); OOR stamps move nothing;
dom_reset gated 0, reload restores the zero count with op 256
back to 2.
Ops 0-259 untouched. No `__hk_*` prim (#19,
grep-verified: 0 matches for hokka_doc_state_op in
host/js_prims.c). Wired into multidoc-test.

Verified (Linux, bases 92839b6/ed86b84): RED pre-fix
RESULT FAIL exit 1 (7 legs); unfailednatc_route_doc
RESULT PASS; multidoc-test PASS (124 RESULT PASS legs,
core_snapshot included); prior image-family judges
re-run PASS (46, incl. unfaileddecc); v8-judge ALL V0
REAL-V8 JUDGES PASSED (own CARGO_TARGET_DIR=build/cargo138);
page-click exit 0; form-input ALL PASS; pointer-selection
RESULT all checks passed; citations 2083 PASS;
regression_gate --help exit 0 + --self-test PASS; WPT
url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(JSON identical to batch 137 modulo duration/time keys,
verified programmatically). Full regression_gate not
re-run (pre-existing m2_net denial failure since batch
51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch138*.log.
#206 stays OPEN. Not pushed to main.

Raw logs: raw/judges-batch138a-red.log,
raw/judges-batch138-unfailednatc.log (in multidoc log),
raw/judges-batch138-multidoc.log,
raw/judges-batch138-v8.log, raw/judges-batch138-pageclick.log,
raw/judges-batch138-forminput.log, raw/judges-batch138-pointersel.log,
raw/judges-batch138-citations.log, raw/judges-batch138-rg-help.log,
raw/judges-batch138-rg-selftest.log, raw/judges-batch138-wpt.log,
raw/judges-batch138-wpt.json, raw/judges-batch138-wpt.html,
raw/cmp-batch138.py, raw/cmp-batch138.log, raw/probe-batch138.c/log,
raw/run-batch138.py.
raw/judges-batch138-<family>.log (46 prior-family re-runs).

## Batch 139 — unfailed both-dims count resolve in named document

New numeric op 261 on `hokka_doc_state_op` counts the records
whose host decode stamp did not fail (`failed == 0`) at nonzero
natural AND decoded dims (`nat_w != 0 && nat_h != 0 &&
dec_w != 0 && dec_h != 0`) — NO img_id term (the both-dims-count
twin of batch-134 op 256's unfailed count; the complement twin of
`failed_nat_dec_image_count` op 232). Until op 261 a host
auditing image adoption could count the unfailed records
(op 256 — a fresh record counts there at once at 2/1 while this
count stands at 0/0 — the dims separation), weigh the unfailed
records at natural dims (op 257 — the byte twin: the same
stamps weigh 800 there while counting 1 here), weigh the
unfailed records at decoded dims (op 258 — the same stamps
weigh 160 there while counting 1 here), count the unfailed
records at decoded dims (op 259 — the dec twin: the adopted
idx 0 counts the same 1 here at once — pinned overlap;
separated structurally by the nat terms here against the
single-dims gate there), count the unfailed records at natural
dims (op 260 — the nat twin: the adopted idx 0 counts the same
1 here at once — pinned overlap; separated structurally by
the dec terms here against the single-dims gate there), count
ALL records at both dims (op 253 — the ungated parent: once
any record stands failed at both dims, op 253 stands at 2
total while this count stands at 1), count the FAILED records
at both dims (op 232 — the complement itself: this count
resolves op 261 + op 232 == op 253 on every stamp, pinned
1+1==2 with one record failed at both dims, 1+0==1 at nat_w 0,
1+0==1 at dec_w 0, 0+1==1 with idx 0 restamped failed, and
0+1==1 in chrome), and count the adopted records (op 213 —
the adopted idx 0 counts the same 1 here at once, pinned
overlap; a failed record restamped to img_id 0 still counts
there under op 232 while falling here) yet never how many
records stand UNFAILED at both dims under no other term,
because op 253 counts the failed records too, op 232 counts
the failed complement, op 209 demands an img_id, op 256 asks
for no dims, op 259 asks for no natural dims, op 260 asks for
no decoded dims, and ops 257/258 weigh bytes instead of
counting records. Pure, keyed by nothing.

Probe-verified: fresh 0/0 (op 256 at 2/1); idx0 adopted
not-failed: 1 with op 209 pinned 1, op 232 pinned 0, op 253
pinned 1 (partition 1+0==1), op 257 pinned 800; idx1 failed
img9 nat5x5 dec3x7: 1 still with op 232 pinned 1, op 253
pinned 2 (partition 1+1==2); failed img0 nat9x1 dec2x3: 1
still with op 232 pinned 1; failed img4 nat0x5 / nat5x0: 1
still with op 232 pinned 0, op 253 pinned 1 (partition
1+0==1); failed img4 dec0x9 / dec3x0: 1 still with op 232
pinned 0, op 253 pinned 1 (partition 1+0==1); idx0 restamp
failed: 0 (no record stands unfailed at both dims) with op
232 pinned 1, op 253 pinned 1 (partition 0+1==1), op 257
pinned 0; chrome failed img11 nat4x4 dec2x6: 0 with op 232
pinned 1, op 253 pinned 1 (partition 0+1==1); OOR stamps move
nothing; dom_reset gated 0, reload restores the zero count
with op 256 back to 2.
Ops 0-260 untouched. No `__hk_*` prim (#19,
grep-verified: 0 matches for hokka_doc_state_op in
host/js_prims.c). Wired into multidoc-test.

Verified (Linux, bases f67bd55/6f47204): RED pre-fix
RESULT FAIL exit 1 (7 legs); unfailedbothc_route_doc
RESULT PASS; multidoc-test PASS (125 RESULT PASS legs,
core_snapshot included); prior image-family judges
re-run PASS (47, incl. unfailednatc); v8-judge ALL V0
REAL-V8 JUDGES PASSED (own CARGO_TARGET_DIR=build/cargo139);
page-click exit 0; form-input ALL PASS; pointer-selection
RESULT all checks passed; citations 2090 PASS;
regression_gate --help exit 0 + --self-test PASS; WPT
url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(JSON identical to batch 138 modulo duration/time keys,
verified programmatically). Full regression_gate not
re-run (pre-existing m2_net denial failure since batch
51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch139*.log.
#206 stays OPEN. Not pushed to main.

Raw logs: raw/judges-batch139a-red.log,
raw/judges-batch139-unfailedbothc.log (in multidoc log),
raw/judges-batch139-multidoc.log,
raw/judges-batch139-v8.log, raw/judges-batch139-pageclick.log,
raw/judges-batch139-forminput.log, raw/judges-batch139-pointersel.log,
raw/judges-batch139-citations.log, raw/judges-batch139-rg-help.log,
raw/judges-batch139-rg-selftest.log, raw/judges-batch139-wpt.log,
raw/judges-batch139-wpt.json, raw/judges-batch139-wpt.html,
raw/cmp-batch139.py, raw/cmp-batch139.log, raw/probe-batch139.c/log,
raw/run-batch139.py.
raw/judges-batch139-<family>.log (47 prior-family re-runs).

## Batch 140 — unfailed both-dims natural bytes resolve in named document

New numeric op 262 on `hokka_doc_state_op` sums nat_w*nat_h*4 over the
records whose host decode stamp did not fail (`failed == 0`) at nonzero
natural AND decoded dims (`nat_w != 0 && nat_h != 0 && dec_w != 0 &&
dec_h != 0`) — NO img_id term (the both-dims-natural-bytes twin of
batch-135 op 257's unfailed natural bytes; the complement twin of
`failed_nat_dec_natural_image_bytes` op 233). Until op 262 a host
auditing image adoption could weigh the unfailed records at natural
dims without decoded terms (op 257 — a record at dec_w 0 still weighs
there while falling here), count the unfailed records at both dims
(op 261 — the same stamps count 1 there while weighing 800 here),
weigh ALL records at both dims at natural dims (op 254 — once any
record stands failed at both dims, op 254 weighs 900 total while this
sum stands at 800), weigh the FAILED records at both dims at natural
dims (op 233 — this sum resolves op 262 + op 233 == op 254 on every
stamp, pinned 800+100==900, 800+36==836, 800+0==800, 0+800==800,
0+64==64 in chrome), and weigh the adopted both-dims records at
natural dims (op 230 — the adopted idx 0 weighs the same 800 here at
once, pinned overlap) yet never how many NATURAL bytes the records
stand UNFAILED at both dims weigh under no other term. Pure, keyed by
nothing.

Probe-verified (derived from probe-batch139 op 254/op 233 pins;
probe-batch140.c/.log): fresh 0/0 (op 256 at 2/1); idx0 adopted
not-failed: 800 with op 230 pinned 800, op 233 pinned 0, op 254 pinned
800 (partition 800+0==800); idx1 failed img9 nat5x5 dec3x7: 800 still
with op 233 pinned 100, op 254 pinned 900 (partition 800+100==900);
failed img0 nat9x1 dec2x3: 800 still with op 233 pinned 36; failed
img4 nat0x5 / nat5x0: 800 still with op 233 pinned 0; failed img4
dec0x9 / dec3x0: 800 still with op 233 pinned 0; idx0 restamp failed:
0 with op 233 pinned 800, op 254 pinned 800 (partition 0+800==800);
chrome failed img11 nat4x4 dec2x6: 0 with op 233 pinned 64, op 254
pinned 64 (partition 0+64==64); OOR stamps move nothing; dom_reset
gated 0, reload restores the zero sum with op 256 back to 2.
Ops 0-261 untouched. No `__hk_*` prim (#19, grep-verified: 0 matches
for hokka_doc_state_op in host/js_prims.c). Wired into multidoc-test.

Verified (Linux, bases 8824670 RED): RED pre-fix RESULT FAIL exit 1
(7 legs); unfailedbothnb_route_doc RESULT PASS; multidoc-test PASS
(126 RESULT PASS legs, core_snapshot included); prior image-family
judges re-run PASS (47, incl. unfailedbothc); v8-judge ALL V0
REAL-V8 JUDGES PASSED (own CARGO_TARGET_DIR=build/cargo140);
page-click exit 0; form-input ALL PASS; pointer-selection RESULT all
checks passed; citations 2097 PASS; regression_gate --help exit 0 +
--self-test PASS; WPT url (--hokka-only) 912/915, 3 failed,
0 crashed/timed_out (JSON identical to batch 139 modulo
duration/time keys, verified programmatically). Full
regression_gate not re-run (pre-existing m2_net denial failure since
batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch140*.log. #206 stays OPEN.
Not pushed to main.

Raw logs: raw/judges-batch140a-red.log,
raw/judges-batch140-unfailedbothnb.log (in multidoc log),
raw/judges-batch140-multidoc.log, raw/judges-batch140-v8.log,
raw/judges-batch140-pageclick.log, raw/judges-batch140-forminput.log,
raw/judges-batch140-pointersel.log, raw/judges-batch140-citations.log,
raw/judges-batch140-rg-help.log, raw/judges-batch140-rg-selftest.log,
raw/judges-batch140-wpt.log, raw/judges-batch140-wpt.json,
raw/judges-batch140-wpt.html, raw/cmp-batch140.py/.log,
raw/probe-batch140.c/log, raw/run-batch140.py.
raw/judges-batch140-<family>.log (47 prior-family re-runs).


## Batch 141 (#206): op 263 — unfailed both-dims decoded bytes

Numeric op 263 on `hokka_doc_state_op` sums `dec_w*dec_h*4` over records
with `failed == 0` AND `nat_w != 0 && nat_h != 0` AND
`dec_w != 0 && dec_h != 0` — NO img_id term (the both-dims-decoded-bytes
twin of batch-136 op 258's unfailed decoded bytes; the complement twin
of `failed_nat_dec_decoded_image_bytes` op 234). Until op 263 a host
auditing image adoption could weigh the unfailed records at decoded
dims without natural terms (op 258 — a record at nat_w 0 still weighs
there while falling here), count the unfailed records at both dims
(op 261 — the same stamps count 1 there while weighing 160 here),
weigh the unfailed both-dims records at natural dims (op 262 — the
same stamps weigh 800 there while weighing 160 here), weigh ALL
records at both dims at decoded dims (op 255 — once any record stands
failed at both dims, op 255 weighs 244 total while this sum stands at
160), weigh the FAILED records at both dims at decoded dims (op 234 —
this sum resolves op 263 + op 234 == op 255 on every stamp, pinned
160+84==244, 160+24==184, 160+0==160, 0+160==160, 0+48==48 in chrome),
and weigh the adopted both-dims records at decoded dims (op 231 —
the adopted idx 0 weighs the same 160 here at once, pinned overlap)
yet never how many DECODED bytes the records stand UNFAILED at both
dims weigh under no other term. Pure, keyed by nothing.

Probe-verified (probe-batch141.c/.log, op 255/op 234 pins): fresh 0/0
(op 256 at 2/1); idx0 adopted not-failed: 160 with op 231 pinned 160,
op 234 pinned 0, op 255 pinned 160 (partition 160+0==160); idx1 failed
img9 nat5x5 dec3x7: 160 still with op 234 pinned 84, op 255 pinned 244
(partition 160+84==244); failed img0 nat9x1 dec2x3: 160 still with
op 234 pinned 24; failed img4 nat0x5 / nat5x0: 160 still with op 234
pinned 0; failed img4 dec0x9 / dec3x0: 160 still with op 234 pinned 0;
idx0 restamp failed: 0 with op 234 pinned 160, op 255 pinned 160
(partition 0+160==160); chrome failed img11 nat4x4 dec2x6: 0 with
op 234 pinned 48, op 255 pinned 48 (partition 0+48==48); OOR stamps
move nothing; dom_reset gated 0, reload restores the zero sum with
op 256 back to 2.
Ops 0-262 untouched. No `__hk_*` prim (#19, grep-verified: 0 matches
for hokka_doc_state_op in host/js_prims.c). Wired into multidoc-test.

Verified (Linux, base 6f02155 RED): RED pre-fix RESULT FAIL exit 1
(7 legs); unfailedbothdb_route_doc RESULT PASS; multidoc-test PASS
(127 RESULT PASS legs, core_snapshot included); prior image-family
judges re-run PASS (48, incl. unfailedbothnb); v8-judge ALL V0
REAL-V8 JUDGES PASSED (own CARGO_TARGET_DIR=build/cargo141);
page-click exit 0; form-input ALL PASS; pointer-selection RESULT all
checks passed; citations 2104 PASS; regression_gate --help exit 0 +
--self-test PASS; WPT url (--hokka-only) 912/915, 3 failed,
0 crashed/timed_out (JSON identical to batch 140 modulo
duration/time keys, verified programmatically). Full
regression_gate not re-run (pre-existing m2_net denial failure since
batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch141*.log. #206 stays OPEN.
Not pushed to main.

Raw logs: raw/judges-batch141a-red.log,
raw/judges-batch141-unfailedbothdb.log (in multidoc log),
raw/judges-batch141-multidoc.log, raw/judges-batch141-v8.log,
raw/judges-batch141-pageclick.log, raw/judges-batch141-forminput.log,
raw/judges-batch141-pointersel.log, raw/judges-batch141-citations.log,
raw/judges-batch141-rg-help.log, raw/judges-batch141-rg-selftest.log,
raw/judges-batch141-wpt.log, raw/judges-batch141-wpt.json,
raw/judges-batch141-wpt.html, raw/cmp-batch141.py/.log,
raw/probe-batch141.c/log, raw/run-batch141.py.
raw/judges-batch141-<family>.log (48 prior-family re-runs).


## Batch 142 (#206): op 264 — unfailed decoded-gated natural bytes

Numeric op 264 on `hokka_doc_state_op` sums `nat_w*nat_h*4` over records
with `failed == 0` AND `dec_w != 0 && dec_h != 0` — NO img_id term, NO
nat-nonzero terms (the decoded-gated-natural-bytes twin of batch-137 op
259's unfailed decoded count; the complement twin of
`failed_decoded_natural_image_bytes` op 235). Until op 264 a host
auditing image adoption could weigh the unfailed records at natural
dims without decoded terms (op 257 — a record at dec_w 0 still weighs
there while falling here), count the unfailed records at decoded dims
(op 259 — the same stamps count 1 there while weighing 800 here),
weigh the unfailed records at both dims at natural dims (op 262 — the
same stamps weigh 800 there while weighing 800 here, pinned overlap;
separated structurally by the dec terms here against the both-dims
gate there), weigh the unfailed records at both dims at decoded dims
(op 263 — the same stamps weigh 160 there while weighing 800 here),
weigh the FAILED records at decoded dims at natural dims (op 235 —
this sum resolves op 264 + op 235 against op 247 wherever every
dec-gated record carries an img_id, pinned 800+100==900, 800+0==800,
0+800==800, 0+64==64 in chrome; at img_id 0 the partition reads
800+36==836 against op 247 at 800 — the pinned img_id separation of
the img_id-gated parent), and weigh the with-img_id records at decoded
dims at natural dims (op 247 — the adopted idx 0 weighs the same 800
here at once, pinned overlap) yet never how many NATURAL bytes the
records stand UNFAILED at decoded dims weigh under no other term.
Pure, keyed by nothing.

Probe-verified (probe-batch142.c/.log, op 235/op 247 pins): fresh 0/0
(op 256 at 2/1); idx0 adopted not-failed: 800 with op 247 pinned 800,
op 235 pinned 0, op 262 pinned 800 (partition 800+0==800); idx1 failed
img9 nat5x5 dec3x7: 800 still with op 235 pinned 100, op 247 pinned
900 (partition 800+100==900); failed img0 nat9x1 dec2x3: 800 still
with op 235 pinned 36, op 247 pinned 800 (pinned img_id separation,
800+36==836); failed img4 nat0x5 / nat5x0: 800 still with op 235
pinned 0; failed img4 dec0x9 / dec3x0: 800 still with op 235 pinned 0;
idx0 restamp failed: 0 with op 235 pinned 800, op 247 pinned 800
(partition 0+800==800); chrome failed img11 nat4x4 dec2x6: 0 with
op 235 pinned 64, op 247 pinned 64 (partition 0+64==64); OOR stamps
move nothing; dom_reset gated 0, reload restores the zero sum with
op 256 back to 2.
Ops 0-263 untouched. No `__hk_*` prim (#19, grep-verified: 0 matches
for hokka_doc_state_op in host/js_prims.c). Wired into multidoc-test.

Verified (Linux, base 5738962 RED): RED pre-fix RESULT FAIL exit 1
(7 legs); unfaileddecnatb_route_doc RESULT PASS; multidoc-test PASS
(128 RESULT PASS legs, core_snapshot included); prior image-family
judges re-run PASS (49, incl. unfailedbothdb); v8-judge ALL V0
REAL-V8 JUDGES PASSED (own CARGO_TARGET_DIR=build/cargo142);
page-click exit 0; form-input ALL PASS; pointer-selection RESULT all
checks passed; citations 2111 PASS; regression_gate --help exit 0 +
--self-test PASS; WPT url (--hokka-only) 912/915, 3 failed,
0 crashed/timed_out (JSON identical to batch 141 modulo
duration/time keys). Full regression_gate not re-run (pre-existing
m2_net denial failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch142*.log. #206 stays OPEN.
Not pushed to main.

Raw logs: raw/judges-batch142a-red.log,
raw/judges-batch142-unfaileddecnatb.log (in multidoc log),
raw/judges-batch142-multidoc.log, raw/judges-batch142-v8.log,
raw/judges-batch142-pageclick.log, raw/judges-batch142-forminput.log,
raw/judges-batch142-pointersel.log, raw/judges-batch142-citations.log,
raw/judges-batch142-rg-help.log, raw/judges-batch142-rg-selftest.log,
raw/judges-batch142-wpt.log, raw/judges-batch142-wpt.json,
raw/judges-batch142-wpt.html, raw/cmp-batch142.py/.log,
raw/probe-batch142.c/log, raw/run-batch142.py.
raw/judges-batch142-<family>.log (49 prior-family re-runs).


## Batch 143 (#206): op 265 — unfailed decoded-gated decoded bytes

Numeric op 265 on `hokka_doc_state_op` sums `dec_w*dec_h*4` over records
with `failed == 0` AND `dec_w != 0 && dec_h != 0` — NO img_id term, NO
nat-nonzero terms (the decoded-gated-decoded-bytes twin of batch-137
op 259's unfailed decoded count; the complement twin of
`failed_decoded_decoded_image_bytes` op 236). Until op 265 a host
auditing image adoption could weigh the unfailed records at decoded
dims without decoded terms (op 258 — a record at dec_w 0 still weighs
a zero term there while falling here), count the unfailed records at
decoded dims (op 259 — the same stamps count 1 there while weighing
160 here), weigh the unfailed records at both dims at decoded dims
(op 263 — the same stamps weigh 160 there while weighing 160 here,
pinned overlap; separated structurally by the dec terms here against
the both-dims gate there), weigh the unfailed records at decoded dims
at natural dims (op 264 — the same stamps weigh 800 there while
weighing 160 here), weigh the FAILED records at decoded dims at
decoded dims (op 236 — this sum resolves op 265 + op 236 against
op 248 wherever every dec-gated record carries an img_id, pinned
160+84==244, 160+0==160, 0+160==160, 0+48==48 in chrome; at img_id 0
the partition reads 160+24==184 against op 248 at 160 — the pinned
img_id separation of the img_id-gated parent), and weigh the
with-img_id records at decoded dims at decoded dims (op 248 — the
adopted idx 0 weighs the same 160 here at once, pinned overlap) yet
never how many DECODED bytes the records stand UNFAILED at decoded
dims weigh under no other term. Pure, keyed by nothing.

Probe-verified (probe-batch143.c/.log, op 236/op 248 pins): fresh 0/0
(op 256 at 2/1); idx0 adopted not-failed: 160 with op 248 pinned 160,
op 236 pinned 0, op 263 pinned 160 (partition 160+0==160); idx1 failed
img9 nat5x5 dec3x7: 160 still with op 236 pinned 84, op 248 pinned
244 (partition 160+84==244); failed img0 nat9x1 dec2x3: 160 still
with op 236 pinned 24, op 248 pinned 160 (pinned img_id separation,
160+24==184); failed img4 nat0x5 / nat5x0: 160 still with op 236
pinned 84; failed img4 dec0x9 / dec3x0: 160 still with op 236 pinned
0; idx0 restamp failed: 0 with op 236 pinned 160, op 248 pinned 160
(partition 0+160==160); chrome failed img11 nat4x4 dec2x6: 0 with
op 236 pinned 48, op 248 pinned 48 (partition 0+48==48); OOR stamps
move nothing; dom_reset gated 0, reload restores the zero sum with
op 256 back to 2.
Ops 0-264 untouched. No `__hk_*` prim (#19, grep-verified: 0 matches
for hokka_doc_state_op in host/js_prims.c). Wired into multidoc-test.

Verified (Linux, base d32d9b5 RED): RED pre-fix RESULT FAIL exit 1
(7 legs); unfaileddecdedb_route_doc RESULT PASS; multidoc-test PASS
(129 RESULT PASS legs, core_snapshot included); prior image-family
judges re-run PASS (50, incl. unfaileddecnatb); v8-judge ALL V0
REAL-V8 JUDGES PASSED (own CARGO_TARGET_DIR=build/cargo143);
page-click exit 0; form-input ALL PASS; pointer-selection RESULT
all checks passed; citations 2118 PASS; regression_gate --help exit
0 + --self-test PASS; WPT url (--hokka-only) 912/915, 3 failed,
0 crashed/timed_out (JSON identical to batch 142 modulo
duration/time keys). Full regression_gate not re-run (pre-existing
m2_net denial failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch143*.log. #206 stays OPEN.
Not pushed to main.

Raw logs: raw/judges-batch143a-red.log,
raw/judges-batch143-unfaileddecdedb.log (in multidoc log),
raw/judges-batch143-multidoc.log, raw/judges-batch143-v8.log,
raw/judges-batch143-pageclick.log, raw/judges-batch143-forminput.log,
raw/judges-batch143-pointersel.log, raw/judges-batch143-citations.log,
raw/judges-batch143-rg-help.log, raw/judges-batch143-rg-selftest.log,
raw/judges-batch143-wpt.log, raw/judges-batch143-wpt.json,
raw/judges-batch143-wpt.html, raw/cmp-batch143.py/.log,
raw/probe-batch143.c/log, raw/run-batch143.py.
raw/judges-batch143-<family>.log (50 prior-family re-runs).



## Batch 144 (#206): op 266 — unfailed natural-gated decoded bytes

Numeric op 266 on `hokka_doc_state_op` sums `dec_w*dec_h*4` over records
with `failed == 0` AND `nat_w != 0 && nat_h != 0` — NO img_id term, NO
dec-nonzero terms (the natural-gated-decoded-bytes twin of batch-138 op
260's unfailed natural count; the complement twin of
`failed_natural_decoded_image_bytes` op 237). Until op 266 a host
auditing image adoption could weigh the unfailed records at decoded
dims without natural terms (op 258 — a record at nat_w 0 falls here
while weighing a zero term there), count the unfailed records at
natural dims (op 260 — the same stamps count 1 there while weighing
160 here), weigh the unfailed records at both dims at decoded dims
(op 263 — the same stamps weigh 160 there while weighing 160 here,
pinned overlap; separated structurally by the nat terms here against
the both-dims gate there), weigh the unfailed records at decoded dims
at decoded dims (op 265 — the same stamps weigh 160 there while
weighing 160 here, pinned overlap on every stamp where the unfailed
record stands at both dims; separated jointly, never by a figure
alone here, by the nat-gated op 237 twin here against the dec-gated
op 236 beside it at the nat-zero stamps, where op 265 + op 236 ==
244 == op 248 still partitions while op 266 + op 237 == 160 against
op 250 at 244), weigh the FAILED records at natural dims at decoded
dims (op 237 — this sum resolves op 266 + op 237 against op 250 ONLY
where every nat-gated record carries decoded dims under the charge,
pinned 160+84==244, 160+24==184, 160+0==160, 0+160==160, 0+48==48 in
chrome; at nat_w 0 and nat_h 0 on the failed record the partition is
DENIED, 160+0==160 against op 250 at 244 — the pinned natural-gate
denial, the failed record at natural-zero dims falling BOTH sums
while the dec-gated partition at op 265/op 236 still holds), weigh
the ungated total decoded bytes (op 250 — the adopted idx 0 weighs
the same 160 here at once, pinned overlap; the nat-zero failed record
still weighs there at 244 while falling here), and weigh the
failed-with-img_id natural-gated records (op 240 — the adopted idx 0
weighs the same 160 here at once, pinned overlap; the failed img_id-0
record charges 24 under op 237 while it and op 240 stand at 0 — the
pinned img_id separation on the failed side) yet never how many
DECODED bytes the records stand UNFAILED at natural dims weigh under
no other term. Pure, keyed by nothing.

Probe-verified (probe-batch144.c/.log, op 237/op 240/op 250 pins):
fresh 0/0 (op 256 at 2/1); idx0 adopted not-failed: 160 with op 250
pinned 160, op 237/240 pinned 0/0, op 265 pinned 160 (partition
160+0==160); idx1 failed img9 nat5x5 dec3x7: 160 still with op
237/240 pinned 84/84, op 250 pinned 244 (partition 160+84==244);
failed img0 nat9x1 dec2x3: 160 still with op 237 pinned 24, op 240
pinned 0, op 250 pinned 184 (partition 160+24==184, the pinned
img_id separation on the failed side); failed img4 nat0x5 / nat5x0:
160 still each with op 237/240 pinned 0/0, op 250 pinned 244
(partition DENIED 160+0==160 against 244, while op 265+op236==244==
op248 partitions at the same stamps); failed img4 dec0x9 / dec3x0:
160 still each with op 237 pinned 0, op 250 pinned 160 (partition
160+0==160); idx0 restamp failed: 0 with ops 237/240/250 pinned
160/160/160 (partition 0+160==160); chrome failed img11 nat4x4
dec2x6: 0 with ops 237/240/250 pinned 48/48/48 (partition 0+48==48);
OOR stamps move nothing; dom_reset gated 0, reload restores the zero
sum with op 256 back to 2.
Ops 0-265 untouched. No `__hk_*` prim (#19, grep-verified: 0 matches
for hokka_doc_state_op in host/js_prims.c). Wired into multidoc-test.

Verified (Linux, base e508f28 RED): RED pre-fix RESULT FAIL exit 1
(7 legs); unfailednatdecb RESULT PASS; multidoc-test PASS (130
RESULT PASS legs, core_snapshot included); prior image-family
judges re-run PASS (51, incl. unfaileddecdedb); v8-judge ALL V0
REAL-V8 JUDGES PASSED (own CARGO_TARGET_DIR=build/cargo144);
page-click exit 0; form-input ALL PASS; pointer-selection RESULT all
checks passed; citations 2125 PASS; regression_gate --help exit 0 +
--self-test PASS; WPT url (--hokka-only) 912/915, 3 failed,
0 crashed/timed_out (JSON identical to batch 143 modulo
duration/time keys). Full regression_gate not re-run (pre-existing
m2_net denial failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch144*.log. #206 stays OPEN.
Not pushed to main.

Raw logs: raw/judges-batch144a-red.log,
raw/judges-batch144-unfailednatdecb.log (in multidoc log),
raw/judges-batch144-multidoc.log, raw/judges-batch144-v8.log,
raw/judges-batch144-pageclick.log, raw/judges-batch144-forminput.log,
raw/judges-batch144-pointersel.log, raw/judges-batch144-citations.log,
raw/judges-batch144-rg-help.log, raw/judges-batch144-rg-selftest.log,
raw/judges-batch144-wpt.log, raw/judges-batch144-wpt.json,
raw/judges-batch144-wpt.html, raw/cmp-batch144.py/.log,
raw/probe-batch144.c/log, raw/run-batch144.py.
raw/judges-batch144-<family>.log (51 prior-family re-runs).


## Batch 145 (#206): op 267 — unfailed natural-gated natural bytes

Numeric op 267 on `hokka_doc_state_op` sums `nat_w*nat_h*4` over records
with `failed == 0` AND `nat_w != 0 && nat_h != 0` — NO img_id term, NO
dec-nonzero terms (the natural-gated-natural-bytes twin of batch-138 op
260's unfailed natural count; the complement twin of
`failed_natural_natural_image_bytes` op 241). Until op 267 a host
auditing image adoption could weigh the unfailed records at natural
dims without natural terms (op 257 — a record at nat_w 0 falls here
while weighing a zero term there), count the unfailed records at
natural dims (op 260 — the same stamps count 1 there while weighing
800 here), weigh the unfailed records at both dims at natural dims
(op 262 — the same stamps weigh 800 there while weighing 800 here,
pinned overlap; separated structurally by the nat terms here against
the both-dims gate there), weigh the unfailed records at decoded dims
at natural dims (op 264 — the same stamps weigh 800 there while
weighing 800 here, pinned overlap on every stamp where the unfailed
record stands at both dims; separated jointly by the nat-gated op 241
twin here against the dec-gated op 235 beside it at the dec-zero
stamps), weigh the unfailed records at natural dims at decoded dims
(op 266 — the charge twin: the same stamps weigh 160 there while
weighing 800 here), weigh the FAILED records at natural dims at
natural dims (op 241 — this sum resolves op 267 + op 241 against
op 249 on EVERY stamp, pinned 800+100==900, 800+36==836, 800+0==800
at nat_w 0 and nat_h 0 — the partition HOLDS at a zero term, NO denial
here unlike op 266 + op 237 against op 250 at the same stamps —
800+100==900 at dec_w 0 and dec_h 0, 0+900==900, 0+64==64 in chrome),
weigh the ungated total natural bytes (op 249 — the adopted idx 0
weighs the same 800 here at once, pinned overlap; the nat-zero failed
record charges a zero term there too, so the partition holds), and
weigh the failed-with-img_id natural-gated records (op 242 — the
adopted idx 0 weighs the same 800 here at once, pinned overlap; the
failed img_id-0 record charges 36 under op 241 while it and op 242
stand at 0 — the pinned img_id separation on the failed side) yet
never how many NATURAL bytes the records stand UNFAILED at natural
dims weigh under no other term. Pure, keyed by nothing.

Probe-verified (probe-batch145.c/.log, op 241/op 242/op 249 pins):
fresh 0/0 (op 256 at 2/1); idx0 adopted not-failed: 800 with op 249
pinned 800, op 241/242 pinned 0/0, op 262 pinned 800 (partition
800+0==800); idx1 failed img9 nat5x5 dec3x7: 800 still with op
241/242 pinned 100/100, op 249 pinned 900 (partition 800+100==900);
failed img0 nat9x1 dec2x3: 800 still with op 241 pinned 36, op 242
pinned 0, op 249 pinned 836 (partition 800+36==836, the pinned
img_id separation on the failed side); failed img4 nat0x5 / nat5x0:
800 still each with op 241/242 pinned 0/0, op 249 pinned 800
(partition HOLDS 800+0==800 at a zero term — NO denial, contrast
op266+op237==160 against op250 at 244 at the same stamps); failed
img4 dec0x9 / dec3x0: 800 still each with op 241/242 pinned 100/100,
op 249 pinned 900 (partition 800+100==900, the dec separation
inverted — NO dec terms here); idx0 restamp failed: 0 with ops
241/242/249 pinned 900/900/900 (partition 0+900==900); chrome failed
img11 nat4x4 dec2x6: 0 with ops 241/242/249 pinned 64/64/64
(partition 0+64==64); OOR stamps move nothing; dom_reset gated 0,
reload restores the zero sum with op 256 back to 2.
Ops 0-266 untouched. No `__hk_*` prim (#19, grep-verified: 0 matches
for hokka_doc_state_op in host/js_prims.c). Wired into multidoc-test.

Verified (Linux, base ee4273c RED): RED pre-fix RESULT FAIL exit 1
(7 legs); unfailednatnatb RESULT PASS; multidoc-test PASS (131
RESULT PASS legs, core_snapshot included); prior image-family
judges re-run PASS (52, incl. unfailednatdecb); v8-judge ALL V0
REAL-V8 JUDGES PASSED (own CARGO_TARGET_DIR=build/cargo145);
page-click exit 0; form-input ALL PASS; pointer-selection RESULT
all checks passed; citations 2132 PASS; regression_gate --help
exit 0 + --self-test PASS; WPT url (--hokka-only) 912/915, 3 failed,
0 crashed/timed_out (JSON identical to batch 144 modulo
duration/time keys). Full regression_gate not re-run (pre-existing
m2_net denial failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch145*.log. #206 stays OPEN.
Not pushed to main.

Raw logs: raw/judges-batch145a-red.log,
raw/judges-batch145-unfailednatnatb.log (in multidoc log),
raw/judges-batch145-multidoc.log, raw/judges-batch145-v8.log,
raw/judges-batch145-pageclick.log, raw/judges-batch145-forminput.log,
raw/judges-batch145-pointersel.log, raw/judges-batch145-citations.log,
raw/judges-batch145-rg-help.log, raw/judges-batch145-rg-selftest.log,
raw/judges-batch145-wpt.log, raw/judges-batch145-wpt.json,
raw/judges-batch145-wpt.html, raw/cmp-batch145.py/.log,
raw/probe-batch145.c/log, raw/run-batch145.py.
raw/judges-batch145-<family>.log (52 prior-family re-runs).


## Batch 146 (#206): op 268 — unfailed img_id-gated natural bytes

Numeric op 268 on `hokka_doc_state_op` sums `nat_w*nat_h*4` over records
with `failed == 0` AND `img_id != 0` — NO nat/dec-nonzero terms (the
img_id-gated-natural-bytes twin of batch-123 op 244's with-img_id natural
bytes on the failed word; the complement twin of
`failed_id_natural_image_bytes` op 225). Until op 268 a host auditing
image adoption could weigh the unfailed records at natural dims without
any identity term (op 267 — the same stamps weigh 800 there while
weighing 800 here, pinned overlap on every stamp where the unfailed
record carries an img_id at natural dims; separated structurally by the
img_id term here against the natural-dims gate there, and pinned apart
on the img_id-0 FAILED neighbour: op267+op241==836==op249 while
op268+op225==800==op244 at the same stamp), weigh the FAILED records
with an img_id at natural dims (op 225 — this sum resolves
op 268 + op 225 against op 244 on EVERY stamp, pinned 800+100==900,
800+0==800 at img_id 0 — the partition HOLDS, NO denial: the img_id-0
failed record weighs 0 under op 244 too — 800+0==800 at nat_w 0 and
nat_h 0 (zero-term stamps, again NO denial) — 800+100==900 at dec_w 0
and dec_h 0, 0+900==900, 0+64==64 in chrome), weigh the with-img_id
natural bytes (op 244 — the adopted idx 0 weighs the same 800 here at
once, pinned overlap; the img_id-0 failed record falls out of op 244
too, so the partition holds where op 267's parent op 249 weighs 836),
weigh the unfailed records at natural dims without an identity term
(op 257 — identical figures on every stamp in this judge where the
unfailed record carries an img_id at natural dims; separated jointly by
the img_id-gated op 225 twin here against the ungated charge there at
the img_id-0 stamps), count the unfailed records at natural dims
(op 260 — the same stamps count 1 there while weighing 800 here), and
weigh the unfailed records at natural dims at decoded dims (op 266 —
the charge twin: the same stamps weigh 160 there while weighing 800
here) yet never how many NATURAL bytes the records stand UNFAILED WITH
an img_id weigh under no other term. Pure, keyed by nothing.

Probe-verified (probe-batch146.c/.log, op 225/op 244 pins): fresh 0/0
(op 256 at 2/1); idx0 adopted not-failed: 800 with op 244 pinned 800,
op 225 pinned 0, op 267 pinned 800 (partition 800+0==800); idx1 failed
img9 nat5x5 dec3x7: 800 still with op 225 pinned 100, op 244 pinned 900
(partition 800+100==900); failed img0 nat9x1 dec2x3: 800 still with
op 225 pinned 0, op 244 pinned 800 (partition HOLDS 800+0==800 at
img_id 0 — NO denial, contrast op267+op241==836==op249 at the same
stamp); failed img4 nat0x5 / nat5x0: 800 still each with op 225 pinned
0, op 244 pinned 800 (partition holds at a zero term — NO denial);
failed img4 dec0x9 / dec3x0: 800 still each with op 225 pinned 100,
op 244 pinned 900 (partition 800+100==900, the dec separation inverted
— NO dec terms here); idx0 restamp failed: 0 with ops 225/244 pinned
900/900 (partition 0+900==900); chrome failed img11 nat4x4 dec2x6: 0
with ops 225/244 pinned 64/64 (partition 0+64==64); OOR stamps move
nothing; dom_reset gated 0, reload restores the zero sum with op 256
back to 2.
Ops 0-267 untouched. No `__hk_*` prim (#19, grep-verified: 0 matches
for hokka_doc_state_op in host/js_prims.c). Wired into multidoc-test.

Verified (Linux, base 066b6cf RED): RED pre-fix RESULT FAIL exit 1
(7 legs); unfailedidnatb RESULT PASS; multidoc-test PASS (132
RESULT PASS legs, core_snapshot included); prior image-family
judges re-run PASS (53, incl. unfailednatnatb); v8-judge ALL V0
REAL-V8 JUDGES PASSED (own CARGO_TARGET_DIR=build/cargo146);
page-click exit 0; form-input ALL PASS; pointer-selection RESULT
all checks passed; citations 2139 PASS; regression_gate --help
exit 0 + --self-test PASS; WPT url (--hokka-only) 912/915, 3 failed,
0 crashed/timed_out (JSON identical to batch 145 modulo
duration/time keys). Full regression_gate not re-run (pre-existing
m2_net denial failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch146*.log. #206 stays OPEN.
Not pushed to main.

Raw logs: raw/judges-batch146a-red.log,
raw/judges-batch146-unfailedidnatb.log (in multidoc log),
raw/judges-batch146-multidoc.log, raw/judges-batch146-v8.log,
raw/judges-batch146-pageclick.log, raw/judges-batch146-forminput.log,
raw/judges-batch146-pointersel.log, raw/judges-batch146-citations.log,
raw/judges-batch146-rg-help.log, raw/judges-batch146-rg-selftest.log,
raw/judges-batch146-wpt.log, raw/judges-batch146-wpt.json,
raw/judges-batch146-wpt.html, raw/cmp-batch146.py/.log,
raw/probe-batch146.c/log, raw/run-batch146.py.
raw/judges-batch146-<family>.log (53 prior-family re-runs).


## Batch 147 (#206): op 269 — unfailed img_id-gated decoded bytes

Numeric op 269 on `hokka_doc_state_op` sums `dec_w*dec_h*4` over records
with `failed == 0` AND `img_id != 0` — NO nat/dec-nonzero terms (the
img_id-gated-decoded-bytes twin of batch-123 op 245's with-img_id
decoded bytes on the failed word; the complement twin of
`failed_id_decoded_image_bytes` op 224). Until op 269 a host auditing
image adoption could weigh the unfailed records at natural dims at
decoded dims (op 266 — the same stamps weigh 160 there while weighing
160 here, pinned overlap on every stamp where the unfailed record
carries an img_id at natural dims; separated structurally by the img_id
term here against the natural-dims gate there, and pinned apart on the
img_id-0 FAILED neighbour: op266+op237==160 against op250 at 184
(denial) while op269+op224==160==op245 at 160 (partition holds), and on
the nat-zero restamps: op269+op224==244==op245 stands in full at 244
while op266 stands at 160), weigh the unfailed records with an img_id
at natural dims (op 268 — the charge twin: the same stamps weigh 800
there while weighing 160 here), weigh the FAILED records with an
img_id at decoded dims (op 224 — this sum resolves op 269 + op 224
against op 245 on EVERY stamp, pinned 160+84==244, 160+0==160 at
img_id 0 — the partition HOLDS, NO denial: the img_id-0 failed record
weighs 0 under op 245 too (its 24 decoded bytes weigh under op 236/
op 250 — 24/184 — while standing 0 here) — 160+84==244 at nat_w 0 and
nat_h 0 (NO nat terms — the complement stands in full) — 160+0==160 at
dec_w 0 and dec_h 0 (zero-term stamps, again NO denial) — 0+160==160
with idx 0 restamped failed, and 0+48==48 in chrome), weigh the
with-img_id decoded bytes (op 245 — the adopted idx 0 weighs the same
160 here at once, pinned overlap; the img_id-0 failed record falls out
of op 245 too, so the partition holds where op 266's parent op 250
weighs 184), weigh the unfailed records at decoded dims without an
identity term (op 258 — identical figures on every stamp in this judge
where the unfailed record carries an img_id at natural dims; separated
jointly by the img_id-gated op 224 twin here against the ungated charge
there at the img_id-0 stamps), count the unfailed records at decoded
dims (op 259 — the same stamps count 1 there while weighing 160 here)
yet never how many DECODED bytes the records stand UNFAILED WITH an
img_id weigh under no other term. Pure, keyed by nothing.

Probe-verified (probe-batch147.c/.log, op 224/op 245 pins): fresh 0/0
(op 256 at 2/1); idx0 adopted not-failed: 160 with op 245 pinned 160,
op 224 pinned 0, op 268 pinned 800 (partition 160+0==160); idx1 failed
img9 nat5x5 dec3x7: 160 still with op 224 pinned 84, op 245 pinned 244
(partition 160+84==244); failed img0 nat9x1 dec2x3: 160 still with
op 224 pinned 0, op 245 pinned 160 (partition HOLDS 160+0==160 at
img_id 0 — NO denial, contrast op266+op237==160 against op250 at 184);
failed img4 nat0x5 / nat5x0: 160 still each with op 224 pinned 84,
op 245 pinned 244 (partition holds, NO nat terms — the complement
stands in full); failed img4 dec0x9 / dec3x0: 160 still each with
op 224 pinned 0, op 245 pinned 160 (partition 160+0==160, the dec-zero
charge falls on the complement, not here); idx0 restamp failed: 0 with
ops 224/245 pinned 160/160 (partition 0+160==160); chrome failed img11
nat4x4 dec2x6: 0 with ops 224/245 pinned 48/48 (partition 0+48==48);
OOR stamps move nothing; dom_reset gated 0, reload restores the zero
sum with op 256 back to 2.
Ops 0-268 untouched. No `__hk_*` prim (#19, grep-verified: 0 matches
for hokka_doc_state_op in host/js_prims.c). Wired into multidoc-test.

Verified (Linux, base 41af195 RED): RED pre-fix RESULT FAIL exit 1
(7 legs); unfailediddecb RESULT PASS; multidoc-test PASS (133
RESULT PASS legs, core_snapshot included); prior image-family
judges re-run PASS (54, incl. unfailedidnatb); v8-judge ALL V0
REAL-V8 JUDGES PASSED (own CARGO_TARGET_DIR=build/cargo147);
page-click exit 0; form-input ALL PASS; pointer-selection RESULT
all checks passed; citations 2146 PASS; regression_gate --help
exit 0 + --self-test PASS; WPT url (--hokka-only) 912/915, 3 failed,
0 crashed/timed_out (JSON identical to batch 146 modulo
duration/time keys). Full regression_gate not re-run (pre-existing
m2_net denial failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch147*.log. #206 stays OPEN.
Not pushed to main.

Raw logs: raw/judges-batch147a-red.log,
raw/judges-batch147-unfailediddecb.log (in multidoc log),
raw/judges-batch147-multidoc.log, raw/judges-batch147-v8.log,
raw/judges-batch147-pageclick.log, raw/judges-batch147-forminput.log,
raw/judges-batch147-pointersel.log, raw/judges-batch147-citations.log,
raw/judges-batch147-rg-help.log, raw/judges-batch147-rg-selftest.log,
raw/judges-batch147-wpt.log, raw/judges-batch147-wpt.json,
raw/judges-batch147-wpt.html, raw/cmp-batch147.py/.log,
raw/probe-batch147.c/log, raw/run-batch147.py.
raw/judges-batch147-<family>.log (54 prior-family re-runs).


## Batch 148 (#206): op 270 — unfailed img_id-gated count

Numeric op 270 on `hokka_doc_state_op` counts records with
`failed == 0` AND `img_id != 0` — NO nat/dec-nonzero terms (the
img_id-gated-count twin of batch-121 op 243's with-img_id count on the
failed word; the complement twin of `failed_id_image_count` op 222).
Until op 270 a host auditing image adoption could count the unfailed
records without an identity term (op 256 — the same stamps count 2
there while counting 1 here on a fresh load's adopted record;
separated structurally by the img_id term here against the ungated
count there, and pinned apart on the fresh load: op 256 counts 2/1 at
once while this count stands at 0/0), weigh the unfailed records with
an img_id at natural dims (op 268 — the charge twin: the same stamps
weigh 800 there while counting 1 here), weigh the unfailed records
with an img_id at decoded dims (op 269 — the decoded-charge twin: the
same stamps weigh 160 there while counting 1 here), count the FAILED
records with an img_id (op 222 — this count resolves
op 270 + op 222 against op 243 on EVERY stamp, pinned 1+1==2,
1+0==1 at img_id 0 — the partition HOLDS, NO denial: the img_id-0
failed record counts 0 under op 243 too (its 1 failed count weighs
under op 211 while standing 0 here) — 1+1==2 at nat_w 0 and nat_h 0
(NO nat terms — the complement stands in full) — 1+1==2 at dec_w 0
and dec_h 0 (NO dec terms here — the dec-zero charge falls on the
decoded-charge twins: op 224 falls to 0 while this partition stands
at 2) — 0+2==2 with idx 0 restamped failed, and 0+1==1 in chrome),
count the with-img_id records (op 243 — the adopted idx 0 counts the
same 1 here at once, pinned overlap; the img_id-0 failed record falls
out of op 243 too, so the partition holds), count the unfailed
records at decoded dims (op 259 — identical figures on every stamp in
this judge where the unfailed record carries an img_id at decoded
dims; separated jointly by the img_id-gated op 222 twin here against
the decoded-gated count there at the dec-zero stamps), and count the
unfailed records at natural dims (op 260 — identical figures where
the unfailed record carries an img_id at natural dims) yet never how
many records stand UNFAILED WITH an img_id under no other term.
Pure, keyed by nothing.

Probe-verified (probe-batch148.c/.log, op 222/op 243 pins): fresh 0/0
(op 256 at 2/1); idx0 adopted not-failed: 1 with op 243 pinned 1,
op 222 pinned 0, op 269 pinned 160 (partition 1+0==1); idx1 failed
img9 nat5x5 dec3x7: 1 still with op 222 pinned 1, op 243 pinned 2
(partition 1+1==2); failed img0 nat9x1 dec2x3: 1 still with
op 222 pinned 0, op 243 pinned 1 (partition HOLDS 1+0==1 at
img_id 0 — NO denial, contrast op269+op224==160 against op245 at
160 whose img_id-0 failed record's 24 decoded bytes weigh under
op236/op250); failed img4 nat0x5 / nat5x0: 1 still each with
op 222 pinned 1, op 243 pinned 2 (partition holds, NO nat terms —
the complement stands in full); failed img4 dec0x9 / dec3x0: 1 still
each with op 222 pinned 1, op 243 pinned 2 (partition 1+1==2 in
full — NO dec terms here, the dec-zero charge falls on the
decoded-charge twins, not here); idx0 restamp failed: 0 with
ops 222/243 pinned 2/2 (partition 0+2==2); chrome failed img11
nat4x4 dec2x6: 0 with ops 222/243 pinned 1/1 (partition 0+1==1);
OOR stamps move nothing; dom_reset gated 0, reload restores the zero
count with op 256 back to 2.
Ops 0-269 untouched. No `__hk_*` prim (#19, grep-verified: 0 matches
for hokka_doc_state_op in host/js_prims.c). Wired into multidoc-test.

Verified (Linux, base 477d0fb RED): RED pre-fix RESULT FAIL exit 1
(7 legs); unfailedidcnt RESULT PASS; multidoc-test PASS (134
RESULT PASS legs, core_snapshot included); prior image-family
judges re-run PASS (55, incl. unfailediddecb); v8-judge ALL V0
REAL-V8 JUDGES PASSED (own CARGO_TARGET_DIR=build/cargo148);
page-click exit 0; form-input ALL PASS; pointer-selection RESULT
all checks passed; citations PASS; regression_gate --help
exit 0 + --self-test PASS; WPT url (--hokka-only) 912/915, 3 failed,
0 crashed/timed_out (JSON identical to batch 147 modulo
duration/time keys). Full regression_gate not re-run (pre-existing
m2_net denial failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch148*.log. #206 stays OPEN.
Not pushed to main.

Raw logs: raw/judges-batch148a-red.log,
raw/judges-batch148-unfailedidcnt.log (in multidoc log),
raw/judges-batch148-multidoc.log, raw/judges-batch148-v8.log,
raw/judges-batch148-pageclick.log, raw/judges-batch148-forminput.log,
raw/judges-batch148-pointersel.log, raw/judges-batch148-citations.log,
raw/judges-batch148-rg-help.log, raw/judges-batch148-rg-selftest.log,
raw/judges-batch148-wpt.log, raw/judges-batch148-wpt.json,
raw/judges-batch148-wpt.html, raw/cmp-batch148.py/.log,
raw/probe-batch148.c/log, raw/run-batch148.py.
raw/judges-batch148-<family>.log (55 prior-family re-runs).


## Batch 149 (#206): op 271 — unfailed img_id+decoded-gated count

Numeric op 271 on `hokka_doc_state_op` counts records with
`failed == 0` AND `img_id != 0` AND `dec_w != 0` AND `dec_h != 0` —
NO nat-nonzero terms (the decoded-gated-count twin of batch-123
op 246's with-img_id-at-decoded count on the failed word; the
complement twin of `failed_id_decoded_image_count` op 223).
Until op 271 a host auditing image adoption could count the unfailed
records without an identity term (op 256 — the same stamps count 2
there while counting 1 here on a fresh load's adopted record;
separated structurally by the img_id+dec terms here against the
ungated count there, and pinned apart on the fresh load: op 256
counts 2/1 at once while this count stands at 0/0), count the
unfailed records at decoded dims (op 259 — identical figures on
every stamp in this judge where the unfailed record carries an
img_id at decoded dims; separated jointly by the img_id+decoded-gated
op 223 twin here against the decoded-gated count there at the
dec-zero stamps of the failed neighbour), count the unfailed records
with an img_id (op 270 — identical figures here where the unfailed
record stands at decoded dims; separated jointly by the
img_id+decoded-gated op 223 twin here against the img_id-gated
count there at the dec-zero stamps: op 270 stands at 1 in full
while op 246 falls to 1 and op 223 stands at 0), weigh the unfailed
records with an img_id at decoded dims (op 269 — the same stamps
weigh 160 there while counting 1 here), count the FAILED records
with an img_id at decoded dims (op 223 — this count resolves
op 271 + op 223 against op 246 on EVERY stamp, pinned 1+1==2 with
one record failed at nat 5x5 dec 3x7 img 9, 1+0==1 at img_id 0 —
the partition HOLDS, NO denial: the img_id-0 failed record counts
0 under op 246 too (its 1 failed count weighs under op 211 while
standing 0 here) — beside op 270 + op 222 == 1 == op 243 and
op 269 + op 224 == 160 == op 245 partitioning at the same stamp —
1+1==2 at nat_w 0 and nat_h 0 (NO nat terms — the complement
stands in full) — 1+0==1 at dec_w 0 and dec_h 0 (the dec-zero
charge falls on BOTH counts alike: op 223 falls to 0 and op 246
falls to 1, zero-term stamps, NO denial — unlike op 270 whose
parent op 243 stands full at 2 at the same stamps) — 0+1==1 with
idx 0 restamped failed (idx 0 failed at dec 5x8 counts under
op 223/op 246 while idx 1 failed at dec_h 0 falls out of both,
beside op 270 + op 222 == 0+2==2 == op 243 at 2), and 0+1==1 in
chrome), and count the with-img_id records at decoded dims
(op 246 — the adopted idx 0 counts the same 1 here at once,
pinned overlap; the img_id-0 failed record falls out of op 246
too, so the partition holds) yet never how many records stand
UNFAILED WITH an img_id AT DECODED DIMS. Pure, keyed by nothing.

Probe-verified (probe-batch149.c/.log, op 223/op 246 pins):
fresh 0/0 (op 256 at 2/1); idx0 adopted not-failed: 1 with
op 246 pinned 1, op 223 pinned 0, op 269 pinned 160 (partition
1+0==1); idx1 failed img9 nat5x5 dec3x7: 1 still with op 223
pinned 1, op 246 pinned 2 (partition 1+1==2); failed img0
nat9x1 dec2x3: 1 still with op 223 pinned 0, op 246 pinned 1,
op 241 pinned 36 (partition HOLDS 1+0==1 at img_id 0 — NO denial,
beside op 269 + op 224 == 160 == op 245 partitioning at 160 at
the same stamp); failed img4 nat0x5 / nat5x0: 1 still each with
op 223 pinned 1, op 246 pinned 2 (partition holds, NO nat terms —
the complement stands in full); failed img4 dec0x9 / dec3x0:
1 still each with op 223 pinned 0, op 246 pinned 1 (partition
1+0==1 — the dec-zero charge falls on BOTH counts alike,
zero-term stamps, NO denial beside op 270 + op 222 == 2 == op 243
standing full at 2); idx0 restamp failed: 0 with ops 223/246
pinned 1/1 — idx 0 failed at dec 5x8 counts under op 223/op 246
while idx 1 failed at dec_h 0 falls out of both (partition
0+1==1 beside op 270 + op 222 == 0+2==2); chrome failed img11
nat4x4 dec2x6: 0 with ops 223/246 pinned 1/1 (partition 0+1==1);
OOR stamps move nothing; dom_reset gated 0, reload restores the
zero count with op 256 back to 2.
Ops 0-270 untouched. No `__hk_*` prim (#19, grep-verified: 0
matches for hokka_doc_state_op in host/js_prims.c). Wired into
multidoc-test.

Verified (Linux, base 79c5b6f RED): RED pre-fix RESULT FAIL
exit 1 (7 legs); unfailediddec RESULT PASS; multidoc-test PASS
(135 RESULT PASS legs, core_snapshot included); prior
image-family judges re-run PASS (56, incl. unfailedidcnt);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (own
CARGO_TARGET_DIR=build/cargo149); page-click exit 0; form-input
ALL PASS; pointer-selection RESULT all checks passed; citations
2160 PASS; regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(JSON identical to batch 148 modulo duration/time keys). Full
regression_gate not re-run (pre-existing m2_net denial failure
since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch149*.log. #206 stays OPEN.
Not pushed to main.

Raw logs: raw/judges-batch149a-red.log,
raw/judges-batch149-unfailediddec.log (in multidoc log),
raw/judges-batch149-multidoc.log, raw/judges-batch149-v8.log,
raw/judges-batch149-pageclick.log, raw/judges-batch149-forminput.log,
raw/judges-batch149-pointersel.log, raw/judges-batch149-citations.log,
raw/judges-batch149-rg-help.log, raw/judges-batch149-rg-selftest.log,
raw/judges-batch149-wpt.log, raw/judges-batch149-wpt.json,
raw/judges-batch149-wpt.html, raw/cmp-batch149.py/.log,
raw/probe-batch149.c/log, raw/run-batch149.py.
raw/judges-batch149-<family>.log (56 prior-family re-runs).


## Batch 150 (#206): op 272 — unfailed img_id+decoded-gated natural bytes

Numeric op 272 on `hokka_doc_state_op` sums `nat_w*nat_h*4` over
records with `failed == 0` AND `img_id != 0` AND `dec_w != 0` AND
`dec_h != 0` — NO nat-nonzero terms (the natural-bytes twin of
batch-149 op 271's unfailed img_id+decoded count on the charge; the
complement twin of `failed_id_decoded_natural_image_bytes` op 238).
Until op 272 a host auditing image adoption could weigh the
unfailed records without an identity/decoded term (op 257 — the
same stamps weigh 800 there while weighing 800 here on the adopted
record; separated structurally by the img_id+dec terms here),
weigh the unfailed records at decoded dims at natural dims
(op 264 — identical figures here where the unfailed record carries
an img_id at decoded dims; separated jointly by the
img_id+decoded-gated op 238 twin here), weigh the unfailed records
with an img_id at natural dims (op 268 — identical figures here
where the unfailed record stands at decoded dims; separated
jointly by the op 238 twin here at the dec-zero stamps), count the
unfailed records with an img_id at decoded dims (op 271 — the same
stamps count 1 there while weighing 800 here), weigh the unfailed
records with an img_id at decoded dims (op 269 — the same stamps
weigh 160 there while weighing 800 here), weigh the FAILED records
with an img_id at decoded dims at natural dims (op 238 — this sum
resolves op 272 + op 238 against op 247 on EVERY stamp, pinned
800+100==900 with one record failed at nat 5x5 dec 3x7 img 9,
800+0==800 at img_id 0 — the partition HOLDS, NO denial: the
img_id-0 failed record weighing 0 natural bytes under op 247 too
falls both sums alike (its 36 natural bytes weigh under
op 241/op 249) — beside op 271 + op 223 == 1 == op 246 and
op 269 + op 224 == 160 == op 245 partitioning at the same stamps —
800+0==800 at nat_w 0 and nat_h 0 (the failed record charges a
zero natural term under op 238 and falls op 247 too — NO
nat-nonzero term here, idx 0 alone stands) — 800+0==800 at dec_w 0
and dec_h 0 (the dec-zero charge falls on BOTH sums alike: op 238
falls to 0 and op 247 falls to 800, zero-term stamps, NO denial —
unlike op 268 whose parent op 244 stands full at 900 at the same
stamps) — 0+800==800 with idx 0 restamped failed (idx 0 failed at
dec 5x8 weighs under op 238/op 247, idx 1 failed at dec_h 0 falls
out of both, beside op 271 + op 223 == 0+1==1 == op 246 at 1), and
0+64==64 in chrome), and weigh the with-img_id records at decoded
dims at natural dims (op 247 — the adopted idx 0 weighs the same
800 here at once, pinned overlap; the img_id-0 failed record falls
out of op 247 too, so the partition holds) yet never how many
NATURAL bytes stand UNFAILED WITH an img_id AT DECODED DIMS.
Pure, keyed by nothing.

Probe-verified (probe-batch150.c/.log, op 238/op 247 pins):
fresh 0/0 (op 256 at 2/1); idx0 adopted not-failed: 800 with
op 247 pinned 800, op 238 pinned 0, op 271 pinned 1 (partition
800+0==800); idx1 failed img9 nat5x5 dec3x7: 800 still with
op 238 pinned 100, op 247 pinned 900 (partition 800+100==900);
failed img0 nat9x1 dec2x3: 800 still with op 238 pinned 0,
op 247 pinned 800, op 241 pinned 36 (partition HOLDS 800+0==800
at img_id 0 — NO denial, beside op 271 + op 223 == 1 == op 246
partitioning at 1 at the same stamp); failed img4 nat0x5 / nat5x0:
800 still each with op 238 pinned 0, op 247 pinned 800 (the
failed record charges a zero natural term under op 238, NO
nat-nonzero term here, idx 0 alone stands); failed img4 dec0x9 /
dec3x0: 800 still each with op 238 pinned 0, op 247 pinned 800
(partition 800+0==800 — the dec-zero charge falls on BOTH sums
alike, zero-term stamps, NO denial beside op 271 + op 223 == 1
== op 246 and op 268 standing full at 800); idx0 restamp failed:
0 with ops 238/247 pinned 800/800 — idx 0 failed at dec 5x8
weighs under op 238/op 247 while idx 1 failed at dec_h 0 falls
out of both (partition 0+800==800 beside op 271 + op 223 ==
0+1==1); chrome failed img11 nat4x4 dec2x6: 0 with ops 238/247
pinned 64/64 (partition 0+64==64); OOR stamps move nothing;
dom_reset gated 0, reload restores the zero sum with op 256
back to 2. Fresh cores with the unfailedidnatdecb titles:
page 1381 / chrome 1283 (probe-batch150).
Ops 0-271 untouched. No `__hk_*` prim (#19, grep-verified: 0
matches for hokka_doc_state_op in host/js_prims.c). Wired into
multidoc-test.

Verified (Linux, base 77d9aa3 RED): RED pre-fix
RESULT FAIL exit 1 (7 legs); unfailedidnatdecb RESULT PASS;
multidoc-test PASS (RESULT PASS legs incl. core_snapshot);
prior image-family judges re-run PASS (57, incl. unfailediddec);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (own
CARGO_TARGET_DIR=build/cargo150); page-click exit 0; form-input
ALL PASS; pointer-selection RESULT all checks passed; citations
PASS; regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out.
Full regression_gate not re-run (pre-existing m2_net denial
failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch150*.log. #206 stays OPEN.
Not pushed to main.

Raw logs: raw/judges-batch150a-red.log,
raw/judges-batch150-unfailedidnatdecb.log (in multidoc log),
raw/judges-batch150-multidoc.log, raw/judges-batch150-v8.log,
raw/judges-batch150-pageclick.log, raw/judges-batch150-forminput.log,
raw/judges-batch150-pointersel.log, raw/judges-batch150-citations.log,
raw/judges-batch150-rg-help.log, raw/judges-batch150-rg-selftest.log,
raw/judges-batch150-wpt.log, raw/judges-batch150-wpt.json,
raw/judges-batch150-wpt.html, raw/cmp-batch150.py/.log,
raw/probe-batch150.c/log, raw/run-batch150.py.
raw/judges-batch150-<family>.log (57 prior-family re-runs).


## Batch 151 (#206): op 273 — unfailed img_id+decoded-gated decoded bytes

Numeric op 273 on `hokka_doc_state_op` sums `dec_w*dec_h*4` over
records with `failed == 0` AND `img_id != 0` AND `dec_w != 0` AND
`dec_h != 0` — NO nat-nonzero terms (the decoded-bytes twin of
batch-150 op 272's unfailed img_id+decoded natural bytes on the
charge; the complement twin of
`failed_id_decoded_decoded_image_bytes` op 239).
Until op 273 a host auditing image adoption could weigh the
unfailed records without an identity/decoded term (op 258 — the
same stamps weigh 160 there while weighing 160 here on the
adopted record; separated structurally by the img_id+dec terms
here), weigh the unfailed records with an img_id without a
decoded term (op 269 — identical figures here where the unfailed
record stands at decoded dims; separated jointly by the op 239
twin here at the dec-zero stamps), weigh the unfailed
img_id+decoded records at natural dims (op 272 — the same stamps
weigh 800 there while weighing 160 here), count the unfailed
records with an img_id at decoded dims (op 271 — the same stamps
count 1 there while weighing 160 here), weigh the FAILED records
with an img_id at decoded dims at decoded dims (op 239 — this sum
resolves op 273 + op 239 against op 248 on EVERY stamp, pinned
160+84==244 with one record failed at nat 5x5 dec 3x7 img 9,
160+0==160 at img_id 0 — the partition HOLDS, NO denial: the
img_id-0 failed record weighing 0 decoded bytes under op 248 too
falls both sums alike (its 24 decoded bytes weigh under
op 236/op 250) — beside op 272 + op 238 == 800 == op 247 and
op 269 + op 224 == 160 == op 245 partitioning at the same stamps —
160+84==244 at nat_w 0 and nat_h 0 (the failed record still
charges its decoded bytes in full under op 239/op 248 — NO
nat-nonzero term here, both records stand) — 160+0==160 at
dec_w 0 and dec_h 0 (the dec-zero charge falls on BOTH sums
alike: op 239 falls to 0 and op 248 falls to 160, zero-term
stamps, NO denial) — 0+160==160 with idx 0 restamped failed
(idx 0 failed at dec 5x8 weighs under op 239/op 248, idx 1
failed at dec_h 0 falls out of both, beside op 272 + op 238 ==
0+800==800 == op 247 at 800), and 0+48==48 in chrome), and weigh
the with-img_id records at decoded dims at decoded dims
(op 248 — the adopted idx 0 weighs the same 160 here at once,
pinned overlap; the img_id-0 failed record falls out of op 248
too, so the partition holds) yet never how many DECODED bytes
stand UNFAILED WITH an img_id AT DECODED DIMS.
Pure, keyed by nothing.

Probe-verified (probe-batch151.c/.log, op 239/op 248 pins):
fresh 0/0 (op 256 at 2/1); idx0 adopted not-failed: 160 with
op 248 pinned 160, op 239 pinned 0, op 272 pinned 800 (partition
160+0==160); idx1 failed img9 nat5x5 dec3x7: 160 still with
op 239 pinned 84, op 248 pinned 244 (partition 160+84==244);
failed img0 nat9x1 dec2x3: 160 still with op 239 pinned 0,
op 248 pinned 160, op 241 pinned 36 (partition HOLDS 160+0==160
at img_id 0 — NO denial, beside op 272 + op 238 == 800 == op 247
partitioning at 800 at the same stamp); failed img4 nat0x5 /
nat5x0: 160 still each with op 239 pinned 84, op 248 pinned 244
(partition holds in full — the failed record still charges its
decoded bytes under both sums, NO nat-nonzero term here);
failed img4 dec0x9 / dec3x0: 160 still each with op 239 pinned
0, op 248 pinned 160 (partition 160+0==160 — the dec-zero charge
falls on BOTH sums alike, zero-term stamps, NO denial beside
op 272 + op 238 == 800 == op 247 and op 269 standing full at
160); idx0 restamp failed: 0 with ops 239/248 pinned 160/160 —
idx 0 failed at dec 5x8 weighs under op 239/op 248 while idx 1
failed at dec_h 0 falls out of both (partition 0+160==160 beside
op 272 + op 238 == 0+800==800); chrome failed img11 nat4x4
dec2x6: 0 with ops 239/248 pinned 48/48 (partition 0+48==48);
OOR stamps move nothing; dom_reset gated 0, reload restores the
zero sum with op 256 back to 2. Fresh cores with the
unfailediddecdecb titles: page 1381 / chrome 1283
(probe-batch151).
Ops 0-272 untouched. No `__hk_*` prim (#19, grep-verified: 0
matches for hokka_doc_state_op in host/js_prims.c). Wired into
multidoc-test.

Verified (Linux, base dd3dacf RED): RED pre-fix
RESULT FAIL exit 1 (7 legs); unfailediddecdecb RESULT PASS;
multidoc-test PASS (RESULT PASS legs incl. core_snapshot);
prior image-family judges re-run PASS (58, incl. unfailedidnatdecb);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (own
CARGO_TARGET_DIR=build/cargo151); page-click exit 0; form-input
ALL PASS; pointer-selection RESULT all checks passed; citations
PASS; regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out.
Full regression_gate not re-run (pre-existing m2_net denial
failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch151*.log. #206 stays OPEN.
Not pushed to main.

Raw logs: raw/judges-batch151a-red.log,
raw/judges-batch151-unfailediddecdecb.log (in multidoc log),
raw/judges-batch151-multidoc.log, raw/judges-batch151-v8.log,
raw/judges-batch151-pageclick.log, raw/judges-batch151-forminput.log,
raw/judges-batch151-pointersel.log, raw/judges-batch151-citations.log,
raw/judges-batch151-rg-help.log, raw/judges-batch151-rg-selftest.log,
raw/judges-batch151-wpt.log, raw/judges-batch151-wpt.json,
raw/judges-batch151-wpt.html, raw/cmp-batch151.py/.log,
raw/probe-batch151.c/log, raw/run-batch151.py.
raw/judges-batch151-<family>.log (58 prior-family re-runs).
## Batch 152 (#206): op 274 — unfailed img_id+natural-gated natural bytes

Numeric op 274 on `hokka_doc_state_op` sums `nat_w*nat_h*4` over
records with `failed == 0` AND `img_id != 0` AND `nat_w != 0` AND
`nat_h != 0` — NO dec-nonzero terms (the natural-gated twin of
batch-146 op 268's unfailed img_id natural bytes on the gate; the
complement twin of
`failed_id_natural_natural_image_bytes` op 242).
Until op 274 a host auditing image adoption could weigh the
unfailed records without an identity/natural term (op 257 — the
same stamps weigh 800 there while weighing 800 here on the
adopted record; separated structurally by the img_id+nat terms
here), weigh the unfailed records with an img_id without a
natural-dims term (op 268 — identical figures here where the
unfailed record stands at natural dims; separated jointly by
the op 242 twin here at the nat-zero stamps), weigh the unfailed
img_id+decoded records at natural dims (op 272 — identical
figures here where the unfailed record stands at decoded dims;
separated jointly by the op 242 twin here at the dec-zero
stamps), weigh the unfailed img_id+decoded records at decoded
dims (op 273 — the same stamps weigh 160 there while weighing
800 here), weigh the FAILED records
with an img_id at natural dims at natural dims (op 242 — this sum
resolves op 274 + op 242 against op 244 on EVERY stamp, pinned
800+100==900 with one record failed at nat 5x5 dec 3x7 img 9,
800+0==800 at img_id 0 — the partition HOLDS, NO denial: the
img_id-0 failed record weighing 0 natural bytes under op 244 too
falls both sums alike (its 36 natural bytes weigh under
op 241/op 249) — beside op 273 + op 239 == 160 == op 248 and
op 268 + op 225 == 800 == op 244 partitioning at the same stamps —
800+0==800 at nat_w 0 and nat_h 0 (the nat-zero charge falls on
BOTH sums alike: op 242 falls to 0 and op 244 falls to 800,
zero-term stamps, NO denial) — 800+100==900 at dec_w 0 and
dec_h 0 (the failed record still charges its natural bytes in
full under op 242/op 244 — NO dec-nonzero term here, both
records stand) — 0+900==900 with idx 0 restamped failed (both
failed records weigh under op 242/op 244, idx 1 behind dec_h 0
standing here because no dec term gates this sum, beside
op 273 + op 239 == 0+160==160 == op 248 at 160), and 0+64==64 in
chrome), and weigh
the with-img_id records at natural dims at natural dims
(op 244 — the adopted idx 0 weighs the same 800 here at once,
pinned overlap; the img_id-0/nat-zero failed records fall out
of op 244 too, so the partition holds) yet never how many
NATURAL bytes stand UNFAILED WITH an img_id AT NATURAL DIMS.
Pure, keyed by nothing.

Probe-verified (probe-batch152.c/.log, op 242/op 244 pins):
fresh 0/0 (op 256 at 2/1); idx0 adopted not-failed: 800 with
op 244 pinned 800, op 242 pinned 0, op 273 pinned 160 (partition
800+0==800); idx1 failed img9 nat5x5 dec3x7: 800 still with
op 242 pinned 100, op 244 pinned 900 (partition 800+100==900);
failed img0 nat9x1 dec2x3: 800 still with op 242 pinned 0,
op 244 pinned 800, op 241 pinned 36 (partition HOLDS 800+0==800
at img_id 0 — NO denial, beside op 273 + op 239 == 160 == op 248
partitioning at 160 at the same stamp); failed img4 nat0x5 /
nat5x0: 800 still each with op 242 pinned 0, op 244 pinned 800
(partition 800+0==800 — the nat-zero charge falls on BOTH sums
alike, zero-term stamps, NO denial); failed img4 dec0x9 /
dec3x0: 800 still each with op 242 pinned 100, op 244 pinned 900
(partition 800+100==900 — the failed record stands in full under
both sums, NO dec terms here); idx0 restamp failed: 0 with
ops 242/244 pinned 900/900 — idx 0 failed at nat 20x10 and idx 1
failed behind dec_h 0 both weigh under op 242/op 244 (partition
0+900==900 beside op 273 + op 239 == 0+160==160); chrome failed
img11 nat4x4 dec2x6: 0 with ops 242/244 pinned 64/64 (partition
0+64==64); OOR stamps move nothing; dom_reset gated 0, reload
restores the zero sum with op 256 back to 2. Fresh cores with
the unfailedidnatnatb titles: page 1381 / chrome 1283
(probe-batch152).
Ops 0-273 untouched. No `__hk_*` prim (#19, grep-verified: 0
matches for hokka_doc_state_op in host/js_prims.c). Wired into
multidoc-test.

Verified (Linux, base 9080f05 RED): RED pre-fix
RESULT FAIL exit 1 (7 legs); unfailedidnatnatb RESULT PASS;
multidoc-test PASS (138 RESULT PASS legs incl. core_snapshot);
prior image-family judges re-run PASS (59, incl.
unfailediddecdecb);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (own
CARGO_TARGET_DIR=build/cargo152); page-click exit 0; form-input
ALL PASS; pointer-selection RESULT all checks passed; citations
PASS (2181 verified); regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch151 modulo duration/time).
Full regression_gate not re-run (pre-existing m2_net denial
failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch152*.log. #206 stays OPEN.
Not pushed to main.

Raw logs: raw/judges-batch152a-red.log,
raw/judges-batch152-unfailedidnatnatb.log (in multidoc log),
raw/judges-batch152-multidoc.log, raw/judges-batch152-v8.log,
raw/judges-batch152-pageclick.log, raw/judges-batch152-forminput.log,
raw/judges-batch152-pointersel.log, raw/judges-batch152-citations.log,
raw/judges-batch152-rg-help.log, raw/judges-batch152-rg-selftest.log,
raw/judges-batch152-wpt.log, raw/judges-batch152-wpt.json,
raw/judges-batch152-wpt.html, raw/cmp-batch152.py/.log,
raw/probe-batch152.c/log, raw/run-batch152.py.
raw/judges-batch152-<family>.log (59 prior-family re-runs).

## Batch 153 (#206): op 275 — unfailed img_id+both-dims-gated natural bytes

Numeric op 275 on `hokka_doc_state_op` sums `nat_w*nat_h*4` over
records with `failed == 0` AND `img_id != 0` AND `nat_w != 0` AND
`nat_h != 0` AND `dec_w != 0` AND `dec_h != 0` (the both-dims twin
of batch-152 op 274's unfailed img_id+natural natural bytes on the
gate; the complement twin of
`failed_id_nat_dec_natural_image_bytes` op 228).
Until op 275 a host auditing image adoption could weigh the
unfailed records at both dims without an identity term (op 262 —
the same stamps weigh 800 there while weighing 800 here on the
adopted record; separated structurally by the img_id term here),
weigh the unfailed records with an img_id at natural dims without
a decoded-dims term (op 274 — identical figures here where the
unfailed record stands at decoded dims; separated jointly by the
op 228 twin here at the dec-zero stamps, where op 274 stands at
800 in full while op 230 falls to 800 with op 228 at 0), weigh the
unfailed img_id+decoded records at natural dims (op 272 —
identical figures here where the unfailed record stands at both
dims; separated jointly by the op 228 twin here at the nat-zero
stamps), weigh the unfailed img_id+decoded records at decoded
dims (op 273 — the same stamps weigh 160 there while weighing
800 here), weigh the FAILED records with an img_id at both dims
at natural dims (op 228 — this sum resolves op 275 + op 228
against op 230 on EVERY stamp, pinned 800+100==900 with one
record failed at nat 5x5 dec 3x7 img 9, 800+0==800 at img_id 0 —
the partition HOLDS, NO denial: the img_id-0 failed record
weighing 0 natural bytes under op 230 too falls both sums alike
(its 36 natural bytes weigh under op 241/op 249) — beside
op 274 + op 242 == 800 == op 244 partitioning at 800 at the same
stamps — 800+0==800 at nat_w 0 and nat_h 0 (the nat-zero charge
falls on BOTH sums alike: op 228 falls to 0 and op 230 falls to
800, zero-term stamps, NO denial) — 800+0==800 at dec_w 0 and
dec_h 0 (the dec-zero charge falls on BOTH sums alike: op 228
falls to 0 and op 230 falls to 800 — unlike the natural-gated
pair op 274/op 242 which stands at 800/100 beside it, the failed
record still charging its natural bytes under op 242/op 244
because no dec term gates those sums) — 0+800==800 with idx 0
restamped failed (idx 0 failed at both dims weighs under
op 228/op 230, idx 1 behind dec_h 0 falling out of both sums,
beside op 274 + op 242 == 0+900==900 == op 244, idx 1 still
weighing there), and 0+64==64 in chrome), and weigh the adopted
img_id+both-dims records at natural dims (op 230 — the adopted
idx 0 weighs the same 800 here at once, pinned overlap; the
img_id-0/nat-zero/dec-zero failed records fall out of op 230
too, so the partition holds everywhere) yet never how many
NATURAL bytes stand UNFAILED WITH an img_id AT BOTH DIMS.
Pure, keyed by nothing.

Probe-verified (probe-batch153.c/.log, op 228/op 230 pins):
fresh 0/0 (op 256 at 2/1); idx0 adopted not-failed: 800 with
op 230 pinned 800, op 228 pinned 0, op 274 pinned 800 (partition
800+0==800); idx1 failed img9 nat5x5 dec3x7: 800 still with
op 228 pinned 100, op 230 pinned 900 (partition 800+100==900);
failed img0 nat9x1 dec2x3: 800 still with op 228 pinned 0,
op 230 pinned 800, op 241 pinned 36 (partition HOLDS 800+0==800
at img_id 0 — NO denial, beside op 274 + op 242 == 800 == op 244
partitioning at 800 at the same stamp); failed img4 nat0x5 /
nat5x0: 800 still each with op 228 pinned 0, op 230 pinned 800
(partition 800+0==800 — the nat-zero charge falls on BOTH sums
alike, zero-term stamps, NO denial); failed img4 dec0x9 /
dec3x0: 800 still each with op 228 pinned 0, op 230 pinned 800
(partition 800+0==800 — the dec-zero charge falls on BOTH sums
alike, beside op 274 + op 242 == 900 == op 244 at 900, the
failed record still charging its natural bytes in full there,
NO dec term); idx0 restamp failed: 0 with ops 228/230 pinned
800/800 — idx 0 failed at both dims weighs under op 228/op 230,
idx 1 behind dec_h 0 falls out of both sums (partition
0+800==800 beside op 274 + op 242 == 0+900==900, idx 1 still
weighing there); chrome failed img11 nat4x4 dec2x6: 0 with
ops 228/230 pinned 64/64 (partition 0+64==64); OOR stamps move
nothing; dom_reset gated 0, reload restores the zero sum with
op 256 back to 2. Fresh cores with the unfailedidbothnatb
titles: page 1382 / chrome 1284 (probe-batch153).
Ops 0-274 untouched. No `__hk_*` prim (#19, grep-verified: 0
matches for hokka_doc_state_op in host/js_prims.c). Wired into
multidoc-test.

Verified (Linux, base cb5f559 RED): RED pre-fix
RESULT FAIL exit 1 (7 legs); unfailedidbothnatb RESULT PASS;
multidoc-test PASS (139 RESULT PASS legs incl. core_snapshot);
prior image-family judges re-run PASS (60, incl.
unfailedidnatnatb);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (own
CARGO_TARGET_DIR=build/cargo153); page-click exit 0; form-input
ALL PASS; pointer-selection RESULT all checks passed; citations
PASS (2188 verified); regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch152 modulo duration/time).
Full regression_gate not re-run (pre-existing m2_net denial
failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch153*.log. #206 stays OPEN.
Not pushed to main.

Raw logs: raw/judges-batch153a-red.log,
raw/judges-batch153-unfailedidbothnatb.log (in multidoc log),
raw/judges-batch153-multidoc.log, raw/judges-batch153-v8.log,
raw/judges-batch153-pageclick.log, raw/judges-batch153-forminput.log,
raw/judges-batch153-pointersel.log, raw/judges-batch153-citations.log,
raw/judges-batch153-rg-help.log, raw/judges-batch153-rg-selftest.log,
raw/judges-batch153-wpt.log, raw/judges-batch153-wpt.json,
raw/judges-batch153-wpt.html, raw/cmp-batch153.py/.log,
raw/probe-batch153.c/log, raw/run-batch153.py.
raw/judges-batch153-<family>.log (60 prior-family re-runs).

## Batch 154 (#206): op 276 — unfailed img_id+both-dims-gated decoded bytes

Numeric op 276 on `hokka_doc_state_op` sums `dec_w*dec_h*4` over
records with `failed == 0` AND `img_id != 0` AND `nat_w != 0` AND
`nat_h != 0` AND `dec_w != 0` AND `dec_h != 0` (the decoded-charge
twin of batch-153 op 275's unfailed img_id+both-dims natural bytes
on the charge; the complement twin of
`failed_id_nat_dec_decoded_image_bytes` op 229).
Until op 276 a host auditing image adoption could weigh the
unfailed records at both dims without an identity term (op 263 —
the same stamps weigh 160 there while weighing 160 here on the
adopted record; separated structurally by the img_id term here),
weigh the unfailed records with an img_id at both dims at natural
dims (op 275 — the same stamps weigh 800 there while weighing 160
here), weigh the unfailed img_id+decoded records at decoded dims
(op 273 — identical figures here where the unfailed record stands
at both dims; separated jointly by the op 229 twin here at the
nat-zero stamps), weigh the unfailed img_id+decoded records at
natural dims (op 272 — the same stamps weigh 800 there while
weighing 160 here), weigh the FAILED records with an img_id at
both dims at decoded dims (op 229 — this sum resolves
op 276 + op 229 against op 231 on EVERY stamp, pinned
160+84==244 with one record failed at nat 5x5 dec 3x7 img 9,
160+0==160 at img_id 0 — the partition HOLDS, NO denial: the
img_id-0 failed record weighing 0 decoded bytes under op 231 too
falls both sums alike (its 24 decoded bytes weigh under
op 236/op 250) — beside op 275 + op 228 == 800 == op 230
partitioning at 800 at the same stamps — 160+0==160 at nat_w 0 and
nat_h 0 (the nat term excludes the failed record from BOTH sums
alike: op 229 falls to 0 and op 231 falls to 160, NO denial —
beside op 273 + op 239 == 244 == op 248 at 244, the failed
record's decoded bytes still charging there, NO nat term) —
160+0==160 at dec_w 0 and dec_h 0 (the dec-zero charge falls on
BOTH sums alike: op 229 falls to 0 and op 231 falls to 160 —
beside op 273 + op 239 == 160 == op 248 partitioning at 160, the
dec-gated twin standing there with op 239 at 0; the failed record
still charges its natural bytes under op 228/op 230, op 275
standing at 800 there) — 0+160==160 with idx 0 restamped failed
(idx 0 failed at both dims weighs under op 229/op 231, idx 1
behind dec_h 0 falling out of both sums behind the dec-zero
charge, beside op 275 + op 228 == 0+800==800 == op 230), and
0+48==48 in chrome), and weigh the adopted img_id+both-dims
records at decoded dims (op 231 — the adopted idx 0 weighs the
same 160 here at once, pinned overlap; the img_id-0/nat-zero/
dec-zero failed records fall out of op 231 too, so the partition
holds everywhere) yet never how many DECODED bytes stand UNFAILED
WITH an img_id AT BOTH DIMS.
Pure, keyed by nothing.

Probe-verified (probe-batch154.c/.log, op 229/op 231 pins):
fresh 0/0 (op 256 at 2/1); idx0 adopted not-failed: 160 with
op 231 pinned 160, op 229 pinned 0, op 275 pinned 800, op 263
pinned 160 and op 273 pinned 160 (partition 160+0==160); idx1
failed img9 nat5x5 dec3x7: 160 still with op 229 pinned 84,
op 231 pinned 244 (partition 160+84==244); failed img0 nat9x1
dec2x3: 160 still with op 229 pinned 0, op 231 pinned 160,
op 241 pinned 36, op 250 pinned 184 (partition HOLDS 160+0==160
at img_id 0 — NO denial, beside op 275 + op 228 == 800 == op 230
partitioning at 800 at the same stamp); failed img4 nat0x5 /
nat5x0: 160 still each with op 229 pinned 0, op 231 pinned 160
(partition 160+0==160 — the nat-zero charge falls on BOTH sums
alike, NO denial, beside op 273 + op 239 == 244 == op 248 at 244);
failed img4 dec0x9 / dec3x0: 160 still each with op 229 pinned 0,
op 231 pinned 160 (partition 160+0==160 — the dec-zero charge
falls on BOTH sums alike, beside op 273 + op 239 == 160 == op 248
at 160 with op 239 at 0, the failed record's natural bytes still
charging under op 228/op 230 there, op 275 at 800); idx0 restamp
failed: 0 with ops 229/231 pinned 160/160 — idx 0 failed at both
dims weighs under op 229/op 231, idx 1 behind dec_h 0 falls out
of both sums (partition 0+160==160 beside op 275 + op 228 ==
0+800==800); chrome failed img11 nat4x4 dec2x6: 0 with ops
229/231 pinned 48/48 (partition 0+48==48); OOR stamps move
nothing; dom_reset gated 0, reload restores the zero sum with
op 256 back to 2. Fresh cores with the unfailedidbothdecb
titles: page 1382 / chrome 1284 (probe-batch154).
Ops 0-275 untouched. No `__hk_*` prim (#19, grep-verified: 0
matches for hokka_doc_state_op in host/js_prims.c). Wired into
multidoc-test.

Verified (Linux, base 7b95ed7 RED): RED pre-fix
RESULT FAIL exit 1 (7 legs); unfailedidbothdecb RESULT PASS;
multidoc-test PASS (140 RESULT PASS legs incl. core_snapshot);
prior image-family judges re-run PASS (61, incl.
unfailedidbothnatb);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (own
CARGO_TARGET_DIR=build/cargo154); page-click exit 0; form-input
ALL PASS; pointer-selection RESULT all checks passed; citations
PASS (2195 verified); regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch153 modulo duration/time).
Full regression_gate not re-run (pre-existing m2_net denial
failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch154*.log. #206 stays OPEN.
Not pushed to main.

Raw logs: raw/judges-batch154a-red.log,
raw/judges-batch154-unfailedidbothdecb.log (in multidoc log),
raw/judges-batch154-multidoc.log, raw/judges-batch154-v8.log,
raw/judges-batch154-pageclick.log, raw/judges-batch154-forminput.log,
raw/judges-batch154-pointersel.log, raw/judges-batch154-citations.log,
raw/judges-batch154-rg-help.log, raw/judges-batch154-rg-selftest.log,
raw/judges-batch154-wpt.log, raw/judges-batch154-wpt.json,
raw/judges-batch154-wpt.html, raw/cmp-batch154.py/.log,
raw/probe-batch154.c/log, raw/run-batch154.py.
raw/judges-batch154-<family>.log (61 prior-family re-runs).

## Batch 155 (#206): op 277 — unfailed img_id+both-dims-gated count

Numeric op 277 on `hokka_doc_state_op` counts records with
`failed == 0` AND `img_id != 0` AND `nat_w != 0` AND `nat_h != 0`
AND `dec_w != 0` AND `dec_h != 0` (the count twin of batch-153
op 275's unfailed img_id+both-dims natural bytes and batch-154
op 276's unfailed img_id+both-dims decoded bytes on the same gate
— the gate trio op275/op276/op277 now complete; the complement
twin of `failed_id_nat_dec_image_count` op 227).
Until op 277 a host auditing image adoption could count the
unfailed records at both dims without an identity term (op 261 —
the same stamps count 1 there while counting 1 here on the
adopted record; separated structurally by the img_id term here,
and pinned apart jointly by the op 227 twin here at the img_id-0
stamp, where op 261 still counts the img_id-0 failed record at 1
while op 253 stands at 2 and both twins stand at 0/1 — the img_id
denial), weigh the unfailed records with an img_id at both dims
at natural dims (op 275 — the same stamps weigh 800 there while
counting 1 here), weigh the unfailed records with an img_id at
both dims at decoded dims (op 276 — the same stamps weigh 160
there while counting 1 here), count the unfailed
img_id+decoded records (op 271 — identical figures here where the
unfailed record stands at both dims; separated jointly by the
op 227 twin here at the nat-zero stamps, where op 271 stands at 1
while op 253 falls to 1 with op 227 at 0), and count the FAILED
records with an img_id at both dims (op 227 — this count resolves
op 277 + op 227 against op 253 on EVERY stamp EXCEPT the img_id-0
stamp, pinned 1+0==1 with the adopted record, 1+1==2 with one
record failed at nat 5x5 dec 3x7 img 9, 1+0 != 2 at img_id 0 — the
partition DENIED at the img_id-0 stamp, the denial pinned: the
img_id-0 failed record counts under op 253 alone while falling
BOTH twins alike (its 24 decoded bytes weigh under op 236/op 250
while standing 0 in both twins here) — unlike batch154 op 276,
where the same record weighed 0 decoded bytes under op 231 too
and the partition held — beside op 275 + op 228 == 800 == op 230
and op 276 + op 229 == 160 == op 231 partitioning at their parents
at the same stamps — 1+0==1 at nat_w 0 and nat_h 0 (the nat-zero
charge falls on ALL THREE alike: op 227 falls to 0 and op 253
falls to 1, the partition restored — beside op 273 + op 239 ==
244 == op 248 at 244, the failed record's decoded bytes still
charging there, NO nat term) — 1+0==1 at dec_w 0 and dec_h 0 (the
dec-zero charge falls on ALL THREE alike: op 227 falls to 0 and
op 253 falls to 1 — beside op 276 + op 229 == 160 == op 231
partitioning at 160, the failed record still charging its natural
bytes under op 242/op 244 there) — 0+1==1 with idx 0 restamped
failed (idx 0 failed at both dims counts under op 227/op 253,
idx 1 behind dec_h 0 falling out of all three, beside op 275 +
op 228 == 0+800==800 == op 230 and op 276 + op 229 == 0+160==160
== op 231), and 0+1==1 in chrome), and count the adopted
img_id+both-dims records (op 253 — the adopted idx 0 counts the
same 1 here at once, pinned overlap; the nat-zero/dec-zero failed
records fall out of op 253 too, so the partition holds there; the
img_id-0 failed record counts under op 253 alone — the partition
denied) yet never how many records stand UNFAILED WITH an img_id
AT BOTH DIMS.
Pure, keyed by nothing.

Probe-verified (probe-batch155.c/.log, op 227/op 253 pins):
fresh 0/0 (op 256 at 2/1); idx0 adopted not-failed: 1 with
op 253 pinned 1, op 227 pinned 0, op 261 pinned 1, op 275 pinned
800 and op 276 pinned 160 (partition 1+0==1); idx1 failed img9
nat5x5 dec3x7: 1 still with op 227 pinned 1, op 253 pinned 2
(partition 1+1==2); failed img0 nat9x1 dec2x3: 1 still with
op 227 pinned 0, op 253 pinned 2, op 241 pinned 36, op 250
pinned 184 (partition DENIED 1+0 != 2 at img_id 0 — the denial
pinned, beside op 275 + op 228 == 800 == op 230 and op 276 +
op 229 == 160 == op 231 partitioning at their parents at the same
stamp); failed img4 nat0x5 / nat5x0: 1 still each with op 227
pinned 0, op 253 pinned 1 (partition 1+0==1 restored — the
nat-zero charge falls on ALL THREE alike, beside op 273 + op 239
== 244 == op 248 at 244); failed img4 dec0x9 / dec3x0: 1 still
each with op 227 pinned 0, op 253 pinned 1 (partition 1+0==1 —
the dec-zero charge falls on ALL THREE alike, beside op 276 +
op 229 == 160 == op 231 at 160 with op 239 at 0, the failed
record's natural bytes still charging under op 242/op 244 there,
op 275 at 800); idx0 restamp failed: 0 with ops 227/253 pinned
1/1 — idx 0 failed at both dims counts under op 227/op 253,
idx 1 behind dec_h 0 falls out of all three (partition 0+1==1
beside op 275 + op 228 == 0+800==800 and op 276 + op 229 ==
0+160==160); chrome failed img11 nat4x4 dec2x6: 0 with ops
227/253 pinned 1/1 (partition 0+1==1); OOR stamps move
nothing; dom_reset gated 0, reload restores the zero count with
op 256 back to 2. Fresh cores with the unfailedidbothcntb
titles: page 1382 / chrome 1284 (probe-batch155).
Ops 0-276 untouched. No `__hk_*` prim (#19, grep-verified: 0
matches for hokka_doc_state_op in host/js_prims.c). Wired into
multidoc-test.

Verified (Linux, base 4d06595 RED): RED pre-fix
RESULT FAIL exit 1 (7 legs); unfailedidbothcntb RESULT PASS;
multidoc-test PASS (141 RESULT PASS legs incl. core_snapshot);
prior image-family judges re-run PASS (62, incl.
unfailedidbothdecb);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (own
CARGO_TARGET_DIR=build/cargo154); page-click exit 0; form-input
ALL PASS; pointer-selection RESULT all checks passed; citations
PASS (2202 verified); regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch154 modulo duration/time).
Full regression_gate not re-run (pre-existing m2_net denial
failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch155*.log. #206 stays OPEN.
Not pushed to main.

Raw logs: raw/judges-batch155a-red.log,
raw/judges-batch155-unfailedidbothcntb.log (in multidoc log),
raw/judges-batch155-multidoc.log, raw/judges-batch155-v8.log,
raw/judges-batch155-pageclick.log, raw/judges-batch155-forminput.log,
raw/judges-batch155-pointersel.log, raw/judges-batch155-citations.log,
raw/judges-batch155-rg-help.log, raw/judges-batch155-rg-selftest.log,
raw/judges-batch155-wpt.log, raw/judges-batch155-wpt.json,
raw/judges-batch155-wpt.html, raw/cmp-batch155.py/.log,
raw/probe-batch155.c/log, raw/run-batch155.py.
raw/judges-batch155-<family>.log (62 prior-family re-runs).

## Batch 156 (#206): op 278 — unfailed img_id+natural-gated decoded bytes

Numeric op 278 on `hokka_doc_state_op` sums `dec_w*dec_h*4` over
records with `failed == 0` AND `img_id != 0` AND `nat_w != 0` AND
`nat_h != 0` — NO decoded-dims term (the decoded-charge twin of
batch-152 op 274's unfailed img_id+natural natural bytes on the
same gate; the complement twin of
`failed_id_natural_decoded_image_bytes` op 240).
Until op 278 a host auditing image adoption could weigh the
unfailed records at natural dims without an identity term (op
266 — the same stamps weigh 160 there while weighing 160 here on
the adopted record; separated structurally by the img_id term
here, and pinned apart jointly by the op 240 twin here at the
img_id-0 stamp), weigh the unfailed records with an img_id at
natural dims at natural dims (op 274 — the same stamps weigh 800
there while weighing 160 here), weigh the unfailed records with
an img_id at decoded dims (op 269 — identical figures here where
the unfailed record stands at natural dims; separated jointly
by the op 240 twin here at the nat-zero stamps, where op 269
stands at 160 in full while op 245 holds at 244 with op 240 at
0), weigh the unfailed img_id+decoded records at decoded dims
(op 273 — identical figures here on the adopted record;
separated jointly by the op 240 twin here at the nat-zero
stamps), and weigh the FAILED records with an img_id at natural
dims (op 240 — this sum resolves op 278 + op 240 against op 245
on EVERY stamp EXCEPT the nat-zero stamps, pinned 160+0==160
with the adopted record, 160+84==244 with one record failed at
nat 5x5 dec 3x7 img 9, 160+0==160 at img_id 0 — the partition
HOLDS there, NO denial: the img_id-0 failed record weighing 0
decoded bytes under op 245 too falls both sums alike (its 24
decoded bytes weigh under op 236/op 250 while standing 0 here)
— beside op 274 + op 242 == 800 == op 244 and op 275 + op 228 ==
800 == op 230 partitioning at their parents at the same stamps
— 160+0 != 244 at nat_w 0 and nat_h 0 (the nat-zero charge falls
on BOTH twins alike but NOT on the parent: op 240 falls to 0
while op 245 HOLDS at 244 — the partition DENIED at the nat-zero
stamps, the denial pinned: the nat-zero failed record weighs
its 84 decoded bytes under op 245 alone while falling BOTH
twins alike (its 84 decoded bytes weigh under op 239/op 248, NO
nat term there, while standing 0 here) — unlike batch154 op
276, where the nat-zero stamps fell both sums alike and the
partition held — beside op 274 + op 242 == 800 == op 244
partitioning at 800 at the same stamps) — 160+0==160 at dec_w 0
and dec_h 0 (NO dec term gates this sum: the failed record
behind dec_w 0 charges a zero term in ALL THREE — op 240 falls
to 0 and op 245 falls to 160 — beside op 276 + op 229 == 160 ==
op 231 at 160, the failed record still charging its natural
bytes under op 242/op 244 there, op 274 standing at 800) —
0+160==160 with idx 0 restamped failed (idx 0 failed at natural
dims weighs under op 240/op 245, idx 1 behind dec_h 0 charging a
zero term in all three, beside op 274 + op 242 == 0+900==900 ==
op 244, idx 1 still weighing there), and 0+48==48 in chrome),
and weigh the with-img_id records at decoded dims (op 245 — the
adopted idx 0 weighs the same 160 here at once, pinned overlap;
the img_id-0 and dec-zero failed records weigh a zero term
under op 245 too, so the partition holds there; the nat-zero
failed record still weighs its 84 decoded bytes under op 245
alone — the partition denied) yet never how many DECODED bytes
stand UNFAILED WITH an img_id AT NATURAL DIMS.
Pure, keyed by nothing.

Probe-verified (probe-batch156.c/.log, op 240/op 245 pins):
fresh 0/0 (op 256 at 2/1); idx0 adopted not-failed: 160 with
op 245 pinned 160, op 240 pinned 0, op 266 pinned 160, op 274
pinned 800 and op 275/276 pinned 800/160 (partition 160+0==160);
idx1 failed img9 nat5x5 dec3x7: 160 still with op 240 pinned 84,
op 245 pinned 244 (partition 160+84==244); failed img0 nat9x1
dec2x3: 160 still with op 240 pinned 0, op 245 pinned 160,
op 241 pinned 36, op 250 pinned 184 (partition HOLDS 160+0==160
at img_id 0 — NO denial, unlike batch155 op 277 there);
failed img4 nat0x5 / nat5x0: 160 still each with op 240 pinned
0, op 245 pinned 244 (partition DENIED 160+0 != 244 — the denial
pinned here, unlike batch154 op 276 at the nat-zero stamps,
beside op 274 + op 242 == 800 == op 244 partitioning at the same
stamps); failed img4 dec0x9 / dec3x0: 160 still each with
op 240 pinned 0 charging a zero term, op 245 pinned 160 (NO dec
term gates this sum — the dec-zero charge falls on ALL THREE
alike as a zero term, beside op 276 + op 229 == 160 == op 231 at
160 with op 239 at 0, the failed record's natural bytes still
charging under op 242/op 244 there, op 274 at 800); idx0 restamp
failed: 0 with ops 240/245 pinned 160/160 — idx 0 failed at
natural dims weighs under op 240/op 245, idx 1 behind dec_h 0
charging a zero term in all three (partition 0+160==160 beside
op 274 + op 242 == 0+900==900); chrome failed img11 nat4x4
dec2x6: 0 with ops 240/245 pinned 48/48 (partition 0+48==48);
OOR stamps move nothing; dom_reset gated 0, reload restores the
zero sum with op 256 back to 2. Fresh cores with the
unfailedidnatdecb titles: page 1381 / chrome 1283
(probe-batch156).
Ops 0-277 untouched. No `__hk_*` prim (#19, grep-verified: 0
matches for hokka_doc_state_op in host/js_prims.c). Wired into
multidoc-test.

Verified (Linux, base a704f25 RED): RED pre-fix
RESULT FAIL exit 1 (7 legs); unfailedidnatdecb RESULT PASS;
multidoc-test PASS (141 RESULT PASS legs incl. core_snapshot);
prior image-family judges re-run PASS (63, incl.
unfailedidbothcntb);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (own
CARGO_TARGET_DIR=build/cargo156); page-click exit 0; form-input
ALL PASS; pointer-selection RESULT all checks passed; citations
PASS (2202 verified); regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch155 modulo duration/time).
Full regression_gate not re-run (pre-existing m2_net denial
failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch156*.log. #206 stays OPEN.
Not pushed to main.

Raw logs: raw/judges-batch156a-red.log,
raw/judges-batch156-unfailedidnatdecb.log (in multidoc log),
raw/judges-batch156-multidoc.log, raw/judges-batch156-v8.log,
raw/judges-batch156-pageclick.log, raw/judges-batch156-forminput.log,
raw/judges-batch156-pointersel.log, raw/judges-batch156-citations.log,
raw/judges-batch156-rg-help.log, raw/judges-batch156-rg-selftest.log,
raw/judges-batch156-wpt.log, raw/judges-batch156-wpt.json,
raw/judges-batch156-wpt.html, raw/cmp-batch156.py/.log,
raw/probe-batch156.c/log, raw/run-batch156.py.
raw/judges-batch156-<family>.log (63 prior-family re-runs).

## Batch 157 (#206): op 279 — unfailed img_id+natural-gated count

Numeric op 279 on `hokka_doc_state_op` counts records with
`failed == 0` AND `img_id != 0` AND `nat_w != 0` AND
`nat_h != 0` — NO decoded-dims term (the count twin of
batch-152 op 274's unfailed img_id+natural natural bytes and
batch-156 op 278's unfailed img_id+natural decoded bytes on
the same gate — the gate trio op274/op278/op279 now complete;
the complement twin of `failed_id_natural_image_count` op
226 against parent `id_image_count` op 243).
Until op 279 a host auditing image adoption could weigh the
unfailed records at natural dims without an identity term
(op 266 — the same stamps weigh 160 there while counting 1
here on the adopted record; separated structurally by the
img_id term here, and pinned apart jointly by the op 226
twin here at the img_id-0 stamp), count the unfailed records
at natural dims without an identity term (op 260 — the same
stamps count 1 there while counting 1 here on the adopted
record; separated structurally by the img_id term here),
weigh the unfailed records with an img_id at natural dims at
natural dims (op 274 — the same stamps weigh 800 there while
counting 1 here), weigh the unfailed records with an img_id
at natural dims at decoded dims (op 278 — the same stamps
weigh 160 there while counting 1 here), count the unfailed
records with an img_id (op 270 — identical figures here where
the unfailed record stands at natural dims; separated
jointly by the op 226 twin here at the nat-zero stamps,
where op 270 stands at 1 in full while op 243 holds at 2 with
op 226 at 0), count the unfailed img_id+decoded records (op
271 — identical figures here where the unfailed record stands
at natural dims; separated jointly by the op 226 twin here at
the nat-zero stamps), and count the FAILED records with an
img_id at natural dims (op 226 — this count resolves op 279 +
op 226 against op 243 on EVERY stamp EXCEPT the nat-zero
stamps, pinned 1+0==1 with the adopted record, 1+1==2 with
one record failed at nat 5x5 dec 3x7 img 9, 1+0==1 at img_id
0 — the partition HOLDS there, NO denial: the img_id-0 failed
record carries no img_id, so the parent op 243 counts NOTHING
for it either (the parent falls to 1 there; its 24 decoded
bytes weigh under op 236/op 250 while standing 0 in all
three) — beside op 274 + op 242 == 800 == op 244 and op 278 +
op 240 == 160 == op 245 partitioning at their parents at the
same stamps — 1+0 != 2 at nat_w 0 and nat_h 0 (the nat-zero
charge falls on BOTH twins alike but NOT on the parent: op
226 falls to 0 while op 243 HOLDS at 2 — the partition
DENIED at the nat-zero stamps, the denial pinned: the
nat-zero failed record counts under op 243 alone while
falling BOTH twins alike (its 84 decoded bytes weigh under
op 239/op 248, NO nat term there, while standing 0 in both
twins here) — unlike batch156 op 278, whose parent op 245
weighs decoded bytes so the img_id-0/denial pattern differs
by the charge) — 1+1==2 at dec_w 0 and dec_h 0 (NO dec term
gates this count: the failed record behind dec_w 0 still
counts in BOTH twins and the parent — beside op 276 + op
229 == 160 == op 231 at 160, the failed record still
charging its natural bytes under op 242/op 244 there) —
0+2==2 with idx 0 restamped failed (idx 0 failed at natural
dims counts under op 226/op 243, idx 1 behind dec_h 0 still
counting in all three, beside op 274 + op 242 ==
0+900==900 == op 244), and 0+1==1 in chrome), and count the
with-img_id records (op 243 — the adopted idx 0 counts the
same 1 here at once, pinned overlap; the img_id-0 failed
record counts under NONE of the three, so the partition
holds there; the nat-zero failed record counts under op 243
alone — the partition denied) yet never how many RECORDS
stand UNFAILED WITH an img_id AT NATURAL DIMS.
Pure, keyed by nothing.

Probe-verified (probe-batch157.c/.log, op 226/op 243 pins):
fresh 0/0 (op 256 at 2/1); idx0 adopted not-failed: 1 with
op 243 pinned 1, op 226 pinned 0, op 260 pinned 1, op 274
pinned 800 and op 278 pinned 160 (partition 1+0==1);
idx1 failed img9 nat5x5 dec3x7: 1 still with op 226 pinned
1, op 243 pinned 2 (partition 1+1==2); failed img0 nat9x1
dec2x3: 1 still with op 226 pinned 0, op 243 pinned 1,
op 241 pinned 36, op 250 pinned 184 (partition HOLDS
1+0==1 at img_id 0 — NO denial, unlike batch155 op 277
there); failed img4 nat0x5 / nat5x0: 1 still each with op
226 pinned 0, op 243 pinned 2 (partition DENIED
1+0 != 2 — the denial pinned here); failed img4 dec0x9 /
dec3x0: 1 still each with op 226 pinned 1, op 243 pinned 2
(NO dec term gates this count — the failed record still
counts in all three, beside op 276 + op 229 == 160 ==
op 231 at 160 with op 239 at 0, the failed record's natural
bytes still charging under op 242/op 244 there, op 274 at
800); idx0 restamp failed: 0 with ops 226/243 pinned 2/2 —
idx 0 failed at natural dims counts under op 226/op 243,
idx 1 behind dec_h 0 still counting in all three (partition
0+2==2 beside op 274 + op 242 == 0+900==900); chrome failed
img11 nat4x4 dec2x6: 0 with ops 226/243 pinned 1/1
(partition 0+1==1); OOR stamps move nothing; dom_reset
gated 0, reload restores the zero count with op 256 back
to 2. Fresh cores with the unfailedidnatcnt titles: page
1380 / chrome 1282 (probe-batch157).
Ops 0-278 untouched. No `__hk_*` prim (#19, grep-verified: 0
matches for hokka_doc_state_op in host/js_prims.c). Wired into
multidoc-test.

Verified (Linux, base f28f79f RED): RED pre-fix
RESULT FAIL exit 1 (7 legs); unfailedidnatcnt RESULT PASS;
multidoc-test PASS (RESULT PASS legs incl. core_snapshot);
prior image-family judges re-run PASS (64, incl.
unfailedidnatdecb);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (deps reused from
build/cargo156; core changed, V8 deps unchanged); page-click
exit 0; form-input ALL PASS; pointer-selection RESULT all
checks passed; citations PASS; regression_gate --help
exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch156 modulo duration/time).
Full regression_gate not re-run (pre-existing m2_net denial
failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch157*.log. #206 stays OPEN.
Not pushed to main.

Raw logs: raw/judges-batch157a-red.log,
raw/judges-batch157-unfailedidnatcnt.log (in multidoc log),
raw/judges-batch157-multidoc.log, raw/judges-batch157-v8.log,
raw/judges-batch157-pageclick.log, raw/judges-batch157-forminput.log,
raw/judges-batch157-pointersel.log, raw/judges-batch157-citations.log,
raw/judges-batch157-rg-help.log, raw/judges-batch157-rg-selftest.log,
raw/judges-batch157-wpt.log, raw/judges-batch157-wpt.json,
raw/judges-batch157-wpt.html, raw/cmp-batch157.py/.log,
raw/probe-batch157.c/log, raw/run-batch157.py.
raw/judges-batch157-<family>.log (64 prior-family re-runs).

## Batch 158 (#206): op 280 — total decoded-gated natural bytes

Numeric op 280 on `hokka_doc_state_op` sums nat_w*nat_h*4 over
records with `dec_w != 0` AND `dec_h != 0` — NO failed term,
NO img_id term, NO nat-nonzero terms (the ungated twin of
batch-142 op 264's unfailed decoded-gated natural bytes and
op 235's failed twin on the same gate; the ungated parent of
ops 235/247/264; separated from the ungated parent op 249 by
the dec terms).
Until op 280 a host auditing image adoption could weigh the
unfailed records at decoded dims at natural dims without an
img_id term (op 264 — the same stamps weigh 800 there while
weighing 900 here once a failed record stands at decoded
dims), weigh the failed records at decoded dims at natural
dims (op 235 — the same stamps weigh 100 there while weighing
900 here), weigh every with-img_id record at decoded dims at
natural dims (op 247 — identical figures here wherever every
decoded-gated record carries an img_id; separated at the
img_id-0 stamp, where op 247 falls to 800 while this sum
holds at 836, its 36 natural bytes counted here alone),
weigh every record at natural dims with no gate at all
(op 249 — a record behind dec_w 0 still weighs its 100
natural bytes there while falling here), weigh every record
at both dims at natural dims (op 254 — additionally demanding
natural dims: a record at nat_w 0 charges a zero term in
both, separated structurally by the dec terms here), and
count the records at decoded dims (op 251) yet never how
many NATURAL bytes the records at decoded dims weigh with
no other term.
This sum resolves op 264 + op 235 == op 280 on EVERY stamp
(pinned 800+0==800 with the adopted record, 800+100==900
with one record failed at nat 5x5 dec 3x7 img 9, 800+36==836
at img_id 0 — the partition HOLDS there against op 247 at
800, the pinned img_id separation: the img_id-0 failed
record weighs its 36 natural bytes here and under op 235
alone while standing 0 under the img_id-gated parent —
beside op 274 + op 242 == 800 == op 244 and op 275 + op 228
== 800 == op 230 partitioning at their parents at the same
stamps — 800+0==800 at nat_w 0 and nat_h 0 (the nat-zero
charge falls on ALL THREE alike as a zero term: op 235 falls
to 0 and this sum falls to 800 while op 247 HOLDS at 800 with
the adopted record's charge — NO denial, unlike batch144
op 266 + op 237 against op 250 where the nat-zero failed
record's 84 decoded bytes weighed under the parent alone) —
800+0==800 at dec_w 0 and dec_h 0 (the dec gate drops the
failed record here and in both split twins alike — beside
op 276 + op 229 == 160 == op 231 at 160, the failed record
still charging its natural bytes under op 249/op 242/op 244
there) — 0+800==800 with idx 0 restamped failed (idx 0
failed at decoded dims still weighs here in full beside
idx 1 behind dec_h 0 dropped by the dec gate, beside op 274
+ op 242 == 0+900==900 == op 244) — and 0+64==64 in chrome
(the failed chrome record weighs here at once)).
Pure, keyed by nothing.

Probe-verified (probe-batch158.c/.log, op 235/op 247 pins):
fresh 0/0 (op 256 at 2/1); idx0 adopted not-failed: 800
with op 264 pinned 800, op 235 pinned 0, op 247 pinned 800
(partition 800+0==800); idx1 failed img9 nat5x5 dec3x7:
900 with op 264 pinned 800, op 235 pinned 100, op 247
pinned 900 (partition 800+100==900); failed img0 nat9x1
dec2x3: 836 with op 264 pinned 800, op 235 pinned 36,
op 247 pinned 800 (partition HOLDS 800+36==836 against
op 247 at 800 — the pinned img_id separation); failed img4
nat0x5 / nat5x0: 800 still each with op 235 pinned 0,
op 247 pinned 800 (zero natural terms, NO denial);
failed img4 dec0x9 / dec3x0: 800 still each with op 235
pinned 0, op 247 pinned 800 (the dec gate drops the failed
record here — beside op 249 at 900 where it still weighs
its 100 natural bytes ungated); idx0 restamp failed: 800
still with ops 264/235 pinned 0/800 — the failed toggle
moves nothing here (partition 0+800==800; idx 1 behind
dec_h 0 still falling here by the dec gate, beside op 274
+ op 242 == 0+900==900); chrome failed img11 nat4x4
dec2x6: 64 with ops 235/247 pinned 64/64, op 264 pinned 0
(partition 0+64==64); OOR stamps move nothing; dom_reset
gated 0, reload restores the zero sum with op 256 back to 2
and chrome still weighing its failed record's 64 here.
Fresh cores with the totaldecnatb titles: page 1376 /
chrome 1278 (probe-batch158).
Ops 0-279 untouched. No `__hk_*` prim (#19, grep-verified: 0
matches for hokka_doc_state_op in host/js_prims.c). Wired into
multidoc-test.
Judge correction folded into this commit: four tail legs
(full-figure zero assumption carried from op 279) now pin
the true standing figures (page 800 / chrome 64; reset
page 0 / chrome 64; reload page 0 / chrome 64).

Verified (Linux, base 68e8087 RED): RED pre-fix
RESULT FAIL exit 1 (9 legs); totaldecnatb RESULT PASS;
multidoc-test PASS (143 RESULT PASS legs incl.
core_snapshot, 0 FAIL); prior image-family judges re-run
PASS (66, incl. unfailedidnatcnt + unfaileddecnatb);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (deps reused from
build/cargo127; core changed, V8 deps unchanged);
page-click exit 0; form-input ALL PASS; pointer-selection
RESULT all checks passed; citations PASS (2216 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch157 modulo duration/time).
Full regression_gate not re-run (pre-existing m2_net denial
failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch158*.log. #206 stays OPEN.
Not pushed to main.

Raw logs: raw/judges-batch158a-red.log,
raw/judges-batch158-totaldecnatb.log (in multidoc log),
raw/judges-batch158-multidoc.log, raw/judges-batch158-v8.log,
raw/judges-batch158-pageclick.log, raw/judges-batch158-forminput.log,
raw/judges-batch158-pointersel.log, raw/judges-batch158-citations.log,
raw/judges-batch158-rg-help.log, raw/judges-batch158-rg-selftest.log,
raw/judges-batch158-wpt.log, raw/judges-batch158-wpt.json,
raw/judges-batch158-wpt.html, raw/cmp-batch158.py/.log,
raw/probe-batch158.c/log, raw/run-batch158.py.
raw/judges-batch158-<family>.log (66 prior-family re-runs).

## Batch 159 (#206): op 281 — total decoded-gated decoded bytes

Numeric op 281 on `hokka_doc_state_op` sums dec_w*dec_h*4 over
records with `dec_w != 0` AND `dec_h != 0` — NO failed term,
NO img_id term, NO nat-nonzero terms (the ungated twin of
batch-143 op 265's unfailed decoded-gated decoded bytes and
op 236's failed twin on the same gate; the ungated parent of
ops 236/248/265; the decoded-charge twin of batch-158 op 280
on the same gate; separated from the ungated parent op 250 by
the dec terms).
Until op 281 a host auditing image adoption could weigh the
unfailed records at decoded dims at decoded dims (op 265 —
the same stamps weigh 160 there while weighing 244 here once
a failed record stands at decoded dims), weigh the failed
records at decoded dims at decoded dims (op 236 — the same
stamps weigh 84 there while weighing 244 here), weigh every
with-img_id record at decoded dims at decoded dims (op 248 —
identical figures here wherever every decoded-gated record
carries an img_id; separated at the img_id-0 stamp, where
op 248 falls to 160 while this sum holds at 184, its 24
decoded bytes counted here alone), weigh every record at
decoded dims with no gate at all (op 250 — a record behind
dec_w 0 charges a zero decoded term there while falling
here), weigh every record at both dims at decoded dims
(op 255 — additionally demanding natural dims: a record at
nat_w 0 falls there while weighing here), weigh the records
at decoded dims at natural dims ungated (op 280 — the
natural-charge twin on this gate: the same stamps weigh 800
there while weighing 160 here), and count the records at
decoded dims (op 251) yet never how many DECODED bytes the
records at decoded dims weigh with no other term.
This sum resolves op 265 + op 236 == op 281 on EVERY stamp
(pinned 160+0==160 with the adopted record, 160+84==244
with one record failed at nat 5x5 dec 3x7 img 9,
160+24==184 at img_id 0 — the partition HOLDS there against
op 248 at 160, the pinned img_id separation: the img_id-0
failed record weighs its 24 decoded bytes here and under
op 236 alone while standing 0 under the img_id-gated parent
— beside op 274 + op 242 == 800 == op 244 and
op 280 == op 264 + op 235 == 800 == op 247 partitioning at
their parents at the same stamps — 160+84==244 at nat_w 0
and nat_h 0 (NO nat term gates this sum: the nat-zero failed
record weighs its 84 decoded bytes here in full beside
op 280 falling to 800 on its zero natural term — the nat
separation) — 160+0==160 at dec_w 0 and dec_h 0 (the dec
gate drops the failed record here and in both split twins
alike — beside op 280 at 800 with idx 0 alone weighing
there) — 0+160==160 with idx 0 restamped failed (idx 0
failed at decoded dims still weighs here in full beside
idx 1 behind dec_h 0 dropped by the dec gate) — and
0+48==48 in chrome (the failed chrome record weighs here
at once)).
Pure, keyed by nothing.

Probe-verified (probe-batch159.c/.log, op 265/op 236/op 248
pins): fresh 0/0 (op 256 at 2/1); idx0 adopted not-failed:
160 with op 265 pinned 160, op 236 pinned 0, op 248 pinned
160 (partition 160+0==160, op 280 pinned 800); idx1 failed
img9 nat5x5 dec3x7: 244 with op 265 pinned 160, op 236
pinned 84, op 248 pinned 244 (partition 160+84==244,
op 280 pinned 900); failed img0 nat9x1 dec2x3: 184 with
op 236 pinned 24, op 248 pinned 160 (partition HOLDS
160+24==184 against op 248 at 160 — the pinned img_id
separation, op 280 pinned 836); failed img4 nat0x5 /
nat5x0: 244 still each in full with op 236 pinned 84,
op 248 pinned 244 (NO nat term — the nat separation beside
op 280 falling to 800); failed img4 dec0x9 / dec3x0: 160
still each with op 236 pinned 0 (the dec gate drops the
failed record here — op 280 pinned 800 there); idx0
restamp failed: 160 still with ops 265/236 pinned 0/160 —
the failed toggle moves nothing here (partition 0+160==160;
idx 1 behind dec_h 0 still falling here by the dec gate,
op 280 pinned 800); chrome failed img11 nat4x4 dec2x6: 48
with ops 236/248 pinned 48/48, op 265 pinned 0 (partition
0+48==48, op 280 pinned 64); OOR stamps move nothing;
dom_reset gated 0, reload restores the zero sum with
op 256 back to 2 and chrome still weighing its failed
record's 48 here.
Fresh cores with the totaldecdecb titles: page 1376 /
chrome 1278 (probe-batch159).
Ops 0-280 untouched. No `__hk_*` prim (#19, grep-verified: 0
matches for hokka_doc_state_op in host/js_prims.c). Wired into
multidoc-test (RED judge 071a425).

Verified (Linux, base 071a425 RED): RED pre-fix
RESULT FAIL exit 1 (13 legs, judges-batch159a-red.log);
totaldecdecb RESULT PASS;
multidoc-test PASS (144 RESULT PASS legs incl.
core_snapshot, 0 FAIL); prior image-family judges re-run
PASS (67, incl. totaldecnatb + unfailedidnatcnt);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (deps reused from
build/cargo127; core changed, V8 deps unchanged);
page-click exit 0; form-input ALL PASS; pointer-selection
RESULT: all checks passed; citations PASS (2223 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch158 modulo duration/time).
Full regression_gate not re-run (pre-existing m2_net denial
failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch159*.log. #206 stays OPEN.
Not pushed to main.

Raw logs: raw/judges-batch159a-red.log,
raw/judges-batch159-totaldecdecb.log (in multidoc log),
raw/judges-batch159-multidoc.log, raw/judges-batch159-v8.log,
raw/judges-batch159-pageclick.log, raw/judges-batch159-forminput.log,
raw/judges-batch159-pointersel.log, raw/judges-batch159-citations.log,
raw/judges-batch159-rg-help.log, raw/judges-batch159-rg-selftest.log,
raw/judges-batch159-wpt.log, raw/judges-batch159-wpt.json,
raw/judges-batch159-wpt.html, raw/cmp-batch159.py/.log,
raw/probe-batch159.c/log, raw/run-batch159.py,
raw/impl-batch159.py, raw/gh-comment159.py.
raw/judges-batch159-<family>.log (67 prior-family re-runs).

## Batch 160 (#206): op 282 — total natural-gated natural bytes

Numeric op 282 on `hokka_doc_state_op` sums nat_w*nat_h*4 over
records with `nat_w != 0` AND `nat_h != 0` — NO failed term,
NO img_id term, NO dec-nonzero terms (the ungated twin of
op 267's unfailed natural-gated natural bytes and op 241's
failed twin on the same gate; the ungated parent of
ops 241/249/267; the gate-swap twin of batch-158 op 280 and
the natural-gated twin of batch-159 op 281).
Until op 282 a host auditing image adoption could weigh the
unfailed records at natural dims at natural dims (op 267 —
the same stamps weigh 800 there while weighing 900 here once
a failed record stands at natural dims), weigh the failed
records at natural dims at natural dims (op 241 — the same
stamps weigh 100 there while weighing 900 here), weigh every
with-img_id record at natural dims at natural dims (op 242 —
identical figures here wherever every natural-gated record
carries an img_id; separated at the img_id-0 stamp, where
op 242 falls to 800 while this sum holds at 836, its 36
natural bytes counted here alone), weigh every record at
natural dims with no gate at all (op 249 — a record behind
nat_w 0 charges a zero natural term there while falling
here), weigh every record at both dims at natural dims
(op 254 — additionally demanding decoded dims: a record at
dec_w 0 falls there while weighing here), weigh the records
at decoded dims at natural dims ungated (op 280 — the
decoded-gated twin: the same stamps weigh 800 there while
weighing 900 here at dec-zero), and count the records at
natural dims (op 252) yet never how many NATURAL bytes the
records at natural dims weigh with no other term.
This sum resolves op 267 + op 241 == op 282 on EVERY stamp
(pinned 800+0==800 with the adopted record, 800+100==900
with one record failed at nat 5x5 dec 3x7 img 9,
800+36==836 at img_id 0 — the partition HOLDS there against
op 242 at 800, the pinned img_id separation: the img_id-0
failed record weighs its 36 natural bytes here and under
op 241 alone while standing 0 under the img_id-gated twin
— beside op 274 + op 242 == 800 == op 244 and
op 280 == op 264 + op 235 == 836 == op 249 partitioning at
their parents at the same stamps — 800+0==800 at nat_w 0
and nat_h 0 (the nat gate drops the nat-zero failed record
here and in both split twins alike, beside op 281 holding
at 244 with its 84 decoded bytes — the nat separation,
inverse of batch159) — 800+100==900 at dec_w 0 and dec_h 0
(NO dec term gates this sum: the dec-zero failed record
weighs its 100 natural bytes here in full beside op 280
falling to 800 on its dec gate and op 281 falling to 160 on
its dec gate — the dec separation, inverse of batch159) —
0+900==900 with idx 0 restamped failed (idx 0 failed at
natural dims still weighs here in full beside idx 1 behind
dec_h 0 still counted here by the nat gate) — and 0+64==64
in chrome (the failed chrome record weighs here at once)).
Pure, keyed by nothing.

Probe-verified (probe-batch160.c/.log, op 267/op 241/op 249
pins): fresh 0/0 (op 256 at 2/1); idx0 adopted not-failed:
800 with op 267 pinned 800, op 241 pinned 0, op 249 pinned
800 (partition 800+0==800, op 280 pinned 800, op 281 pinned
160); idx1 failed img9 nat5x5 dec3x7: 900 with op 267
pinned 800, op 241 pinned 100, op 249 pinned 900 (partition
800+100==900, op 280 pinned 900, op 281 pinned 244); failed
img0 nat9x1 dec2x3: 836 with op 241 pinned 36, op 242
pinned 800 (partition HOLDS 800+36==836 against op 242 at
800 — the pinned img_id separation, op 281 pinned 184,
op 280 pinned 836); failed img4 nat0x5 / nat5x0: 800 still
each with op 241 pinned 0, op 242 pinned 800 (the nat gate
drops the failed record — the nat separation beside op 281
holding at 244); failed img4 dec0x9 / dec3x0: 900 still
each in full with op 241 pinned 100 (NO dec term — the dec
separation beside op 280 falling to 800 and op 281 falling
to 160); idx0 restamp failed: 900 still with ops 267/241
pinned 0/900 — the failed toggle moves nothing here
(partition 0+900==900; idx 1 behind dec_h 0 still counted
here by the nat gate, op 280 pinned 800, op 281 pinned
160); chrome failed img11 nat4x4 dec2x6: 64 with ops
241/249 pinned 64/64, op 267 pinned 0 (partition 0+64==64,
op 281 pinned 48, op 280 pinned 64); OOR stamps move
nothing; dom_reset gated 0, reload restores the zero sum
with op 256 back to 2 and chrome still weighing its failed
record's 64 here.
Fresh cores with the totalnatnatb titles: page 1376 /
chrome 1278 (probe-batch160).
Ops 0-281 untouched. No `__hk_*` prim (#19, grep-verified: 0
matches for hokka_doc_state_op in host/js_prims.c). Wired into
multidoc-test (RED judge 0eac102).

Verified (Linux, base 0eac102 RED): RED pre-fix
RESULT FAIL exit 1 (13 legs, judges-batch160a-red.log);
totalnatnatb RESULT PASS;
multidoc-test PASS (145 RESULT PASS legs incl.
core_snapshot, 0 FAIL); prior image-family judges re-run
PASS (68, incl. totaldecdecb + totaldecnatb +
unfailedidnatcnt);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (deps reused from
build/cargo127; core changed, V8 deps unchanged);
page-click exit 0; form-input ALL PASS; pointer-selection
RESULT: all checks passed; citations PASS (2230 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch159 modulo duration/time).
Full regression_gate not re-run (pre-existing m2_net denial
failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch160*.log. #206 stays OPEN.
Not pushed to main.

Raw logs: raw/judges-batch160a-red.log,
raw/judges-batch160-totalnatnatb.log (in multidoc log),
raw/judges-batch160-multidoc.log, raw/judges-batch160-v8.log,
raw/judges-batch160-pageclick.log, raw/judges-batch160-forminput.log,
raw/judges-batch160-pointersel.log, raw/judges-batch160-citations.log,
raw/judges-batch160-rg-help.log, raw/judges-batch160-rg-selftest.log,
raw/judges-batch160-wpt.log, raw/judges-batch160-wpt.json,
raw/judges-batch160-wpt.html, raw/cmp-batch160.py/.log,
raw/probe-batch160.c/log, raw/run-batch160.py,
raw/impl-batch160.py, raw/gh-comment160.py.
raw/judges-batch160-<family>.log (68 prior-family re-runs).

## Batch 161 (#206): op 283 — total natural-gated decoded bytes

Numeric op 283 on `hokka_doc_state_op` sums dec_w*dec_h*4 over
records with `nat_w != 0` AND `nat_h != 0` — NO failed term,
NO img_id term, NO dec-nonzero terms (the ungated twin of
op 266's unfailed natural-gated decoded bytes and op 237's
failed twin on the same gate; the ungated parent of
ops 237/250/266; the decoded-charge twin of batch-160 op 282
and the gate-swap twin of batch-159 op 281).
Until op 283 a host auditing image adoption could weigh the
unfailed records at natural dims at decoded dims (op 266 —
the same stamps weigh 160 there while weighing 244 here once
a failed record stands at natural dims), weigh the failed
records at natural dims at decoded dims (op 237 — the same
stamps weigh 84 there while weighing 244 here), weigh every
with-img_id record at natural dims at decoded dims (op 240 —
identical figures here wherever every natural-gated record
carries an img_id; separated at the img_id-0 stamp, where
op 240 falls to 160 while this sum holds at 184, its 24
decoded bytes counted here alone), weigh every record at
decoded dims with no gate at all (op 250 — a record behind
nat_w 0 still weighs its 84 decoded bytes there while
falling here), weigh every record at both dims at decoded
dims (op 255 — additionally demanding decoded dims: a
record at dec_w 0 falls there at a zero charge while
standing under the nat gate here), weigh the records at
natural dims at natural dims ungated (op 282 — the
natural-charge twin: the same stamps weigh 800 there while
weighing 160 here), and count the records at natural dims
(op 252) yet never how many DECODED bytes the records at
natural dims weigh with no other term.
This sum resolves op 266 + op 237 == op 283 on EVERY stamp
(pinned 160+0==160 with the adopted record, 160+84==244
with one record failed at nat 5x5 dec 3x7 img 9,
160+24==184 at img_id 0 — the partition HOLDS there against
op 240 at 160, the pinned img_id separation: the img_id-0
failed record weighs its 24 decoded bytes here and under
op 237 alone while standing 0 under the img_id-gated twin
— beside op 274 + op 242 == 800 == op 244 and
op 280 == op 264 + op 235 == 836 == op 249 partitioning at
their parents at the same stamps — 160+0==160 at nat_w 0
and nat_h 0 (the nat gate drops the nat-zero failed record
here and in both split twins alike, beside op 281 holding
at 244 with its 84 decoded bytes — the nat separation,
inverse of batch160) — 160+0==160 at dec_w 0 and dec_h 0
(NO dec-nonzero term gates this sum: the dec-zero failed
record stands under the nat gate here at a zero decoded
charge beside op 280 falling to 800 on its dec gate and
op 281 falling to 160 on its dec gate and op 282 holding
at 900 — the dec separation, inverse of batch160) —
0+160==160 with idx 0 restamped failed (idx 0 failed at
natural dims still weighs here in full beside idx 1 behind
dec_h 0 still standing under the nat gate here at a zero
decoded charge) — and 0+48==48 in chrome (the failed chrome
record weighs here at once at its 48 decoded bytes)).
Pure, keyed by nothing.

Probe-verified (probe-batch161.c/.log, op 266/op 237/op 250
pins): fresh 0/0 (op 256 at 2/1); idx0 adopted not-failed:
160 with op 266 pinned 160, op 237 pinned 0, op 250 pinned
160 (partition 160+0==160, op 282 pinned 800, op 281 pinned
160); idx1 failed img9 nat5x5 dec3x7: 244 with op 266
pinned 160, op 237 pinned 84, op 250 pinned 244 (partition
160+84==244, op 282 pinned 900, op 281 pinned 244); failed
img0 nat9x1 dec2x3: 184 with op 237 pinned 24, op 240
pinned 160 (partition HOLDS 160+24==184 against op 240 at
160 — the pinned img_id separation, op 281 pinned 184,
op 282 pinned 836); failed img4 nat0x5 / nat5x0: 160 still
each with op 237 pinned 0, op 240 pinned 160 (the nat gate
drops the failed record — the nat separation beside op 281
holding at 244); failed img4 dec0x9 / dec3x0: 160 still
each (the dec-zero failed record stands under the nat gate
here at a zero decoded charge — the dec separation beside
op 280 falling to 800 and op 281 falling to 160 and op 282
holding at 900, inverse of batch160); idx0 restamp failed:
160 still with ops 266/237 pinned 0/160 — the failed toggle
moves nothing here (partition 0+160==160; idx 1 behind
dec_h 0 still standing under the nat gate here at a zero
decoded charge, op 280 pinned 800, op 281 pinned 160,
op 282 pinned 900); chrome failed img11 nat4x4 dec2x6: 48
with ops 237/250 pinned 48/48, op 266 pinned 0 (partition
0+48==48, op 281 pinned 48, op 282 pinned 64, op 280 pinned
64); OOR stamps move nothing; dom_reset gated 0, reload
restores the zero sum with op 256 back to 2 and chrome
still weighing its failed record's 48 here.
Fresh cores with the totalnatdecb titles: page 1376 /
chrome 1278 (probe-batch161).
Ops 0-282 untouched. No `__hk_*` prim (#19, grep-verified: 0
matches for hokka_doc_state_op in host/js_prims.c). Wired into
multidoc-test (RED judge 33a4fd7).

Verified (Linux, base 33a4fd7 RED): RED pre-fix
RESULT FAIL exit 1 (13 legs, judges-batch161a-red.log);
totalnatdecb RESULT PASS;
multidoc-test PASS (146 RESULT PASS legs incl.
core_snapshot, 0 FAIL); prior image-family judges re-run
PASS (69, incl. totalnatnatb + totaldecdecb + totaldecnatb +
unfailedidnatcnt);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (deps reused from
build/cargo127; core changed, V8 deps unchanged);
page-click exit 0; form-input ALL PASS; pointer-selection
RESULT: all checks passed; citations PASS (2237 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch160 modulo duration/time).
Full regression_gate not re-run (pre-existing m2_net denial
failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch161*.log. #206 stays OPEN.
Not pushed to main.

Raw logs: raw/judges-batch161a-red.log,
raw/judges-batch161-totalnatdecb.log (in multidoc log),
raw/judges-batch161-multidoc.log, raw/judges-batch161-v8.log,
raw/judges-batch161-pageclick.log, raw/judges-batch161-forminput.log,
raw/judges-batch161-pointersel.log, raw/judges-batch161-citations.log,
raw/judges-batch161-rg-help.log, raw/judges-batch161-rg-selftest.log,
raw/judges-batch161-wpt.log, raw/judges-batch161-wpt.json,
raw/judges-batch161-wpt.html, raw/cmp-batch161.py/.log,
raw/probe-batch161.c/log, raw/run-batch161.py,
raw/impl-batch161.py, raw/gh-comment161.py.
raw/judges-batch161-<family>.log (69 prior-family re-runs).

## Batch 162 (#206): op 284 — total image count

Numeric op 284 on `hokka_doc_state_op` counts every record
in `images` — NO failed term, NO img_id term, NO nat terms,
NO dec terms (the ungated twin of op 256's unfailed count
and op 211's failed count; the ungated parent of
ops 211/243/256; the count twin of batch-158 op 249).
Until op 284 a host auditing image adoption could count the
unfailed records (op 256 — the same stamps count 1 there
while counting 2 here once a failed record stands), count
the failed records (op 211 — the same stamps count 1 there
while counting 2 here), count every with-img_id record
(op 243 — identical figures here wherever every record
carries an img_id; separated at the img_id-0 stamp, where
op 243 falls to 1 while this count holds at 2, the img_id-0
record counted here alone), count the records at decoded
dims (op 251 — a record behind dec_w 0 falls there while
counting here), count the records at natural dims (op 252
— a record behind nat_w 0 falls there while counting
here), count the records at both dims (op 253 —
additionally demanding both dims: a record at either zero
falls there while counting here), weigh every record at
natural dims with no gate at all (op 249 — the same stamps
weigh 900 there while counting 2 here), and read the raw
record length (op 5 — the same figures here on every
stamp, separated structurally by the aggregate-read gate
here against the raw len there) yet never how many RECORDS
stand in the document with no other term inside the gated
family.
This count resolves op 256 + op 211 == op 284 == op 5 on
EVERY stamp (pinned 2+0==2 on a fresh load, 2+0==2 with the
adopted record, 1+1==2 with one record failed at nat 5x5
dec 3x7 img 9, 1+1==2 at img_id 0 — the partition HOLDS
there against op 243 at 1, the pinned img_id separation:
the img_id-0 failed record counts here and under op 211
alone while standing 0 under the img_id-gated parent —
beside op 274 + op 242 == 800 == op 244 and
op 280 == op 264 + op 235 == 836 == op 249 partitioning at
their parents at the same stamps — 1+1==2 at nat_w 0 and
nat_h 0 (NO nat term gates this count: the nat-zero failed
record still counts here beside op 252 falling to 1 on its
nat gate — the nat separation, inverse of batch161) —
1+1==2 at dec_w 0 and dec_h 0 (NO dec term gates this
count: the dec-zero failed record still counts here beside
op 251 falling to 1 on its dec gate — the dec separation,
inverse of batch161) — 0+2==2 with idx 0 restamped failed
(idx 0 failed still counts here in full beside idx 1
behind dec_h 0 still counted here) — and 0+1==1 in chrome
(the failed chrome record counts here at once)). Pure,
keyed by nothing; pinned equality with the raw length
op 5 on every stamp.

Probe-verified (probe-batch162.c/.log, op 211/op 256/op 5
pins): fresh 2/1 (op 256 at 2/1); idx0 adopted not-failed:
2 with op 256 pinned 2, op 211 pinned 0, op 5 pinned 2
(partition 2+0==2==op 5, op 249 pinned 800, op 253 pinned
1); idx1 failed img9 nat5x5 dec3x7: 2 with op 256 pinned
1, op 211 pinned 1, op 5 pinned 2 (partition 1+1==2==op 5,
op 249 pinned 900, op 253 pinned 2); failed img0 nat9x1
dec2x3: 2 with op 211 pinned 1, op 243 pinned 1
(partition HOLDS 1+1==2==op 5 against op 243 at 1 — the
pinned img_id separation, op 249 pinned 836); failed img4
nat0x5 / nat5x0: 2 still each with op 252 pinned 1 (NO nat
term gates this count — the nat separation beside op 281
at 244); failed img4 dec0x9 / dec3x0: 2 still each with
op 251 pinned 1 (NO dec term gates this count — the dec
separation beside op 280 at 800 and op 281 at 160 and
op 283 at 160, inverse of batch161); idx0 restamp failed:
2 still with ops 256/211 pinned 0/2 — the failed toggle
moves nothing here (partition 0+2==2==op 5; idx 1 behind
dec_h 0 still counted here, op 280 pinned 800, op 281
pinned 160, op 282 pinned 900, op 283 pinned 160); chrome
failed img11 nat4x4 dec2x6: 1 with ops 211/5 pinned 1/1,
op 256 pinned 0 (partition 0+1==1, op 249 pinned 64,
op 253 pinned 1, op 251 pinned 1); OOR stamps move
nothing; dom_reset gated 0, reload restores the count 2
with op 256 back to 2 and chrome still counting its
failed record's 1 here.
Fresh cores with the totalimgcntb titles: page 1376 /
chrome 1278 (probe-batch162).
Ops 0-283 untouched. No `__hk_*` prim (#19, grep-verified: 0
matches for hokka_doc_state_op in host/js_prims.c). Wired into
multidoc-test (RED judge 39590b9).

Verified (Linux, base 39590b9 RED): RED pre-fix
RESULT FAIL exit 1 (16 legs, judges-batch162a-red.log);
totalimgcntb RESULT PASS;
multidoc-test PASS (147 RESULT PASS legs incl.
core_snapshot, 0 FAIL); prior image-family judges re-run
PASS (70, incl. totalnatdecb + totalnatnatb +
totaldecdecb + totaldecnatb + unfailedidnatcnt);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (deps reused from
build/cargo127; core changed, V8 deps unchanged);
page-click exit 0; form-input ALL PASS; pointer-selection
RESULT: all checks passed; citations PASS (2244 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch161 modulo duration/time).
Full regression_gate not re-run (pre-existing m2_net denial
failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch162*.log. #206 stays OPEN.
Not pushed to main.

Raw logs: raw/judges-batch162a-red.log,
raw/judges-batch162-totalimgcntb.log (in multidoc log),
raw/judges-batch162-multidoc.log, raw/judges-batch162-v8.log,
raw/judges-batch162-pageclick.log, raw/judges-batch162-forminput.log,
raw/judges-batch162-pointersel.log, raw/judges-batch162-citations.log,
raw/judges-batch162-rg-help.log, raw/judges-batch162-rg-selftest.log,
raw/judges-batch162-wpt.log, raw/judges-batch162-wpt.json,
raw/judges-batch162-wpt.html, raw/cmp-batch162.py/.log,
raw/probe-batch162.c/log, raw/run-batch162.py,
raw/impl-batch162.py, raw/gh-comment162.py.
raw/judges-batch162-<family>.log (70 prior-family re-runs).

## Batch 163 (#206): op 285 — id+natural image count

Numeric op 285 on `hokka_doc_state_op` counts records with
`img_id != 0` AND `nat_w != 0` AND `nat_h != 0` — NO failed
term, NO dec terms (the ungated twin of op 279's unfailed
count and op 226's failed count; the ungated parent of
ops 226/279; the natural-count twin of op 243).
Until op 285 a host auditing image adoption could count the
unfailed records with an img_id at natural dims (op 279 —
the same stamps count 1 there while counting 2 here once a
failed record stands), count the FAILED records with an
img_id at natural dims (op 226 — the same stamps count 1
there while counting 2 here), count every with-img_id
record (op 243 — a record behind nat_w 0 still counts there
at 2 while falling here), count the records at natural dims
with no identity term (op 252 — the img_id-0 failed record
still counts there at 2 while falling here), weigh the
with-img_id records at natural dims (op 244 — the same
stamps weigh 800 there while counting 1 here), and count the
unfailed records at natural dims (op 260 — the same stamps
count 1 there while counting 2 here) yet never how many
RECORDS stand WITH an img_id AT NATURAL DIMS with no
failed term.
This count resolves op 279 + op 226 == op 285 on EVERY stamp
(pinned 0+0==0 on a fresh load, 1+0==1 with the adopted
record, 1+1==2 with one record failed at nat 5x5 dec 3x7
img 9, 1+0==1 at img_id 0 — the partition HOLDS there
against op 252 at 2, the pinned img_id separation: the
img_id-0 failed record is invisible here and in both split
twins alike while still counting under op 252 — beside
op 274 + op 242 == 800 == op 244 partitioning at its parent
at the same stamps — 1+0==1 at nat_w 0 and nat_h 0 (the
nat gate drops the nat-zero failed record here and in both
split twins alike, beside op 243 holding at 2 — the nat
separation: the parent counts it alone) — 1+1==2 at dec_w 0
and dec_h 0 (NO dec term gates this count: the dec-zero
failed record still counts here beside op 246 falling to 1
on its dec gate — the dec separation) — 0+2==2 with idx 0
restamped failed (idx 0 failed still counts here in full
beside idx 1 behind dec_h 0 still counted here) — and
0+1==1 in chrome (the failed chrome record counts here at
once)). Pure, keyed by nothing.

Probe-verified (probe-batch163.c/.log, op 226/op 279 pins):
fresh 0/0 (op 279 at 0/0); idx0 adopted not-failed: 1 with
op 279 pinned 1, op 226 pinned 0, op 243 pinned 1
(partition 1+0==1, op 252 pinned 1, op 244 pinned 800);
idx1 failed img9 nat5x5 dec3x7: 2 with op 279 pinned 1,
op 226 pinned 1, op 243 pinned 2 (partition 1+1==2,
op 244 pinned 900); failed img0 nat9x1 dec2x3: 1 with
op 226 pinned 0, op 243 pinned 1, op 252 pinned 2
(partition HOLDS 1+0==1 against op 252 at 2 — the pinned
img_id separation); failed img4 nat0x5/nat5x0: 1 still
each with op 226 pinned 0, op 243 pinned 2 (the nat gate
drops the failed record here and in both twins — the nat
separation beside the parent holding at 2); failed img4
dec0x9/dec3x0: 2 still each with op 226 pinned 1, op 246
pinned 1 (NO dec term gates this count — the dec
separation); idx0 restamp failed: 2 still with ops
279/226 pinned 0/2 — the failed toggle moves nothing here
(partition 0+2==2); chrome failed img11 nat4x4 dec2x6: 1
with ops 226/243 pinned 1/1, op 279 pinned 0 (partition
0+1==1); OOR stamps move nothing; dom_reset gated 0,
reload restores the zero count with op 279 back to 0 and
chrome still counting its failed record's 1 here.
Fresh cores with the idnatcntb titles: page 1373 /
chrome 1275 (probe-batch163).
Ops 0-284 untouched. No `__hk_*` prim (#19, grep-verified: 0
matches for hokka_doc_state_op in host/js_prims.c). Wired into
multidoc-test (RED judge 59f1170).

Verified (Linux, base 59f1170 RED): RED pre-fix
RESULT FAIL exit 1 (13 legs, judges-batch163a-red.log);
idnatcntb RESULT PASS;
multidoc-test PASS (148 RESULT PASS legs incl.
core_snapshot, 0 FAIL); prior image-family judges re-run
PASS (71, incl. totalimgcntb + totalnatdecb + totalnatnatb +
totaldecdecb + totaldecnatb + unfailedidnatcnt);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (deps reused from
build/cargo127; core changed, V8 deps unchanged);
page-click exit 0; form-input ALL PASS; pointer-selection
RESULT: all checks passed; citations PASS (2251 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch162 modulo duration/time).
Full regression_gate not re-run (pre-existing m2_net denial
failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch163*.log. #206 stays OPEN.
Not pushed to main.

Raw logs: raw/judges-batch163a-red.log,
raw/judges-batch163-idnatcntb.log (in multidoc log),
raw/judges-batch163-multidoc.log, raw/judges-batch163-v8.log,
raw/judges-batch163-pageclick.log, raw/judges-batch163-forminput.log,
raw/judges-batch163-pointersel.log, raw/judges-batch163-citations.log,
raw/judges-batch163-rg-help.log, raw/judges-batch163-rg-selftest.log,
raw/judges-batch163-wpt.log, raw/judges-batch163-wpt.json,
raw/judges-batch163-wpt.html, raw/cmp-batch163.py/.log,
raw/probe-batch163.c/log, raw/run-batch163.py,
raw/impl-batch163.py, raw/gh-comment163.py.
raw/judges-batch163-<family>.log (71 prior-family re-runs).

## Batch 164 (#206): op 286 — id+natural decoded bytes

Numeric op 286 on `hokka_doc_state_op` sums `dec_w*dec_h*4`
over records with `img_id != 0` AND `nat_w != 0` AND
`nat_h != 0` — NO failed term, NO dec-nonzero terms (the
ungated twin of op 278's unfailed sum and op 240's failed
sum; the ungated parent of ops 240/278; the decoded-charge
twin of op 244).
Until op 286 a host auditing image adoption could weigh the
unfailed records with an img_id at natural dims by their
decoded pixels (op 278 — the same stamps weigh 160 there
while weighing 244 here once a failed record stands), weigh
the FAILED records with an img_id at natural dims by their
decoded pixels (op 240 — the same stamps weigh 84 there
while weighing 244 here), weigh every with-img_id record by
its decoded pixels (op 245 — a record behind nat_w 0 still
weighs there at 244 while falling here), weigh the records
at natural dims by their decoded pixels with no identity
term (op 283 — the img_id-0 failed record still weighs
there at 184 while falling here), weigh the with-img_id
records at natural dims by their natural pixels (op 244 —
the same stamps weigh 800 there while weighing 160 here),
and weigh the unfailed records at natural dims by their
decoded pixels (op 266 — the same stamps weigh 160 there
while weighing 244 here) yet never how many DECODED BYTES
stand WITH an img_id AT NATURAL DIMS with no failed term.
This sum resolves op 278 + op 240 == op 286 on EVERY stamp
(pinned 0+0==0 on a fresh load, 160+0==160 with the adopted
record, 160+84==244 with one record failed at nat 5x5 dec
3x7 img 9, 160+0==160 at img_id 0 — the partition HOLDS
there against op 283 at 184, the pinned img_id separation:
the img_id-0 failed record is invisible here and in both
split twins alike while still weighing under op 283 —
beside op 274 + op 242 == 800 == op 244 partitioning at its
parent at the same stamps — 160+0==160 at nat_w 0 and
nat_h 0 (the nat gate drops the nat-zero failed record
here and in both split twins alike, beside op 245 holding
at 244 — the nat separation: the parent weighs it alone) —
160+0==160 at dec_w 0 and dec_h 0 (NO dec term gates this
sum: the dec-zero failed record charges a zero term here
beside op 244 holding at 900 — the dec separation) —
0+160==160 with idx 0 restamped failed (idx 0 failed still
weighs here in full beside idx 1 behind dec_h 0 charging a
zero term here) — and 0+48==48 in chrome (the failed chrome
record weighs here at once)). Pure, keyed by nothing.

Probe-verified (probe-batch164.c/.log, op 240/op 278 pins):
fresh 0/0 (op 278 at 0/0); idx0 adopted not-failed: 160 with
op 278 pinned 160, op 240 pinned 0, op 245 pinned 160
(partition 160+0==160, op 283 pinned 160, op 244 pinned
800); idx1 failed img9 nat5x5 dec3x7: 244 with op 278
pinned 160, op 240 pinned 84, op 245 pinned 244 (partition
160+84==244, op 244 pinned 900); failed img0 nat9x1 dec2x3:
160 with op 240 pinned 0, op 245 pinned 160, op 283 pinned
184 (partition HOLDS 160+0==160 against op 283 at 184 —
the pinned img_id separation); failed img4 nat0x5/nat5x0:
160 still each with op 240 pinned 0, op 245 pinned 244
(the nat gate drops the failed record here and in both
twins — the nat separation beside the parent holding at
244); failed img4 dec0x9/dec3x0: 160 still each with
op 240 pinned 0, op 244 pinned 900 (NO dec term gates this
sum — the dec separation); idx0 restamp failed: 160 still
with ops 278/240 pinned 0/160 — the failed toggle moves
nothing here (partition 0+160==160); chrome failed img11
nat4x4 dec2x6: 48 with ops 240/245 pinned 48/48, op 278
pinned 0 (partition 0+48==48); OOR stamps move nothing;
dom_reset gated 0, reload restores the zero weight with
op 278 back to 0 and chrome still weighing its failed
record's 48 here.
Fresh cores with the idnatb2 titles: page 1371 /
chrome 1273 (probe-batch164).
Ops 0-285 untouched. No `__hk_*` prim (#19, grep-verified: 0
matches for hokka_doc_state_op in host/js_prims.c). Wired into
multidoc-test (RED judge befe6a3).

Verified (Linux, base befe6a3 RED): RED pre-fix
RESULT FAIL exit 1 (13 legs, judges-batch164a-red.log);
idnatb2 RESULT PASS;
multidoc-test PASS (149 RESULT PASS legs incl.
core_snapshot, 0 FAIL); prior image-family judges re-run
PASS (72, incl. idnatcntb + totalimgcntb + totalnatdecb +
totalnatnatb + totaldecdecb + totaldecnatb +
unfailedidnatdecb);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (deps reused from
build/cargo127; core changed, V8 deps unchanged);
page-click exit 0; form-input ALL PASS; pointer-selection
RESULT: all checks passed; citations PASS (2258 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch163 modulo duration/time).
Full regression_gate not re-run (pre-existing m2_net denial
failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch164*.log. #206 stays OPEN.
Not pushed to main.

Raw logs: raw/judges-batch164a-red.log,
raw/judges-batch164-idnatb2.log (in multidoc log),
raw/judges-batch164-multidoc.log, raw/judges-batch164-v8.log,
raw/judges-batch164-pageclick.log, raw/judges-batch164-forminput.log,
raw/judges-batch164-pointersel.log, raw/judges-batch164-citations.log,
raw/judges-batch164-rg-help.log, raw/judges-batch164-rg-selftest.log,
raw/judges-batch164-wpt.log, raw/judges-batch164-wpt.json,
raw/judges-batch164-wpt.html, raw/cmp-batch164.py/.log,
raw/probe-batch164.c/log, raw/run-batch164.py,
raw/impl-batch164.py, raw/gh-comment164.py.
raw/judges-batch164-<family>.log (72 prior-family re-runs).

## Batch 165 (#206): op 287 — id+natural natural bytes

Numeric op 287 on `hokka_doc_state_op` sums `nat_w*nat_h*4`
over records with `img_id != 0` AND `nat_w != 0` AND
`nat_h != 0` — NO failed term, NO dec-nonzero terms (the
ungated twin of op 274's unfailed sum and op 242's failed
sum; the ungated parent of ops 242/274; the natural-charge
twin of op 286).
Until op 287 a host auditing image adoption could weigh the
unfailed records with an img_id at natural dims by their
natural pixels (op 274 — the same stamps weigh 800 there
while weighing 900 here once a failed record stands), weigh
the FAILED records with an img_id at natural dims by their
natural pixels (op 242 — the same stamps weigh 100 there
while weighing 900 here), weigh every with-img_id record by
its natural pixels (op 244 — a record behind nat_w 0 still
weighs there at 800 while falling here to 800 with a zero
term), weigh the records at natural dims by their natural
pixels with no identity term (op 282 — the img_id-0 failed
record still weighs there at 836 while falling here), weigh
the with-img_id records at natural dims by their decoded
pixels (op 286 — the same stamps weigh 160 there while
weighing 800 here), and weigh the unfailed records at
natural dims by their natural pixels (op 267 — the same
stamps weigh 800 there while weighing 900 here) yet never
how many NATURAL BYTES stand WITH an img_id AT NATURAL DIMS
with no failed term.
This sum resolves op 274 + op 242 == op 287 on EVERY stamp
(pinned 0+0==0 on a fresh load, 800+0==800 with the adopted
record, 800+100==900 with one record failed at nat 5x5 dec
3x7 img 9, 800+0==800 at img_id 0 — the partition HOLDS
there against op 282 at 836, the pinned img_id separation:
the img_id-0 failed record is invisible here and in both
split twins alike while still weighing under op 282 —
beside op 278 + op 240 == 160 == op 286 partitioning at its
parent at the same stamps — 800+0==800 at nat_w 0 and
nat_h 0 (the nat-zero failed record charges a zero term
here and in both split twins alike, beside op 244 holding
at 800 — the nat separation) — 800+100==900 at dec_w 0 and
dec_h 0 (NO dec term gates this sum: the dec-zero failed
record still weighs its 100 natural bytes here beside op
230 falling to 800 — the dec separation, inverse of
batch163) — 0+900==900 with idx 0 restamped failed (idx 0
failed still weighs here beside idx 1 behind dec_h 0 still
weighing here) — and 0+64==64 in chrome (the failed chrome
record weighs here at once)). Pure, keyed by nothing.

Probe-verified (probe-batch165.c/.log, op 242/op 274 pins):
fresh 0/0 (op 274 at 0/0); idx0 adopted not-failed: 800 with
op 274 pinned 800, op 242 pinned 0, op 244 pinned 800
(partition 800+0==800, op 282 pinned 800, op 286 pinned
160); idx1 failed img9 nat5x5 dec3x7: 900 with op 274
pinned 800, op 242 pinned 100, op 244 pinned 900 (partition
800+100==900, op 286 pinned 244); failed img0 nat9x1
dec2x3: 800 with op 242 pinned 0, op 244 pinned 800, op 282
pinned 836 (partition HOLDS 800+0==800 against op 282 at
836 — the pinned img_id separation); failed img4
nat0x5/nat5x0: 800 still each with op 242 pinned 0, op 244
pinned 800 (the nat-zero failed record charges a zero
term here and in both twins — the nat separation beside
the parent's zero term); failed img4 dec0x9/dec3x0: 900
still each with op 242 pinned 100, op 244 pinned 900 (NO
dec term gates this sum — the dec separation, inverse of
batch163); idx0 restamp failed: 900 still with ops
274/242 pinned 0/900 — the failed toggle moves nothing
here (partition 0+900==900); chrome failed img11 nat4x4
dec2x6: 64 with ops 242/244 pinned 64/64, op 274 pinned 0
(partition 0+64==64); OOR stamps move nothing; dom_reset
gated 0, reload restores the zero weight with op 274 back
to 0 and chrome still weighing its failed record's 64
here.
Fresh cores with the idnatb3 titles: page 1371 /
chrome 1273 (probe-batch165).
Ops 0-286 untouched. No `__hk_*` prim (#19, grep-verified: 0
matches for hokka_doc_state_op in host/js_prims.c). Wired into
multidoc-test (RED judge e336d70).

Verified (Linux, base e336d70 RED): RED pre-fix
RESULT FAIL exit 1 (13 legs, judges-batch165a-red.log);
idnatb3 RESULT PASS;
multidoc-test PASS (150 RESULT PASS legs incl.
core_snapshot, 0 FAIL); prior image-family judges re-run
PASS (73, incl. idnatb2 + idnatcntb + totalimgcntb +
totalnatdecb + totalnatnatb + totaldecdecb + totaldecnatb +
unfailedidnatcnt);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (deps reused from
build/cargo127; core changed, V8 deps unchanged);
page-click exit 0; form-input ALL PASS; pointer-selection
RESULT: all checks passed; citations PASS (2265 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch164 modulo duration/time).
Full regression_gate not re-run (pre-existing m2_net denial
failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch165*.log. #206 stays OPEN.
Not pushed to main.

Raw logs: raw/judges-batch165a-red.log,
raw/judges-batch165-idnatb3.log (in multidoc log),
raw/judges-batch165-multidoc.log, raw/judges-batch165-v8.log,
raw/judges-batch165-pageclick.log, raw/judges-batch165-forminput.log,
raw/judges-batch165-pointersel.log, raw/judges-batch165-citations.log,
raw/judges-batch165-rg-help.log, raw/judges-batch165-rg-selftest.log,
raw/judges-batch165-wpt.log, raw/judges-batch165-wpt.json,
raw/judges-batch165-wpt.html, raw/cmp-batch165.py/.log,
raw/probe-batch165.c/log, raw/run-batch165.py,
raw/impl-batch165.py, raw/gh-comment165.py.
raw/judges-batch165-<family>.log (73 prior-family re-runs).

## Batch 166 (#206): op 288 — background-image ownerless count

Numeric op 288 on `hokka_doc_state_op` counts records with
`dom_dense == NONE_U32` (4294967295) — CSS background-image
resources `css_compute_styles` (core/css.goose) registers with
no owning `<img>` node — charge 1, NO failed term, NO img_id
term, NO nat terms, NO dec terms (the ownerless-gate twin of
`total_image_count` op 284 inside the ungated family; this
count and the owned records partition op 284 itself).
Until op 288 a host auditing image adoption could count every
record (op 284 — the same stamps count 3 here while counting
1 background record), count the with-img_id records (op 243 —
an adopted background record counts there while standing here
at 1), weigh every record by natural pixels (op 249 — the
same stamps weigh 936 there while counting 1 here), and read
one record's raw `dom_dense` word (op 118 — the per-record
parent) yet never how many OWNERLESS records stand in the
document.
This count resolves op 288 + owned(op-118 scan) == op 284 ==
op 5 on EVERY stamp (pinned 1+2==3 on a fresh page load,
1+1==2 in chrome, held at 1+2==3 with the owned idx0 adopted,
the owned idx1 failed, the background record itself
stamp-failed at img_id 0 nat 9x1 dec 2x3 — the failed/img_id
separations: the failed background record still counts here
while op 256 falls to 1 and op 243 stands at 2 — beside
op 274 + op 242 == 0+900 == op 287 == 900 at the same stamps,
and at 1/1 after idx0 restamped failed and the chrome owned
record stamped failed).
Probe-verified (probe-batch166.c/.log): fresh page 3 records
(idx0/idx1 owned dom_dense 11/12, idx2 ownerless NONE_U32),
chrome 2 records (idx0 owned 11, idx1 ownerless); op 288
answers 1/1 on the pre-fix build as 0 (fallback); companion
ops pinned per record (112-118) and in aggregate (284=3/2,
249=0/800/900/936, 243=0/1/2, 211=0/1/2/3, 256=3/2/1/0);
reset answers 0 with op 118 at-length 0 (never NONE_U32);
reload re-registers the background record at load.
Fresh cores with the bg288 titles: page 1589 / chrome 1494
(probe-batch166).
Note: the fix is built on RED `e30927f`. The 72-cell
failed/img/nat/dec aggregate matrix was verified complete
after batch 165 (enum-batch165 + hand audit of
lifecycle.goose gates) — op 288 opens the ownerless axis,
not a duplicate ungated cell.
Ops 0-287 untouched. No `__hk_*` prim (#19, grep-verified: 0
matches for hokka_doc_state_op in host/js_prims.c). Wired into
multidoc-test (RED judge e30927f).

Verified (Linux, base e30927f RED): RED pre-fix
RESULT FAIL exit 1 (10 legs, judges-batch166a-red.log);
bgimgcnt RESULT PASS (targeted + final bytes);
multidoc-test PASS (151 RESULT PASS legs incl.
bgimgcnt + core_snapshot, 0 FAIL);
prior image-family judges re-run PASS (74, incl. idnatb3);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (deps reused from
build/cargo127; core changed, V8 deps unchanged);
page-click exit 0; form-input ALL PASS; pointer-selection
RESULT: all checks passed; citations PASS (2272 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch165 modulo duration/time).
Full regression_gate not re-run (pre-existing m2_net denial
failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch166*.log. #206 stays OPEN.
Not pushed to main.

Raw logs: raw/judges-batch166a-red.log,
raw/judges-batch166-bgimgcnt.log,
raw/judges-batch166-multidoc.log,
raw/judges-batch166-v8.log,
raw/judges-batch166-pageclick.log, raw/judges-batch166-forminput.log,
raw/judges-batch166-pointersel.log, raw/judges-batch166-citations.log,
raw/judges-batch166-rg-help.log, raw/judges-batch166-rg-selftest.log,
raw/judges-batch166-wpt.log, raw/judges-batch166-wpt.json,
raw/judges-batch166-wpt.html, raw/run-batch166.log,
raw/probe-batch166.c/log, raw/run-batch166.py,
raw/gen-batch166.py.
raw/judges-batch166-<family>.log (74 prior-family re-runs).


## Batch 167 (#206): op 289 — background-image ownerless natural bytes

Numeric op 289 on `hokka_doc_state_op` sums `nat_w*nat_h*4`
over records with `dom_dense == NONE_U32` (4294967295) —
CSS background-image resources `css_compute_styles`
(core/css.goose) registers with no owning `<img>` node —
NO failed term, NO img_id term, NO nat-nonzero terms, NO
dec-nonzero terms (the natural-charge twin of
`background_image_count` op 288 inside the ungated family;
this sum and the owned records' natural bytes partition
op 249 itself).
Until op 289 a host auditing image adoption could count the
ownerless records (op 288 — the same stamps count 1 here
while weighing 36), weigh every record by natural pixels
(op 249 — the same stamps weigh 936 there while weighing
36 here), weigh the with-img_id natural-gated records
(op 287 — an adopted background record weighs 36 here while
standing at 900 there before adoption), and read one
record's raw `dom_dense` word (op 118 — the per-record
parent) yet never how many natural bytes the OWNERLESS
records hold in the document.
This sum resolves op 289 + owned(op-113/114/118 scan) ==
op 249 on EVERY stamp (pinned 0+900==900 on the
adopted-owned stamp, 0+900==900 with one owned record
failed, 36+900==936 with the background record itself
stamp-failed at img_id 0 nat 9x1 dec 2x3 — the failed/
img_id separations: the failed background record weighs 36
here while op 256 falls to 1 and op 287 stands at 900 —
36+900==936 again with the background record adopted img 77
not-failed beside op 287 at 836 and op 211 falling to 1,
0+900==900 at nat_w 0 (zero term beside op 288 holding at
1), 36+900==936 at dec_w 0 (NO dec term gates this sum)
beside op 250 falling to 244, and 72+64==136==op 249 in
chrome with the background record at nat 6x3 beside op 287
at 64; the count separates it from op 288 (the same stamps
count 1 there while weighing 36 here)).
Probe-verified (probe-batch167.c/.log): fresh page 3 records
(idx0/idx1 owned dom_dense 11/12, idx2 ownerless NONE_U32),
chrome 2 records (idx0 owned 11, idx1 ownerless); op 289
answers 36 page / 72 chrome on the pinned stamps as 0
(fallback) pre-fix; companion ops pinned per record
(112-118) and in aggregate (249=0/800/900/936/136,
250=0/160/244/268/56, 287=0/800/900/836/64, 288=1/1,
211=0/1/2, 256=3/2/1/0); reset answers 0 with op 118
at-length 0 (never NONE_U32); reload re-registers the
background record at load.
Fresh cores with the bg289 titles: page 1589 / chrome 1494
(probe-batch167).
Note: the fix is built on RED `d3c6a14`. The 72-cell
failed/img/nat/dec aggregate matrix was verified complete
after batch 165 (enum-batch165 + hand audit of
lifecycle.goose gates) — op 289 opens the ownerless
natural-charge twin, not a duplicate ungated cell; the
ownerless axis now carries count (288) + natural charge
(289), with decoded charge as the next natural twin.
Ops 0-288 untouched. No `__hk_*` prim (#19, grep-verified: 0
matches for hokka_doc_state_op in host/js_prims.c). Wired into
multidoc-test (RED judge d3c6a14).

Verified (Linux, base d3c6a14 RED): RED pre-fix
RESULT FAIL exit 1 (8 legs, judges-batch167a-red.log);
bgnatb RESULT PASS (targeted + final bytes);
multidoc-test PASS (152 RESULT PASS legs incl.
bgnatb + core_snapshot, 0 FAIL);
prior image-family judges re-run PASS (75, incl. bgimgcnt);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (deps reused from
build/cargo127; core changed, V8 deps unchanged);
page-click exit 0; form-input ALL PASS; pointer-selection
RESULT: all checks passed; citations PASS (2279 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch165/batch166 modulo duration/time).
Full regression_gate not re-run (pre-existing m2_net denial
failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch167*.log. #206 stays OPEN.
Not pushed to main.

Raw logs: raw/judges-batch167a-red.log,
raw/judges-batch167-bgnatb.log,
raw/judges-batch167-multidoc.log,
raw/judges-batch167-v8.log,
raw/judges-batch167-pageclick.log, raw/judges-batch167-forminput.log,
raw/judges-batch167-pointersel.log, raw/judges-batch167-citations.log,
raw/judges-batch167-rg-help.log, raw/judges-batch167-rg-selftest.log,
raw/judges-batch167-wpt.log, raw/judges-batch167-wpt.json,
raw/judges-batch167-wpt.html, raw/run-batch167.log,
raw/probe-batch167.c/log, raw/run-batch167.py,
raw/gen-batch167.py, raw/cmp-batch167.py/.log.
raw/judges-batch167-<family>.log (75 prior-family re-runs).


## Batch 168 (#206): op 290 — background-image ownerless decoded bytes

Numeric op 290 on `hokka_doc_state_op` sums `dec_w*dec_h*4`
over records with `dom_dense == NONE_U32` (4294967295) —
CSS background-image resources `css_compute_styles`
(core/css.goose) registers with no owning `<img>` node —
NO failed term, NO img_id term, NO nat-nonzero terms, NO
dec-nonzero terms (the decoded-charge twin of
`background_natural_image_bytes` op 289 inside the ungated
family; this sum and the owned records' decoded bytes
partition op 250 itself).
Until op 290 a host auditing image adoption could count the
ownerless records (op 288 — the same stamps count 1 here
while weighing 24), weigh every record by decoded pixels
(op 250 — the same stamps weigh 268 there while weighing
24 here), weigh the with-img_id natural-gated records by
decoded pixels (op 286 — an adopted background record
weighs 24 here while standing at 244 there before
adoption), weigh the unfailed records by decoded pixels
(op 258 — a failed background record weighs 24 here while
standing at 160 there), weigh the ownerless records by
natural pixels (op 289 — the same stamp weighs 36 there
while weighing 24 here), and read one record's raw
`dom_dense` word (op 118 — the per-record parent) yet
never how many DECODED bytes the OWNERLESS records hold
in the document.
This sum resolves op 290 + owned(op-115/116/118 scan) ==
op 250 on EVERY stamp (pinned 0+160==160 on the
adopted-owned stamp, 0+244==244 with one owned record
failed, 24+244==268 with the background record itself
stamp-failed at img_id 0 nat 9x1 dec 2x3 — the failed/
img_id separations: the failed background record weighs
24 here while op 258 falls to 160 and op 286 stands at
244 — 24+244==268 again with the background record
adopted img 77 not-failed beside op 286 at 184 and op 258
climbing to 184, 24+244==268 at nat_w 0 (NO nat term
gates this sum; op 289 falls to 0 — the inverted nat
separation), 0+244==244 at dec_w 0 and at dec_h 0 (zero
terms beside op 288 holding at 1), and 8+48==56==op 250
in chrome with the background record at nat 6x3 dec 2x1
beside op 286 at 48 and op 258 at 8; the count separates
it from op 288 (the same stamps count 1 there while
weighing 24 here); the charge separates it from op 289
(the same stamps weigh 36 there while weighing 24 here)).
Probe-verified (probe-batch168.c/.log): fresh page 3 records
(idx0/idx1 owned dom_dense 11/12, idx2 ownerless NONE_U32),
chrome 2 records (idx0 owned 11, idx1 ownerless); op 290
answers 24 page / 8 chrome on the pinned stamps as 0
(fallback) pre-fix; companion ops pinned per record
(112-118) and in aggregate (250=0/160/244/268/244/56,
286=0/160/244/160/184/48, 289=0/36/0/36/72,
258=0/160/184/8, 288=1/1, 211=0/1/2, 256=3/2/1/0);
reset answers 0 with op 118 at-length 0 (never NONE_U32);
reload re-registers the background record at load.
Fresh cores with the bg290 titles: page 1589 / chrome 1494
(probe-batch168).
Note: the fix is built on RED `0d198de`. The 72-cell
failed/img/nat/dec aggregate matrix was verified complete
after batch 165 (enum-batch165 + hand audit of
lifecycle.goose gates) — op 290 completes the ownerless
charge family (count 288 + natural charge 289 + decoded
charge 290), the last of the three ownerless twins queued
at batch 167; it is not a duplicate ungated cell.
Ops 0-289 untouched. No `__hk_*` prim (#19, grep-verified: 0
matches for hokka_doc_state_op in host/js_prims.c). Wired into
multidoc-test (RED judge 0d198de).

Verified (Linux, base 0d198de RED): RED pre-fix
RESULT FAIL exit 1 (8 legs, judges-batch168a-red.log);
bgdecb RESULT PASS (targeted + final bytes);
multidoc-test PASS (153 RESULT PASS legs incl.
bgdecb + core_snapshot, 0 FAIL);
prior image-family judges re-run PASS (76, incl. bgnatb
+ bgimgcnt);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (deps reused from
build/cargo127; core changed, V8 deps unchanged);
page-click exit 0; form-input ALL PASS; pointer-selection
RESULT: all checks passed; citations PASS (2286 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch166/batch167 modulo duration/time).
Full regression_gate not re-run (pre-existing m2_net denial
failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch168*.log. #206 stays OPEN.
Not pushed to main.

Raw logs: raw/judges-batch168a-red.log,
raw/judges-batch168-bgdecb.log,
raw/judges-batch168-multidoc.log,
raw/judges-batch168-v8.log,
raw/judges-batch168-pageclick.log, raw/judges-batch168-forminput.log,
raw/judges-batch168-pointersel.log, raw/judges-batch168-citations.log,
raw/judges-batch168-rg-help.log, raw/judges-batch168-rg-selftest.log,
raw/judges-batch168-wpt.log, raw/judges-batch168-wpt.json,
raw/judges-batch168-wpt.html, raw/run-batch168.log,
raw/probe-batch168.c/log, raw/run-batch168.py,
raw/gen-batch168.py, raw/cmp-batch168.py/.log,
raw/gh-comment168.py.
raw/judges-batch168-<family>.log (76 prior-family re-runs).


## Batch 169 (#206): op 291 — owned image count

Numeric op 291 on `hokka_doc_state_op` counts records with
`dom_dense != NONE_U32` (4294967295) — the `<img>`-owned
records (`css_compute_styles` in core/css.goose stamps
NONE_U32 only on CSS background-image resources) — NO failed
term, NO img_id term, NO nat terms, NO dec terms (the
owned-gate complement of `background_image_count` op 288
inside the ungated family; this count and op 288 partition
`total_image_count` op 284 itself).
Until op 291 a host auditing image ownership could count the
ownerless records (op 288 — the same stamps count 1 there
while counting 2 here), count every record (op 284 — the same
stamps count 3 there while counting 2 here), weigh the
ownerless records by natural pixels (op 289 — the same stamps
weigh 36 there while counting 2 here), weigh the ownerless
records by decoded pixels (op 290 — the same stamps weigh 24
there while counting 2 here), count the failed records
(op 211 — a failed owned record raises it while this count
stands at 2), and read one record's raw `dom_dense` word
(op 118 — the per-record parent) yet never how many OWNED
records the document holds without an op-118 scan.
This count resolves op 291 + op 288 == op 284 on EVERY stamp
(pinned 2+1==3 page / 1+1==2 chrome fresh; held at 2+1==3 with
one owned record adopted img 7 nat 20x10 dec 5x8, with one
owned record failed img 9 (NO failed term; op 211 climbs to
1), with the background record itself stamp-failed at img_id
0 nat 9x1 dec 2x3 (op 289/290 climb beside it), restamped
img 0, adopted img 77 not-failed (op 211 falls to 1), at
nat_w 0, at dec_w 0 and dec_h 0 (op 289/290 fall beside it),
and 1+1==2 in chrome with the owned record failed; the
img_id separation — an adopted background record still
counts under op 288 while this count stands at 2; the failed
separation inverted — a failed owned record still counts
here in full).
Probe-verified (probe-batch169.c/.log): fresh page 3 records
(idx0/idx1 owned dom_dense 11/12, idx2 ownerless NONE_U32),
chrome 2 records (idx0 owned 11, idx1 ownerless); op 291
answers 0 (fallback) pre-fix and would answer 2 page / 1
chrome on the pinned stamps; companion ops pinned per record
(112-118) and in aggregate (284=3/2, 288=1/1, 289=0/36/0/36/72,
290=0/24/0/8, 249=0/800/900/936/900/136, 250=0/160/244/268/244/56,
211=0/1/2/1, 256=3/2/1/2); reset answers 0 with op 118
at-length 0 (never NONE_U32); reload re-registers the owned
records at load. Fresh cores with the own291 titles:
page 1590 / chrome 1495 (probe-batch169).
Note: the fix is built on RED `4e7ef7a`. Op 291 is the
owned-count complement that completes the ownerless/owned
partition of the ungated family queued after batch 168 —
op 284 partitions by count here, op 249/op 250 by charge in
batches 167/168; it is not a duplicate ungated cell.
Ops 0-290 untouched. No `__hk_*` prim (#19, grep-verified: 0
matches for hokka_doc_state_op in host/js_prims.c). Wired into
multidoc-test (RED judge 4e7ef7a).

Verified (Linux, base 4e7ef7a RED): RED pre-fix
RESULT FAIL exit 1 (14 legs, judges-batch169a-red.log);
ownimgcnt RESULT PASS (targeted);
multidoc-test PASS (154 RESULT PASS legs incl.
ownimgcnt + core_snapshot, 0 FAIL);
prior family re-runs PASS (bg-imgcnt/bgnatb/bgdecb
targets plus total/unfailed companions: bgimgcnt, bgnatb,
bgdecb, totalimgcntb, totalnatb, totaldecb, unfailedc);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (worktree-local
CARGO_TARGET_DIR=build/cargo-local rebuild — the shared
tetik-target cache holds a stale build.rs referencing the
renamed host/primitives.c and fails before compiling;
unrelated to this core-only diff, verified by re-run);
page-click exit 0; form-input ALL PASS; pointer-selection
RESULT: all checks passed; citations PASS (2293 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch167/batch168 modulo duration/time).
Full regression_gate not re-run (pre-existing m2_net denial
failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch169*.log. #206 stays OPEN.
Not pushed to main.

Raw logs: raw/judges-batch169a-red.log,
raw/judges-batch169-ownimgcnt.log,
raw/judges-batch169-multidoc.log,
raw/judges-batch169-v8.log,
raw/judges-batch169-pageclick.log, raw/judges-batch169-forminput.log,
raw/judges-batch169-pointersel.log, raw/judges-batch169-citations.log,
raw/judges-batch169-rg-help.log, raw/judges-batch169-rg-selftest.log,
raw/judges-batch169-wpt.log, raw/judges-batch169-wpt.json,
raw/judges-batch169-wpt.html, raw/run-batch169.log,
raw/probe-batch169.c/log, raw/run-batch169.py,
raw/gen-batch169.py, raw/cmp-batch169.py/.log,
raw/gh-comment169.py.
raw/judges-batch169-<family>.log (7 prior-family re-runs).


## Batch 170 (#206): op 292 — owned natural image bytes

Numeric op 292 on `hokka_doc_state_op` sums nat_w*nat_h*4 over
records with `dom_dense != NONE_U32` (4294967295) — the
`<img>`-owned records (`css_compute_styles` in core/css.goose
stamps NONE_U32 only on CSS background-image resources) — NO
failed term, NO img_id term, NO nat-nonzero terms, NO dec
terms (the owned natural-charge twin of `owned_image_count`
op 291 inside the owned gate; this sum and op 289 partition
`total_natural_image_bytes` op 249 itself).
Until op 292 a host auditing image ownership could weigh the
ownerless records' natural bytes (op 289 — the same stamps
weigh 36 there while weighing 900 here), weigh every record
by natural pixels (op 249 — the same stamps weigh 936 there
while weighing 900 here), weigh the unfailed records by
natural pixels (op 257 — a failed owned record weighs 100
here while standing at 800 there), count the owned records
(op 291 — the same stamps count 2 there while weighing 900
here), and read one record's raw `dom_dense` word (op 118 —
the per-record parent) yet never how many NATURAL bytes the
OWNED records hold without an op-118 scan.
This sum resolves op 292 + op 289 == op 249 on EVERY stamp
(pinned 800+0==800 with one owned record adopted img 7 nat
20x10 dec 5x8; 900+0==900 with one owned record failed img 9
nat 5x5 dec 3x7 (NO failed term; op 257 holds at 800 there);
900+36==936 with the background record itself stamp-failed
at img_id 0 nat 9x1 dec 2x3 (op 289/290 climb beside it),
restamped img 0, adopted img 77 not-failed (op 257 climbs to
836); 100+36==136 with the owned record restamped at nat_w 0
(zero term rides the product); 900 restored at dec_w 0 (op
250 falls to 108 beside it); 900+0==900 with the background
record at nat_w 0 (op 289 falls to 0 beside it); and
64+72==136 in chrome with the owned record failed img 11 nat
4x4 and the background record at nat 6x3 dec 2x1; the
img_id separation — an adopted background record still
weighs under op 289 while this sum stands at 900; the failed
separation inverted — a failed owned record still weighs
here in full).
Probe-verified (probe-batch170.c/.log): fresh page 3 records
(idx0/idx1 owned dom_dense 11/12, idx2 ownerless NONE_U32),
chrome 2 records (idx0 owned 11, idx1 ownerless); op 292
answers 0 (fallback) pre-fix and would answer 0/0 fresh,
800/900/900/100/900/900 page and 64 chrome on the pinned
stamps; companion ops pinned per record (112-118) and in
aggregate (288=1/1, 291=2/1, 289=0/36/0/72, 290=0/24/8,
249=0/800/900/936/136/900, 250=0/160/244/268/108/56,
257=0/800/836/36/800/72, 211=0/1/2/1); reset answers 0 with
op 118 at-length 0 (never NONE_U32); reload re-registers the
owned records unstamped at load. Fresh cores with the
own292 titles: page 1590 / chrome 1495 (probe-batch170).
Note: the fix is built on RED `945a45a`. Op 292 is the owned
natural-charge complement queued after batch 169 — op 284
partitions by count (batch 169), op 249 by charge here, the
owned decoded charge is the next cell; it is not a duplicate
ungated cell.
Ops 0-291 untouched. No `__hk_*` prim (#19, grep-verified: 0
matches for hokka_doc_state_op in host/js_prims.c). Wired into
multidoc-test (RED judge 945a45a).

Verified (Linux, base 945a45a RED): RED pre-fix
RESULT FAIL exit 1 (13 legs, judges-batch170a-red.log);
ownnatb RESULT PASS (targeted);
multidoc-test PASS (155 RESULT PASS legs incl.
ownnatb + core_snapshot, 0 FAIL);
prior family re-runs PASS (ownimgcnt/bgdecb/bgnatb/bgimgcnt
targets plus total/unfailed companions: ownimgcnt,
bgdecb, bgnatb, bgimgcnt, totalnatb, totaldecb, unfailedc);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (worktree-local
CARGO_TARGET_DIR=build/cargo-local rebuild);
page-click exit 0 (CLICKED OK); form-input ALL PASS;
pointer-selection RESULT: all checks passed;
citations PASS (2300 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch167/168/169 modulo duration/time).
Full regression_gate not re-run (pre-existing m2_net denial
failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch170*.log. #206 stays OPEN.
Not pushed to main.

Raw logs: raw/judges-batch170a-red.log,
raw/judges-batch170-ownimgcnt.log,
raw/judges-batch170-multidoc.log,
raw/judges-batch170-v8.log,
raw/judges-batch170-pageclick.log, raw/judges-batch170-forminput.log,
raw/judges-batch170-pointersel.log, raw/judges-batch170-citations.log,
raw/judges-batch170-rg-help.log, raw/judges-batch170-rg-selftest.log,
raw/judges-batch170-wpt.log, raw/judges-batch170-wpt.json,
raw/judges-batch170-wpt.html, raw/run-batch170.log,
raw/probe-batch170.c/log, raw/run-batch170.py,
raw/gen-batch170.py.
raw/judges-batch170-<family>.log (7 prior-family re-runs).


## Batch 171 (#206): op 293 — owned decoded image bytes

Numeric op 293 on `hokka_doc_state_op` sums dec_w*dec_h*4 over
records with `dom_dense != NONE_U32` (4294967295) — the
`<img>`-owned records (`css_compute_styles` in core/css.goose
stamps NONE_U32 only on CSS background-image resources) — NO
failed term, NO img_id term, NO nat terms, NO dec-nonzero
terms (the owned decoded-charge twin of
`owned_natural_image_bytes` op 292 inside the owned gate;
this sum and op 290 partition `total_decoded_image_bytes`
op 250 itself).
Until op 293 a host auditing image ownership could weigh the
ownerless records' decoded bytes (op 290 — the same stamps
weigh 24 there while weighing 244 here), weigh every record
by decoded pixels (op 250 — the same stamps weigh 268 there
while weighing 244 here), weigh the unfailed records by
decoded pixels (op 258 — a failed owned record weighs 84
here while standing at 160 there), weigh the owned records
by natural pixels (op 292 — the same stamps weigh 900 there
while weighing 244 here), and read one record's raw
`dom_dense` word (op 118 — the per-record parent) yet never
how many DECODED bytes the OWNED records hold without an
op-118 scan.
This sum resolves op 293 + op 290 == op 250 on EVERY stamp
(pinned 160+0==160 with one owned record adopted img 7 nat
20x10 dec 5x8; 244+0==244 with one owned record failed img 9
nat 5x5 dec 3x7 (NO failed term; op 258 holds at 160 there);
244+24==268 with the background record itself stamp-failed
at img_id 0 nat 9x1 dec 2x3 (op 289/290 climb beside it),
restamped img 0, adopted img 77 not-failed (op 258 climbs to
184); 244+24==268 with the owned record restamped at nat_w 0
(op 292 falls to 100 beside it); 84+24==108 with the owned
record restamped at dec_w 0 (zero term rides the product;
op 292 restored to 900); 84+0==84 with the background record
restored at dec_w 0 then dec 2x3 (84+24==108); and 48+8==56
in chrome with the owned record failed img 11 nat 4x4 dec
2x6 and the background record at nat 6x3 dec 2x1; the
img_id separation — an adopted background record still
weighs under op 290 while this sum stands at 244; the failed
separation inverted — a failed owned record still weighs
here in full).
Probe-verified (probe-batch171.c/.log): fresh page 3 records
(idx0/idx1 owned dom_dense 11/12, idx2 ownerless NONE_U32),
chrome 2 records (idx0 owned 11, idx1 ownerless); op 293
answers 0 (fallback) pre-fix and would answer 0/0 fresh,
160/244/244/244/84/84 page and 48 chrome on the pinned
stamps; companion ops pinned per record (112-118) and in
aggregate (288=1/1, 291=2/1, 292=0/800/900/100/900/64,
293?=scan, 289=0/36/72, 290=0/24/8, 249=0/800/900/936/136,
250=0/160/244/268/108/56, 257=0/800/836/36/72,
258=0/160/184/24/8, 211=0/1/2/1); reset answers 0 with
op 118 at-length 0 (never NONE_U32); reload re-registers the
owned records unstamped at load. Fresh cores with the
own293 titles: page 1590 / chrome 1495 (probe-batch171).
Note: the fix is built on RED `16ffaad`. Op 293 is the owned
decoded-charge complement queued after batch 170 — op 284
partitions by count (batch 169), op 249 by natural charge
(batch 170), op 250 by decoded charge here; it is not a
duplicate ungated cell.
Ops 0-292 untouched. No `__hk_*` prim (#19, grep-verified: 0
matches for hokka_doc_state_op in host/js_prims.c). Wired into
multidoc-test (RED judge 16ffaad).

Verified (Linux, base 16ffaad RED): RED pre-fix
RESULT FAIL exit 1 (14 legs, judges-batch171a-red.log);
owndecb RESULT PASS (targeted);
multidoc-test PASS (156 RESULT PASS legs incl.
owndecb + core_snapshot, 0 FAIL);
prior family re-runs PASS (ownnatb/ownimgcnt/bgdecb/bgnatb/
bgimgcnt targets plus total/unfailed companions: ownnatb,
ownimgcnt, bgdecb, bgnatb, bgimgcnt, totalnatb, totaldecb,
unfailedc);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (worktree-local
CARGO_TARGET_DIR=build/cargo-local rebuild);
page-click exit 0 (CLICKED OK); form-input ALL PASS;
pointer-selection RESULT: all checks passed;
citations PASS (2307 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch167/168/169/170 modulo duration/time).
Full regression_gate not re-run (pre-existing m2_net denial
failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch171*.log. #206 stays OPEN.
Not pushed to main.

Raw logs: raw/judges-batch171a-red.log,
raw/judges-batch171-owndecb.log,
raw/judges-batch171-multidoc.log,
raw/judges-batch171-v8.log,
raw/judges-batch171-pageclick.log, raw/judges-batch171-forminput.log,
raw/judges-batch171-pointersel.log, raw/judges-batch171-citations.log,
raw/judges-batch171-rg-help.log, raw/judges-batch171-rg-selftest.log,
raw/judges-batch171-wpt.log, raw/judges-batch171-wpt.json,
raw/judges-batch171-wpt.html, raw/run-batch171.log,
raw/probe-batch171.c/log, raw/run-batch171.py,
raw/gen-batch171.py.
raw/judges-batch171-<family>.log (8 prior-family re-runs).


## Batch 172 (#206): op 294 — background decoded-gated count

Numeric op 294 on `hokka_doc_state_op` counts records with
`dom_dense == NONE_U32` (4294967295) AND `dec_w != 0` AND
`dec_h != 0` — the CSS background-image resources at decoded
dims (`css_compute_styles` in core/css.goose stamps NONE_U32
only on CSS background-image resources) — NO failed term, NO
img_id term, NO nat terms (the decoded-gated count twin of
`background_image_count` op 288 inside the ownerless gate;
this count and the owned decoded-gated scan partition
`total_decoded_image_count` op 251 itself).
Until op 294 a host auditing background resources could count
the ownerless records (op 288 — the same stamps count 1 there
while counting 0 here at dec_w 0), count every record at
decoded dims (op 251 — the same stamps count 3 there while
counting 1 here), weigh the ownerless records by
natural/decoded pixels (ops 289/290 — the same stamps weigh
36/24 there while counting 1 here), count the failed records
(op 211 — a failed background record raises it while this
count stands at 1 with no failed term), and read one record's
raw `dom_dense` word (op 118 — the per-record parent) yet
never how many OWNERLESS records stand AT DECODED DIMS in the
document without an op-118 scan.
This count resolves op 294 + ownedDecGatedScan == op 251 on
EVERY stamp (pinned 0+1==1 with one owned record adopted img 7
nat 20x10 dec 5x8; 1+2==3 with the background record itself
stamp-failed at img_id 0 nat 9x1 dec 2x3 (ops 289/290 climb
beside it), restamped img 0, adopted img 77 not-failed;
0+2==2 with the background record restamped at dec_w 0 and at
dec_h 0 (op 288 holds at 1 beside it); 1+2==3 with the
background record restamped at nat_w 0 (op 289 falls to 0
beside it); and 1+1==2 in chrome with the owned record failed
img 11 nat 4x4 dec 2x6 and the background record at nat 6x3
dec 2x1; the img_id separation — an adopted background record
still counts here at 1 while op 251 stands at 3 total; the
failed separation inverted — a failed background record still
counts here at decoded dims).
Probe-verified (probe-batch172.c/.log): fresh page 3 records
(idx0/idx1 owned dom_dense 11/12, idx2 ownerless NONE_U32),
chrome 2 records (idx0 owned 11, idx1 ownerless); op 294
answers 0 (fallback) pre-fix and would answer 0/0 fresh,
0/0/1/1/0/0/1 page and 1 chrome on the pinned stamps;
companion ops pinned per record (112-118) and in aggregate
(288=1/1, 291=2/1, 289=0/36/36/0/72, 290=0/24/0/8,
292=0/800/900/64, 293=0/160/244/48, 251=0/1/2/3/2/2, 280=0/800/900/936/900/136,
281=0/160/244/268/244/56, 211=0/1/2/1, 256=3/2/1/2); reset
answers 0 with op 118 at-length 0 (never NONE_U32); reload
re-registers the background record unstamped at load. Fresh
cores with the bg294 titles: page 1589 / chrome 1494
(probe-batch172).
Note: the fix is built on RED `7be11f5`. Op 294 opens the
decoded-gated ownerless axis after the ungated ownerless
family completed at batch 168 (count 288, natural 289,
decoded 290) and its owned complement at batches 169-171
(291/292/293) — count here, natural/decoded charges as the
next twins; it is not a duplicate ungated cell.
Ops 0-293 untouched. No `__hk_*` prim (#19, grep-verified: 0
matches for hokka_doc_state_op in host/js_prims.c). Wired into
multidoc-test (RED judge 7be11f5).

Verified (Linux, base 7be11f5 RED): RED pre-fix
RESULT FAIL exit 1 (10 legs, judges-batch172a-red.log);
bgdecc RESULT PASS (targeted);
multidoc-test PASS (157 RESULT PASS legs incl.
bgdecc + core_snapshot, 0 FAIL);
prior family re-runs PASS (bgdecb/bgnatb/bgimgcnt/owndecb/
ownnatb/ownimgcnt/totaldecc/totaldecb);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (worktree-local
CARGO_TARGET_DIR=build/cargo-local rebuild);
page-click exit 0 (CLICKED OK); form-input ALL PASS;
pointer-selection RESULT: all checks passed;
citations PASS (2314 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch168-171 modulo duration/time).
Full regression_gate not re-run (pre-existing m2_net denial
failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch172*.log. #206 stays OPEN.
Not pushed to main.

Raw logs: raw/judges-batch172a-red.log,
raw/judges-batch172-bgdecc.log,
raw/judges-batch172-multidoc.log,
raw/judges-batch172-v8.log,
raw/judges-batch172-pageclick.log, raw/judges-batch172-forminput.log,
raw/judges-batch172-pointersel.log, raw/judges-batch172-citations.log,
raw/judges-batch172-rg-help.log, raw/judges-batch172-rg-selftest.log,
raw/judges-batch172-wpt.log, raw/judges-batch172-wpt.json,
raw/judges-batch172-wpt.html, raw/run-batch172.log,
raw/probe-batch172.c/log, raw/run-batch172.py,
raw/gen-batch172.py, raw/enum-batch172.py.
raw/judges-batch172-<family>.log (8 prior-family re-runs).


## Batch 173 (#206): op 295 — background decoded-gated natural bytes

Numeric op 295 on `hokka_doc_state_op` sums nat_w*nat_h*4 over
records with `dom_dense == NONE_U32` (4294967295) AND
`dec_w != 0` AND `dec_h != 0` — the CSS background-image
resources at decoded dims (`css_compute_styles` in
core/css.goose stamps NONE_U32 only on CSS background-image
resources) — NO failed term, NO img_id term, NO nat-nonzero
terms (the natural-charge twin of
`background_decoded_image_count` op 294 inside the ownerless
dec gate; this sum and the owned decoded-gated natural scan
partition `total_decoded_natural_image_bytes` op 280 itself).
Until op 295 a host auditing background resources could count
the ownerless records at decoded dims (op 294 — the same
stamps count 1 there while weighing 36 here), weigh the
ownerless records without the dec gate (op 289 — the same
stamps weigh 36 there while weighing 0 here at dec_w 0),
weigh every record at decoded dims by natural pixels (op 280
— the same stamps weigh 936 there while weighing 36 here),
weigh the ownerless records by decoded pixels (op 290 — the
same stamps weigh 24 there while weighing natural 36 here),
count the failed records (op 211 — a failed background record
raises it while this sum stands at 36 with no failed term),
and read one record's raw `dom_dense` word (op 118 — the
per-record parent) yet never how many NATURAL bytes the
OWNERLESS records hold AT DECODED DIMS in the document
without an op-118 scan.
This sum resolves op 295 + ownedDecGatedNatScan == op 280 on
EVERY stamp (pinned 0+800==800 with one owned record adopted
img 7 nat 20x10 dec 5x8; 36+900==936 with the background
record itself stamp-failed at img_id 0 nat 9x1 dec 2x3 (ops
289/290 climb beside it), restamped img 0, adopted img 77
not-failed; 0+900==900 with the background record restamped
at dec_w 0 and at dec_h 0 (op 289 holds at 36 beside it);
0+900==900 with the background record restamped at nat_w 0
(zero term rides the product; op 289 falls to 0 beside it,
op 294 holds at 1); and 72+64==136 in chrome with the owned
record failed img 11 nat 4x4 dec 2x6 and the background
record at nat 6x3 dec 2x1; the img_id separation — an adopted
background record still weighs here at 36 while op 280 stands
at 936 total; the failed separation inverted — a failed
background record still weighs here in full).
Probe-verified (probe-batch173.c/.log): fresh page 3 records
(idx0/idx1 owned dom_dense 11/12, idx2 ownerless NONE_U32),
chrome 2 records (idx0 owned 11, idx1 ownerless); op 295
answers 0 (fallback) pre-fix and would answer 0/0 fresh,
0/0/36/36/0/0/0/36 page and 72 chrome on the pinned stamps;
companion ops pinned per record (112-118) and in aggregate
(288=1/1, 291=2/1, 289=0/36/36/0/72, 290=0/24/0/8,
292=0/800/900/64, 293=0/160/244/48, 294=0/1/0/1,
251=0/1/2/3/2/2, 280=0/800/900/936/900/136,
281=0/160/244/268/244/56, 211=0/1/2/1, 256=3/2/1/2); reset
answers 0 with op 118 at-length 0 (never NONE_U32); reload
re-registers the background record unstamped at load. Fresh
cores with the bg295 titles: page 1589 / chrome 1494
(probe-batch173).
Note: the fix is built on RED `497d3c3`. Op 295 is the
natural-charge twin queued after batch 172 — op 294 opens
the decoded-gated ownerless axis (count), op 280 partitions
it by natural charge here, op 281 by decoded charge as the
next twin; it is not a duplicate ungated cell.
Ops 0-294 untouched. No `__hk_*` prim (#19, grep-verified: 0
matches for hokka_doc_state_op in host/js_prims.c). Wired into
multidoc-test (RED judge 497d3c3).

Verified (Linux, base 497d3c3 RED): RED pre-fix
RESULT FAIL exit 1 (9 legs, judges-batch173a-red.log);
bgdecnat RESULT PASS (targeted);
multidoc-test PASS (158 RESULT PASS legs incl.
bgdecnat + core_snapshot, 0 FAIL);
prior family re-runs PASS (bgdecc/owndecb/ownnatb/
ownimgcnt/bgdecb/bgnatb/bgimgcnt/totaldecc/totaldecb/
totaldecnatb);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (worktree-local
CARGO_TARGET_DIR=build/cargo-local rebuild);
page-click exit 0 (CLICKED OK); form-input ALL PASS;
pointer-selection RESULT: all checks passed;
citations PASS (2321 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch172 modulo duration/time).
Full regression_gate not re-run (pre-existing m2_net denial
failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch173*.log. #206 stays OPEN.
Not pushed to main.

Raw logs: raw/judges-batch173a-red.log,
raw/judges-batch173-bgdecnat.log,
raw/judges-batch173-multidoc.log,
raw/judges-batch173-v8.log,
raw/judges-batch173-pageclick.log, raw/judges-batch173-forminput.log,
raw/judges-batch173-pointersel.log, raw/judges-batch173-citations.log,
raw/judges-batch173-rg-help.log, raw/judges-batch173-rg-selftest.log,
raw/judges-batch173-wpt.log, raw/judges-batch173-wpt.json,
raw/judges-batch173-wpt.html, raw/run-batch173.log,
raw/probe-batch173.c/log, raw/run-batch173.py.
raw/judges-batch173-<family>.log (10 prior-family re-runs).


## Batch 174 (#206): op 296 — background decoded-gated decoded bytes

Numeric op 296 on `hokka_doc_state_op` sums dec_w*dec_h*4 over
records with `dom_dense == NONE_U32` (4294967295) AND
`dec_w != 0` AND `dec_h != 0` — the CSS background-image
resources at decoded dims (`css_compute_styles` in
core/css.goose stamps NONE_U32 only on CSS background-image
resources) — NO failed term, NO img_id term, NO nat terms
(the decoded-charge twin of
`background_decoded_natural_image_bytes` op 295 inside the
ownerless dec gate; this sum and the owned decoded-gated
decoded scan partition `total_decoded_decoded_image_bytes`
op 281 itself).
Until op 296 a host auditing background resources could count
the ownerless records at decoded dims (op 294 — the same
stamps count 1 there while weighing 24 here), weigh the
ownerless records at decoded dims by natural pixels (op 295
— the same stamps weigh 36 there while weighing decoded 24
here), weigh every record at decoded dims by decoded pixels
(op 281 — the same stamps weigh 268 there while weighing 24
here), weigh the ownerless records by decoded pixels without
the dec gate (op 290 — the same stamps weigh 24 there while
weighing 0 here at dec_w 0), count the failed records
(op 211 — a failed background record raises it while this
sum stands at 24 with no failed term), and read one record's
raw `dom_dense` word (op 118 — the per-record parent) yet
never how many DECODED bytes the OWNERLESS records hold AT
DECODED DIMS in the document without an op-118 scan.
This sum resolves op 296 + ownedDecGatedDecScan == op 281 on
EVERY stamp (pinned 0+160==160 with one owned record adopted
img 7 nat 20x10 dec 5x8; 24+244==268 with the background
record itself stamp-failed at img_id 0 nat 9x1 dec 2x3 (ops
289/290/294/295 climb beside it), restamped img 0, adopted
img 77 not-failed; 0+244==244 with the background record
restamped at dec_w 0 and at dec_h 0 (op 289 holds at 36
beside it); 24+244==268 with the background record restamped
at nat_w 0 (decoded charge stands in full; op 295 and op 289
fall to 0 beside it, op 294 holds at 1); and 8+48==56 in
chrome with the owned record failed img 11 nat 4x4 dec 2x6
and the background record at nat 6x3 dec 2x1; the img_id
separation — an adopted background record still weighs here
at 24 while op 281 stands at 268 total; the failed
separation inverted — a failed background record still
weighs here in full; the nat separation inverted — a
background record at nat_w 0 still weighs its decoded charge
here while op 295 charges its zero term).
Probe-verified (probe-batch174.c/.log): fresh page 3 records
(idx0/idx1 owned dom_dense 11/12, idx2 ownerless NONE_U32),
chrome 2 records (idx0 owned 11, idx1 ownerless); op 296
answers 0 (fallback) pre-fix and would answer 0/0 fresh,
0/0/24/24/0/0/24/24 page and 8 chrome on the pinned stamps;
companion ops pinned per record (112-118) and in aggregate
(288=1/1, 291=2/1, 289=0/36/36/0/72, 290=0/24/0/8,
292=0/800/900/64, 293=0/160/244/48, 294=0/1/0/1,
295=0/36/0/72,
251=0/1/2/3/2/2, 280=0/800/900/936/900/136,
281=0/160/244/268/244/56, 211=0/1/2/1, 256=3/2/1/2); reset
answers 0 with op 118 at-length 0 (never NONE_U32); reload
re-registers the background record unstamped at load. Fresh
cores with the bg296 titles: page 1589 / chrome 1494
(probe-batch174).
Note: the fix is built on RED `52caf8e`. Op 296 completes
the decoded-gated ownerless axis opened at batch 172 — op 294
(count), op 280 partitioned by natural charge at batch 173
(op 295), op 281 partitioned by decoded charge here; it is
not a duplicate ungated cell.
Ops 0-295 untouched. No `__hk_*` prim (#19, grep-verified: 0
matches for hokka_doc_state_op in host/js_prims.c). Wired into
multidoc-test (RED judge 52caf8e).

Verified (Linux, base 52caf8e RED): RED pre-fix
RESULT FAIL exit 1 (10 legs, judges-batch174a-red.log);
bgdecdec RESULT PASS (targeted);
multidoc-test PASS (159 RESULT PASS legs incl.
bgdecdec + core_snapshot, 0 FAIL;
dom `afd8f0618564a522`, scene `4ca1509b333d7406`, sem
`efd68a939062bed7` unchanged);
prior family re-runs PASS (bgdecnat/bgdecc/owndecb/ownnatb/
ownimgcnt/bgdecb/bgnatb/bgimgcnt/totaldecc/totaldecb/
totaldecnatb);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (worktree-local
CARGO_TARGET_DIR=build/cargo-local rebuild);
page-click exit 0 (CLICKED OK); form-input ALL PASS;
pointer-selection RESULT: all checks passed;
citations PASS (2328 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch173 modulo duration/time).
Full regression_gate not re-run (pre-existing m2_net denial
failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch174*.log. #206 stays OPEN.
Not pushed to main.

Raw logs: raw/judges-batch174a-red.log,
raw/judges-batch174-bgdecdec.log,
raw/judges-batch174-multidoc.log,
raw/judges-batch174-v8.log,
raw/judges-batch174-pageclick.log, raw/judges-batch174-forminput.log,
raw/judges-batch174-pointersel.log, raw/judges-batch174-citations.log,
raw/judges-batch174-rg-help.log, raw/judges-batch174-rg-selftest.log,
raw/judges-batch174-wpt.log, raw/judges-batch174-wpt.json,
raw/judges-batch174-wpt.html, raw/run-batch174.log,
raw/probe-batch174.c/log, raw/run-batch174.py, raw/gen-batch174.py.
raw/judges-batch174-<family>.log (12 prior-family re-runs).


## Batch 175 (#206): op 297 — owned decoded-gated count

Numeric op 297 on `hokka_doc_state_op` counts records with
`dom_dense != NONE_U32` (4294967295) AND `dec_w != 0` AND
`dec_h != 0` — the `<img>`-owned records at decoded dims
(`css_compute_styles` in core/css.goose stamps NONE_U32 only
on CSS background-image resources) — NO failed term, NO
img_id term, NO nat terms (the owned-gate complement of
`background_decoded_image_count` op 294 inside the
decoded-gated family; this count and op 294 partition
`total_decoded_image_count` op 251 itself).
Until op 297 a host auditing owned resources could count the
owned records (op 291 — the same stamps count 2 there while
counting 1 here at dec_w 0), count the ownerless records at
decoded dims (op 294 — the same stamps count 1 there while
counting 2 here), count every record at decoded dims (op 251
— the same stamps count 3 there while counting 2 here),
weigh the owned records by natural/decoded pixels (ops
292/293 — the same stamps weigh 900/244 there while counting
2 here), count the failed records (op 211 — a failed owned
record raises it while this count stands at 2 with no failed
term), and read one record's raw `dom_dense` word (op 118 —
the per-record parent) yet never how many OWNED records
stand AT DECODED DIMS in the document without an op-118 scan.
This count resolves op 297 + op 294 == op 251 on EVERY stamp
(pinned 1+0==1 with one owned record adopted img 7 nat 20x10
dec 5x8; 2+1==3 with the background record itself
stamp-failed at img_id 0 nat 9x1 dec 2x3 (ops 289/290/294/
295/296 climb beside it), restamped img 0, adopted img 77
not-failed, at dec_w 0 / dec_h 0 / nat_w 0 (op 297 holds at
2 while op 294 falls and returns beside it); 2+1==3 with an
owned record restamped at nat_w 0 (op 292 falls to 100
beside it, op 291 holds at 2); 1+1==2 with an owned record
restamped at dec_w 0 (op 292 holds at 900, op 293 falls to
84 beside it); and 1+1==2 in chrome with the owned record
failed img 11 nat 4x4 dec 2x6 and the background record at
nat 6x3 dec 2x1; the failed separation — a failed owned
record still counts here at 2 while op 211 climbs to 2; the
img_id separation — restamping img 0 / adopting img 77 moves
nothing here; the nat separation — an owned record at
nat_w 0 still counts here while op 292 charges its zero
term).
Probe-verified (probe-batch175.c/.log): fresh page 3 records
(idx0/idx1 owned dom_dense 11/12, idx2 ownerless NONE_U32),
chrome 2 records (idx0 owned 11, idx1 ownerless); op 297
answers 0 (fallback) pre-fix and would answer 0/0 fresh,
1/2/2/2/2 page and 1 chrome on the pinned stamps;
companion ops pinned per record (112-118) and in aggregate
(288=1/1, 291=2/1, 289=0/36/36/0/72, 290=0/24/0/8,
292=0/800/900/100/64, 293=0/160/244/84/48, 294=0/1/0/1,
295=0/36/0/72, 296=0/24/0/8,
251=0/1/2/3/2/2, 280=0/800/900/936/900/136/136,
281=0/160/244/268/244/108/56, 211=0/1/2/1, 256=3/2/1/2); reset
answers 0 with op 118 at-length 0 (never NONE_U32); reload
re-registers the owned records unstamped at load. Fresh
cores with the own297 titles: page 1590 / chrome 1495
(probe-batch175).
Note: the fix is built on RED `57d6b4f`. Op 297 opens the
owned decoded-gated axis after the decoded-gated ownerless
axis completed at batch 174 (count 294, natural 295, decoded
296) — count here partitioning op 251 with op 294,
natural/decoded charges as the next twins; it is not a
duplicate ungated cell.
Ops 0-296 untouched. No `__hk_*` prim (#19, grep-verified: 0
matches for hokka_doc_state_op in host/js_prims.c). Wired into
multidoc-test (RED judge 57d6b4f).

Verified (Linux, base 57d6b4f RED): RED pre-fix
RESULT FAIL exit 1 (17 legs, judges-batch175a-red.log);
owndecc RESULT PASS (targeted);
multidoc-test PASS (160 RESULT PASS legs incl.
owndecc + core_snapshot, 0 FAIL;
dom `afd8f0618564a522`, scene `4ca1509b333d7406`, sem
`efd68a939062bed7` unchanged);
prior family re-runs PASS (bgdecdec/bgdecnat/bgdecc/owndecb/
ownnatb/ownimgcnt/bgdecb/bgnatb/bgimgcnt/totaldecc/
totaldecb/totaldecnatb);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (worktree-local
CARGO_TARGET_DIR=build/cargo-local rebuild);
page-click exit 0 (CLICKED OK); form-input ALL PASS;
pointer-selection RESULT: all checks passed;
citations PASS (2335 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch174 modulo duration/time).
Full regression_gate not re-run (pre-existing m2_net denial
failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch175*.log. #206 stays OPEN.
Not pushed to main.

Raw logs: raw/judges-batch175a-red.log,
raw/judges-batch175-owndecc.log,
raw/judges-batch175-multidoc.log,
raw/judges-batch175-v8.log,
raw/judges-batch175-pageclick.log, raw/judges-batch175-forminput.log,
raw/judges-batch175-pointersel.log, raw/judges-batch175-citations.log,
raw/judges-batch175-rg-help.log, raw/judges-batch175-rg-selftest.log,
raw/judges-batch175-wpt.log, raw/judges-batch175-wpt.json,
raw/judges-batch175-wpt.html, raw/run-batch175.log,
raw/probe-batch175.c/log, raw/run-batch175.py.
raw/judges-batch175-<family>.log (13 prior-family re-runs).


## Batch 176 (#206): op 298 — owned decoded-gated natural bytes

Numeric op 298 on `hokka_doc_state_op` sums nat_w*nat_h*4 over
records with `dom_dense != NONE_U32` (4294967295) AND
`dec_w != 0` AND `dec_h != 0` — the `<img>`-owned records at
decoded dims (`css_compute_styles` in core/css.goose stamps
NONE_U32 only on CSS background-image resources) — NO failed
term, NO img_id term, NO nat-nonzero terms (the natural-charge
twin of `owned_decoded_image_count` op 297 inside the
decoded-gated family; this sum and op 295 partition
`total_decoded_natural_image_bytes` op 280 itself).
Until op 298 a host auditing owned resources could count the
owned records at decoded dims (op 297 — the same stamps count
2 there while weighing 900 here), weigh the owned records
without the dec gate (op 292 — the same stamps weigh 900
there while weighing 100 here at dec_w 0), weigh every record
at decoded dims by natural pixels (op 280 — the same stamps
weigh 936 there while weighing 900 here), weigh the ownerless
records at decoded dims by natural pixels (op 295 — the same
stamps weigh 36 there while weighing 900 here), count the
failed records (op 211 — a failed owned record raises it
while this sum stands at 900 with no failed term), and read
one record's raw `dom_dense` word (op 118 — the per-record
parent) yet never how many NATURAL BYTES the OWNED records
hold AT DECODED DIMS in the document without an op-118 scan.
This sum resolves op 298 + op 295 == op 280 on EVERY stamp
(pinned 800+0==800 with one owned record adopted img 7 nat
20x10 dec 5x8; 900+36==936 with the background record itself
stamp-failed at img_id 0 nat 9x1 dec 2x3 (ops 289/290/294/
295/296 climb beside it), restamped img 0, adopted img 77
not-failed, at dec_w 0 / dec_h 0 / nat_w 0 (op 298 holds at
900 while op 295 falls to 0 and returns beside it); 100+36==136
with an owned record restamped at nat_w 0 (op 292 falls to
100 beside it, op 297 holds at 2); 100+36==136 with an owned
record restamped at dec_w 0 or dec_h 0 (op 292 holds at 900,
op 293 falls to 84 beside it); and 64+72==136 in chrome with
the owned record failed img 11 nat 4x4 dec 2x6 and the
background record at nat 6x3 dec 2x1; the failed separation —
a failed owned record still weighs here in full at 900 while
op 211 climbs to 1; the img_id separation — restamping img 0
/ adopting img 77 moves nothing here; the nat separation — an
owned record at nat_w 0 charges its zero term here at 100
while op 297 holds at 2).
Probe-verified (probe-batch176.c/.log): fresh page 3 records
(idx0/idx1 owned dom_dense 11/12, idx2 ownerless NONE_U32),
chrome 2 records (idx0 owned 11, idx1 ownerless); op 298
answers 0 (fallback) pre-fix and would answer 0/0 fresh,
800/900/900/900/900 page and 64 chrome on the pinned stamps;
companion ops pinned per record (112-118) and in aggregate
(288=1/1, 291=2/1, 297=2/1, 289=0/36/36/0/72, 290=0/24/0/8,
292=0/800/900/100/64, 293=0/160/244/84/48, 294=0/1/0/1,
295=0/36/0/72, 296=0/24/0/8,
280=0/800/900/936/900/136/136, 281=0/160/244/268/244/108/56,
251=0/1/2/3/2/2, 211=0/1/2/1, 256=3/2/1/2); reset answers 0
with op 118 at-length 0 (never NONE_U32); reload re-registers
the owned records unstamped at load. Fresh cores with the
own298 titles: page 1590 / chrome 1495 (probe-batch176).
Note: the fix is built on RED `66dfa41`. Op 298 is the
natural-charge twin continuing the owned decoded-gated axis
after batch 175's count (op 297) — this sum partitioning
op 280 with op 295, the decoded charge as the next twin; it
is not a duplicate ungated cell.
Ops 0-297 untouched. No `__hk_*` prim (#19, grep-verified: 0
matches for hokka_doc_state_op in host/js_prims.c). Wired into
multidoc-test (RED judge 66dfa41).

Verified (Linux, base 66dfa41 RED): RED pre-fix
RESULT FAIL exit 1 (18 legs, judges-batch176a-red.log);
owndecnat RESULT PASS (targeted);
multidoc-test PASS (161 RESULT PASS legs incl.
owndecnat + core_snapshot, 0 FAIL;
dom `afd8f0618564a522`, scene `4ca1509b333d7406`, sem
`efd68a939062bed7` unchanged);
prior family re-runs PASS (owndecc/bgdecdec/bgdecnat/bgdecc/
owndecb/ownnatb/ownimgcnt/bgdecb/bgnatb/bgimgcnt/totaldecc/
totaldecb/totaldecnatb);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (worktree-local
CARGO_TARGET_DIR=build/cargo-local rebuild);
page-click exit 0 (CLICKED OK); form-input ALL PASS;
pointer-selection RESULT: all checks passed;
citations PASS (2342 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch175 modulo duration/time).
Full regression_gate not re-run (pre-existing m2_net denial
failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch176*.log. #206 stays OPEN.
Not pushed to main.

Raw logs: raw/judges-batch176a-red.log,
raw/judges-batch176-owndecnat.log,
raw/judges-batch176-multidoc.log,
raw/judges-batch176-v8.log,
raw/judges-batch176-pageclick.log, raw/judges-batch176-forminput.log,
raw/judges-batch176-pointersel.log, raw/judges-batch176-citations.log,
raw/judges-batch176-rg-help.log, raw/judges-batch176-rg-selftest.log,
raw/judges-batch176-wpt.log, raw/judges-batch176-wpt.json,
raw/judges-batch176-wpt.html, raw/run-batch176.log,
raw/probe-batch176.c/log, raw/run-batch176.py,
raw/gen-batch176.py, raw/gen-batch176-main.py.
raw/judges-batch176-<family>.log (13 prior-family re-runs).


## Batch 177 (#206): op 299 — owned decoded-gated decoded bytes

Numeric op 299 on `hokka_doc_state_op` sums dec_w*dec_h*4 over
records with `dom_dense != NONE_U32` (4294967295) AND
`dec_w != 0` AND `dec_h != 0` — the `<img>`-owned records at
decoded dims (`css_compute_styles` in core/css.goose stamps
NONE_U32 only on CSS background-image resources) — NO failed
term, NO img_id term, NO nat-nonzero terms (the decoded-charge
twin of `owned_decoded_natural_image_bytes` op 298 inside the
owned decoded-gated family, partitioning op 281 with op 296).
Until op 299 a host auditing owned resources could count the
owned records at decoded dims (op 297 — the same stamps count
2 there while weighing 244 here), weigh the owned records by
natural pixels at decoded dims (op 298 — the same stamps
weigh 900 there while weighing 244 here), weigh the owned
records without the dec gate (op 293 — the same stamps weigh
244 there while weighing 84 here at dec_w 0), weigh every
record at decoded dims by decoded pixels (op 281 — the same
stamps weigh 268 there while weighing 244 here), weigh the
ownerless records at decoded dims by decoded pixels (op 296
— the same stamps weigh 24 there while weighing 244 here),
count the failed records (op 211 — a failed owned record
raises it while this sum stands at 244 with no failed term),
and read one record's raw `dom_dense` word (op 118 — the
per-record parent) yet never how many DECODED BYTES the
OWNED records hold AT DECODED DIMS in the document without
an op-118 scan. This sum resolves op 299 + op 296 == op 281
on EVERY stamp (pinned 160+0==160 with one owned record
adopted img 7 nat 20x10 dec 5x8; 244+24==268 with the
background record itself stamp-failed at img_id 0 nat 9x1
dec 2x3 (ops 289/290/294/295/296 climb beside it), restamped
img 0, adopted img 77 not-failed, at dec_w 0 / dec_h 0 /
nat_w 0 (op 299 holds at 244 while op 296 falls to 0 and
returns beside it); 244+24==268 with an owned record
restamped at nat_w 0 (op 298 falls to 100 beside it, op 299
holds at 244); 84+24==108 with an owned record restamped at
dec_w 0 or dec_h 0 (op 293 falls to 84 beside it); and
48+8==56 in chrome with the owned record failed img 11
nat 4x4 dec 2x6 and the background record at nat 6x3 dec
2x1; the failed separation — a failed owned record still
weighs here in full at 244 while op 211 climbs to 1; the
img_id separation — restamping img 0 / adopting img 77
moves nothing here; the nat separation — an owned record at
nat_w 0 still weighs here in full at 244 while op 298 falls
to 100).
Probe-verified (probe-batch177.c/.log): fresh page 3 records
(idx0/idx1 owned dom_dense 11/12, idx2 ownerless NONE_U32),
chrome 2 records (idx0 owned 11, idx1 ownerless); op 299
answers 0 (fallback) pre-fix and would answer 0/0 fresh,
160/244/244/244/244 page and 48 chrome on the pinned stamps;
companion ops pinned per record (112-118) and in aggregate
(288=1/1, 291=2/1, 297=2/1, 298=0/800/900/936/900/136/136/64,
289=0/36/36/0/72, 290=0/24/0/8, 292=0/800/900/100/64,
293=0/160/244/84/48, 294=0/1/0/1, 295=0/36/0/72, 296=0/24/0/8,
280=0/800/900/936/900/136/136, 281=0/160/244/268/244/108/56,
251=0/1/2/3/2/2, 211=0/1/2/1, 256=3/2/1/2); reset answers 0
with op 118 at-length 0 (never NONE_U32); reload
re-registers the owned records unstamped at load. Fresh
cores with the own299 titles: page 1590 / chrome 1495
(probe-batch177).
Note: the fix is built on RED `2489584`. Op 299 is the
decoded-charge twin continuing the owned decoded-gated axis
after batch 176's natural bytes (op 298) — this sum
partitioning op 281 with op 296, the count as the next
twin; it is not a duplicate ungated cell.
Ops 0-298 untouched. No `__hk_*` prim (#19, grep-verified: 0
matches for hokka_doc_state_op in host/js_prims.c). Wired into
multidoc-test (RED judge 2489584).

Verified (Linux, base 2489584 RED): RED pre-fix
RESULT FAIL exit 1 (18 legs, judges-batch177a-red.log);
owndecdec RESULT PASS (targeted);
multidoc-test PASS (162 RESULT PASS legs incl.
owndecdec + core_snapshot, 0 FAIL;
dom `afd8f0618564a522`, scene `4ca1509b333d7406`, sem
`efd68a939062bed7` unchanged);
prior family re-runs PASS (owndecnat/owndecc/bgdecdec/
bgdecnat/bgdecc/owndecb/ownnatb/ownimgcnt/bgdecb/bgnatb/
bgimgcnt/totaldecc/totaldecb/totaldecnatb);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (worktree-local
CARGO_TARGET_DIR=build/cargo-local rebuild);
page-click exit 0 (CLICKED OK); form-input ALL PASS;
pointer-selection RESULT: all checks passed;
citations PASS (2349 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch176 modulo duration/time).
Full regression_gate not re-run (pre-existing m2_net denial
failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch177*.log. #206 stays OPEN.
Not pushed to main.

Raw logs: raw/judges-batch177a-red.log,
raw/judges-batch177-owndecdec.log,
raw/judges-batch177-multidoc.log,
raw/judges-batch177-v8.log,
raw/judges-batch177-pageclick.log, raw/judges-batch177-forminput.log,
raw/judges-batch177-pointersel.log, raw/judges-batch177-citations.log,
raw/judges-batch177-rg-help.log, raw/judges-batch177-rg-selftest.log,
raw/judges-batch177-wpt.log, raw/judges-batch177-wpt.json,
raw/judges-batch177-wpt.html, raw/run-batch177.log,
raw/probe-batch177.c/log, raw/run-batch177.py,
raw/gen-batch177.py, raw/gen-batch177-main.py.
raw/judges-batch177-<family>.log (14 prior-family re-runs).


## Batch 178 (#206): op 300 — background natural-gated count

Numeric op 300 on `hokka_doc_state_op` counts records with
`dom_dense == NONE_U32` (4294967295) AND `nat_w != 0` AND
`nat_h != 0` — the CSS background-image resources
(`css_compute_styles` in core/css.goose stamps NONE_U32 only
on those, which no `<img>` node owns) at natural dims — NO
failed term, NO img_id term, NO dec terms (the natural-gated
count twin of `background_image_count` op 288 inside the
ownerless family, exactly as `background_decoded_image_count`
op 294 twins op 288 on the ownerless dec gate, partitioning
op 252 with the owned natural-gated scan — the mirror of
batch 175, where op 297 + op 294 partition op 251).
Until op 300 a host auditing background resources could count
the ownerless records (op 288 — the same stamps count 1
there while counting 0 here at nat_w 0), count the ownerless
records at decoded dims (op 294 — the same stamps count 1
there while counting 0 here at nat_w 0 beside dec 2x3),
count every record at natural dims (op 252 — the same stamps
count 3 there while counting 1 here), weigh the ownerless
records by natural/decoded pixels (ops 289/290 — the same
stamps weigh 36/24 there while counting 1 here), count the
failed records (op 211 — a failed background record raises
it while this count stands at 1 with no failed term), and
read one record's raw `dom_dense` word (op 118 — the
per-record parent) yet never how many OWNERLESS records
stand AT NATURAL DIMS in the document without an op-118
scan. This count resolves op 300 + ownedNatGatedCount ==
op 252 on EVERY stamp (pinned 0+1==1 with one owned record
adopted img 7 nat 20x10 dec 5x8; 1+2==3 with the background
record itself stamp-failed at img_id 0 nat 9x1 dec 2x3 (ops
289/290/294/295/296 climb beside it), restamped img 0,
adopted img 77 not-failed, at dec_w 0 / dec_h 0 (op 300
holds at 1 while op 294 falls to 0 and returns beside it),
at nat_w 0 / nat_h 0 (op 300 falls to 0 beside op 252); 1+2==3
with an owned record restamped at dec_w 0 / dec_h 0 (op 297
falls to 1 beside it) / nat_w 0 / nat_h 0 (op 252 falls to 2
beside it); and 1+1==2 in chrome with the owned record
failed img 11 nat 4x4 dec 2x6 and the background record at
nat 6x3 dec 2x1; the failed separation — a failed background
record still counts here at 1 while op 211 climbs to 2; the
img_id separation — restamping img 0 / adopting img 77
moves nothing here; the dec separation — a background
record at dec 0x3 / 2x0 still counts here at 1 while op 294
falls to 0 beside it).
Probe-verified (probe-batch178.c/.log): fresh page 3 records
(idx0/idx1 owned dom_dense 11/12, idx2 ownerless NONE_U32),
chrome 2 records (idx0 owned 11, idx1 ownerless); op 300
answers 0 (fallback) pre-fix and would answer 0/0 fresh,
0/0/1 page and 1 chrome on the pinned stamps;
companion ops pinned per record (112-118) and in aggregate
(288=1/1, 291=2/1, 297=2/1, 298=0/800/900/936/900/136/136/64,
299=0/160/244/268/244/108/56, 289=0/36/36/0/72,
290=0/24/0/8, 292=0/800/900/100/64, 293=0/160/244/84/48,
294=0/1/0/1, 295=0/36/0/72, 296=0/24/0/8,
280=0/800/900/936/900/136/136, 281=0/160/244/268/244/108/56,
251=0/1/2/3/2/2, 252=0/1/2/3/2/2, 211=0/1/2/1, 256=3/2/1/2);
reset answers 0 with op 118 at-length 0 (never NONE_U32);
reload re-registers the background record unstamped at load.
Fresh cores with the bg300 titles: page 1589 / chrome 1494
(probe-batch178).
Note: the fix is built on RED `3088ae6`. Op 300 is the
natural-gated count twin opening the ownerless natural-gated
axis after batch 177's owned decoded-gated decoded bytes
(op 299) — this count partitioning op 252 with the owned
natural-gated scan, the natural bytes as the next twin; it
is not a duplicate dec-gated cell.
Ops 0-299 untouched. No `__hk_*` prim (#19, grep-verified: 0
matches for hokka_doc_state_op in host/js_prims.c). Wired into
multidoc-test (RED judge 3088ae6).

Verified (Linux, base 3088ae6 RED): RED pre-fix
RESULT FAIL exit 1 (17 legs, judges-batch178a-red.log);
bgnatc RESULT PASS (targeted);
multidoc-test PASS (163 RESULT PASS legs incl.
bgnatc + core_snapshot, 0 FAIL;
dom `afd8f0618564a522`, scene `4ca1509b333d7406`, sem
`efd68a939062bed7` unchanged);
prior family re-runs PASS (owndecdec/owndecnat/owndecc/
bgdecdec/bgdecnat/bgdecc/owndecb/ownnatb/ownimgcnt/bgdecb/
bgnatb/bgimgcnt/totaldecc/totaldecb/totaldecnatb);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (worktree-local
CARGO_TARGET_DIR=build/cargo-local rebuild);
page-click exit 0 (CLICKED OK); form-input ALL PASS;
pointer-selection RESULT: all checks passed;
citations PASS (2356 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch177 modulo duration/time).
Full regression_gate not re-run (pre-existing m2_net denial
failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch178*.log. #206 stays OPEN.
Not pushed to main.

Raw logs: raw/judges-batch178a-red.log,
raw/judges-batch178-bgnatc.log,
raw/judges-batch178-multidoc.log,
raw/judges-batch178-v8.log,
raw/judges-batch178-pageclick.log, raw/judges-batch178-forminput.log,
raw/judges-batch178-pointersel.log, raw/judges-batch178-citations.log,
raw/judges-batch178-rg-help.log, raw/judges-batch178-rg-selftest.log,
raw/judges-batch178-wpt.log, raw/judges-batch178-wpt.json,
raw/judges-batch178-wpt.html, raw/run-batch178.log,
raw/probe-batch178.c/log, raw/run-batch178.py,
raw/gen-batch178.py.
raw/judges-batch178-<family>.log (15 prior-family re-runs).


## Batch 179 (#206): op 301 — background natural-gated natural bytes

Numeric op 301 on `hokka_doc_state_op` sums `nat_w*nat_h*4`
over records with `dom_dense == NONE_U32` (4294967295) AND
`nat_w != 0` AND `nat_h != 0` — the CSS background-image
resources (`css_compute_styles` in core/css.goose stamps
NONE_U32 only on those, which no `<img>` node owns) at
natural dims — NO failed term, NO img_id term, NO
dec-nonzero terms (the natural-gated natural-byte twin of
`background_image_count` op 288 inside the ownerless
family and the byte twin of `background_natural_image_count`
op 300, exactly as `background_natural_image_bytes` op 289
twins op 288 on the charge, partitioning op 282 with the
owned natural-gated scan — the mirror of batch 176, where
op 298 + op 295 partition op 280).
Until op 301 a host auditing background resources could
count the ownerless records (op 288 — the same stamps
count 1 there while weighing 0 here at nat_w 0), weigh
the ownerless records by natural pixels ungated (op 289
— the same stamps weigh 36 there while weighing 0 here
at nat_w 0), count the ownerless records at natural dims
(op 300 — the same stamps count 1 there while weighing
36 here), weigh every record at natural dims (op 282 —
the same stamps weigh 936 there while weighing 36 here),
weigh the ownerless records by decoded pixels (op 290 —
the same stamps weigh 24 there while weighing 36 here),
count the failed records (op 211 — a failed background
record raises it while this sum stands at 36 with no
failed term), and read one record's raw `dom_dense` word
(op 118 — the per-record parent) yet never how many
OWNERLESS natural bytes stand AT NATURAL DIMS in the
document without an op-118 scan. This sum resolves
op 301 + ownedNatGatedNatScan == op 282 on EVERY stamp
(pinned 0+800==800 with one owned record adopted img 7
nat 20x10 dec 5x8; 36+900==936 with the background record
itself stamp-failed at img_id 0 nat 9x1 dec 2x3 (ops
289/290/294/295/296/300 climb beside it), restamped img 0,
adopted img 77 not-failed, at dec_w 0 / dec_h 0 (op 301
holds at 36 while op 294 falls to 0 and returns beside
it), at nat_w 0 / nat_h 0 (op 301 falls to 0 beside
op 282); 36+900==936 with an owned record restamped at
dec_w 0 / dec_h 0 (op 297 falls to 1 beside it) / nat_w 0
/ nat_h 0 (op 282 falls to 136 beside it); and 72+64==136
in chrome with the owned record failed img 11 nat 4x4
dec 2x6 and the background record at nat 6x3 dec 2x1; the
failed separation — a failed background record still
weighs here in full at 36 while op 211 climbs to 2; the
img_id separation — restamping img 0 / adopting img 77
moves nothing here; the dec separation — a background
record at dec 0x3 / 2x0 still weighs here at 36 while
op 294 falls to 0 beside it).
Probe-verified (probe-batch179.c/.log): fresh page 3
records (idx0/idx1 owned dom_dense 11/12, idx2 ownerless
NONE_U32), chrome 2 records (idx0 owned 11, idx1
ownerless); op 301 answers 0 (fallback) pre-fix and would
answer 0/0 fresh, 0/0/36 page and 72 chrome on the pinned
stamps; companion ops pinned per record (112-118) and in
aggregate (288=1/1, 291=2/1, 297=2/1, 298=0/800/900/936/900/136/136/64,
299=0/160/244/268/244/108/56, 289=0/36/36/0/72,
290=0/24/0/8, 292=0/800/900/100/64, 293=0/160/244/84/48,
294=0/1/0/1, 295=0/36/0/72, 296=0/24/0/8,
300=0/0/1/1/0/1, 280=0/800/900/936/900/136/136,
281=0/160/244/268/244/108/56, 282=0/800/900/936/900/136/136,
283=0/160/244/268/244/136/48, 251=0/1/2/3/2/2,
252=0/1/2/3/2/2, 211=0/1/2/1, 256=3/2/1/2);
reset answers 0 with op 118 at-length 0 (never NONE_U32);
reload re-registers the background record unstamped at
load. Fresh cores with the bg301 titles: page 1589 /
chrome 1494 (probe-batch179).
Note: the fix is built on RED `04c326a`. Op 301 is the
natural-gated natural-byte twin opening the ownerless
natural-gated axis after batch 178's background
natural-gated count (op 300) — this sum partitioning
op 282 with the owned natural-gated scan, the decoded
bytes as the next twin; it is not a duplicate dec-gated
cell. The judge extends the existing `bgnatb` binary and
Makefile rule (batch 167 fixture) in place — no new
target needed.
Ops 0-300 untouched. No `__hk_*` prim (#19, grep-verified:
0 matches for hokka_doc_state_op in host/js_prims.c).
Wired into multidoc-test via the existing rule (RED judge
04c326a).

Verified (Linux, base 04c326a RED): RED pre-fix
RESULT FAIL exit 1 (17 legs, judges-batch179a-red.log);
bgnatb RESULT PASS (targeted);
multidoc-test PASS (163 RESULT PASS legs incl.
bgnatb + core_snapshot, 0 FAIL;
dom `afd8f0618564a522`, scene `4ca1509b333d7406`, sem
`efd68a939062bed7` unchanged);
prior family re-runs PASS (bgnatc/owndecdec/owndecnat/
owndecc/bgdecdec/bgdecnat/bgdecc/owndecb/ownnatb/
ownimgcnt/bgdecb/bgimgcnt/totaldecc/totaldecb/
totaldecnatb);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (worktree-local
CARGO_TARGET_DIR=build/cargo-local rebuild; first
detached attempt failed on systemd PATH without cargo,
rerun foreground exit 0);
page-click exit 0 (CLICKED OK); form-input ALL PASS;
pointer-selection RESULT: all checks passed;
citations PASS (2356 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch178 modulo duration/time).
Full regression_gate not re-run (pre-existing m2_net denial
failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch179*.log. #206 stays OPEN.
Not pushed to main.

Raw logs: raw/judges-batch179a-red.log,
raw/judges-batch179-bgnatb.log,
raw/judges-batch179-multidoc.log,
raw/judges-batch179-v8.log,
raw/judges-batch179-pageclick.log, raw/judges-batch179-forminput.log,
raw/judges-batch179-pointersel.log, raw/judges-batch179-citations.log,
raw/judges-batch179-rg-help.log, raw/judges-batch179-rg-selftest.log,
raw/judges-batch179-wpt.log, raw/judges-batch179-wpt.json,
raw/judges-batch179-wpt.html, raw/run-batch179.log,
raw/probe-batch179.c/log, raw/run-batch179.py,
raw/gen-batch179.py, raw/gen-batch179-main.py.
raw/judges-batch179-<family>.log (16 prior-family re-runs).


## Batch 180 (#206): op 302 — background natural-gated decoded bytes

Numeric op 302 on `hokka_doc_state_op` sums `dec_w*dec_h*4`
over records with `dom_dense == NONE_U32` (4294967295) AND
`nat_w != 0` AND `nat_h != 0` — the CSS background-image
resources (`css_compute_styles` in core/css.goose stamps
NONE_U32 only on those, which no `<img>` node owns) behind
the natural gate — NO failed term, NO img_id term, NO
dec-nonzero terms (the decoded-gated decoded-byte twin's
natural-gate mirror: the decoded-charge twin of
`background_natural_natural_image_bytes` op 301 inside the
ownerless natural-gated family, exactly as
`background_decoded_image_bytes` op 290 twins
`background_natural_image_bytes` op 289 on the charge inside
the ungated family, partitioning op 283 with the owned
natural-gated decoded scan — the mirror of batch 179, where
op 301 + ownedNatScan == op 282).
Until op 302 a host auditing background resources could
count the ownerless records (op 288 — the same stamps count
1 there while weighing 0 here at nat_w 0), weigh the
ownerless records by natural pixels ungated (op 289 — the
same stamps weigh 36 there while weighing 24 here), weigh
the ownerless records by decoded pixels ungated (op 290 —
the same stamps weigh 24 there while weighing 0 here at
nat_w 0, and weigh its 24 here while its zero term rides
the product at dec_w 0 on the ungated twin), weigh the
ownerless records at natural dims by natural pixels
(op 301 — the same stamps weigh 36 there while weighing
24 here), weigh every record at natural dims by decoded
pixels (op 283 — the same stamps weigh 268 there while
weighing 24 here), count the failed records (op 211 — a
failed background record raises it while this sum stands
at 24 with no failed term), and read one record's raw
`dom_dense` word (op 118 — the per-record parent) yet
never how many OWNERLESS decoded bytes stand AT NATURAL
DIMS in the document without an op-118 scan. This sum
resolves op 302 + ownedNatGatedDecScan == op 283 on EVERY
stamp (pinned 0+160==160 with one owned record adopted
img 7 nat 20x10 dec 5x8; 24+244==268 with the background
record itself stamp-failed at img_id 0 nat 9x1 dec 2x3
(ops 289/290/294/295/296/300/301 climb beside it),
restamped img 0, adopted img 77 not-failed, at dec_w 0 /
dec_h 0 (op 302 falls to its zero term beside op 301
holding at 36), at nat_w 0 / nat_h 0 (op 302 falls to 0
beside op 283 while op 290 holds at 24); 24+244==268 with
an owned record restamped at dec_w 0 / dec_h 0 (op 283
falls to 108 beside it: op 302 holds at 24) / nat_w 0 /
nat_h 0 (op 283 falls to 108 beside it); and 8+48==56 in
chrome with the owned record failed img 11 nat 4x4
dec 2x6 and the background record at nat 6x3 dec 2x1; the
failed separation — a failed background record still
weighs here in full at 24 while op 211 climbs to 2; the
img_id separation — restamping img 0 / adopting img 77
moves nothing here; the dec separation — a background
record at dec 0x3 / 2x0 charges its zero term here while
op 301 holds at 36 beside it).
Probe-verified (probe-batch180.c/.log): fresh page 3
records (idx0/idx1 owned dom_dense 11/12, idx2 ownerless
NONE_U32), chrome 2 records (idx0 owned 11, idx1
ownerless); op 302 answers 0 (fallback) pre-fix and would
answer 0/0 fresh, 0/0/24 page and 8 chrome on the pinned
stamps; companion ops pinned per record (112-118) and in
aggregate (288=1/1, 289=0/36/36/0/72, 290=0/24/24/0/8,
294=0/1/0/1, 295=0/36/0/72, 296=0/24/0/8,
297=0/2/2/1/1, 298=0/900/900/100/64, 299=0/244/244/84/48,
300=0/0/1/1/0/1, 301=0/36/36/36/72, 280=0/900/936/900/136,
281=0/244/268/244/56, 282=0/900/936/900/136, 283=0/160/244/268/244/108/56,
251=0/1/2/3/2/2, 252=0/1/2/3/2/2, 211=0/1/2/1, 256=3/2/1/2);
reset answers 0 with op 118 at-length 0 (never NONE_U32);
reload re-registers the background record unstamped at
load. Fresh cores with the bg302 titles: page 1589 /
chrome 1494 (probe-batch180).
Note: the fix is built on RED `c97705a`. Op 302 is the
decoded-charge twin closing the ownerless natural-gated
pair after batch 179's background natural-gated natural
bytes (op 301) — this sum partitioning op 283 with the
owned natural-gated decoded scan, the owned decoded twin
as the next cell; it is not a duplicate dec-gated cell.
The judge extends the existing `bgdecb` binary and
Makefile rule (batch 168 fixture) in place — no new
target needed.
Ops 0-301 untouched. No `__hk_*` prim (#19, grep-verified:
0 matches for hokka_doc_state_op in host/js_prims.c).
Wired into multidoc-test via the existing rule (RED judge
c97705a).

Verified (Linux, base c97705a RED): RED pre-fix
RESULT FAIL exit 1 (15 legs, judges-batch180a-red.log);
bgdecb RESULT PASS (targeted);
multidoc-test PASS (163 RESULT PASS legs incl.
bgdecb + core_snapshot, 0 FAIL;
dom `afd8f0618564a522`, scene `4ca1509b333d7406`, sem
`efd68a939062bed7` unchanged);
prior family re-runs PASS (bgnatb/bgnatc/owndecdec/
owndecnat/owndecc/bgdecdec/bgdecnat/bgdecc/owndecb/
ownnatb/ownimgcnt/bgimgcnt/totaldecc/totaldecb/
totaldecnatb);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (worktree-local
CARGO_TARGET_DIR=build/cargo-local rebuild);
page-click exit 0 (CLICKED OK); form-input ALL PASS;
pointer-selection RESULT: all checks passed;
citations PASS (2356 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch179 modulo duration/time).
Full regression_gate not re-run (pre-existing m2_net denial
failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch180*.log. #206 stays OPEN.
Not pushed to main.

Raw logs: raw/judges-batch180a-red.log,
raw/judges-batch180-bgdecb.log,
raw/judges-batch180-multidoc.log,
raw/judges-batch180-v8.log,
raw/judges-batch180-pageclick.log, raw/judges-batch180-forminput.log,
raw/judges-batch180-pointersel.log, raw/judges-batch180-citations.log,
raw/judges-batch180-rg-help.log, raw/judges-batch180-rg-selftest.log,
raw/judges-batch180-wpt.log, raw/judges-batch180-wpt.json,
raw/judges-batch180-wpt.html, raw/run-batch180.log,
raw/probe-batch180.c/log, raw/run-batch180.py,
raw/gen-batch180.py, raw/buildprobe-batch180.py.
raw/judges-batch180-<family>.log (15 prior-family re-runs).


## Batch 181 (#206): op 303 — owned natural-gated count

Numeric op 303 on `hokka_doc_state_op` counts records with
`dom_dense != NONE_U32` (4294967295 is never counted here) AND
`nat_w != 0` AND `nat_h != 0` — the `<img>`-owned records
behind the natural gate — NO failed term, NO img_id term, NO
dec terms (the owned-gate complement of
`background_natural_image_count` op 300 inside the
natural-gated family, exactly as `owned_decoded_image_count`
op 297 complements `background_decoded_image_count` op 294
inside the decoded-gated family, partitioning op 252 with
op 300).
Until op 303 a host auditing owned resources could count the
owned records ungated (op 291 — the same stamps count 2 there
while counting 1 here at nat_w 0), count the ownerless
records at natural dims (op 300 — the background record
counts 1 there while never counting here), count every
record at natural dims (op 252 — the same stamps count 3
there while counting 2 here), count the owned records at
decoded dims (op 297 — the same stamps count 2 there while
counting 1 here at nat_w 0 and counting 2 here while
counting 1 there at dec_w 0), weigh the owned records by
natural pixels ungated (op 292 — an owned record at nat_w 0
charges a zero term there at 100 while dropping from this
count), count the failed records (op 211 — a failed owned
record raises it while this count stands at 2 with no failed
term), and read one record's raw `dom_dense` word (op 118 —
the per-record parent) yet never how many OWNED records
stand AT NATURAL DIMS in the document without an op-118
scan. This count resolves op 303 + op 300 == op 252 on EVERY
stamp (pinned 1+0==1 with one owned record adopted img 7
nat 20x10 dec 5x8; 2+1==3 with the background record itself
stamp-failed at img_id 0 nat 9x1 dec 2x3 (ops 289/290/294/
295/296/300/301/302 climb beside it), restamped img 0,
adopted img 77 not-failed, at dec_w 0 / dec_h 0 (op 303
holds at 2 beside op 294/295 falling), at nat_w 0 / nat_h 0
(op 303 holds at 2 beside op 300 falling to 0); 2+1==3 with
an owned record restamped at dec_w 0 / dec_h 0 (op 297 falls
to 1 beside it: op 303 holds at 2) / nat_w 0 / nat_h 0
(op 303 falls to 1 beside op 252 falling to 2); and 1+1==2
in chrome with the owned record failed img 11 nat 4x4
dec 2x6 and the background record at nat 6x3 dec 2x1; the
failed separation — a failed owned record still counts here
at 2 while op 211 climbs to 2; the img_id separation —
restamping img 0 / adopting img 77 moves nothing here; the
dec separation — an owned record at dec 0x8 / 5x0 still
counts here at 2 while op 297 falls to 1 beside it).
Probe-verified (probe-batch181.c/.log): fresh page 3
records (idx0/idx1 owned dom_dense 11/12, idx2 ownerless
NONE_U32), chrome 2 records (idx0 owned 11, idx1
ownerless); op 303 answers 0 (fallback) pre-fix and would
answer 0/0 fresh, 1/2 page and 1 chrome on the pinned
stamps; companion ops pinned per record (112-118) and in
aggregate (288=1/1, 289=0/36/36/0/72, 290=0/24/24/0/8,
291=2/2/2/1, 292=0/800/900/100/64, 293=0/160/244/84/48,
294=0/0/1/0/1, 295=0/0/36/0/72, 296=0/0/24/0/8,
297=0/1/2/1/1, 298=0/800/900/100/64, 299=0/160/244/84/48,
300=0/0/1/1/0/1, 301=0/0/36/36/72, 302=0/0/24/0/8,
251=0/1/2/3/2/2, 252=0/1/2/3/2/2, 211=0/1/2/1, 256=3/2/1/2);
reset answers 0 with op 118 at-length 0 (never NONE_U32);
reload re-registers the owned records unstamped at load.
Fresh cores with the own303 titles: page 1590 /
chrome 1495 (probe-batch181).
Note: the fix is built on RED `fc32e28`. Op 303 is the
owned-gate complement closing the natural-gated count pair
after batch 178's background natural-gated count (op 300) —
this count partitioning op 252 with op 300, the natural-byte
and decoded-byte owned twins as the next cells; it is not a
duplicate dec-gated cell. The judge is the new `ownnatc`
binary and Makefile rule (batch 175 fixture pattern) —
`make multidoc-test` wiring included in the RED commit.
Ops 0-302 untouched. No `__hk_*` prim (#19, grep-verified:
0 matches for hokka_doc_state_op in host/js_prims.c).
Wired into multidoc-test via the new rule (RED judge
fc32e28).

Verified (Linux, base fc32e28 RED): RED pre-fix
RESULT FAIL exit 1 (21 legs, judges-batch181a-red.log);
ownnatc RESULT PASS (targeted);
multidoc-test PASS (164 RESULT PASS legs incl.
ownnatc + core_snapshot, 0 FAIL;
dom `afd8f0618564a522`, scene `4ca1509b333d7406`, sem
`efd68a939062bed7` unchanged);
prior family re-runs PASS (bgnatb/bgnatc/bgdecb/
owndecdec/owndecnat/owndecc/bgdecdec/bgdecnat/bgdecc/
owndecb/ownnatb/ownimgcnt/bgimgcnt/totaldecc/totaldecb/
totaldecnatb);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (worktree-local
CARGO_TARGET_DIR=build/cargo-local rebuild);
page-click exit 0 (CLICKED OK); form-input ALL PASS;
pointer-selection RESULT: all checks passed;
citations PASS (2363 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch180 modulo duration/time).
Full regression_gate not re-run (pre-existing m2_net denial
failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch181*.log. #206 stays OPEN.
Not pushed to main.

Raw logs: raw/judges-batch181a-red.log,
raw/judges-batch181-ownnatc.log,
raw/judges-batch181-multidoc.log,
raw/judges-batch181-v8.log,
raw/judges-batch181-pageclick.log, raw/judges-batch181-forminput.log,
raw/judges-batch181-pointersel.log, raw/judges-batch181-citations.log,
raw/judges-batch181-rg-help.log, raw/judges-batch181-rg-selftest.log,
raw/judges-batch181-wpt.log, raw/judges-batch181-wpt.json,
raw/judges-batch181-wpt.html, raw/run-batch181.log,
raw/probe-batch181.c/log, raw/run-batch181.py,
raw/gen-batch181.py, raw/gen-batch181-main.py,
raw/buildprobe-batch181.py, raw/gh-comment181.py.
raw/judges-batch181-<family>.log (16 prior-family re-runs).


## Batch 182 (#206): op 304 — owned natural-gated natural bytes

Numeric op 304 on `hokka_doc_state_op` sums nat_w*nat_h*4 over
records with `dom_dense != NONE_U32` (4294967295 is never weighed
here) AND `nat_w != 0` AND `nat_h != 0` — the `<img>`-owned
records behind the natural gate, by natural pixels — NO failed
term, NO img_id term, NO dec terms (the natural-charge twin of
`owned_natural_image_count` op 303 inside the natural-gated
family, exactly as `background_natural_natural_image_bytes`
op 301 twins op 300 inside the ownerless family, partitioning
op 282 with op 301).
Until op 304 a host auditing owned resources could weigh the
owned records by natural pixels ungated (op 292 — the same
stamps weigh 900 there while weighing 100 here at nat_w 0, and
weigh 100 there while the zero term rides the product at nat_w
0 on the gated twin), weigh the ownerless records at natural
dims by natural pixels (op 301 — the background record weighs
36 there while never weighing here), weigh every record at
natural dims by natural pixels (op 282 — the same stamps weigh
936 there while weighing 900 here), count the owned records at
natural dims (op 303 — the same stamps count 2 there while
weighing 900 here), weigh the owned records by decoded pixels
ungated (op 293 — the same stamps weigh 244 there while
weighing 900 here), count the failed records (op 211 — a failed
owned record raises it while this sum stands at 900 with no
failed term), and read one record's raw `dom_dense` word
(op 118 — the per-record parent) yet never how many OWNED
natural bytes stand AT NATURAL DIMS in the document without an
op-118 scan. This sum resolves op 304 + op 301 == op 282 on
EVERY stamp (pinned 800+0==800 with one owned record adopted
img 7 nat 20x10 dec 5x8; 900+36==936 with the background record
itself stamp-failed at img_id 0 nat 9x1 dec 2x3 (ops 289/290/
294/295/296/300/301/302 climb beside it), restamped img 0,
adopted img 77 not-failed, at dec_w 0 / dec_h 0 (op 304 holds
at 900 beside op 294/295 falling), at nat_w 0 / nat_h 0
(op 304 holds at 900 beside op 301 falling to 0); 900+36==936
with an owned record restamped at dec_w 0 / dec_h 0 (op 297
falls to 1 beside it: op 304 holds at 900) / nat_w 0 / nat_h 0
(op 304 falls to 100 beside op 282 falling to 136); and
64+72==136 in chrome with the owned record failed img 11
nat 4x4 dec 2x6 and the background record at nat 6x3 dec 2x1;
the failed separation — a failed owned record still weighs
here at 900 while op 211 climbs to 2; the img_id separation —
restamping img 0 / adopting img 77 moves nothing here; the dec
separation — an owned record at dec 0x8 / 5x0 still weighs
here at 900 while op 297 falls to 1 beside it).
Probe-verified (probe-batch182.c/.log): fresh page 3 records
(idx0/idx1 owned dom_dense 11/12, idx2 ownerless NONE_U32),
chrome 2 records (idx0 owned 11, idx1 ownerless); op 304
answers 0 (fallback) pre-fix and would answer 0/0 fresh,
800/900 page and 64 chrome on the pinned stamps; companion ops
pinned per record (112-118) and in aggregate (288=1/1,
289=0/36/36/0/72, 290=0/24/24/0/8, 291=2/2/2/1,
292=0/800/900/100/64, 293=0/160/244/84/48,
294=0/0/1/0/1, 295=0/0/36/0/72, 296=0/0/24/0/8,
297=0/1/2/1/1, 298=0/800/900/100/64, 299=0/160/244/84/48,
300=0/0/1/1/0/1, 301=0/0/36/36/72, 302=0/0/24/0/8,
303=0/1/2/1/1, 251=0/1/2/3/2/2, 252=0/1/2/3/2/2,
211=0/1/2/1, 256=3/2/1/2);
reset answers 0 with op 118 at-length 0 (never NONE_U32);
reload re-registers the owned records unstamped at load.
Fresh cores with the own304 titles: page 1590 /
chrome 1495 (probe-batch182).
Note: the fix is built on RED `8bf7c85`. Op 304 is the
natural-charge twin closing the owned natural-gated natural
pair after batch 181's owned natural-gated count (op 303) —
this sum partitioning op 282 with op 301, the decoded-byte
owned twin as the next cell; it is not a duplicate dec-gated
cell. The judge is the new `ownnatb2` binary and Makefile rule
(batch 179 fixture pattern) — `make multidoc-test` wiring
included in the RED commit.
Ops 0-303 untouched. No `__hk_*` prim (#19, grep-verified:
0 matches for hokka_doc_state_op in host/js_prims.c).
Wired into multidoc-test via the new rule (RED judge
8bf7c85).

Verified (Linux, base 8bf7c85 RED): RED pre-fix
RESULT FAIL exit 1 (21 legs, judges-batch182a-red.log);
ownnatb2 RESULT PASS (targeted);
multidoc-test PASS (165 RESULT PASS legs incl.
ownnatb2 + core_snapshot, 0 FAIL;
dom `afd8f0618564a522`, scene `4ca1509b333d7406`, sem
`efd68a939062bed7` unchanged);
prior family re-runs PASS (bgnatb/bgnatc/bgdecb/
bgdecnat/bgdecdec/bgdecc/ownnatc/owndecdec/owndecnat/
owndecc/owndecb/ownnatb/ownimgcnt/bgimgcnt/totaldecc/
totaldecb/totaldecnatb/totalnatnatb);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (worktree-local
CARGO_TARGET_DIR=build/cargo-local rebuild);
page-click exit 0 (CLICKED OK); form-input ALL PASS;
pointer-selection RESULT: all checks passed;
citations PASS (2370 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch181 modulo duration/time).
Full regression_gate not re-run (pre-existing m2_net denial
failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch182*.log. #206 stays OPEN.
Not pushed to main.

Raw logs: raw/judges-batch182a-red.log,
raw/judges-batch182-ownnatb2.log,
raw/judges-batch182-multidoc.log,
raw/judges-batch182-v8.log,
raw/judges-batch182-pageclick.log, raw/judges-batch182-forminput.log,
raw/judges-batch182-pointersel.log, raw/judges-batch182-citations.log,
raw/judges-batch182-rg-help.log, raw/judges-batch182-rg-selftest.log,
raw/judges-batch182-wpt.log, raw/judges-batch182-wpt.json,
raw/judges-batch182-wpt.html, raw/run-batch182.log,
raw/probe-batch182.c/log, raw/run-batch182.py,
raw/gen-batch182.py, raw/gen-batch182-main.py,
raw/buildprobe-batch182.py, raw/gh-comment182.py.
raw/judges-batch182-<family>.log (18 prior-family re-runs).


## Batch 183 (#206): op 305 — owned natural-gated decoded bytes

Numeric op 305 on `hokka_doc_state_op` sums dec_w*dec_h*4 over
records with `dom_dense != NONE_U32` (4294967295 is never weighed
here) AND `nat_w != 0` AND `nat_h != 0` — the `<img>`-owned
records behind the natural gate, by decoded pixels — NO failed
term, NO img_id term, NO dec-nonzero terms (the decoded-charge
twin of `owned_natural_natural_image_bytes` op 304 inside the
natural-gated family, exactly as
`background_natural_decoded_image_bytes` op 302 twins
`background_natural_natural_image_bytes` op 301 inside the
ownerless family, partitioning op 283 with op 302).
Until op 305 a host auditing owned resources could weigh the
owned records by decoded pixels ungated (op 293 — the same
stamps weigh 244 there while weighing 84 here at nat_w 0, and
weigh 244 there while weighing 244 here at dec_w 0 riding the
product), weigh the ownerless records at natural dims by
decoded pixels (op 302 — the background record weighs 24 there
while never weighing here), weigh every record at natural
dims by decoded pixels (op 283 — the same stamps weigh 268
there while weighing 244 here), weigh the owned records by
natural pixels at natural dims (op 304 — the same stamps
weigh 900 there while weighing 244 here), count the failed
records (op 211 — a failed owned record raises it while this
sum stands at 244 with no failed term), and read one record's
raw `dom_dense` word (op 118 — the per-record parent) yet
never how many OWNED decoded bytes stand AT NATURAL DIMS in
the document without an op-118 scan. This sum resolves
op 305 + op 302 == op 283 on EVERY stamp (pinned 160+0==160
with one owned record adopted img 7 nat 20x10 dec 5x8;
244+24==268 with the background record itself stamp-failed at
img_id 0 nat 9x1 dec 2x3 (ops 289/290/294/295/296/300/301/302
climb beside it), restamped img 0, adopted img 77 not-failed,
at dec_w 0 / dec_h 0 (op 305 holds at 244 beside op 302
falling to its zero term), at nat_w 0 / nat_h 0 (op 305 holds
at 244 beside op 302 falling to 0); 244+24==268 with an owned
record restamped at dec_w 0 / dec_h 0 (op 305 falls to 84
beside op 283 falling to 108: op 297 falls to 1) / nat_w 0 /
nat_h 0 (op 305 falls to 84 beside op 283 falling to 108,
op 293 holding at 244); and 48+8==56 in chrome with the
owned record failed img 11 nat 4x4 dec 2x6 and the background
record at nat 6x3 dec 2x1; the failed separation — a failed
owned record still weighs here at 244 while op 211 climbs to
2; the img_id separation — restamping img 0 / adopting img 77
moves nothing here; the dec separation — an owned record at
dec 0x8 / 5x0 charges its zero term here at 84 while op 304
holds at 900 beside it).
Probe-verified (probe-batch183.c/.log): fresh page 3 records
(idx0/idx1 owned dom_dense 11/12, idx2 ownerless NONE_U32),
chrome 2 records (idx0 owned 11, idx1 ownerless); op 305
answers 0 (fallback) pre-fix and would answer 0/0 fresh,
160/244 page and 48 chrome on the pinned stamps; companion ops
pinned per record (112-118) and in aggregate (288=1/1,
289=0/36/36/0/72, 290=0/24/24/0/8, 291=2/2/2/1,
292=0/800/900/100/64, 293=0/160/244/84/48,
294=0/0/1/0/1, 295=0/0/36/0/72, 296=0/0/24/0/8,
297=0/1/2/1/1, 298=0/800/900/100/64, 299=0/160/244/84/48,
300=0/0/1/1/0/1, 301=0/0/36/36/72, 302=0/0/24/0/8,
303=0/1/2/1/1, 304=0/800/900/100/64,
251=0/1/2/3/2/2, 252=0/1/2/3/2/2, 211=0/1/2/1, 256=3/2/1/2,
280=0/800/900/136/136, 281=0/160/244/108/56,
282=0/800/936/136/136, 283=0/160/268/108/56);
reset answers 0 with op 118 at-length 0 (never NONE_U32);
reload re-registers the owned records unstamped at load.
Fresh cores with the own305 titles: page 1590 /
chrome 1495 (probe-batch183).
Note: the fix is built on RED `782c85b`. Op 305 is the
decoded-charge twin closing the owned natural-gated decoded
pair after batch 182's owned natural-gated natural bytes
(op 304) — this sum partitioning op 283 with op 302; it is not
a duplicate dec-gated cell. The judge is the new `ownnatdecb`
binary and Makefile rule (batch 180 fixture pattern,
transposed from `bgdecb`) — `make multidoc-test` wiring
included in the RED commit.
Ops 0-304 untouched. No `__hk_*` prim (#19, grep-verified:
0 matches for hokka_doc_state_op in host/js_prims.c).
Wired into multidoc-test via the new rule (RED judge
782c85b).

Verified (Linux, base 782c85b RED): RED pre-fix
RESULT FAIL exit 1 (21 legs, judges-batch183a-red.log);
ownnatdecb RESULT PASS (targeted);
multidoc-test PASS (166 RESULT PASS legs incl.
ownnatdecb + core_snapshot, 0 FAIL;
dom `afd8f0618564a522`, scene `4ca1509b333d7406`, sem
`efd68a939062bed7` unchanged);
prior family re-runs PASS (ownnatb2/bgnatb/bgnatc/bgdecb/
bgdecnat/bgdecdec/bgdecc/ownnatc/owndecdec/owndecnat/
owndecc/owndecb/ownnatb/ownimgcnt/bgimgcnt/totaldecc/
totaldecb/totaldecnatb/totalnatnatb);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (worktree-local
CARGO_TARGET_DIR=build/cargo-local rebuild);
page-click exit 0 (CLICKED OK); form-input ALL PASS;
pointer-selection RESULT: all checks passed;
citations PASS (2377 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch182 modulo duration/time).
Full regression_gate not re-run (pre-existing m2_net denial
failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch183*.log. #206 stays OPEN.
Not pushed to main.

Raw logs: raw/judges-batch183a-red.log,
raw/judges-batch183-ownnatdecb.log,
raw/judges-batch183-multidoc.log,
raw/judges-batch183-v8.log,
raw/judges-batch183-pageclick.log, raw/judges-batch183-forminput.log,
raw/judges-batch183-pointersel.log, raw/judges-batch183-citations.log,
raw/judges-batch183-rg-help.log, raw/judges-batch183-rg-selftest.log,
raw/judges-batch183-wpt.log, raw/judges-batch183-wpt.json,
raw/judges-batch183-wpt.html, raw/run-batch183.log,
raw/probe-batch183.c/log, raw/run-batch183.py,
raw/gen-batch183.py, raw/gen-batch183-main.py,
raw/buildprobe-batch183.py, raw/gh-comment183.py.
raw/judges-batch183-<family>.log (19 prior-family re-runs).


## Batch 184 (#206): op 306 — background both-gated count

Numeric op 306 on `hokka_doc_state_op` counts records with
`dom_dense == NONE_U32` (ownerless only) AND `nat_w != 0` AND
`nat_h != 0` AND `dec_w != 0` AND `dec_h != 0` — the CSS
background-image resources behind the both gate — NO failed
term, NO img_id term (the both-gated count twin of
`background_image_count` op 288 on the ownerless gate, exactly
as op 300 twins op 288 on the nat gate and op 294 twins it on
the dec gate; this count twins op 300 on the dec gate,
opening the both-dims family after the natural-gated family
closed at batch 183).
Until op 306 a host auditing background resources could count
the ownerless records ungated (op 288 — the same stamps count
1 there while counting 0 here at dec_w 0), count them at
natural dims (op 300 — count 1 there while counting 0 here at
dec_w 0), count them at decoded dims (op 294 — count 1 there
while counting 0 here at nat_w 0), count every record at both
dims (op 253 — count 3 there while counting 1 here), weigh
every record at both dims (op 254 — weigh 936 there while
counting 1 here), count the failed records (op 211 — a failed
background record raises it while this count stands at 1 with
no failed term), and read one record's raw `dom_dense` word
(op 118 — the per-record parent) yet never how many
OWNERLESS records stand AT BOTH DIMS in the document without
an op-118 scan. This count resolves op 306 + ownedBothScan ==
op 253 on EVERY stamp (pinned 0+1==1 with one owned record
adopted img 7 nat 20x10 dec 5x8; 1+2==3 with the background
record itself stamp-failed at img_id 0 nat 9x1 dec 2x3 (ops
289/290/294/295/296/300 climb beside it), restamped img 0,
adopted img 77 not-failed, at dec_w 0 / dec_h 0 (op 306 falls
to 0 beside op 253 falling to 2 while op 300 holds at 1 —
the dec separation), at nat_w 0 / nat_h 0 (op 306 holds at 0
beside op 294 holding at 1 — the nat separation); 1+1==2 with
an owned record restamped at dec_w 0 / dec_h 0 (op 306 holds
beside op 253 falling to 2: op 297 falls to 1) / nat_w 0 /
nat_h 0 (op 306 holds beside op 253 falling to 2); and
1+1==2 in chrome with the owned record failed img 11 nat
4x4 dec 2x6 and the background record at nat 6x3 dec 2x1;
the failed separation — a failed background record still
counts here at 1 while op 211 climbs to 2; the img_id
separation — restamping img 0 / adopting img 77 moves
nothing here).
Probe-verified (probe-batch184.c/.log): fresh page 3 records
(idx0/idx1 owned dom_dense 11/12, idx2 ownerless NONE_U32),
chrome 2 records (idx0 owned 11, idx1 ownerless); op 306
answers 0 (fallback) pre-fix and would answer 0/0 fresh,
0/1 page and 1 chrome on the pinned stamps; companion ops
pinned per record (112-118) and in aggregate (253=0/1/2/3/2/2/2/2/2,
254=0/800/900/936/900/900/136/136/136,
255=0/160/244/268/244/244/108/108/56,
288=1/1, 289=0/36/36/0/72, 290=0/24/24/0/8,
294=0/0/1/0/1, 300=0/0/1/1/0/1,
211=0/1/2/1, 256=3/2/1/2);
reset answers 0 with op 118 at-length 0 (never NONE_U32);
reload re-registers the ownerless record unstamped at load.
Fresh cores with the bg306 titles: page 1589 /
chrome 1494 (probe-batch184).
Note: the fix is built on RED `5559e29`. Op 306 is the
both-gated count twin opening the both-dims family after
batch 183 closed the natural-gated family (ops 300-305) —
this count partitioning op 253 with the owned-both scan; the
both-gated natural/decoded byte twins and the owned twin
are the next cells. The judge is the new `bgbothc` binary
and Makefile rule (batch 178 fixture pattern, transposed
from `bgnatc`) — `make multidoc-test` wiring included in
the RED commit.
Ops 0-305 untouched. No `__hk_*` prim (#19, grep-verified:
0 matches for hokka_doc_state_op in host/js_prims.c).
Wired into multidoc-test via the new rule (RED judge
5559e29).

Verified (Linux, base 5559e29 RED): RED pre-fix
RESULT FAIL exit 1 (15 legs, judges-batch184a-red.log);
bgbothc RESULT PASS (targeted);
multidoc-test PASS (167 RESULT PASS legs incl.
bgbothc + core_snapshot, 0 FAIL;
dom `afd8f0618564a522`, scene `4ca1509b333d7406`, sem
`efd68a939062bed7` unchanged);
prior family re-runs PASS (ownnatdecb/ownnatb2/bgnatb/
bgnatc/bgdecb/bgdecnat/bgdecdec/bgdecc/ownnatc/
owndecdec/owndecnat/owndecc/owndecb/ownnatb/ownimgcnt/
bgimgcnt/totaldecc/totaldecb/totaldecnatb/totalnatnatb);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (worktree-local
CARGO_TARGET_DIR=build/cargo-local rebuild);
page-click exit 0 (CLICKED OK); form-input ALL PASS;
pointer-selection RESULT: all checks passed;
citations PASS (2384 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch183 modulo duration/time).
Full regression_gate not re-run (pre-existing m2_net denial
failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch184*.log. #206 stays OPEN.
Not pushed to main.

Raw logs: raw/judges-batch184a-red.log,
raw/judges-batch184-bgbothc.log,
raw/judges-batch184-multidoc.log,
raw/judges-batch184-v8.log,
raw/judges-batch184-pageclick.log, raw/judges-batch184-forminput.log,
raw/judges-batch184-pointersel.log, raw/judges-batch184-citations.log,
raw/judges-batch184-rg-help.log, raw/judges-batch184-rg-selftest.log,
raw/judges-batch184-wpt.log, raw/judges-batch184-wpt.json,
raw/judges-batch184-wpt.html, raw/run-batch184.log,
raw/probe-batch184.c/log, raw/run-batch184.py,
raw/gen-batch184.py, raw/gen-batch184-main.py,
raw/gen-batch184-probe.py,
raw/buildprobe-batch184.py, raw/gh-comment184.py.
raw/judges-batch184-<family>.log (20 prior-family re-runs).


## Batch 185 (#206): op 307 — background both-gated natural bytes

Numeric op 307 on `hokka_doc_state_op` sums nat_w*nat_h*4 over
records with `dom_dense == NONE_U32` (ownerless only) AND
`nat_w != 0` AND `nat_h != 0` AND `dec_w != 0` AND
`dec_h != 0` — the CSS background-image resources behind the
both gate — NO failed term, NO img_id term (the both-gated
natural-bytes twin of `total_both_natural_image_bytes` op 254
on the ownerless gate, exactly as op 306 twins op 253 on the
count; this sum twins op 306 on the charge).
Until op 307 a host auditing background resources could count
the ownerless records at both dims (op 306 — count 1 while
weighing 36 here), weigh them ungated by natural pixels
(op 289 — weigh 36 there while weighing 0 here at dec_w 0),
weigh them at natural dims by natural pixels (op 301 — weigh
36 there while weighing 0 here at dec_w 0), weigh them at
decoded dims by natural pixels (op 295 — weigh 36 there while
weighing 0 here at nat_w 0), weigh every record at both dims
(op 254 — weigh 936 there while weighing 36 here), count the
failed records (op 211 — a failed background record raises it
while this sum stands at 36 with no failed term), and read
one record's raw `dom_dense` word (op 118 — the per-record
parent) yet never how many OWNERLESS natural bytes stand AT
BOTH DIMS in the document without an op-118 scan. This sum
resolves op 307 + ownedBothNaturalBytes(scan) == op 254 on
EVERY stamp (pinned 0+800==800 with one owned record adopted
img 7 nat 20x10 dec 5x8; 36+900==936 with the background
record itself stamp-failed at img_id 0 nat 9x1 dec 2x3 (ops
289/290/294/295/296/300/301/306 climb beside it), restamped
img 0, adopted img 77 not-failed, at dec_w 0 / dec_h 0
(op 307 falls to 0 beside op 254 falling to 900 while op 301
holds at 36 — the dec separation), at nat_w 0 / nat_h 0
(op 307 holds at 0 beside op 294 holding at 1); 36+100==136
with an owned record restamped at dec_w 0 / dec_h 0 /
nat_w 0 / nat_h 0 (op 307 holds beside op 254 falling to
136: ops 297/298 fall); and 72+64==136 in chrome with the
owned record failed img 11 nat 4x4 dec 2x6 and the
background record at nat 6x3 dec 2x1; the failed separation
— a failed background record still weighs here at 36 while
op 211 climbs to 2; the img_id separation — restamping
img 0 / adopting img 77 moves nothing here; the charge
separation — op 306 counts 1 there while weighing 36 here).
Probe-verified (probe-batch185.c/.log, 0 MISMATCH): fresh
page 3 records (idx0/idx1 owned dom_dense 11/12, idx2
ownerless NONE_U32), chrome 2 records (idx0 owned 11,
idx1 ownerless); op 307 answers 0 (fallback) pre-fix and
would answer 0/0 fresh, 0/36 page and 72 chrome on the
pinned stamps; companion ops pinned per record (112-118)
and in aggregate (253=0/1/2/3/2/2/2/2/2,
254=0/800/900/936/900/900/136/136/136,
255=0/160/244/268/244/244/108/108/56,
289=0/36/36/0/72, 290=0/24/24/0/8,
294=0/0/1/0/1, 295=0/36/36/0/72,
300=0/0/1/1/0/1, 301=0/36/36/36/72,
306=0/0/1/1/0/1, 211=0/1/2/1, 256=3/2/1/2);
reset answers 0 with op 118 at-length 0 (never NONE_U32);
reload re-registers the ownerless record unstamped at load.
Fresh cores with the bg307 titles: page 1589 /
chrome 1494 (probe-batch185).
Note: the fix is built on RED `f70d3d4`. Op 307 is the
both-gated natural-bytes twin after batch 184 (op 306 count)
— this sum partitioning op 254 with the owned-both-natural-
bytes scan; the both-gated decoded-bytes twin (scan value 24
page / 8 chrome, probe-verified) and the owned twin are the
next cells. The judge is the new `bgbothnb` binary and
Makefile rule (batch 184 fixture pattern, transposed from
`bgbothc`) — `make multidoc-test` wiring included in the RED
commit.
Ops 0-306 untouched. No `__hk_*` prim (#19, grep-verified:
0 matches for hokka_doc_state_op in host/js_prims.c).
Wired into multidoc-test via the new rule (RED judge
f70d3d4).

Verified (Linux, base f70d3d4 RED): RED pre-fix
RESULT FAIL exit 1 (15 legs, judges-batch185a-red.log);
bgbothnb RESULT PASS (targeted);
multidoc-test PASS (168 RESULT PASS legs incl.
bgbothnb + core_snapshot, 0 FAIL);
prior family re-runs PASS (bgbothc/ownnatdecb/ownnatb2/
bgnatb/bgnatc/bgdecb/bgdecnat/bgdecdec/bgdecc/ownnatc/
owndecdec/owndecnat/owndecc/owndecb/ownnatb/ownimgcnt/
bgimgcnt/totaldecc/totaldecb/totaldecnatb/totalnatnatb);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (worktree-local
CARGO_TARGET_DIR=build/cargo-local rebuild);
page-click exit 0 (CLICKED OK); form-input ALL PASS;
pointer-selection RESULT: all checks passed;
citations PASS (2391 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch184 modulo duration/time).
Full regression_gate not re-run (pre-existing m2_net denial
failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch185*.log. #206 stays OPEN.
Not pushed to main.

Raw logs: raw/judges-batch185a-red.log,
raw/judges-batch185-bgbothnb.log,
raw/judges-batch185-multidoc.log,
raw/judges-batch185-v8.log,
raw/judges-batch185-pageclick.log, raw/judges-batch185-forminput.log,
raw/judges-batch185-pointersel.log, raw/judges-batch185-citations.log,
raw/judges-batch185-rg-help.log, raw/judges-batch185-rg-selftest.log,
raw/judges-batch185-wpt.log, raw/judges-batch185-wpt.json,
raw/judges-batch185-wpt.html, raw/run-batch185.log,
raw/probe-batch185.c/log, raw/run-batch185.py,
raw/gen-batch185.py, raw/gen-batch185-main.py,
raw/buildprobe-batch185.py, raw/gh-comment185.py.
raw/judges-batch185-<family>.log (21 prior-family re-runs).


## Batch 186 (#206): op 308 — background both-gated decoded bytes

Numeric op 308 on `hokka_doc_state_op` sums dec_w*dec_h*4 over
records with `dom_dense == NONE_U32` (ownerless only) AND
`nat_w != 0` AND `nat_h != 0` AND `dec_w != 0` AND
`dec_h != 0` — the CSS background-image resources behind the
both gate — NO failed term, NO img_id term (the both-gated
decoded-bytes twin of `total_both_decoded_image_bytes` op 255
on the ownerless gate, exactly as op 307 twins op 254 on the
natural-bytes charge; this sum twins op 307 on the charge).
Until op 308 a host auditing background resources could count
the ownerless records at both dims (op 306 — count 1 while
weighing 24 here), weigh them by natural pixels (op 307 —
weigh 36 there while weighing 24 here), weigh them ungated
at decoded dims (op 290 — weigh 24 there while weighing 0
here at nat_w 0), weigh them at natural dims by decoded
pixels (op 302 — weigh 24 there while weighing 0 here at
nat_w 0), weigh them at decoded dims by decoded pixels
(op 296 — weigh 24 there while weighing 0 here at nat_w 0),
weigh every record at both dims at decoded dims (op 255 —
weigh 268 there while weighing 24 here), count the failed
records (op 211 — a failed background record raises it while
this sum stands at 24 with no failed term), and read one
record's raw `dom_dense` word (op 118 — the per-record
parent) yet never how many OWNERLESS decoded bytes stand AT
BOTH DIMS in the document without an op-118 scan. This sum
resolves op 308 + ownedBothDecodedBytes(scan) == op 255 on
EVERY stamp (pinned 0+160==160 with one owned record adopted
img 7 nat 20x10 dec 5x8; 24+244==268 with the background
record itself stamp-failed at img_id 0 nat 9x1 dec 2x3 (ops
289/290/294/295/296/300/301/302/306/307 climb beside it),
restamped img 0, adopted img 77 not-failed, at dec_w 0 /
dec_h 0 (op 308 falls to 0 beside op 255 falling to 244
while op 301 holds at 36 — the dec separation), at nat_w 0 /
nat_h 0 (op 308 holds at 0 beside op 290/op 296 holding at
24 — the nat separation); 24+84==108 with an owned record
restamped at dec_w 0 / dec_h 0 / nat_w 0 / nat_h 0 (op 308
holds beside op 255 falling to 108: op 297 falls); and
8+48==56 in chrome with the owned record failed img 11
nat 4x4 dec 2x6 and the background record at nat 6x3
dec 2x1; the failed separation — a failed background
record still weighs here at 24 while op 211 climbs to 2;
the img_id separation — restamping img 0 / adopting img 77
moves nothing here; the charge separation — op 307 weighs
36 there on the natural charge while weighing 24 here on
the same gate).
Probe-verified (probe-batch186.c/.log, 0 MISMATCH): fresh
page 3 records (idx0/idx1 owned dom_dense 11/12, idx2
ownerless NONE_U32), chrome 2 records (idx0 owned 11,
idx1 ownerless); op 308 answers 0 (fallback) pre-fix and
would answer 0/0 fresh, 0/24 page and 8 chrome on the
pinned stamps; companion ops pinned per record (112-118)
and in aggregate (253=0/1/2/3/2/2/2/2/2,
254=0/800/900/936/900/900/136/136/136,
255=0/160/244/268/244/244/108/108/56,
289=0/36/36/0/72, 290=0/24/24/0/8,
294=0/0/1/0/1, 295=0/36/36/0/72,
296=0/24/24/24/8, 300=0/0/1/1/0/1,
301=0/36/36/36/72, 302=0/24/24/0/8,
306=0/0/1/1/0/1, 307=0/36/36/0/72,
211=0/1/2/1, 256=3/2/1/2);
reset answers 0 with op 118 at-length 0 (never NONE_U32);
reload re-registers the ownerless record unstamped at load.
Fresh cores with the bg308 titles: page 1589 /
chrome 1494 (probe-batch186).
Note: the fix is built on RED `1925a9a`. Op 308 is the
both-gated decoded-bytes twin after batch 185 (op 307
natural bytes) — this sum partitioning op 255 with the
owned-both-decoded-bytes scan; the owned twin is the next
cell. The judge is the new `bgbothdb` binary and
Makefile rule (batch 185 fixture pattern, transposed from
`bgbothnb`) — `make multidoc-test` wiring included in the RED
commit.
Ops 0-307 untouched. No `__hk_*` prim (#19, grep-verified:
0 matches for hokka_doc_state_op in host/js_prims.c).
Wired into multidoc-test via the new rule (RED judge
1925a9a).

Verified (Linux, base 1925a9a RED): RED pre-fix
RESULT FAIL exit 1 (15 legs, judges-batch186a-red.log);
bgbothdb RESULT PASS (targeted);
multidoc-test PASS (169 RESULT PASS legs incl.
bgbothdb + core_snapshot, 0 FAIL);
prior family re-runs PASS (bgbothnb/bgbothc/ownnatdecb/
ownnatb2/bgnatb/bgnatc/bgdecb/bgdecnat/bgdecdec/bgdecc/
ownnatc/owndecdec/owndecnat/owndecc/owndecb/ownnatb/
ownimgcnt/bgimgcnt/totaldecc/totaldecb/totaldecnatb/
totalnatnatb);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (worktree-local
CARGO_TARGET_DIR=build/cargo-local rebuild);
page-click exit 0 (CLICKED OK); form-input ALL PASS;
pointer-selection RESULT: all checks passed;
citations PASS (2398 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch185 modulo duration/time).
Full regression_gate not re-run (pre-existing m2_net denial
failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch186*.log. #206 stays OPEN.
Not pushed to main.

Raw logs: raw/judges-batch186a-red.log,
raw/judges-batch186-bgbothdb.log,
raw/judges-batch186-multidoc.log,
raw/judges-batch186-v8.log,
raw/judges-batch186-pageclick.log, raw/judges-batch186-forminput.log,
raw/judges-batch186-pointersel.log, raw/judges-batch186-citations.log,
raw/judges-batch186-rg-help.log, raw/judges-batch186-rg-selftest.log,
raw/judges-batch186-wpt.log, raw/judges-batch186-wpt.json,
raw/judges-batch186-wpt.html, raw/run-batch186.log,
raw/probe-batch186.c/log, raw/run-batch186.py,
raw/gen-batch186.py,
raw/buildprobe-batch186.py, raw/gh-comment186.py.
raw/judges-batch186-<family>.log (22 prior-family re-runs).


## Batch 187 (#206): op 309 — owned both-gated count

Numeric op 309 on `hokka_doc_state_op` counts records with
`dom_dense != NONE_U32` (owned only) AND `nat_w != 0` AND
`nat_h != 0` AND `dec_w != 0` AND `dec_h != 0` — the
`<img>`-owned records behind the both gate — NO failed term,
NO img_id term (the both-gated count twin of
`total_both_image_count` op 253 on the owned gate, exactly
as op 306 twins op 253 on the ownerless gate; this count
twins op 306 on the owned gate).
Until op 309 a host auditing owned resources could count
the owned records ungated (op 291 — count 2 there while
counting 1 here at an owned dec_w 0), count the owned
records at decoded dims (op 297 — count 2 there while
counting 1 here at nat_w 0), count the owned records at
natural dims (op 303 — count 2 there while counting 1 here
at dec_w 0), count the ownerless records at both dims
(op 306 — count 1 there while counting 2 here), count every
record at both dims (op 253 — count 3 there while counting
2 here), weigh every record at both dims by natural pixels
(op 254 — weigh 936 there while counting 2 here), count the
failed records (op 211 — a failed owned record raises it
while this count stands at 2 with no failed term), and read
one record's raw `dom_dense` word (op 118 — the per-record
parent) yet never how many OWNED records stand AT BOTH DIMS
in the document without an op-118 scan. This count resolves
op 309 + op 306 == op 253 on EVERY stamp (pinned 1+0==1
with one owned record adopted img 7 nat 20x10 dec 5x8;
2+1==3 with the background record itself stamp-failed at
img_id 0 nat 9x1 dec 2x3 (ops 289/290/294/300/301/302/307/308
climb beside it), restamped img 0, adopted img 77
not-failed, at bg dec_w 0 / dec_h 0 (op 309 holds at 2
beside op 253 falling to 2 while op 306 falls to 0 — the bg
separation), at bg nat_w 0 / nat_h 0 (op 309 holds at 2
beside op 253 falling to 2); 1+1==2 with an owned record
restamped at dec_w 0 / dec_h 0 / nat_w 0 / nat_h 0 (op 309
falls beside op 253 falling to 2: op 306 holds at 1, op 303
holds at 2 at dec stamps, op 297 holds at 2 at nat stamps);
and 1+1==2 in chrome with the owned record failed img 11
nat 4x4 dec 2x6 and the background record at nat 6x3
dec 2x1; the failed separation — a failed owned record
still counts here at 2 while op 211 climbs to 2; the img_id
separation — restamping img 0 / adopting img 77 moves
nothing here; the gate separation — op 306 counts 1 there
on the ownerless gate while counting 2 here on the owned
gate).
Probe-verified (probe-batch187.c/.log, 0 MISMATCH): fresh
page 3 records (idx0/idx1 owned dom_dense 11/12, idx2
ownerless NONE_U32), chrome 2 records (idx0 owned 11,
idx1 ownerless); op 309 answers 0 (fallback) pre-fix and
would answer 0/0 fresh, 1/2 page and 1 chrome on the
pinned stamps; companion ops pinned per record (112-118)
and in aggregate (253=0/1/2/3/2/2/2/2/2,
254=0/800/900/936/900/900/136/136/136,
255=0/160/244/268/244/244/108/108/56,
289=0/36/36/0/72, 290=0/24/24/0/8,
294=0/0/1/0/1, 295=0/36/36/0/72,
296=0/24/24/24/8, 300=0/0/1/1/0/1,
301=0/36/36/36/72, 302=0/24/24/0/8,
303=0/1/2/2/2/1/2, 306=0/0/1/1/0/1,
307=0/36/36/0/72, 308=0/24/24/0/8,
297=0/1/2/2/1/2, 211=0/1/2/1, 256=3/2/1/2);
reset answers 0 with op 118 at-length 0 (never NONE_U32);
reload re-registers the owned records unstamped at load.
Fresh cores with the bg309 titles: page 1589 /
chrome 1494 (probe-batch187).
Note: the fix is built on RED `e48010b`. Op 309 is the
owned-gate both-gated count after batch 186 (op 308
ownerless decoded bytes) — this count partitioning op 253
with op 306; the owned natural-bytes twin is the next
cell. The judge is the new `ownbothc` binary and
Makefile rule (batch 184 fixture pattern, transposed from
`bgbothc`) — `make multidoc-test` wiring included in the RED
commit.
Ops 0-308 untouched. No `__hk_*` prim (#19, grep-verified:
0 matches for hokka_doc_state_op in host/js_prims.c).
Wired into multidoc-test via the new rule (RED judge
e48010b).

Verified (Linux, base e48010b RED): RED pre-fix
RESULT FAIL exit 1 (21 legs, judges-batch187a-red.log);
ownbothc RESULT PASS (targeted);
multidoc-test PASS (170 RESULT PASS legs incl.
ownbothc + core_snapshot, 0 FAIL);
prior family re-runs PASS (bgbothdb/bgbothnb/bgbothc/
ownnatdecb/ownnatb2/bgnatb/bgnatc/bgdecb/bgdecnat/
bgdecdec/bgdecc/ownnatc/owndecdec/owndecnat/owndecc/
owndecb/ownnatb/ownimgcnt/bgimgcnt/totaldecc/totaldecb/
totaldecnatb/totalnatnatb);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (worktree-local
CARGO_TARGET_DIR=build/cargo-local rebuild);
page-click exit 0 (CLICKED OK); form-input ALL PASS;
pointer-selection RESULT: all checks passed;
citations PASS (2405 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch186 modulo duration/time).
Full regression_gate not re-run (pre-existing m2_net denial
failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch187*.log. #206 stays OPEN.
Not pushed to main.

Raw logs: raw/judges-batch187a-red.log,
raw/judges-batch187-ownbothc.log,
raw/judges-batch187-multidoc.log,
raw/judges-batch187-v8.log,
raw/judges-batch187-pageclick.log, raw/judges-batch187-forminput.log,
raw/judges-batch187-pointersel.log, raw/judges-batch187-citations.log,
raw/judges-batch187-rg-help.log, raw/judges-batch187-rg-selftest.log,
raw/judges-batch187-wpt.log, raw/judges-batch187-wpt.json,
raw/judges-batch187-wpt.html, raw/run-batch187.log,
raw/probe-batch187.c/log, raw/run-batch187.py,
raw/gen-batch187.py, raw/fixgen-batch187.py,
raw/buildprobe-batch187.py, raw/gh-comment187.py.
raw/judges-batch187-<family>.log (23 prior-family re-runs).


## Batch 188 (#206): op 310 — owned both-gated natural bytes

Numeric op 310 on `hokka_doc_state_op` sums nat_w*nat_h*4 over
records with `dom_dense != NONE_U32` (owned only) AND
`nat_w != 0` AND `nat_h != 0` AND `dec_w != 0` AND
`dec_h != 0` — the `<img>`-owned records behind the both gate,
by natural pixels — NO failed term, NO img_id term (the
both-gated natural-bytes twin of `total_both_natural_image_bytes`
op 254 on the owned gate, exactly as op 307 twins op 254 on the
ownerless gate; this sum twins op 309 on the charge).
Until op 310 a host auditing owned resources could count the
owned records at both dims (op 309 — count 2 there while
weighing 900 here), weigh the owned records at natural dims by
natural pixels (op 304 — weigh 900 there while weighing 100
here at an owned dec_w 0), weigh the owned records at decoded
dims by natural pixels (op 298 — weigh 100 there while weighing
900 here at both dims), weigh the owned records ungated by
natural pixels (op 292 — weigh 900 there while weighing 100
here at dec_w 0), weigh the ownerless records at both dims by
natural pixels (op 307 — weigh 36 there while weighing 900
here), weigh every record at both dims by natural pixels
(op 254 — weigh 936 there while weighing 900 here), count the
failed records (op 211 — a failed owned record raises it while
this sum stands at 900 with no failed term), and read one
record's raw `dom_dense` word (op 118 — the per-record parent)
yet never how many OWNED natural bytes stand AT BOTH DIMS in
the document without an op-118 scan. This sum resolves
op 310 + op 307 == op 254 on EVERY stamp (pinned 800+0==800 on
the adopted-owned stamp, 900+36==936 with the background record
itself stamp-failed at img_id 0 nat 9x1 dec 2x3 (ops 289/290/
294/300/301/302/306/308/309 climb beside it), restamped img 0,
adopted img 77 not-failed, at bg dec_w 0 / dec_h 0 / nat_w 0 /
nat_h 0 (op 310 holds at 900 beside op 254 falling to 900 while
op 307 falls to 0), 100+36==136 with an owned record restamped
at dec_w 0 / dec_h 0 / nat_w 0 / nat_h 0 (op 310 falls beside
op 254 falling to 136: op 307 holds at 36, op 304 holds at 900
at dec stamps, op 309 falls to 1); and 64+72==136 in chrome
with the owned record failed img 11 nat 4x4 dec 2x6 and the
background record at nat 6x3 dec 2x1; the failed separation —
a failed owned record still weighs here at 900 while op 211
climbs to 2; the img_id separation — restamping img 0 /
adopting img 77 moves nothing here; the gate separation —
op 307 weighs 36 there on the ownerless gate while weighing
900 here on the owned gate).
Probe-verified (probe-batch188.c/.log, 0 MISMATCH): fresh page
3 records (idx0/idx1 owned dom_dense 11/12, idx2 ownerless
NONE_U32), chrome 2 records (idx0 owned 11, idx1 ownerless);
op 310 answers 0 (fallback) pre-fix and would answer 0/0 fresh,
800/900 page and 64 chrome on the pinned stamps; companion ops
pinned per record (112-118) and in aggregate (254=0/800/900/
936/900/900/136/136/136, 255=0/160/244/268/244/244/108/108/56,
289=0/36/36/0/72, 290=0/24/24/0/8, 294=0/0/1/0/1,
295=0/36/36/0/72, 296=0/24/24/24/8, 300=0/0/1/1/0/1,
301=0/36/36/36/72, 302=0/24/24/0/8,
303=0/1/2/2/2/1/2, 306=0/0/1/1/0/1,
307=0/36/36/0/72, 308=0/24/24/0/8,
304=0/800/900/900/100/900, 298=0/800/900/900/100/900,
309=0/1/2/2/1/2, 297=0/1/2/2/1/2, 211=0/1/2/1, 256=3/2/1/2);
reset answers 0 with op 118 at-length 0 (never NONE_U32);
reload re-registers the owned records unstamped at load.
Fresh cores with the bg310 titles: page 1589 /
chrome 1494 (probe-batch188).
Note: the fix is built on RED `727e12e`. Op 310 is the
owned-gate both-gated natural bytes after batch 187 (op 309
owned both-gated count) — this sum partitioning op 254 with
op 307; the owned decoded-bytes twin is the next cell. The
judge is the new `ownbothnb` binary and Makefile rule
(batch 187 fixture pattern, transposed from `ownbothc`
charge) — `make multidoc-test` wiring included in the RED
commit.
Ops 0-309 untouched. No `__hk_*` prim (#19, grep-verified:
0 matches for hokka_doc_state_op in host/js_prims.c).
Wired into multidoc-test via the new rule (RED judge
727e12e).

Verified (Linux, base 727e12e RED): RED pre-fix
RESULT FAIL exit 1 (21 legs, judges-batch188a-red.log);
ownbothnb RESULT PASS (targeted);
multidoc-test PASS (171 RESULT PASS legs incl.
ownbothnb + core_snapshot, 0 FAIL);
prior family re-runs PASS (ownbothc/bgbothdb/bgbothnb/
bgbothc/ownnatdecb/ownnatb2/bgnatb/bgnatc/bgdecb/bgdecnat/
bgdecdec/bgdecc/ownnatc/owndecdec/owndecnat/owndecc/
owndecb/ownnatb/ownimgcnt/bgimgcnt/totaldecc/totaldecb/
totaldecnatb/totalnatnatb);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (worktree-local
CARGO_TARGET_DIR=build/cargo-local rebuild);
page-click exit 0 (CLICKED OK); form-input ALL PASS;
pointer-selection RESULT: all checks passed;
citations PASS (2412 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch187 modulo duration/time).
Full regression_gate not re-run (pre-existing m2_net denial
failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch188*.log. #206 stays OPEN.
Not pushed to main.

Raw logs: raw/judges-batch188a-red.log,
raw/judges-batch188-ownbothnb.log,
raw/judges-batch188-multidoc.log,
raw/judges-batch188-v8.log,
raw/judges-batch188-pageclick.log, raw/judges-batch188-forminput.log,
raw/judges-batch188-pointersel.log, raw/judges-batch188-citations.log,
raw/judges-batch188-rg-help.log, raw/judges-batch188-rg-selftest.log,
raw/judges-batch188-wpt.log, raw/judges-batch188-wpt.json,
raw/judges-batch188-wpt.html, raw/run-batch188.log,
raw/probe-batch188.c/log, raw/run-batch188.py,
raw/gen-batch188.py, raw/gen-batch188b.py, raw/gen-batch188c.py,
raw/gen-batch188d.py, raw/mkgen-batch188.py,
raw/buildprobe-batch188.py, raw/gh-comment188.py.
raw/judges-batch188-<family>.log (24 prior-family re-runs).


## Batch 189 (#206): op 311 — owned both-gated decoded bytes

Numeric op 311 on `hokka_doc_state_op` sums dec_w*dec_h*4 over
records with `dom_dense != NONE_U32` (owned only) AND
`nat_w != 0` AND `nat_h != 0` AND `dec_w != 0` AND
`dec_h != 0` — the `<img>`-owned records behind the both gate,
by decoded pixels — NO failed term, NO img_id term (the
both-gated decoded-bytes twin of `total_both_decoded_image_bytes`
op 255 on the owned gate, exactly as op 308 twins op 255 on the
ownerless gate; this sum twins op 310 on the charge).
Until op 311 a host auditing owned resources could count the
owned records at both dims (op 309 — count 2 there while
weighing 244 here), weigh the owned records at both dims by
natural pixels (op 310 — weigh 900 there while weighing 244
here), weigh the owned records at natural dims by decoded
pixels (op 305 — weigh 244 there while weighing 84 here at an
owned dec_w 0), weigh the owned records at decoded dims by
decoded pixels (op 299 — weigh 244 there while weighing 84
here at nat_w 0), weigh the ownerless records at both dims by
decoded pixels (op 308 — weigh 24 there while weighing 244
here), weigh every record at both dims by decoded pixels
(op 255 — weigh 268 there while weighing 244 here), count the
failed records (op 211 — a failed owned record raises it while
this sum stands at 244 with no failed term), and read one
record's raw `dom_dense` word (op 118 — the per-record parent)
yet never how many OWNED decoded bytes stand AT BOTH DIMS in
the document without an op-118 scan. This sum resolves
op 311 + op 308 == op 255 on EVERY stamp (pinned 160+0==160 on
the adopted-owned stamp, 244+24==268 with the background record
itself stamp-failed at img_id 0 nat 9x1 dec 2x3 (ops 289/290/
294/300/301/302/306/307/310 climb beside it), restamped img 0,
adopted img 77 not-failed, at bg dec_w 0 / dec_h 0 / nat_w 0 /
nat_h 0 (op 311 holds at 244 beside op 255 falling to 244 while
op 308 falls to 0), 84+24==108 with an owned record restamped
at dec_w 0 / dec_h 0 / nat_w 0 / nat_h 0 (op 311 falls beside
op 255 falling to 108: op 308 holds at 24, op 305 falls to 84
at dec stamps, op 299 holds at 244 at nat stamps, op 309 falls
to 1); and 48+8==56 in chrome
with the owned record failed img 11 nat 4x4 dec 2x6 and the
background record at nat 6x3 dec 2x1; the failed separation —
a failed owned record still weighs here at 244 while op 211
climbs to 2; the img_id separation — restamping img 0 /
adopting img 77 moves nothing here; the gate separation —
op 308 weighs 24 there on the ownerless gate while weighing
244 here on the owned gate).
Probe-verified (probe-batch189.c/.log, 0 MISMATCH): fresh page
3 records (idx0/idx1 owned dom_dense 11/12, idx2 ownerless
NONE_U32), chrome 2 records (idx0 owned 11, idx1 ownerless);
op 311 answers 0 (fallback) pre-fix and would answer 0/0 fresh,
160/244 page and 48 chrome on the pinned stamps; companion ops
pinned per record (112-118) and in aggregate (255=0/160/244/
268/244/244/108/108/56, 254=0/800/900/936/900/900/136/136/136,
289=0/36/36/0/72, 290=0/24/24/0/8, 294=0/0/1/0/1,
295=0/36/36/0/72, 296=0/24/24/24/8, 300=0/0/1/1/0/1,
301=0/36/36/36/72, 302=0/24/24/0/8,
303=0/1/2/2/2/1/2, 306=0/0/1/1/0/1,
307=0/36/36/0/72, 308=0/24/24/0/8,
310=0/800/900/900/100/900, 309=0/1/2/2/1/2,
305=0/160/244/244/84/84, 299=0/160/244/244/84/244,
293=0/160/244/244/84/244, 211=0/1/2/1, 256=3/2/1/2);
reset answers 0 with op 118 at-length 0 (never NONE_U32);
reload re-registers the owned records unstamped at load.
Fresh cores with the bg311 titles: page 1589 /
chrome 1494 (probe-batch189).
Note: the fix is built on RED `7577027`. Op 311 is the
owned-gate both-gated decoded bytes after batch 188 (op 310
owned both-gated natural bytes) — this sum partitioning op 255
with op 308; the both-gated family (count 309, natural bytes
310, decoded bytes 311 × ownerless 306/307/308 × total
253/254/255) is now complete on the owned/ownerless/total
split. The judge is the new `ownbothdb` binary and Makefile rule
(batch 188 fixture pattern, transposed from `ownbothnb`
charge) — `make multidoc-test` wiring included in the RED
commit. One transposition pin in leg 5 (partition parent
op 254) was corrected to op 255 in the fix commit after the
probe values were re-read; the RED failure mode (21 legs) is
preserved in judges-batch189a-red.log.
Ops 0-310 untouched. No `__hk_*` prim (#19, grep-verified:
0 matches for hokka_doc_state_op in host/js_prims.c).
Wired into multidoc-test via the new rule (RED judge
7577027).

Verified (Linux, base 7577027 RED): RED pre-fix
RESULT FAIL exit 1 (21 legs, judges-batch189a-red.log);
ownbothdb RESULT PASS (targeted);
multidoc-test PASS (172 RESULT PASS legs incl.
ownbothdb + core_snapshot, 0 FAIL);
prior family re-runs PASS (ownbothnb/ownbothc/bgbothdb/
bgbothnb/bgbothc/ownnatdecb/ownnatb2/bgnatb/bgnatc/bgdecb/
bgdecnat/bgdecdec/bgdecc/ownnatc/owndecdec/owndecnat/
owndecc/owndecb/ownnatb/ownimgcnt/bgimgcnt/totaldecc/
totaldecb/totaldecnatb/totalnatnatb);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (worktree-local
CARGO_TARGET_DIR=build/cargo-local rebuild);
page-click exit 0 (CLICKED OK); form-input ALL PASS;
pointer-selection RESULT: all checks passed;
citations PASS (2419 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch188 modulo duration/time).
Full regression_gate not re-run (pre-existing m2_net denial
on this host, noted in batch188; --help + --self-test PASS).

Evidence files: raw/probe-batch189.c/log, raw/run-batch189.py,
raw/gen-batch189.py, raw/fixgen-batch189.py (see run log),
raw/buildprobe-batch189.py, raw/gh-comment189.py.
raw/judges-batch189-<family>.log (25 prior-family re-runs).


## Batch 190 (#206): op 312 — failed background both-gated count

Numeric op 312 on `hokka_doc_state_op` counts records with
`failed != 0` (op 117 word) AND `dom_dense == NONE_U32`
(ownerless only, op 118 word) AND `nat_w != 0` AND
`nat_h != 0` AND `dec_w != 0` AND `dec_h != 0` — the failed
`<style>` background records behind the both gate — NO
img_id term (the failed twin of `background_both_image_count`
op 306 on the failed word, exactly as op 261 twins op 253
on the failed word; this count twins op 232 on the
ownerless gate).
Until op 312 a host auditing failed background resources
could count the ownerless records at both dims (op 306 —
count 1 there while counting 0 here at the adopted
not-failed stamp), count the failed records at both dims
(op 232 — count 2 there while counting 1 here), count the
failed records (op 211), count every record at both dims
(op 253), and read one record's raw `failed`/`dom_dense`
words (ops 117/118 — the per-record parents) yet never how
many FAILED ownerless records stand AT BOTH DIMS in the
document without an op-117/118 scan. This count resolves
op 312 + unfailedBgBoth == op 306 and op 312 +
failedOwnedBoth == op 232 on EVERY stamp (pinned 1+0==1 /
1+1==2 at the bg stamp-failed stamp img_id 0 nat 9x1
dec 2x3 (ops 289/306 climb beside it), 0+1==1 / 0+1==1 at
the bg adopted img 77 not-failed stamp beside op 306
holding 1 — the failed separation, 0+0==0 / 0+1==1 at bg
dec_w 0 / dec_h 0 / nat_w 0 / nat_h 0 beside op 253 falling
to 2, 0+1==1 in chrome with the owned record failed img 11
nat 4x4 dec 2x6 and the background record not-failed at
nat 6x3 dec 2x1 beside op 306 holding 1; the ownerless
separation — a failed owned record counts under op 232 at
1 while this count stands at 0).
Probe-verified (probe-batch190.c/.log, 0 MISMATCH): fresh page
3 records (idx0/idx1 owned dom_dense 11/12, idx2 ownerless
NONE_U32), chrome 2 records (idx0 owned 11, idx1 ownerless);
op 312 answers 0 (fallback) pre-fix and would answer 0/0 fresh,
1 page / 0 chrome on the pinned stamps; companion ops
pinned per record (112-118) and in aggregate (306=0/0/1/1/0/0/1/1,
232=0/1/2/1/1/2/2, 253=0/1/2/3/3/2/2/3,
261=0/1/1/2/1/0/0/1, 233=0/0/100/136/100/100/136/136,
234=0/0/84/108/84/84/108/108, 288=1/1, 289=0/0/36/36/36/0/0/36,
291=2/2/1, 227=0/1/1/0/0/0/0/0, 228=0/100/100/0/0/0/0/0,
211=0/1/2/1/1/2/2, 256=3/2/1/2);
reset answers 0 with op 118 at-length 0 (never NONE_U32);
reload re-registers the background records unstamped at load.
Fresh cores with the bg312 titles: page 1589 /
chrome 1494 (probe-batch190).
Note: the fix is built on RED `deb281e`. Op 312 is the
failed-ownerless both-gated count after batch 189 (op 311
owned both-gated decoded bytes) — this count partitioning
op 306 with the unfailed-ownerless scan and op 232 with the
failed-owned scan; the both-gated owner-split family
(ownerless 306/307/308, owned 309/310/311) is now cut by the
failed word on the ownerless side (312). The judge is the
new `fbgbothc` binary and Makefile rule (batch 184 fixture
pattern, transposed from `bgbothc` on the failed word) —
`make multidoc-test` wiring included in the RED commit.
Ops 0-311 untouched. No `__hk_*` prim (#19, grep-verified:
0 matches for hokka_doc_state_op in host/js_prims.c).
Wired into multidoc-test via the new rule (RED judge
deb281e).

Verified (Linux, base deb281e RED): RED pre-fix
RESULT FAIL exit 1 (11 legs, judges-batch190a-red.log);
fbgbothc RESULT PASS (targeted);
multidoc-test PASS (173 RESULT PASS legs incl.
fbgbothc + core_snapshot, 0 FAIL);
prior family re-runs PASS (bgbothc/bgbothdb/bgbothnb/bgdecb/
bgdecc/bgdecdec/bgdecnat/bgimgcnt/bgnatb/bgnatc/ownbothc/
ownbothdb/ownbothnb/owndecb/owndecc/owndecdec/owndecnat/
ownimgcnt/ownnatb/ownnatb2/ownnatc/ownnatdecb/totaldecb/
totaldecc/totaldecnatb/totalnatnatb);
v8-judge ALL V0 REAL-V8 JUDGES PASSED;
page-click exit 0; form-input ALL PASS;
pointer-selection RESULT: all checks passed;
citations PASS (2426 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch189 modulo duration/time).

Evidence files: raw/probe-batch190.c/log, raw/run-family-batch190.py,
raw/gen-batch190.py, raw/buildprobe-batch190.py, raw/gh-comment190.py.
raw/judges-batch190-<family>.log (26 prior-family re-runs).


## Batch 191 (#206): op 313 — failed background both-gated natural bytes

Numeric op 313 on `hokka_doc_state_op` sums nat_w*nat_h*4 over
records with `failed != 0` (op 117 word) AND
`dom_dense == NONE_U32` (ownerless only, op 118 word) AND
`nat_w != 0` AND `nat_h != 0` AND `dec_w != 0` AND
`dec_h != 0` — the failed `<style>` background records behind
the both gate weighed by natural pixels — NO img_id term (the
natural-bytes twin of `failed_background_both_image_count`
op 312 on the charge, exactly as op 307 twins op 306 on the
charge; this sum twins op 233 on the ownerless gate).
Until op 313 a host auditing failed background resources
could weigh the ownerless records at both dims by natural
bytes (op 307 — weigh 36 there while weighing 0 here at the
adopted not-failed stamp), weigh the failed records at both
dims by natural bytes (op 233 — weigh 136 there while
weighing 36 here), weigh the failed records (op 211), weigh
every record at both dims (op 254), count the failed
ownerless records at both dims (op 312), and read one
record's raw `failed`/`dom_dense` words (ops 117/118 — the
per-record parents) yet never how many NATURAL BYTES the
FAILED ownerless records stand at BOTH DIMS in the document
without an op-117/118 scan. This sum resolves
op 313 + unfailedBgBothNat == op 307 and op 313 +
failedOwnedBothNat == op 233 on EVERY stamp (pinned
36+0==36 / 36+100==136 at the bg stamp-failed stamp img_id 0
nat 9x1 dec 2x3, 0+36==36 / 0+100==100 at the bg adopted
img 77 not-failed stamp beside op 307 holding 36 — the
failed separation, 0+0==0 / 0+100==100 at bg dec_w 0 /
dec_h 0 / nat_w 0 / nat_h 0 beside op 301 holding 36,
0+72==72 / 0+64==64 in chrome with the owned record failed
img 11 nat 4x4 dec 2x6 and the background record not-failed
at nat 6x3 dec 2x1 beside op 307 holding 72; the ownerless
separation — a failed owned record weighs under op 233 at
100 while this sum stands at 0).
Probe-verified (probe-batch191.c/.log, 0 MISMATCH): fresh page
3 records (idx0/idx1 owned dom_dense 11/12, idx2 ownerless
NONE_U32), chrome 2 records (idx0 owned 11, idx1 ownerless);
op 313 answers 0 (fallback) pre-fix and would answer 0/0 fresh,
36 page / 0 chrome on the pinned stamps; companion ops
pinned per record (112-118) and in aggregate (307=0/36/36/0/0/0/36/72,
233=0/100/136/100/100/100/136/64, 306=0/0/1/1/0/0/1/1,
312=0/0/1/1/0/0/1/0, 254=0/800/900/936/936/900/900/936,
253=0/1/2/3/3/2/2/3, 301=36/36/36/36/0/0/36,
289=0/0/36/36/36/0/0/36, 288=1/1, 291=2/2/1,
211=0/1/2/1/2/3/2, 256=3/2/1/2/1/0/1);
reset answers 0 with op 118 at-length 0 (never NONE_U32);
reload re-registers the background records unstamped at load.
Fresh cores with the bg313 titles: page 1589 /
chrome 1494 (probe-batch191).
Note: the fix is built on RED `d25e6fd`. Op 313 is the
failed-ownerless both-gated natural-bytes sum after batch 190
(op 312 failed background both-gated count) — this sum
partitioning op 307 with the unfailed-ownerless scan and
op 233 with the failed-owned scan; the both-gated owner-split
family (ownerless 306/307/308, owned 309/310/311) is now cut
by the failed word on the ownerless side (312 count, 313
natural bytes). The judge is the new `fbgbothnb` binary and
Makefile rule (batch 190 fixture pattern, transposed from
`fbgbothc` on the charge) — `make multidoc-test` wiring
included in the RED commit.
Ops 0-312 untouched. No `__hk_*` prim (#19, grep-verified:
0 matches for hokka_doc_state_op in host/js_prims.c).
Wired into multidoc-test via the new rule (RED judge
d25e6fd).

Verified (Linux, base d25e6fd RED): RED pre-fix
RESULT FAIL exit 1 (12 legs, judges-batch191a-red.log);
fbgbothnb RESULT PASS (targeted);
multidoc-test PASS (174 RESULT PASS legs incl.
fbgbothnb + core_snapshot, 0 FAIL);
prior family re-runs PASS (bgbothc/bgbothdb/bgbothnb/bgdecb/
bgdecc/bgdecdec/bgdecnat/bgimgcnt/bgnatb/bgnatc/ownbothc/
ownbothdb/ownbothnb/owndecb/owndecc/owndecdec/owndecnat/
ownimgcnt/ownnatb/ownnatb2/ownnatc/ownnatdecb/totaldecb/
totaldecc/totaldecnatb/totalnatnatb/fbgbothc);
v8-judge ALL V0 REAL-V8 JUDGES PASSED;
page-click exit 0; form-input ALL PASS;
pointer-selection RESULT: all checks passed;
citations PASS (2433 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch190 modulo duration/time).

Evidence files: raw/probe-batch191.c/log, raw/run-family-batch191.py,
raw/gen-batch191.py, raw/buildprobe-batch191.py.
raw/judges-batch191-<family>.log (27 prior-family re-runs).


## Batch 192 (#206): op 314 — failed background both-gated decoded bytes

Numeric op 314 on `hokka_doc_state_op` sums dec_w*dec_h*4 over
records with `failed != 0` (op 117 word) AND
`dom_dense == NONE_U32` (ownerless only, op 118 word) AND
`nat_w != 0` AND `nat_h != 0` AND `dec_w != 0` AND
`dec_h != 0` — the failed `<style>` background records behind
the both gate weighed by decoded pixels — NO img_id term (the
decoded-bytes twin of `failed_background_both_natural_image_bytes`
op 313 on the charge, exactly as op 308 twins op 306 on the
charge; this sum twins op 234 on the ownerless gate).
Until op 314 a host auditing failed background resources
could weigh the ownerless records at both dims by decoded
bytes (op 308 — weigh 24 there while weighing 0 here at the
adopted-not-failed stamp), weigh the failed records at both
dims by decoded bytes (op 234 — weigh 108 there while
weighing 24 here), weigh the failed records (op 211), weigh
every record at both dims (op 255), weigh the failed
ownerless records at both dims by natural bytes (op 313 —
weigh 36 there), and read one record's raw
`failed`/`dom_dense` words (ops 117/118 — the per-record
parents) yet never how many DECODED BYTES the FAILED
ownerless records stand at BOTH DIMS in the document without
an op-117/118 scan. This sum resolves
op 314 + unfailedBgBothDec == op 308 and op 314 +
failedOwnedBothDec == op 234 on EVERY stamp (pinned
24+0==24 / 24+84==108 at the bg stamp-failed stamp img_id 0
nat 9x1 dec 2x3 (ops 289/290/294/295/296/300 climb beside
it), 0+24==24 / 0+84==84 at the bg adopted img 77 not-failed
stamp beside op 308 holding 24 — the failed separation,
0+0==0 / 0+84==84 at bg dec_w 0 / dec_h 0 / nat_w 0 / nat_h 0
beside op 302 holding 24, 0+8==8 / 0+48==48 in chrome with
the owned record failed img 11 nat 4x4 dec 2x6 and the
background record not-failed at nat 6x3 dec 2x1 beside op 308
holding 8; the ownerless separation — a failed owned record
weighs under op 234 at 84 while this sum stands at 0).
Probe-verified (probe-batch192.c/.log, 0 MISMATCH): fresh page
3 records (idx0/idx1 owned dom_dense 11/12, idx2 ownerless
NONE_U32), chrome 2 records (idx0 owned 11, idx1 ownerless);
op 314 answers 0 (fallback) pre-fix and would answer 0/0 fresh,
24 page / 0 chrome on the pinned stamps; companion ops
pinned per record (112-118) and in aggregate (308=0/0/24/24/0/0/8/8,
234=0/0/84/108/84/84/108/48, 307=0/0/36/36/0/0/0/72,
313=0/0/36/36/0/0/36/0, 306=0/0/1/1/0/0/1/1,
312=0/0/1/1/0/0/1/0, 255=0/160/244/268/244/244/108/56,
253=0/1/2/3/3/2/2/3, 302=24/24/0/0/24/24/24/24,
296=0/24/24/24/24/24/24/8, 288=1/1, 289=0/0/36/36/36/0/0/36,
291=2/2/1, 211=0/1/2/1/1/2/2, 256=3/2/1/2);
reset answers 0 with op 118 at-length 0 (never NONE_U32);
reload re-registers the background records unstamped at load.
Fresh cores with the bg314 titles: page 1589 /
chrome 1494 (probe-batch192).
Note: the fix is built on RED `2be00df`. Op 314 is the
failed-ownerless both-gated decoded-bytes sum after batch 191
(op 313 failed background both-gated natural bytes) — this sum
partitioning op 308 with the unfailed-ownerless scan and
op 234 with the failed-owned scan; the both-gated owner-split
family (ownerless 306/307/308, owned 309/310/311) is now cut
by the failed word on the ownerless side (312 count, 313
natural bytes, 314 decoded bytes). The judge is the new
`fbgbothdb` binary and Makefile rule (batch 191 fixture
pattern, transposed from `fbgbothnb` on the charge) —
`make multidoc-test` wiring included in the RED commit.
Ops 0-313 untouched. No `__hk_*` prim (#19, grep-verified:
0 matches for hokka_doc_state_op in host/js_prims.c).
Wired into multidoc-test via the new rule (RED judge
2be00df).

Verified (Linux, base 2be00df RED): RED pre-fix
RESULT FAIL exit 1 (11 legs, judges-batch192a-red.log);
fbgbothdb RESULT PASS (targeted);
multidoc-test PASS (175 RESULT PASS legs incl.
fbgbothdb + core_snapshot, 0 FAIL);
prior family re-runs PASS (bgbothc/bgbothdb/bgbothnb/bgdecb/
bgdecc/bgdecdec/bgdecnat/bgimgcnt/bgnatb/bgnatc/ownbothc/
ownbothdb/ownbothnb/owndecb/owndecc/owndecdec/owndecnat/
ownimgcnt/ownnatb/ownnatb2/ownnatc/ownnatdecb/totaldecb/
totaldecc/totaldecnatb/totalnatnatb/fbgbothc/fbgbothnb);
v8-judge ALL V0 REAL-V8 JUDGES PASSED;
page-click exit 0; form-input ALL PASS;
pointer-selection RESULT: all checks passed;
citations PASS (2440 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch191 modulo duration/time).

Evidence files: raw/probe-batch192.c/log, raw/run-family-batch192.py,
raw/gen-batch192.py, raw/buildprobe-batch192.py.
raw/judges-batch192-<family>.log (28 prior-family re-runs).


## Batch 193 (#206): op 315 — failed owned both-gated count

Numeric op 315 on `hokka_doc_state_op` counts records with
`failed != 0` (op 117 word) AND `dom_dense != NONE_U32`
(owned only, op 118 word) AND `nat_w != 0` AND
`nat_h != 0` AND `dec_w != 0` AND `dec_h != 0` — the failed
`<img>` records behind the both gate — NO img_id term (the
failed twin of `owned_both_image_count` op 309 on the failed
word, exactly as op 312 twins op 306 on the failed word; this
count twins op 312 on the owned gate).
Until op 315 a host auditing failed element resources could
count the owned records at both dims (op 309 — count 2 there
while counting 1 here at the owned-failed stamp), count the
failed ownerless records at both dims (op 312 — count 0 there
while counting 1 here), count the failed records at both dims
(op 232 — count 2 there), count the failed records (op 211),
count every record at both dims (op 253), and read one
record's raw `failed`/`dom_dense` words (ops 117/118 — the
per-record parents) yet never how many FAILED owned records
stand at BOTH DIMS in the document without an op-117/118
scan. This count resolves op 315 + unfailedOwnedBoth ==
op 309 and op 315 + op 312 == op 232 on EVERY stamp (pinned
1+1==2 / 1+0==1 at the owned-failed stamp img_id 9 nat 5x5
dec 3x7, 1+1==2 / 1+1==2 at the bg stamp, 1+0==1 / 1+0==1 at
the bg adopted/dec/nat stamps, 1+0==1 / 1+1==2 at the owned
dec_w 0 / nat_w 0 failed re-stamps — the gates drop the
re-stamp, op 309 holding at 1 — 1+0==1 / 1+0==1 in chrome
with the owned record failed img 11 nat 4x4 dec 2x6 and the
background record not-failed at nat 6x3 dec 2x1 beside op 312
holding at 0; the owned separation — a failed ownerless
record counts under op 312 at 1 while this count stands at
1, dropped by the owner word).
Probe-verified (probe-batch193.c/.log, 0 MISMATCH): fresh page
3 records (idx0/idx1 owned dom_dense 11/12, idx2 ownerless
NONE_U32), chrome 2 records (idx0 owned 11, idx1 ownerless);
op 315 answers 0 (fallback) pre-fix and would answer 0/0 fresh,
1 page / 1 chrome on the pinned stamps; companion ops pinned
per record (112-118) and in aggregate (309=0/0/1/2..., 312,
313, 314, 253, 254, 255, 232, 233, 234, 288-306, 211, 256);
reset answers 0 with op 118 at-length 0 (never NONE_U32);
reload re-registers the owned records unstamped at load.
Fresh cores with the bg315 titles: page 1589 / chrome 1494
(probe-batch193).
Judge note: the two idx0 failed re-stamp legs (dec_w 0,
nat_w 0) initially pinned op 315 at 2 (counting the gated-out
re-stamp); the GREEN run showed the probe values (op 315 = 1,
dec/nat gate drops the re-stamp) and the pins were corrected
in the fix commit (fixpins-batch193.py records the correction);
the implementation was already correct.
Note: the fix is built on RED `4c16fc4`. Op 315 is the
failed-owned both-gated count after batch 192 (op 314 failed
background both-gated decoded bytes) — this count partitioning
op 309 with the unfailed-owned scan and op 232 with op 312;
the both-gated owner-split family (ownerless 306/307/308,
owned 309/310/311) is now cut by the failed word on both
sides (ownerless 312 count, 313 natural bytes, 314 decoded
bytes; owned 315 count). The judge is the new `fownbothc`
binary and Makefile rule (batch 190 fixture pattern, transposed
from `fbgbothc` on the owner gate) — `make multidoc-test`
wiring included in the RED commit.
Ops 0-314 untouched. No `__hk_*` prim (#19, grep-verified:
0 matches for hokka_doc_state_op in host/js_prims.c).
Wired into multidoc-test via the new rule (RED judge
4c16fc4).

Verified (Linux, base 4c16fc4 RED): RED pre-fix
RESULT FAIL exit 1 (20 legs, judges-batch193a-red.log);
fownbothc RESULT PASS (targeted);
multidoc-test PASS (176 RESULT PASS legs incl.
fownbothc + core_snapshot, 0 FAIL);
prior family re-runs PASS (bgbothc/bgbothdb/bgbothnb/bgdecb/
bgdecc/bgdecdec/bgdecnat/bgimgcnt/bgnatb/bgnatc/ownbothc/
ownbothdb/ownbothnb/owndecb/owndecc/owndecdec/owndecnat/
ownimgcnt/ownnatb/ownnatb2/ownnatc/ownnatdecb/totaldecb/
totaldecc/totaldecnatb/totalnatnatb/fbgbothc/fbgbothnb/
fbgbothdb);
page-click exit 0; form-input ALL PASS;
pointer-selection RESULT: all checks passed;
citations PASS (2447 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch192 modulo duration/time).
v8-judge BLOCKED in this worktree (infra, pre-existing):
`make v8-judge` fails in cargo/cc-rs with
`host/v8-host/../primitives.c: No such file or directory`
and `host/v8-host/../v8_abi.c: No such file or directory`
(Exit 101; judged build/libhokka_v8.a present but the cargo
host build cannot find its C sources here). Unrelated to
op 315 (no V8/host change); logged, not claimed PASS.

Evidence files: raw/probe-batch193.c/log, raw/run-family-batch193.py,
raw/run-rest-batch193.py, raw/gen-batch193.py,
raw/buildprobe-batch193.py, raw/fixpins-batch193.py.
raw/judges-batch193-<family>.log (29 prior-family re-runs).


## Batch 194 (#206): op 316 — failed owned both-gated natural bytes

Numeric op 316 on `hokka_doc_state_op` sums nat_w*nat_h*4 over
records with `failed != 0` (op 117 word) AND
`dom_dense != NONE_U32` (owned only, op 118 word) AND
`nat_w != 0` AND `nat_h != 0` AND `dec_w != 0` AND
`dec_h != 0` — the failed `<img>` records behind the both
gate weighed by natural pixels — NO img_id term (the
natural-bytes twin of `failed_owned_both_image_count`
op 315 on the charge, exactly as op 313 twins op 312 on the
charge; this sum twins op 233 on the owned gate).
Until op 316 a host auditing failed element resources could
weigh the owned records at both dims by natural bytes
(op 310 — weigh 900 there while weighing 100 here at the
owned-failed stamp), count the failed owned records at both
dims (op 315 — count 1 there), weigh the failed ownerless
records at both dims by natural bytes (op 313 — weigh 0
there while weighing 100 here), weigh the failed records at
both dims by natural bytes (op 233 — weigh 136 there),
weigh the failed records (op 211), weigh every record at
both dims by natural bytes (op 254), and read one record's
raw `failed`/`dom_dense` words (ops 117/118 — the
per-record parents) yet never how many NATURAL BYTES the
FAILED owned records stand at BOTH DIMS in the document
without an op-117/118 scan. This sum resolves
op 316 + unfailedOwnedBothNat == op 310 and op 316 +
op 313 == op 233 on EVERY stamp (pinned 100+800==900 /
100+0==100 at the owned-failed stamp img_id 9 nat 5x5
dec 3x7, 100+800==900 / 100+36==136 at the bg stamp,
100+800==900 / 100+0==100 at the bg adopted/dec/nat
stamps, 100+0==100 / 100+36==136 at the owned idx0
dec_w 0 / nat_w 0 failed re-stamps — the gates drop the
re-stamp, op 310 falling to 100 — 0+800==800 / 0+36==36
at the owned idx1 failed dec_w 0 / nat_w 0 re-stamps —
the gates drop the record itself — 64+0==64 / 64+0==64
in chrome with the owned record failed img 11 nat 4x4
dec 2x6 and the background record not-failed at nat 6x3
dec 2x1 beside op 313 holding at 0; the owned separation
— a failed ownerless record weighs under op 313 at 36
while this sum stands at 100, dropped by the owner word).
Probe-verified (probe-batch194.c/.log, 0 MISMATCH): fresh
page 3 records (idx0/idx1 owned dom_dense 11/12, idx2
ownerless NONE_U32), chrome 2 records (idx0 owned 11,
idx1 ownerless); op 316 answers 0 (fallback) pre-fix and
would answer 0/0 fresh, 100 page / 64 chrome on the
pinned stamps; companion ops pinned per record
(112-118) and in aggregate (310=0/800/900..., 313, 314,
315, 253, 254, 255, 232, 233, 234, 288-306, 211, 256);
reset answers 0 with op 118 at-length 0 (never NONE_U32);
reload re-registers the owned records unstamped at load.
Fresh cores with the bg316 titles: page 1589 / chrome 1494
(probe-batch194).
Note: the fix is built on RED `5104564`. Op 316 is the
failed-owned both-gated natural bytes after batch 193
(op 315 failed owned both-gated count) — this sum
partitioning op 310 with the unfailed-owned scan and
op 233 with op 313; the both-gated owner-split family
(ownerless 306/307/308, owned 309/310/311) is now cut by
the failed word on both sides (ownerless 312 count, 313
natural bytes, 314 decoded bytes; owned 315 count, 316
natural bytes). The judge is the new `fownbothnb` binary
and Makefile rule (batch 193 fixture pattern, transposed
from `fownbothc` on the charge) — `make multidoc-test`
wiring included in the RED commit.
Ops 0-315 untouched. No `__hk_*` prim (#19, grep-verified:
0 matches for hokka_doc_state_op in host/js_prims.c).
Wired into multidoc-test via the new rule (RED judge
5104564).

Verified (Linux, base 5104564 RED): RED pre-fix
RESULT FAIL exit 1 (22 legs, judges-batch194a-red.log);
fownbothnb RESULT PASS (targeted);
multidoc-test PASS (177 RESULT PASS legs incl.
fownbothnb + core_snapshot, 0 FAIL);
prior family re-runs PASS (bgbothc/bgbothdb/bgbothnb/bgdecb/
bgdecc/bgdecdec/bgdecnat/bgimgcnt/bgnatb/bgnatc/ownbothc/
ownbothdb/ownbothnb/owndecb/owndecc/owndecdec/owndecnat/
ownimgcnt/ownnatb/ownnatb2/ownnatc/ownnatdecb/totaldecb/
totaldecc/totaldecnatb/totalnatnatb/fbgbothc/fbgbothnb/
fbgbothdb/fownbothc);
page-click exit 0; form-input ALL PASS;
pointer-selection RESULT: all checks passed;
citations PASS (2454 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch193 modulo duration/time).
v8-judge BLOCKED in this worktree (infra, pre-existing):
`make v8-judge` fails in cargo/cc-rs with
`host/v8-host/../primitives.c: No such file or directory`
and `host/v8-host/../v8_abi.c: No such file or directory`
(Exit 101; judged build/libhokka_v8.a present but the cargo
host build cannot find its C sources here). Unrelated to
op 316 (no V8/host change); logged, not claimed PASS.


## Batch 195 (#206): op 317 — failed owned both-gated decoded bytes

Numeric op 317 on `hokka_doc_state_op` sums dec_w*dec_h*4 over
records with `failed != 0` (op 117 word) AND
`dom_dense != NONE_U32` (owned only, op 118 word) AND
`nat_w != 0` AND `nat_h != 0` AND `dec_w != 0` AND
`dec_h != 0` — the failed `<img>` records behind the both
gate weighed by decoded pixels — NO img_id term (the
decoded-bytes twin of `failed_owned_both_natural_image_bytes`
op 316 on the charge, exactly as op 314 twins op 313 on the
charge; this sum twins op 234 on the owned gate).
Until op 317 a host auditing failed element resources could
weigh the owned records at both dims by decoded bytes
(op 311 — weigh 244 there while weighing 84 here at the
owned-failed stamp), weigh the failed owned records at both
dims by natural bytes (op 316 — weigh 100 there), weigh the
failed ownerless records at both dims by decoded bytes
(op 314 — weigh 0 there while weighing 84 here), weigh the
failed records at both dims by decoded bytes (op 234 —
weigh 108 there), weigh the failed records (op 211), weigh
every record at both dims by decoded bytes (op 255), and
read one record's raw `failed`/`dom_dense` words
(ops 117/118 — the per-record parents) yet never how many
DECODED BYTES the FAILED owned records stand at BOTH DIMS
in the document without an op-117/118 scan. This sum
resolves op 317 + unfailedOwnedBothDec == op 311 and
op 317 + op 314 == op 234 on EVERY stamp (pinned
84+160==244 / 84+0==84 at the owned-failed stamp img_id 9
nat 5x5 dec 3x7, 84+160==244 / 84+24==108 at the bg stamp,
84+160==244 / 84+0==84 at the bg adopted/dec/nat
stamps, 84+0==84 / 84+24==108 at the owned idx0 dec_w 0 /
nat_w 0 failed re-stamps — the gates drop the re-stamp,
op 311 falling to 84 — 0+160==160 / 0+24==24 at the owned
idx1 failed dec_w 0 / nat_w 0 re-stamps — the gates drop
the record itself — 48+0==48 / 48+0==48 in chrome with the
owned record failed img 11 nat 4x4 dec 2x6 and the
background record not-failed at nat 6x3 dec 2x1 beside
op 314 holding at 0; the owned separation — a failed
ownerless record weighs under op 314 at 24 while this sum
stands at 84, dropped by the owner word).
Probe-verified (probe-batch195.c/.log, 0 MISMATCH): fresh
page 3 records (idx0/idx1 owned dom_dense 11/12, idx2
ownerless NONE_U32), chrome 2 records (idx0 owned 11,
idx1 ownerless); op 317 answers 0 (fallback) pre-fix and
would answer 0/0 fresh, 84 page / 48 chrome on the
pinned stamps; companion ops pinned per record
(112-118) and in aggregate (311=0/160/244..., 314, 315,
316, 253, 254, 255, 232, 233, 234, 288-306, 211, 256);
reset answers 0 with op 118 at-length 0 (never NONE_U32);
reload re-registers the owned records unstamped at load.
Fresh cores with the bg317 titles: page 1589 / chrome 1494
(probe-batch195).
Note: the fix is built on RED `32615d4`. Op 317 is the
failed-owned both-gated decoded bytes after batch 194
(op 316 failed owned both-gated natural bytes) — this sum
partitioning op 311 with the unfailed-owned scan and
op 234 with op 314; the both-gated owner-split family
(ownerless 306/307/308, owned 309/310/311) is now cut by
the failed word on both sides (ownerless 312 count, 313
natural bytes, 314 decoded bytes; owned 315 count, 316
natural bytes, 317 decoded bytes). The judge is the new
`fownbothdb` binary and Makefile rule (batch 194 fixture
pattern, transposed from `fownbothnb` on the charge) —
`make multidoc-test` wiring included in the RED commit.
Ops 0-316 untouched. No `__hk_*` prim (#19, grep-verified:
0 matches for hokka_doc_state_op in host/js_prims.c).
Wired into multidoc-test via the new rule (RED judge
32615d4).

Verified (Linux, base 32615d4 RED): RED pre-fix
RESULT FAIL exit 1 (22 legs, judges-batch195a-red.log);
fownbothdb RESULT PASS (targeted);
multidoc-test PASS (178 RESULT PASS legs incl.
fownbothdb + core_snapshot, 0 FAIL);
prior family re-runs PASS (bgbothc/bgbothdb/bgbothnb/bgdecb/
bgdecc/bgdecdec/bgdecnat/bgimgcnt/bgnatb/bgnatc/ownbothc/
ownbothdb/ownbothnb/owndecb/owndecc/owndecdec/owndecnat/
ownimgcnt/ownnatb/ownnatb2/ownnatc/ownnatdecb/totaldecb/
totaldecc/totaldecnatb/totalnatnatb/fbgbothc/fbgbothnb/
fbgbothdb/fownbothc/fownbothnb);
page-click exit 0; form-input ALL PASS;
pointer-selection RESULT: all checks passed;
citations PASS (2461 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch194 modulo duration/time).
v8-judge BLOCKED in this worktree (infra, pre-existing):
`make v8-judge` fails in cargo/cc-rs with
`host/v8-host/../primitives.c: No such file or directory`
(Exit 101; judged build/libhokka_v8.a present but the cargo
host build cannot find its C sources here). Unrelated to
op 317 (no V8/host change); logged, not claimed PASS.


## Batch 196 (#206): op 318 — unfailed owned both-gated count

Numeric op 318 on `hokka_doc_state_op` counts records with
`failed == 0` (op 117 word) AND `dom_dense != NONE_U32`
(owned only, op 118 word) AND `nat_w != 0` AND `nat_h != 0`
AND `dec_w != 0` AND `dec_h != 0` — the unfailed `<img>`
records behind the both gate — NO img_id term (the
unfailed-owned count twin of `owned_both_image_count`
op 309 on the failed word, exactly as
`failed_owned_both_image_count` op 315 twins op 309 on the
failed word). Until op 318 a host auditing live element
resources could count the owned records at both dims
(op 309 — count 2 there while counting 1 here at the
owned-failed stamp), count the failed owned records at
both dims (op 315 — count 1 there while counting 0 here
in chrome), count the unfailed records at both dims
(op 261 — count 2 there while counting 1 here at the
background-adopted stamp), count the failed records
(op 211), count every record at both dims (op 253), and
read one record's raw `failed`/`dom_dense` words
(ops 117/118 — the per-record parents) yet never how many
UNFAILED owned records stand AT BOTH DIMS in the document
without an op-117/118 scan. This count resolves op 318 +
op 315 == op 309 and op 318 + unfailedBgBothCnt == op 261
on EVERY stamp (pinned 1+1==2 / 1+0==1 at the owned-failed
stamp img_id 9 nat 5x5 dec 3x7 beside idx0 adopted
img 7 nat 20x10 dec 5x8, 1+0==1 / 1+1==2 at the
background-adopted stamp, 0+1==1 / 0+0==0 at the owned
idx0 dec_w 0 / nat_w 0 failed re-stamps — the gates drop
the re-stamp, op 309 falling to 1 — 1+0==1 at the owned
idx1 failed dec_w 0 / nat_w 0 re-stamps — the gates drop
the failed record, which never counted here — 0+1==1 /
0+1==1 in chrome with the owned record failed img 11
nat 4x4 dec 2x6 beside the unfailed background record).
Probe-verified (probe-batch196.c/.log, 0 MISMATCH): fresh
page 3 records (idx0/idx1 owned dom_dense 11/12, idx2
ownerless NONE_U32), chrome 2 records (idx0 owned 11,
idx1 ownerless); op 318 answers 0 (fallback) pre-fix and
would answer 0/0 fresh, 1 page / 0 chrome on the pinned
stamps; companion ops pinned per record (112-118) and in
aggregate (309/310/311, 315/316/317, 306/307/308,
312/313/314, 253/254/255, 261, 232/233/234, 211, 256);
reset answers 0 with op 118 at-length 0 (never NONE_U32);
reload re-registers the owned records unstamped at load.
Fresh cores with the bg318 titles: page 1589 / chrome 1494
(probe-batch196).
Note: the fix is built on RED `96843c9`. Op 318 is the
unfailed owned both-gated count after batch 195
(op 317 failed owned both-gated decoded bytes) — this
count partitioning op 309 with op 315 and op 261 with the
unfailed-ownerless scan; the both-gated owner-split family
(ownerless 306/307/308, owned 309/310/311) is now cut by
the failed word on both sides (ownerless 312 count, 313
natural bytes, 314 decoded bytes; owned 315 count, 316
natural bytes, 317 decoded bytes) with the first
unfailed-owned complement read (318 count). The judge is
the new `uownbothc` binary and Makefile rule (batch 195
fixture pattern, transposed from `fownbothdb` on the
failed word) — `make multidoc-test` wiring included in
the RED commit.
Ops 0-317 untouched. No `__hk_*` prim (#19, grep-verified:
0 matches for hokka_doc_state_op in host/js_prims.c).
Wired into multidoc-test via the new rule (RED judge
96843c9).

Verified (Linux, base 96843c9 RED): RED pre-fix
RESULT FAIL exit 1 (24 legs, judges-batch196a-red.log);
uownbothc RESULT PASS (targeted);
multidoc-test PASS (179 RESULT PASS legs incl.
uownbothc + core_snapshot, 0 FAIL);
prior family re-runs PASS (fownbothdb/fownbothnb/
fownbothc/fbgbothdb/fbgbothnb/fbgbothc/ownbothdb/
ownbothnb/ownbothc/bgbothdb/bgbothnb/bgbothc/
totalbothd/totalbothb/totalbothc/bothdecg/bothdec/
bothnat/bothimg/unfailedbothdb/unfailedbothnb/
unfailedbothc — 22 binaries);
page-click exit 0; form-input ALL PASS;
pointer-selection RESULT: all checks passed;
citations PASS (2468 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch195 modulo duration/time).
v8-judge PASS in this worktree this run (all V0 judges
passed; prior batch BLOCKED infra note no longer
reproduces — cargo host build found its C sources).
#206 stays OPEN.


## Batch 197 (#206): op 319 — unfailed owned both-gated natural bytes

Numeric op 319 on `hokka_doc_state_op` sums nat_w*nat_h*4 over
records with `failed == 0` (op 117 word) AND
`dom_dense != NONE_U32` (owned only, op 118 word) AND
`nat_w != 0` AND `nat_h != 0` AND `dec_w != 0` AND
`dec_h != 0` — the unfailed `<img>` records behind the both
gate weighed by natural pixels — NO img_id term (the
natural-bytes twin of `unfailed_owned_both_image_count`
op 318 on the charge, exactly as
`failed_owned_both_natural_image_bytes` op 316 twins
`failed_owned_both_image_count` op 315 on the charge; this
sum twins op 316 on the failed word).
Until op 319 a host auditing live element resources could
weigh the owned records at both dims by natural bytes
(op 310 — weigh 900 there while weighing 800 here at the
owned-failed stamp), weigh the failed owned records at
both dims by natural bytes (op 316 — weigh 100 there),
weigh the unfailed records at both dims by natural bytes
(op 262 — weigh 836 there while weighing 800 here at the
background-adopted stamp), weigh the failed records
(op 233), weigh every record at both dims by natural bytes
(op 254), count the unfailed owned records at both dims
(op 318), and read one record's raw `failed`/`dom_dense`
words (ops 117/118 — the per-record parents) yet never how
many NATURAL BYTES the UNFAILED owned records stand AT
BOTH DIMS in the document without an op-117/118 scan. This
sum resolves op 319 + op 316 == op 310 and op 319 +
unfailedBgBothNat == op 262 on EVERY stamp (pinned
800+100==900 / 800+0==800 at the owned-failed stamp img_id
9 nat 5x5 dec 3x7 beside idx0 adopted img 7 nat 20x10 dec
5x8, 800+100==900 / 800+36==836 at the background-adopted
stamp, 0+100==100 / 0+0==0 at the owned idx0 dec_w 0 /
nat_w 0 failed re-stamps — the gates drop the re-stamp,
op 310 falling to 100 — 800+0==800 at the owned idx1 failed
dec_w 0 / nat_w 0 re-stamps — the gates drop the failed
record, which never weighed here — 0+64==64 / 0+72==72 in
chrome with the owned record failed img 11 nat 4x4 dec 2x6
beside the unfailed background record).
Probe-verified (probe-batch197.c/.log, 0 MISMATCH): fresh
page 3 records (idx0/idx1 owned dom_dense 11/12, idx2
ownerless NONE_U32), chrome 2 records (idx0 owned 11,
idx1 ownerless); op 319 answers 0 (fallback) pre-fix and
would answer 0/0 fresh, 800 page / 0 chrome on the pinned
stamps; companion ops pinned per record (112-118) and in
aggregate (309/310/311, 315/316/317, 318, 306/307/308,
312/313/314, 253/254/255, 261/262, 232/233/234, 211, 256);
reset answers 0 with op 118 at-length 0 (never NONE_U32);
reload re-registers the owned records unstamped at load.
Fresh cores with the bg319 titles: page 1589 / chrome 1494
(probe-batch197).
Note: the fix is built on RED `31c784b`. Op 319 is the
unfailed owned both-gated natural bytes after batch 196
(op 318 unfailed owned both-gated count) — this sum
partitioning op 310 with op 316 and op 262 with the
unfailed-ownerless scan; the both-gated owner-split family
(ownerless 306/307/308, owned 309/310/311) is now cut by
the failed word on both sides with the unfailed-owned
complement reads (318 count, 319 natural bytes). The judge
is the new `uownbothnb` binary and Makefile rule (batch 194
fixture pattern, transposed from `fownbothnb` on the failed
word) — `make multidoc-test` wiring included in the RED
commit (which miscounts RED legs as 19; the log holds 20
FAIL legs).
Ops 0-318 untouched. No `__hk_*` prim (#19, grep-verified:
0 matches for hokka_doc_state_op in host/js_prims.c).
Wired into multidoc-test via the new rule (RED judge
31c784b).

Verified (Linux, base 31c784b RED): RED pre-fix
RESULT FAIL exit 1 (20 legs, judges-batch197a-red.log);
uownbothnb RESULT PASS (targeted);
multidoc-test PASS (180 RESULT PASS legs incl.
uownbothnb + core_snapshot, 0 FAIL);
prior family re-runs PASS (uownbothc/fownbothdb/
fownbothnb/fownbothc/fbgbothdb/fbgbothnb/fbgbothc/
ownbothdb/ownbothnb/ownbothc/bgbothdb/bgbothnb/bgbothc/
totalbothd/totalbothb/totalbothc/bothdecg/bothdec/
bothnat/bothimg/unfailedbothdb/unfailedbothnb/
unfailedbothc — 23 binaries);
page-click exit 0; form-input ALL PASS;
pointer-selection RESULT: all checks passed;
citations PASS (2475 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch196 modulo duration/time).
v8-judge PASS in this worktree this run (all V0 judges
passed).
#206 stays OPEN.


## Batch 198 (#206): op 320 — unfailed owned both-gated decoded bytes

Numeric op 320 on `hokka_doc_state_op` sums dec_w*dec_h*4 over
records with `failed == 0` (op 117 word) AND
`dom_dense != NONE_U32` (owned only, op 118 word) AND
`nat_w != 0` AND `nat_h != 0` AND `dec_w != 0` AND
`dec_h != 0` — the unfailed `<img>` records behind the both
gate weighed by decoded pixels — NO img_id term (the
decoded-bytes twin of `unfailed_owned_both_natural_image_bytes`
op 319 on the charge, exactly as
`failed_owned_both_decoded_image_bytes` op 317 twins
`failed_owned_both_natural_image_bytes` op 316 on the charge;
this sum twins op 317 on the failed word).
Until op 320 a host auditing live element resources could
weigh the owned records at both dims by decoded bytes
(op 311 — weigh 244 there while weighing 160 here at the
owned-failed stamp), weigh the failed owned records at
both dims by decoded bytes (op 317 — weigh 84 there),
weigh the unfailed records at both dims by decoded bytes
(op 263 — weigh 184 there while weighing 160 here at the
background-adopted stamp), weigh the failed records
(op 234), weigh every record at both dims by decoded bytes
(op 255), weigh the unfailed owned records at both dims by
natural bytes (op 319 — weigh 800 there), and read one
record's raw `failed`/`dom_dense` words (ops 117/118 — the
per-record parents) yet never how many DECODED BYTES the
UNFAILED owned records stand AT BOTH DIMS in the document
without an op-117/118 scan. This sum resolves
op 320 + op 317 == op 311 and op 320 +
unfailedBgBothDec == op 263 on EVERY stamp (pinned
160+84==244 / 160+0==160 at the owned-failed stamp img_id
9 nat 5x5 dec 3x7 beside idx0 adopted img 7 nat 20x10 dec
5x8, 160+84==244 / 160+24==184 at the background-adopted
stamp, 0+84==84 / 0+0==0 at the owned idx0 dec_w 0 /
nat_w 0 failed re-stamps — the gates drop the re-stamp,
op 311 falling to 84 — 160+0==160 at the owned idx1 failed
dec_w 0 / nat_w 0 re-stamps — the gates drop the failed
record, which never weighed here — 0+48==48 / 0+8==8 in
chrome with the owned record failed img 11 nat 4x4 dec 2x6
beside the unfailed background record).
Probe-verified (probe-batch198.c/.log, 0 MISMATCH): fresh
page 3 records (idx0/idx1 owned dom_dense 11/12, idx2
ownerless NONE_U32), chrome 2 records (idx0 owned 11,
idx1 ownerless); op 320 answers 0 (fallback) pre-fix and
would answer 0/0 fresh, 160 page / 0 chrome on the pinned
stamps; companion ops pinned per record (112-118) and in
aggregate (309/310/311, 315/316/317, 318/319, 306/307/308,
312/313/314, 253/254/255, 261/262/263, 232/233/234, 211, 256);
reset answers 0 with op 118 at-length 0 (never NONE_U32);
reload re-registers the owned records unstamped at load.
Fresh cores with the bg320 titles: page 1589 / chrome 1494
(probe-batch198).
Note: the fix is built on RED `a8c4d0c`. Op 320 is the
unfailed owned both-gated decoded bytes after batch 197
(op 319 unfailed owned both-gated natural bytes) — this sum
partitioning op 311 with op 317 and op 263 with the
unfailed-ownerless scan; the both-gated owner-split family
(ownerless 306/307/308, owned 309/310/311) is now cut by
the failed word on both sides with the unfailed-owned
complement reads (318 count, 319 natural bytes, 320 decoded
bytes). The judge is the new `uownbothdb` binary and
Makefile rule (batch 195 fixture pattern, transposed from
`fownbothdb` on the failed word) — `make multidoc-test`
wiring included in the RED commit.
Ops 0-319 untouched. No `__hk_*` prim (#19, grep-verified:
0 matches for hokka_doc_state_op in host/js_prims.c).
Wired into multidoc-test via the new rule (RED judge
a8c4d0c).

Verified (Linux, base a8c4d0c RED): RED pre-fix
RESULT FAIL exit 1 (20 legs, judges-batch198a-red.log);
uownbothdb RESULT PASS (targeted);
multidoc-test PASS (181 RESULT PASS legs incl.
uownbothdb + core_snapshot, 0 FAIL);
prior family re-runs PASS (uownbothnb/uownbothc/
fownbothdb/fownbothnb/fownbothc/fbgbothdb/fbgbothnb/
fbgbothc/ownbothdb/ownbothnb/ownbothc/bgbothdb/bgbothnb/
bgbothc/totalbothd/totalbothb/totalbothc/bothdecg/
bothdec/bothnat/bothimg/unfailedbothdb/unfailedbothnb/
unfailedbothc — 24 binaries);
page-click exit 0; form-input ALL PASS;
pointer-selection RESULT: all checks passed;
citations PASS (2482 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch197 modulo duration/time).
v8-judge PASS in this worktree this run (all V0 judges
passed).
#206 stays OPEN.


## Batch 199 (#206): op 321 — unfailed background both-gated count

Numeric op 321 on `hokka_doc_state_op` counts records with
`failed == 0` (op 117 word) AND `dom_dense == NONE_U32` (ownerless
only, op 118 word) AND `nat_w != 0` AND `nat_h != 0` AND
`dec_w != 0` AND `dec_h != 0` — the unfailed CSS background-image
records behind the both gate counted one by one — NO img_id term
(the unfailed-background twin of `background_both_image_count`
op 306 on the failed word, exactly as
`failed_background_both_image_count` op 312 twins op 306 on the
failed word; this count twins `unfailed_owned_both_image_count`
op 318 on the owner gate).
Until op 321 a host auditing live background resources could
count the ownerless records at both dims (op 306 — count 1
there while counting 0 here at the background-failed stamp),
count the failed ownerless records at both dims (op 312 —
count 1 there while counting 0 here), count the unfailed owned
records at both dims (op 318 — count 1 there while counting 0
here at the owned stamps), count the unfailed records at both
dims (op 261 — count 1 there while counting 0 here at the
background-failed stamp), count the failed records (op 211),
and read one record's raw `failed`/`dom_dense` words (ops
117/118 — the per-record parents) yet never how many UNFAILED
ownerless records stand AT BOTH DIMS in the document without
an op-117/118 scan. This count resolves op 321 + op 312 ==
op 306 and op 321 + op 318 == op 261 on EVERY stamp (pinned
0+0==0 / 0+0==0 fresh, 0+0==0 / 0+1==1 at the owned-failed
stamp img_id 9 nat 5x5 dec 3x7 beside idx0 adopted img 7 nat
20x10 dec 5x8, 0+1==1 / 0+1==1 at the background-failed stamp
img 0 nat 9x1 dec 2x3, 1+0==1 / 1+1==2 at the
background-adopted stamp img 77, 0+0==0 / 0+0==0 at the bg
idx2 dec_w 0 / dec_h 0 / nat_w 0 / nat_h 0 failed re-stamps —
the gates drop the re-stamp, op 306 falling to 0 — 0+0==0 /
0+1==1 at the owned idx0/idx1 zero restamps — owned stamps
move nothing here — 1+0==1 / 1+0==1 in chrome with the
unfailed background record img 0 nat 6x3 dec 2x1 beside the
failed owned record).
Probe-verified (probe-batch199.c/.log, 0 MISMATCH): fresh
page 3 records (idx0/idx1 owned dom_dense 11/12, idx2
ownerless NONE_U32), chrome 2 records (idx0 owned 11,
idx1 ownerless); op 321 answers 0 (fallback) pre-fix and
would answer 0/0 fresh, 1 page on the adopted background
stamp / 1 chrome on the pinned stamps; companion ops pinned
per record (112-118) and in aggregate (306/307/308,
309/310/311, 312/313/314, 315/316/317, 318/319/320, 253/254/255,
261/262/263, 232/233/234, 211, 256); reset answers 0 with op 118
at-length 0 (never NONE_U32); reload re-registers the records
unstamped at load. Fresh cores with the bg321 titles: page
1589 / chrome 1494 (probe-batch199).
Note: the fix is built on RED `f6e9867`. Op 321 is the
unfailed background both-gated count after batch 198 (op 320
unfailed owned both-gated decoded bytes) — this count
partitioning op 306 with op 312 and op 261 with op 318; the
both-gated owner-split family (ownerless 306/307/308, owned
309/310/311) cut by the failed word on both sides with the
unfailed-owner complement reads now (owned 318/319/320,
background 321 count). The judge is the new `ubgbothc` binary
and Makefile rule (batch 196 fixture pattern, transposed from
`uownbothc` on the owner gate) — `make multidoc-test` wiring
included in the RED commit.
Ops 0-320 untouched. No `__hk_*` prim (#19, grep-verified:
0 matches for hokka_doc_state_op in host/js_prims.c).
Wired into multidoc-test via the new rule (RED judge
f6e9867).

Verified (Linux, base f6e9867 RED): RED pre-fix
RESULT FAIL exit 1 (6 legs, judges-batch199a-red.log);
ubgbothc RESULT PASS (targeted);
multidoc-test PASS (182 RESULT PASS legs incl.
ubgbothc + core_snapshot, 0 FAIL);
prior family re-runs PASS (uownbothdb/uownbothnb/uownbothc/
fownbothdb/fownbothnb/fownbothc/fbgbothdb/fbgbothnb/
fbgbothc/ownbothdb/ownbothnb/ownbothc/bgbothdb/bgbothnb/
bgbothc/totalbothd/totalbothb/totalbothc/bothdecg/
bothdec/bothnat/bothimg/unfailedbothdb/unfailedbothnb/
unfailedbothc — 25 binaries);
page-click exit 0; form-input ALL PASS;
pointer-selection RESULT: all checks passed;
citations PASS (2489 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch198 modulo duration/time).
v8-judge PASS in this worktree this run (all V0 judges
passed).
#206 stays OPEN.


## Batch 200 (#206): op 322 — unfailed background both-gated natural bytes

Numeric op 322 on `hokka_doc_state_op` sums nat_w*nat_h*4 over
records with `failed == 0` (op 117 word) AND
`dom_dense == NONE_U32` (ownerless only, op 118 word) AND
`nat_w != 0` AND `nat_h != 0` AND `dec_w != 0` AND
`dec_h != 0` — the unfailed CSS background-image records
behind the both gate weighed by natural pixels — NO img_id
term (the unfailed-background natural-bytes twin of
`background_both_natural_image_bytes` op 307 on the failed
word, exactly as `failed_background_both_natural_image_bytes`
op 313 twins op 307 on the failed word; this sum twins
`unfailed_owned_both_natural_image_bytes` op 319 on the
owner gate).
Until op 322 a host auditing live background resources could
weigh the ownerless records at both dims by natural bytes
(op 307 — weigh 36 there while weighing 0 here at the
background-failed stamp), weigh the failed ownerless records
at both dims by natural bytes (op 313 — weigh 36 there
while weighing 0 here), weigh the unfailed owned records at
both dims by natural bytes (op 319 — weigh 800 there while
weighing 0 here at the owned stamps), weigh the unfailed
records at both dims by natural bytes (op 262 — weigh 800
there while weighing 0 here at the background-failed
stamp), weigh the failed records (op 233), count the
unfailed ownerless records at both dims (op 321), and read
one record's raw `failed`/`dom_dense` words (ops 117/118 —
the per-record parents) yet never how many NATURAL BYTES
the UNFAILED ownerless records stand AT BOTH DIMS in the
document without an op-117/118 scan. This sum resolves
op 322 + op 313 == op 307 and op 322 + op 319 == op 262 on
EVERY stamp (pinned 0+0==0 / 0+0==0 fresh, 0+0==0 /
0+800==800 at the owned-failed stamp img_id 9 nat 5x5 dec
3x7 beside idx0 adopted img 7 nat 20x10 dec 5x8, 0+36==36 /
0+800==800 at the background-failed stamp img 0 nat 9x1 dec
2x3, 36+0==36 / 36+800==836 at the background-adopted stamp
img 77, 0+0==0 / 0+800==800 at the bg idx2 dec_w 0 / dec_h
0 / nat_w 0 / nat_h 0 failed re-stamps — the gates drop the
re-stamp, op 307 falling to 0 — 0+36==36 / 0+0==0 at the
owned idx0/idx1 zero restamps — owned stamps move nothing
here — 72+0==72 / 72+0==72 in chrome with the unfailed
background record img 0 nat 6x3 dec 2x1 beside the failed
owned record).
Probe-verified (probe-batch200.c/.log, 0 MISMATCH): fresh
page 3 records (idx0/idx1 owned dom_dense 11/12, idx2
ownerless NONE_U32), chrome 2 records (idx0 owned 11,
idx1 ownerless); op 322 answers 0 (fallback) pre-fix and
would answer 36 page on the adopted background stamp / 72
chrome on the pinned stamps; companion ops pinned per
record (112-118) and in aggregate (306/307/308, 309/310/311,
312/313/314, 315/316/317, 318/319/320, 321, 253/254/255,
261/262/263, 232/233/234, 211, 256); reset answers 0 with
op 118 at-length 0 (never NONE_U32); reload re-registers
the records unstamped at load. Fresh cores with the bg322
titles: page 1589 / chrome 1494 (probe-batch200).
Note: the fix is built on RED `73815de`. Op 322 is the
unfailed background both-gated natural bytes after batch
199 (op 321 unfailed background both-gated count) — this sum
partitioning op 307 with op 313 and op 262 with op 319; the
both-gated owner-split family (ownerless 306/307/308, owned
309/310/311) cut by the failed word on both sides with the
unfailed-owner complement reads now (owned 318/319/320,
background 321/322). The judge is the new `ubgbothnb`
binary and Makefile rule (batch 199 fixture pattern,
transposed from `ubgbothc` on the charge) — `make
multidoc-test` wiring included in the RED commit.
Ops 0-321 untouched. No `__hk_*` prim (#19, grep-verified:
0 matches for hokka_doc_state_op in host/js_prims.c).
Wired into multidoc-test via the new rule (RED judge
73815de).

Verified (Linux, base 73815de RED): RED pre-fix
RESULT FAIL exit 1 (6 legs, judges-batch200a-red.log);
ubgbothnb RESULT PASS (targeted);
multidoc-test PASS (183 RESULT PASS legs incl.
ubgbothnb + core_snapshot, 0 FAIL);
prior family re-runs PASS (ubgbothc/uownbothdb/uownbothnb/
uownbothc/fownbothdb/fownbothnb/fownbothc/fbgbothdb/
fbgbothnb/fbgbothc/ownbothdb/ownbothnb/ownbothc/bgbothdb/
bgbothnb/bgbothc/totalbothd/totalbothb/totalbothc/bothdecg/
bothdec/bothnat/bothimg/unfailedbothdb/unfailedbothnb/
unfailedbothc — 26 binaries);
page-click exit 0; form-input ALL PASS;
pointer-selection RESULT: all checks passed;
citations PASS (2496 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch199 modulo duration/time).
v8-judge PASS in this worktree this run (all V0 judges
passed).
#206 stays OPEN.


## Batch 201 (#206): op 323 — unfailed background both-gated decoded bytes

Numeric op 323 on `hokka_doc_state_op` sums dec_w*dec_h*4 over
records with `failed == 0` (op 117 word) AND
`dom_dense == NONE_U32` (ownerless only, op 118 word) AND
`nat_w != 0` AND `nat_h != 0` AND `dec_w != 0` AND
`dec_h != 0` — the unfailed CSS background-image records
behind the both gate weighed by decoded pixels — NO img_id
term (the decoded-bytes twin of
`unfailed_background_both_natural_image_bytes` op 322 on the
charge, exactly as `failed_background_both_decoded_image_bytes`
op 314 twins `failed_background_both_natural_image_bytes`
op 313 on the charge; this sum twins op 314 on the failed
word — the unfailed-background twin of op 308; this sum
twins `unfailed_owned_both_decoded_image_bytes` op 320 on
the owner gate).
Until op 323 a host auditing live background resources could
weigh the ownerless records at both dims by decoded bytes
(op 308 — weigh 24 there while weighing 0 here at the
background-failed stamp), weigh the failed ownerless records
at both dims by decoded bytes (op 314 — weigh 24 there
while weighing 0 here), weigh the unfailed owned records at
both dims by decoded bytes (op 320 — weigh 160 there while
weighing 0 here at the owned stamps), weigh the unfailed
records at both dims by decoded bytes (op 263 — weigh 160
there while weighing 0 here at the background-failed
stamp), weigh the failed records (op 234), weigh the
unfailed ownerless records at both dims by natural bytes
(op 322), and read one record's raw `failed`/`dom_dense`
words (ops 117/118 — the per-record parents) yet never how
many DECODED BYTES the UNFAILED ownerless records stand AT
BOTH DIMS in the document without an op-117/118 scan. This
sum resolves op 323 + op 314 == op 308 and
op 323 + op 320 == op 263 on EVERY stamp (pinned 0+0==0 /
0+0==0 fresh, 0+0==0 / 0+160==160 at the owned-failed stamp
img_id 9 nat 5x5 dec 3x7 beside idx0 adopted img 7 nat
20x10 dec 5x8, 0+24==24 / 0+160==160 at the
background-failed stamp img 0 nat 9x1 dec 2x3, 24+0==24 /
24+160==184 at the background-adopted stamp img 77,
0+0==0 / 0+160==160 at the bg idx2 dec_w 0 / dec_h 0 /
nat_w 0 / nat_h 0 failed re-stamps — the gates drop the
re-stamp, op 308 falling to 0 — 0+24==24 / 0+0==0 at the
owned idx0/idx1 zero restamps — owned stamps move nothing
here — 8+0==8 / 8+0==8 in chrome with the unfailed
background record img 0 nat 6x3 dec 2x1 beside the failed
owned record).
Probe-verified (probe-batch201.c/.log, 0 MISMATCH): fresh
page 3 records (idx0/idx1 owned dom_dense 11/12, idx2
ownerless NONE_U32), chrome 2 records (idx0 owned 11,
idx1 ownerless); op 323 answers 0 (fallback) pre-fix and
would answer 24 page on the adopted background stamp / 8
chrome on the pinned stamps; companion ops pinned per
record (112-118) and in aggregate (306/307/308, 309/310/311,
312/313/314, 315/316/317, 318/319/320, 321, 322, 253/254/255,
261/262/263, 232/233/234, 211, 256); reset answers 0 with
op 118 at-length 0 (never NONE_U32); reload re-registers
the records unstamped at load. Fresh cores with the bg323
titles: page 1589 / chrome 1494 (probe-batch201).
Note: the fix is built on RED `cd797d4`. Op 323 is the
unfailed background both-gated decoded bytes after batch
200 (op 322 unfailed background both-gated natural bytes) —
this sum partitioning op 308 with op 314 and op 263 with
op 320; the both-gated owner-split family (ownerless
306/307/308, owned 309/310/311) cut by the failed word on
both sides with the unfailed-owner complement reads now
(owned 318/319/320, background 321/322/323). The judge is
the new `ubgbothdb` binary and Makefile rule (batch 200
fixture pattern, transposed from `ubgbothnb` on the
charge) — `make multidoc-test` wiring included in the RED
commit.
Ops 0-322 untouched. No `__hk_*` prim (#19, grep-verified:
0 matches for hokka_doc_state_op in host/js_prims.c).
Wired into multidoc-test via the new rule (RED judge
cd797d4).

Verified (Linux, base cd797d4 RED): RED pre-fix
RESULT FAIL exit 1 (6 legs, judges-batch201a-red.log);
ubgbothdb RESULT PASS (targeted);
multidoc-test PASS (184 RESULT PASS legs incl.
ubgbothdb + core_snapshot, 0 FAIL);
prior family re-runs PASS (ubgbothnb/ubgbothc/uownbothdb/
uownbothnb/uownbothc/fownbothdb/fownbothnb/fownbothc/
fbgbothdb/fbgbothnb/fbgbothc/ownbothdb/ownbothnb/ownbothc/
bgbothdb/bgbothnb/bgbothc/totalbothd/totalbothb/
totalbothc/bothdecg/bothdec/bothnat/bothimg/
unfailedbothdb/unfailedbothnb/unfailedbothc — 27
binaries);
page-click exit 0; form-input ALL PASS;
pointer-selection RESULT: all checks passed;
citations PASS (2503 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch200 modulo duration/time).
v8-judge PASS in this worktree this run (all V0 judges
passed).
#206 stays OPEN.


## Batch 202 (#206): op 324 — unfailed background img_id+both-gated count

Numeric op 324 on `hokka_doc_state_op` counts records with
`failed == 0` (op 117 word) AND `dom_dense == NONE_U32`
(ownerless only, op 118 word) AND `img_id != 0` (op 112 word)
AND `nat_w != 0` AND `nat_h != 0` AND `dec_w != 0` AND
`dec_h != 0` — the unfailed CSS background-image records
behind the both gate that ALSO carry an identity — the count
twin of `unfailed_background_both_image_count` op 321
(batch 199) on the img_id term — the first owner x img_id
cell on the both gate (op 321 counts without the img_id term;
`unfailed_id_nat_dec_image_count` op 277 (batch 155) counts
with the img_id term but without the owner gate; this count
twins op 277 on the owner gate).
Until op 324 a host auditing live background resources could
count the unfailed ownerless records at both dims (op 321 —
count 1 there while counting 0 here at the img_id-0 stamp),
count the unfailed adopted records at both dims (op 277 —
count 1 there while counting 0 here at the owned stamps),
count the failed ownerless records at both dims (op 312),
count every record at both dims (op 253), weigh the unfailed
ownerless records at both dims by decoded bytes (op 323),
and read one record's raw `img_id`/`failed`/`dom_dense`
words (ops 112/117/118 — the per-record parents) yet never
how many UNFAILED ownerless records stand ADOPTED AT BOTH
DIMS in the document without an op-112/117/118 scan. This
count resolves op 324 + (unfailed owned img_id+both-gated
scan) == op 277 on EVERY stamp (pinned 0+0==0 fresh,
0+1==1 at the owned stamps, 1+1==2 with the background record
adopted not-failed at img 77, 0+1==1 with the background
record adopted not-failed at img 0 — the img_id gate drops
it here while op 321 still counts it — 1+0==1 in chrome with
the background record adopted not-failed at img 5). The
count also sits inside op 321 on every stamp (pinned 1<=1 at
the background-adopted stamp, 0<=1 at the img_id-0 stamp).
Probe-verified (probe-batch202.c/.log, 0 MISMATCH): fresh
page 3 records (idx0/idx1 owned dom_dense 11/12, idx2
ownerless NONE_U32), chrome 2 records (idx0 owned 11,
idx1 ownerless); op 324 answers 0 (fallback) pre-fix and
would answer 1 page on the adopted background stamp / 1
chrome on the pinned stamps; companion ops pinned per
record (112-118) and in aggregate (306/312/321, 227/229/231,
275/276/277, 253/254/255, 261/263, 232/233/234, 211, 288/289/290,
291); reset answers 0 with op 118 at-length 0 (never NONE_U32);
reload re-registers the records unstamped at load. Fresh
cores with the bg324 titles: page 1589 / chrome 1494
(probe-batch202).
Note: the fix is built on RED `f8f351d`. Op 324 is the first
owner x img_id cell on the both gate (unfailed background
img_id+both-gated count, after batch 201 op 323 unfailed
background both-gated decoded bytes) — this count
partitioning op 277 with the owned scan and sitting inside
op 321; the both-gated owner-split family (ownerless
306/307/308, owned 309/310/311) cut by the failed word on
both sides with the unfailed-owner complement reads now
(owned 318/319/320, background 321/322/323) gains its
identity cut starting here. The judge is the new
`unfailedbgidbothc` binary and Makefile rule (batch 201
fixture pattern, hand-built stamps with the img_id flips on
the background record) — `make multidoc-test` wiring included
in the RED commit.
Ops 0-323 untouched. No `__hk_*` prim (#19, grep-verified:
0 matches for hokka_doc_state_op in host/js_prims.c).
Wired into multidoc-test via the new rule (RED judge
f8f351d).

Verified (Linux, base f8f351d RED): RED pre-fix
RESULT FAIL exit 1 (7 legs, judges-batch202a-red.log);
unfailedbgidbothc RESULT PASS (targeted);
multidoc-test PASS (RESULT PASS legs incl.
unfailedbgidbothc + core_snapshot, 0 FAIL);
prior family re-runs PASS (ubgbothdb/ubgbothnb/ubgbothc/
uownbothdb/uownbothnb/uownbothc/fownbothdb/fownbothnb/
fownbothc/fbgbothdb/fbgbothnb/fbgbothc/ownbothdb/
ownbothnb/ownbothc/bgbothdb/bgbothnb/bgbothc/totalbothd/
totalbothb/totalbothc/bothdecg/bothdec/bothnat/bothimg/
unfailedbothdb/unfailedbothnb/unfailedbothc — 28
binaries);
page-click exit 0; form-input ALL PASS;
pointer-selection RESULT: all checks passed;
citations PASS;
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch201 modulo duration/time).
v8-judge PASS in this worktree this run (all V0 judges
passed).
#206 stays OPEN.
## Batch 203 (#206): op 325 — unfailed background img_id+both-gated natural bytes

Numeric op 325 on `hokka_doc_state_op` sums `nat_w*nat_h*4` over
records with `failed == 0` (op 117 word) AND
`dom_dense == NONE_U32` (ownerless only, op 118 word) AND
`img_id != 0` (op 112 word) AND `nat_w != 0` AND `nat_h != 0`
AND `dec_w != 0` AND `dec_h != 0` — the unfailed CSS
background-image records behind the both gate that ALSO carry
an identity, weighed by natural bytes — the natural-bytes
twin of `unfailed_background_id_both_image_count` op 324
(batch 202) on the charge, exactly as
`unfailed_background_both_natural_image_bytes` op 322
(batch 200) twins op 321 on the charge and this sum twins
op 322 on the img_id term; this sum twins
`unfailed_id_nat_dec_natural_image_bytes` op 275 (batch 154)
on the owner gate.
Until op 325 a host auditing live background resources could
weigh the unfailed ownerless records at both dims by natural
bytes (op 322 — weigh 36 there while weighing 0 here at the
img_id-0 stamp), weigh the unfailed adopted records at both
dims by natural bytes (op 275 — weigh 800 there while
weighing 0 here at the owned stamps), count the unfailed
ownerless adopted records at both dims (op 324), count the
unfailed ownerless records at both dims (op 321), weigh the
failed ownerless records at both dims by natural bytes
(op 313), and read one record's raw
`img_id`/`failed`/`dom_dense` words (ops 112/117/118 — the
per-record parents) yet never how many natural bytes
UNFAILED ownerless records stand ADOPTED AT BOTH DIMS in the
document without an op-112/117/118 scan. This sum resolves
op 325 + (unfailed owned img_id+both-gated natural scan) ==
op 275 on EVERY stamp (pinned 0+0==0 fresh, 0+800==800 at
the owned stamps, 36+800==836 with the background record
adopted not-failed at img 77, 0+800==800 with the background
record adopted not-failed at img 0 — the img_id gate drops
it here while op 322 still weighs it at 36 — 72+0==72 in
chrome with the background record adopted not-failed at
img 5). The sum also sits inside op 322 on every stamp
(pinned 36<=36 at the background-adopted stamp,
0<=36 at the img_id-0 stamp).
Probe-verified (probe-batch203.c/.log, 0 MISMATCH): fresh
page 3 records (idx0/idx1 owned dom_dense 11/12, idx2
ownerless NONE_U32), chrome 2 records (idx0 owned 11,
idx1 ownerless); op 325 answers 0 (fallback) pre-fix and
would answer 36 page on the adopted background stamp / 72
chrome on the pinned stamps; companion ops pinned per
record (112-118) and in aggregate (306/312/321/322/324,
227/229/231, 275/276/277, 253/254/255, 261/263, 232/233/234,
211, 288/289/290, 291); reset answers 0 with op 118
at-length 0 (never NONE_U32); reload re-registers the
records unstamped at load. Fresh cores with the bg325
titles: page 1589 / chrome 1494 (probe-batch203).
Note: the fix is built on RED `3675006`. Op 325 is the
natural-bytes cell of the owner x img_id family on the
both gate (after batch 202 op 324 unfailed background
img_id+both-gated count) — this sum partitioning op 275
with the owned natural scan and sitting inside op 322;
the both-gated owner-split family (ownerless
306/307/308, owned 309/310/311) cut by the failed word on
both sides with the unfailed-owner complement reads now
(owned 318/319/320, background 321/322/323) gains its
identity cut starting here (324 count, 325 natural).
The judge is the new `ubgidbothnb` binary and Makefile
rule (batch 202 fixture pattern, transposed on the
charge to natural bytes) — `make multidoc-test` wiring
included in the RED commit.
Ops 0-324 untouched. No `__hk_*` prim (#19,
grep-verified: 0 matches for hokka_doc_state_op in
host/js_prims.c).
Wired into multidoc-test via the new rule (RED judge
3675006).

Verified (Linux, base 3675006 RED): RED pre-fix
RESULT FAIL exit 1 (7 legs, judges-batch203a-red.log);
ubgidbothnb RESULT PASS (targeted);
multidoc-test PASS (186 RESULT PASS legs incl.
ubgidbothnb + core_snapshot, 0 FAIL);
prior family re-runs PASS (ubgbothdb/ubgbothnb/ubgbothc/
uownbothdb/uownbothnb/uownbothc/fownbothdb/fownbothnb/
fownbothc/fbgbothdb/fbgbothnb/fbgbothc/ownbothdb/
ownbothnb/ownbothc/bgbothdb/bgbothnb/bgbothc/totalbothd/
totalbothb/totalbothc/bothdecg/bothdec/bothnat/bothimg/
unfailedbothdb/unfailedbothnb/unfailedbothc/
unfailedbgidbothc — 30 binaries);
page-click exit 0; form-input ALL PASS;
pointer-selection RESULT: all checks passed;
citations PASS (2517 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch202 modulo duration/time;
execution_summary equal).
v8-judge PASS in this worktree this run (all V0 judges
passed).
#206 stays OPEN.


## Batch 204 — unfailed background img_id+both-gated decoded bytes (op 326)

Op 326 sums dec_w*dec_h*4 over records with failed==0 AND
dom_dense==NONE_U32 AND img_id!=0 AND nat_w/nat_h AND
dec_w/dec_h nonzero — the decoded-bytes twin of
unfailed_background_id_both_natural_image_bytes op 325
(batch 203) on the charge, exactly as
unfailed_background_both_decoded_image_bytes op 323
(batch 201) twins op 322 on the charge and this sum twins
op 323 on the img_id term. This sum twins
unfailed_id_nat_dec_decoded_image_bytes op 276 (batch 154)
on the owner gate. This sum and the unfailed owned
img_id+both-gated decoded scan partition op 276 on every
stamp (pinned 0+0==0 fresh, 0+160==160 at the owned stamps,
24+160==184 with the background record adopted not-failed
at img 77, 0+160==160 with the background record adopted
not-failed at img 0 — the img_id gate drops it here while
op 323 still weighs it at 24 — 8+0==8 in chrome with the
background record adopted not-failed at img 5). The sum
also sits inside op 323 on every stamp (pinned 24<=24 at
the background-adopted stamp, 0<=24 at the img_id-0 stamp,
8<=8 in chrome).
Probe-verified (probe-batch204.c/.log, 0 MISMATCH): fresh
page 3 records (idx0/idx1 owned dom_dense 11/12, idx2
ownerless NONE_U32), chrome 2 records (idx0 owned 11,
idx1 ownerless); op 326 answers 0 (fallback) pre-fix and
would answer 24 page on the adopted background stamp / 8
chrome on the pinned stamps; companion ops pinned per
record (112-118) and in aggregate (306/312/313/314/321/322/
323/324/325, 227/229/231, 275/276/277, 253/254/255, 261/263,
232/233/234, 211, 288/289/290, 291); reset answers 0 with
op 118 at-length 0 (never NONE_U32); reload re-registers
the records unstamped at load. Fresh cores with the bg326
titles: page 1589 / chrome 1494 (probe-batch204).
Note: the fix is built on RED `156b3c6`. Op 326 completes
the unfailed background img_id+both family on the both
gate (324 count, 325 natural, 326 decoded) — this sum
partitioning op 276 with the owned decoded scan and
sitting inside op 323.
The judge is the new `ubgidbothdb` binary and Makefile
rule (batch 203 fixture pattern, transposed on the charge
to decoded bytes) — `make multidoc-test` wiring included
in the RED commit.
Ops 0-325 untouched. No `__hk_*` prim (#19).
Wired into multidoc-test via the new rule (RED judge
156b3c6).

Verified (Linux, base 156b3c6 RED): RED pre-fix
RESULT FAIL exit 1 (7 legs, judges-batch204a-red.log);
ubgidbothdb RESULT PASS (targeted);
multidoc-test PASS (187 RESULT PASS legs incl.
ubgidbothdb + core_snapshot, 0 FAIL);
prior family re-runs PASS (ubgbothdb/ubgbothnb/ubgbothc/
uownbothdb/uownbothnb/uownbothc/fownbothdb/fownbothnb/
fownbothc/fbgbothdb/fbgbothnb/fbgbothc/ownbothdb/
ownbothnb/ownbothc/bgbothdb/bgbothnb/bgbothc/totalbothd/
totalbothb/totalbothc/bothdecg/bothdec/bothnat/bothimg/
unfailedbothdb/unfailedbothnb/unfailedbothc/
unfailedbgidbothc/ubgidbothnb — 30 binaries);
page-click exit 0; form-input ALL PASS;
pointer-selection RESULT: all checks passed;
citations PASS (2524 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch203 modulo duration/time;
execution_summary equal).
v8-judge PASS in this worktree this run (all V0 judges
passed).
#206 stays OPEN.


## Batch 205 — unfailed owned img_id+both-gated count (op 327)

Op 327 counts records with failed==0 AND dom_dense!=NONE_U32
AND img_id!=0 AND nat_w/nat_h AND dec_w/dec_h nonzero — the
count twin of unfailed_owned_both_image_count op 318
(batch 196) on the img_id term, exactly as
unfailed_background_id_both_image_count op 324 (batch 202)
twins op 321 on the img_id term and this count twins op 324
on the owner gate — the first cell of the owned mirror of
the unfailed background family (324/325/326). This count
twins unfailed_id_nat_dec_image_count op 277 (batch 155) on
the owner gate. This count and op 324 partition op 277 on
every stamp (pinned 0+0==0 fresh, 1+0==1 at the owned stamps,
1+1==2 with the background record adopted not-failed at img
77, 1+0==1 with the background record adopted not-failed at
img 0 — the img_id gate drops the background record from op
324 while op 321 still counts it and this count holds at 1 —
0+1==1 in chrome with the background record adopted
not-failed at img 5 and no owned record at both dims). The
count also sits inside op 318 on every stamp (pinned 1<=1 at
the owned stamps, 0<=0 in chrome).
Probe-verified (probe-batch205.c/.log, 0 MISMATCH): fresh
page 3 records (idx0/idx1 owned dom_dense 11/12, idx2
ownerless NONE_U32), chrome 2 records (idx0 owned 11,
idx1 ownerless); op 327 answers 0 (fallback) pre-fix and
would answer 1 page at the owned stamps / 0 chrome on the
pinned stamps; companion ops pinned per record (112-118)
and in aggregate (306/312/318/319/320/321/322/323/324/325/
326, 227/229/231, 275/276/277, 253/254/255, 261/263,
232/233/234, 211, 288/289/290, 291); reset answers 0 with
op 118 at-length 0 (never NONE_U32); reload re-registers
the records unstamped at load. Fresh cores with the bg327
titles: page 1589 / chrome 1494 (probe-batch205).
Note: the fix is built on RED `004427b`. Op 327 opens the
unfailed owned img_id+both family on the both gate (327
count, then natural and decoded charges) — this count
partitioning op 277 with op 324 and sitting inside op 318.
The judge is the new `uownidbothc` binary and Makefile
rule (batch 204 fixture pattern, transposed on the owner
gate and the charge to count) — `make multidoc-test`
wiring included in the RED commit.
Ops 0-326 untouched. No `__hk_*` prim (#19,
grep-verified: 0 matches for hokka_doc_state_op in
host/js_prims.c).
Wired into multidoc-test via the new rule (RED judge
004427b).

Verified (Linux, base 004427b RED): RED pre-fix
RESULT FAIL exit 1 (20 legs, judges-batch205a-red.log);
uownidbothc RESULT PASS (targeted);
multidoc-test PASS (188 RESULT PASS legs incl.
uownidbothc + core_snapshot, 0 FAIL);
prior family re-runs PASS (ubgbothdb/ubgbothnb/ubgbothc/
uownbothdb/uownbothnb/uownbothc/fownbothdb/fownbothnb/
fownbothc/fbgbothdb/fbgbothnb/fbgbothc/ownbothdb/
ownbothnb/ownbothc/bgbothdb/bgbothnb/bgbothc/totalbothd/
totalbothb/totalbothc/bothdecg/bothdec/bothnat/bothimg/
unfailedbothdb/unfailedbothnb/unfailedbothc/
unfailedbgidbothc/ubgidbothnb/ubgidbothdb — 31 binaries);
page-click exit 0; form-input ALL PASS;
pointer-selection RESULT: all checks passed;
citations PASS (2531 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch204 modulo duration/time;
execution_summary equal).
v8-judge PASS in this worktree this run (all V0 judges
passed).
#206 stays OPEN.

## Batch 206 — unfailed owned img_id+both-gated natural bytes (op 328)

Op 328 sums nat_w*nat_h*4 over records with failed==0 AND
dom_dense!=NONE_U32 AND img_id!=0 AND nat_w/nat_h AND
dec_w/dec_h nonzero — the natural-bytes twin of
unfailed_owned_id_both_image_count op 327 (batch 205) on
the charge, exactly as
unfailed_background_id_both_natural_image_bytes op 325
(batch 203) twins op 324 on the charge and this sum twins
op 327 on the charge. This sum twins
unfailed_owned_both_natural_image_bytes op 319 (batch
197) on the img_id term and
unfailed_id_nat_dec_natural_image_bytes op 275 (batch
154) on the owner gate, and twins op 325 on the owner
gate. This sum and op 325 partition op 275 on every
stamp (pinned 0+0==0 fresh, 800+0==800 at the owned
stamps, 800+36==836 with the background record adopted
not-failed at img 77, 800+0==800 with the background
record adopted not-failed at img 0 — the img_id gate
drops the background record from op 325 while op 322
still weighs it at 36 and this sum holds at 800 —
0+72==72 in chrome with the background record adopted
not-failed at img 5 and no owned record at both dims).
The sum also sits inside op 319 on every stamp (pinned
800<=800 at the owned stamps, 0<=0 in chrome).
Probe-verified (probe-batch206.c/.log, 0 MISMATCH):
fresh page 3 records (idx0/idx1 owned dom_dense 11/12,
idx2 ownerless NONE_U32), chrome 2 records (idx0 owned
11, idx1 ownerless); op 328 answers 0 (fallback) pre-fix
and would answer 800 page at the owned stamps / 0
chrome on the pinned stamps; companion ops pinned per
record (112-118) and in aggregate (306/312/313/314/318/
319/320/321/322/323/324/325/326/327, 227/229/231, 275/
276/277, 253/254/255, 261/263, 232/233/234, 211,
288/289/290, 291); reset answers 0 with op 118
at-length 0 (never NONE_U32); reload re-registers the
records unstamped at load. Fresh cores with the bg328
titles: page 1589 / chrome 1494 (probe-batch206).
Note: the fix is built on RED `88b6a51`. Op 328 is the
second cell of the unfailed owned img_id+both family on
the both gate (327 count, this natural charge, then
decoded) — this sum partitioning op 275 with op 325 and
sitting inside op 319. The judge is the new
`uownidbothnb` binary and Makefile rule (batch 203
fixture pattern, transposed on the owner gate) —
`make multidoc-test` wiring included in the RED commit.
Ops 0-327 untouched. No `__hk_*` prim (#19,
grep-verified: 0 matches for hokka_doc_state_op in
host/js_prims.c).
Wired into multidoc-test via the new rule (RED judge
88b6a51).

Verified (Linux, base 88b6a51 RED): RED pre-fix
RESULT FAIL exit 1 (20 legs, judges-batch206a-red.log);
uownidbothnb RESULT PASS (targeted);
multidoc-test PASS (189 RESULT PASS legs incl.
uownidbothnb + core_snapshot, 0 FAIL);
prior family re-runs PASS (ubgbothdb/ubgbothnb/ubgbothc/
uownbothdb/uownbothnb/uownbothc/fownbothdb/fownbothnb/
fownbothc/fbgbothdb/fbgbothnb/fbgbothc/ownbothdb/
ownbothnb/ownbothc/bgbothdb/bgbothnb/bgbothc/totalbothd/
totalbothb/totalbothc/bothdecg/bothdec/bothnat/bothimg/
unfailedbothdb/unfailedbothnb/unfailedbothc/
unfailedbgidbothc/ubgidbothnb/ubgidbothdb/uownidbothc
— 32 binaries);
page-click exit 0; form-input ALL PASS;
pointer-selection RESULT: all checks passed;
citations PASS (2538 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch205 modulo duration/time;
execution_summary equal).
v8-judge PASS in this worktree this run (all V0 judges
passed; initial stale-cargo-cache failure on removed
host/primitives.c/v8_abi.c inputs resolved by touching
host/v8-host/build.rs — no source change).
#206 stays OPEN.

## Batch 207 — unfailed owned img_id+both-gated decoded bytes (op 329)

Op 329 sums dec_w*dec_h*4 over records with failed==0 AND
dom_dense!=NONE_U32 AND img_id!=0 AND nat_w/nat_h AND
dec_w/dec_h nonzero — the decoded-bytes twin of
unfailed_owned_id_both_natural_image_bytes op 328
(batch 206) on the charge, exactly as
unfailed_background_id_both_decoded_image_bytes op 326
(batch 204) twins op 325 on the charge and this sum twins
op 328 on the charge, completing the unfailed owned
img_id+both family on the both gate (327 count / 328
natural / this decoded sum, the owned mirror of the
unfailed background family 324/325/326). This sum twins
unfailed_owned_both_decoded_image_bytes op 320 (batch
198) on the img_id term and
unfailed_id_nat_dec_decoded_image_bytes op 276 (batch
154) on the owner gate, and twins op 326 on the owner
gate. This sum and op 326 partition op 276 on every
stamp (pinned 0+0==0 fresh, 160+0==160 at the owned
stamps, 160+24==184 with the background record adopted
not-failed at img 77, 160+0==160 with the background
record adopted not-failed at img 0 — the img_id gate
drops the background record from op 326 while op 323
still weighs it at 24 and this sum holds at 160 —
0+8==8 in chrome with the background record adopted
not-failed at img 5 and no owned record at both dims).
The sum also sits inside op 320 on every stamp (pinned
160<=160 at the owned stamps, 0<=0 in chrome).
Probe-verified (probe-batch207.c/.log, 0 MISMATCH):
fresh page 3 records (idx0/idx1 owned dom_dense 11/12,
idx2 ownerless NONE_U32), chrome 2 records (idx0 owned
11, idx1 ownerless); op 329 answers 0 (fallback) pre-fix
and would answer 160 page at the owned stamps / 0
chrome on the pinned stamps; companion ops pinned per
record (112-118) and in aggregate (318/319/320/321/
322/323/324/325/326/327/328, 227/229/231, 275/276/277,
253/254/255, 261/263, 232/233/234, 211, 288/289/290,
291); reset answers 0 with op 118 at-length 0 (never
NONE_U32); reload re-registers the records unstamped at
load. Fresh cores with the bg329 titles: page 1589 /
chrome 1494 (probe-batch207).
Note: the fix is built on RED `22dd3cd`. Op 329 completes
the unfailed owned img_id+both family on the both gate
(327 count, 328 natural, this decoded charge) — this sum
partitioning op 276 with op 326 and sitting inside
op 320. The judge is the new `uownidbothdb` binary and
Makefile rule (batch 204 fixture pattern, transposed on
the owner gate) — `make multidoc-test` wiring included
in the RED commit. Ops 0-328 untouched. No `__hk_*`
prim (#19, grep-verified: 0 matches for
hokka_doc_state_op in host/js_prims.c).
Wired into multidoc-test via the new rule (RED judge
22dd3cd).

Verified (Linux, base 22dd3cd RED): RED pre-fix
RESULT FAIL exit 1 (20 legs, judges-batch207a-red.log);
uownidbothdb RESULT PASS (targeted);
multidoc-test PASS (190 RESULT PASS legs incl.
uownidbothdb + core_snapshot, 0 FAIL);
prior family re-runs PASS (ubgbothdb/ubgbothnb/ubgbothc/
uownbothdb/uownbothnb/uownbothc/fownbothdb/fownbothnb/
fownbothc/fbgbothdb/fbgbothnb/fbgbothc/ownbothdb/
ownbothnb/ownbothc/bgbothdb/bgbothnb/bgbothc/totalbothd/
totalbothb/totalbothc/bothdecg/bothdec/bothnat/bothimg/
unfailedbothdb/unfailedbothnb/unfailedbothc/
unfailedbgidbothc/ubgidbothnb/ubgidbothdb/uownidbothc/
uownidbothnb — 33 binaries);
page-click exit 0; form-input ALL PASS;
pointer-selection RESULT: all checks passed;
citations PASS (2545 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch206 modulo duration/time;
execution_summary equal).
v8-judge PASS in this worktree this run (all V0 judges
passed).
#206 stays OPEN.

## Batch 208 — failed background img_id+both-gated count (op 330)

Op 330 counts records with failed!=0 AND dom_dense==NONE_U32
AND img_id!=0 AND nat_w/nat_h AND dec_w/dec_h nonzero — the
count twin of failed_background_both_image_count op 312
(batch 190) on the img_id term, opening the failed
background img_id+both family on the both gate (count op
330, then natural and decoded charges; the failed mirror
of the unfailed background family 324/325/326). This count
twins failed_id_nat_dec_image_count op 227 (batch 106) on
the owner gate and unfailed_background_id_both_image_count
op 324 (batch 202) on the failed gate, and twins op 324 on
the failed gate. This count and the failed owned
img_id+both-gated count scan partition op 227 on every
stamp (pinned 0+0==0 fresh, 0+1==1 at the owned stamps,
1+1==2 with the background record failed at img 77,
0+1==1 with the background record failed at img 0 — the
img_id gate drops it here while op 312 still counts it —
0+1==1 with the background record adopted not-failed at
img 77 — the failed gate drops it here while op 324
counts it — 0+1==1 in chrome with the failed owned record
and the background record adopted not-failed at img 5).
The count also sits inside op 312 on every stamp (pinned
1<=1 at the background-failed stamp, 0<=1 at the img_id-0
stamp).
Probe-verified (probe-batch208.c/.log, 0 MISMATCH): fresh
page 3 records (idx0/idx1 owned dom_dense 11/12, idx2
ownerless NONE_U32), chrome 2 records (idx0 owned 11,
idx1 ownerless); op 330 answers 0 (fallback) pre-fix and
would answer 1 page at the bg-failed-img77 stamp / 0
chrome on the pinned stamps; companion ops pinned per
record (112-118) and in aggregate (306/312/313/314/315/
316/317/318/319/320/321/322/323/324/325/326/327/328/329,
227/229/231, 275/276/277, 253/254/255, 261/263, 232/233/234,
211, 288/289/290, 291); reset answers 0 with op 118
at-length 0 (never NONE_U32); reload re-registers the
records unstamped at load. Fresh cores with the bg330
titles: page 1589 / chrome 1494 (probe-batch208).
Note: the fix is built on RED `04d562f`. Op 330 opens the
failed background img_id+both family on the both gate
(330 count, then natural and decoded charges) — this count
partitioning op 227 with the failed owned scan and sitting
inside op 312. The judge is the new `fbgbothidc` binary
and Makefile rule (batch 207 fixture pattern, transposed
on the failed gate and the charge to count) — `make
multidoc-test` wiring included in the RED commit. Ops
0-329 untouched. No `__hk_*` prim (#19, grep-verified: 0
matches for hokka_doc_state_op in host/js_prims.c).
Wired into multidoc-test via the new rule (RED judge
04d562f).

Verified (Linux, base 04d562f RED): RED pre-fix
RESULT FAIL exit 1 (1 leg, judges-batch208a-red.log);
fbgbothidc RESULT PASS (targeted);
multidoc-test PASS (191 RESULT PASS legs incl.
fbgbothidc + core_snapshot, 0 FAIL);
prior family re-runs PASS (ubgbothdb/ubgbothnb/ubgbothc/
uownbothdb/uownbothnb/uownbothc/fownbothdb/fownbothnb/
fownbothc/fbgbothdb/fbgbothnb/fbgbothc/ownbothdb/
ownbothnb/ownbothc/bgbothdb/bgbothnb/bgbothc/totalbothd/
totalbothb/totalbothc/bothdecg/bothdec/bothnat/bothimg/
unfailedbothdb/unfailedbothnb/unfailedbothc/
unfailedbgidbothc/ubgidbothnb/ubgidbothdb/uownidbothc/
uownidbothnb/uownidbothdb — 34 binaries);
page-click exit 0; form-input ALL PASS;
pointer-selection RESULT: all checks passed;
citations PASS (2552 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch207 modulo duration/time;
execution_summary equal).
v8-judge PASS in this worktree this run (all V0 judges
passed).
#206 stays OPEN.

## Batch 209 — failed background img_id+both-gated natural bytes (op 331)

Op 331 sums nat_w*nat_h*4 over records with failed!=0 AND
dom_dense==NONE_U32 AND img_id!=0 AND nat_w/nat_h AND
dec_w/dec_h nonzero — the natural-bytes twin of
failed_background_id_both_image_count op 330 (batch 208) on
the charge, exactly as failed_background_both_natural_image_bytes
op 313 (batch 191) twins failed_background_both_image_count
op 312 (batch 190), continuing the failed background
img_id+both family on the both gate (330 count / 331 natural
/ decoded follows; the failed mirror of the unfailed
background family 324/325/326). This sum twins
failed_id_nat_dec_natural_image_bytes op 228 (batch 107) on
the owner gate and unfailed_background_id_both_natural_image_bytes
op 325 (batch 203) on the failed gate, and twins op 325 on
the failed gate. This sum and the failed owned
img_id+both-gated natural scan partition op 228 on every
stamp (pinned 0+0==0 fresh, 0+100==100 at the owned stamps,
36+100==136 with the background record failed at img 77,
0+100==100 with the background record failed at img 0 — the
img_id gate drops it here while op 313 still weighs it at
36 — 0+100==100 with the background record adopted
not-failed at img 77 — the failed gate drops it here while
op 325 weighs it at 36 — 72+64==136 in chrome with the
background record failed at img 5 beside the failed owned
record — 0+64==64 in chrome with the background record
adopted not-failed at img 5). The sum also sits inside
op 313 on every stamp (pinned 36<=36 at the
background-failed stamp, 0<=36 at the img_id-0 stamp,
72<=72 in chrome at the bg-failed stamp).
Probe-verified (probe-batch209.c/.log, 0 MISMATCH): fresh
page 3 records (idx0/idx1 owned dom_dense 11/12, idx2
ownerless NONE_U32), chrome 2 records (idx0 owned 11,
idx1 ownerless); op 331 answers 0 (fallback) pre-fix and
would answer 36 page at the bg-failed-img77 stamp / 72
chrome at the bg-failed-img5 stamp / 0 chrome on the pinned
stamps; companion ops pinned per record (112-118) and in
aggregate (306/312/313/314/315/316/317/318/319/320/321/
322/323/324/325/326/327/328/329/330, 227/228/229/231,
275/276/277, 253/254/255, 261/263, 232/233/234, 211,
288/289/290, 291); reset answers 0 with op 118 at-length
0 (never NONE_U32); reload re-registers the records
unstamped at load. Fresh cores with the bg331 titles:
page 1589 / chrome 1494 (probe-batch209).
Note: the fix is built on RED `004e61b`. Op 331 continues
the failed background img_id+both family on the both gate
(330 count / 331 natural, decoded follows) — this sum
partitioning op 228 with the failed owned scan and sitting
inside op 313. The judge is the new `fbgbothidnb` binary
and Makefile rule (batch 208 fixture pattern, transposed
on the charge to natural bytes and the partition parent
op 227 to op 228) — `make multidoc-test` wiring included
in the RED commit. Ops 0-330 untouched. No `__hk_*` prim
(#19, grep-verified: 0 matches for hokka_doc_state_op in
host/js_prims.c).
Wired into multidoc-test via the new rule (RED judge
004e61b).

Verified (Linux, base 004e61b RED): RED pre-fix
RESULT FAIL exit 1 (3 legs, judges-batch209a-red.log);
fbgbothidnb RESULT PASS (targeted);
multidoc-test PASS (192 RESULT PASS legs incl.
fbgbothidnb + core_snapshot, 0 FAIL);
prior family re-runs PASS (ubgbothdb/ubgbothnb/ubgbothc/
uownbothdb/uownbothnb/uownbothc/fownbothdb/fownbothnb/
fownbothc/fbgbothdb/fbgbothnb/fbgbothc/ownbothdb/
ownbothnb/ownbothc/bgbothdb/bgbothnb/bgbothc/totalbothd/
totalbothb/totalbothc/bothdecg/bothdec/bothnat/bothimg/
unfailedbothdb/unfailedbothnb/unfailedbothc/
unfailedbgidbothc/ubgidbothnb/ubgidbothdb/uownidbothc/
uownidbothnb/uownidbothdb/fbgbothidc — 35 binaries);
page-click exit 0; form-input ALL PASS;
pointer-selection RESULT: all checks passed;
citations PASS (2559 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch208 modulo duration/time;
execution_summary equal).
v8-judge PASS in this worktree this run (all V0 judges
passed).
#206 stays OPEN.

## Batch 210 — failed background img_id+both-gated decoded bytes (op 332)

Op 332 sums dec_w*dec_h*4 over records with failed!=0 AND
dom_dense==NONE_U32 AND img_id!=0 AND nat_w/nat_h AND
dec_w/dec_h nonzero — the decoded-bytes twin of
failed_background_id_both_image_count op 330 (batch 208) on
the charge and of failed_background_id_both_natural_image_bytes
op 331 (batch 209) on the charge, exactly as
failed_background_both_decoded_image_bytes op 314 (batch 192)
twins failed_background_both_image_count op 312 (batch 190),
completing the failed background img_id+both family on the
both gate (330 count / 331 natural / 332 decoded; the failed
mirror of the unfailed background family 324/325/326). This
sum twins failed_id_nat_dec_decoded_image_bytes op 229
(batch 107) on the owner gate and
unfailed_background_id_both_decoded_image_bytes op 326
(batch 204) on the failed gate. This sum and the failed owned
img_id+both-gated decoded scan partition op 229 on every
stamp (pinned 0+0==0 fresh, 0+84==84 at the owned stamps,
24+84==108 with the background record failed at img 77,
0+84==84 with the background record failed at img 0 — the
img_id gate drops it here while op 314 still weighs it at
24 — 0+84==84 with the background record adopted
not-failed at img 77 — the failed gate drops it here while
op 326 weighs it at 24 — 8+48==56 in chrome with the
background record failed at img 5 beside the failed owned
record — 0+48==48 in chrome with the background record
adopted not-failed at img 5). The sum also sits inside
op 314 on every stamp (pinned 24<=24 at the
background-failed stamp, 0<=24 at the img_id-0 stamp,
8<=8 in chrome at the bg-failed stamp).
Probe-verified (probe-batch210.c/.log, 0 MISMATCH): fresh
page 3 records (idx0/idx1 owned dom_dense 11/12, idx2
ownerless NONE_U32), chrome 2 records (idx0 owned 11,
idx1 ownerless); op 332 answers 0 (fallback) pre-fix and
would answer 24 page at the bg-failed-img77 stamp / 8
chrome at the bg-failed-img5 stamp / 0 chrome on the pinned
stamps; companion ops pinned per record (112-118) and in
aggregate (306/312/313/314/315/316/317/318/319/320/321/
322/323/324/325/326/327/328/329/330/331, 227/228/229/231,
275/276/277, 253/254/255, 261/263, 232/233/234, 211,
288/289/290, 291); reset answers 0 with op 118 at-length
0 (never NONE_U32); reload re-registers the records
unstamped at load. Fresh cores with the bg332 titles:
page 1589 / chrome 1494 (probe-batch210).
Note: the fix is built on RED `6562aa1`. Op 332 completes
the failed background img_id+both family on the both gate
(330 count / 331 natural / 332 decoded) — this sum
partitioning op 229 with the failed owned scan and sitting
inside op 314. The judge is the new `fbgbothidb` binary
and Makefile rule (batch 209 fixture pattern, transposed
on the charge to decoded bytes and the partition parent
op 228 to op 229) — `make multidoc-test` wiring included
in the RED commit. Ops 0-331 untouched. No `__hk_*` prim
(#19, grep-verified: 0 matches for hokka_doc_state_op in
host/js_prims.c).
Wired into multidoc-test via the new rule (RED judge
6562aa1).

Verified (Linux, base 6562aa1 RED): RED pre-fix
RESULT FAIL exit 1 (3 legs, judges-batch210a-red.log);
fbgbothidb RESULT PASS (targeted);
multidoc-test PASS (193 RESULT PASS legs incl.
fbgbothidb + core_snapshot, 0 FAIL);
prior family re-runs PASS (ubgbothdb/ubgbothnb/ubgbothc/
uownbothdb/uownbothnb/uownbothc/fownbothdb/fownbothnb/
fownbothc/fbgbothdb/fbgbothnb/fbgbothc/ownbothdb/
ownbothnb/ownbothc/bgbothdb/bgbothnb/bgbothc/totalbothd/
totalbothb/totalbothc/bothdecg/bothdec/bothnat/bothimg/
unfailedbothdb/unfailedbothnb/unfailedbothc/
unfailedbgidbothc/ubgidbothnb/ubgidbothdb/uownidbothc/
uownidbothnb/uownidbothdb/fbgbothidc/fbgbothidnb — 36
binaries);
page-click exit 0; form-input ALL PASS;
pointer-selection RESULT: all checks passed;
citations PASS (2566 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch209 modulo duration/time;
execution_summary equal).
v8-judge PASS in this worktree this run (all V0 judges
passed).
#206 stays OPEN.

## Batch 211 — failed owned img_id+both-gated count (op 333)

Op 333 counts records with failed!=0 AND dom_dense!=NONE_U32
AND img_id!=0 AND nat_w/nat_h AND dec_w/dec_h nonzero — the
count twin of failed_owned_both_image_count op 315 (batch 193)
on the img_id term, exactly as failed_background_id_both_image_
count op 330 (batch 208) twins failed_background_both_image_
count op 312 (batch 190) on the img_id term and this count
twins op 330 on the owner gate — opening the failed owned
img_id+both family on the both gate (count op 333, then natural
and decoded charges; the failed mirror of the unfailed owned
family 327/328/329). This count twins
failed_id_nat_dec_image_count op 227 (batch 106) on the owner
gate and unfailed_owned_id_both_image_count op 327 (batch 205)
on the failed gate. This count and op 330 partition op 227 on
every stamp (pinned 0+0==0 fresh, 0+0==0 at the owned adopted
stamp, 1+0==1 with the owned record stamp-failed at img 9,
1+0==1 with the background record failed at img 0 — the owner
gate holds it out here while op 330 still holds at 0 and op
312 counts it — 1+0==1 with the background record adopted
not-failed at img 77 — the owner gate holds it out here while
op 324 counts it — 1+0==1 with the background record adopted
not-failed at img 0 — 1+1==2 with the background record failed
at img 77 — 1+0==1 with the background record failed at img 0
again — 2+0==2 with the second owned record stamp-failed at
img 7 beside the surviving failed owned record — 1+0==1 with
that record re-stamped failed at img_id 0 — the img_id gate
drops it here while op 315 still counts 2 — 1+1==2 in chrome
with the background record failed at img 5 beside the failed
owned record — 1+0==1 in chrome with the background record
adopted not-failed at img 5). The count also sits inside op
315 on every stamp (pinned 1<=1 at the owned-failed stamps,
2<=2 at the second-failed-owned stamp, 1<=2 at the owned
img_id-0 stamp, 0<=0 at the owned zero-dims stamps, 1<=1 in
chrome).
Probe-verified (probe-batch211.c/.log, 0 MISMATCH): fresh
page 3 records (idx0/idx1 owned dom_dense 11/12, idx2
ownerless NONE_U32), chrome 2 records (idx0 owned 11,
idx1 ownerless); op 333 answers 0 (fallback) pre-fix and
would answer 1 page at the owned-failed stamps / 2 page at
the second-failed-owned stamp / 1 chrome at the owned-failed
stamp / 0 chrome on the pinned stamps; companion ops pinned
per record (112-118) and in aggregate (306/309/310/311/
312/313/314/315/316/317/318/319/320/321/322/323/324/325/326/
327/328/329/330/331/332, 227/228/229/231, 275/276/277,
253/254/255, 261/263, 232/233/234, 211, 288/289/290, 291);
reset answers 0 with op 118 at-length 0 (never NONE_U32);
reload re-registers the records unstamped at load. Fresh
cores with the own333 titles: page 1590 / chrome 1495
(probe-batch211).
Note: the fix is built on RED `76bb976`. Op 333 opens the
failed owned img_id+both family on the both gate (count op
333, then natural and decoded charges) — this count
partitioning op 227 with op 330 and sitting inside op 315.
The judge is the new `fownbothidc` binary and Makefile rule
(batch 208 fixture pattern, transposed on the owner gate) —
`make multidoc-test` wiring included in the RED commit. One
judge leg corrected in the fix commit (reload chrome pin
0 -> 1: chrome records are never reset, probe-batch211 reload
pred chrome=1; the opener's generator carries the same
correction). Ops 0-332 untouched. No `__hk_*` prim (#19,
grep-verified: 0 matches for hokka_doc_state_op in
host/js_prims.c).
Wired into multidoc-test via the new rule (RED judge
76bb976).

Verified (Linux, base 76bb976 RED): RED pre-fix
RESULT FAIL exit 1 (29 legs, judges-batch211a-red.log);
fownbothidc RESULT PASS (targeted);
multidoc-test PASS (194 RESULT PASS legs incl.
fownbothidc + core_snapshot, 0 FAIL);
prior family re-runs PASS (ubgbothdb/ubgbothnb/ubgbothc/
uownbothdb/uownbothnb/uownbothc/fownbothdb/fownbothnb/
fownbothc/fbgbothdb/fbgbothnb/fbgbothc/ownbothdb/
ownbothnb/ownbothc/bgbothdb/bgbothnb/bgbothc/totalbothd/
totalbothb/totalbothc/bothdecg/bothdec/bothnat/bothimg/
unfailedbothdb/unfailedbothnb/unfailedbothc/
unfailedbgidbothc/ubgidbothnb/ubgidbothdb/uownidbothc/
uownidbothnb/uownidbothdb/fbgbothidc/fbgbothidnb/
fbgbothidb — 37 binaries);
page-click exit 0; form-input ALL PASS;
pointer-selection RESULT: all checks passed;
citations PASS (2573 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch210 modulo duration/time;
execution_summary equal).
v8-judge PASS in this worktree this run (all V0 judges
passed).
#206 stays OPEN.


## Batch 212 — failed owned img_id+both-gated natural bytes (op 334)

Op 334 sums nat_w*nat_h*4 over records with failed!=0 AND
dom_dense!=NONE_U32 AND img_id!=0 AND nat_w/nat_h AND
dec_w/dec_h nonzero — the natural-bytes twin of
failed_owned_id_both_image_count op 333 (batch 211) on the
charge, exactly as failed_background_id_both_natural_image_
bytes op 331 (batch 209) twins failed_background_id_both_
image_count op 330 (batch 208) on the charge, continuing
the failed owned img_id+both family on the both gate
(count op 333 / natural op 334 / decoded follows; the
failed mirror of the unfailed owned family 327/328/329).
This sum twins failed_id_nat_dec_natural_image_bytes
op 228 (batch 107) on the owner gate and
unfailed_owned_id_both_natural_image_bytes op 328
(batch 206) on the failed gate. This sum and op 331
partition op 228 on every stamp (pinned 0+0==0 fresh,
0+0==0 at the owned adopted stamp, 100+0==100 with the
owned record itself stamp-failed at img 9, 100+0==100
with the background record failed at img 0 — the owner
gate holds it out here while op 331 still holds at 0 and
op 313 weighs it at 36 — 100+0==100 with the background
record adopted not-failed at img 77 — the owner gate
holds it out here while op 325 weighs it at 36 —
100+0==100 with the background record adopted not-failed
at img 0 — 100+36==136 with the background record failed
at img 77 — 100+0==100 with the background record failed
at img 0 again — 900+0==900 with the second owned record
stamp-failed at img 7 beside the surviving failed owned
record — 100+0==100 with that record re-stamped failed at
img_id 0 — the img_id gate drops it here while op 316
still weighs 900 — 64+72==136 in chrome with the
background record failed at img 5 beside the failed owned
record — 64+0==64 in chrome with the background record
adopted not-failed at img 5). The sum also sits inside
op 316 on every stamp (pinned 100<=100 at the
owned-failed stamps, 900<=900 at the second-failed-owned
stamp, 100<=900 at the owned img_id-0 stamp, 0<=0 at the
owned zero-dims stamps, 64<=64 in chrome).
Probe-derived (derive-batch212.py from probe-batch211
per-record words, 70 stamp/doc rows 0 MISMATCH): fresh
page 3 records (idx0/idx1 owned dom_dense 11/12, idx2
ownerless NONE_U32), chrome 2 records (idx0 owned 11,
idx1 ownerless); op 334 answers 0 (fallback) pre-fix and
would answer 100 page at the owned-failed stamps / 900
page at the second-failed-owned stamp / 100 page at the
img_id-0 stamp / 64 chrome at the owned-failed stamp / 0
on the pinned stamps; companion ops pinned per record
(112-118) and in aggregate (306/309/310/311/312/313/314/
315/316/317/318/319/320/321/322/323/324/325/326/327/328/
329/330/331/332/333, 227/228/229/231, 275/276/277,
253/254/255, 261/263, 232/233/234, 211, 288/289/290, 291);
reset answers 0 with op 118 at-length 0 (never NONE_U32);
reload re-registers the records unstamped at load. Fresh
cores with the own334 titles: page 1590 / chrome 1495
(probe-batch211).
Note: the fix is built on RED `81794e1`. Op 334 continues
the failed owned img_id+both family on the both gate
(count op 333 / natural op 334 / decoded follows) — this
sum partitioning op 228 with op 331 and sitting inside
op 316. The judge is the new `fownbothidnb` binary and
Makefile rule (batch 210/211 fixture pattern, transposed
on the charge) — `make multidoc-test` wiring included in
the RED commit. Judge-leg corrections in the fix commit
(op227-count pins restored beside the new op228 byte pins
at the partition stamps; a debug probe confirms op334 ==
scan at every failing stamp pre-correction). Ops 0-333
untouched. No `__hk_*` prim (#19, grep-verified: 0 matches
for hokka_doc_state_op in host/js_prims.c).
Wired into multidoc-test via the new rule (RED judge
81794e1).

Verified (Linux, base 81794e1 RED): RED pre-fix
RESULT FAIL exit 1 (29 legs, judges-batch212a-red.log);
fownbothidnb RESULT PASS (targeted);
multidoc-test PASS (195 RESULT PASS legs incl.
fownbothidnb + core_snapshot, 0 FAIL);
prior family re-runs PASS (ubgbothdb/ubgbothnb/ubgbothc/
uownbothdb/uownbothnb/uownbothc/fownbothdb/fownbothnb/
fownbothc/fbgbothdb/fbgbothnb/fbgbothc/ownbothdb/
ownbothnb/ownbothc/bgbothdb/bgbothnb/bgbothc/totalbothd/
totalbothb/totalbothc/bothdecg/bothdec/bothnat/bothimg/
unfailedbothdb/unfailedbothnb/unfailedbothc/
unfailedbgidbothc/ubgidbothnb/ubgidbothdb/uownidbothc/
uownidbothnb/uownidbothdb/fbgbothidc/fbgbothidnb/
fbgbothidb/fownbothidc — 38 binaries);
page-click exit 0; form-input ALL PASS;
pointer-selection RESULT: all checks passed;
citations PASS (2580 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch211 modulo duration/time;
execution_summary equal).
v8-judge PASS in this worktree this run (all V0 judges
passed).
#206 stays OPEN.


## Batch 213 — failed owned img_id+both-gated decoded bytes (op 335)

Op 335 sums dec_w*dec_h*4 over records with failed!=0 AND
dom_dense!=NONE_U32 AND img_id!=0 AND nat_w/nat_h AND
dec_w/dec_h nonzero — the decoded-bytes twin of
failed_owned_id_both_natural_image_bytes op 334 (batch 212)
on the charge, exactly as failed_background_id_both_decoded_
image_bytes op 332 (batch 210) twins
failed_background_id_both_natural_image_bytes op 331
(batch 209) on the charge, completing the failed owned
img_id+both family on the both gate (count op 333 / natural
op 334 / decoded op 335; the failed mirror of the unfailed
owned family 327/328/329). This sum twins
failed_id_nat_dec_decoded_image_bytes op 229 (batch 107)
on the owner gate and unfailed_owned_id_both_decoded_
image_bytes op 329 (batch 207) on the failed gate. This sum
twins op 332 on the owner gate. This sum and op 332
partition op 229 on every stamp (pinned 0+0==0 fresh,
0+0==0 at the owned adopted stamp, 84+0==84 with the owned
record itself stamp-failed at img 9, 84+0==84 with the
background record failed at img 0 — the owner gate holds
it out here while op 332 still holds at 0 and op 314 weighs
it at 24 — 84+0==84 with the background record adopted
not-failed at img 77 — the owner gate holds it out here
while op 326 weighs it at 24 — 84+0==84 with the background
record adopted not-failed at img 0 — 84+24==108 with the
background record failed at img 77 — 84+0==84 with the
background record failed at img 0 again — 244+0==244 with
the second owned record stamp-failed at img 7 beside the
surviving failed owned record — 84+0==84 with that record
re-stamped failed at img_id 0 — the img_id gate drops it
here while op 317 still weighs 244 — 48+8==56 in chrome
with the background record failed at img 5 beside the
failed owned record — 48+0==48 in chrome with the
background record adopted not-failed at img 5). The sum
also sits inside op 317 on every stamp (pinned 84<=84 at
the owned-failed stamps, 244<=244 at the
second-failed-owned stamp, 84<=244 at the owned img_id-0
stamp, 0<=0 at the owned zero-dims stamps, 48<=48 in
chrome).
Probe-derived (derive-batch213.py from probe-batch211
per-record words, 70 stamp/doc rows 0 MISMATCH): fresh
page 3 records (idx0/idx1 owned dom_dense 11/12, idx2
ownerless NONE_U32), chrome 2 records (idx0 owned 11,
idx1 ownerless); op 335 answers 0 (fallback) pre-fix and
would answer 84 page at the owned-failed stamps / 244
page at the second-failed-owned stamp / 84 page at the
img_id-0 stamp / 48 chrome at the owned-failed stamp / 0
on the pinned stamps; companion ops pinned per record
(112-118) and in aggregate (306/309/310/311/312/313/314/
315/316/317/318/319/320/321/322/323/324/325/326/327/328/
329/330/331/332/333/334, 227/228/229/231, 275/276/277,
253/254/255, 261/263, 232/233/234, 211, 288/289/290, 291);
reset answers 0 with op 118 at-length 0 (never NONE_U32);
reload re-registers the records unstamped at load. Fresh
cores with the own335 titles: page 1590 / chrome 1495
(probe-batch211).
Note: the fix is built on RED `552a904`. Op 335 completes
the failed owned img_id+both family on the both gate
(count op 333 / natural op 334 / decoded op 335) — this sum
partitioning op 229 with op 332 and sitting inside op 317.
The judge is the new `fownbothidb` binary and Makefile rule
(batch 210/212 fixture pattern, transposed on the charge) —
`make multidoc-test` wiring included in the RED commit.
Judge-leg corrections in the fix commit (op228/op316
companion pins restored beside the new op229/op317 pins at
the partition stamps); a chrome adopted pin joins the
failed stamps. Ops 0-334 untouched. No `__hk_*` prim (#19,
grep-verified: 0 matches for hokka_doc_state_op in
host/js_prims.c).
Wired into multidoc-test via the new rule (RED judge
552a904).

Verified (Linux, base 552a904 RED): RED pre-fix
RESULT FAIL exit 1 (30 legs, judges-batch213a-red.log);
fownbothidb RESULT PASS (targeted);
multidoc-test PASS (196 RESULT PASS legs incl.
fownbothidb + core_snapshot, 0 FAIL);
prior family re-runs PASS (ubgbothdb/ubgbothnb/ubgbothc/
uownbothdb/uownbothnb/uownbothc/fownbothdb/fownbothnb/
fownbothc/fbgbothdb/fbgbothnb/fbgbothc/ownbothdb/
ownbothnb/ownbothc/bgbothdb/bgbothnb/bgbothc/totalbothd/
totalbothb/totalbothc/bothdecg/bothdec/bothnat/bothimg/
unfailedbothdb/unfailedbothnb/unfailedbothc/
unfailedbgidbothc/ubgidbothnb/ubgidbothdb/uownidbothc/
uownidbothnb/uownidbothdb/fbgbothidc/fbgbothidnb/
fbgbothidb/fownbothidc/fownbothidnb — 39 binaries);
page-click exit 0; form-input ALL PASS;
pointer-selection RESULT: all checks passed;
citations PASS (2587 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch212 modulo duration/time;
execution_summary equal).
v8-judge PASS in this worktree this run (all V0 judges
passed).
#206 stays OPEN.


## Batch 214 — background img_id+both-gated count (op 336)

Op 336 counts records with dom_dense==NONE_U32 AND img_id!=0 AND
nat_w/nat_h AND dec_w/dec_h nonzero, with NO failed term — the
plain-count twin of unfailed_background_id_both_image_count
op 324 (batch 202) on the failed gate and of
failed_background_id_both_image_count op 330 (batch 208) on the
failed gate, exactly as background_both_image_count op 306
(batch 184) twins unfailed_background_both_image_count op 321
(batch 199) on the failed gate, opening the plain background
img_id+both family on the both gate (count op 336; natural and
decoded charges follow). This count partitions op 306's img_id
slice with op 324 and op 330 on every stamp (pinned 0==0+0
fresh, 0==0+0 at the owned adopted stamp, 0==0+0 with the owned
record itself stamp-failed at img 9, 0==0+0 with the background
record failed at img 0 — the img_id gate drops it here while
op 306 still counts it and op 312 counts it — 1==1+0 with the
background record adopted not-failed at img 77 — 0==0+0 with
the background record adopted not-failed at img 0 — the img_id
gate drops it here while op 323 still weighs it — 1==0+1 with
the background record failed at img 77 — 0==0+0 with the
background record failed at img 0 again — 0==0+0 with the
background record at dec_w 0 / dec_h 0 / nat_w 0 / nat_h 0 —
0==0+0 at the owned zero-dims stamps — 0==0+0 with the second
owned record stamp-failed at img 7 beside the surviving failed
owned record — 1==0+1 in chrome with the background record
failed at img 5 beside the failed owned record — 1==1+0 in
chrome with the background record adopted not-failed at img 5).
The count also sits inside op 306 on every stamp (pinned
1<=1 at the background-adopted stamps, 0<=1 at the background
img_id-0 stamps, 1<=1 in chrome).
Probe-derived (derive-batch214.py from probe-batch211
per-record words, 70 stamp/doc rows 0 MISMATCH): fresh page 3
records (idx0/idx1 owned dom_dense 11/12, idx2 ownerless
NONE_U32), chrome 2 records (idx0 owned 11, idx1 ownerless);
op 336 answers 0 (fallback) pre-fix and would answer 1 page
at the background adopted/failed img77 stamps / 1 chrome at
the background img5 stamps / 0 on the pinned stamps;
companion ops pinned per record (112-118) and in aggregate
(306/309/310/311/312/313/314/315/316/317/318/319/320/321/322/
323/324/325/326/327/328/329/330/331/332/333/334/335, 227/228/
229/231, 275/276/277, 253/254/255, 261/263, 232/233/234, 211,
288/289/290, 291); reset answers 0 with op 118 at-length 0
(never NONE_U32); reload re-registers the records unstamped
at load. Fresh cores with the bg336 titles: page 1589 /
chrome 1494 (probe measured; probe-batch211 words reused).
Note: the fix is built on RED `ef7d676`. Op 336 opens the
plain background img_id+both family on the both gate (count
op 336) — this count partitioning op 306's img_id slice with
op 324 and op 330 and sitting inside op 306. The judge is the
new `bgidbothc` binary and Makefile rule (batch 213 fixture
pattern, transposed from the failed gate to the plain gate) —
`make multidoc-test` wiring included in the RED commit.
Judge-leg corrections in the fix commit (none needed beyond
the RED-commit core pins: fresh cores 1589/1494 measured for
the bg336 titles). Ops 0-335 untouched. No `__hk_*` prim
(#19, grep-verified: 0 matches for hokka_doc_state_op in
host/js_prims.c).
Wired into multidoc-test via the new rule (RED judge
ef7d676).

Verified (Linux, base ef7d676 RED): RED pre-fix
RESULT FAIL exit 1 (9 legs + RESULT, judges-batch214a-red.log);
bgidbothc RESULT PASS (targeted);
multidoc-test PASS (197 RESULT PASS legs incl.
bgidbothc + core_snapshot, 0 FAIL);
prior family re-runs PASS (fbgbothidc/fbgbothidnb/
fbgbothidb/fownbothidc/fownbothidnb/fownbothidb/ubgbothc/
ubgbothnb/ubgbothdb/unfailedbgidbothc/ubgidbothnb/
ubgidbothdb/uownbothc/uownbothnb/uownbothdb/bgbothc/
bgbothnb/bgbothdb/ownbothc/ownbothnb/ownbothdb/fbgbothc/
fbgbothnb/fbgbothdb/fownbothc/fownbothnb/fownbothdb/
totalbothc/totalbothb/totalbothd/bothimg/bothdec/bothnat/
bothdecg — 34 binaries);
page-click exit 0; form-input ALL PASS;
pointer-selection RESULT: all checks passed;
citations PASS (2594 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch213; execution_summary equal).
v8-judge PASS in this worktree this run (all V0 judges
passed).
#206 stays OPEN.


## Batch 215 — background img_id+both-gated natural bytes (op 337)

Op 337 sums nat_w*nat_h*4 over records with dom_dense==NONE_U32 AND
img_id!=0 AND nat_w/nat_h AND dec_w/dec_h nonzero, with NO failed
term — the natural-bytes twin of background_id_both_image_count
op 336 (batch 214) on the charge, exactly as
background_both_natural_image_bytes op 307 twins
background_both_image_count op 306 (batch 184) on the charge and
this sum twins op 307 on the img_id term; it also twins
unfailed_background_id_both_natural_image_bytes op 325 (batch 203)
and failed_background_id_both_natural_image_bytes op 331
(batch 209) on the failed gate, continuing the plain background
img_id+both family on the both gate (count op 336; natural op 337;
decoded charge follows). This sum partitions op 307's img_id slice
with op 325 and op 331 on every stamp (pinned 0==0+0 fresh, 0==0+0
at the owned adopted stamp, 0==0+0 with the owned record itself
stamp-failed at img 9, 0==0+0 with the background record failed at
img 0 — the img_id gate drops it here while op 307 still weighs it
at 36 and op 313 weighs it at 36 — 36==36+0 with the background
record adopted not-failed at img 77 — 0==0+0 with the background
record adopted not-failed at img 0 — the img_id gate drops it here
while op 322 still weighs it at 36 — 36==0+36 with the background
record failed at img 77 — 0==0+0 with the background record failed
at img 0 again — 0==0+0 with the background record at dec_w 0 /
dec_h 0 / nat_w 0 / nat_h 0 — 0==0+0 at the owned zero-dims stamps
— 0==0+0 with the second owned record stamp-failed at img 7 beside
the surviving failed owned record — 72==0+72 in chrome with the
background record failed at img 5 beside the failed owned record —
72==72+0 in chrome with the background record adopted not-failed at
img 5). The sum also sits inside op 307 on every stamp (pinned
36<=36 at the background-adopted stamps, 0<=36 at the background
img_id-0 stamps, 72<=72 in chrome).
Probe-derived (derive-batch215.py from probe-batch211 per-record
words, 70 stamp/doc rows 0 MISMATCH; op307 computed from the same
per-record words, the probe log carrying no op307 column): fresh
page 3 records (idx0/idx1 owned dom_dense 11/12, idx2 ownerless
NONE_U32), chrome 2 records (idx0 owned 11, idx1 ownerless);
op 337 answers 0 (fallback) pre-fix and would answer 36 page at
the background adopted/failed img77 stamps / 72 chrome at the
background img5 stamps / 0 on the pinned stamps; companion ops
pinned per record (112-118) and in aggregate (306/307/309/310/311/
312/313/314/315/316/317/318/319/320/321/322/323/324/325/326/327/
328/329/330/331/332/333/334/335/336, 227/228/229/231, 275/276/277,
253/254/255, 261/263, 232/233/234, 211, 288/289/290, 291); reset
answers 0 with op 118 at-length 0 (never NONE_U32); reload
re-registers the records unstamped at load. Fresh cores with the
bg337 titles: page 1589 / chrome 1494 (measured for bg336 titles;
same-length titles, re-verified by the judge's fresh-core pins).
Note: the fix is built on RED `bee3f1e`. Op 337 continues the plain
background img_id+both family on the both gate (natural bytes
op 337) — this sum partitioning op 307's img_id slice with op 325
and op 331 and sitting inside op 307. The judge is the new
`bgidbothnb` binary and Makefile rule (batch 214 fixture pattern,
transposed from the count to the natural charge) —
`make multidoc-test` wiring included in the RED commit.
Judge-leg corrections in the fix commit (none needed beyond
the RED-commit core pins: fresh cores 1589/1494 carried over from
the bg336 titles, same length). Ops 0-336 untouched. No `__hk_*`
prim (#19, grep-verified: 0 matches for hokka_doc_state_op in
host/js_prims.c).
Wired into multidoc-test via the new rule (RED judge
bee3f1e).

Verified (Linux, base bee3f1e RED): RED pre-fix
RESULT FAIL exit 1 (9 legs + RESULT, judges-batch215a-red.log);
bgidbothnb RESULT PASS (targeted);
multidoc-test PASS (198 RESULT PASS legs incl.
bgidbothnb + core_snapshot, 0 FAIL);
prior family re-runs PASS (bgidbothc/fownbothidb/
fbgbothidnb/ubgidbothnb/bgbothnb/ubgbothnb/fbgbothnb/
bgbothc/fbgbothidc/fownbothidc/unfailedbgidbothc/
uownidbothnb — 12 binaries, plus the full multidoc suite);
page-click exit 0; form-input ALL PASS;
pointer-selection RESULT: all checks passed;
citations PASS (2601 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch214; execution_summary equal).
v8-judge PASS in this worktree this run (all V0 judges
passed).
#206 stays OPEN.

## Batch 216 — background img_id+both-gated DECODED bytes (op 338, #206)

Op 338 sums dec_w*dec_h*4 over background (dom_dense==NONE_U32) records with
img_id!=0 and nat/dec all nonzero, NO failed term — the decoded-bytes twin of
op 337 (batch 215) on the charge, exactly as op 308 twins op 307 on the charge
and this sum twins op 308 on the img_id term. Partitions ops 326+332 on every
stamp (0==0+0 fresh, 24==24+0 bg adopted img77, 24==0+24 bg failed img77,
8==0+8 chrome failed img5, 8==8+0 chrome adopted img5) and sits inside op 308
(24<=24, 8<=8). Probe-derived from probe-batch211 per-record words
(derive-batch216-decoded.py; 70 rows 0 bad; op308 computed from same words).
Closes the plain background img_id+both family (count 336 / natural 337 /
decoded 338). #206 stays OPEN.
Evidence: raw/judges-batch216{,a-red}.log, -multidoc.log (199 RESULT PASS, exit 0),
-family.log (5 PASS), -citations.log (2608), -rg-help/-rg-selftest.log PASS,
-wpt.log (url 912/915, identical to batch 215), -v8-judge.log PASS (all V0).

## Batch 217 — owned img_id+both-gated count (op 339, #206)

Op 339 counts owned (dom_dense!=NONE_U32) records with img_id!=0 and nat/dec
all nonzero, NO failed term — the plain-count twin of
unfailed_owned_id_both_image_count op 327 (batch 205) and
failed_owned_id_both_image_count op 333 (batch 211) on the failed gate,
exactly as owned_both_image_count op 309 twins op 318/op 315 on the failed
gate; opens the plain owned img_id+both family (count op 339; natural/
decoded charges follow; the owned mirror of the plain background family
336/337/338). Partitions ops 327+333 on every stamp (0==0+0 fresh,
1==1+0 at the owned adopted stamp, 2==1+1 with the owned record itself
stamp-failed at img 9, 2==1+1 with the background record failed at img 0 —
the owner gate drops it here while op 330 still holds at 0 and op 312
counts it — 2==1+1 with the background record adopted at img 77 / img 0 /
failed at img 77 / failed at img 0 — 1==0+1 at the owned zero-dims stamps
beside the surviving failed owned record — 2==1+1 at the owned restored
stamps — 2==0+2 with the second owned record stamp-failed at img 7 —
1==0+1 with that record re-stamped failed at img_id 0 — the img_id gate
drops it here while op 309 still counts 2 — 1==0+1 in chrome with the
failed owned record beside the background record failed/adopted at img 5)
and sits inside op 309 (1<=1, 2<=2, 1<=2, 0<=0 fresh, 1<=1 chrome).
Probe-derived from probe-batch211 per-record words (derive-batch217-count.py;
70 rows 0 bad; op309 column cross-checked). Fresh cores page 1593 / chrome
1498 (own217 titles, measured). #206 stays OPEN.
Evidence: raw/judges-batch217{,a-red}.log, -ownidbothc.log PASS,
-multidoc.log (200 RESULT PASS, exit 0), -family.log (10 PASS),
-page-click/form-input/pointer PASS, -citations.log (2615),
-rg-help/-rg-selftest.log PASS, -wpt.log (url 912/915, identical to batch
216), -v8-judge.log PASS (all V0). Judge-leg corrections in the fix commit
(3 companion pins transposed with the owner gate: op309 values at the
bg-failed stamps + op333 chrome-adopted pin; core behavior unchanged).

## Batch 218 — owned img_id+both-gated natural bytes (op 340, #206)

Op 340 sums nat_w*nat_h*4 over owned (dom_dense!=NONE_U32) records with
img_id!=0 and nat/dec all nonzero, NO failed term — the natural-bytes twin
of owned_id_both_image_count op 339 (batch 217) on the charge, exactly as
owned_both_natural_image_bytes op 310 twins owned_both_image_count op 309
on the charge and this sum twins op 310 on the img_id term; twins op
328/op 334 on the failed gate. Partitions ops 328+334 on every stamp
(0==0+0 fresh, 800==800+0 at the owned adopted stamp, 900==800+100 with the
owned record itself stamp-failed at img 9, 900==800+100 with the background
record failed at img 0 / adopted at img 77 / adopted at img 0 / failed at
img 77 / failed at img 0 — the owner gate holds the bg record out — 100==0+100
at the owned zero-dims stamps beside the surviving failed owned record,
900==0+900 with the second owned record stamp-failed at img 7, 100==0+100
with it re-stamped failed at img_id 0 — the img_id gate drops it here while
op 310 still weighs 900 — 64==0+64 in chrome) and sits inside op 310
(800<=800, 900<=900, 100<=900, 0<=0, 64<=64 chrome). Probe-derived from
probe-batch211 per-record words (derive-batch218-natural.py; 70 rows 0 bad;
op310 column cross-checked). Fresh cores page 1593 / chrome 1498 (own218
titles, same length as own217). #206 stays OPEN.
Evidence: raw/judges-batch218{,a-red}.log, -ownidbothnb.log PASS,
-multidoc.log (201 RESULT PASS, exit 0), -family.log (11 PASS),
-page-click/form-input/pointer PASS, -citations.log (2622),
-rg-help/-rg-selftest.log PASS, -wpt.log (url 912/915, identical to batch
217), -v8-judge.log PASS (all V0). Judge-leg corrections in the fix commit
(4 companion pins transposed with the charge: op334 values 900/64 at the
failed-owned stamps; core behavior unchanged).

## Batch 219 — owned img_id+both-gated decoded bytes (op 341, #206)

Op 341 sums dec_w*dec_h*4 over owned (dom_dense!=NONE_U32) records with
img_id!=0 and nat/dec all nonzero, NO failed term — the decoded-bytes twin
of owned_id_both_natural_image_bytes op 340 (batch 218) on the charge,
exactly as owned_both_decoded_image_bytes op 311 twins
owned_both_natural_image_bytes op 310 on the charge and this sum twins
op 311 on the img_id term; twins op 329/op 335 on the failed gate.
Completes the plain owned img_id+both family (339 count / 340 natural /
341 decoded; the owned mirror of the plain background family 336/337/338).
Partitions ops 329+335 on every stamp (0==0+0 fresh, 160==160+0 at the
owned adopted stamp, 244==160+84 with the owned record itself stamp-failed
at img 9, 244==160+84 with the background record failed at img 0 / adopted
at img 77 / adopted at img 0 / failed at img 77 / failed at img 0 — the
owner gate holds the bg record out — 84==0+84 at the owned zero-dims
stamps beside the surviving failed owned record, 244==160+84 at the owned
restored stamps, 244==0+244 with the second owned record stamp-failed at
img 7, 84==0+84 with it re-stamped failed at img_id 0 — the img_id gate
drops it here while op 311 still weighs 244 — 48==0+48 in chrome) and sits
inside op 311 (160<=160, 244<=244, 84<=244, 0<=0 fresh, 48<=48 chrome).
Probe-derived from probe-batch211 per-record words
(derive-batch219-decoded.py; 70 rows 0 bad; op311 column cross-checked).
#206 stays OPEN.
Evidence: raw/judges-batch219{,a-red}.log, -ownidbothdb.log PASS,
-multidoc.log (202 RESULT PASS, exit 0), -family.log (14 PASS),
-page-click/form-input/pointer PASS, -citations.log (2629),
-rg-help/-rg-selftest.log PASS, -wpt.log (url 912/915, identical to batch
218), -v8-judge.log PASS (all V0).

## Batch 220 — owned img_id-gated count (op 342, #206)

Op 342 counts owned (dom_dense!=NONE_U32) records with img_id!=0, NO dims
term, NO failed term — the count twin of owned_id_both_image_count op 339
(batch 217) on the dims gate, exactly as id_image_count op 243 (batch 121)
twins id_natural_image_count op 285 on the charge and this count twins
op 243 on the owner term. Partitions op 243's owned slice with its
background complement (0 fresh, 1 adopted, 2==1+1 failed, 2+1==3 at the
bg-img77 stamps, 2 at every zero-dims stamp while op 339 falls to 1,
1==0+1 at img_id 0 while op 309 still counts 2, 1 in chrome) and sits
inside op 291 (1<=2, 2<=2, 1<=2, 0<=2 fresh, 1<=1 chrome) and op 243
(2<=3). Failed split is scan-level (unfailed/failed owned-id scans; no
plain failed/unfailed owned-id nogate ops exist). Probe-derived from
probe-batch211 per-record words (derive-batch220-count.py; 70 rows 0 bad;
op243 column cross-checked). #206 stays OPEN.
Evidence: raw/judges-batch220{,a-red}.log, -ownidcnt.log PASS,
-multidoc.log (203 RESULT PASS, exit 0; first run cut by a truncated
unfaileddecnatb binary from the killed foreground run, rebuilt and
re-run clean), -family.log (16 PASS),
-page-click/form-input/pointer PASS, -citations.log (2636),
-rg-help/-rg-selftest.log PASS, -wpt.log (url 912/915, identical to batch
219), -v8-judge.log PASS (all V0).

## Batch 221 — owned img_id-gated natural bytes (op 343, #206)

Op 343 charges nat_w*nat_h*4 over owned (dom_dense!=NONE_U32) records with
img_id!=0, NO dims term, NO failed term — the natural-bytes twin of
owned_id_image_count op 342 (batch 220) on the charge, exactly as
id_natural_image_bytes op 244 twins id_image_count op 243 on the charge and
this sum twins op 244 on the owner term. Partitions op 244's owned slice
with its background complement (0 fresh, 800 adopted, 900==800+100 failed,
900+36==936 at the bg-img77 stamps, 900 at every dec-zero stamp while op 340
falls to 100, 100 at the img_id-0 stamp while op 292 still weighs 900,
64 in chrome) and sits inside op 244 (800<=800, 900<=936, 100<=100) and
op 292 (800<=800, 900<=900, 100<=900, 64<=64). Failed split is scan-level
(unfailed/failed owned-id natural scans; no plain failed/unfailed owned-id
nogate ops exist). Probe-derived from probe-batch211 per-record words
(derive-batch221-natural.py; 70 rows 0 bad; op289 column cross-checked).
#206 stays OPEN.
Evidence: raw/judges-batch221{,a-red}.log, -ownidnatb.log PASS,
-multidoc.log (204 RESULT PASS, exit 0), -family.log (17 PASS),
-page-click/form-input/pointer PASS, -citations.log (2643),
-rg-help/-rg-selftest.log PASS, -wpt.log (url 912/915, identical to batch
220), -v8-judge.log PASS (all V0).

## Batch 222 — owned img_id-gated decoded bytes (op 344, #206)

Op 344 charges dec_w*dec_h*4 over owned (dom_dense!=NONE_U32) records with
img_id!=0, NO dims term, NO failed term — the decoded-bytes twin of
owned_id_natural_image_bytes op 343 (batch 221) on the charge, exactly as
id_decoded_image_bytes op 245 twins id_natural_image_bytes op 244 on the
charge and this sum twins op 245 on the owner term. Partitions op 245's
owned slice with its background complement (0 fresh, 160 adopted,
244==160+84 failed, 244+24==268 at the bg-img77 stamps, 84 at every dec-zero
stamp while op 343 holds 900, 244 at every nat-zero stamp while op 343
falls to 100, 84 at the img_id-0 stamp while op 293 still weighs 244,
48 in chrome) and sits inside op 245 (160<=160, 244<=268, 84<=84) and
op 293 (160<=160, 244<=244, 84<=244, 48<=48). Failed split is scan-level
(unfailed/failed owned-id decoded scans; no plain failed/unfailed
owned-id nogate ops exist). Probe-derived from probe-batch211 per-record
words (derive-batch222-decoded.py; 70 rows 0 bad; op290 column
cross-checked). #206 stays OPEN.
Evidence: raw/judges-batch222{,a-red}.log, -owniddecb.log PASS,
-multidoc.log (205 RESULT PASS, exit 0), -family.log (20 PASS),
-page-click/form-input/pointer PASS, -citations.log (2650),
-rg-help/-rg-selftest.log PASS, -wpt.log (url 912/915, identical to batch
221), -v8-judge.log PASS (all V0). Judge-leg corrections in the fix commit
(1 sec9 pin: idx0 nat_w-0 stamp restamped dec5x8 so op344 holds 244 while
op343 falls to 100 — prior leg pinned dec0x8 at 84 under a nat label;
core behavior unchanged).

## Batch 223 — background img_id-gated count (op 345, #206)

Op 345 counts background (dom_dense==NONE_U32) records with img_id!=0, NO dims
term, NO failed term — the count twin of background_id_both_image_count op 336
(batch 214) on the dims gate, exactly as id_image_count op 243 (batch 121)
twins id_natural_image_count op 285 on the charge and this count twins op 243
on the owner term. Partitions op 243's background slice with its owned
complement (0 fresh, 0 at the owned stamps, 0 at bg-img0 stamps while op 306
counts 1, 1==1+0 at bg adopted img77, 1==0+1 at bg failed img77, 1 at bg-img77
dec/nat zero-dims stamps while op 336 falls to 0, 1 in chrome failed/adopted
img5) and sits inside op 288 (1<=1, 0<=1) and op 243 (1<=3, 0<=2, 1<=2 chrome).
Failed split is scan-level (unfailed/failed background-id scans; no plain
failed/unfailed background-id nogate ops exist). Probe-derived from
probe-batch211 per-record words (derive-batch223-count.py; 70 rows 0 bad;
op243 computed from same words, op288 column cross-checked). #206 stays OPEN.
Evidence: raw/judges-batch223{,a-red}.log, -bgidcnt.log PASS,
-multidoc.log (206 RESULT PASS, exit 0), -family.log (36 PASS),
-page-click/form-input/pointer PASS, -citations.log (2657),
-rg-help/-rg-selftest.log PASS, -wpt.log (url 912/915, identical to batch
222 except duration), -v8-judge.log PASS (all V0). Judge-leg corrections in
the RED commit (length-preserving bgx223 fixture tokens so fresh cores
1593/1498 hold; core behavior unchanged).

## Batch 224 — background img_id-gated natural bytes (op 346, #206)

Op 346 charges nat_w*nat_h*4 over background (dom_dense==NONE_U32) records
with img_id!=0, NO dims term, NO failed term — the natural-bytes twin of
background_id_image_count op 345 (batch 223) on the charge, exactly as
id_natural_image_bytes op 244 (batch 122) twins id_image_count op 243 on
the charge and this sum twins op 244 on the owner term. Partitions op 244's
background slice with its owned complement (0 fresh, 0 at the owned stamps,
0 with the background record failed at img 0 while op 289 still weighs 36,
36==36+0 at bg adopted img77, 36==0+36 at bg failed img77, 0 at bg-img0
dec/nat zero-dims stamps, 72==0+72 in chrome failed img5, 72==72+0 in
chrome adopted img5) and sits inside op 244 (36<=936, 0<=900) and op 289
(36<=36, 0<=36, 72<=72). Failed split is scan-level (unfailed/failed
background-id natural scans; no plain failed/unfailed background-id nogate
ops exist). Probe-derived from probe-batch211 per-record words
(derive-batch224-natural.py; 70 rows 0 bad; op244 computed from same words,
op289 column cross-checked). #206 stays OPEN.
Evidence: raw/judges-batch224{,a-red}.log, -bgidnatb.log PASS,
-multidoc.log (207 RESULT PASS, exit 0), -family.log (38 PASS),
-page-click/form-input/pointer PASS, -citations.log (2664),
-rg-help/-rg-selftest.log PASS, -wpt.log (url 912/915, identical to batch
223 except duration), -v8-judge.log PASS (all V0).

## Batch 225 — background img_id-gated decoded bytes (op 347, #206)

Op 347 charges dec_w*dec_h*4 over background (dom_dense==NONE_U32) records
with img_id!=0, NO dims term, NO failed term — the decoded-bytes twin of
background_id_natural_image_bytes op 346 (batch 224) on the charge, exactly
as id_decoded_image_bytes op 245 (batch 123) twins id_natural_image_bytes
op 244 on the charge and this sum twins op 245 on the owner term. Completes
the plain background img_id-gated family (345 count / 346 natural / 347
decoded). Partitions op 245's background slice with its owned complement
(0 fresh, 0 at the owned stamps, 0 with the background record failed at
img 0 while op 290 still weighs 24, 24==24+0 at bg adopted img77,
24==0+24 at bg failed img77, 0 at bg-img0 dec/nat zero-dims stamps,
8==0+8 in chrome failed img5, 8==8+0 in chrome adopted img5) and sits
inside op 245 (24<=268, 0<=244) and op 290 (24<=24, 0<=24, 8<=8). Failed
split is scan-level (unfailed/failed background-id decoded scans; no plain
failed/unfailed background-id nogate ops exist). Probe-derived from
probe-batch211 per-record words (derive-batch225-decoded.py; 70 rows 0 bad;
op245 computed from same words, op290 column cross-checked). fixgen-batch225.py
reproduces the core diff. #206 stays OPEN.
Evidence: raw/judges-batch225{,a-red}.log, -bgiddecb.log PASS,
-multidoc.log (208 RESULT PASS, exit 0), -family.log (39 PASS),
-page-click/form-input/pointer PASS, -citations.log (2671),
-rg-help/-rg-selftest.log PASS, -wpt.log (url 912/915, identical to batch
224 except duration), -v8-judge.log PASS (all V0).

## Batch 226 — failed background img_id-gated count (op 348, #206)

Op 348 counts failed background (dom_dense==NONE_U32) records with img_id!=0,
NO dims term — the failed twin of background_id_image_count op 345 (batch 223)
on the failed term, exactly as failed_background_id_both_image_count op 330
(batch 208) twins unfailed_background_id_both_image_count op 324 on the failed
term. Partitions op 345 (op345 == unfailed scan + op348; 0 fresh, 0 at the
owned stamps, 0 with the background record failed at img 0 while op 312 counts
1, 1==1+0 at bg adopted img77, 1==0+1 at bg failed img77, 0 at bg-img0
dec/nat zero-dims stamps, 1==0+1 in chrome failed img5, 1==1+0 in chrome
adopted img5) and sits inside op 345 (1<=1, 0<=1) and op 288 (1<=1, 0<=1).
Probe-derived from probe-batch211 per-record words
(derive-batch226-failedcount.py; 70 rows 0 bad; op345 computed from same
words, op288/op330 columns cross-checked). fixgen-batch226.py reproduces the
core diff. #206 stays OPEN.
Evidence: raw/judges-batch226{,a-red}.log, -fbgidcnt.log PASS,
-multidoc.log (209 RESULT PASS, exit 0), -family.log (40 PASS),
-page-click/form-input/pointer PASS, -citations.log (2678),
-rg-help/-rg-selftest.log PASS, -wpt.log (url 912/915, identical to batch
225 except duration), -v8-judge.log PASS (all V0).

## Batch 227 — failed background img_id-gated natural bytes (op 349, #206)

Op 349 charges failed background (dom_dense==NONE_U32) records with img_id!=0
at nat_w*nat_h*4, NO dec term and NO dims gate — the natural-bytes twin of
failed_background_id_image_count op 348 (batch 226) on the charge, exactly as
background_id_natural_image_bytes op 346 (batch 224) twins
background_id_image_count op 345 (batch 223) on the charge and this charge
twins op 346 on the failed term. Partitions op 346 (op346 == unfailed scan +
op349; 0 fresh, 0 at the owned stamps, 0 with the background record failed at
img 0 while op 313 charges 36, 36==36+0 at bg adopted img77, 36==0+36 at bg
failed img77, 0 at bg-img0 dec/nat zero-dims stamps, 72==0+72 in chrome failed
img5, 72==72+0 in chrome adopted img5) and sits inside op 346 (36<=36, 0<=36,
72<=72) and op 289 (36<=36, 0<=36, 72<=72). Probe-derived from probe-batch211
per-record words (derive-batch227-failednat.py; 70 rows 0 bad; op346 computed
from same words, op289/op331 columns cross-checked). fixgen-batch227.py
reproduces the core diff. #206 stays OPEN.
Evidence: raw/judges-batch227{,a-red}.log, -fbgidnatb.log PASS,
-multidoc.log (210 RESULT PASS, exit 0), -family.log (41 PASS),
-page-click/form-input/pointer PASS, -citations.log (2685),
-rg-help/-rg-selftest.log PASS, -wpt.log (url 912/915, identical to batch
226 except duration), -v8-judge.log PASS (all V0).

## Batch 228 — failed background img_id-gated decoded bytes (op 350, #206)

Op 350 charges failed background (dom_dense==NONE_U32) records with img_id!=0
at dec_w*dec_h*4, NO nat term and NO dims gate — the decoded-bytes twin of
failed_background_id_natural_image_bytes op 349 (batch 227) on the charge,
exactly as background_id_decoded_image_bytes op 347 (batch 225) twins
background_id_natural_image_bytes op 346 (batch 224) on the charge and this
charge twins op 347 on the failed term. Partitions op 347 (op347 == unfailed
scan + op350; 0 fresh, 0 at the owned stamps, 0 with the background record
failed at img 0 while op 314 charges 24, 24==24+0 at bg adopted img77,
24==0+24 at bg failed img77, 0 at bg-img0 dec/nat zero-dims stamps, 8==0+8 in
chrome failed img5, 8==8+0 in chrome adopted img5) and sits inside op 347
(24<=24, 0<=24, 8<=8) and op 290 (24<=24, 0<=24, 8<=8). Probe-derived from
probe-batch211 per-record words (derive-batch228-faileddec.py; 70 rows 0 bad;
op347 computed from same words, op290/op332 columns cross-checked).
fixgen-batch228.py reproduces the core diff. #206 stays OPEN.
Evidence: raw/judges-batch228{,a-red}.log, -fbgiddecb.log PASS,
-multidoc.log (211 RESULT PASS, exit 0), -family.log (41 PASS),
-page-click/form-input/pointer PASS, -citations.log (2692),
-rg-help/-rg-selftest.log PASS, -wpt.log (url 912/915, identical to batch
227 except duration), -v8-judge.log PASS (all V0).

## Batch 229 — failed owned img_id-gated count (op 351, #206)

Op 351 counts failed owned (dom_dense!=NONE_U32) records with img_id!=0,
NO dims term — the failed twin of owned_id_image_count op 342 (batch 220)
on the failed term, exactly as failed_background_id_image_count op 348
(batch 226) twins background_id_image_count op 345 (batch 223) on the
failed term; opens the failed owned img_id-gated family (count op 351;
natural/decoded charges follow; the owned mirror of the failed
background family 348/349/350). Partitions op 342 (op342 == unfailed
scan + op351; 0==0+0 fresh, 1==1+0 at the owned adopted stamp,
2==1+1 with the owned record itself stamp-failed at img 9, 2==1+1 with
the background record failed at img 0 — the owner gate drops it here
while op 312 counts it — 2==1+1 with the background record adopted /
failed at img 77 / img 0, 2==0+2 with the owned idx0 record itself
stamp-failed at dec_w 0 / nat_w 0 beside the surviving failed owned
record, 1==0+1 with it re-stamped failed at img_id 0 while op 309 still
counts 2, 1==0+1 in chrome) and sits inside op 342 (1<=2, 2<=2, 0<=0,
1<=1) and op 291 (1<=2, 2<=2, 0<=2, 1<=1). Probe-derived from
probe-batch211 per-record words (derive-batch229-failedowncount.py;
70 rows 0 bad; op291/op333 columns cross-checked). fixgen-batch229.py
reproduces the core diff. #206 stays OPEN.
Evidence: raw/judges-batch229{,a-red}.log, -fownidcnt.log PASS,
-multidoc.log (212 RESULT PASS, exit 0), -family.log (42 PASS),
-page-click/form-input/pointer PASS, -citations.log (2699),
-rg-help/-rg-selftest.log PASS, -wpt.log (url 912/915, identical to batch
228 except duration), -v8-judge.log PASS (all V0). Judge-leg correction
in the fix commit (1 sec7 pin: page target 1 at the chrome stamps, the
surviving failed owned idx1 record; core behavior unchanged).

## Batch 230 — failed owned img_id-gated natural bytes (op 352, #206)

Op 352 charges failed owned (dom_dense!=NONE_U32) records with img_id!=0 at
nat_w*nat_h*4, NO dec term and NO dims gate — the natural-bytes twin of
failed_owned_id_image_count op 351 (batch 229) on the charge, exactly as
owned_id_natural_image_bytes op 343 (batch 221) twins owned_id_image_count
op 342 (batch 220) on the charge and this charge twins op 343 on the failed
term; the failed owned img_id-gated family natural member (count op 351;
decoded charge follows; the owned mirror of failed_background family
348/349/350). Partitions op 343 (op343 == unfailed nat scan + op352;
0==0+0 fresh, 800==800+0 at the owned adopted stamp, 900==800+100 with the
owned record itself stamp-failed at img 9, 900==800+100 with the background
record failed at img 0 — the owner gate drops it here while op 313 charges
it — 900==800+100 with the background record adopted / failed at img 77 /
img 0, 900==0+900 with the owned idx0 record itself stamp-failed at dec_w 0
beside the surviving failed owned record — no dec term drops nothing here
while op 334 falls to 100, 100==0+100 at the owned nat_w 0 / nat_h 0 stamps,
0 at the failed owned nat_w 0 / nat_h 0 stamps by the nat product,
100==0+100 with that record re-stamped failed at img_id 0 while op 292 still
charges 900, 64==0+64 in chrome) and sits inside op 343 (100<=900, 900<=900,
0<=0, 64<=64) and op 292 (100<=900, 900<=900, 0<=0, 64<=64). Probe-derived
from probe-batch211 per-record words (derive-batch230-failednatown.py;
70 rows 0 bad; op292/op334/op316 columns cross-checked).
fixgen-batch230.py reproduces the core diff. #206 stays OPEN.
Evidence: raw/judges-batch230{,a-red}.log, -fownidnatb.log PASS,
-multidoc.log (213 RESULT PASS, exit 0), -family.log (43 PASS),
-page-click/form-input/pointer PASS, -citations.log (2706),
-rg-help/-rg-selftest.log PASS, -wpt.log (url 912/915, identical to batch
229 except duration), -v8-judge.log PASS (all V0). Judge-leg corrections
in the fix commit (sec8 far-args values 100/64, sec9 op244 complement,
sec9 <= op292 pin; core behavior unchanged).

## Batch 231 — failed owned img_id-gated decoded bytes (op 353, #206)

Op 353 charges failed owned (dom_dense!=NONE_U32) records with img_id!=0 at
dec_w*dec_h*4, NO nat term and NO dims gate — the decoded-bytes twin of
failed_owned_id_natural_image_bytes op 352 (batch 230) on the charge, exactly
as owned_id_decoded_image_bytes op 344 (batch 222) twins
owned_id_natural_image_bytes op 343 (batch 221) on the charge and this charge
twins op 344 on the failed term; completes the failed owned img_id-gated
family (count op 351, natural op 352, decoded op 353; the owned mirror of
failed_background family 348/349/350). Partitions op 344 (op344 == unfailed
dec scan + op353; 0==0+0 fresh, 160==160+0 at the owned adopted stamp,
244==160+84 with the owned record itself stamp-failed at img 9, 244==160+84
with the background record failed at img 0 — the owner gate drops it here
while op 314 charges it — 244==160+84 with the background record adopted /
failed at img 77 / img 0, 84==0+84 with the owned idx0 record itself
stamp-failed at dec_w 0 beside the surviving failed owned record — the dec
product rides the charge, 244==0+244 with that record failed at nat_w 0 — no
nat term drops nothing here while op 335 falls to 84, 0 at the failed owned
dec_w 0 / dec_h 0 stamps by the dec product, 84==0+84 with that record
re-stamped failed at img_id 0 while op 293 still charges 244, 48==0+48 in
chrome) and sits inside op 344 (84<=244, 244<=244, 0<=0, 48<=48) and op 293
(84<=244, 244<=244, 0<=0, 48<=48). Probe-derived from probe-batch211
per-record words (derive-batch231-faileddecown.py; 70 rows partition/inside
OK; op317 column cross-checked, op311col is both-gated op311 not plain
op293). fixgen-batch231.py reproduces the core diff. #206 stays OPEN.
Evidence: raw/judges-batch231{,a-red}.log, -fowniddecb.log PASS,
-multidoc.log (214 RESULT PASS, exit 0), -family.log (44 PASS),
-page-click/form-input/pointer PASS, -citations.log (2713),
-rg-help/-rg-selftest.log PASS, -wpt.log (url 912/915, identical to batch
230 except duration), -v8-judge.log PASS (all V0). Judge-leg corrections
in the fix commit (sec7 inside <= op344, sec8 far-args values 84/48; core
behavior unchanged).

## Batch 232 — unfailed owned img_id-gated count (op 354, #206)

Op 354 counts unfailed owned (dom_dense!=NONE_U32) records with img_id!=0,
NO dims term — the unfailed twin of failed_owned_id_image_count op 351
(batch 229) on the failed term, exactly as
unfailed_owned_id_both_image_count op 327 (batch 205) twins
failed_owned_id_both_image_count op 333 (batch 211) on the failed term;
opens the unfailed owned img_id-gated family (count op 354;
natural/decoded charges follow; the unfailed complement of failed owned
family 351/352/353). Partitions op 342 (op342 == op354 + op351;
0==0+0 fresh, 1==1+0 at the owned adopted stamp, 2==1+1 with the owned
record itself stamp-failed at img 9, 2==1+1 with the background record
failed at img 0 — the owner gate drops it here while op 312 counts it —
2==1+1 with the background record adopted / failed at img 77 / img 0,
2==0+2 with the owned idx0 record itself stamp-failed at dec_w 0 beside
the surviving failed owned record — no dims term here while op 327
falls to 0, 1==0+1 with that record re-stamped failed at img_id 0 while
op 291 still counts 2, 1==0+1 in chrome) and sits inside op 342
(1<=2, 0<=2, 0<=0, 0<=1) and op 291 (1<=2, 0<=2, 0<=2, 0<=1).
Probe-derived from probe-batch211 per-record words
(derive-batch232-unfailedowncount.py; 70 rows 0 bad; op291/op327 columns
cross-checked). fixgen-batch232.py reproduces the core diff. #206 stays OPEN.
Evidence: raw/judges-batch232{,a-red}.log, -uownidcnt.log PASS,
-multidoc.log (215 RESULT PASS, exit 0), -family.log (45 PASS),
-page-click/form-input/pointer PASS, -citations.log (2720),
-rg-help/-rg-selftest.log PASS, -wpt.log (url 912/915, identical to batch
231 except duration), -v8-judge.log PASS (all V0). Judge-leg corrections
in the fix commit (target==unfailed scan legs, sec8 far-args pins 1/0;
core behavior unchanged).
