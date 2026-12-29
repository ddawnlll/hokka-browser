// ============================================================================
// src/engine/html/forms.goose — Focus, single-line/range editing, and GET submit
// ============================================================================
//
// WHY
//   Google Search (and every search page) is a GET form: type q, press
//   Enter, land on /search?q=…. Without a focus + value + submit model the
//   page renders but cannot be used. The model belongs here, not in shells:
//   shells forward keys and navigate to the returned URL [M:Y8] [M:M2].
//   Tab traversal, range stepping, caret editing, and a visible
//   :focus/:focus-visible ring (#255/#256) need broader focus than "editable
//   only": buttons, links, selects, range inputs and tabindex elements all
//   take focus; only text-like controls edit text.
//
// WHAT
//   - hokka_input_at(x, y): focus the focusable control under a click.
//   - hokka_input_tab(forward): move focus in document order (wraps).
//   - hokka_input_key(code, uni): Backspace/Delete/caret/Home/End/insert,
//     range arrows/Home/End steps, Enter submit. Codes: 8=Backspace,
//     127=Delete, 13/28=Enter, 256..259=Left/Right/Up/Down, 260/261=Home/End
//     (host/page_pointer.c maps platform keysyms to these).
//   - hokka_input_value(): current value slice for the CLI judge.
//   - hokka_input_focused(): 1 when a text-like control holds focus.
//   - hokka_input_focus_handle(): generational handle of the focused
//     element (0 = none); hosts fire activation/input events through it.
//   - hokka_form_submit(): WHATWG form-data-set → GET URL (or "" when n/a).
//
// WHERE
//   native shell / CLI ──keys──▶ hokka_input_* (this file)
//                                 │ writes value attr via engine.dom.set_attr
//   host trampoline ──navigates──▶ returned submit URL
//
// INVARIANTS
//   - Single-line only: CR/LF in value are rejected, never stored.
//   - Successful = has name, no disabled. Submit buttons contribute only
//     the activated submitter; hidden inputs always contribute [WHATWG §4.10].
//   - Value is the `value` attribute (semantics-owned); no second buffer.
//   - Focus caret is a byte offset into the value attr, on a UTF-8 boundary;
//     NONE means "at end" (legacy field that never took a mouse focus).
//   - Disabled, hidden-type, display:none-styled and negative-tabindex
//     elements are not focusable by click/Tab. Positive tabindex orders
//     first (ascending, then document order) per HTML sequential focus.
//   - SKIP: traversal order is dense (node-array) order; for parsed trees
//     that equals document order, for JS-grown nodes it is append order.
//   - Exports are leaf calls: nothing calls back into a host [M:Y8].
//
// MONOGRAPH   [M:Y8] [M:M2]
// ============================================================================

import engine.document.types;
import engine.dom.tree;
import browser.input.pointer;
import base.url;
import engine.layout.engine;
import engine.css.cascade;

// Max single-line value bytes, bounding a hostile paste [M:0.5.2§12.1].
const FORM_MAX_VALUE: u32 = 4096;

// Key codes for hokka_input_key (non-printable controls).
const FORM_KEY_BACKSPACE: u32 = 8;
const FORM_KEY_DELETE: u32 = 127;
const FORM_KEY_ENTER: u32 = 13;
const FORM_KEY_LEFT: u32 = 256;
const FORM_KEY_RIGHT: u32 = 257;
const FORM_KEY_UP: u32 = 258;
const FORM_KEY_DOWN: u32 = 259;
const FORM_KEY_HOME: u32 = 260;
const FORM_KEY_END: u32 = 261;

// Returns the `type` attribute slice of an <input>, or "" when absent.
fn input_type_slice(eng: Engine&, dense: u32) -> const u8[:] {
    let ta = find_attr(eng, dense, "type");
    eng.text_buf[(ta.val_off as i64)..((ta.val_off + ta.val_len) as i64)]
}

