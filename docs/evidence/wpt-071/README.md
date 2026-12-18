# v0.7.1 — WPT Foundation

Pinned upstream: `web-platform-tests/wpt` @ `7901dcf61875fb2ace4a3cd4e3729c66fc9df06f`
Hokka base: `origin/main` @ `1e78e2c` (7 commits past `v0.7.0` tag `51758e2`)

## What was there (audit)

- `judges/wpt_runner.py` — genuine upstream runner: local HTTP server,
  unmodified `/resources/testharness.js`, only `testharnessreport.js`
  overridden (official adapter hook), PPM pixel-compare reftests,
  crashtest execution. Sound core; preserved.
- `judges/wpt_manifest.json` — shipped manifest: 45 testharness files +
  25 reftests. Far below the brief's five trees.
- `judges/v062_wpt_manifest.json` — frozen v0.6.2 manifest (38 suites,
  ~370 files) referenced by `judges/regression_gate.py` self-test but
  never used as the default. Kept untouched.
- `.toolchain/wpt` — pinned checkout already present (237 MiB, clean).

## Runner defects found and fixed (all in `judges/wpt_runner.py` unless noted)

1. **Harness verdicts conflated with runner limits.** Upstream
   testharness virtual timers (10 s file timeout) fire during Hokka's
   timer drain because wall time does not advance while timers fire
   instantly. Files that never completed were reported as harness
   `TIMEOUT`/`ERROR` — indistinguishable from browser failures.
   Fix: files whose raw harness status is `ERROR`/`TIMEOUT` are
   re-tagged `RUNNER_ERROR`/`RUNNER_TIMEOUT` (raw status preserved as
   `harness_status_raw`); signal deaths stay `CRASH`; process timeouts
   are `RUNNER_TIMEOUT`; non-zero exits are `RUNNER_ERROR`. Partial
   subtest results are kept and counted.
   Verified: `dom/nodes/Node-parentNode.html` TIMEOUT→RUNNER_TIMEOUT
   with 4 real PASS subtests retained.
2. **Denominator inflation under `--hokka-only`.** `summarize_suite`
   padded missing subtests to `expected_total` even without a reference
   browser, turning 5,415 executed encoding subtests into a 169,438
   denominator. Fix: padding only when Chrome/Firefox defined the
   universe; otherwise runner-failed files contribute 0 subtests and
   their per-file `RUNNER_*` status carries the signal.
3. **`.any.html` wrapper bug.** `path[:-5] + ".js"` mapped
   `foo.any.html` → `foo.any.js` only by accident for the old code path
   shape; the v2 generator initially emitted `foo.any.any.html`.
   Fixed both sides: strip `.html` only (`foo.any.html`→`foo.any.js`,
   `foo.window.html`→`foo.window.js`). Added `.window.html` wrapper
   (previously 404 → missing-API noise).
4. **1 MiB report truncation.** `cli/hokka_cli.c` allocated a 1 MiB
   buffer for `--wpt` JSON; generated encoding suites register >10k
   subtests (~1 MiB+). Truncation produced invalid JSON →
   misclassified `ERROR`. Raised to 64 MiB with comment.
5. **Reftest `INFRA_ERROR` conflation.** Render failures (e.g. missing
   `canvas.getContext`) were lumped with infra; now `RUNNER_ERROR`,
   distinct from pixel `FAIL`. Also strips `?query`/`#fragment` from
   reftest hrefs before resolving the reference file.
6. **Provenance missing.** Reports now embed `hokka_commit`,
   `wpt_commit_full`, `manifest_sha256`, environment detail,
   `test_selection`, `not_run_ledger`, `inventory`, timestamp.
7. **Crashtests in v2 manifests were dead code.** Suites embedded with
   `kind: crashtest` are now executed (636 files).

## v0.7.1 baseline manifest (`judges/wpt071_manifest.json`)

Generated deterministically by `judges/wpt_manifest_gen.py` from the
pinned tree (do not hand-edit; regenerate):

| Tree | testharness files | reftest strata | crashtests |
|------|------------------:|---------------:|-----------:|
| encoding | 149 | — | 2 |
| url | 35 (+ 915 urltestdata vectors) | — | 0 |
| html | 782 | 18 | 84 |
| dom | 592 | — | 38 |
| css | 4,615 | 209 | 512 |

Total: 6,173 testharness files, 227 reftests, 636 crashtests.

- Testharness selection: every `.html` referencing testharness.js under
  the five trees, every window-variant `.any.js`, every `.window.js`
  under dom/html/url.
- Reftests: deterministic stride sample per `css/*` area (see
  `REF_STRATA` in the generator) + `html/rendering`,
  `html/semantics/forms`. Full inventory counts are in the manifest.
- NOT RUN ledger (106 entries): worker/serviceworker `.any.js`
  variants (28), `.worker.js` (1), no-window-variant `.any.js` (1),
  out-of-strata reftests (76). Nothing silently disappears.
- `other_html` (7,519 files: support/reference/non-test pages) is
  counted in `inventory` but not executed — it is not conformance
  coverage and claiming it would fake the denominator.

## Running

```sh
make wpt071-manifest   # regenerate judges/wpt071_manifest.json
make wpt071-baseline   # full run -> build/wpt071-baseline.json (+ .html)
make wpt071-cluster    # -> build/wpt071/wpt-clusters.json, wpt-queue.json
make wpt071-queue      # validate + print top items
# Supervised (recommended on server-3):
systemd-run --user --unit=hokka-wpt071-baseline --collect \
  -p MemoryMax=8G -p CPUQuota=300% bash scripts/wpt071-run-baseline.sh
```

No GitHub Actions involved. WPT checkout must stay clean
(`judges/regression_gate.py` checks `git status` on `.toolchain/wpt`).

## Regression detection

`judges/regression_gate.py --wpt-baseline <old.json> --wpt-candidate <new.json>`
rejects: `wpt_commit` change, `manifest_path`/`manifest_sha256` change,
denominator shrink, or any suite/reftest pass-count drop. Self-test:
`python3 judges/regression_gate.py --self-test`.

## Legacy snapshot (pre-v0.7.1 manifest, same binary)

`build/wpt-baseline-legacy.json` (regenerable, not committed):
testharness 3,048/3,089; reftests 19/25; 1 RUNNER_ERROR (canvas),
3 harness TIMEOUTs, 2 harness ERRORs — the defect-1 population.

## Known runner limits (honest scope)

- Worker/serviceworker variants: NOT RUN (ledger). Hokka has no worker
  test environment in `--wpt` mode.
- `<iframe>`-dependent subtests (e.g. legacy encoding decode files
  loading `*_chars.html` in an iframe): harness reports them NOTRUN /
  file RUNNER_TIMEOUT. This is a missing browser feature, recorded as
  such — not a runner pass.
- Hokka drains `setTimeout` without advancing wall-clock time, so
  upstream's 10 s/60 s harness timeouts fire based on virtual timer
  order, not real elapsed time. Files needing real async completion
  (network, iframe load) surface as RUNNER_TIMEOUT.
- Reftest pixel compare is Hokka-vs-itself (test vs reference render),
  both via `--render-ppm`. No Chrome/Firefox pixel reference in
  hokka-only mode.
- `failure_samples` capped at 20/suite and `top_missing_apis` at 12 in
  the report: cluster counts from those fields are lower bounds.
  Per-file harness statuses and reftest/crashtest cases are exact.
