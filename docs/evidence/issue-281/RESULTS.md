# #281 F5 — Browser UI ownership separation (Windows x86_64 host)

Base `92c58360d927c8385398f3b54c78c43f46aba978` (post-F4 merge) → head
`b24265f4abc91f0f9352a72e44de255820f1962d`. Mechanical move + rename only;
no behavior, rendering, security-boundary or ABI changes. The unmerged
`integrate/hermes-336h` #240 branch (old `ui/chrome`, `host/chrome_doc`
paths) is superseded by this landing on the current tree.

## Path map (old → new)

| Before | After |
| --- | --- |
| `src/browser_interface/chrome_document.{c,h}` | `src/browser/ui/ui_document.{c,h}` |
| `src/browser_interface/chrome_shell.{c,h}` | `src/browser/ui/ui_shell.{c,h}` |
| `src/browser_interface/page_menu.{c,h}` | `src/browser/ui/page_menu.{c,h}` (name unchanged) |
| `resources/chrome/chrome.html` | `resources/browser/ui/browser.html` |
| `tests/judges/chrome_doc/chrome_doc_test.c` | `tests/judges/browser_ui/browser_ui_test.c` |
| `src/operating_systems/win32/chrome_uia.{cpp,h}` | `src/operating_systems/win32/browser_uia.{cpp,h}` (stays a platform adapter) |

Symbols renamed with their callers across shells, judges and build
scripts: `hokka_chrome_*` → `hokka_browser_ui_*`,
`HokkaChrome*` → `HokkaBrowserUi*`, `HOKKA_CHROME_*` →
`HOKKA_BROWSER_UI_*` (including `WM_HOKKA_CHROME_CMD` →
`WM_HOKKA_BROWSER_UI_CMD`). The declarative command attribute is renamed
`data-hokka-cmd` → `data-hokka-command` everywhere in active code
(including the hardcoded 18-char hit-test length); the command allowlist
and `hokka:` isolation semantics are unchanged (browser_ui judge PASS).

## Kept by design (documented, not swept)

- Goose-internal chrome identity: `eng_chrome` / `DOC_CHROME` /
  `chrome_doc_bytes` (function and ledger JSON key). Renaming would churn
  generated C/JSON surfaces for no ownership gain; F6 may revisit.
- Generated l10n IDs `HOKKA_L10N_ID_CHROME_*` (generated from catalogs;
  catalog keys unchanged, l10n behavior identical).
- `hokka://chrome` probe string and historical evidence/proposal text
  under `docs/evidence/**` and `docs/proposals/010-foundation.md`.

## Verification (raw artifacts in `raw/`)

- `before-welcome.png` / `after-welcome.png`, `before-layout_box_model.png` /
  `after-layout_box_model.png` — 1280×800 DPR 1.0 native screenshots via
  `--screenshot` on the base and head binaries. Decoded pixels are
  identical per fixture (modal pixel hashes `122a818b…` welcome,
  `de07796f…` layout — the same hashes frozen in F1), as expected for a
  behavior-preserving move. Because before/after pixels are intentionally
  identical, the manifest uses change kind `nonvisual` with the images as
  provenance-bound full artifacts instead of the visual kind (whose
  contract rejects identical pairs); the reviewer still vision-reads them.
- `crop-before-welcome.png` / `crop-after-welcome.png` — original-resolution
  1280×120 top-strip crops (address bar / command strip) from the welcome
  fulls.
- `smoke-traces.log` — command traces before/after: title/nodes/scene/
  semantic/content_h identical; working-set KiB varies within noise.
- `boundaries.log` — module-boundary checker on the new tree: 13 documented
  exceptions, 0 violations (class map updated `browser_interface` → `browser`).
- `f1-compare.log` — F1 frozen-baseline compare at the F5 tree: PASS.
- Windows build: in-tree judges PASS (browser_ui #197, memory_panel #198,
  devtools_html #201, shell_frame #148, two_docs #206, input_trace #196)
  plus both smoke checks; ZIP `Hokka-v0.10.0-dev-windows-x64.zip`.

## BLOCKED

| Area | Reason |
| --- | --- |
| macOS/Linux native builds and screenshots | No native hosts; their build scripts and shell includes were path-updated only (entry points unchanged). |
| DPR 2.0 screenshots | `--screenshot` forces DPR 1.0 on this host; DPR 1.0 fixed-size comparison only. |
| POSIX `make test` (incl. page-click-test) | No POSIX host (standing blocker); the same judge sources compile and pass under the Windows build. |
| WPT | Standing blocker (needs POSIX `build/hokka` + `.toolchain/wpt`). |

## Commands

```sh
pwsh -NoProfile -ExecutionPolicy Bypass -File src/operating_systems/win32/build-windows-app.ps1
./build/Hokka.exe --screenshot <out.png> --url tests/fixtures/welcome.html
./build/Hokka.exe --smoke-check tests/fixtures/welcome.html
python3 tools/check_module_boundaries.py
uv run --no-project python tools/foundation_baseline.py compare docs/evidence/issue-277/baseline-windows-x86_64.json build/f5-candidate/baseline-windows-x86_64.json
uv run --no-project python tests/judges/evidence_contract.py docs/evidence/issue-281/manifest.json
```
