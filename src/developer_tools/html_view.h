// ============================================================================
// src/developer_tools/html_view.h — DevTools drawn as Hokka UI markup
// ============================================================================
//
// WHY
//   DevTools (host/devtools_ui.c) draws through leaf painter callbacks, so it
//   needed one native painter per OS. Under the shared Hokka UI (#148 #201)
//   the chrome document draws the window; this painter turns DevTools' draw
//   calls into absolutely positioned HTML for that document, so every OS
//   draws DevTools with Hokka's own engine and its text reaches the chrome
//   document's tree.
//
// WHAT
//   - hokka_devtools_html(): renders the DevTools UI at a size into markup
//     (boxes, borders, clipped regions, single-line text) for the chrome
//     document. devtools_ui.c keeps its layout, hit boxes and input as is.
//
// WHERE
//   shell ──calls──▶ hokka_devtools_html (this) ──calls──▶ hokka_devtools_ui_render
//     │                                          └─measures─▶ hokka_measure_text_px
//     └─ puts the markup in HokkaShellView ──▶ host/chrome_shell.c
//
// INVARIANTS
//   - Pure C, no OS headers; leaf over core exports, never called back by
//     Goose [M:Y8].
//   - Page-controlled text (DOM, console, network) is HTML-escaped: it can
//     never add elements or data-hokka-cmd attributes to the chrome document.
//   - Icons and diagonal lines are inline <svg> (except on Apple, where the
//     core keeps no SVG rasters: geometric icons, square-dot diagonals), so
//     each distinct one is an image in the core's global table until
//     navigation. Their boxes and paths are snapped so a rebuilt pane
//     repeats rasters the core reuses;
//     the devtools_html judge checks the table stays the same over reloads.
//
// MONOGRAPH   [M:HOKKA_UI] [M:Y5] [M:Y8]
// ============================================================================
#pragma once
#include <stddef.h>
#include "developer_tools/ui.h"

#ifdef __cplusplus
extern "C" {
#endif

// Renders DevTools (`ui`, `devtools`) at `width` x `height` DIPs, origin at
// the top-left of the pane, as HTML for the chrome document. Updates ui's hit
// boxes as a native render does. Returns the markup and its length in
// `*markup_length`; the buffer is owned here and valid until the next call.
// Returns NULL (and *markup_length = 0) when out of memory or given nothing
// to draw.
const char *hokka_devtools_html(HokkaDevToolsUI *ui, const HokkaDevTools *devtools,
                                float width, float height, int dark, size_t *markup_length);

#ifdef __cplusplus
}
#endif
