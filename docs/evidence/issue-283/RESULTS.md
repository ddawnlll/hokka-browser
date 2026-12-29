# #283 F7 — Shared-unit extraction (Windows x86_64 host)

Base `956529375063d16852b2eddc193fb0c14eb45fd0` (post-F6 merge) → head
`16597805aa74836672d0ebad378b6863694f8e16`. Three extraction commits,
one per subsystem; no behavior, algorithm, API or storage changes.

## Characterization (existing judges run at base before extraction)

| Area | Characterization harness | Base result |
| --- | --- | --- |
| Startup/teardown order | ps1 build smoke ×2, two_docs judge (#206) | PASS, counts 220/100/53 |
| Command routing | browser_ui judge (#197): strip, 4 allowlisted commands, `hokka:` refused | PASS |
| DOM lifetime | two_docs (#206), memory_panel (#198), V8 V0-4/V0-6/V0-10 | PASS |
| Layout paint order | F1 screenshot pixel hashes + smoke counts | PASS (frozen hashes) |
| DOM bindings | cargo v8-judge V0-1…V0-10 (`cargo run --release` in v8_host) | ALL PASS at base |

No new test files were needed: the existing judges above already pin
each extracted area, and each extraction re-ran its focused judges.

## Extractions

| Commit | Subsystem | Change | Focused verification |
| --- | --- | --- | --- |
| `cbec829` (E1) | Platform entry routing (Win32) | `shutdown_goose_runtime()` extracted from 8 identical early-exit cleanup sequences in `wWinMain` (−13 net lines) | ps1 build PASS; `--version` + smoke direct PASS, counts unchanged |
| `1ccfd98` (E2) | Layout helpers | `ClipRect`, `MarginState` + margin-collapse helpers, `InlineCursor`, `resolve_box_length/style`, `definite_box_height` moved verbatim to `engine/layout/box_helpers.goose` (engine.goose −100 lines); Scene IR emission stays in engine.goose | ps1 build PASS; smoke counts identical; F1 compare PASS (final) |
| `1659780` (E3) | DOM bindings | `dom_api.js` (5806 lines) split at section boundaries into 10 family files; lib.rs `concat!` in order — byte-identical concatenation verified by script assertion | cargo v8-judge ALL PASS after; ps1 build PASS (JS smoke exercises bindings) |

E1 scope note: extraction is Win32-only. Cocoa (`main.m`) and Linux
(`main.c`) entry points have different lifecycles and no identical
cleanup sequence; extracting shared routing across shells would change
behavior risk without a matching-behavior win, so it is deliberately
not forced (RFC: extract only matching platform behavior). The shared
command allowlist routing itself already lives in `browser/ui`
(F5) and is judge-covered.

## Verification (raw artifacts in `raw/`)

- `v8judge-after.log` — cargo V8 judge at head: ALL V0 REAL-V8 JUDGES PASSED.
- `boundaries.log` — boundary checker: 13 exceptions / 0 violations.
- `f1-compare-final.log` — F1 frozen-baseline compare at head: PASS
  (header/symbols exact, pixels within budget, metrics within ±20%).
- `line-counts.log` — before/after line counts per target file.
- Per-extraction Windows builds passed at E1/E2/E3 (browser_ui,
  memory_panel, devtools_html, shell_frame, two_docs, input_trace
  judges + smoke JS/no-JS each time).

## BLOCKED

| Area | Reason |
| --- | --- |
| POSIX `make test` judges (incl. h0 geometry oracle, page-click) | No POSIX host (standing blocker); Windows equivalents above cover the extracted areas. |
| WPT IDs per split | Standing blocker (needs POSIX `build/hokka` + `.toolchain/wpt`). |
| macOS/Linux native entry-point behavior | No native hosts; E1 extraction is Win32-local by design (above). |

## Commands

```sh
pwsh -NoProfile -ExecutionPolicy Bypass -File src/platform/win32/build-windows-app.ps1
RUSTY_V8_ARCHIVE=$PWD/.toolchain/v8-v136.0.0/rusty_v8_release_x86_64-pc-windows-msvc.lib.gz cargo run --release --manifest-path src/services/javascript/v8_host/Cargo.toml  # run from src/services/javascript/v8_host
uv run --no-project python tools/check_module_boundaries.py
uv run --no-project python tools/foundation_baseline.py compare docs/evidence/issue-277/baseline-windows-x86_64.json build/f7-candidate/baseline-windows-x86_64.json
uv run --no-project python tests/judges/evidence_contract.py docs/evidence/issue-283/manifest.json
```
