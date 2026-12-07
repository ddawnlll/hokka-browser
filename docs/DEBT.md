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
| `linux/hokka_linux.c` | Chunked (INCR) clipboard transfers are ignored (paste over ~4 MB). | Someone pastes that much. |

## Other

| Where | Shortcut | Add when |
|---|---|---|
| `host/net_broker.c` | WinHTTP gives no DNS/TLS phase timings; send/receive marks approximate them. | Network panel timing must be exact. |
| `windows/image_win.cpp` | EXIF orientation is not applied. | Rotated photos show up. |
