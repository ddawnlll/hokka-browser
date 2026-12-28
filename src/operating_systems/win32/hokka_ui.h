// ============================================================================
// src/operating_systems/win32/hokka_ui.h — Windows 11 Mica/Acrylic UI chrome API (Win32 shell)
// ============================================================================
//
// WHY
//   The Hokka UI chrome document (host/chrome_shell.c) draws the window
//   (#148). The Win32 shell still needs the Windows-only chrome logic that is
//   not drawing: Mica, frame hit-testing, page and DevTools layout, the
//   command palette's rows and keys, and Narrator cues.
//
// WHAT
//   - HokkaUiState: what the chrome shows (tabs, memory, overlay, theme);
//     the shell copies it into the chrome document's view.
//   - HokkaUiAction: what a chrome command or key means; the shell executes it.
//   - Lifecycle, resize, layout, hit-test, keys, palette rows, announcements.
//
// WHERE
//   windows main shell ──calls──▶ windows/hokka_ui.cpp (this API)
//                                  │ reads windows/hokka_theme.h tokens
//   The shell draws the chrome document over the whole client area and the
//   page inside its page rect; hokka_win_ui_devtools_rect() places DevTools.
//
// INVARIANTS
//   - All calls run on the main / goose_init thread [M:EXPORT_CONTRACT].
//   - Leaf C++: no callback ever re-enters Goose [M:Y8].
//   - Input coordinates are PHYSICAL client pixels; canvas_rect is PHYSICAL.
//     All internal layout is logical (DIP), scaled by dpi_scale.
//
// MONOGRAPH   [M:I1] [M:I9] [M:M1c]
// ============================================================================

#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <windows.h>
#include <d2d1.h>
#include <dwrite.h>
#include "developer_tools/core.h"
#include "developer_tools/ui.h"
#include "browser_interface/page_menu.h"

struct HokkaDevToolsWin;

// Which overlay (if any) is open above the page.
enum HokkaOverlayKind {
    HOKKA_OVERLAY_NONE     = 0,
    HOKKA_OVERLAY_COMMAND  = 1,
    HOKKA_OVERLAY_MEMORY   = 2,
    HOKKA_OVERLAY_CONTEXT  = 3,
    HOKKA_OVERLAY_PRESSURE = 4,
    HOKKA_OVERLAY_SETTINGS = 5,
};

// Tab residency states shown in the sidebar and memory panel.
enum { HOKKA_TAB_AWAKE = 0, HOKKA_TAB_ASLEEP = 1, HOKKA_TAB_ONDISK = 2 };

#define HOKKA_UI_MAX_TABS 32

// One tab as the chrome shows it. `reason` may be empty (defaults are used).
struct HokkaUiTabInfo {
    wchar_t  title[128];
    wchar_t  host[128];
    wchar_t  path[256];
    wchar_t  reason[128];   // sleep reason, e.g. "Uyutuldu · 10 dakikadır bakılmadı"
    uint32_t mb;            // resident memory in MB (0 when on disk)
    uint8_t  state;         // HOKKA_TAB_AWAKE / ASLEEP / ONDISK
    bool     live;          // live connection: kept awake in background
};

