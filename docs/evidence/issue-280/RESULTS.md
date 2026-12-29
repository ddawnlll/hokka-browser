# #280 F4 — Portable module boundaries (Windows x86_64 host)

Base `e3cb0e6ad031cd279be449806d29473bbebcbe82` (post-F3 merge) → head
`7c073ab9e0fd041d653da44c34d2f7d1b14cc015` (checker + review-hardening
commit on top of `e720da1`). Checker + Makefile gate only;
no production source, ABI or judge changes. The hardening commit closes
the independent review's W1–W6: `#import` coverage, exact exception
matching, multi-import lines, `#else`/`#elif`-aware guards, fail-closed
unclassified paths, and a Makefile-sync assert for the semantic closure.

## Rules enforced (`tools/check_module_boundaries.py`, `make boundaries`)

Ownership follows the RFC table mapped onto the current layout
(`DIRECTORY_CLASSES` in the checker; update in the same commit as F6 moves):

| Class | Current dirs |
| --- | --- |
| base | `character_encoding`, `localization`, root `url.goose`/`limits.goose` |
| engine | `html`, `dom`, `document`, `css`, `layout`, `events`, `accessibility`, `semantics`, `text`, `images` |
| render | `rasterization`, `compositing`, `gpu` |
| browser | `browser_interface`, `input` |
| platform | `operating_systems` |
| services | `networking`, `javascript` |
| devtools | `developer_tools` |
| apps | root `app.goose`, `cli.c` |

- **G1** — No Goose module imports a platform-class module (platform code is native; the Goose core stays portable).
- **G2** — Base Goose modules import only base modules (plus stdlib externals).
- **C1** — Engine/base C-family files must not include platform headers (`windows.h`, Cocoa/AppKit/UIKit/X11/dispatch/CoreText/CoreGraphics/ImageIO/Foundation/Metal/QuartzCore/IOKit, `operating_systems/*`), guarded or not, unless excepted below. `operating_systems/platform_abi.h` is the allowlisted portable interface.
- **C2** — GPU headers (`wgpu.h`, `webgpu.h`, GL/EGL/GLES/Vulkan) only in render/platform classes.
- **L1** — Semantic-only closure (mirrors Makefile `CORE_OBJS` sources) contains no GPU links and no render/platform/browser/devtools/services/apps objects; `--target-json` descriptors are checked recursively with the link chain reported.

Every violation prints the offending path; Goose violations print the
BFS import chain from `src/app.goose`.

## Documented exceptions (13; each prints with rationale + removal condition)

| Rule | Edge | Removal condition |
| --- | --- | --- |
| G2 | `character_encoding/decoding.goose` → `document.types` | move charset type into base in F6 |
| G2 | `localization/bridge.goose` → `document.types` | pass opaque doc_id only, F6 |
| G2 | `url.goose` → `document.types`, `dom.tree` | split pure URL parsing (base) from document glue (engine) in F6 |
| C1 | `text/shaper.c/.h` → CoreText/CoreGraphics/CoreFoundation (`__APPLE__` only) | macOS text backend behind platform adapter in F6 |
| C1 | `images/decoder.c` → CoreGraphics/ImageIO/Foundation/AppKit (`__APPLE__` only) | OS image backend behind platform adapter in F6 |
| C1 | `localization/settings.c` → `windows.h` (`_WIN32` only) | settings persistence behind platform adapter in F6 |

## Verification (raw artifacts in `raw/`)

- `self-test.log` — 10 expectations: engine→platform Goose import rejected;
  unguarded engine `windows.h` rejected; guarded engine include without
  exception rejected; base→engine Goose import rejected; indirect GPU link
  (`semantic-fixture -> hokka_v8 -> wgpu_native`) rejected; valid platform
  adapter (win32 cpp + `platform_abi.h` consumer) accepted; `#import`
  platform include rejected; exception lookalike `document.types_evil`
  rejected (exact-match exceptions); second same-line Goose platform
  import rejected; unclassified new directory rejected (fail-closed).
- `real-tree.log` — current tree: 13 documented exceptions, 0 violations, exit 0.
- `target-json.log` — CLI descriptor path: valid semantic descriptor PASS;
  evil descriptor rejected with chain `semantic-cli-evil -> hokka_v8 -> wgpu_native`, exit 1.
- `make-graph.log` — `make boundaries` recipe present; `make test` dry-run
  includes the checker (count 1).
- `f1-compare.log` — F1 frozen-baseline compare at the F4 tree: PASS.

## BLOCKED

| Area | Reason |
| --- | --- |
| POSIX `make boundaries`/`make test` execution | No POSIX host (standing blocker); checker runs natively here via the same python3 entry the Makefile recipes use, and the make graph was dry-run verified. |
| macOS/Linux native link verification | No native hosts; L1 descriptor logic is platform-neutral and self-tested. |
| WPT | Standing blocker (needs POSIX `build/hokka` + `.toolchain/wpt`). |

## Commands

```sh
python3 tools/check_module_boundaries.py --self-test
python3 tools/check_module_boundaries.py
python3 tools/check_module_boundaries.py --target-json <descriptor.json>
make boundaries
uv run --no-project python tools/foundation_baseline.py compare docs/evidence/issue-277/baseline-windows-x86_64.json build/f4-candidate/baseline-windows-x86_64.json
uv run --no-project python tests/judges/evidence_contract.py docs/evidence/issue-280/manifest.json
```
