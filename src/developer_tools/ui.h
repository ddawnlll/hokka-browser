// ============================================================================
// src/developer_tools/ui.h — Portable native DevTools UI renderer & input engine
// ============================================================================
//
// WHY
//   Implements the complete DevTools.dc.html interface once in portable C11
//   over leaf drawing callbacks (HokkaDevToolsPainter), so Win32 Direct2D,
//   macOS CoreGraphics/Metal, and Linux share identical layout, Light/Dark
//   palettes, all 9 visual/text panels, Console dock, and Ortam popover [M:Y5].
//
// WHAT
//   - HokkaDevToolsPalette (exact Light & Dark palettes from devtools.py).
//   - HokkaDevToolsPainter (9 leaf draw/measure/clip callbacks).
//   - HokkaDevToolsUI state, render(), hit-testing, scroll, and keyboard input.
//   - Right-click menus and the input box for tree, files, assets and editor.
//
// WHERE
//   windows/hokka_ui.cpp, macos/ ──calls──▶ host/devtools_ui.c
//                                             └──reads──▶ host/devtools_core.h
//
// INVARIANTS
//   - Pure C11, ZERO OS headers (<windows.h>, <Cocoa/Cocoa.h>, <unistd.h> forbidden).
//   - Never invokes Goose directly [M:Y8]; returns HokkaDevToolsAction to host.
//   - Zero heap allocations during render frames (fixed hit-box table).
//
// MONOGRAPH   [M:Y5] [M:Y8] [M:0.5.2§10b]
// ============================================================================

#pragma once

#include <stddef.h>
#include <stdint.h>

#include "developer_tools/core.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    HOKKA_DT_WIN_SIDE   = 0, // Yan (right/side split)
    HOKKA_DT_WIN_WINDOW = 1, // Pencere (floating window)
    HOKKA_DT_WIN_MAX    = 2  // Tam ekran (maximized)
} HokkaDevToolsWindowMode;

typedef enum {
    HOKKA_DT_ACT_NONE = 0,
    HOKKA_DT_ACT_REDRAW,
    HOKKA_DT_ACT_COPY_AGENT,
    HOKKA_DT_ACT_COPY_TEXT,
    HOKKA_DT_ACT_RECLAIM_MEMORY,
    HOKKA_DT_ACT_EVAL_CONSOLE,
    HOKKA_DT_ACT_SET_WINDOW_MODE,
    HOKKA_DT_ACT_TOGGLE_DARK,
    HOKKA_DT_ACT_APPLY_ORTAM,
    HOKKA_DT_ACT_RUN_SCROLL_BENCH,
    HOKKA_DT_ACT_BLOCK_NET_REQ,
    HOKKA_DT_ACT_REPLAY_NET_REQ,
    HOKKA_DT_ACT_CLEAR_CONSOLE,
    HOKKA_DT_ACT_CLEAR_STORAGE,
    HOKKA_DT_ACT_CLOSE,
    HOKKA_DT_ACT_APPLY_EDITS,     // Kod Ctrl+S: build the edited document, save or override, reload
    HOKKA_DT_ACT_COPY_SELECTION,  // copy hokka_devtools_edit_selection(); int_arg 1 = cut (then on_paste "")
    HOKKA_DT_ACT_PASTE,           // read the clipboard and pass it to hokka_devtools_ui_on_paste()
    HOKKA_DT_ACT_CLEAR_OVERRIDES, // drop the net overrides, hokka_devtools_clear_overrides(), reload
    HOKKA_DT_ACT_FILE,            // hokka_devtools_host_file(cmd = int_arg, ui->file_kind/idx, text)
    HOKKA_DT_ACT_PICK_FILE,       // native open dialog, then the same call with the chosen path
    HOKKA_DT_ACT_SCROLL_PAGE      // scroll the page to document y = int_arg (leave full-screen DevTools first)
} HokkaDevToolsActionKind;

// What a HOKKA_DT_ACT_FILE / PICK_FILE does, and what it does it to.
enum {
    HOKKA_DT_FILE_EXPORT,    // save the target into the Downloads folder
    HOKKA_DT_FILE_NEW,       // text = file name: create it next to the page and link it
    HOKKA_DT_FILE_IMPORT,    // text = path: copy it next to the page and put it in the page
    HOKKA_DT_FILE_REPLACE,   // text = path: its content replaces the target's
    HOKKA_DT_FILE_DELETE     // move the target to the page folder's .hokka-trash
};
enum { HOKKA_DT_TARGET_NONE, HOKKA_DT_TARGET_SOURCE, HOKKA_DT_TARGET_ASSET };

