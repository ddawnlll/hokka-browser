// ============================================================================
// core/layout.goose — Block and inline layout writing directly into Scene IR
// ============================================================================
//
// WHY
//   Monograph Y5 forbids a duplicate display list: layout computes box and
//   text geometry and writes records straight into the persistent SoA Scene IR
//   (eng.scene) using real HarfBuzz/CoreText glyph measurements [M:Y5] [M:I9].
//
// WHAT
//   - Leaf `extern fn hokka_measure_text_px` (HarfBuzz+FreeType / CoreText)
//   - CSS content-box and border-box width calculations
//   - True inline formatting context: mixed spans/strong/em/a/code flow on
//     one horizontal line and wrap word-by-word at container bounds
//   - Overflow clipping propagation into SceneItem clip_x/y/w/h
//   - Scene IR -> DOM slot link hit-testing (hit_test_href)
//
// WHERE
//   core/hokka.goose ──calls──▶ layout_document(viewport_w) (this file)
//                                ├──extern fn (leaf)──▶ core/shaper.c
//                                ├──reads  eng.nodes, eng.styles, eng.text_buf
//                                └──writes eng.scene, eng.content_height
//
// INVARIANTS
//   - Layout writes directly to eng.scene; no intermediate display list exists.
//   - `hokka_measure_text_px` is a pure leaf C function and never re-enters Goose [M:Y8].
//   - display: none subtrees emit zero Scene IR records.
//
// MONOGRAPH   [M:Y5] [M:Y8] [M:I9] [M:K2] [M:0.5.2§10b] [M:M1c]
// ============================================================================

import types;
import dom;
import html;

// Leaf C text shaper (HarfBuzz+FreeType on Linux, CoreText on macOS).
// Guaranteed never to call back into Goose [M:Y8].
extern fn hokka_measure_text_px(first: const u8&, len: i64, font_size: f32,
                                font_weight: u32, is_mono: u8, is_italic: u8,
                                ff_first: const u8&, ff_len: i64) -> f32;

// Active clip rectangle inherited from overflow:hidden ancestors (w < 0 = unclipped).
struct ClipRect {
    x: f32 = 0.0,
    y: f32 = 0.0,
    w: f32 = -1.0,
    h: f32 = -1.0,
}

// Horizontal inline cursor shared across sibling inline nodes inside one block.
struct InlineCursor {
    x:           f32  = 0.0,
    y:           f32  = 0.0,
    start_x:     f32  = 0.0,
    max_x:       f32  = 0.0,
    line_h:      f32  = 0.0,
    has_content: bool = false,
}

// Measures UTF-8 slice `s` in pixels via the platform HarfBuzz/CoreText shaper [M:0.5.2§10b].
fn measure_text(s: const u8[:], st: Style) -> f32 {
    if s.len == 0 { return 0.0; }
    if st.font_family_len > 0 && (st.font_family_off + st.font_family_len) <= eng.text_buf.len {
        return hokka_measure_text_px(s[0], s.len, st.font_size, st.font_weight, st.is_monospace,
                                     st.is_italic, eng.text_buf[st.font_family_off as i64],
                                     st.font_family_len);
    }
    hokka_measure_text_px(s[0], s.len, st.font_size, st.font_weight, st.is_monospace,
                          st.is_italic, s[0], 0)
}

// Intersects two ClipRects; returns the tighter clip bounds.
fn intersect_clip(a: ClipRect, b: ClipRect) -> ClipRect {
    if a.w < 0.0 { return b; }
    if b.w < 0.0 { return a; }
    let x0 = if a.x > b.x { a.x } else { b.x };
    let y0 = if a.y > b.y { a.y } else { b.y };
    let ax1 = a.x + a.w; let bx1 = b.x + b.w;
    let ay1 = a.y + a.h; let by1 = b.y + b.h;
    let x1 = if ax1 < bx1 { ax1 } else { bx1 };
    let y1 = if ay1 < by1 { ay1 } else { by1 };
    let w = if x1 > x0 { x1 - x0 } else { 0.0 };
    let h = if y1 > y0 { y1 - y0 } else { 0.0 };
    ClipRect { x: x0, y: y0, w: w, h: h }
}

