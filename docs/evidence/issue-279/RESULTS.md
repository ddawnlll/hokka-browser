# #279 F3 — Nested Goose build tracking (Windows x86_64 host)

Base `5e610836f832d129377b3ded9d3370d94cba9b9c` (post-F2 merge) → head
`6a18002949d8d5159b7114beb71ec1f71532a0a3`. Makefile only; platform build
entry points (`build-windows-app.ps1`, `build-macos-app.sh`,
`build-linux-app.sh`, root Makefile targets) unchanged in name and invocation.

## What changed

| Area | Before | After |
| --- | --- | --- |
| `CORE_SRCS` | `$(wildcard src/*.goose src/*/*.goose src/*/*/*.goose)` — fixed depth, misses deeper modules | `$(sort $(shell find src -name '*.goose' -type f -print))` — every module at any depth |
| Stamp dependencies | only the wildcard set + goose pin | same rule, now over the full tracked set (renames reflected immediately) |
| entities-test staging | copytree of four named dirs + `limits.goose` (breaks silently on moves) | copies every `src/**/*.goose` at its relative path + the test file |

Goose emits no depfile (`goose help c` verified: no `--depfile`/`-M`), so an
exact import-closure dependency list is not available from the compiler.
Depending on all module files is a safe superset: it can over-rebuild when an
unimported module changes, but it can never serve a stale core. That trade is
recorded here deliberately; a future Goose depfile could tighten it.

## Verification (raw artifacts in `raw/`)

- `controls.log` — make-graph controls via `mingw32-make -n core` on this
  host (HB_LIBS command-line override only to bypass the POSIX pkg-config
  parse check): stamp fresh → no Goose compile; depth-4 probe
  (`src/html/deep_probe/nested/probe.goose`, since deleted) missed by the old
  glob (0) but present in new `CORE_SRCS` (1) and its touch triggers the
  stamp (1); unrelated `README.md` touch does not (0); real module
  (`src/character_encoding/utf8.goose`) touch does (1).
- `entities.log` — new staging replicated exactly: 42 `.goose` files staged
  (41 modules + test), `goose build -O1` succeeds, binary prints
  `PASS: donor entities, UTF-8 primitives and foreign tables`, exit 0.
- `goose-output-hashes.log` — clean vs incremental Goose output: main-tree
  compiles 1 and 2 (touch between) byte-identical; disposable-worktree rename
  (`src/url.goose` → `src/urlmoved.goose`, imports in `app.goose` +
  `html/forms.goose` updated) compiles A and B byte-identical; generated
  header identical across the rename (3889afb2…). The generated C differs by
  +5 bytes after rename (module name in generated text) — expected, and
  identical between incremental-style and clean compiles in the same tree.
- `f1-compare.log` — F1 frozen-baseline compare at the F3 tree: PASS.
- Windows entry point: `build-windows-app.ps1` full build PASS after the
  change (in-tree judges + both smoke checks), ZIP
  `Hokka-v0.10.0-dev-windows-x64.zip` produced.

## BLOCKED

| Area | Reason |
| --- | --- |
| POSIX `make` clean/incremental CLI builds end-to-end | No POSIX host (standing F1/F2 blocker). Makefile graph verified by dry-run (`-n`/`-p`) with mingw32-make; entities and core compiles verified with the native Goose binary using the exact recipe commands. |
| macOS/Linux native builds | No native hosts; their scripts invoke `make core` (unchanged entry points) plus, for macOS/Linux, the F2 generator step. |
| WPT | Standing blocker (needs POSIX `build/hokka` + `.toolchain/wpt`). |

## Commands

```sh
# controls: mingw32-make -n core HB_LIBS='-lharfbuzz -lfreetype' (see raw/controls.log)
uv run --no-project python -c '<staging one-liner from the Makefile entities-test recipe>'
./.toolchain/goose-v2026.5/goose-v2026.5-windows-x64/goose.exe build -O1 -o build/entities_test build/entities_test_src/entities_test.goose
./build/entities_test
pwsh -NoProfile -ExecutionPolicy Bypass -File src/operating_systems/win32/build-windows-app.ps1
uv run --no-project python tools/foundation_baseline.py compare docs/evidence/issue-277/baseline-windows-x86_64.json build/f3-candidate/baseline-windows-x86_64.json
uv run --no-project python tests/judges/evidence_contract.py docs/evidence/issue-279/manifest.json
```
