# Debt ledger

Deliberate shortcuts (`SKIP:` in the code), one line each: what is missing, and
when to add it. Remove the line when the shortcut is gone.

## DevTools and hosts

| Where | Shortcut | Add when |
|---|---|---|
| `host/devtools_ui.c` | One caret only. Needs a new edit-buffer and undo model. | Multi-cursor is asked for. |
| `host/devtools_ui.c` | A CSS edit reloads the page; no live re-cascade (needs a Goose core change). | Style tweaking on stateful pages hurts. |
| `host/devtools_ui.c` | Bytes past 2 KiB of one line are not drawn. | Minified files get edited. |
| `host/devtools_ui.c` | Bracket matching counts brackets inside strings and comments. | A tokenizer exists for the editor. |
| `host/devtools_host.c` | Saving through a symlink replaces the link with a regular file. | Symlinked sites are edited. |
| `host/devtools_ui.c` | The tree's input box has no movable caret. | Long attribute edits become common. |
| `linux/hokka_linux.c` | No native open dialog; the import path is typed. | A Linux file dialog exists in the host. |
| `linux/hokka_linux.c` | "Farklı kaydet" writes to ~/Downloads without a dialog and blocks the window. | A Linux file dialog exists in the host. |
| `linux/hokka_linux.c` | Menu entries needing tabs or history are grey. | The X11 shell gets tabs. |
| `host/page_menu.c` | No "copy image" and no printing. | A shell can put bitmaps on the clipboard / print. |
| `linux/hokka_linux.c` | Chunked (INCR) clipboard transfers are ignored (paste over ~4 MB). | Someone pastes that much. |

## Hokka UI (#148)

| Where | Shortcut | Add when |
|---|---|---|
| `host/chrome_doc.c` | Each real memory-panel rebuild appends ~1.4 KiB to the chrome engine's text buffer; only nodes are compacted. | The core gets text-buffer compaction, or long sessions show the growth. |
| `windows/main.cpp` | The first panel toggles grow the working set ~6 MB once (the removed native chrome grew ~1 MB); flat from 50 to 200 cycles, so not a leak, but the source (first chrome raster / text caches) is not traced. | RAM budgets tighten. |
| `windows/chrome_uia.cpp` | Only the chrome document has a UIA tree; page content is read through announcements only. | Page accessibility moves to Semantic IR on Windows. |

## Build

| Where | Shortcut | Add when |
|---|---|---|
| `Makefile` (core rule) | `-fno-ipa-sra` on the generated `hokka_core.c`: GCC 14.2 ICEs in ipa-sra.cc:3898 after #206. | GCC is upgraded or the generated file changes shape; then drop the flag and re-check. |

## Other

| Where | Shortcut | Add when |
|---|---|---|
| `core/css.goose` (`reclaim_derived_text`) | A restyle reclaims the previous pass's derived text (CSS values, collapsed whitespace, list markers) only when it is still text_buf's tail; after a DOM text append (JS `textContent`, `setAttribute`, new nodes) that one pass stays until navigation. | JS-heavy pages that mutate text often show text_buf growth; then add text_buf compaction or a separate derived-text arena. |
| `core/css.goose` / `core/layout.goose` | Grid area matching handles unescaped identifiers and declared rectangles within 32 columns, 64 rows and 32 names. | Extend #56 with escaped identifiers, named lines, implicit tracks and fallback placement. |
| `host/net_broker.c` | WinHTTP gives no DNS/TLS phase timings; send/receive marks approximate them. | Network panel timing must be exact. |
| `windows/image_win.cpp` | EXIF orientation is not applied. | Rotated photos show up. |

## Presentation backends

| Where | Shortcut | Add when |
|---|---|---|
| `host/hokka_backend.c` | The Tier 1 prewarm worker exists only on Windows; other shells probe inline. | A macOS/Linux shell is measured (E20). |
| `host/hokka_backend.c` | Tier 2 (WGL) uses whatever GPU the driver profile picks (the dGPU on Optimus laptops). | Tier 2 RAM/power on hybrid laptops matters. |

## Localization (#238)

