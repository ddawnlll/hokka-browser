// ============================================================================
// core/layout.goose — Block and inline layout writing directly into Scene IR
// ============================================================================
//
// WHY
//   Monograph Y5 forbids a duplicate display list: layout computes box and
//   text geometry and writes records straight into the persistent SoA Scene IR
//   (eng.scene) [M:Y5] [M:I9].
//
// WHAT
//   - Block formatting context with margins, padding, borders, width/max-width
//   - Inline text layout with word wrapping, line height, <br>, and <pre>
//   - Direct emission of SCENE_RECT and SCENE_TEXT records with dom_slot/dom_gen
//   - Computes total document height (eng.content_height) for scrolling
//
// WHERE
//   core/hokka.goose ──calls──▶ layout_document(viewport_w) (this file)
//                                │ reads  eng.nodes, eng.styles, eng.text_buf
//                                │ writes eng.scene, eng.content_height
//
// INVARIANTS
//   - Layout writes directly to eng.scene; no intermediate display list exists.
//   - display: none subtrees emit zero Scene IR records.
//   - Every SceneItem carries the source node's (dom_slot, dom_gen).
//
// MONOGRAPH   [M:Y5] [M:I9] [M:K2] [M:0.5.2§10b] [M:M1c]
// ============================================================================

import types;
import dom;
import html;

// Estimates horizontal advance width in pixels for `n_bytes` ASCII/UTF-8 glyphs.
// Uses a deterministic metric so headless Linux and macOS agree on line breaks.
// shortcut: approximate proportional glyph width instead of HarfBuzz shaping; upgrade in M2.
fn estimate_text_width(s: const u8[:], font_size: f32, is_mono: u8) -> f32 {
    let char_w = if is_mono != 0 { font_size * 0.60 } else { font_size * 0.53 };
    var count: f32 = 0.0;
    for i in s.len {
        // Count UTF-8 lead bytes (skip continuation bytes 0x80..0xBF).
        if (s[i] & 192) != 128 { count += 1.0; }
    }
    count * char_w
}

// Emits a SCENE_RECT record and returns its index in eng.scene.
fn emit_rect(x: f32, y: f32, w: f32, h: f32, bg: u32, bcol: u32, bw: f32, rad: f32, dense: u32) -> i64 {
    let idx = eng.scene.len;
    let sid = eng.nodes[dense].slot_id;
    let gen = if sid < eng.slots.len { eng.slots[sid].gen } else { 1 };
    eng.scene.push(SceneItem {
        kind: SCENE_RECT,
        is_monospace: 0,
        is_italic: 0,
        pad0: 0,
        font_weight: 400,
        pad1: 0,
        x: x,
        y: y,
        w: w,
        h: h,
        color: bg,
        border_color: bcol,
        border_width: bw,
        radius: rad,
        font_size: 0.0,
        text_off: 0,
        text_len: 0,
        dom_slot: sid,
        dom_gen: gen,
    });
    idx
}

// Emits a SCENE_TEXT record for text slice at (text_off, text_len) in eng.text_buf.
fn emit_text(x: f32, y: f32, w: f32, h: f32, st: Style, text_off: u32, text_len: u32, dense: u32) {
    if text_len == 0 { return; }
    let sid = eng.nodes[dense].slot_id;
    let gen = if sid < eng.slots.len { eng.slots[sid].gen } else { 1 };
    if st.display == DISPLAY_INLINE && st.bg_color != 0 {
        let _ = emit_rect(x - 2.0, y, w + 4.0, h, st.bg_color, 0, 0.0, 3.0, dense);
    }
    eng.scene.push(SceneItem {
        kind: SCENE_TEXT,
        is_monospace: st.is_monospace,
        is_italic: st.is_italic,
        pad0: 0,
        font_weight: st.font_weight,
        pad1: 0,
        x: x,
        y: y,
        w: w,
        h: h,
        color: st.color,
        border_color: 0,
        border_width: 0.0,
        radius: 0.0,
        font_size: st.font_size,
        text_off: text_off,
        text_len: text_len,
        dom_slot: sid,
        dom_gen: gen,
    });
}