// True if `dense` is a single-line editable text control (input
// text/search/etc, or textarea normalised to one line by this core).
// Range inputs are deliberately NOT text-editable (arrow stepping owns them).
fn is_editable(eng: Engine&, dense: u32) -> bool {
    guard dense != NONE_U32 && (dense as i64) < eng.nodes.len else { return false; }
    if eng.nodes[dense].kind != NODE_ELEMENT { return false; }
    let tag = eng.nodes[dense].tag;
    if tag == TAG_TEXTAREA { return true; }
    if tag != TAG_INPUT { return false; }
    let tv = input_type_slice(eng, dense);
    if tv.len == 0 { return true; }
    if ascii_ieq(tv, "hidden") || ascii_ieq(tv, "submit") ||
       ascii_ieq(tv, "button") || ascii_ieq(tv, "reset") ||
       ascii_ieq(tv, "checkbox") || ascii_ieq(tv, "radio") ||
       ascii_ieq(tv, "range") ||
       ascii_ieq(tv, "image") || ascii_ieq(tv, "file") {
        return false;
    }
    true
}

// True if `dense` is an <input type=range>.
fn is_range(eng: Engine&, dense: u32) -> bool {
    guard dense != NONE_U32 && (dense as i64) < eng.nodes.len else { return false; }
    if eng.nodes[dense].kind != NODE_ELEMENT || eng.nodes[dense].tag != TAG_INPUT { return false; }
    let tv = input_type_slice(eng, dense);
    tv.len > 0 && ascii_ieq(tv, "range")
}

// True if `dense` is a live, attached element (focus must survive compact).
fn is_live(eng: Engine&, dense: u32) -> bool {
    guard dense != NONE_U32 && (dense as i64) < eng.nodes.len else { return false; }
    if (eng.nodes[dense].flags & NODE_FLAG_DEAD) != 0 { return false; }
    (eng.nodes[dense].flags & NODE_FLAG_DETACHED) == 0
}

// Parses a small signed integer prefix; second result is false with no digits.
fn parse_int_prefix(s: const u8[:]) -> i64, bool {
    var i: i64 = 0;
    var neg = false;
    while i < s.len && (s[i] == 32 || s[i] == 9 || s[i] == 10 || s[i] == 13) { i += 1; }
    if i < s.len && s[i] == 45 { neg = true; i += 1; }
    else if i < s.len && s[i] == 43 { i += 1; }
    var val: i64 = 0;
    var any = false;
    while i < s.len && s[i] >= 48 && s[i] <= 57 {
        val = val * 10 + ((s[i] - 48) as i64);
        any = true;
        i += 1;
    }
    if neg { val = -val; }
    return val, any;
}

// The tabindex of `dense`: (value, present). Absent means "no tabindex".
fn tabindex_value(eng: Engine&, dense: u32) -> i64, bool {
    let ta = find_attr(eng, dense, "tabindex");
    if ta.val_len == 0 { return 0, false; }
    let parsed_value, parsed_ok = parse_int_prefix(eng.text_buf[(ta.val_off as i64)..((ta.val_off + ta.val_len) as i64)]);
    return parsed_value, parsed_ok;
}

// True when `dense` is a <select> (matched by element name, as css.goose does).
fn is_select(eng: Engine&, dense: u32) -> bool {
    guard dense != NONE_U32 && (dense as i64) < eng.nodes.len else { return false; }
    if eng.nodes[dense].kind != NODE_ELEMENT { return false; }
    if eng.nodes[dense].tag == TAG_INPUT { return false; }
    let tn = element_name(eng, dense);
    tn.len > 0 && ascii_ieq(tn, "select")
}

// True when `dense` can receive keyboard focus by click or Tab:
// button/input(non-hidden)/select/textarea/a[href], a non-negative
// tabindex on any element, or contenteditable. Disabled and
// display:none-styled elements never qualify; negative tabindex is
// programmatic-only and is excluded from traversal.
fn is_focusable(eng: Engine&, dense: u32) -> bool {
    guard is_live(eng, dense) else { return false; }
    if eng.nodes[dense].kind != NODE_ELEMENT { return false; }
    if has_attr(eng, dense, "disabled") { return false; }
    let sa = find_attr(eng, dense, "style");
    if sa.val_len > 0 {
        let sv = eng.text_buf[(sa.val_off as i64)..((sa.val_off + sa.val_len) as i64)];
        if find_ci(sv, "display:none") >= 0 || find_ci(sv, "display: none") >= 0 { return false; }
    }
    let tag = eng.nodes[dense].tag;
    if tag == TAG_INPUT {
        let tv = input_type_slice(eng, dense);
        if tv.len > 0 && ascii_ieq(tv, "hidden") { return false; }
    }
    if tag == TAG_SCRIPT || tag == TAG_STYLE || tag == TAG_HEAD || tag == TAG_TITLE { return false; }
    let ti, has_ti = tabindex_value(eng, dense);
    if has_ti {
        if ti < 0 { return false; }
        return true;
    }
    let ce = find_attr(eng, dense, "contenteditable");
    if ce.val_len > 0 {
        let cv = eng.text_buf[(ce.val_off as i64)..((ce.val_off + ce.val_len) as i64)];
        if !ascii_ieq(cv, "false") { return true; }
    }
    if tag == TAG_BUTTON || tag == TAG_INPUT || tag == TAG_TEXTAREA { return true; }
    if tag == TAG_A && has_attr(eng, dense, "href") { return true; }
    if is_select(eng, dense) { return true; }
    false
}

