// ============================================================================
// host/page_pointer.h — Portable pointer/selection state machine for shells
// ============================================================================
//
// WHY
//   Drag-threshold detection, click-vs-drag suppression for links, hover
//   restyle checks, and cursor state are identical across macOS, Windows, and
//   Linux shells. Keeping this state machine in host/ prevents duplicating it
//   per OS while leaving native event/cursor/clipboard APIs in each shell.
//
// WHAT
//   Declares HokkaPagePointer, HokkaPointerResult, and 5 leaf C helpers
//   wrapping core/pointer.goose exports.
//
// WHERE
//   macos/main.m (or windows/ / linux/) ──calls──▶ host/page_pointer.c
//                                                     └──calls──▶ hokka_core.h
//
// INVARIANTS
//   - Zero OS-specific headers; zero heap allocations.
//   - View coordinates are only used for the 4px squared drag threshold;
//     document coordinates are passed straight to core/pointer.goose.
//
// MONOGRAPH   [M:Y8] [M:0.5.2§9.2] [M:M2]
// ============================================================================

#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Cursor kinds returned by core/pointer.goose.
#define HOKKA_CURSOR_ARROW   0u
#define HOKKA_CURSOR_POINTER 1u
#define HOKKA_CURSOR_TEXT    2u

typedef struct {
    uint8_t dragging;
    uint8_t moved;
    uint32_t cursor;
    float press_x;
    float press_y;
} HokkaPagePointer;

typedef struct {
    uint32_t cursor;
    uint8_t cursor_changed;
    uint8_t needs_layout;
    uint8_t needs_redraw;
} HokkaPointerResult;

// Resets drag/cursor state (e.g. on page load or tab switch).
void hokka_page_pointer_reset(HokkaPagePointer *pt);

// Handles primary button press at document (doc_x, doc_y) and view (view_x, view_y)
// with `click_count` (1=caret, 2=word, 3+=whole line/section).
HokkaPointerResult hokka_page_pointer_down_click(HokkaPagePointer *pt,
                                                 float doc_x, float doc_y,
                                                 float view_x, float view_y,
                                                 uint32_t click_count);

// Handles single-click primary button press at document (doc_x, doc_y) and view (view_x, view_y).
HokkaPointerResult hokka_page_pointer_down(HokkaPagePointer *pt,
                                           float doc_x, float doc_y,
                                           float view_x, float view_y);

// Handles pointer move or drag at document (doc_x, doc_y) and view (view_x, view_y).
HokkaPointerResult hokka_page_pointer_move(HokkaPagePointer *pt,
                                           float doc_x, float doc_y,
                                           float view_x, float view_y);

// Handles primary button release; returns 1 if it ended a drag or a multi-click
// selection (the host must not follow a link then), else 0.
uint8_t hokka_page_pointer_up(HokkaPagePointer *pt);

// Handles pointer leaving the page viewport.
HokkaPointerResult hokka_page_pointer_leave(HokkaPagePointer *pt);

// Fires a trusted JS click on the element owning document point (doc_x,
// doc_y) in the page document, after focusing any editable control there
// (hokka_input_at). Powerless when JS is off: returns 0 and touches nothing.
// Returns 1 when a click event was dispatched (caller must relayout+redraw).
uint8_t hokka_page_click_js(float doc_x, float doc_y, float viewport_w);

// Forwards one key (8=Backspace, 13/28=Enter, uni=code point) to the
// core-focused page control. Returns 1 when consumed; *submit_url (when
// non-NULL) receives the form GET URL (possibly empty) after Enter.
uint8_t hokka_page_form_key(uint32_t code, uint32_t uni,
                            const uint8_t **submit_url, int64_t *submit_len);

#ifdef __cplusplus
}
#endif