// Normalizes raw text into eng.text_buf (collapsing whitespace unless `preserve_ws`)
// and returns (off, len).
fn normalize_text_run(raw_off: u32, raw_len: u32, preserve_ws: bool) -> Attr {
    if raw_len == 0 { return Attr { .. }; }
    if preserve_ws {
        return Attr { name_off: 0, name_len: 0, val_off: raw_off, val_len: raw_len };
    }
    let out_off = eng.text_buf.len as u32;
    var prev_space = false;
    var wrote_any = false;
    let start = raw_off as i64;
    let end = (raw_off + raw_len) as i64;
    for i in start..end {
        let c = eng.text_buf[i];
        if is_space(c) {
            if wrote_any && !prev_space {
                eng.text_buf.push(32);
                prev_space = true;
            }
        } else {
            eng.text_buf.push(c);
            prev_space = false;
            wrote_any = true;
        }
    }
    // Trim trailing single space if present.
    if eng.text_buf.len > (out_off as i64) && eng.text_buf[eng.text_buf.len - 1] == 32 {
        eng.text_buf.pop();
    }
    Attr {
        name_off: 0,
        name_len: 0,
        val_off: out_off,
        val_len: (eng.text_buf.len as u32) - out_off,
    }
}

// Wraps and emits a text span starting at `(x, cur_y)` within `max_w`, updating `cur_y`.
fn layout_text_span(text_off: u32, text_len: u32, st: Style, x: f32, max_w: f32, cur_y: f32&, preserve_ws: bool, dense: u32) {
    if text_len == 0 { return; }
    let line_h = st.font_size * st.line_height;
    let char_w = if st.is_monospace != 0 { st.font_size * 0.60 } else { st.font_size * 0.53 };
    var max_chars = (max_w / char_w) as i64;
    if max_chars < 8 { max_chars = 8; }

    let start = text_off as i64;
    let end = (text_off + text_len) as i64;

    if preserve_ws {
        // Split on explicit newlines for <pre>.
        var line_s = start;
        var p = start;
        while p <= end {
            if p == end || eng.text_buf[p] == 10 {
                let llen = (p - line_s) as u32;
                if llen > 0 {
                    let lw = estimate_text_width(eng.text_buf[line_s..p], st.font_size, st.is_monospace);
                    emit_text(x, cur_y, lw, line_h, st, line_s as u32, llen, dense);
                }
                cur_y += line_h;
                line_s = p + 1;
            }
            p += 1;
        }
        return;
    }

    // Word-wrap normalized text lines to fit within `max_w`.
    var pos = start;
    while pos < end {
        while pos < end && eng.text_buf[pos] == 32 { pos += 1; }
        if pos >= end { break; }
        var line_end = pos;
        var last_space: i64 = -1;
        var chars_on_line: i64 = 0;
        var p = pos;
        while p < end {
            if eng.text_buf[p] == 32 { last_space = p; }
            if (eng.text_buf[p] & 192) != 128 { chars_on_line += 1; }
            if chars_on_line > max_chars && last_space > pos {
                line_end = last_space;
                break;
            }
            p += 1;
            line_end = p;
        }
        if line_end <= pos { line_end = end; }
        let llen = (line_end - pos) as u32;
        let lw = estimate_text_width(eng.text_buf[pos..line_end], st.font_size, st.is_monospace);
        var draw_x = x;
        if st.text_align == 1 && lw < max_w { draw_x = x + (max_w - lw) * 0.5; }
        else if st.text_align == 2 && lw < max_w { draw_x = x + (max_w - lw); }
        emit_text(draw_x, cur_y, lw, line_h, st, pos as u32, llen, dense);
        cur_y += line_h;
        pos = line_end;
    }
}

// Returns true if node `dense` is a block-level element.
fn is_block_node(dense: u32) -> bool {
    if eng.nodes[dense].kind != NODE_ELEMENT { return false; }
    eng.styles[eng.nodes[dense].style_idx].display == DISPLAY_BLOCK
}