// Emits a SCENE_RECT record and returns its index in eng.scene.
fn emit_rect(x: f32, y: f32, w: f32, h: f32, bg: u32, bcol: u32, bw: f32, rad: f32,
             dense: u32, clip: ClipRect) -> i64 {
    let idx = eng.scene.len;
    let sid = eng.nodes[dense].slot_id;
    let gen = if sid < eng.slots.len { eng.slots[sid].gen } else { 1 };
    eng.scene.push(SceneItem {
        kind: SCENE_RECT,
        is_monospace: 0,
        is_italic: 0,
        text_deco: 0,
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
        clip_x: clip.x,
        clip_y: clip.y,
        clip_w: clip.w,
        clip_h: clip.h,
        img_id: 0,
        font_family_off: 0,
        font_family_len: 0,
    });
    idx
}

// Emits a SCENE_TEXT record for text slice at (text_off, text_len) in eng.text_buf.
fn emit_text(x: f32, y: f32, w: f32, h: f32, st: Style, text_off: u32, text_len: u32,
             dense: u32, clip: ClipRect) {
    if text_len == 0 { return; }
    let sid = eng.nodes[dense].slot_id;
    let gen = if sid < eng.slots.len { eng.slots[sid].gen } else { 1 };
    if st.display == DISPLAY_INLINE && st.bg_color != 0 {
        let _ = emit_rect(x - 2.0, y, w + 4.0, h, st.bg_color, 0, 0.0, 3.0, dense, clip);
    }
    eng.scene.push(SceneItem {
        kind: SCENE_TEXT,
        is_monospace: st.is_monospace,
        is_italic: st.is_italic,
        text_deco: st.text_deco,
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
        clip_x: clip.x,
        clip_y: clip.y,
        clip_w: clip.w,
        clip_h: clip.h,
        img_id: 0,
        font_family_off: st.font_family_off,
        font_family_len: st.font_family_len,
    });
}

// Flushes an active inline line, advancing cur_y by the line's height.
fn flush_inline(ic: InlineCursor&, cur_y: f32&) {
    if ic.has_content {
        ic.y += ic.line_h;
        cur_y = ic.y;
        ic.x = ic.start_x;
        ic.line_h = 0.0;
        ic.has_content = false;
    }
}

// Normalizes raw text into eng.text_buf, collapsing whitespace runs to single spaces.
fn normalize_inline_text(raw_off: u32, raw_len: u32, preserve_ws: bool) -> Attr {
    if raw_len == 0 { return Attr { .. }; }
    if preserve_ws {
        return Attr { name_off: 0, name_len: 0, val_off: raw_off, val_len: raw_len };
    }
    let out_off = eng.text_buf.len as u32;
    var prev_space = false;
    let start = raw_off as i64;
    let end = (raw_off + raw_len) as i64;
    for i in start..end {
        let c = eng.text_buf[i];
        if is_space(c) {
            if !prev_space {
                eng.text_buf.push(32);
                prev_space = true;
            }
        } else {
            eng.text_buf.push(c);
            prev_space = false;
        }
    }
    Attr {
        name_off: 0,
        name_len: 0,
        val_off: out_off,
        val_len: (eng.text_buf.len as u32) - out_off,
    }
}

