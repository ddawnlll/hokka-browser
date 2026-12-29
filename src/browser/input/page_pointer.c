// ============================================================================
// src/browser/input/page_pointer.c — Portable pointer/selection state machine for shells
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
#include <stdio.h>
#include <string.h>

#include "hokka_core.h"
#include "services/javascript/js_abi.h"
#include "browser/input/page_pointer.h"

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

uint8_t hokka_page_click_js(float doc_x, float doc_y, float viewport_w) {
    if (!hokka_js_ready()) return 0;
    (void)hokka_input_at(doc_x, doc_y);   // editable focus wins; miss clears it
    uint64_t handle = hokka_hit_test_owner(doc_x, doc_y);
    if (!handle) return 0;
    char expr[192];
    int written = snprintf(expr, sizeof(expr),
        "(function(){var t=__hokka_ref_node(%llu);if(!t)return 0;"
        "t.dispatchEvent(new MouseEvent('click',{bubbles:true,cancelable:true}));return 1;})()",
        (unsigned long long)(handle & 0xFFFFFFFFull));
    if (written < 0 || (size_t)written >= sizeof(expr)) return 0;
    char out[64];
    int is_error = 0;
    if (hokka_js_click_eval(expr, (size_t)written, viewport_w, out, sizeof(out), &is_error) != 0) return 0;
    return (!is_error && out[0] == '1') ? 1 : 0;
}

// Key codes shared with core/form.goose (hokka_input_key).
#define HOKKA_FORM_KEY_BACKSPACE 8u
#define HOKKA_FORM_KEY_DELETE    127u
#define HOKKA_FORM_KEY_ENTER     13u
#define HOKKA_FORM_KEY_LEFT      256u
#define HOKKA_FORM_KEY_RIGHT     257u
#define HOKKA_FORM_KEY_UP        258u
#define HOKKA_FORM_KEY_DOWN      259u
#define HOKKA_FORM_KEY_HOME      260u
#define HOKKA_FORM_KEY_END       261u

