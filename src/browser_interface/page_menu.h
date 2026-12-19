// ============================================================================
// src/browser_interface/page_menu.h — The page's right-click menu, shared by every shell
// ============================================================================
//
// WHY
//   A right click must offer what other browsers offer, and the list must not
//   be written three times (Win32, AppKit, X11).
//
// WHAT
//   Builds the entry list from what is under the pointer, draws and hit-tests
//   it for shells without a native menu, names a "save as" file from a URL and
//   saves that URL to disk.
//
// WHERE
//   windows/ · macos/ · linux/ ──calls──▶ host/page_menu.c
//                                            └──calls──▶ host/net_broker.h
//
// INVARIANTS
//   - Strictly leaf C: never calls Goose [M:Y8]. Safe on a worker thread.
//   - A suggested file name never holds a path separator or a leading dot.
//   - A page that is not a local file can never save a file:// URL.
//
// MONOGRAPH   [M:Y8] [M:M2]
// ============================================================================

#pragma once

#include <stddef.h>
#include "developer_tools/ui.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    HOKKA_PM_SEPARATOR = 0,
    HOKKA_PM_BACK,
    HOKKA_PM_FORWARD,
    HOKKA_PM_RELOAD,
    HOKKA_PM_SAVE_PAGE,
    HOKKA_PM_SELECT_ALL,
    HOKKA_PM_VIEW_SOURCE,
    HOKKA_PM_COPY_PAGE_URL,
    HOKKA_PM_COPY,
    HOKKA_PM_SEARCH,
    HOKKA_PM_LINK_NEW_TAB,
    HOKKA_PM_LINK_SLEEPING_TAB,
    HOKKA_PM_LINK_SAVE,
    HOKKA_PM_LINK_COPY,
    HOKKA_PM_LINK_AGENT,
    HOKKA_PM_IMAGE_NEW_TAB,
    HOKKA_PM_IMAGE_SAVE,
    HOKKA_PM_IMAGE_COPY_URL,
    HOKKA_PM_INSPECT,
    HOKKA_PM_SHOW_IR,
} HokkaPageMenuCmd;

// What the pointer was on, and what the tab can do.
typedef struct {
    int has_link;
    int has_image;
    int has_selection;
    int can_back;
    int can_forward;
    const char *selection_text;   // UTF-8 preview for the search label; NULL = none
} HokkaPageContext;

typedef struct {
    int         cmd;       // HokkaPageMenuCmd; 0 is a separator
    const char *label;     // UTF-8, "" for a separator
    const char *shortcut;  // "" when there is none
    int         enabled;
} HokkaPageMenuItem;

#define HOKKA_PAGE_MENU_MAX 24
#define HOKKA_PAGE_MENU_W   300.0f

// Fills `out` with the entries for `ctx`; returns how many.
int hokka_page_menu_build(const HokkaPageContext *ctx, HokkaPageMenuItem *out, int cap);

// Height of the drawn menu.
float hokka_page_menu_height(const HokkaPageMenuItem *items, int count);

// Index of the enabled entry at (x, y) relative to the menu's corner, or -1.
int hokka_page_menu_hit(const HokkaPageMenuItem *items, int count, float x, float y);

// Draws the menu with its corner at (x, y), highlighting entry `hover`.
void hokka_page_menu_draw(const HokkaDevToolsPainter *painter, const HokkaPageMenuItem *items,
                          int count, float x, float y, int hover, int dark);

// A safe file name for saving `url`; `is_page` adds ".html" when it has no
// extension.
void hokka_page_save_name(const char *url, int is_page, char *out, size_t cap);

// Fetches `url` (found on `page_url`) and writes it to `dest_path`. Returns 1
// on success. Blocks: call it off the UI thread where the shell can.
int hokka_page_save(const char *page_url, const char *url, const char *dest_path);

#ifdef __cplusplus
}
#endif
