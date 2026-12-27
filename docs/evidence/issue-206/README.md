# Issue #206 — multi-document judge on Linux + per-document V8 realms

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

Raw log: raw/judges.log. #206 stays OPEN: the variable-document stage
(records in shared arrays keyed by doc_id for a variable number of
documents) is not done — this batch completes the two fixed documents'
V8 realms. #243 (iframe subdocuments) remains blocked on that stage.