// Flows a text node into the active InlineCursor, wrapping word-by-word using real
// HarfBuzz/CoreText glyph advances [M:0.5.2§10b].
fn layout_inline_text(text_off: u32, text_len: u32, st: Style, ic: InlineCursor&,
                      cur_y: f32&, preserve_ws: bool, dense: u32, clip: ClipRect) {
    if text_len == 0 { return; }
    let line_h = st.font_size * st.line_height;
    let start = text_off as i64;
    let end = (text_off + text_len) as i64;

    if preserve_ws {
        var line_s = start;
        var p = start;
        while p <= end {
            if p == end || eng.text_buf[p] == 10 {
                let llen = (p - line_s) as u32;
                if llen > 0 {
                    let lw = measure_text(eng.text_buf[line_s..p], st);
                    emit_text(ic.x, ic.y, lw, line_h, st, line_s as u32, llen, dense, clip);
                    ic.x += lw;
                    if line_h > ic.line_h { ic.line_h = line_h; }
                    ic.has_content = true;
                }
                if p < end {
                    if !ic.has_content { ic.line_h = line_h; ic.has_content = true; }
                    flush_inline(ic, cur_y);
                }
                line_s = p + 1;
            }
            p += 1;
        }
        return;
    }

    // Word-by-word horizontal flow with greedy line packing into one SCENE_TEXT per run/line.
    var pos = start;
    while pos < end {
        // Skip leading space at start of an empty line.
        if !ic.has_content {
            while pos < end && eng.text_buf[pos] == 32 { pos += 1; }
            if pos >= end { break; }
        }

        // Accumulate as many words as fit on the current line.
        let run_start = pos;
        var run_end = pos;
        var run_w: f32 = 0.0;
        let avail = ic.max_x - ic.x;

        var p = pos;
        while p < end {
            // Find end of next word (including any leading space before it).
            var wend = p;
            while wend < end && eng.text_buf[wend] == 32 { wend += 1; }
            while wend < end && eng.text_buf[wend] != 32 { wend += 1; }
            let cand_w = measure_text(eng.text_buf[run_start..wend], st);
            if cand_w <= avail || (!ic.has_content && run_end == run_start) {
                run_end = wend;
                run_w = cand_w;
                p = wend;
            } else {
                break;
            }
        }

        if run_end == run_start {
            // Current word didn't fit on the remaining line: wrap to a new line and retry.
            flush_inline(ic, cur_y);
            continue;
        }

        // Trim trailing space only if we are about to wrap to a new line.
        var emit_end = run_end;
        if run_end < end {
            while emit_end > run_start && eng.text_buf[emit_end - 1] == 32 { emit_end -= 1; }
        }
        if emit_end > run_start {
            let final_w = if emit_end == run_end {
                run_w
            } else {
                measure_text(eng.text_buf[run_start..emit_end], st)
            };
            emit_text(ic.x, ic.y, final_w, line_h, st, run_start as u32, (emit_end - run_start) as u32, dense, clip);
            ic.x += final_w;
            if line_h > ic.line_h { ic.line_h = line_h; }
            ic.has_content = true;
        }

        pos = run_end;
        if pos < end {
            flush_inline(ic, cur_y);
        }
    }
}

// Lays out an inline element subtree into the active InlineCursor.
recursive fn layout_inline_subtree(dense: u32, ic: InlineCursor&, cur_y: f32&,
                                   in_pre: bool, clip: ClipRect) {
    guard dense != NONE_U32 && dense < eng.nodes.len else { return; }
    if (eng.nodes[dense].flags & NODE_FLAG_DEAD) != 0 { return; }
    let kind = eng.nodes[dense].kind;
    let st = eng.styles[eng.nodes[dense].style_idx];
    if kind == NODE_ELEMENT && (st.display == DISPLAY_NONE || st.vis_hidden != 0) { return; }

    if kind == NODE_TEXT {
        let norm = normalize_inline_text(eng.nodes[dense].text_off, eng.nodes[dense].text_len, in_pre);
        if norm.val_len > 0 {
            layout_inline_text(norm.val_off, norm.val_len, st, ic, cur_y, in_pre, dense, clip);
        }
        return;
    }

    if eng.nodes[dense].tag == TAG_BR {
        if !ic.has_content {
            ic.line_h = st.font_size * st.line_height;
            ic.has_content = true;
        }
        flush_inline(ic, cur_y);
        return;
    }

    var ch = eng.nodes[dense].first_child;
    while ch != NONE_U32 {
        layout_inline_subtree(ch, ic, cur_y, in_pre, clip);
        ch = eng.nodes[ch].next_sibling;
    }
}

// Returns true if node `dense` is a block-level (or flex) container element.
fn is_block_elem(dense: u32) -> bool {
    if eng.nodes[dense].kind != NODE_ELEMENT { return false; }
    let d = eng.styles[eng.nodes[dense].style_idx].display;
    d == DISPLAY_BLOCK || d == DISPLAY_FLEX
}

