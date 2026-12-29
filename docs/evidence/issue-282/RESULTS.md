# #282 F6 — Engine/rendering/service moves (Windows x86_64 host)

Base `4340b3a1689bc7eb8b2ccfbe373dce3f0731bc53` (post-F5 merge) → head
`6957f863f1075cba14ea12d97f8d96b715e23240`. Move map and caller inventory:
`docs/v010_move_map.md`. Each batch below is independently revertable and
was verified before committing: Windows ps1 build PASS (in-tree judges +
smoke ×2), boundary checker 13 exceptions / 0 violations, and F1
frozen-baseline compare PASS (header/symbols exact, pixels within budget,
metrics within ±20%).

## Batches

| Batch | Commit | Move | Notes |
| --- | --- | --- | --- |
| — | `d5e2012` | move map + caller inventory (docs) | shaping→engine (layout glyph metrics), decoding→engine (core-lib leaf feeding layout), 123 ABI exports frozen |
| B1 | `6479d0d` | `character_encoding/`, `localization/`, `url.goose`, `limits.goose` → `base/` | l10n generator output path followed (component-wise Path) |
| B2 | `e15f1b8` | `html/`, `dom/`, `document/` → `engine/` | dotted imports `engine.html.*` etc.; sweep string-literal audit |
| B3 | `260af11` | `css/`, `layout/`, `events/`, `accessibility/`, `semantics/` → `engine/` | qualified rewrites scoped to import lines (shadowed `css.len` variable audit) |
| B4 | `47b8b2e` | `text/`, `images/` → `engine/` | MIME-type string literals audited/restored; include lines only carry new prefix |
| B5 | `2e8b022` | `rasterization/`, `compositing/`, `gpu/` → `render/` | — |
| B6 | `f4785d0` | `input/` → `browser/input/` | joins `browser/ui/` from F5 |
| B7 | `114cde2` | `operating_systems/{win32,cocoa,linux,posix}` → `platform/<same>/`, `platform_abi.h` → `platform/` | checker prefix/allowlist follow; judge Path-components updated; ps1 verified at new path |
| B8 | `c0378a6` | `networking/`, `javascript/` → `services/` | v8_host `build.rs` repo-root resolution made depth-independent (VERSION ancestor search) |
| B9 | `6957f86` | `developer_tools/*` → `devtools/`, `cli.c` → `apps/cli.c`; monograph tree rewritten | final layout; `app.goose` stays at src root per move map |

Final layout (`raw/final-tree.log`): `base/`, `engine/`, `render/`,
`browser/{ui,input}/`, `platform/{win32,cocoa,linux,posix}/` +
`platform_abi.h`, `services/{networking,javascript}/`, `devtools/`,
`apps/cli.c`, root `app.goose`. One Scene IR preserved (layout still
writes it; no new intermediate storage). Historical evidence/proposal
text untouched by sweeps.

## Verification (raw artifacts in `raw/`)

- `final-boundaries.log` — checker on final tree: 13 documented
  exceptions, 0 violations (self-test 10/10 during each batch).
- `f1-compare-final.log` — F1 frozen-baseline compare at head: PASS.
- Per-batch Windows builds passed at every batch (judges: browser_ui,
  memory_panel, devtools_html, shell_frame, two_docs, input_trace;
  smoke JS + no-JS). Per-batch F1 compares passed at B1–B9.
- Sweep-safety audits per batch: backslash patterns ps1-scoped,
  quoted patterns C-include-scoped, Goose qualified rewrites
  import-line-scoped; string-literal corruptions found in B2/B4
  audits were reverted before commit (no corrupted batch committed).

## BLOCKED

| Area | Reason |
| --- | --- |
| POSIX/macOS/Linux native builds per batch | No native hosts (standing F1 limitation); their scripts were path-updated per batch and syntax-checked (`bash -n` for sh scripts at F2; ps1 parse-checked). macOS/Linux `make core` entry points unchanged in name. |
| Case-sensitive filesystem import check | This host's filesystem is case-insensitive; all target paths are lowercase and sweeps are byte-exact, but a case-sensitive host re-check remains BLOCKED. |
| WPT per batch | Standing blocker (needs POSIX `build/hokka` + `.toolchain/wpt`); F1 CPU/smoke/pixel compares used as the per-batch regression gate instead. |

## Commands

```sh
pwsh -NoProfile -ExecutionPolicy Bypass -File src/platform/win32/build-windows-app.ps1
uv run --no-project python tools/check_module_boundaries.py
uv run --no-project python tools/foundation_baseline.py capture --out build/f6b9-candidate/baseline-windows-x86_64.json --runs 20 --shots 5
uv run --no-project python tools/foundation_baseline.py compare docs/evidence/issue-277/baseline-windows-x86_64.json build/f6b9-candidate/baseline-windows-x86_64.json
uv run --no-project python tests/judges/evidence_contract.py docs/evidence/issue-282/manifest.json
```