// True when `dense` is already in the collected focus `order` list.
fn focus_order_contains(order: u32[>..]&, dense: u32) -> bool {
    for k in order.len { if order[k] == dense { return true; } }
    false
}

// Collects focusable dense ids in sequential focus order: positive-tabindex
// elements in ascending tabindex (document order breaks ties), then all
// remaining focusables in document order.
fn collect_focusables(eng: Engine&, out: u32[>..]&) {
    out.clear();
    var current_min: i64 = 1;
    var placed = true;
    while placed {
        placed = false;
        var best_ti: i64 = 0;
        var best: u32 = NONE_U32;
        var i: u32 = 0;
        while (i as i64) < eng.nodes.len {
            if is_focusable(eng, i) && !focus_order_contains(out, i) {
                let tv, has_ti = tabindex_value(eng, i);
                if has_ti && tv >= current_min && (best == NONE_U32 || tv < best_ti) {
                    best = i;
                    best_ti = tv;
                }
            }
            i += 1;
        }
        if best != NONE_U32 {
            out.push(best);
            current_min = best_ti;
            placed = true;
            if out.len > 4096 { placed = false; }
        }
    }
    var j: u32 = 0;
    while (j as i64) < eng.nodes.len {
        if is_focusable(eng, j) && !focus_order_contains(out, j) {
            let tv, has_ti = tabindex_value(eng, j);
            if !(has_ti && tv > 0) && out.len < 8192 { out.push(j); }
        }
        j += 1;
    }
}

// Sets focus to `dense` (or clears when NONE), placing the caret at the end
// of a text value and marking the document dirty so :focus restyles.
fn set_focus(eng: Engine&, dense: u32, from_keyboard: bool) {
    if dense == NONE_U32 {
        eng.focus_dense = NONE_U32;
        eng.focus_from_keyboard = false;
        eng.focus_caret = NONE_U32;
        eng.style_dirty = true;
        eng.scene_dirty = true;
        return;
    }
    eng.focus_dense = dense;
    eng.focus_from_keyboard = from_keyboard;
    if is_editable(eng, dense) {
        let va = find_attr(eng, dense, "value");
        eng.focus_caret = va.val_len;
    } else {
        eng.focus_caret = NONE_U32;
    }
    eng.style_dirty = true;
    eng.scene_dirty = true;
}

// Focuses the focusable control under document-space (x, y). Returns 1 when
// focus moved; a miss clears focus so keys stop editing the page.
export fn hokka_input_at(x: f32, y: f32) -> u32 {
    if doc_cur == DOC_CHROME {
        return hokka_input_at__doc(eng_chrome, x, y);
    }
    return hokka_input_at__doc(eng_page, x, y);
}

// Per-document body of hokka_input_at; `eng` is the selected document's engine [M:I1].
fn hokka_input_at__doc(eng: Engine&, x: f32, y: f32) -> u32 {
    var i = eng.scene.len - 1;
    while i >= 0 {
        let it .= eng.scene[i];
        let in_clip = it.clip_w < 0.0 ||
                      (it.clip_w > 0.0 && it.clip_h > 0.0 &&
                       x >= it.clip_x && x < it.clip_x + it.clip_w &&
                       y >= it.clip_y && y < it.clip_y + it.clip_h);
        if in_clip && x >= it.x && x <= it.x + it.w && y >= it.y && y <= it.y + it.h {
            if it.dom_slot < eng.slots.len && eng.slots[it.dom_slot].alive {
                var cur = eng.slots[it.dom_slot].dense;
                var hops: i32 = 0;
                while cur != NONE_U32 && (cur as i64) < eng.nodes.len && hops < 128 {
                    if is_focusable(eng, cur) {
                        set_focus(eng, cur, false);
                        return 1;
                    }
                    cur = eng.nodes[cur].parent;
                    hops += 1;
                }
            }
        }
        i -= 1;
    }
    set_focus(eng, NONE_U32, false);
    0
}

