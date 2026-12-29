# #277 F1 — Foundation baseline freeze (Windows x86_64 host)

Frozen at base commit `6835da77f227356d91f4b5deac525e97823e4441` (pre-migration tree)
with the harness in `tools/foundation_baseline.py`. Machine-readable freeze:
`baseline-windows-x86_64.json`; modal screenshot references under `shots/`.

## Host and build provenance

| Item | Value |
| --- | --- |
| OS | Windows 11 build 10.0.26300, x86_64 |
| CPU | AMD Ryzen 5 5600X 6-Core Processor |
| Python | 3.12.16 (via `uv run --no-project python`; the `python3` Store shim on this host is inert) |
| Goose pin / binary | `v2026.5` / `goose v2026.5 (runtime e5a0f153665a)` from `.toolchain/goose-v2026.5` |
| V8 pin | `v136.0.0` |
| VERSION | `0.10.0-dev` |
| Build | Clean-tree build (no prior `build/`): `pwsh -NoProfile -ExecutionPolicy Bypass -File src/operating_systems/win32/build-windows-app.ps1` — PASS, including in-script judges (chrome_doc, memory_panel, devtools_html, shell_frame, two_docs, input_trace) and both smoke checks |

Cargo (rustc/cargo 1.101.0) was installed via winget Rustup on this host; it was
absent before F1. No repository toolchain pin was changed.

## Capture commands

```sh
pwsh -NoProfile -ExecutionPolicy Bypass -File src/operating_systems/win32/build-windows-app.ps1
uv run --no-project python tools/foundation_baseline.py capture \
  --out docs/evidence/issue-277/baseline-windows-x86_64.json --runs 20 --shots 5
uv run --no-project python tools/foundation_baseline.py self-test \
  docs/evidence/issue-277/baseline-windows-x86_64.json
```

## Frozen values (median of 20 runs unless noted)

| Measurement | Baseline |
| --- | --- |
| Smoke exact fields (JS and no-JS) | title `Hokka v0.7.3 — Developer Preview`, nodes 220, scene 100, semantic 53, content_h 2399.9 |
| `smoke_js_wall_ms` | 40.693 |
| `smoke_js_working_set_kib` | 25080 |
| `smoke_no_js_wall_ms` | 25.807 |
| `smoke_no_js_working_set_kib` | 15862 |
| Header exports (`hokka_core.h`) | 123 symbols; header SHA-256 in baseline JSON |
| Object symbols (`hokka_core.lib`, llvm-nm) | 182 `hokka_*` text symbols |
| Backend probe | `tier=cpu` |
| Screenshot welcome 1280×800 | modal 4/5; variant diff 78 px (max channel delta 152) |
| Screenshot layout_box_model 1280×800 | modal 4/5; variant diff 78 px (max channel delta 152) |
| Screenshot image_memory/scroll 1280×800 | modal 5/5; no variants |

Pixel freeze is over decoded pixels, not PNG bytes (PNG encodes vary between
runs even when pixels are identical). The 78-px variants appear in the top band
in both welcome and layout_box_model; the budget below absorbs this observed
variance while still failing a real rendering change (self-test flips a
48×32 block = 1536 px and the comparison fails).

## Predeclared tolerances (frozen in the baseline JSON before any migration)

| Check | Rule |
| --- | --- |
| Exported symbols, header hash/layouts | exact |
| Smoke exact fields | exact |
| Screenshot pixels | differing pixels ≤ 0.1% and mean absolute channel delta ≤ 0.1 |
| Metric medians (wall time, working set) | within ±20% of baseline median |
| Fixture input hashes | exact (input drift is a breach) |
| Pure-Python gate exit codes | exact |
| POSIX output hashes / WPT statuses | exact (when a POSIX capture exists) |

## Mutation self-test (disposable copies)

```
[PASS] self-test: unchanged copy passes
[PASS] self-test: removed symbol hokka_append_css fails
[PASS] self-test: flipped pixel block fails
[PASS] self-test: flipped WPT status fails (synthetic)
[PASS] self-test: out-of-band metric smoke_js_wall_ms fails
[PASS] FOUNDATION-BASELINE SELF-TEST: 5 expectations enforced
```

The WPT case injects synthetic statuses into both copies because no POSIX/WPT
capture exists on this host; it proves comparator logic only, not a WPT run.

## BLOCKED on this host (recorded, never counted as PASS)

| Area | Reason |
| --- | --- |
| POSIX CLI (`build/hokka`: `--semantic/--scene/--render-ppm/--bench`, `make test`, image judges) | Needs a POSIX native host with `make` + `pkg-config` harfbuzz/freetype2. This host is Windows without MSYS2/WSL; judges hardcode `build/hokka` and `cli.c` is POSIX-only. |
| WPT 0.7.1 smoke/baseline | Needs `build/hokka` plus a `.toolchain/wpt` checkout. |
| Fonts pin | Windows system fonts via DirectWrite are not pinnable files; the screenshot pixel budget absorbs raster variance. |
| `evidence-contract-self-test` gate | Exits 1 on this host at the symlink-escape case with `WinError 1314` (symlink privilege not held); the 20 preceding contract cases pass. Pre-existing host limitation of the judge, recorded at exit 1 in both baseline and candidate so drift still fails comparison. |
| macOS/Linux native builds | No native host available; BLOCKED per AGENTS.md. |

Unblocking POSIX/WPT requires a Linux or macOS host (or WSL/MSYS2 with the
documented dependencies) running the same capture command; the resulting
`baseline-<os>-<arch>.json` joins this evidence directory without changing the
harness or tolerances.

## Later-issue usage

Every Foundation batch from F2 onward re-runs capture into a candidate file and
`compare`s it against this frozen baseline:

```sh
uv run --no-project python tools/foundation_baseline.py capture \
  --out build/foundation-candidate/baseline-windows-x86_64.json --runs 20 --shots 5
uv run --no-project python tools/foundation_baseline.py compare \
  docs/evidence/issue-277/baseline-windows-x86_64.json \
  build/foundation-candidate/baseline-windows-x86_64.json
```

Never overwrite the frozen baseline; never relax these tolerances to make a
migration pass.
