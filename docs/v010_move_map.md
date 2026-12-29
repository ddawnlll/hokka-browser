# Hokka 0.10 Foundation — move map (#282, F6)

Canonical old → new path map for the F6 source moves. Each batch applies
one row group, updates imports/includes/build scripts/checker map in the
same commit, then verifies: Windows build (`build-windows-app.ps1`),
`tools/check_module_boundaries.py`, and the F1 frozen-baseline compare
(header/symbols/pixels/smoke exact). Batches are independently revertable.
Historical documents (`docs/evidence/**`, `docs/proposals/**`,
`docs/v091_migration_manifest.md`) are never rewritten by sweeps.

## Target layout

| Batch | Move (old → new) | Boundary |
| --- | --- | --- |
| B1 | `src/character_encoding/` → `src/base/character_encoding/`; `src/localization/` → `src/base/localization/`; `src/url.goose` → `src/base/url.goose`; `src/limits.goose` → `src/base/limits.goose` | base |
| B2 | `src/html/`, `src/dom/`, `src/document/` → `src/engine/<same>/` | engine |
| B3 | `src/css/`, `src/layout/`, `src/events/`, `src/accessibility/`, `src/semantics/` → `src/engine/<same>/` | engine |
| B4 | `src/text/`, `src/images/` → `src/engine/<same>/` | engine |
| B5 | `src/rasterization/`, `src/compositing/`, `src/gpu/` → `src/render/<same>/` | render |
| B6 | `src/input/` → `src/browser/input/` (joins `src/browser/ui/` from F5) | browser |
| B7 | `src/operating_systems/{win32,cocoa,linux,posix}/` → `src/platform/<same>/` | platform |
| B8 | `src/networking/`, `src/javascript/` → `src/services/<same>/` | services |
| B9 | `src/developer_tools/*` → `src/devtools/`; `src/cli.c` → `src/apps/cli.c` | devtools + apps |

Preserved: `src/app.goose` stays at the root (RFC: preserve the Goose core
entry point until its exports and build consumers are mapped; Goose dotted
imports resolve from the entry root, so the entry does not move in F6).
Desktop entry points stay inside `platform/<os>/` (OS startup belongs to
the platform adapter). Tests, fixtures, resources and `dependencies/` do
not move (browser UI resource already landed in F5).

## Caller inventory

- **Shaping (`text/`, → engine):** `shaper.h` API is consumed by the POSIX
  CLI (`cli.c`), both GPU renderers and the Win32 shell, plus the macOS
  shell; glyph metrics feed Goose layout through core exports. Text stays
  available to layout without a GPU (RFC), so `text/` classifies as engine.
  The macOS CoreText backend remains a documented C1 exception until it
  moves behind the platform adapter.
- **Decoding (`images/`, → engine):** `decoder.h` (`hokka_image_*`) is
  consumed by `app.goose` exports, `layout/engine.goose` (intrinsic
  sizes), `cli.c`, `compositing/damage.c`, `developer_tools/core.c`,
  `rasterization/cpu/scene_painter.c` and every shell. Decoding is a
  core-lib leaf feeding layout, so `images/` classifies as engine; the
  macOS ImageIO backend remains a documented C1 exception.
- **ABI exports:** the 123 `hokka_*` declarations in generated
  `hokka_core.h` (frozen by F1) must not change: moves change dotted
  import prefixes (`html.parser` → `engine.html.parser`, etc.) and file
  paths only, never export names, types or layouts. The per-batch F1
  compare enforces this (header hash + object symbols exact).
- **Scene IR:** layout still writes the single authoritative Scene IR
  (`layout/engine.goose` → `engine/layout/engine.goose`); no second
  persistent scene is introduced by any batch.

## Checker map evolution

`tools/check_module_boundaries.py` `DIRECTORY_CLASSES` gains each new
top-level class dir (`base`, `engine`, `render`, `browser`, `platform`,
`services`, `devtools`) in the batch that creates it; legacy keys are
removed when their dir moves. Exception paths and `SEMANTIC_SOURCES`
follow their files in the same commit.

## Verification per batch

```sh
pwsh -NoProfile -ExecutionPolicy Bypass -File src/platform/win32/build-windows-app.ps1  # path after B7; before B7: src/operating_systems/win32/…
uv run --no-project python tools/check_module_boundaries.py
uv run --no-project python tools/foundation_baseline.py capture --out build/<batch>-candidate/baseline-windows-x86_64.json --runs 20 --shots 5
uv run --no-project python tools/foundation_baseline.py compare docs/evidence/issue-277/baseline-windows-x86_64.json build/<batch>-candidate/baseline-windows-x86_64.json
```

POSIX/macOS/Linux native builds remain BLOCKED (no hosts, standing F1
limitation); their scripts are path-updated per batch and syntax-checked.
WPT remains BLOCKED (standing). Case-sensitive-checkout import checks
apply to the new lowercase paths by construction (all target paths are
lowercase; sweeps are byte-exact).