// Moves keyboard focus to the next (forward=1) or previous (forward=0)
// focusable element in sequential order, wrapping at both ends. From no
// focus, forward takes the first and backward takes the last. Returns the
// newly focused dense id, or NONE_U32 when the document has no focusables.
export fn hokka_input_tab(forward: u32) -> u32 {
    if doc_cur == DOC_CHROME {
        return hokka_input_tab__doc(eng_chrome, forward);
    }
    return hokka_input_tab__doc(eng_page, forward);
}

// Per-document body of hokka_input_tab; `eng` is the selected document's engine [M:I1].
fn hokka_input_tab__doc(eng: Engine&, forward: u32) -> u32 {
    var order: u32[>..] = [];
    collect_focusables(eng, order);
    if order.len == 0 {
        set_focus(eng, NONE_U32, true);
        return NONE_U32;
    }
    var cur_idx: i64 = -1;
    if is_live(eng, eng.focus_dense) {
        for k in order.len {
            if order[k] == eng.focus_dense { cur_idx = k; break; }
        }
    }
    var next_idx: i64 = 0;
    if forward != 0 {
        next_idx = cur_idx + 1;
        if next_idx >= (order.len as i64) { next_idx = 0; }
    } else {
        next_idx = cur_idx - 1;
        if next_idx < 0 { next_idx = (order.len as i64) - 1; }
    }
    let target = order[next_idx as i64];
    set_focus(eng, target, true);
    target
}

// Generational handle of the focused element, or 0. Hosts resolve it with
// __hokka_ref_node to dispatch activation/input events (#255/#256).
export fn hokka_input_focus_handle() -> u64 {
    if doc_cur == DOC_CHROME {
        return hokka_input_focus_handle__doc(eng_chrome);
    }
    return hokka_input_focus_handle__doc(eng_page);
}

// Per-document body of hokka_input_focus_handle; `eng` is the selected document's engine [M:I1].
fn hokka_input_focus_handle__doc(eng: Engine&) -> u64 {
    if is_live(eng, eng.focus_dense) && is_focusable(eng, eng.focus_dense) {
        node_handle(eng, eng.focus_dense)
    } else {
        0
    }
}

// True when any live focusable element holds focus.
export fn hokka_input_any_focused() -> u32 {
    if doc_cur == DOC_CHROME {
        return hokka_input_any_focused__doc(eng_chrome);
    }
    return hokka_input_any_focused__doc(eng_page);
}

// Per-document body of hokka_input_any_focused; `eng` is the selected document's engine [M:I1].
fn hokka_input_any_focused__doc(eng: Engine&) -> u32 {
    if is_live(eng, eng.focus_dense) && is_focusable(eng, eng.focus_dense) { 1 } else { 0 }
}

// Applies one key to the focused control. See the header for code meanings.
// Returns the submit URL when Enter submits, else "".
export fn hokka_input_key(code: u32, uni: u32) -> const u8[:] {
    // Compatibility bridge: legacy hosts/judges send HID-style arrow codes
    // 37..40 (Left/Up/Right/Down); the canonical scheme uses 256..259.
    var c = code;
    if c == 37 { c = FORM_KEY_LEFT; }
    else if c == 38 { c = FORM_KEY_UP; }
    else if c == 39 { c = FORM_KEY_RIGHT; }
    else if c == 40 { c = FORM_KEY_DOWN; }
    if doc_cur == DOC_CHROME {
        return hokka_input_key__doc(eng_chrome, c, uni);
    }
    return hokka_input_key__doc(eng_page, c, uni);
}

// Formats a range value the way browsers serialise it: integers without a
// fraction, otherwise a 2-decimal value (always a valid number string).
fn format_range_value(out: u8[>..]&, v: f32) {
    if v == v && v > -1.0e15 && v < 1.0e15 {
        let scaled: i64 = (v * 100.0 + (if v >= 0.0 { 0.5 } else { -0.5 })) as i64;
        fmt_append_int(out, scaled / 100);
        let frac = scaled % 100;
        if frac != 0 {
            out.push('.');
            if frac < 0 { out.push(('0' + (-frac / 10)) as! u8); out.push(('0' + (-frac % 10)) as! u8); }
            else { out.push(('0' + (frac / 10)) as! u8); out.push(('0' + (frac % 10)) as! u8); }
        }
        return;
    }
    out.append("0");
}

