// ============================================================================
// host/devtools_ui.h — Portable native DevTools UI renderer & input engine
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

#include "devtools_core.h"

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
    HOKKA_DT_ACT_CLOSE
} HokkaDevToolsActionKind;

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
    HOKKA_DT_UI_MAX_HITS = 256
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
    HokkaDtUiHitBox         hits[HOKKA_DT_UI_MAX_HITS];
    uint32_t                hit_count;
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
    HOKKA_DT_KEY_UP        = 0x26,
    HOKKA_DT_KEY_DOWN      = 0x28
};

// Returns the exact Light or Dark palette matching devtools.py.
HokkaDevToolsPalette hokka_devtools_palette(int dark);

// Initializes UI state to defaults (Sayfa, Görsel, Yan mode).
void hokka_devtools_ui_init(HokkaDevToolsUI *ui);

// Renders the complete DevTools UI into [0, width] x [0, height].
void hokka_devtools_ui_render(HokkaDevToolsUI *ui, const HokkaDevTools *dt,
                              const HokkaDevToolsPainter *painter,
                              float width, float height, int dark);

// Handles left click at (x, y); mutates UI/dt selection & returns host action.
HokkaDevToolsAction hokka_devtools_ui_on_click(HokkaDevToolsUI *ui, HokkaDevTools *dt,
                                               float x, float y);

// Tracks hover state; returns 1 if redraw is needed, 0 otherwise.
int hokka_devtools_ui_on_mouse_move(HokkaDevToolsUI *ui, float x, float y);

// Scrolls the pane under (x, y); returns 1 if scroll changed, 0 otherwise.
int hokka_devtools_ui_on_wheel(HokkaDevToolsUI *ui, float x, float y, float delta_y);

// Handles navigation/editing keys (Esc, Enter, Backspace, Ctrl/Cmd+K, Ctrl+1..9).
HokkaDevToolsAction hokka_devtools_ui_on_key(HokkaDevToolsUI *ui, HokkaDevTools *dt,
                                             int key_code, int mods);

// Appends a typed UTF-32 codepoint into the focused query or REPL field.
HokkaDevToolsAction hokka_devtools_ui_on_char(HokkaDevToolsUI *ui, HokkaDevTools *dt,
                                              uint32_t codepoint);

#ifdef __cplusplus
}
#endif
