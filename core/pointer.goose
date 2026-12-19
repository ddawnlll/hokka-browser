// ============================================================================
// core/pointer.goose — Pointer hover, cursor kind and text selection
// ============================================================================
//
// WHY
//   Hover styles, the pointer shape and text selection are page behaviour, so
//   they belong in the common core, not in each native shell. Shells forward
//   raw pointer events and draw what the core reports; they never decide what
//   is hovered, what is selected or which cursor applies.
//
// WHAT
//   - hokka_pointer_move / hokka_pointer_leave: track the hovered element and
//     return a cursor kind. A hover change restyles only when a :hover rule
//     can match an element whose hover state flips.
//   - hokka_pointer_begin_select / _extend_select / _clear: a text selection in
//     document coordinates, from one (scene item, byte offset) to another.
//   - hokka_selection_rect(_count) and hokka_selection_text: highlight rects and
//     the selected UTF-8 text, for the host to draw and copy.
//
// WHERE
//   native shell ──pointer events──▶ hokka_pointer_* (this file)
//   core/css.goose :hover ──calls──▶ in_hover_chain (core/dom.goose)
//   pointer_set_hover ──calls──▶ hover_change_restyles (core/css.goose)
//   char widths ──call──▶ measure_text (core/layout.goose, leaf extern fn)
//
// INVARIANTS
//   - Selection is per scene text item and per UTF-8 character boundary. Offsets
//     are byte offsets into eng.text_buf, always on character boundaries.
//   - Selection covers scene items in scene order; scene order is paint order,
//     so a selection that crosses overlapping boxes may read out of DOM order.
//   - A selection is valid only until the next layout. The host clears it on
//     reflow (hokka_selection_clear); stale indices are never read.
//   - Exports are leaf calls: nothing here calls back into a host [M:Y8].
//
// MONOGRAPH   [M:Y8] [M:0.5.2§9.2] [M:M2]
// ============================================================================

import types;
import dom;
import layout;
import css;      // hover_change_restyles: decides whether a hover move restyles

// Cursor kinds returned to the host by hokka_pointer_move.
const CURSOR_ARROW:   u32 = 0;
const CURSOR_POINTER: u32 = 1;
const CURSOR_TEXT:    u32 = 2;

// Returns the topmost Scene IR item under (x, y), or -1. With `text_only`, only
// text items count. Clipping is applied the same way as hit_test_href [M:M2].
fn hit_item(eng: Engine&, x: f32, y: f32, text_only: bool) -> i64 {
    var i = eng.scene.len - 1;
    while i >= 0 {
        let it .= eng.scene[i];
        let in_clip = it.clip_w < 0.0 ||
                      (it.clip_w > 0.0 && it.clip_h > 0.0 &&
                       x >= it.clip_x && x < it.clip_x + it.clip_w &&
                       y >= it.clip_y && y < it.clip_y + it.clip_h);
        let kind_ok = !text_only || it.kind == SCENE_TEXT;
        if kind_ok && in_clip && x >= it.x && x <= it.x + it.w && y >= it.y && y <= it.y + it.h {
            return i;
        }
        i -= 1;
    }
    -1
}

// Returns the dense node of the element that owns scene item `idx`, or NONE_U32.
fn owner_dense(eng: Engine&, idx: i64) -> u32 {
    let sid = eng.scene[idx].dom_slot;
    if sid < eng.slots.len && eng.slots[sid].alive { return eng.slots[sid].dense; }
    NONE_U32
}

// Sets the hovered element. Restyles the page only if a :hover rule can match
// an element whose hover state flips; a full restyle and relayout cost seconds
// on large pages and blocked the shell's input loop on every pointer move.
fn pointer_set_hover(eng: Engine&, dense: u32) {
    if dense == eng.hover_dense { return; }
    let previous = eng.hover_dense;
    eng.hover_dense = dense;
    if !eng.hover_rules { return; }
    // A pending restyle already reads the new hover; skip the check, keep the flags.
    if eng.style_dirty || hover_change_restyles(eng, previous, dense) {
        eng.style_dirty = true;
        eng.scene_dirty = true;
    }
}

// Builds the Style that measure_text needs from a scene text item's font fields.
fn item_style(it: SceneItem) -> Style {
    var st = Style { .. };
    st.font_size = it.font_size;
    st.font_weight = it.font_weight;
    st.is_monospace = it.is_monospace;
    st.is_italic = it.is_italic;
    st.font_family_off = it.font_family_off;
    st.font_family_len = it.font_family_len;
    st
}