// Steps a focused range input. Returns true when the value changed.
fn range_step_key(eng: Engine&, dense: u32, code: u32) -> bool {
    let min_a = find_attr(eng, dense, "min");
    let max_a = find_attr(eng, dense, "max");
    let step_a = find_attr(eng, dense, "step");
    let val_a = find_attr(eng, dense, "value");
    let min_s = eng.text_buf[(min_a.val_off as i64)..((min_a.val_off + min_a.val_len) as i64)];
    let max_s = eng.text_buf[(max_a.val_off as i64)..((max_a.val_off + max_a.val_len) as i64)];
    let step_s = eng.text_buf[(step_a.val_off as i64)..((step_a.val_off + step_a.val_len) as i64)];
    let cur_s = eng.text_buf[(val_a.val_off as i64)..((val_a.val_off + val_a.val_len) as i64)];
    var lo: f32 = 0.0;
    if min_s.len > 0 { lo = parse_f32_prefix(min_s); }
    var hi: f32 = 100.0;
    if max_s.len > 0 { hi = parse_f32_prefix(max_s); }
    var step: f32 = 1.0;
    if step_s.len > 0 {
        step = parse_f32_prefix(step_s);
        if !(step > 0.0) { step = 1.0; }
    }
    var cur: f32 = lo + (hi - lo) * 0.5;
    if cur_s.len > 0 { cur = parse_f32_prefix(cur_s); }
    var nv = cur;
    if code == FORM_KEY_HOME { nv = lo; }
    else if code == FORM_KEY_END { nv = hi; }
    else if code == FORM_KEY_RIGHT || code == FORM_KEY_UP { nv = cur + step; }
    else if code == FORM_KEY_LEFT || code == FORM_KEY_DOWN { nv = cur - step; }
    else { return false; }
    if nv < lo { nv = lo; }
    if nv > hi { nv = hi; }
    if nv == cur { return false; }
    var buf: u8[>..] = [];
    format_range_value(buf, nv);
    set_attr(eng, dense, "value", buf[..]);
    true
}