uint8_t hokka_page_form_key(uint32_t code, uint32_t uni,
                            const uint8_t **submit_url, int64_t *submit_len) {
    // Text-like focus owns text keys; range focus owns arrow/Home/End steps.
    // A focused button/select/link consumes nothing here (Tab/Space/Enter
    // activation is handled by hokka_page_focus_tab/_activate in the shell).
    int text_focused = hokka_input_focused() != 0;
    uint64_t focus_handle = hokka_input_focus_handle();
    if (!text_focused && focus_handle == 0) return 0;
    if (!text_focused) {
        // Range (or other non-text focusable): only stepping keys forward.
        if (code != HOKKA_FORM_KEY_LEFT && code != HOKKA_FORM_KEY_RIGHT &&
            code != HOKKA_FORM_KEY_UP && code != HOKKA_FORM_KEY_DOWN &&
            code != HOKKA_FORM_KEY_HOME && code != HOKKA_FORM_KEY_END) return 0;
    }
    char before[64];
    before[0] = '\0';
    int have_before = 0;
    if (hokka_js_ready()) {
        // Snapshot the value so `input`/`change` fire only on real changes.
        // hokka_input_value is empty for range controls; read via JS instead
        // when the core reports no text value but a focus handle exists.
        int64_t vlen = 0;
        const uint8_t *v = hokka_input_value(&vlen);
        if (v && vlen > 0 && vlen < (int64_t)sizeof(before) - 1) {
            memcpy(before, v, (size_t)vlen);
            before[vlen] = '\0';
            have_before = 1;
        } else if (v && vlen == 0) {
            before[0] = '\0';
            have_before = 1;
        }
        if (have_before && text_focused) {
            /* text snapshot taken above */
        } else if (focus_handle != 0) {
            char expr[256];
            int written = snprintf(expr, sizeof(expr),
                "(function(){var t=__hokka_ref_node(%llu);return t?String(t.value||''):'';})()",
                (unsigned long long)(focus_handle & 0xFFFFFFFFull));
            if (written > 0 && (size_t)written < sizeof(expr)) {
                char out2[64];
                int is_error2 = 0;
                if (hokka_js_click_eval(expr, (size_t)written, 900.0f, out2, sizeof(out2), &is_error2) == 0 && !is_error2) {
                    snprintf(before, sizeof(before), "%s", out2);
                    have_before = 1;
                }
            }
        }
    }
    int64_t len = 0;
    const uint8_t *url = hokka_input_key(code, uni, &len);
    if (submit_url) *submit_url = url;
    if (submit_len) *submit_len = len;
    if (hokka_js_ready() && focus_handle != 0 && have_before) {
        // Re-read the value; fire `input` then `change` when it changed
        // (browsers fire input per edit and change on commit; firing both
        // here keeps range listeners that use either working, #255).
        char after[64];
        after[0] = '\0';
        int have_after = 0;
        if (text_focused) {
            int64_t alen = 0;
            const uint8_t *av = hokka_input_value(&alen);
            if (av && alen >= 0 && alen < (int64_t)sizeof(after)) {
                memcpy(after, av, (size_t)alen);
                after[alen] = '\0';
                have_after = 1;
            }
        }
        if (!have_after) {
            char expr[256];
            int written = snprintf(expr, sizeof(expr),
                "(function(){var t=__hokka_ref_node(%llu);return t?String(t.value||''):'';})()",
                (unsigned long long)(focus_handle & 0xFFFFFFFFull));
            if (written > 0 && (size_t)written < sizeof(expr)) {
                char out2[64];
                int is_error2 = 0;
                if (hokka_js_click_eval(expr, (size_t)written, 900.0f, out2, sizeof(out2), &is_error2) == 0 && !is_error2) {
                    snprintf(after, sizeof(after), "%s", out2);
                    have_after = 1;
                }
            }
        }
        if (have_after && strcmp(before, after) != 0) {
            const char *types[2] = { "input", "change" };
            for (int ti = 0; ti < 2; ti++) {
                char expr[320];
                int written = snprintf(expr, sizeof(expr),
                    "(function(){var t=__hokka_ref_node(%llu);if(!t)return 0;"
                    "t.dispatchEvent(new Event('%s',{bubbles:true}));return 1;})()",
                    (unsigned long long)(focus_handle & 0xFFFFFFFFull), types[ti]);
                if (written < 0 || (size_t)written >= sizeof(expr)) continue;
                char out[64];
                int is_error = 0;
                (void)hokka_js_click_eval(expr, (size_t)written, 900.0f, out, sizeof(out), &is_error);
            }
        }
    }
    return 1;
}

uint8_t hokka_page_focus_tab(int forward, float viewport_w) {
    (void)viewport_w;
    if (!hokka_js_ready() && !hokka_input_any_focused()) {
        // Still allow traversal without JS: core focus drives :focus styles.
    }
    uint32_t dense = hokka_input_tab(forward ? 1u : 0u);
    (void)dense;
    return hokka_input_any_focused() ? 1 : 0;
}

uint8_t hokka_page_focus_activate(float viewport_w) {
    if (!hokka_js_ready()) return 0;
    uint64_t handle = hokka_input_focus_handle();
    if (!handle) return 0;
    char expr[192];
    int written = snprintf(expr, sizeof(expr),
        "(function(){var t=__hokka_ref_node(%llu);if(!t)return 0;"
        "t.dispatchEvent(new MouseEvent('click',{bubbles:true,cancelable:true}));return 1;})()",
        (unsigned long long)(handle & 0xFFFFFFFFull));
    if (written < 0 || (size_t)written >= sizeof(expr)) return 0;
    char out[64];
    int is_error = 0;
    if (hokka_js_click_eval(expr, (size_t)written, viewport_w, out, sizeof(out), &is_error) != 0) return 0;
    return (!is_error && out[0] == '1') ? 1 : 0;
}

uint8_t hokka_page_any_focused(void) {
    return hokka_input_any_focused() ? 1 : 0;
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