enum { HOKKA_DT_PROMPT_CAP = 4096 };

// Action returned by input handlers for the native shell to execute.
typedef struct {
    HokkaDevToolsActionKind kind;
    int                     int_arg;
    char                    text[512];
} HokkaDevToolsAction;

// Exact Light & Dark ARGB color tokens matching devtools.py.
typedef struct {
    uint32_t desk;
    uint32_t pane;
    uint32_t side;
    uint32_t ink;
    uint32_t soft;
    uint32_t line;
    uint32_t taze;
    uint32_t on_taze;
    uint32_t card;
    uint32_t field;
    uint32_t row_on;
    uint32_t glass;
    uint32_t bad;
    uint32_t warn;
    uint32_t good;
    uint32_t err_bg;
    uint32_t warn_bg;
    uint32_t str;
    uint32_t num;
    uint32_t prop;
} HokkaDevToolsPalette;

// Leaf rendering callbacks supplied by the native platform shell (Direct2D / CoreGraphics).
typedef struct {
    void *ctx;
    void (*fill_rect)(void *ctx, float x, float y, float w, float h, uint32_t argb);
    void (*fill_rounded_rect)(void *ctx, float x, float y, float w, float h, float r, uint32_t argb);
    void (*stroke_rounded_rect)(void *ctx, float x, float y, float w, float h, float r, float stroke_w, uint32_t argb);
    void (*draw_line)(void *ctx, float x1, float y1, float x2, float y2, float stroke_w, uint32_t argb);
    void (*draw_text)(void *ctx, float x, float y, float w, float h,
                      const char *utf8, size_t len, float size, int weight,
                      int mono, uint32_t argb);
    float (*measure_text)(void *ctx, const char *utf8, size_t len, float size, int weight, int mono);
    void (*push_clip)(void *ctx, float x, float y, float w, float h);
    void (*pop_clip)(void *ctx);
    void (*draw_icon)(void *ctx, HokkaDevToolsPanel icon_id, float x, float y, float size, uint32_t argb);
} HokkaDevToolsPainter;

enum {
    HOKKA_DT_UI_MAX_HITS = 384,
    HOKKA_DT_UI_MAX_FOLD = 8192
};

// Internal hit-target recorded during render so clicks and hovers match exact layout.
typedef struct {
    float x, y, w, h;
    int   kind;
    int   arg;
    char  ref[64];
} HokkaDtUiHitBox;

// Interactive UI state for one DevTools window/panel instance.
typedef struct {
    HokkaDevToolsPanel      panel;
    HokkaDevToolsWindowMode window_mode;
    int                     text_mode;     // 0=Görsel, 1=Metin
    int                     dock_open;     // bottom Console dock drawer
    int                     dock_tab;      // 0=Konsol, 1=Sorunlar, 2=Ağ
    int                     ortam_open;    // floating Ortam popover
    int                     dark;          // current resolved dark flag
    int                     query_focused;
    int                     repl_focused;
    char                    repl_input[256];
    float                   scroll_left;
    float                   scroll_right;
    float                   scroll_dock;
    float                   mouse_x;
    float                   mouse_y;
    int                     hover_idx;
    float                   last_w;
    float                   last_h;
    float                   split_x;       // list | detail boundary of the last frame (wheel target)
    float                   origin_x;      // x of the region being drawn (activity bar offset); render-only
    int                     code_focused;  // Kod editor has the keyboard
    int                     ws_hidden;     // Gezgin explorer hidden (Ctrl+B / its activity button)
    int                     ws_folded;     // folded explorer sections, one bit each
    HokkaDevToolsPanel      ws_last;       // workspace panel (Sayfa/Kod/Depo) to return to
    float                   code_text_x;   // Kod code geometry of the last frame (window coords),
    float                   code_view_y;   //   used to turn clicks into caret positions and to
    float                   code_view_h;   //   keep the caret in view
    float                   code_lh;
    float                   code_cw;       // width of one mono character
    float                   code_max;      // largest wheel scroll of the code view
    int                     code_drag;     // press being dragged: 1 selecting, 2 word/line, 3 tree edge,
                                           //   4 detail column, 5 dock, 6 side panel, 7 Sahne list
    float                   drag_from;     // pointer coordinate and size when a resize began
    float                   drag_size;
    float                   det_user_w[HOKKA_DT_PANEL_COUNT];  // dragged sizes (0 = automatic)
    float                   det_cur_w;     // detail column of the last frame (0 = none)
    float                   dock_user_h;
    float                   dock_cur_h;
    float                   sahne_user_w;
    float                   sahne_cur_w;
    float                   side_user_w;   // width of the whole side panel
    float                   side_w;        //   as last returned by side_width()
    int                     pick_mode;     // the next page click selects an element
    int                     pick_node;     // element under the pointer while picking (-1 = none)
    float                   hl_box[4];     // highlight last handed to the painter
    float                   scroll_x;      // horizontal scroll of the code view, its limit and width
    float                   code_max_x;
    float                   code_view_w;
    int                     code_src;      // source the horizontal scroll belongs to
    int                     caret_off;     // blink phase (on_blink)
    int                     find_open;     // Ctrl+F bar; find_replace adds the second row
    int                     find_replace;
    int                     find_field;    // typing goes to: 0 find, 1 replace, -1 the editor
    char                    find_text[96];
    char                    sub_text[96];  // replacement
    float                   ws_user_w;     // Gezgin width set by dragging its edge (0 = automatic)
    float                   scroll_ws;     // Gezgin tree scroll, its limit, and its window geometry
    float                   ws_max;
    float                   ws_right;      // 0 while the tree is not drawn
    float                   ws_top;
    float                   ws_bottom;
    int                     menu_target;   // open right-click menu (0 = none), its row and place
    int                     menu_arg;
    float                   menu_x;
    float                   menu_y;
    int                     menu_confirm;  // "Sil" was clicked once
    int                     prompt_op;     // open one-line input box (0 = none)
    int                     prompt_arg;
    char                    prompt_text[HOKKA_DT_PROMPT_CAP];
    int                     pin_node;      // element kept highlighted by "Konumunu göster" (-1)
    int                     file_kind;     // HOKKA_DT_TARGET_* of the last file action
    int                     file_idx;
    int                     native_picker; // host has an open-file dialog (else the path is typed)
    HokkaDtUiHitBox         hits[HOKKA_DT_UI_MAX_HITS];
    uint32_t                hit_count;
    // Folded element rows in the Sayfa tree, one bit per dom_nodes index
    // (first HOKKA_DT_UI_MAX_FOLD nodes). Cleared when the DOM snapshot's
    // node count changes, since indices then name other nodes.
    uint8_t                 dom_folded[HOKKA_DT_UI_MAX_FOLD / 8];
    uint32_t                dom_fold_count;
} HokkaDevToolsUI;