// Width in pixels of the first `n` bytes of text item `it` (n is a char boundary).
fn prefix_width(eng: Engine&, it: SceneItem, n: u32) -> f32 {
    guard n > 0 && it.text_off + n <= eng.text_buf.len else { return 0.0; }
    measure_text(eng, eng.text_buf[(it.text_off as i64)..((it.text_off + n) as i64)], item_style(it))
}

// Maps document x inside text item `idx` to the nearest character boundary (byte offset).
// SKIP: a linear scan measures each prefix once; long runs cost O(n) measures per move.
fn char_offset_at(eng: Engine&, idx: i64, x: f32) -> u32 {
    let it = eng.scene[idx];
    let target = x - it.x;
    var prev: u32 = 0;
    var prev_w: f32 = 0.0;
    var k: u32 = 0;
    while k < it.text_len {
        k += 1;
        while k < it.text_len && (eng.text_buf[(it.text_off + k) as i64] & 192) == 128 { k += 1; }
        let w = prefix_width(eng, it, k);
        if w >= target {
            // Snap to whichever boundary is nearer to the pointer.
            return if target - prev_w <= w - target { prev } else { k };
        }
        prev = k;
        prev_w = w;
    }
    it.text_len
}

// Recomputes eng.sel_rects from the anchor and focus. Items between them in scene
// order are covered whole; the end items are cut at their offsets.
fn rebuild_sel_rects(eng: Engine&) {
    eng.sel_rects.clear();
    guard eng.sel_active else { return; }
    var a_i = eng.sel_anchor_item;
    var a_o = eng.sel_anchor_off;
    var b_i = eng.sel_focus_item;
    var b_o = eng.sel_focus_off;
    if b_i < a_i || (b_i == a_i && b_o < a_o) {
        let ti = a_i; a_i = b_i; b_i = ti;
        let to = a_o; a_o = b_o; b_o = to;
    }
    var i: i64 = a_i;
    while i <= b_i && i < eng.scene.len {
        let it = eng.scene[i];
        let s = if i == a_i { a_o } else { 0 };
        let e = if i == b_i { b_o } else { it.text_len };
        i += 1;
        if it.kind != SCENE_TEXT || e <= s { continue; }
        let x0 = it.x + prefix_width(eng, it, s);
        let x1 = it.x + prefix_width(eng, it, e);
        eng.sel_rects.push(SelRect { x: x0, y: it.y, w: x1 - x0, h: it.h });
    }
}

// Reports the pointer at document-space (x, y) without a button held. Updates the
// hovered element and returns the cursor kind for the native shell to show
// (CURSOR_POINTER over a link, CURSOR_TEXT over text, else CURSOR_ARROW).
export fn hokka_pointer_move(x: f32, y: f32) -> u32 {
    if doc_cur == DOC_CHROME {
        return hokka_pointer_move__doc(eng_chrome, x, y);
    }
    return hokka_pointer_move__doc(eng_page, x, y);
}

// Per-document body of hokka_pointer_move; `eng` is the selected document's engine [M:I1].
fn hokka_pointer_move__doc(eng: Engine&, x: f32, y: f32) -> u32 {
    let any = hit_item(eng, x, y, false);
    pointer_set_hover(eng, if any >= 0 { owner_dense(eng, any) } else { NONE_U32 });
    if hit_test_href(eng, x, y).len > 0 { return CURSOR_POINTER; }
    if hit_item(eng, x, y, true) >= 0 { return CURSOR_TEXT; }
    CURSOR_ARROW
}

// Tells the core the pointer left the page: clears the hovered element.
export fn hokka_pointer_leave() {
    if doc_cur == DOC_CHROME {
        hokka_pointer_leave__doc(eng_chrome);
        return;
    }
    hokka_pointer_leave__doc(eng_page);
}

// Per-document body of hokka_pointer_leave; `eng` is the selected document's engine [M:I1].
fn hokka_pointer_leave__doc(eng: Engine&) {
    pointer_set_hover(eng, NONE_U32);
}

// Returns 1 if the last pointer move changed styles and the host must run
// hokka_recompute_and_layout before painting, else 0.
export fn hokka_pointer_needs_layout() -> u32 {
    if doc_cur == DOC_CHROME {
        return hokka_pointer_needs_layout__doc(eng_chrome);
    }
    return hokka_pointer_needs_layout__doc(eng_page);
}