// Lays out a block subtree rooted at `dense` inside `(x, avail_w)` at `cur_y`.
recursive fn layout_block(dense: u32, x: f32, avail_w: f32, cur_y: f32&,
                          in_pre: bool, li_index: u32, clip: ClipRect) {
    guard dense != NONE_U32 && dense < eng.nodes.len else { return; }
    if (eng.nodes[dense].flags & NODE_FLAG_DEAD) != 0 { return; }
    let kind = eng.nodes[dense].kind;
    let st = eng.styles[eng.nodes[dense].style_idx];
    if kind == NODE_ELEMENT && (st.display == DISPLAY_NONE || st.vis_hidden != 0) { return; }

    if kind == NODE_DOCUMENT {
        var ch = eng.nodes[dense].first_child;
        while ch != NONE_U32 {
            layout_block(ch, x, avail_w, cur_y, false, 0, clip);
            ch = eng.nodes[ch].next_sibling;
        }
        return;
    }

    let tag = eng.nodes[dense].tag;
    if tag == TAG_HR {
        cur_y += st.margin_top;
        let _ = emit_rect(x, cur_y, avail_w, 1.0, st.bg_color, 0, 0.0, 0.0, dense, clip);
        cur_y += 1.0 + st.margin_bottom;
        return;
    }

    // Block geometry: respect CSS content-box (default) vs border-box [M:H0].
    cur_y += st.margin_top;
    let box_x = x + st.margin_left;
    let horiz_chrome = 2.0 * st.border_width + st.pad_left + st.pad_right;
    var box_w = avail_w - st.margin_left - st.margin_right;
    if st.width >= 0.0 {
        box_w = if st.box_sizing == 1 { st.width } else { st.width + horiz_chrome };
    }
    if st.max_width >= 0.0 {
        let mw = if st.box_sizing == 1 { st.max_width } else { st.max_width + horiz_chrome };
        if mw < box_w { box_w = mw; }
    }
    if box_w < 32.0 { box_w = 32.0; }

    let box_top = cur_y;
    // Skip painting bg_color on the node whose background propagated to the viewport canvas.
    let paint_bg = if dense == eng.canvas_bg_node { 0 as u32 } else { st.bg_color };
    var bg_idx: i64 = -1;
    if paint_bg != 0 || st.border_width > 0.0 {
        bg_idx = emit_rect(box_x, box_top, box_w, 0.0, paint_bg, st.border_color,
                           st.border_width, st.border_radius, dense, clip);
    }

    cur_y += st.border_width + st.pad_top;
    let inner_x = box_x + st.border_width + st.pad_left;
    var inner_w = box_w - horiz_chrome;
    if inner_w < 16.0 { inner_w = 16.0; }

    // Clip children if overflow: hidden is set on this block.
    let child_clip = if st.overflow_hide != 0 {
        intersect_clip(clip, ClipRect { x: box_x, y: box_top, w: box_w, h: 1000000.0 })
    } else {
        clip
    };

    // Draw list marker for <li> elements.
    if tag == TAG_LI && st.list_none == 0 {
        let marker_off = eng.text_buf.len as u32;
        if li_index > 0 { format(eng.text_buf, li_index, "."); }
        else { eng.text_buf.append("•"); }
        let marker_len = (eng.text_buf.len as u32) - marker_off;
        emit_text(inner_x - 16.0, cur_y, 14.0, st.font_size * st.line_height, st,
                  marker_off, marker_len, dense, child_clip);
    }

    let child_pre = in_pre || tag == TAG_PRE;

    // CSS Flexbox / Grid row layout [M:M3] & HTML table rows (<tr>): lay out visible element children side-by-side.
    if (st.display == DISPLAY_FLEX && st.flex_dir == 0) || tag == TAG_TR {
        var n_items: i64 = 0;
        var n_auto: i64 = 0;
        var fixed_w: f32 = 0.0;
        var fch = eng.nodes[dense].first_child;
        while fch != NONE_U32 {
            if eng.nodes[fch].kind == NODE_ELEMENT &&
               eng.styles[eng.nodes[fch].style_idx].display != DISPLAY_NONE &&
               eng.styles[eng.nodes[fch].style_idx].vis_hidden == 0 {
                let ist = eng.styles[eng.nodes[fch].style_idx];
                n_items += 1;
                if ist.width >= 0.0 {
                    let iw = if ist.box_sizing == 1 { ist.width }
                             else { ist.width + 2.0 * ist.border_width + ist.pad_left + ist.pad_right };
                    fixed_w += iw;
                } else {
                    n_auto += 1;
                }
            }
            fch = eng.nodes[fch].next_sibling;
        }
        if n_items > 0 {
            let total_gap = st.gap * (n_items - 1);
            let rem_w = inner_w - fixed_w - total_gap;
            var col_w = if n_auto > 0 && rem_w > 0.0 { rem_w / n_auto } else { (inner_w - total_gap) / n_items };
            if col_w < 24.0 { col_w = 24.0; }
            var fx = inner_x;
            let row_top = cur_y;
            var max_bot = row_top;
            fch = eng.nodes[dense].first_child;
            while fch != NONE_U32 {
                if eng.nodes[fch].kind == NODE_ELEMENT &&
                   eng.styles[eng.nodes[fch].style_idx].display != DISPLAY_NONE &&
                   eng.styles[eng.nodes[fch].style_idx].vis_hidden == 0 {
                    var item_y = row_top;
                    let item_st = eng.styles[eng.nodes[fch].style_idx];
                    let item_w = if item_st.width >= 0.0 {
                        if item_st.box_sizing == 1 { item_st.width }
                        else { item_st.width + 2.0 * item_st.border_width + item_st.pad_left + item_st.pad_right }
                    } else { col_w };
                    layout_block(fch, fx, item_w, item_y, child_pre, 0, child_clip);
                    if item_y > max_bot { max_bot = item_y; }
                    fx += item_w + st.gap;
                }
                fch = eng.nodes[fch].next_sibling;
            }
            cur_y = max_bot;
        }
    } else {
        var ic = InlineCursor {
            x: inner_x,
            y: cur_y,
            start_x: inner_x,
            max_x: inner_x + inner_w,
            line_h: 0.0,
            has_content: false,
        };

        var child_li: u32 = 0;
        var ch = eng.nodes[dense].first_child;
        while ch != NONE_U32 {
            if is_block_elem(ch) {
                flush_inline(ic, cur_y);
                var next_li: u32 = 0;
                if tag == TAG_OL && eng.nodes[ch].tag == TAG_LI {
                    child_li += 1;
                    next_li = child_li;
                }
                layout_block(ch, inner_x, inner_w, cur_y, child_pre, next_li, child_clip);
                ic.y = cur_y;
                ic.x = inner_x;
            } else {
                ic.y = cur_y;
                layout_inline_subtree(ch, ic, cur_y, child_pre, child_clip);
            }
            ch = eng.nodes[ch].next_sibling;
        }
        flush_inline(ic, cur_y);
    }

    cur_y += st.pad_bottom + st.border_width;
    let box_h = cur_y - box_top;
    if bg_idx >= 0 {
        eng.scene[bg_idx].h = box_h;
    }
    // Patch actual clip height on children emitted inside an overflow:hidden block.
    if st.overflow_hide != 0 && bg_idx >= 0 {
        let final_clip = intersect_clip(clip, ClipRect { x: box_x, y: box_top, w: box_w, h: box_h });
        for k in (bg_idx + 1)..eng.scene.len {
            if eng.scene[k].clip_w >= 0.0 && eng.scene[k].clip_h > box_h {
                eng.scene[k].clip_h = final_clip.h;
            }
        }
    }
    cur_y += st.margin_bottom;
}