// Key modifier flags for hokka_devtools_ui_on_key().
enum {
    HOKKA_DT_MOD_SHIFT = 1 << 0,
    HOKKA_DT_MOD_CTRL  = 1 << 1,
    HOKKA_DT_MOD_ALT   = 1 << 2,
    HOKKA_DT_MOD_META  = 1 << 3
};

// Portable virtual key codes for hokka_devtools_ui_on_key().
enum {
    HOKKA_DT_KEY_ESCAPE    = 27,
    HOKKA_DT_KEY_RETURN    = 13,
    HOKKA_DT_KEY_BACKSPACE = 8,
    HOKKA_DT_KEY_TAB       = 9,
    HOKKA_DT_KEY_PGUP      = 0x21,
    HOKKA_DT_KEY_PGDN      = 0x22,
    HOKKA_DT_KEY_END       = 0x23,
    HOKKA_DT_KEY_HOME      = 0x24,
    HOKKA_DT_KEY_LEFT      = 0x25,
    HOKKA_DT_KEY_UP        = 0x26,
    HOKKA_DT_KEY_RIGHT     = 0x27,
    HOKKA_DT_KEY_DOWN      = 0x28,
    HOKKA_DT_KEY_DELETE    = 0x2E
};

// Returns the exact Light or Dark palette matching devtools.py.
HokkaDevToolsPalette hokka_devtools_palette(int dark);

// The 16x16 SVG path data of panel icon `id` (viewBox 0 0 16 16), drawn as a
// 1.3-wide round stroke; "" for an unknown id.
const char *hokka_devtools_icon_path(HokkaDevToolsPanel id);

// Initializes UI state to defaults (Sayfa, Görsel, Yan mode).
void hokka_devtools_ui_init(HokkaDevToolsUI *ui);

// Renders the complete DevTools UI into [0, width] x [0, height].
void hokka_devtools_ui_render(HokkaDevToolsUI *ui, const HokkaDevTools *dt,
                              const HokkaDevToolsPainter *painter,
                              float width, float height, int dark);

// Handles left click at (x, y); mutates UI/dt selection & returns host action.
HokkaDevToolsAction hokka_devtools_ui_on_click(HokkaDevToolsUI *ui, HokkaDevTools *dt,
                                               float x, float y);