// Per-document body of hokka_input_key; `eng` is the selected document's engine [M:I1].
fn hokka_input_key__doc(eng: Engine&, code: u32, uni: u32) -> const u8[:] {
    guard is_live(eng, eng.focus_dense) && is_focusable(eng, eng.focus_dense) else { return ""; }
    let dense = eng.focus_dense;
    if is_range(eng, dense) {
        // Range stepping (#253): arrows/Home/End move by step (clamped),
        // stored back in the value attribute shared with JS.
        if code == FORM_KEY_RIGHT || code == FORM_KEY_LEFT ||
           code == FORM_KEY_UP || code == FORM_KEY_DOWN ||
           code == FORM_KEY_HOME || code == FORM_KEY_END {
            let _changed = range_step_key(eng, dense, code);
        }
        return "";
    }
    guard is_editable(eng, dense) else { return ""; }
    if code == 28 || code == FORM_KEY_ENTER {
        return hokka_form_submit__doc(eng);
    }
    let va = find_attr(eng, dense, "value");
    let caret = if eng.focus_caret == NONE_U32 { va.val_len } else { eng.focus_caret };
    if code == FORM_KEY_LEFT {
        if caret > 0 {
            var at = caret - 1;
            while at > 0 && (eng.text_buf[(va.val_off + at) as i64] & 192) == 128 { at -= 1; }
            eng.focus_caret = at;
        }
        return "";
    }
    if code == FORM_KEY_RIGHT {
        if caret < va.val_len {
            var at = caret + 1;
            while at < va.val_len && (eng.text_buf[(va.val_off + at) as i64] & 192) == 128 { at += 1; }
            eng.focus_caret = at;
        }
        return "";
    }
    if code == FORM_KEY_HOME { eng.focus_caret = 0; return ""; }
    if code == FORM_KEY_END { eng.focus_caret = va.val_len; return ""; }
    if code == FORM_KEY_BACKSPACE {
        guard caret > 0 else { return ""; }
        var at = caret - 1;
        while at > 0 && (eng.text_buf[(va.val_off + at) as i64] & 192) == 128 { at -= 1; }
        var nv: u8[>..] = [];
        nv.append(eng.text_buf[(va.val_off as i64)..((va.val_off + at) as i64)]);
        if caret < va.val_len {
            nv.append(eng.text_buf[((va.val_off + caret) as i64)..((va.val_off + va.val_len) as i64)]);
        }
        set_attr(eng, dense, "value", nv[..]);
        eng.focus_caret = at;
        return "";
    }
    if code == FORM_KEY_DELETE {
        guard caret < va.val_len else { return ""; }
        var at = caret + 1;
        while at < va.val_len && (eng.text_buf[(va.val_off + at) as i64] & 192) == 128 { at += 1; }
        var nv: u8[>..] = [];
        nv.append(eng.text_buf[(va.val_off as i64)..((va.val_off + caret) as i64)]);
        if at < va.val_len {
            nv.append(eng.text_buf[((va.val_off + at) as i64)..((va.val_off + va.val_len) as i64)]);
        }
        set_attr(eng, dense, "value", nv[..]);
        eng.focus_caret = caret;
        return "";
    }
    if uni == 0 || uni == 10 || uni == 13 { return ""; }
    if (va.val_len as u32) >= FORM_MAX_VALUE { return ""; }
    var ch: u8[>..] = [];
    if uni < 128 {
        ch.push(uni as u8);
    } else if uni < 2048 {
        ch.push((192 + (uni >> 6)) as u8);
        ch.push((128 + (uni & 63)) as u8);
    } else if uni < 65536 {
        ch.push((224 + (uni >> 12)) as u8);
        ch.push((128 + ((uni >> 6) & 63)) as u8);
        ch.push((128 + (uni & 63)) as u8);
    } else {
        ch.push((240 + (uni >> 18)) as u8);
        ch.push((128 + ((uni >> 12) & 63)) as u8);
        ch.push((128 + ((uni >> 6) & 63)) as u8);
        ch.push((128 + (uni & 63)) as u8);
    }
    var nv: u8[>..] = [];
    if caret > 0 {
        nv.append(eng.text_buf[(va.val_off as i64)..((va.val_off + caret) as i64)]);
    }
    nv.append(ch[..]);
    if caret < va.val_len {
        nv.append(eng.text_buf[((va.val_off + caret) as i64)..((va.val_off + va.val_len) as i64)]);
    }
    set_attr(eng, dense, "value", nv[..]);
    eng.focus_caret = caret + (ch.len as u32);
    ""
}

// Current value of the focused control, or "" when nothing is focused.
export fn hokka_input_value() -> const u8[:] {
    if doc_cur == DOC_CHROME {
        return hokka_input_value__doc(eng_chrome);
    }
    return hokka_input_value__doc(eng_page);
}

// Per-document body of hokka_input_value; `eng` is the selected document's engine [M:I1].
fn hokka_input_value__doc(eng: Engine&) -> const u8[:] {
    // Value readout covers text-like controls AND range inputs (the value
    // IDL reflects for both); hokka_input_focused stays editable-only.
    guard is_live(eng, eng.focus_dense) && (is_editable(eng, eng.focus_dense) || is_range(eng, eng.focus_dense)) else { return ""; }
    let va = find_attr(eng, eng.focus_dense, "value");
    eng.text_buf[(va.val_off as i64)..((va.val_off + va.val_len) as i64)]
}

// True when a live editable control holds keyboard focus. Shells check this
// before forwarding keys (host/page_pointer.c) so an empty-valued field
// still consumes its first keystroke [M:M2].
export fn hokka_input_focused() -> u32 {
    if doc_cur == DOC_CHROME {
        return hokka_input_focused__doc(eng_chrome);
    }
    return hokka_input_focused__doc(eng_page);
}

// Per-document body of hokka_input_focused; `eng` is the selected document's engine [M:I1].
fn hokka_input_focused__doc(eng: Engine&) -> u32 {
    if is_live(eng, eng.focus_dense) && is_editable(eng, eng.focus_dense) { 1 } else { 0 }
}

