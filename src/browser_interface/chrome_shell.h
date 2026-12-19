// ============================================================================
// src/browser_interface/chrome_shell.h — the whole browser window as one Hokka UI document
// ============================================================================
//
// WHY
//   The shared Hokka UI (#148) draws the browser chrome with Hokka's own
//   engine instead of per-OS code. This module turns the shell's chrome state
//   (tabs, memory, overlays, command bar) into one chrome document that covers
//   the whole window, with the same geometry as the native Windows chrome
//   (windows/hokka_ui.cpp), so the two look the same.
//
// WHAT
//   - HokkaShellView: the state the chrome shows, in UTF-8 and DIPs, with the
//     host's resolved theme colors. Plain data, no OS types.
//   - hokka_chrome_shell_show(): builds the document's HTML from a view and
//     loads it into the chrome engine when it changed.
//   - Layers: chrome items before `over_first` paint below the page, the rest
//     (docked DevTools, command bar, flyouts, menus) paint above it.
//   - hokka_chrome_shell_theme() / _place(): the Windows palette and frame
//     geometry, for shells without their own (Linux, macOS).
//   - Commands: the data-hokka-cmd value ("name" or "name:arg") at a point,
//     mapped through the allowlist of host/chrome_doc.c.
//
// WHERE
//   shell (windows/main.cpp, linux/hokka_linux.c, macos/main.m)
//         ──fills HokkaShellView──▶ chrome_shell.c (this)
//                                 │ loads HTML through host/chrome_doc.c
//                                 ▼
//                             chrome engine (eng_chrome)
//   renderer ──paints──▶ chrome [0, over_first) · page in page rect · chrome [over_first, end)
//
// INVARIANTS
//   - Runs on the goose_init thread; leaf C over core exports, never called
//     back by Goose [M:Y8].
//   - Page text never reaches this document's markup unescaped: every string
//     from the view is HTML-escaped (tab titles are page-controlled).
//   - The document is rebuilt only when the generated HTML changes.
//
// MONOGRAPH   [M:HOKKA_UI] [M:I9] [M:Y8]
// ============================================================================
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "browser_interface/chrome_document.h"