// Left button went down at (x, y). Returns 1 when it landed in the Kod editor
// and started a selection (`clicks` 2 = word, 3 = line; Shift extends), then
// the host redraws and calls on_drag while the button stays down. A host that
// calls on_click on release may still do so: it only ends the selection.
int hokka_devtools_ui_on_press(HokkaDevToolsUI *ui, HokkaDevTools *dt,
                               float x, float y, int mods, int clicks);

// Pointer moved with the button held after on_press returned 1; extends the
// selection and scrolls to follow. Returns 1 if redraw is needed.
int hokka_devtools_ui_on_drag(HokkaDevToolsUI *ui, HokkaDevTools *dt, float x, float y);

// Horizontal scroll over the code view (trackpad, tilt wheel, Shift+wheel);
// positive `delta_x` moves right. Returns 1 if scroll changed.
int hokka_devtools_ui_on_hwheel(HokkaDevToolsUI *ui, float x, float y, float delta_x);

// Call about twice a second: blinks the editor caret. Returns 1 if redraw is needed.
int hokka_devtools_ui_on_blink(HokkaDevToolsUI *ui);

// Tracks hover state; returns 1 if redraw is needed, 0 otherwise.
int hokka_devtools_ui_on_mouse_move(HokkaDevToolsUI *ui, float x, float y);

// Scrolls the pane under (x, y); returns 1 if scroll changed, 0 otherwise.
int hokka_devtools_ui_on_wheel(HokkaDevToolsUI *ui, float x, float y, float delta_y);

// Handles navigation/editing keys (Esc, Enter, Backspace, Ctrl/Cmd+K or
// Ctrl+Shift+P, Ctrl+1..9, Ctrl+J / Ctrl+` for the bottom panel). With the
// Kod editor focused: arrows, Home/End, PgUp/PgDn (Shift selects), Delete,
// Tab / Shift+Tab (indent), Enter (keeps indent), Ctrl+Z/Y/A/C/X/V, Ctrl+F
// find, Ctrl+H replace; Ctrl+S applies edits.
HokkaDevToolsAction hokka_devtools_ui_on_key(HokkaDevToolsUI *ui, HokkaDevTools *dt,
                                             int key_code, int mods);

// Inserts clipboard text at the Kod editor caret (replacing the selection;
// empty text just deletes it, which is how the host finishes a cut).
void hokka_devtools_ui_on_paste(HokkaDevToolsUI *ui, HokkaDevTools *dt, const char *utf8, size_t len);
// Appends a typed UTF-32 codepoint into the focused query, REPL or Kod editor.
HokkaDevToolsAction hokka_devtools_ui_on_char(HokkaDevToolsUI *ui, HokkaDevTools *dt,
                                              uint32_t codepoint);

// Right button went down at (x, y): opens the context menu for what is there.
HokkaDevToolsAction hokka_devtools_ui_on_context(HokkaDevToolsUI *ui, HokkaDevTools *dt, float x, float y);

// Width of the side-docked panel in a window `window_w` wide; follows the
// user's drag of its left edge. Hosts lay the page out beside it.
float hokka_devtools_ui_side_width(HokkaDevToolsUI *ui, float window_w);

// Mouse pointer the panel wants after the last on_mouse_move().
enum { HOKKA_DT_CURSOR_ARROW = 0, HOKKA_DT_CURSOR_COL = 1, HOKKA_DT_CURSOR_ROW = 2, HOKKA_DT_CURSOR_TEXT = 3 };
int hokka_devtools_ui_cursor(const HokkaDevToolsUI *ui);

// Element picker. While ui->pick_mode is set the host sends page moves and
// clicks here (document coordinates) instead of selecting text.
int hokka_devtools_ui_pick_move(HokkaDevToolsUI *ui, HokkaDevTools *dt, float doc_x, float doc_y);
HokkaDevToolsAction hokka_devtools_ui_pick_click(HokkaDevToolsUI *ui, HokkaDevTools *dt,
                                                 float doc_x, float doc_y);

// "Sayfa kaynağını görüntüle": opens the document's HTML in the code editor.
// Returns 0 when there is no source (open the panel first).
int hokka_devtools_ui_view_source(HokkaDevToolsUI *ui, HokkaDevTools *dt);

// "Öğeyi incele": shows the element at a page point in the tree. Open the
// panel (and refresh its data) first.
void hokka_devtools_ui_inspect(HokkaDevToolsUI *ui, HokkaDevTools *dt, float doc_x, float doc_y);

// Highlights on the page what the pointer is on (tree row, HTML source line or
// picked element). Call after input; returns 1 if the page needs a repaint.
int hokka_devtools_ui_sync_highlight(HokkaDevToolsUI *ui, const HokkaDevTools *dt, int open);

#ifdef __cplusplus
}
#endif