| Where | Shortcut | Add when |
|---|---|---|
| `host/devtools_ui.c`, `host/devtools_core.c`, `host/devtools_host.c` | DevTools panels still carry hardcoded Turkish labels; only the shared chrome, memory panel, page menu, and lifecycle reasons are catalog-driven so far. | DevTools text migrates surface by surface (same IDs-to-catalog path); extend `scripts/check-hardcoded-strings.py` file list as each lands. |
| `macos/*.m`, `windows/hokka_ui.cpp`, `windows/main.cpp` native remnants | Native panels/menus outside the shared chrome document keep hardcoded strings (some English, some Turkish). | Each native surface is deleted or migrated per HOKKA_UI; catalog its strings in the same commit. |
| `core/l10n.goose` | Goose mirrors only the seven `reason.*` IDs by number; adding a Goose-visible message means updating the mirror (the C table stays the source of truth). | A second Goose surface needs catalog text; consider generating the mirror. |
| `core/hokka_l10n.c` | Formatter has no nested plurals, SELECT, or rich-text runs; plural arms cannot contain `{...}` placeholders. | A catalog entry actually needs nesting; extend `render_span` with tests first. |
| `windows/l10n_detect_win.cpp` | Windows 95 path (`GetLocaleInfoA` + CP_ACP conversion) is written against the documented Win32 surface but was never run on a Win95 guest. | A Win95 guest/hardware exists for the portable-profile experiment (#151). |
| `host/l10n_settings.c` | Default path is POSIX (%APPDATA% on Windows); BSD/macOS verified only by compilation here, not by running. | First native BSD/macOS run in #238 follow-up. |

## Hokka UI window shell (#148)

| Where | Shortcut | Add when |
|---|---|---|
| `host/chrome_shell.c` | Icons are Segoe Fluent glyphs, not the native stroked vector icons. | A portable icon set lands (#199). |
| `host/chrome_shell.c` | Ellipsis is cut in C with the core's text measure; the engine has no `text-overflow`. | `text-overflow: ellipsis` lands in layout. |
| `host/chrome_shell.c` | Text is centered with flex, not `line-height`: the painter draws text at the line top and ignores half-leading. | The painter honours CSS half-leading. |
| `host/chrome_shell.c` | Flyouts open without the pop animation the removed native chrome had. | Motion parity is required (#200). |
| `host/chrome_shell.c` | Bare text in a flex box is wrapped in `<span>`: the engine makes no anonymous flex items. | Anonymous flex items land in layout. |
| `host/devtools_html.c` | DevTools is the shared `devtools_ui.c` turned into positioned boxes and text, not semantic HTML: its text is in the chrome document, but controls have no roles yet. | DevTools controls need screen-reader roles (#201). |
| `host/devtools_html.c` | Any DevTools change rebuilds and reloads the whole chrome document; no incremental update. A pane alone costs about 6.5-8.6 ms for the largest panel (27 KB; `devtools_html` judge, run to run); on Windows the shell around it reloads too. | Hover or scrolling in DevTools feels slow. |
| `host/devtools_html.c` | Text is measured in Segoe UI Variable Text / Cascadia Mono only, while the markup also names fallbacks; where those fonts are missing (macOS, Linux) the "…" cut can land off by a few px. | DevTools runs on macOS/Linux (#201). |
| `core/image.c` | SVG strokes draw every join round (miter and bevel joins are not drawn as such). | A page's SVG needs sharp joins. |
| `core/image.c` | One SVG path may use at most 16384 edges (2x the fill bound); a stroked open polyline of about 1,600+ points (a long chart line or map outline) exceeds it and the whole path is not drawn, to bound the scan converter's cost. | A page's long stroked polyline vanishes; then add an active-edge scan converter. |
| `core/image.c` | SVG rasters stay in the global image table until navigation. Chrome reloads stay bounded because identical rasters are reused, but the reuse ring (64 recent ids) is shared with page SVGs: a page with more than 64 distinct inline SVGs that relays out evicts the chrome icons, and each later DevTools reload adds images until the 64 MB table cap refuses page images. | A page with many inline SVGs is open beside DevTools; release a document's images when it reloads. |
| `windows/main.cpp` | Detached Pencere DevTools still uses the Direct2D DevTools painter (`windows/devtools_win.cpp`). | Pencere moves to a Hokka UI window. |
| `linux/hokka_linux.c`, `macos/main.m`, `macos/HokkaShellLayer.m` | The whole window is the Hokka UI frame there too (#148), but neither build nor runtime was checked (no macOS/Linux machine). The docked DevTools loses macOS glass vibrancy; as the core keeps no SVG rasters on Apple, icons there are devtools_ui.c's geometric ones and diagonals are runs of squares. | BLOCKED: build and run on macOS and Linux. |
| `linux/hokka_linux.c` | The frame's back/forward, new tab, IR view, JS switch and caption commands do nothing (one tab, no history; the window manager keeps its caption buttons); "system" theme is light (no X11 dark-mode lookup). The command bar works (click / Ctrl+L, navigate-or-search, reload/home/devtools/copy rows). | The X11 shell gets tabs, history and a settings lookup. |
| `macos/main.m` | The ⌘L command line and the NSMenu context menus stay native; the frame's command button opens the ⌘L bar. `macos/HokkaSidebar.m` and the panel view in `macos/HokkaMemoryPanel.m` are no longer shown (HokkaTab and the memory sampler still live there). | The frame runs on a Mac: then move them to Hokka UI and delete the unused views. |
| `linux/hokka_linux.c`, `macos/HokkaDevToolsView.m` | Detached Pencere DevTools uses the Cairo / CoreGraphics DevTools painter, as Windows uses Direct2D. | Pencere moves to a Hokka UI window. |
| `windows/main.cpp` | Caption-button hover is DWM's; the chrome draws only the glyphs. | Custom caption hover is wanted. |