// Per-document body of hokka_pointer_needs_layout; `eng` is the selected document's engine [M:I1].
fn hokka_pointer_needs_layout__doc(eng: Engine&) -> u32 {
    if eng.scene_dirty { 1 } else { 0 }
}

// True if byte `b` is part of a word (ASCII alnum, '_', or UTF-8 non-ASCII).
fn is_word_byte(b: u8) -> bool {
    (b >= 48 && b <= 57) || (b >= 65 && b <= 90) || (b >= 97 && b <= 122) || b == 95 || b >= 128
}

// Steps `off` backward by one UTF-8 character inside `text_off`.
fn prev_char_off(eng: Engine&, text_off: u32, off: u32) -> u32 {
    if off == 0 { return 0; }
    var p = off - 1;
    while p > 0 && (eng.text_buf[(text_off + p) as i64] & 192) == 128 { p -= 1; }
    p
}

// Steps `off` forward by one UTF-8 character inside `text_len`.
fn next_char_off(eng: Engine&, text_off: u32, text_len: u32, off: u32) -> u32 {
    if off >= text_len { return text_len; }
    var n = off + 1;
    while n < text_len && (eng.text_buf[(text_off + n) as i64] & 192) == 128 { n += 1; }
    n
}

// Selects the word around byte offset `off` in text item `idx`.
fn select_word_at(eng: Engine&, idx: i64, off: u32) {
    let it = eng.scene[idx];
    guard it.text_len > 0 else {
        eng.sel_active = true;
        eng.sel_anchor_item = idx as u32; eng.sel_anchor_off = 0;
        eng.sel_focus_item = idx as u32;  eng.sel_focus_off = 0;
        rebuild_sel_rects(eng);
        return;
    }
    var cur = if off >= it.text_len { prev_char_off(eng, it.text_off, it.text_len) } else { off };
    var s = cur;
    var e = next_char_off(eng, it.text_off, it.text_len, cur);
    if is_word_byte(eng.text_buf[(it.text_off + cur) as i64]) {
        while s > 0 {
            let p = prev_char_off(eng, it.text_off, s);
            if !is_word_byte(eng.text_buf[(it.text_off + p) as i64]) { break; }
            s = p;
        }
        while e < it.text_len && is_word_byte(eng.text_buf[(it.text_off + e) as i64]) {
            e = next_char_off(eng, it.text_off, it.text_len, e);
        }
    }
    eng.sel_active = true;
    eng.sel_anchor_item = idx as u32; eng.sel_anchor_off = s;
    eng.sel_focus_item = idx as u32;  eng.sel_focus_off = e;
    rebuild_sel_rects(eng);
}

// Selects the whole block/line containing text item `idx`.
fn select_section_at(eng: Engine&, idx: i64) {
    let target = eng.scene[idx];
    var lo = idx;
    var ref_y = target.y;
    while lo > 0 {
        let prev = eng.scene[lo - 1];
        if prev.kind != SCENE_TEXT { break; }
        let dy = prev.y - ref_y;
        if prev.dom_slot != target.dom_slot && (dy < -2.0 || dy > 2.0) { break; }
        lo -= 1;
        ref_y = prev.y;
    }
    var hi = idx;
    ref_y = target.y;
    while hi + 1 < eng.scene.len {
        let nxt = eng.scene[hi + 1];
        if nxt.kind != SCENE_TEXT { break; }
        let dy = nxt.y - ref_y;
        if nxt.dom_slot != target.dom_slot && (dy < -2.0 || dy > 2.0) { break; }
        hi += 1;
        ref_y = nxt.y;
    }
    eng.sel_active = true;
    eng.sel_anchor_item = lo as u32; eng.sel_anchor_off = 0;
    eng.sel_focus_item = hi as u32;  eng.sel_focus_off = eng.scene[hi].text_len;
    rebuild_sel_rects(eng);
}

// Starts a text selection at document-space (x, y) for `click_count` (1=caret,
// 2=word, 3+=whole line/section). Returns 1 if on text, else 0 and clears.
export fn hokka_pointer_select_click(x: f32, y: f32, click_count: u32) -> u32 {
    if doc_cur == DOC_CHROME {
        return hokka_pointer_select_click__doc(eng_chrome, x, y, click_count);
    }
    return hokka_pointer_select_click__doc(eng_page, x, y, click_count);
}