// Full chrome state, owned by the shell. The UI only mutates `overlay`,
// `command_text` and `command_all_selected` (from on_key / on_char);
// everything else is read-only input.
struct HokkaUiState {
    HokkaOverlayKind overlay;
    int      theme;             // -1 follow system, 0 light, 1 dark
    bool     sidebar_visible;
    bool     maximized;
    bool     js_enabled;
    int      active_tab;
    int      tab_count;
    HokkaUiTabInfo tabs[HOKKA_UI_MAX_TABS];
    uint64_t used_bytes;        // process memory for the chip / memory panel
    uint64_t budget_bytes;      // memory budget (0 -> 1024 MB)
    int      recovered_tabs;    // for the pressure InfoBar summary
    uint64_t recovered_bytes;
    wchar_t  command_text[256]; // typed into the command bar while COMMAND
    bool     command_all_selected; // Ctrl+A selected the command text (#157)
    int      context_x;         // context menu anchor, PHYSICAL client px
    int      context_y;
    HokkaPageMenuItem ctx_items[HOKKA_PAGE_MENU_MAX];  // from hokka_page_menu_build
    int      ctx_count;
    uint32_t page_bg_argb;      // page canvas color (ARGB); alpha 0 -> theme page color.
                                // Fills the card edge and the page holes so they match the page.
    bool     devtools_open;     // true when native DevTools is visible
    int      devtools_mode;     // HokkaDevToolsWindowMode (0=Yan, 1=Pencere, 2=Tam ekran)
};

// What the shell should do after an input event.
enum HokkaUiActionKind {
    HOKKA_UI_ACTION_NONE = 0,
    HOKKA_UI_ACTION_SELECT_TAB,        // tab_index
    HOKKA_UI_ACTION_NEW_TAB,
    HOKKA_UI_ACTION_SETTINGS_TOGGLE,
    HOKKA_UI_ACTION_MINIMIZE,
    HOKKA_UI_ACTION_MAXIMIZE,
    HOKKA_UI_ACTION_CLOSE_WINDOW,
    HOKKA_UI_ACTION_COMMAND_TOGGLE,
    HOKKA_UI_ACTION_MEMORY_TOGGLE,
    HOKKA_UI_ACTION_OVERLAY_CLOSE,
    HOKKA_UI_ACTION_NAVIGATE,          // text = URL
    HOKKA_UI_ACTION_SEARCH,            // text = query (DuckDuckGo)
    HOKKA_UI_ACTION_WAKE_TAB,          // tab_index (sleeping match in command)
    HOKKA_UI_ACTION_SLEEP_BACKGROUND,
    HOKKA_UI_ACTION_AGENT_OPEN,
    HOKKA_UI_ACTION_JS_TOGGLE,
    HOKKA_UI_ACTION_PAGE_MENU,         // value = HokkaPageMenuCmd
    HOKKA_UI_ACTION_THEME_SET,         // value = -1 / 0 / 1
    HOKKA_UI_ACTION_SHOW_IR,
    HOKKA_UI_ACTION_DEVTOOLS_TOGGLE,
    HOKKA_UI_ACTION_LANGUAGE_CYCLE,  // cycle UI language en -> tr -> de (#238)
    HOKKA_UI_ACTION_CONSUMED,        // handled; no shell action needed (#157)
};

struct HokkaUiAction {
    HokkaUiActionKind kind;
    int     tab_index;   // -1 when not tab-related
    int     value;       // THEME_SET appearance override
    wchar_t text[512];   // URL / query for NAVIGATE / SEARCH
};

struct HokkaWinUi;

// Icons of command rows and menu entries; same order as host/chrome_shell.h
// HOKKA_SHELL_ICON_*, so the Hokka UI shell shows what this chrome shows (#148).
enum HokkaUiIcon {
    HOKKA_UI_ICON_NONE = 0, HOKKA_UI_ICON_TAB, HOKKA_UI_ICON_LINK, HOKKA_UI_ICON_SEARCH,
    HOKKA_UI_ICON_MOON, HOKKA_UI_ICON_AGENT, HOKKA_UI_ICON_CODE, HOKKA_UI_ICON_OPEN,
    HOKKA_UI_ICON_COPY, HOKKA_UI_ICON_TREE, HOKKA_UI_ICON_SHARE,
};

// One command-flyout row as this chrome lists it (#148).
struct HokkaUiCommandRow {
    bool    header;
    int     icon;          // HokkaUiIcon
    wchar_t title[256];
    wchar_t sub[256];
    wchar_t kbd[32];
};

