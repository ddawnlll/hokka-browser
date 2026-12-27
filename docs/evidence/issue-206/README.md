# Issue #206 — multi-document judge on Linux (evidence log)

Change (this batch): `judges/multidoc/two_docs_test.c` gains a POSIX
`private_bytes()` (Private_Clean + Private_Dirty from
`/proc/self/smaps_rollup`) behind the same `#ifdef _WIN32` split, so the
#206 judge now runs on Linux via the new `make multidoc-test` target
(two_docs + core_snapshot fingerprint). `make test` gains `multidoc-test`.
No core behavior change.

Verified locally (Linux, this worktree, base c16baab):
- `make multidoc-test` PASS: page 142 items, chrome 7 items, isolation and
  close verified; 200 chrome load/close cycles growth 0 KiB (private bytes).
- Windows branch compile-checked with `x86_64-w64-mingw32-gcc` (no Windows
  runtime here: run BLOCKED, unchanged from before).
- `python3 judges/regression_gate.py --self-test` PASS.
- `python3 judges/wpt_runner.py --hokka-only --suite url`: 912/915 (99.7%,
  wpt_commit 7901dcf) — identical to the #240 baseline; 3 pre-existing FAILs.
- `make page-click-test` exit 0; citations/l10n/hardcoded-strings OK.

Raw log: raw/judges.log. #206 stays OPEN: the variable-document stage
(records in shared arrays keyed by doc_id, per-document style/layout/Scene
IR, V8 contexts per document) and the JS cross-document negative test are
not done here. #243 (iframe subdocuments) remains blocked on that stage.
