# #278 F2 — Version generation from VERSION (Windows x86_64 host)

Base `341b6bb0c3b2` (post-F1 merge) → head `4207393545509705106a24d827e94c77c8a70b34`.
All version consumers now derive from the single `VERSION` line (`0.10.0-dev`)
via `tools/gen_version.py`, which fails closed on missing/malformed input.

## What changed

| Consumer | Before | After |
| --- | --- | --- |
| Network token (curl + WinHTTP) | `Hokka/0.6.0 …` literals in `broker.c` (×2) | `HOKKA_USER_AGENT_TOKEN(_WIDE)` from generated `hokka_version.h` |
| Windows package name | `Hokka-v0.7.3-windows-x64.zip` literal | `Hokka-v0.10.0-dev-windows-x64.zip` from generator vars |
| Windows metadata | no VERSIONINFO resource | `hokka_version.rc`: quad `0.10.0.532`, display `0.10.0-dev` |
| macOS package name | `Hokka-v0.7.0-macos-<arch>.zip` literal | `Hokka-v${HOKKA_VERSION_FULL}-macos-<arch>.zip` |
| macOS short version | `0.4.0` in Info.plist | staged plist stamped by PlistBuddy: core `0.10.0`, build = commit count |
| CLI / runtime version output | none (`--version` unknown) | `Hokka --version` / `Hokka.exe --version` → `Hokka 0.10.0-dev` |
| Linux app build | broker.c consumed no generated header | script runs the generator before compiling broker.c |

No About dialog surface exists in the tree (verified by grep over win32/cocoa/
chrome sources); `--version` on both binaries is the runtime version surface
and consumes the same generated macro an About dialog would.

## Verification (raw artifacts in `raw/`)

- `gen-version-selftest.log` — 18 expectations: valid release/dev/dotted
  suffixes and matching tag accepted; mismatched/missing-prefix tag, missing
  file, empty, multi-line, leading-zero, oversize (>65535), empty/trailing-dot
  suffix and non-numeric inputs rejected.
- `version-surface.txt` — built artifacts: `--version` output, VERSIONINFO
  fields (`FileVersionRaw=0.10.0.532`), ZIP name on disk, loopback
  User-Agent `Hokka/0.10.0-dev (Goose; +https://github.com/ddawnlll/hokka-browser)`
  captured by a local 127.0.0.1 server during `--screenshot --url` load, a
  disposable VERSION-only edit (`0.10.0-rc.1`) refreshing the generated
  token, and malformed VERSION rejected with exit 1.
- `f1-compare.log` — F1 frozen-baseline compare at the F2 tree: PASS
  (symbols/header/smoke exact, pixels within budget, metrics within ±20%).

Build number is the git commit count at generation time (532 when Hokka.exe
was built; 533 at head after the F2 commit) — the numeric quad fourth field
and CFBundleVersion are that separate build number, independent of the
display suffix. Toolchain pins (`goose-version.txt`, `v8-version.txt`)
unchanged; no tag was created and nothing was uploaded.

## BLOCKED

| Area | Reason |
| --- | --- |
| macOS build/package verification | No macOS host; `build-macos-app.sh` and Info.plist stamping are syntax-checked (`bash -n`) and generator-checked only. |
| Linux build/package verification | No Linux host; generator step added, compile unverified here. |
| POSIX CLI build | No POSIX host (same F1 blocker); `cli.c --version` change is small and mirrors sandbox-probe early exit, but uncompiled here. |
| Release-tag packaging check end-to-end | Generator enforces `HOKKA_RELEASE_TAG`/`--tag` == `v`+VERSION (self-tested); no release/tag operation performed (out of scope). |

## Commands

```sh
uv run --no-project python tools/gen_version.py --self-test
pwsh -NoProfile -ExecutionPolicy Bypass -File src/operating_systems/win32/build-windows-app.ps1
./build/Hokka.exe --version
uv run --no-project python tools/foundation_baseline.py capture --out build/f2-candidate/baseline-windows-x86_64.json --runs 20 --shots 5
uv run --no-project python tools/foundation_baseline.py compare docs/evidence/issue-277/baseline-windows-x86_64.json build/f2-candidate/baseline-windows-x86_64.json
uv run --no-project python tests/judges/evidence_contract.py docs/evidence/issue-278/manifest.json
```