// Per-document body of hokka_pointer_select_click; `eng` is the selected document's engine [M:I1].
fn hokka_pointer_select_click__doc(eng: Engine&, x: f32, y: f32, click_count: u32) -> u32 {
    let i = hit_item(eng, x, y, true);
    guard i >= 0 else {
        selection_clear(eng);
        return 0;
    }
    let off = char_offset_at(eng, i, x);
    if click_count == 2 {
        select_word_at(eng, i, off);
        return 1;
    }
    if click_count >= 3 {
        select_section_at(eng, i);
        return 1;
    }
    eng.sel_active = true;
    eng.sel_anchor_item = i as u32;
    eng.sel_anchor_off = off;
    eng.sel_focus_item = i as u32;
    eng.sel_focus_off = off;
    rebuild_sel_rects(eng);
    1
}

// Starts a text selection at document-space (x, y). Returns 1 if the point is on
// text, else 0 and the previous selection is cleared.
export fn hokka_pointer_begin_select(x: f32, y: f32) -> u32 {
    if doc_cur == DOC_CHROME {
        return hokka_pointer_begin_select__doc(eng_chrome, x, y);
    }
    return hokka_pointer_begin_select__doc(eng_page, x, y);
}

// Per-document body of hokka_pointer_begin_select; `eng` is the selected document's engine [M:I1].
fn hokka_pointer_begin_select__doc(eng: Engine&, x: f32, y: f32) -> u32 {
    hokka_pointer_select_click__doc(eng, x, y, 1)
}

// Moves the selection focus to document-space (x, y) during a drag. Returns 1 if
// the focus moved to a text item, 0 otherwise (no change).
// SKIP: dragging over a gap with no text under the pointer keeps the last focus.
export fn hokka_pointer_extend_select(x: f32, y: f32) -> u32 {
    if doc_cur == DOC_CHROME {
        return hokka_pointer_extend_select__doc(eng_chrome, x, y);
    }
    return hokka_pointer_extend_select__doc(eng_page, x, y);
}

// Per-document body of hokka_pointer_extend_select; `eng` is the selected document's engine [M:I1].
fn hokka_pointer_extend_select__doc(eng: Engine&, x: f32, y: f32) -> u32 {
    guard eng.sel_active else { return 0; }
    let i = hit_item(eng, x, y, true);
    guard i >= 0 else { return 0; }
    eng.sel_focus_item = i as u32;
    eng.sel_focus_off = char_offset_at(eng, i, x);
    rebuild_sel_rects(eng);
    1
}

// Returns the generational handle of the topmost element owner under document
// (x, y), or 0 when no scene item covers the point. Shells resolve it to the
// JS wrapper (host/page_pointer.c) to fire trusted click events [M:Y8] [M:M2].
export fn hokka_hit_test_owner(x: f32, y: f32) -> u64 {
    if doc_cur == DOC_CHROME {
        return hokka_hit_test_owner__doc(eng_chrome, x, y);
    }
    return hokka_hit_test_owner__doc(eng_page, x, y);
}

// Per-document body of hokka_hit_test_owner; `eng` is the selected document's engine [M:I1].
fn hokka_hit_test_owner__doc(eng: Engine&, x: f32, y: f32) -> u64 {
    let i = hit_item(eng, x, y, false);
    guard i >= 0 else { return 0; }
    let dense = owner_dense(eng, i);
    guard dense != NONE_U32 else { return 0; }
    node_handle(eng, dense)
}

// Selects every text run on the page ("select all"). Returns 0 if it has none.
export fn hokka_selection_all() -> u32 {
    if doc_cur == DOC_CHROME {
        return hokka_selection_all__doc(eng_chrome);
    }
    return hokka_selection_all__doc(eng_page);
}

// Per-document body of hokka_selection_all; `eng` is the selected document's engine [M:I1].
fn hokka_selection_all__doc(eng: Engine&) -> u32 {
    var first: i64 = -1;
    var last: i64 = -1;
    var i: i64 = 0;
    while i < eng.scene.len {
        if eng.scene[i].kind == SCENE_TEXT && eng.scene[i].text_len > 0 {
            if first < 0 { first = i; }
            last = i;
        }
        i += 1;
    }
    guard first >= 0 else {
        selection_clear(eng);
        return 0;
    }
    eng.sel_active = true;
    eng.sel_anchor_item = first as u32;
    eng.sel_anchor_off = 0;
    eng.sel_focus_item = last as u32;
    eng.sel_focus_off = eng.scene[last].text_len;
    rebuild_sel_rects(eng);
    1
}