// Appends `s` to `out` using WHATWG application/x-www-form-urlencoded
// encoding: space->'+', alphanumerics and '*', '-', '.', '_' literal,
// all else %XX over UTF-8 bytes.
fn form_urlencode_append(out: u8[>..]&, s: const u8[:]) {
    for k in s.len {
        let b = s[k];
        if (b >= 97 && b <= 122) || (b >= 65 && b <= 90) || (b >= 48 && b <= 57) ||
           b == 42 || b == 45 || b == 46 || b == 95 {
            out.push(b);
        } else if b == 32 {
            out.push(43);
        } else {
            out.push(37);
            let hi = (b >> 4) & 15;
            let lo = b & 15;
            out.push(if hi < 10 { 48 + hi } else { 55 + hi });
            out.push(if lo < 10 { 48 + lo } else { 55 + lo });
        }
    }
}

// Value from the focused control's document order position to the next
// successful control is appended; the traversal is by parent chain below.
recursive fn form_append_control(eng: Engine&, out: u8[>..]&, dense: u32, submitter: u32) {
    guard (dense as i64) < eng.nodes.len else { return; }
    let n .= eng.nodes[dense];
    if n.kind == NODE_ELEMENT && n.tag == TAG_INPUT {
        let name_a = find_attr(eng, dense, "name");
        let name = eng.text_buf[(name_a.val_off as i64)..((name_a.val_off + name_a.val_len) as i64)];
        guard name_a.val_len > 0 else { return; }
        if has_attr(eng, dense, "disabled") { return; }
        let ta = find_attr(eng, dense, "type");
        let tv = eng.text_buf[(ta.val_off as i64)..((ta.val_off + ta.val_len) as i64)];
        let is_submit = ta.val_len > 0 && ascii_ieq(tv, "submit");
        if is_submit && dense != submitter { return; }
        if ta.val_len > 0 &&
           (ascii_ieq(tv, "button") || ascii_ieq(tv, "reset") ||
            ascii_ieq(tv, "image") || ascii_ieq(tv, "file")) { return; }
        let va = find_attr(eng, dense, "value");
        let val = eng.text_buf[(va.val_off as i64)..((va.val_off + va.val_len) as i64)];
        if out.len > 0 { out.push(38); }
        form_urlencode_append(out, name);
        out.push(61);
        form_urlencode_append(out, val);
        return;
    }
    var ch = n.first_child;
    while ch != NONE_U32 {
        form_append_control(eng, out, ch, submitter);
        ch = eng.nodes[ch].next_sibling;
    }
}

// Builds the WHATWG GET submission URL for the focused control, or "" when
// it is not in a <form> or the form is not GET. `form` attributes are not
// honoured (no form-owner model). Host resolves relative actions.
export fn hokka_form_submit() -> const u8[:] {
    if doc_cur == DOC_CHROME {
        return hokka_form_submit__doc(eng_chrome);
    }
    return hokka_form_submit__doc(eng_page);
}

// Per-document body of hokka_form_submit; `eng` is the selected document's engine [M:I1].
fn hokka_form_submit__doc(eng: Engine&) -> const u8[:] {
    guard is_live(eng, eng.focus_dense) else { return ""; }
    var form: u32 = NONE_U32;
    var cur = eng.nodes[eng.focus_dense].parent;
    var hops: i32 = 0;
    while cur != NONE_U32 && (cur as i64) < eng.nodes.len && hops < 128 {
        if eng.nodes[cur].kind == NODE_ELEMENT && eng.nodes[cur].tag == TAG_FORM {
            form = cur;
            break;
        }
        cur = eng.nodes[cur].parent;
        hops += 1;
    }
    guard form != NONE_U32 else { return ""; }
    let ma = find_attr(eng, form, "method");
    if ma.val_len > 0 {
        let mv = eng.text_buf[(ma.val_off as i64)..((ma.val_off + ma.val_len) as i64)];
        guard ascii_ieq(mv, "get") else { return ""; }
    }
    var query: u8[>..] = [];
    form_append_control(eng, query, form, eng.focus_dense);
    let act_a = find_attr(eng, form, "action");
    let action = eng.text_buf[(act_a.val_off as i64)..((act_a.val_off + act_a.val_len) as i64)];
    eng.out_buf.clear();
    if action.len > 0 { eng.out_buf.append(action); }
    if query.len > 0 {
        if action.len == 0 {
            eng.out_buf.append("?");
        } else {
            var q_at: i64 = -1;
            for k in action.len {
                if action[k] == 63 { q_at = k; break; }
            }
            eng.out_buf.push(if q_at >= 0 { 38 } else { 63 });
        }
        eng.out_buf.append(query[..]);
    }
    eng.out_buf[..]
}
