// ============================================================================
// host/page_pointer.c — Portable pointer/selection state machine for shells
// ============================================================================
//
// WHY
//   Centralizes drag-vs-click detection, hover restyle checks, and cursor
//   state transitions so native OS shells only translate OS events and apply
//   the returned cursor/relayout/redraw flags.
//
// WHAT
//   Implements hokka_page_pointer_{reset,down,move,up,leave} over hokka_core.h.
//
// WHERE
//   macos/main.m (or windows/ / linux/) ──calls──▶ host/page_pointer.c
//
// INVARIANTS
//   - Zero OS-specific headers; zero heap allocations.
//   - A 4px view-space drag threshold separates clicks from text selection.
//
// MONOGRAPH   [M:Y8] [M:0.5.2§9.2] [M:M2]
// ============================================================================

#include <stddef.h>

#include "hokka_core.h"
#include "page_pointer.h"

void hokka_page_pointer_reset(HokkaPagePointer *pt) {
    if (!pt) return;
    pt->dragging = 0;
    pt->moved = 0;
    pt->cursor = HOKKA_CURSOR_ARROW;
    pt->press_x = 0.0f;
    pt->press_y = 0.0f;
}

HokkaPointerResult hokka_page_pointer_down_click(HokkaPagePointer *pt,
                                                 float doc_x, float doc_y,
                                                 float view_x, float view_y,
                                                 uint32_t click_count) {
    HokkaPointerResult res = { pt ? pt->cursor : HOKKA_CURSOR_ARROW, 0, 0, 1 };
    if (!pt) return res;
    pt->dragging = (click_count <= 1) ? 1 : 0;
    pt->moved = click_count > 1;              // a double click selects, it never follows a link
    pt->press_x = view_x;
    pt->press_y = view_y;
    hokka_pointer_select_click(doc_x, doc_y, click_count);
    return res;
}

HokkaPointerResult hokka_page_pointer_down(HokkaPagePointer *pt,
                                           float doc_x, float doc_y,
                                           float view_x, float view_y) {
    return hokka_page_pointer_down_click(pt, doc_x, doc_y, view_x, view_y, 1);
}

HokkaPointerResult hokka_page_pointer_move(HokkaPagePointer *pt,
                                           float doc_x, float doc_y,
                                           float view_x, float view_y) {
    HokkaPointerResult res = { HOKKA_CURSOR_ARROW, 0, 0, 0 };
    if (!pt) return res;
    if (pt->dragging) {
        if (!pt->moved) {
            float dx = view_x - pt->press_x;
            float dy = view_y - pt->press_y;
            if (dx * dx + dy * dy >= 16.0f) pt->moved = 1;
        }
        if (pt->moved && hokka_pointer_extend_select(doc_x, doc_y)) {
            res.needs_redraw = 1;
        }
        res.cursor = pt->cursor;
        return res;
    }

    uint32_t c = hokka_pointer_move(doc_x, doc_y);
    res.cursor_changed = (c != pt->cursor) ? 1 : 0;
    pt->cursor = c;
    res.cursor = c;
    res.needs_layout = hokka_pointer_needs_layout() ? 1 : 0;
    res.needs_redraw = res.needs_layout;
    return res;
}

uint8_t hokka_page_pointer_up(HokkaPagePointer *pt) {
    if (!pt) return 0;
    uint8_t was_drag = pt->moved;
    pt->dragging = 0;
    pt->moved = 0;
    return was_drag;
}

HokkaPointerResult hokka_page_pointer_leave(HokkaPagePointer *pt) {
    HokkaPointerResult res = { HOKKA_CURSOR_ARROW, 0, 0, 0 };
    hokka_pointer_leave();
    if (pt) {
        res.cursor_changed = (pt->cursor != HOKKA_CURSOR_ARROW) ? 1 : 0;
        pt->cursor = HOKKA_CURSOR_ARROW;
    }
    res.needs_layout = hokka_pointer_needs_layout() ? 1 : 0;
    res.needs_redraw = res.needs_layout;
    return res;
}