#ifdef __cplusplus
extern "C" {
#endif

#define HOKKA_SHELL_MAX_TABS 32
#define HOKKA_SHELL_MAX_ROWS 16
#define HOKKA_SHELL_MAX_MENU 24

// Which floating surface is open; values match windows/hokka_ui.h HokkaOverlayKind.
enum {
    HOKKA_SHELL_OVERLAY_NONE = 0,
    HOKKA_SHELL_OVERLAY_COMMAND = 1,
    HOKKA_SHELL_OVERLAY_MEMORY = 2,
    HOKKA_SHELL_OVERLAY_CONTEXT = 3,
    HOKKA_SHELL_OVERLAY_PRESSURE = 4,
    HOKKA_SHELL_OVERLAY_SETTINGS = 5,
};

// Tab residency; values match HOKKA_TAB_AWAKE / ASLEEP / ONDISK.
enum { HOKKA_SHELL_TAB_AWAKE = 0, HOKKA_SHELL_TAB_ASLEEP = 1, HOKKA_SHELL_TAB_ONDISK = 2 };

// Icons the chrome draws; the shell maps them to glyphs.
enum {
    HOKKA_SHELL_ICON_NONE = 0,
    HOKKA_SHELL_ICON_TAB, HOKKA_SHELL_ICON_LINK, HOKKA_SHELL_ICON_SEARCH,
    HOKKA_SHELL_ICON_MOON, HOKKA_SHELL_ICON_AGENT, HOKKA_SHELL_ICON_CODE,
    HOKKA_SHELL_ICON_OPEN, HOKKA_SHELL_ICON_COPY, HOKKA_SHELL_ICON_TREE,
    HOKKA_SHELL_ICON_SHARE,
};

// Theme colors as 0xAARRGGBB, resolved by the host (dark mode, high contrast).
typedef struct {
    uint32_t mica, page, ink, soft, line, taze, on_taze, acrylic;
    uint32_t row_on, row_hover, track, warn_bg, warn_icon, btn, close_hover;
} HokkaShellTheme;

// One tab as the sidebar and memory flyout show it.
typedef struct {
    char     title[256];
    char     host[256];
    char     path[512];
    char     reason[256];   // sleep reason; "" uses the default text
    uint32_t mb;
    uint8_t  state;         // HOKKA_SHELL_TAB_*
    uint8_t  live;          // live connection: kept awake in the background
} HokkaShellTab;

// One command-flyout row; header rows have only a title.
typedef struct {
    uint8_t header;
    uint8_t icon;           // HOKKA_SHELL_ICON_*
    char    title[256];
    char    sub[256];
    char    kbd[32];
} HokkaShellRow;

// One context-menu entry; cmd < 0 is a separator.
typedef struct {
    int     cmd;            // HokkaPageMenuCmd
    uint8_t enabled;
    uint8_t icon;           // HOKKA_SHELL_ICON_*
    char    label[96];
    char    kbd[32];
} HokkaShellMenuItem;

// Everything the chrome document shows. All geometry is in DIPs.
typedef struct {
    float width, height;          // window client size
    float page_x, page_y;         // page viewport (card interior), as the shell places it
    float page_w, page_h;
    float caption_x, caption_w, caption_h;   // caption buttons the chrome draws
    uint8_t sidebar_visible;
    uint8_t maximized;
    uint8_t js_enabled;
    uint8_t overlay;              // HOKKA_SHELL_OVERLAY_*
    int8_t  theme_choice;         // -1 system, 0 light, 1 dark (settings pills)
    uint8_t dark;
    HokkaShellTheme colors;
    uint32_t page_bg;             // page canvas color; alpha 0 = colors.page
    int active_tab;
    int tab_count;
    HokkaShellTab tabs[HOKKA_SHELL_MAX_TABS];
    uint64_t used_bytes, budget_bytes;
    int recovered_tabs;
    uint64_t recovered_bytes;
    char command_text[768];       // typed into the command bar
    uint8_t command_selected_all; // highlight the whole command text (Ctrl+A, #157)
    int row_count;
    int row_selected;             // keyboard cursor among non-header rows
    HokkaShellRow rows[HOKKA_SHELL_MAX_ROWS];
    float menu_x, menu_y;         // context-menu anchor
    int menu_count;
    int menu_selected;
    HokkaShellMenuItem menu[HOKKA_SHELL_MAX_MENU];
    // Docked DevTools pane (#201): markup from host/devtools_html.c, drawn
    // above the page and below the flyouts. devtools_len 0 = closed.
    const char *devtools_html;
    size_t devtools_len;
    float devtools_x, devtools_y, devtools_w, devtools_h;
    float devtools_divider_x;     // hairline left of a side pane; < 0 = none
    // Room left of the Hokka mark for system controls drawn over the
    // titlebar (macOS traffic lights); 0 on Windows and Linux.
    float title_inset_x;
} HokkaShellView;

// Where the shell puts DevTools inside the window frame.
enum { HOKKA_SHELL_DEVTOOLS_CLOSED = 0, HOKKA_SHELL_DEVTOOLS_SIDE = 1, HOKKA_SHELL_DEVTOOLS_MAX = 2 };

// Writes the Windows 11 light or dark chrome palette (windows/hokka_theme.h)
// into `colors`, for shells without their own system theme lookup.
void hokka_chrome_shell_theme(int dark, HokkaShellTheme *colors);

// Places the page card and the docked DevTools pane in `view` from its
// width, height, sidebar_visible and overlay, with the geometry of
// windows/hokka_ui.cpp: 48 DIP titlebar, 272 DIP sidebar, 1 DIP card border,
// the memory-pressure InfoBar above the card. `devtools` is a
// HOKKA_SHELL_DEVTOOLS_* value; a side pane is `side_width` wide. Sets
// page_*, devtools_x/y/w/h and devtools_divider_x; leaves the markup alone.
void hokka_chrome_shell_place(HokkaShellView *view, int devtools, float side_width);

// Builds the chrome document for `view` and loads it into the chrome engine
// when the HTML differs from the loaded one. Returns 1 if it reloaded.
// Cost        O(view); a reload parses and lays out ~100 nodes.
int hokka_chrome_shell_show(const HokkaShellView *view);

// Forgets the loaded document, so the next show() reloads it.
void hokka_chrome_shell_reset(void);

// Loads a chrome document holding only DevTools `markup` (hokka_devtools_html)
// on a `w` x `h` DIP page of `bg_argb`, replacing the window frame; the
// devtools_html judge measures the pane alone with it. Paint it by selecting
// the chrome document (hokka_doc_select(1)) and painting its scene. Returns 1
// when it reloaded.
int hokka_chrome_shell_show_pane(const char *markup, size_t len, float w, float h, uint32_t bg_argb);

// First chrome Scene IR item of the floating layer (paints above the page).
uint32_t hokka_chrome_shell_over_first(void);

// Moves the chrome's hover to (x, y) in window DIPs, or clears it when x < 0.
// Re-styles for :hover and recomputes the layer split when needed. Returns 1
// when the chrome must be repainted.
int hokka_chrome_shell_hover(float x, float y);

// True if (x, y) in window DIPs is on a painted floating-layer item.
int hokka_chrome_shell_over_hit(float x, float y);

// The allowlisted command under (x, y) in window DIPs, NONE if there is none;
// `arg` gets its "name:arg" argument (-1 when it has none).
HokkaChromeCmd hokka_chrome_shell_command_at(float x, float y, int32_t *arg);

// Generated HTML of the last show(), for tests. Valid until the next show().
const char *hokka_chrome_shell_html(size_t *len);

#ifdef __cplusplus
}
#endif