// Lays out a subtree rooted at `dense` inside containing box `(x, avail_w)` at `cur_y`.
recursive fn layout_node(dense: u32, x: f32, avail_w: f32, cur_y: f32&, in_pre: bool, li_index: u32) {
    guard dense != NONE_U32 && dense < eng.nodes.len else { return; }
    let kind = eng.nodes[dense].kind;
    if (eng.nodes[dense].flags & NODE_FLAG_DEAD) != 0 { return; }

    let st = eng.styles[eng.nodes[dense].style_idx];
    if kind == NODE_ELEMENT && st.display == DISPLAY_NONE { return; }

    // Text leaf node.
    if kind == NODE_TEXT {
        let norm = normalize_text_run(eng.nodes[dense].text_off, eng.nodes[dense].text_len, in_pre);
        if norm.val_len > 0 {
            layout_text_span(norm.val_off, norm.val_len, st, x, avail_w, cur_y, in_pre, dense);
        }
        return;
    }

    // Document root: lay out all children at full viewport width.
    if kind == NODE_DOCUMENT {
        var ch = eng.nodes[dense].first_child;
        while ch != NONE_U32 {
            layout_node(ch, x, avail_w, cur_y, false, 0);
            ch = eng.nodes[ch].next_sibling;
        }
        return;
    }

    let tag = eng.nodes[dense].tag;
    if tag == TAG_BR {
        cur_y += st.font_size * st.line_height;
        return;
    }

    if tag == TAG_HR {
        cur_y += st.margin_top;
        let _ = emit_rect(x, cur_y, avail_w, 1.0, st.bg_color, 0, 0.0, 0.0, dense);
        cur_y += 1.0 + st.margin_bottom;
        return;
    }

    // Inline elements flow their children directly into the current line cursor.
    if st.display == DISPLAY_INLINE {
        var ch = eng.nodes[dense].first_child;
        while ch != NONE_U32 {
            layout_node(ch, x, avail_w, cur_y, in_pre, 0);
            ch = eng.nodes[ch].next_sibling;
        }
        return;
    }

    // Block element layout.
    cur_y += st.margin_top;
    let box_x = x + st.margin_left;
    var box_w = avail_w - st.margin_left - st.margin_right;
    if st.width >= 0.0 && st.width < box_w { box_w = st.width; }
    if st.max_width >= 0.0 && st.max_width < box_w { box_w = st.max_width; }
    if box_w < 32.0 { box_w = 32.0; }

    let box_top = cur_y;
    var bg_idx: i64 = -1;
    if st.bg_color != 0 || st.border_width > 0.0 {
        bg_idx = emit_rect(box_x, box_top, box_w, 0.0, st.bg_color, st.border_color, st.border_width, st.border_radius, dense);
    }

    cur_y += st.border_width + st.pad_top;
    let inner_x = box_x + st.border_width + st.pad_left;
    var inner_w = box_w - 2.0 * st.border_width - st.pad_left - st.pad_right;
    if inner_w < 16.0 { inner_w = 16.0; }

    // Draw list marker for <li> elements.
    if tag == TAG_LI {
        let marker_off = eng.text_buf.len as u32;
        if li_index > 0 {
            format(eng.text_buf, li_index, ".");
        } else {
            eng.text_buf.append("•");
        }
        let marker_len = (eng.text_buf.len as u32) - marker_off;
        emit_text(inner_x - 16.0, cur_y, 14.0, st.font_size * st.line_height, st, marker_off, marker_len, dense);
    }

    let child_pre = in_pre || tag == TAG_PRE;
    var child_li: u32 = 0;
    var ch = eng.nodes[dense].first_child;
    while ch != NONE_U32 {
        var next_li: u32 = 0;
        if tag == TAG_OL && eng.nodes[ch].tag == TAG_LI {
            child_li += 1;
            next_li = child_li;
        }
        layout_node(ch, inner_x, inner_w, cur_y, child_pre, next_li);
        ch = eng.nodes[ch].next_sibling;
    }

    cur_y += st.pad_bottom + st.border_width;
    let box_h = cur_y - box_top;
    if bg_idx >= 0 {
        eng.scene[bg_idx].h = box_h;
    }
    cur_y += st.margin_bottom;
}

// Computes full document layout for `viewport_w` and writes directly into eng.scene [M:Y5].
// Returns the number of Scene IR items emitted.
fn layout_document(viewport_w: f32) -> u32 {
    eng.viewport_w = if viewport_w > 64.0 { viewport_w } else { 900.0 };
    eng.scene.clear();
    eng.content_height = 0.0;
    guard eng.doc_root != NONE_U32 else {
        eng.scene_dirty = false;
        return 0;
    }

    // Paint page canvas background first if <body> has a background color.
    var cur_y: f32 = 0.0;
    layout_node(eng.doc_root, 0.0, eng.viewport_w, cur_y, false, 0);
    eng.content_height = cur_y;
    eng.scene_dirty = false;
    eng.scene.len as u32
}
