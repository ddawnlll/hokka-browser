// ============================================================================
// core/form.goose — Single-line form input and GET submit in the common core
// ============================================================================
//
// WHY
//   Google Search (and every search page) is a GET form: type q, press
//   Enter, land on /search?q=…. Without a focus + value + submit model the
//   page renders but cannot be used. The model belongs here, not in shells:
//   shells forward keys and navigate to the returned URL [M:Y8] [M:M2].
//
// WHAT
//   - hokka_input_at(x, y): focus the editable control under a click.
//   - hokka_input_key(code, uni): Backspace / Enter / printable UTF-8 edits,
//     plus arrow-key stepping for <input type="range"> (#253).
//   - hokka_input_value(): current value slice for the CLI judge.
//   - hokka_form_submit(): WHATWG form-data-set → GET URL (or "" when n/a).
//
// WHERE
//   native shell / CLI ──keys──▶ hokka_input_* (this file)
//                                 │ writes value attr via dom.set_attr
//   host trampoline ──navigates──▶ returned submit URL
//
// INVARIANTS
//   - Single-line only: CR/LF in value are rejected, never stored.
//   - Successful = has name, no disabled. Submit buttons contribute only
//     the activated submitter; hidden inputs always contribute [WHATWG §4.10].
//   - Value is the `value` attribute (semantics-owned); no second buffer.
//   - Exports are leaf calls: nothing calls back into a host [M:Y8].
//
// MONOGRAPH   [M:Y8] [M:M2]
// ============================================================================

import types;
import dom;
import pointer;
import url;
import layout;
import css;

// Max single-line value bytes, bounding a hostile paste [M:0.5.2§12.1].
const FORM_MAX_VALUE: u32 = 4096;

// True if `dense` is a single-line editable control (input text/search/etc,
// or textarea normalised to one line by this core).
fn is_editable(eng: Engine&, dense: u32) -> bool {
    guard dense != NONE_U32 && (dense as i64) < eng.nodes.len else { return false; }
    if eng.nodes[dense].kind != NODE_ELEMENT { return false; }
    let tag = eng.nodes[dense].tag;
    if tag == TAG_TEXTAREA { return true; }
    if tag != TAG_INPUT { return false; }
    let ta = find_attr(eng, dense, "type");
    if ta.val_len == 0 { return true; }
    let tv = eng.text_buf[(ta.val_off as i64)..((ta.val_off + ta.val_len) as i64)];
    if ascii_ieq(tv, "hidden") || ascii_ieq(tv, "submit") ||
       ascii_ieq(tv, "button") || ascii_ieq(tv, "reset") ||
       ascii_ieq(tv, "checkbox") || ascii_ieq(tv, "radio") ||
       ascii_ieq(tv, "image") || ascii_ieq(tv, "file") {
        return false;
    }
    true
}

// True if `dense` is a live, attached element (focus must survive compact).
fn is_live(eng: Engine&, dense: u32) -> bool {
    guard dense != NONE_U32 && (dense as i64) < eng.nodes.len else { return false; }
    if (eng.nodes[dense].flags & NODE_FLAG_DEAD) != 0 { return false; }
    (eng.nodes[dense].flags & NODE_FLAG_DETACHED) == 0
}

// Focuses the editable control under document-space (x, y). Returns 1 when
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
                    if is_editable(eng, cur) {
                        eng.focus_dense = cur;
                        eng.scene_dirty = true;
                        return 1;
                    }
                    cur = eng.nodes[cur].parent;
                    hops += 1;
                }
            }
        }
        i -= 1;
    }
    eng.focus_dense = NONE_U32;
    0
}

// Applies one key to the focused control. code: 8=Backspace, 28/13=Enter.
// uni is the printable character code point; 0 means "no character".
// Returns the submit URL when Enter submits, else "".
export fn hokka_input_key(code: u32, uni: u32) -> const u8[:] {
    if doc_cur == DOC_CHROME {
        return hokka_input_key__doc(eng_chrome, code, uni);
    }
    return hokka_input_key__doc(eng_page, code, uni);
}

// Per-document body of hokka_input_key; `eng` is the selected document's engine [M:I1].
fn hokka_input_key__doc(eng: Engine&, code: u32, uni: u32) -> const u8[:] {
    guard is_live(eng, eng.focus_dense) && is_editable(eng, eng.focus_dense) else { return ""; }
    let dense = eng.focus_dense;
    // Range stepping (#253): arrows move the value by step (clamped to
    // [min, max]) and store it back in the value attribute shared with JS.
    // Shells map HID/arrowsheets onto codes 37..40; left/down decrement,
    // right/up increment. Text editing keys never apply to a range.
    if is_range_input(eng, dense) {
        if code < 37 || code > 40 { return ""; }
        let minimum = range_attr_f32(eng, dense, "min", 0.0);
        var maximum = range_attr_f32(eng, dense, "max", 100.0);
        if maximum < minimum { maximum = minimum; }
        var step = range_attr_f32(eng, dense, "step", 1.0);
        if step <= 0.0 { step = 1.0; }
        var value = range_attr_f32(eng, dense, "value", (minimum + maximum) * 0.5);
        if value < minimum { value = minimum; }
        if value > maximum { value = maximum; }
        if code == 39 || code == 38 { value += step; } else { value -= step; }
        if value < minimum { value = minimum; }
        if value > maximum { value = maximum; }
        var digits: u8[>..] = [];
        if value == (value as i32) as f32 {
            format(digits, value as i32);
        } else {
            // Fractional step: write the exact tenths digit so the stored
            // value round-trips through parse_f32_prefix (#253).
            format(digits, value as i32);
            digits.push(46);
            let tenths = ((value - (value as i32) as f32) * 10.0 + 0.5) as i32;
            digits.push((48 + tenths) as u8);
        }
        set_attr(eng, dense, "value", digits[..]);
        return "";
    }
    if code == 28 || code == 13 {
        return hokka_form_submit__doc(eng);
    }
    let va = find_attr(eng, dense, "value");
    if code == 8 {
        guard va.val_len > 0 else { return ""; }
        var end = va.val_off + va.val_len - 1;
        while end > va.val_off && (eng.text_buf[end as i64] & 192) == 128 { end -= 1; }
        let nv = eng.text_buf[(va.val_off as i64)..(end as i64)];
        set_attr(eng, dense, "value", nv);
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
    nv.append(eng.text_buf[(va.val_off as i64)..((va.val_off + va.val_len) as i64)]);
    nv.append(ch[..]);
    set_attr(eng, dense, "value", nv[..]);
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
    guard is_live(eng, eng.focus_dense) && is_editable(eng, eng.focus_dense) else { return ""; }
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