// Computes full document layout for `viewport_w` and writes directly into eng.scene [M:Y5].
fn layout_document(viewport_w: f32) -> u32 {
    eng.viewport_w = if viewport_w > 64.0 { viewport_w } else { 900.0 };
    eng.scene.clear();
    eng.content_height = 0.0;
    guard eng.doc_root != NONE_U32 else {
        eng.scene_dirty = false;
        return 0;
    }

    var cur_y: f32 = 0.0;
    layout_block(eng.doc_root, 0.0, eng.viewport_w, cur_y, false, 0, ClipRect { .. });
    eng.content_height = cur_y;
    eng.scene_dirty = false;
    eng.scene.len as u32
}

// Hit-tests `(x, y)` against Scene IR in reverse paint order, returning the enclosing
// `<a href="...">` value slice if the hit node is inside a link [M:0.5.2§10d] [M:M2].
fn hit_test_href(x: f32, y: f32) -> const u8[:] {
    var i = eng.scene.len - 1;
    while i >= 0 {
        let it .= eng.scene[i];
        if x >= it.x && x <= it.x + it.w && y >= it.y && y <= it.y + it.h {
            if it.dom_slot < eng.slots.len && eng.slots[it.dom_slot].alive {
                var cur = eng.slots[it.dom_slot].dense;
                var hops: i32 = 0;
                while cur != NONE_U32 && cur < eng.nodes.len && hops < 128 {
                    if eng.nodes[cur].kind == NODE_ELEMENT && eng.nodes[cur].tag == TAG_A {
                        let ha = find_attr(cur, "href");
                        if ha.val_len > 0 {
                            return eng.text_buf[(ha.val_off as i64)..((ha.val_off + ha.val_len) as i64)];
                        }
                    }
                    cur = eng.nodes[cur].parent;
                    hops += 1;
                }
            }
        }
        i -= 1;
    }
    ""
}