// Source of the <img> painted at document (x, y), or empty. CSS backgrounds are
// not images here, as in other browsers.
export fn hokka_hit_test_image(x: f32, y: f32) -> const u8[:] {
    if doc_cur == DOC_CHROME {
        return hokka_hit_test_image__doc(eng_chrome, x, y);
    }
    return hokka_hit_test_image__doc(eng_page, x, y);
}

// Per-document body of hokka_hit_test_image; `eng` is the selected document's engine [M:I1].
fn hokka_hit_test_image__doc(eng: Engine&, x: f32, y: f32) -> const u8[:] {
    var i = eng.scene.len - 1;
    while i >= 0 {
        let it = eng.scene[i];
        i -= 1;
        if it.kind != SCENE_IMAGE || x < it.x || x > it.x + it.w || y < it.y || y > it.y + it.h {
            continue;
        }
        var k: i64 = 0;
        while k < eng.images.len {
            let im = eng.images[k];
            if im.img_id == it.img_id && im.dom_dense != NONE_U32 {
                return eng.text_buf[(im.src_off as i64)..((im.src_off + im.src_len) as i64)];
            }
            k += 1;
        }
    }
    ""
}

// Clears the selection. Hosts call this on reflow and on a plain click elsewhere.
export fn hokka_selection_clear() {
    if doc_cur == DOC_CHROME {
        hokka_selection_clear__doc(eng_chrome);
        return;
    }
    hokka_selection_clear__doc(eng_page);
}

// Per-document body of hokka_selection_clear; `eng` is the selected document's engine [M:I1].
fn hokka_selection_clear__doc(eng: Engine&) {
    selection_clear(eng);
}

// Drops the selection state and its highlight rects.
fn selection_clear(eng: Engine&) {
    eng.sel_active = false;
    eng.sel_rects.clear();
}

// Returns the number of selection highlight rectangles.
export fn hokka_selection_rect_count() -> u32 {
    if doc_cur == DOC_CHROME {
        return hokka_selection_rect_count__doc(eng_chrome);
    }
    return hokka_selection_rect_count__doc(eng_page);
}

// Per-document body of hokka_selection_rect_count; `eng` is the selected document's engine [M:I1].
fn hokka_selection_rect_count__doc(eng: Engine&) -> u32 {
    eng.sel_rects.len as u32
}

// Returns highlight rectangle `idx` in document pixels, or a zero rect.
export fn hokka_selection_rect(idx: u32) -> SelRect {
    if doc_cur == DOC_CHROME {
        return hokka_selection_rect__doc(eng_chrome, idx);
    }
    return hokka_selection_rect__doc(eng_page, idx);
}

// Per-document body of hokka_selection_rect; `eng` is the selected document's engine [M:I1].
fn hokka_selection_rect__doc(eng: Engine&, idx: u32) -> SelRect {
    guard idx < eng.sel_rects.len else { return SelRect { .. }; }
    eng.sel_rects[idx as i64]
}

// Returns the selected text as UTF-8. Lines are separated by "\n" when the
// vertical position changes between text items. Empty when nothing is selected.
export fn hokka_selection_text() -> const u8[:] {
    if doc_cur == DOC_CHROME {
        return hokka_selection_text__doc(eng_chrome);
    }
    return hokka_selection_text__doc(eng_page);
}

// Per-document body of hokka_selection_text; `eng` is the selected document's engine [M:I1].
fn hokka_selection_text__doc(eng: Engine&) -> const u8[:] {
    eng.out_buf.clear();
    guard eng.sel_active else { return ""; }
    var a_i = eng.sel_anchor_item;
    var a_o = eng.sel_anchor_off;
    var b_i = eng.sel_focus_item;
    var b_o = eng.sel_focus_off;
    if b_i < a_i || (b_i == a_i && b_o < a_o) {
        let ti = a_i; a_i = b_i; b_i = ti;
        let to = a_o; a_o = b_o; b_o = to;
    }
    var i: i64 = a_i;
    var last_y: f32 = 0.0;
    var any = false;
    while i <= b_i && i < eng.scene.len {
        let it = eng.scene[i];
        let s = if i == a_i { a_o } else { 0 };
        let e = if i == b_i { b_o } else { it.text_len };
        i += 1;
        if it.kind != SCENE_TEXT || e <= s { continue; }
        if any && it.y != last_y { eng.out_buf.push(10); }
        var j = s;
        while j < e {
            eng.out_buf.push(eng.text_buf[(it.text_off + j) as i64]);
            j += 1;
        }
        last_y = it.y;
        any = true;
    }
    eng.out_buf[..]
}