// Creates the chrome state for `hwnd` (physical size, dpi_scale maps DIP -> px).
// Enables DWM Mica (full-client sheet of glass) when the OS supports it.
// Returns NULL on failure.
HokkaWinUi *hokka_win_ui_create(HWND hwnd, uint32_t width, uint32_t height, float dpi_scale);

// Releases the Direct2D / DirectWrite / UIA objects.
void hokka_win_ui_destroy(HokkaWinUi *ui);

// Records the new physical client size and DPI for layout and hit tests.
void hokka_win_ui_resize(HokkaWinUi *ui, uint32_t width, uint32_t height, float dpi_scale);

// Outputs the page card interior in PHYSICAL pixels; its width is the page
// layout viewport. The chrome document draws the card around it.
void hokka_win_ui_canvas_rect(const HokkaWinUi *ui, const HokkaUiState *st, RECT *out);

// WM_NCHITTEST handler: HTCLIENT on the memory chip and all chrome; HTCAPTION
// on empty titlebar; resize borders when not maximized. On a live window the
// caption buttons are Windows' own: the shell must run DwmDefWindowProc first.
LRESULT hokka_win_ui_nchittest(HokkaWinUi *ui, const HokkaUiState *st, int x, int y);

// Key input (WM_KEYDOWN). May mutate st->overlay / st->command_text /
// st->command_all_selected. Handles Ctrl+L, Esc, command-bar editing,
// clipboard shortcuts (Ctrl+C/V/X/A) and menu shortcuts. `ctrl` must be
// false for AltGr chords, which arrive as Ctrl+Alt on Windows (#157).
HokkaUiAction hokka_win_ui_on_key(HokkaWinUi *ui, HokkaUiState *st, WPARAM vk, bool ctrl, bool shift);

// Character input (WM_CHAR) while the command overlay is open.
HokkaUiAction hokka_win_ui_on_char(HokkaWinUi *ui, HokkaUiState *st, wchar_t ch);

// Lists the command-palette rows for `st` into
// `out`; `selected` gets the keyboard cursor among non-header rows. Returns
// the count. The chrome document draws them (#148).
int hokka_win_ui_command_rows(const HokkaWinUi *ui, const HokkaUiState *st,
                              HokkaUiCommandRow *out, int cap, int *selected);

// The action of command row `index` (as listed by hokka_win_ui_command_rows).
HokkaUiAction hokka_win_ui_command_row_action(const HokkaUiState *st, int index);

// Keyboard cursor of the open context menu (-1 when none).
int hokka_win_ui_menu_selected(const HokkaWinUi *ui);

// Icon (HokkaUiIcon) of page-menu command `cmd`.
int hokka_win_ui_menu_icon(int cmd);

// Raises a Narrator notification (UiaRaiseNotificationEvent). Best effort:
// silently does nothing when UI Automation is unavailable [SPEC.md · Geri bildirim].
void hokka_win_ui_announce(HokkaWinUi *ui, const wchar_t *message);

// Binds the shell's HokkaDevTools + HokkaDevToolsUI so the pane layout follows
// the user's side-panel width. Caller retains ownership of `dt` and `dt_ui`.
void hokka_win_ui_set_devtools(HokkaWinUi *ui, HokkaDevTools *dt, HokkaDevToolsUI *dt_ui);

// Outputs the PHYSICAL client rect of the docked/maximized DevTools pane inside
// the main window. Returns false when DevTools is closed or in detached Pencere mode.
bool hokka_win_ui_devtools_rect(const HokkaWinUi *ui, const HokkaUiState *st, RECT *out);

// Returns the shared Direct2D/DirectWrite factories and DevTools painter owned
// by `ui`, for use by a detached Pencere DevTools window.
void hokka_win_ui_get_devtools_ctx(HokkaWinUi *ui, ID2D1Factory **out_d2d,
                                   IDWriteFactory **out_dw, HokkaDevToolsWin **out_painter);
