# #284 F8 — Foundation verification and CPU reference handoff

Accepted CPU reference commit: `16597805aa74836672d0ebad378b6863694f8e16`
(last production commit, F7 E3; F8 verification ran on that exact tree —
the only later commits are evidence records). Frozen F1 baseline:
`6835da77f227356d91f4b5deac525e97823e4441`. Host: Windows 11 build
10.0.26300 x86_64, AMD Ryzen 5 5600X, Goose v2026.5, V8 v136.0.0,
VERSION `0.10.0-dev`.

## Exact differences vs the frozen F1 baseline (final capture replay)

| Check | Result |
| --- | --- |
| Generated header SHA-256 | identical (`3889afb2…`) — layouts unchanged |
| Header exports | identical set (123 `hokka_*` declarations) |
| Object symbols (`hokka_core.lib`) | identical set (182 `hokka_*` text symbols) |
| Fixture input hashes | identical |
| Smoke exact fields (JS + no-JS) | identical (title, nodes 220, scene 100, semantic 53, content_h 2399.9) |
| Screenshot pixels 1280×800 | identical modal hashes all fixtures (welcome `122a818b…`, layout_box_model `de07796f…`, image_memory_scroll `8cce3163…`) |
| WPT per-test outcomes | BLOCKED — no POSIX `build/hokka` or `.toolchain/wpt` on this host (standing limitation, never counted as PASS) |
| Package metadata | ZIP `Hokka-v0.10.0-dev-windows-x64.zip`; VERSIONINFO raw `0.10.0.562`, display `0.10.0-dev` |

Metric medians (20-run, frozen tolerance ±20%):

| Metric | F1 baseline | Final | Drift |
| --- | ---: | ---: | ---: |
| `smoke_js_wall_ms` | 40.693 | 39.997 | −1.71% |
| `smoke_js_working_set_kib` | 25080 | 24820 | −1.04% |
| `smoke_no_js_wall_ms` | 25.807 | 25.800 | −0.03% |
| `smoke_no_js_working_set_kib` | 15862 | 15852 | −0.06% |

## Per-host verdict (RFC completion table)

| Check | Windows x86_64 | macOS | Linux/POSIX |
| --- | --- | --- | --- |
| Clean builds (CLI + desktop entry points) | PASS (ps1 full build; POSIX CLI BLOCKED separately) | BLOCKED — no host | BLOCKED — no host |
| Compatibility (ABI, CPU fixtures, WPT) | PASS ABI/CPU; WPT BLOCKED | BLOCKED | BLOCKED |
| Isolation (boundaries + semantic-only) | PASS (checker 13 exceptions/0 violations; `--no-js` smoke creates no JS engine, smoke dispatch returns before window creation, probe `tier=cpu`) | BLOCKED | BLOCKED |
| Cost (startup/scroll/memory in bands) | PASS (table above; scroll covered by F1 fixture screenshots) | BLOCKED | BLOCKED |
| Case-sensitive filesystem imports | BLOCKED (host FS is case-insensitive; paths lowercase, sweeps byte-exact) | — | BLOCKED |

Handoff is therefore **unblocked for the Windows-verified CPU reference**
and explicitly **blocked per-host** wherever no native runtime exists;
missing results were never converted to PASS and no regression above
was waived or re-baselined. The frozen baseline was never edited.

## Handoff for Renderer Stage 0 (#276)

- Reference commit: `16597805aa74836672d0ebad378b6863694f8e16`
- Repeatable CPU measurement: fresh capture + compare against
  `docs/evidence/issue-277/baseline-windows-x86_64.json` must PASS
  (commands below); final capture record in `raw/final-capture.json`,
  replay log in `raw/f1-compare-final.log`.
- Executable SHA-256 and full per-run data: `raw/final-capture.json`.
- 0.11 renderer work does not start from this issue; Foundation CPU
  rendering remains the default per ROADMAP.

## Verification (raw artifacts in `raw/`)

- `build.log` — full Windows build at final tree: PASS (in-tree judges,
  smoke ×2, ZIP `c8b8fdd5…`).
- `final-capture.json` — 20-run capture at accepted tree (ABI, fixtures,
  smoke runs, screenshot pixel hashes, gates).
- `f1-compare-final.log` — threshold replay: PASS, zero breaches.
- `boundaries.log` — boundary checker + 10-expectation self-test: PASS.
- `gen-version-selftest.log` — generator self-test: 18/18 PASS.
- `semantic-isolation.log` — `--version`, smoke JS/no-JS, backend probe
  (`tier=cpu`), VERSIONINFO fields.

## Commands

```sh
pwsh -NoProfile -ExecutionPolicy Bypass -File src/platform/win32/build-windows-app.ps1
uv run --no-project python tools/foundation_baseline.py capture --out build/f8-candidate/baseline-windows-x86_64.json --runs 20 --shots 5
uv run --no-project python tools/foundation_baseline.py compare docs/evidence/issue-277/baseline-windows-x86_64.json build/f8-candidate/baseline-windows-x86_64.json
uv run --no-project python tools/check_module_boundaries.py
uv run --no-project python tools/check_module_boundaries.py --self-test
uv run --no-project python tools/gen_version.py --self-test
uv run --no-project python tests/judges/evidence_contract.py docs/evidence/issue-284/manifest.json
```
