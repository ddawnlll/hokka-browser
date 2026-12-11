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
| `windows/main.cpp` | Under `--hokka-ui` the first panel toggles grow the working set ~6 MB once (native ~1 MB); flat from 50 to 200 cycles, so not a leak, but the source (first chrome raster / text caches) is not traced. | Hokka UI becomes default or RAM budgets tighten. |
| `windows/chrome_uia.cpp` | Only the chrome document has a UIA tree; page content is read through announcements only. | Page accessibility moves to Semantic IR on Windows. |
| `windows/main.cpp` | Native chrome surfaces stay next to Hokka UI behind `--hokka-ui`. | Hokka UI becomes the default shell (#198 switch-over removes the native panel). |

## Build

| Where | Shortcut | Add when |
|---|---|---|
| `Makefile` (core rule) | `-fno-ipa-sra` on the generated `hokka_core.c`: GCC 14.2 ICEs in ipa-sra.cc:3898 after #206. | GCC is upgraded or the generated file changes shape; then drop the flag and re-check. |

## Other

| Where | Shortcut | Add when |
|---|---|---|
| `host/net_broker.c` | WinHTTP gives no DNS/TLS phase timings; send/receive marks approximate them. | Network panel timing must be exact. |
| `windows/image_win.cpp` | EXIF orientation is not applied. | Rotated photos show up. |

## Presentation backends

| Where | Shortcut | Add when |
|---|---|---|
| `host/hokka_backend.c` | The Tier 1 prewarm worker exists only on Windows; other shells probe inline. | A macOS/Linux shell is measured (E20). |
| `host/hokka_backend.c` | Tier 2 (WGL) uses whatever GPU the driver profile picks (the dGPU on Optimus laptops). | Tier 2 RAM/power on hybrid laptops matters. |
