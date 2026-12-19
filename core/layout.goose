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
//   - Grid track sizing and numeric, named and automatic item placement
//   - True inline formatting context: mixed spans/strong/em/a/code flow on
//     one horizontal line, apply first-line text-indent, wrap word-by-word,
//     and align boxes per CSS 2.1 §10.8.1 (strut, baseline, middle, top, bottom)
//   - Overflow clipping propagation into SceneItem clip_x/y/w/h with empty-clip
//     suppression [M:0.5.2§10b]
//   - Positioned border-box heights and vertical auto margins (CSS 2.2 §10.6.4)
//   - CSS UI §3 outline painting and CSS 2.1 §9.9 z-index stacking contexts
//   - Scene IR -> DOM slot link hit-testing (hit_test_href)
//   - Bounded HTML table column sizing and row-group span occupancy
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
//   - Flex and Grid item margins never collapse with their contents.
//
// MONOGRAPH   [M:Y5] [M:Y8] [M:I9] [M:K2] [M:0.5.2§10b] [M:M1c]
// ============================================================================

import types;
import dom;
import html;
import css_values;
import css_length;
import css_shorthands;
import css_style_types;

// Leaf C text shaper (HarfBuzz+FreeType on Linux, CoreText on macOS).
// Guaranteed never to call back into Goose [M:Y8].
extern fn hokka_measure_text_px(first: const u8&, len: i64, font_size: f32,
                                font_weight: u32, is_mono: u8, is_italic: u8,
                                ff_first: const u8&, ff_len: i64) -> f32;
extern fn hokka_svg_begin(w: u32, h: u32);
extern fn hokka_svg_path(d_first: const u8&, d_len: i64, ox: f32, oy: f32, sx: f32, sy: f32,
                         argb_color: u32, evenodd: u8);
extern fn hokka_svg_stroke(d_first: const u8&, d_len: i64, ox: f32, oy: f32, sx: f32, sy: f32,
                           argb_color: u32, width_px: f32, linecap: u8);
extern fn hokka_svg_finish() -> u32;

// Active clip rectangle inherited from overflow:hidden ancestors (w < 0 = unclipped).
struct ClipRect {
    x: f32 = 0.0,
    y: f32 = 0.0,
    w: f32 = -1.0,
    h: f32 = -1.0,
}


// Pending adjoining vertical margin state for CSS 2.1 §8.3.1 collapsing.
// Collapses to max(positive margins) + min(negative margins).
struct MarginState {
    pos: f32 = 0.0,
    neg: f32 = 0.0,
}

fn margin_add(ms: MarginState&, m: f32) {
    if m > 0.0 {
        if m > ms.pos { ms.pos = m; }
    } else if m < 0.0 {
        if m < ms.neg { ms.neg = m; }
    }
}

fn margin_resolve(ms: MarginState) -> f32 { ms.pos + ms.neg }

fn margin_clear(ms: MarginState&) {
    ms.pos = 0.0;
    ms.neg = 0.0;
}

// Horizontal inline cursor shared across sibling inline nodes inside one block.
struct InlineCursor {
    x:              f32  = 0.0,
    y:              f32  = 0.0,
    start_x:        f32  = 0.0,
    max_x:          f32  = 0.0,
    clip_x:         f32  = 0.0,        // overflow:hidden ancestor box for line clipping
    clip_w:         f32  = -1.0,       // < 0: unclipped
    containing_h:   f32  = -1.0,
    line_h:         f32  = 0.0,
    line_ascent:    f32  = 0.0,
    line_descent:   f32  = 0.0,
    line_start_idx: i64  = 0,
    line_item_start: i64 = 0,
    text_align:     u8   = 0,
    has_content:    bool = false,
    prev_was_space: bool = true,
    owner:          u32  = 4294967295, // block that owns these line boxes
    cb_x:           f32  = 0.0,        // containing block for positioned descendants
    cb_y:           f32  = 0.0,
    cb_w:           f32  = -1.0,       // < 0: use the viewport
    cb_h:           f32  = -1.0,
    pct_w:          f32  = -1.0,       // percentage widths resolve against owning block width (< 0: use line width)
    pending_indent: f32  = 0.0,        // CSS Text §4.1 first-line text-indent waiting to be consumed
    in_pre:         bool = false,      // true when inside a preformatted container
}

// Resolves a computed percentage at the point its axis and reference box are known.
fn resolve_box_length(units: u32, bit: u32, value: f32, basis: f32, indefinite: f32) -> f32 {
    if (units & bit) == 0 { return value; }
    if basis < 0.0 { return indefinite; }
    basis * (value / 100.0)
}

// Converts a transient style copy to used geometry without touching the shared style table.
fn resolve_box_style(st: Style&, w: f32, h: f32) {
    let u = st.box_units;
    if (u & (((1 << 18) - 1) | LEN_TEXT_INDENT)) == 0 { return; }
    st.width = resolve_box_length(u, LEN_WIDTH, st.width, w, -1.0);
    st.height = resolve_box_length(u, LEN_HEIGHT, st.height, h, -1.0);
    st.min_width = resolve_box_length(u, LEN_MIN_WIDTH, st.min_width, w, 0.0);
    st.min_height = resolve_box_length(u, LEN_MIN_HEIGHT, st.min_height, h, 0.0);
    st.max_width = resolve_box_length(u, LEN_MAX_WIDTH, st.max_width, w, -1.0);
    st.max_height = resolve_box_length(u, LEN_MAX_HEIGHT, st.max_height, h, -1.0);
    st.pos_top = resolve_box_length(u, LEN_TOP, st.pos_top, h, -1e9);
    st.pos_right = resolve_box_length(u, LEN_RIGHT, st.pos_right, w, -1e9);
    st.pos_bottom = resolve_box_length(u, LEN_BOTTOM, st.pos_bottom, h, -1e9);
    st.pos_left = resolve_box_length(u, LEN_LEFT, st.pos_left, w, -1e9);
    st.margin_top = resolve_box_length(u, LEN_MARGIN_T, st.margin_top, w, 0.0);
    st.margin_right = resolve_box_length(u, LEN_MARGIN_R, st.margin_right, w, 0.0);
    st.margin_bottom = resolve_box_length(u, LEN_MARGIN_B, st.margin_bottom, w, 0.0);
    st.margin_left = resolve_box_length(u, LEN_MARGIN_L, st.margin_left, w, 0.0);
    st.pad_top = resolve_box_length(u, LEN_PAD_T, st.pad_top, w, 0.0);
    st.pad_right = resolve_box_length(u, LEN_PAD_R, st.pad_right, w, 0.0);
    st.pad_bottom = resolve_box_length(u, LEN_PAD_B, st.pad_bottom, w, 0.0);
    st.pad_left = resolve_box_length(u, LEN_PAD_L, st.pad_left, w, 0.0);
    st.text_indent = resolve_box_length(u, LEN_TEXT_INDENT, st.text_indent, w, 0.0);
    st.box_units = u & (LEN_AUTO_L | LEN_AUTO_R | LEN_AUTO_T | LEN_AUTO_B);
}

// Resolves a block's definite content height for child percentage heights.
fn definite_box_height(st: Style, forced_h: f32) -> f32 {
    if forced_h < 0.0 && st.height < 0.0 { return -1.0; }
    let h = if forced_h >= 0.0 { forced_h } else { st.height };
    if forced_h < 0.0 && st.box_sizing == 0 { return h; }
    let content_h = h - 2.0 * st.border_width - st.pad_top - st.pad_bottom;
    if content_h > 0.0 { content_h } else { 0.0 }
}

// Measures UTF-8 slice `s` in pixels via the platform HarfBuzz/CoreText shaper [M:0.5.2§10b].
fn measure_text(eng: Engine&, s: const u8[:], st: Style) -> f32 {
    if s.len == 0 { return 0.0; }
    if st.font_family_len > 0 && (st.font_family_off + st.font_family_len) <= eng.text_buf.len {
        return hokka_measure_text_px(s[0], s.len, st.font_size, st.font_weight, st.is_monospace,
                                     st.is_italic, eng.text_buf[st.font_family_off as i64],
                                     st.font_family_len);
    }
    hokka_measure_text_px(s[0], s.len, st.font_size, st.font_weight, st.is_monospace,
                          st.is_italic, s[0], 0)
}

// Keeps transient eng.scene_z synchronized with eng.scene length.
fn sync_scene_z(eng: Engine&) {
    while eng.scene_z.len < eng.scene.len { eng.scene_z.push(0); }
    if eng.scene_z.len > eng.scene.len { eng.scene_z.resize(eng.scene.len); }
}

// Moves freshly emitted SceneItems in [from_tail..eng.scene.len) to `insert_at`,
// preserving transient eng.scene_z alignment. Returns count of moved items.
fn insert_scene_tail_at(eng: Engine&, insert_at: i64, from_tail: i64) -> i64 {
    let n = eng.scene.len - from_tail;
    if n <= 0 || insert_at >= from_tail { return 0; }
    sync_scene_z(eng);
    var moved: SceneItem[>..] = [];
    var moved_z: i32[>..] = [];
    for k in from_tail..eng.scene.len {
        moved.push(eng.scene[k]);
        moved_z.push(eng.scene_z[k]);
    }
    eng.scene.resize(from_tail);
    eng.scene_z.resize(from_tail);
    var tail: SceneItem[>..] = [];
    var tail_z: i32[>..] = [];
    for t in insert_at..from_tail {
        tail.push(eng.scene[t]);
        tail_z.push(eng.scene_z[t]);
    }
    eng.scene.resize(insert_at);
    eng.scene_z.resize(insert_at);
    for m in moved.len {
        eng.scene.push(moved[m]);
        eng.scene_z.push(moved_z[m]);
    }
    for t in tail.len {
        eng.scene.push(tail[t]);
        eng.scene_z.push(tail_z[t]);
    }
    n
}

// Emits CSS UI §3 solid outline strips around (bx, by, bw, bh) at `insert_at`
// (behind background/content). Returns number of inserted SceneItems.
fn insert_outline_rects(eng: Engine&, insert_at: i64, bx: f32, by: f32, bw: f32, bh: f32,
                        st: Style, dense: u32, clip: ClipRect) -> i64 {
    if st.outline_style == 0 || st.outline_width <= 0.0 || st.outline_color == 0 { return 0; }
    if bw <= 0.0 && bh <= 0.0 { return 0; }
    let ow = st.outline_width;
    let before = eng.scene.len;
    let _ = emit_rect(eng, bx - ow, by - ow, bw + 2.0 * ow, ow, st.outline_color, 0, 0.0, 0.0, dense, clip);
    let _ = emit_rect(eng, bx - ow, by + bh, bw + 2.0 * ow, ow, st.outline_color, 0, 0.0, 0.0, dense, clip);
    if bh > 0.0 {
        let _ = emit_rect(eng, bx - ow, by, ow, bh, st.outline_color, 0, 0.0, 0.0, dense, clip);
        let _ = emit_rect(eng, bx + bw, by, ow, bh, st.outline_color, 0, 0.0, 0.0, dense, clip);
    }
    insert_scene_tail_at(eng, insert_at, before)
}

// Stably sorts SceneItems in [start..end) by ascending eng.scene_z (CSS 2.1 §9.9).
fn sort_scene_by_z(eng: Engine&, start: i64, end: i64) {
    sync_scene_z(eng);
    if end - start <= 1 { return; }
    var any_nz = false;
    for k in start..end {
        if eng.scene_z[k] != 0 { any_nz = true; break; }
    }
    if !any_nz { return; }
    // Insertion sort is stable and fast on small per-context ranges.
    for i in (start + 1)..end {
        let it = eng.scene[i];
        let zv = eng.scene_z[i];
        var j = i - 1;
        while j >= start && eng.scene_z[j] > zv {
            eng.scene[j + 1] = eng.scene[j];
            eng.scene_z[j + 1] = eng.scene_z[j];
            j -= 1;
        }
        eng.scene[j + 1] = it;
        eng.scene_z[j + 1] = zv;
    }
}

// Finalizes stacking-context sorting, z-index stamping, and opacity group markers for a laid-out box.
fn finish_stacking_group(eng: Engine&, box_start: i64, content_start: i64, st: Style) {
    sync_scene_z(eng);
    let end = eng.scene.len;
    if box_start >= end { return; }
    let has_z = st.position != POS_STATIC && st.z_index != 0;
    if has_z || st.opacity < 1.0 {
        sort_scene_by_z(eng, content_start, end);
    }
    if st.opacity < 1.0 {
        // Compute tight group bounds over [box_start..end) and wrap with SCENE_GROUP_BEGIN/END [M:Y5].
        var gx0: f32 = 1e9;
        var gy0: f32 = 1e9;
        var gx1: f32 = -1e9;
        var gy1: f32 = -1e9;
        var slot: u32 = 0;
        var gen: u32 = 0;
        for k in box_start..end {
            let it .= eng.scene[k];
            if it.kind == SCENE_GROUP_BEGIN || it.kind == SCENE_GROUP_END { continue; }
            if slot == 0 { slot = it.dom_slot; gen = it.dom_gen; }
            if it.x < gx0 { gx0 = it.x; }
            if it.y < gy0 { gy0 = it.y; }
            if it.x + it.w > gx1 { gx1 = it.x + it.w; }
            if it.y + it.h > gy1 { gy1 = it.y + it.h; }
        }
        if gx1 > gx0 && gy1 > gy0 {
            let before = eng.scene.len;
            eng.scene.push(SceneItem {
                kind: SCENE_GROUP_BEGIN,
                x: gx0, y: gy0, w: gx1 - gx0, h: gy1 - gy0,
                opacity: st.opacity, dom_slot: slot, dom_gen: gen
            });
            let _ = insert_scene_tail_at(eng, box_start, before);
            eng.scene.push(SceneItem {
                kind: SCENE_GROUP_END,
                x: gx0, y: gy0, w: gx1 - gx0, h: gy1 - gy0,
                dom_slot: slot, dom_gen: gen
            });
            sync_scene_z(eng);
        }
    }
    let final_end = eng.scene.len;
    if has_z {
        for k in box_start..final_end { eng.scene_z[k] = st.z_index; }
    }
}

// True if `st` establishes a block formatting context via overflow (hidden/scroll/auto).
// Per CSS Overflow Level 3 §3.1, `overflow: clip` does NOT establish a BFC.
fn overflow_establishes_bfc(st: Style) -> bool {
    return st.overflow_x == OVERFLOW_HIDDEN || st.overflow_x == OVERFLOW_SCROLL || st.overflow_x == OVERFLOW_AUTO ||
           st.overflow_y == OVERFLOW_HIDDEN || st.overflow_y == OVERFLOW_SCROLL || st.overflow_y == OVERFLOW_AUTO;
}

// Builds an axis-aware ClipRect for a box's independent overflow-x / overflow-y.
// Unclipped axes extend far beyond the box while clipped axes match the box edge.
fn overflow_clip_rect(outer: ClipRect, box_x: f32, box_y: f32, box_w: f32, box_h: f32, st: Style) -> ClipRect {
    let clip_x_axis = st.overflow_x != OVERFLOW_VISIBLE;
    let clip_y_axis = st.overflow_y != OVERFLOW_VISIBLE;
    if !clip_x_axis && !clip_y_axis {
        return outer;
    }
    let unbounded: f32 = 1000000.0;
    let cx = if clip_x_axis { box_x } else { -unbounded };
    let cw = if clip_x_axis { box_w } else { unbounded * 2.0 };
    let cy = if clip_y_axis { box_y } else { -unbounded };
    let ch = if clip_y_axis { box_h } else { unbounded * 2.0 };
    return intersect_clip(outer, ClipRect { x: cx, y: cy, w: cw, h: ch });
}

// True when a clip rectangle has a non-negative size <= 0 on either axis.
fn clip_is_empty(c: ClipRect) -> bool {
    (c.w >= 0.0 && c.w <= 0.0) || (c.h >= 0.0 && c.h <= 0.0)
}

// True when SceneItem `it` lies completely outside its non-empty clip rect [M:0.5.2§10b].
fn item_outside_clip(it: SceneItem, c: ClipRect) -> bool {
    if it.kind == SCENE_GROUP_BEGIN || it.kind == SCENE_GROUP_END { return false; }
    if c.w < 0.0 || c.h < 0.0 { return false; }
    if clip_is_empty(c) { return true; }
    let margin_px = if it.kind == SCENE_RECT { it.border_width } else { 4.0 };
    (it.x + it.w + margin_px) <= c.x || (it.x - margin_px) >= (c.x + c.w) ||
    (it.y + it.h + margin_px) <= c.y || (it.y - margin_px) >= (c.y + c.h)
}

// Intersects two ClipRects; returns the tighter clip bounds.
fn intersect_clip(a: ClipRect, b: ClipRect) -> ClipRect {
    if a.w < 0.0 || a.h < 0.0 { return b; }
    if b.w < 0.0 || b.h < 0.0 { return a; }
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

// Intersects descendant SceneItems in [start..eng.scene.len) with `final_clip`
// (skipping position:fixed descendants) and drops empty/fully-clipped items [M:0.5.2§10b].
fn apply_final_clip(eng: Engine&, start: i64, final_clip: ClipRect, stop_node: u32) {
    let end = eng.scene.len;
    if start >= end { return; }
    var write_idx: i64 = start;
    for k in start..end {
        var it = eng.scene[k];
        if !under_fixed(eng, it.dom_slot, stop_node) {
            let item_clip = ClipRect { x: it.clip_x, y: it.clip_y, w: it.clip_w, h: it.clip_h };
            let merged = intersect_clip(item_clip, final_clip);
            it.clip_x = merged.x;
            it.clip_y = merged.y;
            it.clip_w = merged.w;
            it.clip_h = merged.h;
            if item_outside_clip(it, merged) { continue; }
        }
        eng.scene[write_idx] = it;
        write_idx += 1;
    }
    if write_idx < end { eng.scene.resize(write_idx); }
    // Items dropped by clipping keep their recorded border boxes (#252):
    // clipping hides paint, not geometry.
}

// Records the final border box of `dense` for CSSOM geometry reads (#252).
// One entry per box-generating element; unions accumulate within a pass so a
// fragmented inline box keeps its full extents.
fn record_box_rect(eng: Engine&, dense: u32, x: f32, y: f32, w: f32, h: f32) {
    guard dense < eng.nodes.len else { return; }
    let slot = eng.nodes[dense].slot_id;
    for i in eng.box_rects.len {
        if eng.box_rects[i].slot == slot {
            let r .= eng.box_rects[i];
            let x0 = if r.x < x { r.x } else { x };
            let y0 = if r.y < y { r.y } else { y };
            let x1 = if r.x + r.w > x + w { r.x + r.w } else { x + w };
            let y1 = if r.y + r.h > y + h { r.y + r.h } else { y + h };
            eng.box_rects[i].x = x0;
            eng.box_rects[i].y = y0;
            eng.box_rects[i].w = x1 - x0;
            eng.box_rects[i].h = y1 - y0;
            return;
        }
    }
    eng.box_rects.push(BoxRect { slot: slot, x: x, y: y, w: w, h: h });
}

// Shifts recorded border boxes whose slots own SceneItems in [start, end)
// by (dx, dy): the post-layout alignment passes move scene items directly,
// so retained CSSOM geometry must move with them (#252).
fn shift_box_rects(eng: Engine&, start: i64, end: i64, dx: f32, dy: f32) {
    if (dx == 0.0 && dy == 0.0) || start >= end { return; }
    let limit = if end <= eng.scene.len { end } else { eng.scene.len };
    for k in start..limit {
        let slot = eng.scene[k].dom_slot;
        for i in eng.box_rects.len {
            if eng.box_rects[i].slot == slot {
                // The loop breaks on the first matching item only; callers
                // pass ranges whose items belong to distinct boxes, or use
                // shift_scene_y (which de-duplicates slots) for shared boxes.
                eng.box_rects[i].x += dx;
                eng.box_rects[i].y += dy;
                break;
            }
        }
    }
}

// Horizontal-only retained-box shift for the alignment passes (#252).
fn shift_box_rects_x(eng: Engine&, start: i64, end: i64, dx: f32) {
    shift_box_rects(eng, start, end, dx, 0.0);
}

// Percentage basis for re-resolving an inline element's style at
// finalize time: the viewport width fallback matches flush-time
// resolution for the common px case; unresolved percentages keep the
// raw numeric value (resolve_box_length with basis -1 semantics), which
// only affects padded %-inline boxes.
fn ic_pct_basis(eng: Engine&, dense: u32) -> f32 {
    if dense < eng.nodes.len && eng.nodes[dense].parent != NONE_U32 {
        return eng.viewport_w;
    }
    eng.viewport_w
}

// Deepest open inline frame whose element is positioned (a containing
// block for abs descendants), or -1. Frames are a stack: nested positioned
// inlines shadow outer ones for their subtree only.
fn innermost_positioned_frame(eng: Engine&) -> i64 {
    var i = eng.inline_frames.len - 1;
    while i >= 0 {
        if eng.inline_frames[i].positioned != 0 { return i; }
        i -= 1;
    }
    -1
}

// True if `slot` belongs to `dense` itself or one of its descendants.
// Inline text items carry their text node's slot (emit_text uses the
// text dense), so an inline element's fragments are the union of its
// descendants' items on each line. Atomic (inline-block) interiors are
// excluded: they are separate boxes laid out by layout_block_ex.
fn slot_in_subtree(eng: Engine&, slot: u32, dense: u32) -> bool {
    guard slot < eng.slots.len && eng.slots[slot].alive else { return false; }
    var n = eng.slots[slot].dense;
    while n != NONE_U32 && n < eng.nodes.len {
        if n == dense { return true; }
        if eng.nodes[n].kind == NODE_ELEMENT
           && (eng.styles[eng.nodes[n].style_idx].display == DISPLAY_INLINE_BLOCK
               || eng.styles[eng.nodes[n].style_idx].display == DISPLAY_INLINE_FLEX
               || eng.styles[eng.nodes[n].style_idx].display == DISPLAY_INLINE_GRID) { return false; }
        n = eng.nodes[n].parent;
    }
    false
}

// Materializes one pending fragment per line box the inline frame spans,
// reading final item positions at flush time so later shift passes carry
// the fragments with the painted items (see BoxRect.line_pending).
fn flush_inline_frame_line(eng: Engine&, frame_idx: i64, line_top: f32, line_bot: f32) {
    guard frame_idx >= 0 && frame_idx < eng.inline_frames.len else { return; }
    let fr .= eng.inline_frames[frame_idx];
    let slot = fr.slot;
    // Group this element's items by (y, y+h) line extent in one scan.
    var gx0: f32[64] = [0.0; 64];
    var gy0: f32[64] = [0.0; 64];
    var gx1: f32[64] = [0.0; 64];
    var gy1: f32[64] = [0.0; 64];
    var ng: i64 = 0;
    var kx = 0;
    while kx < eng.scene.len {
        let it .= eng.scene[kx];
        if slot_in_subtree(eng, it.dom_slot, fr.dense) && it.kind != SCENE_GROUP_BEGIN && it.kind != SCENE_GROUP_END
           && it.y < line_bot + 0.5 && (it.y + it.h) > line_top - 0.5 {
            var found_g = false;
            var gi = 0;
            while gi < ng {
                if css_fabs(it.y - gy0[gi]) <= 0.5 && css_fabs((it.y + it.h) - gy1[gi]) <= 0.5 {
                    if it.x < gx0[gi] { gx0[gi] = it.x; }
                    if it.y < gy0[gi] { gy0[gi] = it.y; }
                    if it.x + it.w > gx1[gi] { gx1[gi] = it.x + it.w; }
                    if it.y + it.h > gy1[gi] { gy1[gi] = it.y + it.h; }
                    found_g = true;
                    break;
                }
                gi += 1;
            }
            if !found_g && ng < 64 {
                gx0[ng] = it.x; gy0[ng] = it.y; gx1[ng] = it.x + it.w; gy1[ng] = it.y + it.h;
                ng += 1;
            }
        }
        kx += 1;
    }
    var gi2 = 0;
    while gi2 < ng {
        var dup = false;
        var db = 0;
        while db < eng.box_rects.len {
            if eng.box_rects[db].slot == slot && eng.box_rects[db].line_pending
               && css_fabs(eng.box_rects[db].y - gy0[gi2]) <= 0.5 && css_fabs((eng.box_rects[db].y + eng.box_rects[db].h) - gy1[gi2]) <= 0.5
               && css_fabs(eng.box_rects[db].x - gx0[gi2]) <= 0.5 { dup = true; break; }
            db += 1;
        }
        if !dup {
            eng.box_rects.push(BoxRect { slot: slot, x: gx0[gi2], y: gy0[gi2], w: gx1[gi2] - gx0[gi2], h: gy1[gi2] - gy0[gi2], line_pending: true });
        }
        gi2 += 1;
    }
    var any_frag = false;
    var qb = 0;
    while qb < eng.box_rects.len {
        if eng.box_rects[qb].slot == slot && eng.box_rects[qb].line_pending { any_frag = true; break; }
        qb += 1;
    }
    if ng == 0 && !any_frag {
        // Empty inline box (CSSOM View): a zero-width box at the current
        // cursor position; finalize insets still give it padding size
        // (Chrome: an empty padded span is padding-sized).
        let lh = used_line_height(eng.styles[eng.nodes[fr.dense].style_idx]);
        eng.box_rects.push(BoxRect {
            slot: slot,
            x: fr.start_x,
            y: fr.start_y,
            w: 0.0,
            h: lh,
            line_pending: true,
        });
    }
}
// True if `dense` is an <input type="range"> (HTML §4.10.5.1.13) (#253).
fn is_range_input(eng: Engine&, dense: u32) -> bool {
    if eng.nodes[dense].kind != NODE_ELEMENT || eng.nodes[dense].tag != TAG_INPUT { return false; }
    let ta = find_attr(eng, dense, "type");
    if ta.val_len == 0 { return false; }
    ascii_ieq(eng.text_buf[(ta.val_off as i64)..((ta.val_off + ta.val_len) as i64)], "range")
}

// Parses attribute `name` of `dense` as a float; `fallback` when absent/invalid.
fn range_attr_f32(eng: Engine&, dense: u32, name: const u8[:], fallback: f32) -> f32 {
    let a = find_attr(eng, dense, name);
    if a.val_len == 0 { return fallback; }
    let s = eng.text_buf[(a.val_off as i64)..((a.val_off + a.val_len) as i64)];
    if !starts_numeric(s) { return fallback; }
    parse_f32_prefix(s)
}

// Normalised range value in [0, 1] for painting (#253): value clamped to
// [min, max]; a missing value defaults to the midpoint (HTML §4.10.5.1.13).
fn range_fraction(eng: Engine&, dense: u32) -> f32 {
    let minimum = range_attr_f32(eng, dense, "min", 0.0);
    var maximum = range_attr_f32(eng, dense, "max", 100.0);
    if maximum < minimum { maximum = minimum; }
    let va = find_attr(eng, dense, "value");
    var value = if va.val_len > 0 && starts_numeric(eng.text_buf[(va.val_off as i64)..((va.val_off + va.val_len) as i64)])
        { parse_f32_prefix(eng.text_buf[(va.val_off as i64)..((va.val_off + va.val_len) as i64)]) }
        else { (minimum + maximum) * 0.5 };
    if value < minimum { value = minimum; }
    if value > maximum { value = maximum; }
    if maximum <= minimum { return 0.0; }
    (value - minimum) / (maximum - minimum)
}

// Emits a SCENE_RECT record and returns its index in eng.scene, or -1 if clipped empty.
fn emit_rect(eng: Engine&, x: f32, y: f32, w: f32, h: f32, bg: u32, bcol: u32, bw: f32, rad: f32,
             dense: u32, clip: ClipRect) -> i64 {
    if clip_is_empty(clip) { return -1; }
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
        src_x: 0.0,
        src_y: 0.0,
        src_w: -1.0,
        src_h: -1.0,
    });
    idx
}

// Emits the range track and thumb for an input content box (#253).
// The track is a SCENE_RANGE_TRACK item (x, center_y, w, thickness, color);
// the thumb is a SCENE_RANGE_THUMB rect centred at the value fraction of
// the track (min/max/value clamped by range_fraction). Every painter maps
// kinds 6/7 onto its own leaf primitives; Scene IR stays the single source.
fn emit_range_track_thumb(eng: Engine&, dense: u32, content_x: f32, center_y: f32,
                          content_w: f32, track_t: f32, clip: ClipRect) {
    if clip_is_empty(clip) || content_w <= 0.0 { return; }
    let sid = eng.nodes[dense].slot_id;
    let gen = if sid < eng.slots.len { eng.slots[sid].gen } else { 1 };
    let track_col = argb(255, 148, 163, 184);
    // Pad the track item vertically so damage/culling footprints cover the
    // thumb; painters draw the centred line of thickness track_t (#253).
    let track_pad = if track_t * 0.5 < 8.0 { 8.0 } else { track_t * 0.5 };
    eng.scene.push(SceneItem {
        kind: SCENE_RANGE_TRACK, x: content_x, y: center_y, w: content_w, h: track_pad * 2.0,
        color: track_col, dom_slot: sid, dom_gen: gen,
        clip_x: clip.x, clip_y: clip.y, clip_w: clip.w, clip_h: clip.h,
        src_x: 0.0, src_y: 0.0, src_w: -1.0, src_h: -1.0,
    });
    let frac = range_fraction(eng, dense);
    let thumb_w = if content_w < 20.0 { content_w } else { 16.0 };
    let thumb_h = if content_w < 20.0 { track_t + 4.0 } else { 16.0 };
    var thumb_cx = content_x + frac * content_w;
    let lo = content_x + thumb_w * 0.5;
    let hi = content_x + content_w - thumb_w * 0.5;
    if hi < lo { thumb_cx = content_x + content_w * 0.5; }
    else if thumb_cx < lo { thumb_cx = lo; }
    else if thumb_cx > hi { thumb_cx = hi; }
    eng.scene.push(SceneItem {
        kind: SCENE_RANGE_THUMB, x: thumb_cx - thumb_w * 0.5, y: center_y - thumb_h * 0.5,
        w: thumb_w, h: thumb_h, color: argb(255, 23, 23, 19), radius: 8.0,
        dom_slot: sid, dom_gen: gen,
        clip_x: clip.x, clip_y: clip.y, clip_w: clip.w, clip_h: clip.h,
        src_x: 0.0, src_y: 0.0, src_w: -1.0, src_h: -1.0,
    });
}

// Emits a SCENE_TEXT record for text slice at (text_off, text_len) in eng.text_buf.
fn emit_text(eng: Engine&, x: f32, y: f32, w: f32, h: f32, st: Style, text_off: u32, text_len: u32,
             dense: u32, clip: ClipRect) {
    if text_len == 0 || clip_is_empty(clip) { return; }
    let sid = eng.nodes[dense].slot_id;
    let gen = if sid < eng.slots.len { eng.slots[sid].gen } else { 1 };
    if st.display == DISPLAY_INLINE && st.bg_color != 0 {
        let _ = emit_rect(eng, x - 2.0, y, w + 4.0, h, st.bg_color, 0, 0.0, 3.0, dense, clip);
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
        src_x: 0.0,
        src_y: 0.0,
        src_w: -1.0,
        src_h: -1.0,
    });
}

// Emits a SCENE_IMAGE record for decoded image `img_id` [M:M1c].
fn emit_image(eng: Engine&, x: f32, y: f32, w: f32, h: f32, img_id: u32, dense: u32, clip: ClipRect) {
    emit_image_src(eng, x, y, w, h, img_id, 0.0, 0.0, -1.0, -1.0, dense, clip);
}

// Emits a SCENE_IMAGE record showing sub-rect (sx,sy,sw,sh) of the decoded
// image scaled into (x,y,w,h). sw/sh <= 0 means the whole image.
fn emit_image_src(eng: Engine&, x: f32, y: f32, w: f32, h: f32, img_id: u32,
                  sx: f32, sy: f32, sw: f32, sh: f32, dense: u32, clip: ClipRect) {
    if clip_is_empty(clip) { return; }
    let sid = eng.nodes[dense].slot_id;
    let gen = if sid < eng.slots.len { eng.slots[sid].gen } else { 1 };
    eng.scene.push(SceneItem {
        kind: SCENE_IMAGE,
        is_monospace: 0,
        is_italic: 0,
        text_deco: 0,
        font_weight: 400,
        pad1: 0,
        x: x,
        y: y,
        w: w,
        h: h,
        color: 0,
        border_color: 0,
        border_width: 0.0,
        radius: 0.0,
        font_size: 0.0,
        text_off: 0,
        text_len: 0,
        dom_slot: sid,
        dom_gen: gen,
        clip_x: clip.x,
        clip_y: clip.y,
        clip_w: clip.w,
        clip_h: clip.h,
        img_id: img_id,
        font_family_off: 0,
        font_family_len: 0,
        src_x: sx,
        src_y: sy,
        src_w: sw,
        src_h: sh,
    });
}

// Resolves a bg position marker: < -1000 means percent, else px.
fn resolve_bg_pos(marker: f32, box: f32, img: f32) -> f32 {
    if marker < -1000.0 {
        let pct = (-1000.0 - marker) / 100.0;
        (box - img) * pct
    } else {
        marker
    }
}

// Emits background-image SCENE_IMAGE items for a laid-out box.
// The box is the border box (x,y,w,h). Sprite semantics (CSS Backgrounds §3):
//   - no-repeat on an axis: one tile at bg_pos on that axis; the visible
//     slice of the tile inside the box becomes the source rect, so the
//     renderer draws exactly that slice into the box (no clip needed for
//     the tile itself, only for ancestor overflow clips).
//   - repeat on an axis: the tile repeats to cover the box on that axis;
//     tiles partially outside are clipped to the box via clip.
// The source rect for no-repeat is the in-box slice; for repeat the whole
// image is the tile. Background colors are already painted as a rect.
fn emit_background(eng: Engine&, box_x: f32, box_y: f32, box_w: f32, box_h: f32,
                    st: Style, dense: u32, clip: ClipRect) {
    if st.bg_img_len == 0 || box_w <= 0.0 || box_h <= 0.0 { return; }
    var img_id: u32 = 0;
    var nat_w: f32 = 0.0;
    var nat_h: f32 = 0.0;
    var dec_w: f32 = 0.0;
    var dec_h: f32 = 0.0;
    // The first decoded record with the same URL bytes: the background's own
    // record, or an <img> that already decoded the same file.
    let want = eng.text_buf[(st.bg_img_off as i64)..((st.bg_img_off + st.bg_img_len) as i64)];
    for k in eng.images.len {
        let im .= eng.images[k];
        if im.img_id == 0 || im.src_len != st.bg_img_len { continue; }
        if bytes_eq(image_src_bytes(eng, im), want) {
            img_id = im.img_id;
            nat_w = im.nat_w as f32;
            nat_h = im.nat_h as f32;
            dec_w = im.dec_w as f32;
            dec_h = im.dec_h as f32;
            break;
        }
    }
    if img_id == 0 || nat_w <= 0.0 || nat_h <= 0.0 { return; }
    // background-size (CSS Backgrounds §3.9): pixels, % of box, or auto.
    var iw = nat_w;
    var ih = nat_h;
    if st.bg_size_w == -2.0 {
        // cover / contain: scale to fill or fit the box.
        let sx = box_w / nat_w;
        let sy = box_h / nat_h;
        let s = if sx > sy { sx } else { sy };
        iw = nat_w * s;
        ih = nat_h * s;
    } else if st.bg_size_w >= 0.0 {
        if st.bg_size_pct != 0 { iw = box_w * st.bg_size_w / 100.0; }
        else { iw = st.bg_size_w; }
        if st.bg_size_h >= 0.0 {
            if st.bg_size_pct != 0 { ih = box_h * st.bg_size_h / 100.0; }
            else { ih = st.bg_size_h; }
        } else if iw > 0.0 {
            ih = iw * nat_h / nat_w;
        }
    }
    if iw <= 0.0 || ih <= 0.0 { return; }
    // background-position (CSS Backgrounds §3.6).
    let px = resolve_bg_pos(st.bg_pos_x, box_w, iw);
    let py = resolve_bg_pos(st.bg_pos_y, box_h, ih);
    let bg_clip = intersect_clip(clip, ClipRect { x: box_x, y: box_y, w: box_w, h: box_h });
    // Tile origins on repeating axes start from the phase tile covering 0
    // (tiles at bg_pos + k*tile); no-repeat axes use a single tile at bg_pos.
    var first_x: f32 = px;
    if st.bg_repeat != 0 {
        first_x = px - ((px / iw) as i64) as f32 * iw;
    }
    var first_y: f32 = py;
    if st.bg_repeat_y != 0 {
        first_y = py - ((py / ih) as i64) as f32 * ih;
    }
    // Source rects are in decoded-variant pixels, which may be smaller than
    // intrinsic pixels after display-sized decode [M:I1].
    let px_w = if dec_w > 0.0 { dec_w } else { nat_w };
    let px_h = if dec_h > 0.0 { dec_h } else { nat_h };
    var tx: f32 = first_x;
    while tx < box_w + 0.001 {
        var ty: f32 = first_y;
        while ty < box_h + 0.001 {
            // Clip the tile to the box; the clipped slice is the source rect
            // (in image pixels) drawn into the clipped dest rect. Tiles fully
            // outside the box are skipped.
            let cx0 = if tx > 0.0 { tx } else { 0.0 };
            let cy0 = if ty > 0.0 { ty } else { 0.0 };
            let cx1 = if tx + iw < box_w { tx + iw } else { box_w };
            let cy1 = if ty + ih < box_h { ty + ih } else { box_h };
            if cx1 > cx0 && cy1 > cy0 {
                let dw = cx1 - cx0;
                let dh = cy1 - cy0;
                let sx = (cx0 - tx) / iw * px_w;
                let sy = (cy0 - ty) / ih * px_h;
                let sw = dw / iw * px_w;
                let sh = dh / ih * px_h;
                emit_image_src(eng, box_x + cx0, box_y + cy0, dw, dh, img_id, sx, sy, sw, sh, dense, bg_clip);
            }
            if st.bg_repeat_y == 0 { break; }
            ty += ih;
        }
        if st.bg_repeat == 0 { break; }
        tx += iw;
    }
}

// Parses a non-negative integer HTML attribute (e.g. width="200"), or -1 if absent/invalid.
fn parse_html_dim_attr(eng: Engine&, dense: u32, attr_name: const u8[:]) -> f32 {
    let a = find_attr(eng, dense, attr_name);
    if a.val_len == 0 { return -1.0; }
    let s = eng.text_buf[(a.val_off as i64)..((a.val_off + a.val_len) as i64)];
    var v: f32 = 0.0;
    var any = false;
    for i in s.len {
        let c = s[i];
        if c >= 48 && c <= 57 {
            v = v * 10.0 + ((c - 48) as f32);
            any = true;
        } else if any {
            break;
        }
    }
    if any { v } else { -1.0 }
}

// Applies CSS Text §4.1 text-indent once to the first formatted line of a block.
fn apply_first_line_indent(ic: InlineCursor&) {
    if !ic.has_content && ic.pending_indent != 0.0 {
        ic.x += ic.pending_indent;
        ic.pending_indent = 0.0;
    }
}

// Shifts a contiguous range of scene items vertically along with any vertical clip.
// Recorded border boxes move with their items (#252); a slot appearing in
// several items of the range shifts once.
fn shift_scene_y(eng: Engine&, start_idx: i64, end_idx: i64, dy: f32) {
    if dy == 0.0 { return; }
    let limit = if end_idx <= eng.scene.len { end_idx } else { eng.scene.len };
    for k in start_idx..limit {
        eng.scene[k].y += dy;
        if eng.scene[k].clip_h >= 0.0 { eng.scene[k].clip_y += dy; }
    }
    var shifted_slots: u32[>..] = [];
    for k in start_idx..limit {
        let slot = eng.scene[k].dom_slot;
        var seen = false;
        for s in shifted_slots.len { if shifted_slots[s] == slot { seen = true; break; } }
        if seen { continue; }
        shifted_slots.push(slot);
        for i in eng.box_rects.len {
            if eng.box_rects[i].slot == slot { eng.box_rects[i].y += dy; break; }
        }
    }
}

// Estimates baseline distance from the top of an inline box's line-height box
// using a 3:1 typographic ascent/descent split plus half-leading (CSS 2.1 §10.8.1).
fn font_ascent(font_size: f32, line_h: f32) -> f32 {
    font_size * 0.75 + (line_h - font_size) * 0.5
}

// Computes CSS 2.1 §9.4.2 / §10.8.1 zero-width strut metrics from the line owner.
fn line_strut(eng: Engine&, ic: InlineCursor, strut_a: f32&, strut_d: f32&, half_x: f32&) {
    strut_a = 0.0;
    strut_d = 0.0;
    half_x = 0.0;
    if ic.owner < eng.nodes.len {
        let ost = eng.styles[eng.nodes[ic.owner].style_idx];
        let lh = used_line_height(ost);
        strut_a = font_ascent(ost.font_size, lh);
        strut_d = lh - strut_a;
        if strut_d < 0.0 { strut_d = 0.0; }
        half_x = ost.font_size * 0.25;
    }
}

// Raises line_ascent on the active line and shifts earlier baseline/middle items
// down by the delta so they stay aligned to the shared baseline [CSS 2.1 §10.8.1].
fn grow_line_ascent(eng: Engine&, ic: InlineCursor&, new_ascent: f32) {
    if new_ascent <= ic.line_ascent { return; }
    let delta = new_ascent - ic.line_ascent;
    for i in ic.line_item_start..eng.line_items.len {
        let item .= eng.line_items[i];
        if item.valign == 0 || item.valign == 1 {
            shift_scene_y(eng, item.scene_start, item.scene_end, delta);
        }
    }
    ic.line_ascent = new_ascent;
}

// Applies CSS 2.1 §10.8.1 vertical-align for an atomic inline box or replaced
// element, initializing the parent strut and updating line_ascent / line_descent.
fn align_line_box_item(eng: Engine&, ic: InlineCursor&, scene_before: i64, box_h: f32,
                       box_baseline: f32, valign: u8) {
    var strut_a: f32 = 0.0;
    var strut_d: f32 = 0.0;
    var half_x: f32 = 0.0;
    line_strut(eng, ic, strut_a, strut_d, half_x);
    grow_line_ascent(eng, ic, strut_a);
    if strut_d > ic.line_descent { ic.line_descent = strut_d; }

    let scene_end = eng.scene.len;
    if valign == 0 || valign == 1 {
        let above = if valign == 1 { box_h * 0.5 + half_x } else { box_baseline };
        let below = if valign == 1 { box_h * 0.5 - half_x } else { box_h - box_baseline };
        grow_line_ascent(eng, ic, above);
        let dy = ic.line_ascent - above;
        shift_scene_y(eng, scene_before, scene_end, dy);
        if below > ic.line_descent { ic.line_descent = below; }
    } else if box_h > ic.line_h {
        // top (2) stays at ic.y; bottom (3) is aligned in flush_inline once line_h is final.
        ic.line_h = box_h;
    }
    let tot_h = ic.line_ascent + ic.line_descent;
    if tot_h > ic.line_h { ic.line_h = tot_h; }
    eng.line_items.push(LineBoxItem {
        scene_start: scene_before,
        scene_end: scene_end,
        valign: valign,
        height: box_h,
    });
}

// True if `dense` is an inline <svg> root element (#107).
fn is_svg_elem(eng: Engine&, dense: u32) -> bool {
    guard dense < eng.nodes.len else { return false; }
    let nd .= eng.nodes[dense];
    nd.kind == NODE_ELEMENT && nd.html_tag == HtmlTag.Svg
}

// Parses up to 4 floats from `viewBox="x y w h"` and resolves intrinsic SVG size (#107).
fn svg_intrinsic_dims(eng: Engine&, dense: u32, st: Style, out_w: f32&, out_h: f32&,
                      vb_x: f32&, vb_y: f32&, vb_w: f32&, vb_h: f32&) {
    var vx: f32 = 0.0;
    var vy: f32 = 0.0;
    var vw: f32 = 300.0;
    var vh: f32 = 150.0;
    let vb = find_attr(eng, dense, "viewBox");
    if vb.val_len > 0 {
        let s = eng.text_buf[(vb.val_off as i64)..((vb.val_off + vb.val_len) as i64)];
        var nums: f32[4] = [0.0; 4];
        var cnt: i64 = 0;
        var p: i64 = 0;
        while p < s.len && cnt < 4 {
            while p < s.len && (s[p] <= 32 || s[p] == 44) { p += 1; }
            if p >= s.len { break; }
            let q = p;
            while p < s.len && s[p] > 32 && s[p] != 44 { p += 1; }
            nums[cnt] = parse_f32_prefix(s[q..p]);
            cnt += 1;
        }
        if cnt == 4 && nums[2] > 0.0 && nums[3] > 0.0 {
            vx = nums[0];
            vy = nums[1];
            vw = nums[2];
            vh = nums[3];
        }
    }
    vb_x = vx;
    vb_y = vy;
    vb_w = vw;
    vb_h = vh;
    var w = if st.width >= 0.0 { st.width } else { parse_html_dim_attr(eng, dense, "width") };
    var h = if st.height >= 0.0 { st.height } else { parse_html_dim_attr(eng, dense, "height") };
    if w >= 0.0 && h < 0.0 && vw > 0.0 { h = w * vh / vw; }
    else if h >= 0.0 && w < 0.0 && vh > 0.0 { w = h * vw / vh; }
    else if w < 0.0 && h < 0.0 { w = vw; h = vh; }
    if w < 0.0 { w = 0.0; }
    if h < 0.0 { h = 0.0; }
    out_w = w;
    out_h = h;
}

// SVG paint inherited down the <svg> / <g> tree (SVG 1.1 §11.2). A colour
// with alpha 0 paints nothing; `stroke` starts unset, as the spec says.
struct SvgPaint {
    fill:         u32 = 0,
    stroke:       u32 = 0,
    stroke_width: f32 = 1.0,   // user units
    linecap:      u8  = 0,     // 0 butt, 1 round, 2 square
}

// The value of attribute `name` on `node`, or an empty slice.
fn svg_attr(eng: Engine&, node: u32, name: const u8[:]) -> const u8[:] {
    let attr = find_attr(eng, node, name);
    if attr.val_len == 0 { return eng.text_buf[0..0]; }
    return eng.text_buf[(attr.val_off as i64)..((attr.val_off + attr.val_len) as i64)];
}

// Resolves a fill or stroke value: `none` is transparent, `currentColor` is
// the element colour, an unparsable value keeps `inherited`.
fn svg_paint_color(eng: Engine&, value: const u8[:], inherited: u32, current: u32) -> u32 {
    if value.len == 0 { return inherited; }
    if ascii_ieq(value, "none") { return 0; }
    if ascii_ieq(value, "currentcolor") { return current; }
    let parsed = parse_color(eng, value);
    if (parsed >> 32) != 0 { return (parsed & 4294967295) as u32; }
    return inherited;
}

// Applies the presentation attributes of `node` over the inherited paint.
fn svg_apply_paint(eng: Engine&, node: u32, paint: SvgPaint&, current: u32) {
    paint.fill = svg_paint_color(eng, svg_attr(eng, node, "fill"), paint.fill, current);
    paint.stroke = svg_paint_color(eng, svg_attr(eng, node, "stroke"), paint.stroke, current);
    let width = svg_attr(eng, node, "stroke-width");
    if width.len > 0 {
        let w = parse_f32_prefix(width);
        if w >= 0.0 { paint.stroke_width = w; }
    }
    let cap = svg_attr(eng, node, "stroke-linecap");
    if ascii_ieq(cap, "butt") { paint.linecap = 0; }
    else if ascii_ieq(cap, "round") { paint.linecap = 1; }
    else if ascii_ieq(cap, "square") { paint.linecap = 2; }
}

// Walks <svg> / <g> children recursively and rasterizes <path> fill, then
// stroke (#107).
recursive fn svg_rasterize_children(eng: Engine&, parent: u32, inherited: SvgPaint, current: u32,
                                    ox: f32, oy: f32, sx: f32, sy: f32, depth: i32) {
    guard depth < 8 else { return; }
    var ch = eng.nodes[parent].first_child;
    while ch != NONE_U32 {
        let cn .= eng.nodes[ch];
        if cn.kind == NODE_ELEMENT {
            let tname = node_tag_name(eng, ch);
            var paint = inherited;
            svg_apply_paint(eng, ch, paint, current);
            if tname == "path" {
                let da = find_attr(eng, ch, "d");
                if da.val_len > 0 && (da.val_off as i64) < eng.text_buf.len {
                    let eo: u8 = if ascii_ieq(svg_attr(eng, ch, "fill-rule"), "evenodd") { 1 } else { 0 };
                    hokka_svg_path(eng.text_buf[da.val_off as i64], da.val_len as i64, ox, oy, sx, sy, paint.fill, eo);
                    // The stroke scales with the user-space transform.
                    let width_px = paint.stroke_width * (sx + sy) * 0.5;
                    hokka_svg_stroke(eng.text_buf[da.val_off as i64], da.val_len as i64, ox, oy, sx, sy,
                                     paint.stroke, width_px, paint.linecap);
                }
            } else if tname == "g" || tname == "svg" {
                svg_rasterize_children(eng, ch, paint, current, ox, oy, sx, sy, depth + 1);
            }
        }
        ch = cn.next_sibling;
    }
}

// Lays out and paints an inline <svg> element (<path>, <rect>, <circle>) (#107).
fn layout_svg_inline(eng: Engine&, dense: u32, st: Style, ic: InlineCursor&, cur_y: f32&, clip: ClipRect) {
    var w: f32 = 0.0; var h: f32 = 0.0;
    var vx: f32 = 0.0; var vy: f32 = 0.0; var vw: f32 = 300.0; var vh: f32 = 150.0;
    svg_intrinsic_dims(eng, dense, st, w, h, vx, vy, vw, vh);
    if w <= 0.0 || h <= 0.0 { return; }
    let total_w = st.margin_left + w + st.margin_right;
    if ic.has_content && (ic.x + total_w) > ic.max_x { flush_inline(eng, ic, cur_y); }
    apply_first_line_indent(ic);
    if !ic.has_content { ic.line_start_idx = eng.scene.len; }
    let scene_before = eng.scene.len;
    let bx = ic.x + st.margin_left;
    let by = ic.y + st.margin_top;
    if (st.bg_color >> 24) != 0 { let _ = emit_rect(eng, bx, by, w, h, st.bg_color, 0, 0.0, 0.0, dense, clip); }
    let sx = if vw > 0.0 { w / vw } else { 1.0 };
    let sy = if vh > 0.0 { h / vh } else { 1.0 };
    let pw = if w >= 1.0 { w as u32 } else { 1 };
    let ph = if h >= 1.0 { h as u32 } else { 1 };
    hokka_svg_begin(pw, ph);
    // The root <svg>'s own presentation attributes apply to its children.
    var paint = SvgPaint { fill: st.color, .. };
    svg_apply_paint(eng, dense, paint, st.color);
    svg_rasterize_children(eng, dense, paint, st.color, -vx * sx, -vy * sy, sx, sy, 0);
    let img_id = hokka_svg_finish();
    if img_id > 0 {
        emit_image(eng, bx, by, w, h, img_id, dense, clip);
    }
    var ch = eng.nodes[dense].first_child;
    while ch != NONE_U32 {
        let cn .= eng.nodes[ch];
        if cn.kind == NODE_ELEMENT {
            let tname = node_tag_name(eng, ch);
            let fa = find_attr(eng, ch, "fill");
            var col = st.color;
            if fa.val_len > 0 {
                let fc = parse_color(eng, eng.text_buf[(fa.val_off as i64)..((fa.val_off + fa.val_len) as i64)]);
                if (fc >> 32) != 0 { col = (fc & 4294967295) as u32; }
            }
            if tname == "rect" {
                let rx = parse_html_dim_attr(eng, ch, "x");
                let ry = parse_html_dim_attr(eng, ch, "y");
                let rw = parse_html_dim_attr(eng, ch, "width");
                let rh = parse_html_dim_attr(eng, ch, "height");
                if rw > 0.0 && rh > 0.0 {
                    let _ = emit_rect(eng, bx + ((if rx > 0.0 { rx } else { 0.0 }) - vx) * sx,
                                      by + ((if ry > 0.0 { ry } else { 0.0 }) - vy) * sy,
                                      rw * sx, rh * sy, col, 0, 0.0, 0.0, ch, clip);
                }
            } else if tname == "circle" {
                let cx = parse_html_dim_attr(eng, ch, "cx");
                let cy = parse_html_dim_attr(eng, ch, "cy");
                let r = parse_html_dim_attr(eng, ch, "r");
                if r > 0.0 {
                    let _ = emit_rect(eng, bx + (cx - r - vx) * sx, by + (cy - r - vy) * sy,
                                      2.0 * r * sx, 2.0 * r * sy, col, 0, 0.0, r * sx, ch, clip);
                }
            }
        }
        ch = cn.next_sibling;
    }
    let total_h = st.margin_top + h + st.margin_bottom;
    align_line_box_item(eng, ic, scene_before, total_h, total_h, st.vertical_align);
    ic.x += total_w;
    ic.has_content = true;
}

// Resolves replaced-element <img> dimensions using CSS width/height, HTML attributes,
// and intrinsic aspect ratio (CSS 2.1 §10.3.2 & §10.6.2).
fn layout_img_inline(eng: Engine&, dense: u32, st: Style, ic: InlineCursor&, cur_y: f32&, clip: ClipRect) {
    var img_id: u32 = 0;
    var nat_w: f32 = 0.0;
    var nat_h: f32 = 0.0;
    for k in eng.images.len {
        if eng.images[k].dom_dense == dense {
            img_id = eng.images[k].img_id;
            nat_w = eng.images[k].nat_w as f32;
            nat_h = eng.images[k].nat_h as f32;
            break;
        }
    }

    // Failed or undecoded image: render alt text fallback inline if present.
    if img_id == 0 {
        let alt = find_attr(eng, dense, "alt");
        if alt.val_len > 0 {
            let norm = normalize_inline_text(eng, alt.val_off, alt.val_len, false);
            if norm.val_len > 0 {
                layout_inline_text(eng, norm.val_off, norm.val_len, st, ic, cur_y, false, dense, clip);
            }
        }
        return;
    }

    var w = if st.width >= 0.0 { st.width } else { parse_html_dim_attr(eng, dense, "width") };
    var h = if st.height >= 0.0 { st.height } else { parse_html_dim_attr(eng, dense, "height") };
    if w >= 0.0 && h < 0.0 && nat_w > 0.0 {
        h = w * nat_h / nat_w;
    } else if h >= 0.0 && w < 0.0 && nat_h > 0.0 {
        w = h * nat_w / nat_h;
    } else if w < 0.0 && h < 0.0 {
        w = nat_w;
        h = nat_h;
    }
    if st.max_width >= 0.0 && w > st.max_width && w > 0.0 {
        let ratio = st.max_width / w;
        w = st.max_width;
        h = h * ratio;
    }
    let max_avail = ic.max_x - ic.start_x;
    if max_avail > 0.0 && w > max_avail && st.width < 0.0 {
        let ratio = max_avail / w;
        w = max_avail;
        h = h * ratio;
    }
    if w <= 0.0 || h <= 0.0 { return; }

    let total_w = st.margin_left + w + st.margin_right;
    if ic.has_content && (ic.x + total_w) > ic.max_x {
        flush_inline(eng, ic, cur_y);
    }
    apply_first_line_indent(ic);
    if !ic.has_content { ic.line_start_idx = eng.scene.len; }
    let scene_before = eng.scene.len;
    emit_image(eng, ic.x + st.margin_left, ic.y + st.margin_top, w, h, img_id, dense, clip);
    let total_h = st.margin_top + h + st.margin_bottom;
    align_line_box_item(eng, ic, scene_before, total_h, total_h, st.vertical_align);
    ic.x += total_w;
    ic.has_content = true;
    ic.prev_was_space = false;
}

// Rounds a positive CSS-pixel length up to a physical-pixel count.
fn physical_ceil(v: f32) -> u32 {
    if v <= 0.0 { return 0; }
    let capped = if v > 16384.0 { 16384.0 } else { v };
    let n = capped as u32;
    if (n as f32) < capped { n + 1 } else { n }
}

// Returns the physical decode target for <img> `idx` as (width << 32) | height.
// Mirrors the pre-line-wrap sizing in layout_img_inline so decode and layout
// agree; zero means "intrinsic" because no explicit or constrained box exists.
export fn hokka_image_target_size(idx: u32, nat_w: u32, nat_h: u32,
                                  viewport_w: f32, dpr: f32) -> u64 {
    if doc_cur == DOC_CHROME {
        return hokka_image_target_size__doc(eng_chrome, idx, nat_w, nat_h, viewport_w, dpr);
    }
    return hokka_image_target_size__doc(eng_page, idx, nat_w, nat_h, viewport_w, dpr);
}

// Per-document body of hokka_image_target_size; `eng` is the selected document's engine [M:I1].
fn hokka_image_target_size__doc(eng: Engine&, idx: u32, nat_w: u32, nat_h: u32,
                                  viewport_w: f32, dpr: f32) -> u64 {
    guard idx < eng.images.len else { return 0; }
    let d = eng.images[idx].dom_dense;
    guard d < eng.nodes.len else { return 0; }
    let si = eng.nodes[d].style_idx;
    guard si < eng.styles.len else { return 0; }
    let st = eng.styles[si];
    var w = if st.width >= 0.0 { st.width } else { parse_html_dim_attr(eng, d, "width") };
    var h = if st.height >= 0.0 { st.height } else { parse_html_dim_attr(eng, d, "height") };
    if w <= 0.0 && h <= 0.0 { return 0; }
    let nw = nat_w as f32;
    let nh = nat_h as f32;
    if w >= 0.0 && h < 0.0 && nw > 0.0 {
        h = w * nh / nw;
    } else if h >= 0.0 && w < 0.0 && nh > 0.0 {
        w = h * nw / nh;
    }
    if st.max_width >= 0.0 && w > st.max_width && w > 0.0 {
        let ratio = st.max_width / w;
        w = st.max_width;
        h = h * ratio;
    }
    let avail = if viewport_w > 64.0 { viewport_w } else { 900.0 };
    if w > avail && st.width < 0.0 {
        let ratio = avail / w;
        w = avail;
        h = h * ratio;
    }
    let scale = if dpr > 1.0 { dpr } else { 1.0 };
    var tw: u32 = 0;
    var th: u32 = 0;
    if w > 0.0 { tw = physical_ceil(w * scale); }
    if h > 0.0 { th = physical_ceil(h * scale); }
    if nat_w > 0 && tw > nat_w { tw = nat_w; }
    if nat_h > 0 && th > nat_h { th = nat_h; }
    if tw == 0 && th == 0 { return 0; }
    ((tw as u64) << 32) | (th as u64)
}

// Flushes an active inline line, aligning mixed font sizes to a shared baseline,
// applying text-align (center/right), and advancing cur_y by the line height.
// Every horizontal/vertical shift of line items also moves their clip with
// them: an overflow:hidden box shifted by alignment keeps its clip on its
// own box instead of clipping at the pre-shift origin (CSS Overflow §3).
fn flush_inline(eng: Engine&, ic: InlineCursor&, cur_y: f32&) {
    if !ic.has_content { return; }
    let line_top0 = ic.y;
    let line_h0 = ic.line_h;
    // 0. CSS Text §4.1.2: trim trailing collapsible whitespace at line end
    // (e.g. before a block child or container end) so it does not widen lines.
    if !ic.in_pre && ic.line_start_idx < eng.scene.len {
        let last_k = eng.scene.len - 1;
        if eng.scene[last_k].kind == SCENE_TEXT && !inside_atomic(eng, eng.scene[last_k].dom_slot, ic.owner) {
            let off = eng.scene[last_k].text_off as i64;
            let old_len = eng.scene[last_k].text_len as i64;
            var new_len = old_len;
            while new_len > 0 && eng.text_buf[off + new_len - 1] == 32 { new_len -= 1; }
            if new_len == 0 {
                ic.x -= eng.scene[last_k].w;
                if ic.x < ic.start_x { ic.x = ic.start_x; }
                eng.scene.resize(last_k);
                sync_scene_z(eng);
                if eng.scene.len == ic.line_start_idx {
                    ic.line_h = 0.0;
                    ic.line_ascent = 0.0;
                    ic.line_descent = 0.0;
                    eng.line_items.resize(ic.line_item_start);
                }
            } else if new_len < old_len {
                var tst = eng.styles[eng.nodes[ic.owner].style_idx];
                let tslot = eng.scene[last_k].dom_slot;
                if tslot < eng.slots.len && eng.slots[tslot].alive {
                    tst = eng.styles[eng.nodes[eng.slots[tslot].dense].style_idx];
                }
                let new_w = measure_text(eng, eng.text_buf[off..(off + new_len)], tst);
                let old_w = eng.scene[last_k].w;
                eng.scene[last_k].text_len = new_len as u32;
                eng.scene[last_k].w = new_w;
                ic.x -= (old_w - new_w);
                if ic.x < ic.start_x { ic.x = ic.start_x; }
            }
        }
    }
    // 1. Baseline-align text runs and bottom-align vertical-align:bottom items [CSS 2.1 §10.8.1].
    let end_idx = eng.scene.len;
    if ic.line_start_idx < end_idx && ic.line_ascent > 0.0 {
        for k in ic.line_start_idx..end_idx {
            if eng.scene[k].kind == SCENE_TEXT {
                // Do not re-baseline text that lives inside an atomic inline-block box.
                if inside_atomic(eng, eng.scene[k].dom_slot, ic.owner) { continue; }
                let fsz = eng.scene[k].font_size;
                let lh = eng.scene[k].h;
                let item_ascent = font_ascent(fsz, lh);
                let dy = ic.line_ascent - item_ascent;
                if dy > 0.01 {
                    eng.scene[k].y += dy;
                    // Retained boxes follow their text items (#252).
                    let tslot = eng.scene[k].dom_slot;
                    for bi in eng.box_rects.len {
                        if eng.box_rects[bi].slot == tslot { eng.box_rects[bi].y += dy; break; }
                    }
                }
            }
        }
    }
    for i in ic.line_item_start..eng.line_items.len {
        let item .= eng.line_items[i];
        if item.valign == 3 {
            let dy = ic.line_h - item.height;
            if dy > 0.01 { shift_scene_y(eng, item.scene_start, item.scene_end, dy); }
        }
    }
    // 2. Apply horizontal text-align (1=center, 2=right) to the finished line.
    // Clip moves with the box: a centered overflow:hidden box must clip at
    // its shifted origin, not at the pre-shift origin.
    if ic.text_align != 0 && ic.line_start_idx < end_idx {
        let slack = (ic.max_x - ic.start_x) - (ic.x - ic.start_x);
        if slack > 0.5 {
            let dx = if ic.text_align == 1 { slack * 0.5 } else { slack };
            for k in ic.line_start_idx..end_idx {
                eng.scene[k].x += dx;
                if eng.scene[k].clip_w >= 0.0 && inside_atomic(eng, eng.scene[k].dom_slot, ic.owner) {
                    eng.scene[k].clip_x += dx;
                }
            }
            // Retained boxes follow the centered line (#252).
            shift_box_rects_x(eng, ic.line_start_idx, end_idx, dx);
        }
    }
    // 3. CSS Overflow §3: `overflow:hidden` clips the line horizontally to
    // the padding box (text-align already ran). Only the immediate owner
    // box clips; unbounded accumulators keep whole-line semantics.
    if ic.clip_w >= 0.0 && ic.line_start_idx < end_idx {
        for k in ic.line_start_idx..end_idx {
            if eng.scene[k].x + eng.scene[k].w > ic.clip_x + ic.clip_w {
                eng.scene[k].x = ic.clip_x + ic.clip_w - eng.scene[k].w;
            }
        }
    }
    if ic.line_h > 0.0 {
        eng.has_line_baseline = true;
        eng.line_baseline_y = ic.y + ic.line_ascent;
    }
    ic.y += ic.line_h;
    cur_y = ic.y;
    ic.x = ic.start_x;
    ic.line_h = 0.0;
    ic.line_ascent = 0.0;
    ic.line_descent = 0.0;
    ic.line_start_idx = eng.scene.len;
    eng.line_items.resize(ic.line_item_start);
    ic.has_content = false;
    ic.prev_was_space = true;
    ic.pending_indent = 0.0;
    // Inline fragments on this line now hold final positions (#inline-rects):
    // materialize them from the shifted scene items just aligned above.
    var fi = 0;
    while fi < eng.inline_frames.len {
        flush_inline_frame_line(eng, fi, -1e9, 1e9);
        fi += 1;
    }
}

// Normalizes raw text into eng.text_buf, collapsing whitespace runs to single spaces.
fn normalize_inline_text(eng: Engine&, raw_off: u32, raw_len: u32, preserve_ws: bool) -> Attr {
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

// Resolves the inherited line-height as pixels at this element's font size.
fn used_line_height(st: Style) -> f32 {
    if st.line_height_px == 0 { st.font_size * st.line_height } else { st.line_height }
}

// Flows a text node into the active InlineCursor, wrapping word-by-word using real
// HarfBuzz/CoreText glyph advances [M:0.5.2§10b].
fn layout_inline_text(eng: Engine&, text_off: u32, text_len: u32, st: Style, ic: InlineCursor&,
                      cur_y: f32&, preserve_ws: bool, dense: u32, clip: ClipRect) {
    if text_len == 0 { return; }
    let line_h = used_line_height(st);
    let start = text_off as i64;
    let end = (text_off + text_len) as i64;

    let run_ascent = font_ascent(st.font_size, line_h);
    var run_descent = line_h - run_ascent;
    if run_descent < 0.0 { run_descent = 0.0; }
    // pre keeps every space and breaks only at newlines; nowrap still
    // collapses spaces across nodes before shaping the whole run.
    let no_wrap = st.white_space == 1;
    if preserve_ws || st.white_space >= 2 {
        var line_s = start;
        var p = start;
        while p <= end {
            if p == end || eng.text_buf[p] == 10 {
                let llen = (p - line_s) as u32;
                if llen > 0 {
                    apply_first_line_indent(ic);
                    let lw = measure_text(eng, eng.text_buf[line_s..p], st);
                    emit_text(eng, ic.x, ic.y, lw, line_h, st, line_s as u32, llen, dense, clip);
                    ic.x += lw;
                    var sa: f32 = 0.0; var sd: f32 = 0.0; var hx: f32 = 0.0;
                    line_strut(eng, ic, sa, sd, hx);
                    grow_line_ascent(eng, ic, sa);
                    if sd > ic.line_descent { ic.line_descent = sd; }
                    grow_line_ascent(eng, ic, run_ascent);
                    if run_descent > ic.line_descent { ic.line_descent = run_descent; }
                    if ic.line_ascent + ic.line_descent > ic.line_h { ic.line_h = ic.line_ascent + ic.line_descent; }
                    ic.has_content = true;
                }
                if p < end {
                    if !ic.has_content { ic.line_h = line_h; ic.has_content = true; }
                    flush_inline(eng, ic, cur_y);
                }
                line_s = p + 1;
            }
            p += 1;
        }
        return;
    }

    // Word-by-word horizontal flow with cross-node whitespace collapsing and baseline tracking.
    var pos = start;
    while pos < end {
        // Skip leading space at start of an empty line or immediately after another space.
        if !ic.has_content || ic.prev_was_space {
            while pos < end && eng.text_buf[pos] == 32 { pos += 1; }
            if pos >= end { break; }
        }
        apply_first_line_indent(ic);

        // A nowrap run always fits by definition, even when it overflows.
        // Shape it intact; only wrapping text needs candidate break widths.
        let run_start = pos;
        var run_end = pos;
        var run_w: f32 = 0.0;
        if no_wrap {
            run_end = end;
            run_w = measure_text(eng, eng.text_buf[run_start..end], st);
        }
        let avail = ic.max_x - ic.x;

        var p = run_end;
        while p < end {
            // Find end of next Unicode line-break segment (space, hyphen, or CJK/Kana/Hangul boundary,
            // never splitting inside UTF-8 codepoints or combining/ZWJ clusters) [UAX #14].
            var wend = p;
            while wend < end && eng.text_buf[wend] == 32 { wend += 1; }
            while wend < end && eng.text_buf[wend] != 32 {
                let b0 = eng.text_buf[wend];
                var step: i64 = 1;
                var cp: u32 = b0 as u32;
                if (b0 & 0xE0) == 0xC0 && wend + 1 < end {
                    cp = ((b0 & 0x1F) as u32 << 6) | ((eng.text_buf[wend + 1] & 0x3F) as u32);
                    step = 2;
                } else if (b0 & 0xF0) == 0xE0 && wend + 2 < end {
                    cp = ((b0 & 0x0F) as u32 << 12) | ((eng.text_buf[wend + 1] & 0x3F) as u32 << 6) | ((eng.text_buf[wend + 2] & 0x3F) as u32);
                    step = 3;
                } else if (b0 & 0xF8) == 0xF0 && wend + 3 < end {
                    cp = ((b0 & 0x07) as u32 << 18) | ((eng.text_buf[wend + 1] & 0x3F) as u32 << 12) | ((eng.text_buf[wend + 2] & 0x3F) as u32 << 6) | ((eng.text_buf[wend + 3] & 0x3F) as u32);
                    step = 4;
                }
                let is_cjk = (cp >= 0x3040 && cp <= 0x30FF) || (cp >= 0x4E00 && cp <= 0x9FFF) || (cp >= 0xAC00 && cp <= 0xD7AF);
                if is_cjk && wend > p { break; }
                wend += step;
                if is_cjk || cp == 45 || cp == 0x200B { break; } // break after CJK, '-', or ZWSP
            }
            let cand_w = measure_text(eng, eng.text_buf[run_start..wend], st);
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
            flush_inline(eng, ic, cur_y);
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
                measure_text(eng, eng.text_buf[run_start..emit_end], st)
            };
            if !ic.has_content { ic.line_start_idx = eng.scene.len; }
            emit_text(eng, ic.x, ic.y, final_w, line_h, st, run_start as u32, (emit_end - run_start) as u32, dense, clip);
            ic.x += final_w;
            var sa: f32 = 0.0; var sd: f32 = 0.0; var hx: f32 = 0.0;
            line_strut(eng, ic, sa, sd, hx);
            grow_line_ascent(eng, ic, sa);
            if sd > ic.line_descent { ic.line_descent = sd; }
            grow_line_ascent(eng, ic, run_ascent);
            if run_descent > ic.line_descent { ic.line_descent = run_descent; }
            if ic.line_ascent + ic.line_descent > ic.line_h { ic.line_h = ic.line_ascent + ic.line_descent; }
            ic.has_content = true;
            ic.prev_was_space = eng.text_buf[emit_end - 1] == 32;
        }

        pos = run_end;
        if pos < end {
            flush_inline(eng, ic, cur_y);
        }
    }
}

// Adds a generated-content run to the max-content line state.
fn measure_pseudo_intrinsic(eng: Engine&, style_idx: u32, cur_line_w: f32&, last_ws_w: f32&) {
    guard style_idx != NONE_U32 && style_idx < eng.styles.len else { return; }
    let pst = eng.styles[style_idx];
    if pst.has_content != 1 || pst.content_len == 0 || pst.display == DISPLAY_NONE { return; }
    let s = pst.content_off as i64;
    let e = (pst.content_off + pst.content_len) as i64;
    cur_line_w += measure_text(eng, eng.text_buf[s..e], pst);
    last_ws_w = if eng.text_buf[e - 1] == 32 { measure_text(eng, " ", pst) } else { 0.0 };
}

// Accumulates inline children into max-content line state, breaking lines on block children.
recursive fn measure_intrinsic_inline(eng: Engine&, dense: u32, cur_line_w: f32&, max_line_w: f32&, last_ws_w: f32&) {
    measure_pseudo_intrinsic(eng, eng.nodes[dense].before_style, cur_line_w, last_ws_w);
    var ch = eng.nodes[dense].first_child;
    while ch != NONE_U32 {
        if (eng.nodes[ch].flags & NODE_FLAG_DEAD) != 0 { ch = eng.nodes[ch].next_sibling; continue; }
        let kind = eng.nodes[ch].kind;
        var cst = eng.styles[eng.nodes[ch].style_idx];
        if kind == NODE_ELEMENT {
            if cst.display == DISPLAY_NONE || is_out_of_flow(eng, ch) {
                ch = eng.nodes[ch].next_sibling;
                continue;
            }
            if is_block_elem(eng, ch) {
                let lw = cur_line_w - last_ws_w;
                if lw > max_line_w { max_line_w = lw; }
                cur_line_w = 0.0;
                last_ws_w = 0.0;
                let bw = measure_intrinsic_w(eng, ch);
                if bw > max_line_w { max_line_w = bw; }
            } else if cst.display == DISPLAY_INLINE_BLOCK || cst.display == DISPLAY_INLINE_FLEX || cst.display == DISPLAY_INLINE_GRID || is_select_elem(eng, ch) || is_svg_elem(eng, ch) {
                cur_line_w += measure_intrinsic_w(eng, ch);
                last_ws_w = 0.0;
            } else {
                resolve_box_style(cst, -1.0, -1.0);
                let ichrome = 2.0 * cst.border_width + cst.pad_left + cst.pad_right;
                cur_line_w += ichrome;
                measure_intrinsic_inline(eng, ch, cur_line_w, max_line_w, last_ws_w);
            }
        } else if kind == NODE_TEXT {
            let norm = normalize_inline_text(eng, eng.nodes[ch].text_off, eng.nodes[ch].text_len, false);
            if norm.val_len == 1 && eng.text_buf[norm.val_off] == 32 {
                if cur_line_w > 0.0 && last_ws_w == 0.0 {
                    let sw = measure_text(eng, eng.text_buf[(norm.val_off as i64)..((norm.val_off + 1) as i64)], cst);
                    cur_line_w += sw;
                    last_ws_w = sw;
                }
            } else if norm.val_len > 0 {
                let s = norm.val_off as i64;
                let e = (norm.val_off + norm.val_len) as i64;
                let tw = measure_text(eng, eng.text_buf[s..e], cst);
                cur_line_w += tw;
                if eng.text_buf[e - 1] == 32 {
                    last_ws_w = measure_text(eng, " ", cst);
                } else {
                    last_ws_w = 0.0;
                }
            }
        }
        ch = eng.nodes[ch].next_sibling;
    }
    measure_pseudo_intrinsic(eng, eng.nodes[dense].after_style, cur_line_w, last_ws_w);
}

// Measures intrinsic max-content width of a subtree (used for inline-block shrink-to-fit).
recursive fn measure_intrinsic_w(eng: Engine&, dense: u32) -> f32 {
    guard dense != NONE_U32 && dense < eng.nodes.len else { return 0.0; }
    if (eng.nodes[dense].flags & NODE_FLAG_DEAD) != 0 { return 0.0; }
    let kind = eng.nodes[dense].kind;
    var st = eng.styles[eng.nodes[dense].style_idx];
    resolve_box_style(st, -1.0, -1.0);
    if kind == NODE_ELEMENT && st.display == DISPLAY_NONE { return 0.0; }
    if kind == NODE_TEXT {
        let norm = normalize_inline_text(eng, eng.nodes[dense].text_off, eng.nodes[dense].text_len, false);
        if norm.val_len == 0 { return 0.0; }
        return measure_text(eng, eng.text_buf[(norm.val_off as i64)..((norm.val_off + norm.val_len) as i64)], st);
    }
    let chrome = 2.0 * st.border_width + st.pad_left + st.pad_right;
    if st.width >= 0.0 {
        return if st.box_sizing == 1 { st.width } else { st.width + chrome };
    }
    // HTML §4.10.12: a select's max-content is its selected option's text
    // (options themselves are display:none and measure zero, so measure the
    // option's text directly with the select's font).
    if is_svg_elem(eng, dense) {
        var sw: f32 = 0.0;
        var sh: f32 = 0.0;
        var vx: f32 = 0.0;
        var vy: f32 = 0.0;
        var vw: f32 = 0.0;
        var vh: f32 = 0.0;
        svg_intrinsic_dims(eng, dense, st, sw, sh, vx, vy, vw, vh);
        return sw + chrome;
    }
    if eng.nodes[dense].tag == TAG_INPUT && eng.nodes[dense].first_child == NONE_U32 {
        let ta = find_attr(eng, dense, "type");
        let tval = eng.text_buf[(ta.val_off as i64)..((ta.val_off + ta.val_len) as i64)];
        if ta.val_len > 0 && (ascii_ieq(tval, "checkbox") || ascii_ieq(tval, "radio")) {
            return 14.0 + chrome;
        }
        if ta.val_len > 0 && ascii_ieq(tval, "range") {
            return 129.0 + chrome;
        }
        let va = find_attr(eng, dense, "value");
        let pa = find_attr(eng, dense, "placeholder");
        let show_a = if va.val_len > 0 { va } else { pa };
        if show_a.val_len > 0 {
            let tw = measure_text(eng, eng.text_buf[(show_a.val_off as i64)..((show_a.val_off + show_a.val_len) as i64)], st);
            return tw + chrome;
        }
        return 160.0 + chrome;
    }
    if is_select_elem(eng, dense) {
        let opt = selected_option(eng, dense);
        if opt != NONE_U32 {
            var ow: f32 = 0.0;
            var och = eng.nodes[opt].first_child;
            while och != NONE_U32 {
                if eng.nodes[och].kind == NODE_TEXT {
                    let norm = normalize_inline_text(eng, eng.nodes[och].text_off, eng.nodes[och].text_len, false);
                    if norm.val_len > 0 {
                        ow += measure_text(eng, eng.text_buf[(norm.val_off as i64)..((norm.val_off + norm.val_len) as i64)], st);
                    }
                }
                och = eng.nodes[och].next_sibling;
            }
            return ow + chrome;
        }
        return chrome;
    }
    if st.display == DISPLAY_FLEX || st.display == DISPLAY_INLINE_FLEX {
        var total_w: f32 = 0.0;
        var cnt: i64 = 0;
        var fch = eng.nodes[dense].first_child;
        while fch != NONE_U32 {
            if eng.nodes[fch].kind == NODE_ELEMENT {
                var cst = eng.styles[eng.nodes[fch].style_idx];
                if cst.display != DISPLAY_NONE && !is_out_of_flow(eng, fch) {
                    resolve_box_style(cst, -1.0, -1.0);
                    let cw = measure_intrinsic_w(eng, fch) + cst.margin_left + cst.margin_right;
                    if st.flex_dir == 0 {
                        if cnt > 0 { total_w += st.gap; }
                        total_w += cw;
                    } else if cw > total_w {
                        total_w = cw;
                    }
                    cnt += 1;
                }
            }
            fch = eng.nodes[fch].next_sibling;
        }
        return total_w + chrome;
    }
    var cur_line_w: f32 = 0.0;
    var max_line_w: f32 = 0.0;
    var last_ws_w: f32 = 0.0;
    measure_intrinsic_inline(eng, dense, cur_line_w, max_line_w, last_ws_w);
    let end_w = cur_line_w - last_ws_w;
    if end_w > max_line_w { max_line_w = end_w; }
    max_line_w + chrome
}

// CSS Visibility §2: visibility:hidden elements lay out normally (they hold
// their box) but paint nothing. The wrapper snapshots the scene length and
// truncates after layout, so cursor/flow state advances while no Scene IR
// survives. display:none still returns immediately (no box at all).
// SKIP: a visibility:visible descendant inside a hidden ancestor still does
// not paint (snapshot discards it) — CSS re-show is not yet modeled.
recursive fn layout_inline_subtree(eng: Engine&, dense: u32, ic: InlineCursor&, cur_y: f32&,
                                   in_pre: bool, clip: ClipRect) {
    guard dense != NONE_U32 && dense < eng.nodes.len else { return; }
    if (eng.nodes[dense].flags & NODE_FLAG_DEAD) != 0 { return; }
    let hidden = eng.nodes[dense].kind == NODE_ELEMENT
                 && eng.styles[eng.nodes[dense].style_idx].vis_hidden != 0;
    if hidden {
        let snap = eng.scene.len;
        layout_inline_subtree_inner(eng, dense, ic, cur_y, in_pre, clip);
        if eng.scene.len > snap { eng.scene.resize(snap); }
    } else {
        layout_inline_subtree_inner(eng, dense, ic, cur_y, in_pre, clip);
    }
}

// Emits ::before / ::after generated content into the active inline cursor (#104).
fn emit_pseudo_content(eng: Engine&, style_idx: u32, ic: InlineCursor&, cur_y: f32&, in_pre: bool, owner_dense: u32, clip: ClipRect) {
    guard style_idx != NONE_U32 && style_idx < eng.styles.len else { return; }
    let pst = eng.styles[style_idx];
    if pst.has_content != 1 || pst.content_len == 0 || pst.display == DISPLAY_NONE { return; }
    var block_top: f32 = 0.0;
    if pst.display == DISPLAY_BLOCK {
        flush_inline(eng, ic, cur_y);
        block_top = cur_y;
    }
    let scene_start = eng.scene.len;
    layout_inline_text(eng, pst.content_off, pst.content_len, pst, ic, cur_y, in_pre, owner_dense, clip);
    if pst.display == DISPLAY_BLOCK {
        flush_inline(eng, ic, cur_y);
        // A generated block paints its own background/border box behind the
        // text, but must never propagate to the canvas (#104).
        if pst.bg_color != 0 || (pst.border_width > 0.0 && pst.border_color != 0) {
            let h = cur_y - block_top;
            let before = eng.scene.len;
            let _ = emit_rect(eng, ic.start_x, block_top, ic.max_x - ic.start_x,
                              if h > 0.0 { h } else { used_line_height(pst) },
                              pst.bg_color, pst.border_color, pst.border_width,
                              pst.border_radius, owner_dense, clip);
            let _ = insert_scene_tail_at(eng, scene_start, before);
        }
    }
}


// Lays out abs boxes deferred from a closed inline frame against its
// padding box (#inline-rects). Split out of layout_inline_subtree_inner
// because Goose §7.8 forbids resizable locals across the recursive call.
fn layout_deferred_inline_abs(eng: Engine&, dense: u32, def_start: i64, nd: u32, first_frag: i64,
                              ic: InlineCursor&, cur_y: f32, in_pre: bool, clip: ClipRect) {
    let islot = eng.nodes[dense].slot_id;
    var have_cb = false;
    var cbx0: f32 = 0.0;
    var cby0: f32 = 0.0;
    var cbx1: f32 = 0.0;
    var cby1: f32 = 0.0;
    var bi = first_frag;
    while bi < eng.box_rects.len {
        let br .= eng.box_rects[bi];
        if br.slot == islot && br.line_pending {
            if !have_cb {
                cbx0 = br.x; cby0 = br.y; cbx1 = br.x + br.w; cby1 = br.y + br.h;
                have_cb = true;
            } else {
                if br.x < cbx0 { cbx0 = br.x; }
                if br.y < cby0 { cby0 = br.y; }
                if br.x + br.w > cbx1 { cbx1 = br.x + br.w; }
                if br.y + br.h > cby1 { cby1 = br.y + br.h; }
            }
        }
        bi += 1;
    }
    let st = eng.styles[eng.nodes[dense].style_idx];
    var k2 = 0;
    while k2 < nd {
        var dm = MarginState { .. };
        var cy = cur_y;
        let d_dense = eng.frame_defs[def_start + k2];
        if have_cb {
            layout_block_ex(eng, d_dense, ic.x, ic.max_x - ic.start_x, cy, dm, in_pre, 0, clip,
                            -1.0, -1.0,
                            cbx0 + st.border_left_w, cby0 + st.border_top_w,
                            (cbx1 - cbx0) - st.border_left_w - st.border_right_w,
                            (cby1 - cby0) - st.border_top_w - st.border_bottom_w,
                            ic.containing_h);
        } else {
            layout_block_ex(eng, d_dense, ic.x, ic.max_x - ic.start_x, cy, dm, in_pre, 0, clip,
                            -1.0, -1.0, ic.cb_x, ic.cb_y, ic.cb_w, ic.cb_h, ic.containing_h);
        }
        k2 += 1;
    }
}

// Inner inline layout: all callers route through layout_inline_subtree
recursive fn layout_inline_subtree_inner(eng: Engine&, dense: u32, ic: InlineCursor&, cur_y: f32&,
                                   in_pre: bool, clip: ClipRect) {
    guard dense != NONE_U32 && dense < eng.nodes.len else { return; }
    if (eng.nodes[dense].flags & NODE_FLAG_DEAD) != 0 { return; }
    let kind = eng.nodes[dense].kind;
    var st = eng.styles[eng.nodes[dense].style_idx];
    // Percentages resolve against the containing block (CSS 2.1 §10.3.2),
    // not the shortened line box: a 65% inline-block beside a 35% float
    // must still be 65% of the block, or its children shrink with the line.
    let pct_w = if (st.display == DISPLAY_INLINE_BLOCK || st.display == DISPLAY_INLINE_FLEX || st.display == DISPLAY_INLINE_GRID || is_select_elem(eng, dense)) && ic.pct_w >= 0.0 { ic.pct_w } else { ic.max_x - ic.start_x };
    resolve_box_style(st, pct_w, ic.containing_h);
    if kind == NODE_ELEMENT && st.display == DISPLAY_NONE { return; }

    if kind == NODE_TEXT {
        let norm = normalize_inline_text(eng, eng.nodes[dense].text_off, eng.nodes[dense].text_len, in_pre);
        if norm.val_len > 0 {
            layout_inline_text(eng, norm.val_off, norm.val_len, st, ic, cur_y, in_pre, dense, clip);
        }
        return;
    }

    if eng.nodes[dense].tag == TAG_BR {
        if !ic.has_content {
            ic.line_h = used_line_height(st);
            ic.has_content = true;
        }
        flush_inline(eng, ic, cur_y);
        return;
    }

    if eng.nodes[dense].tag == TAG_IMG {
        layout_img_inline(eng, dense, st, ic, cur_y, clip);
        return;
    }

    // CSS 2.1 §9.2.1.1: block-level child inside an inline element breaks the inline flow.
    if is_block_elem(eng, dense) {
        flush_inline(eng, ic, cur_y);
        var bi_m = MarginState { .. };
        layout_block(eng, dense, ic.start_x, ic.max_x - ic.start_x, cur_y, bi_m, in_pre, 0, clip);
        cur_y += margin_resolve(bi_m);
        ic.y = cur_y;
        ic.x = ic.start_x;
        ic.line_start_idx = eng.scene.len;
        return;
    }

    // Absolutely/fixed positioned boxes leave normal flow even inside inline
    // content (CSS 2.1 §9.1): a js-enabled <select> is an in-flow replaced
    // control only until an author positions it absolute, when it must take
    // the out-of-flow path below, not the atomic inline-block path.
    if is_svg_elem(eng, dense) {
        layout_svg_inline(eng, dense, st, ic, cur_y, clip);
        return;
    }

    if is_out_of_flow(eng, dense) {
        // An absolutely positioned box inside a positioned inline box is
        // laid out at frame close, against the inline padding box
        // (CSS 2.1 §9.3.1); the cursor position now would be stale the
        // moment the line shifts or wraps. Fixed boxes and abs boxes with
        // no positioned inline ancestor keep the immediate path.
        let pf = innermost_positioned_frame(eng);
        if pf >= 0 && st.position == POS_ABSOLUTE {
            eng.frame_defs.push(dense);
            eng.frame_def_n[pf] += 1;
            return;
        }
        let prev_has_base = eng.has_line_baseline;
        let prev_base_y = eng.line_baseline_y;
        var oof_m = MarginState { .. };
        layout_block_ex(eng, dense, ic.x, ic.max_x - ic.start_x, cur_y, oof_m, in_pre, 0, clip,
                        -1.0, -1.0, if ic.cb_w >= 0.0 { ic.cb_x } else { 0.0 },
                        if ic.cb_w >= 0.0 { ic.cb_y } else { 0.0 },
                        if ic.cb_w >= 0.0 { ic.cb_w } else { eng.viewport_w },
                        if ic.cb_w >= 0.0 { ic.cb_h } else { eng.viewport_h }, ic.containing_h);
        eng.has_line_baseline = prev_has_base;
        eng.line_baseline_y = prev_base_y;
        if !ic.has_content { ic.line_start_idx = eng.scene.len; }
        return;
    }

    // Inline-block establishes an atomic inline-level BFC box.
    // HTML replaced controls (<select>) stay atomic even when an author
    // sets `display:inline` (CSS 2.1 replaced-element rule): their
    // <option> children are display:none, so recursing would paint nothing.
    // CSS 2.1 §10.8.1: the inline-block's baseline is the baseline of its
    // last in-flow line box, or its bottom margin edge when it has none.
    if st.display == DISPLAY_INLINE_BLOCK || st.display == DISPLAY_INLINE_FLEX || st.display == DISPLAY_INLINE_GRID || is_select_elem(eng, dense) {
        let max_w = ic.max_x - ic.start_x;
        let chrome = 2.0 * st.border_width + st.pad_left + st.pad_right;
        var ib_w = if st.width < 0.0 { measure_intrinsic_w(eng, dense) }
                   else if st.box_sizing == 1 { st.width } else { st.width + chrome };
        if st.width < 0.0 && ib_w > max_w { ib_w = max_w; } // only shrink-to-fit is clamped
        let total_w = st.margin_left + ib_w + st.margin_right;
        if ic.has_content && (ic.x + total_w) > ic.max_x {
            flush_inline(eng, ic, cur_y);
        }
        apply_first_line_indent(ic);
        if !ic.has_content { ic.line_start_idx = eng.scene.len; }
        let prev_has_base = eng.has_line_baseline;
        let prev_base_y = eng.line_baseline_y;
        eng.has_line_baseline = false;
        eng.line_baseline_y = 0.0;
        var ib_y = ic.y;
        let scene_before = eng.scene.len;
        var ib_m = MarginState { .. };
        layout_block_ex(eng, dense, ic.x, max_w, ib_y, ib_m, in_pre, 0, clip, ib_w, -1.0,
                        if ic.cb_w >= 0.0 { ic.cb_x } else { 0.0 }, if ic.cb_w >= 0.0 { ic.cb_y } else { 0.0 },
                        if ic.cb_w >= 0.0 { ic.cb_w } else { eng.viewport_w },
                        if ic.cb_w >= 0.0 { ic.cb_h } else { eng.viewport_h }, ic.containing_h);
        let ib_h = (ib_y + margin_resolve(ib_m)) - ic.y;
        let box_baseline = if st.overflow_hide == 0 && eng.has_line_baseline {
            eng.line_baseline_y - ic.y
        } else {
            ib_h
        };
        eng.has_line_baseline = prev_has_base;
        eng.line_baseline_y = prev_base_y;
        align_line_box_item(eng, ic, scene_before, ib_h, box_baseline, st.vertical_align);
        ic.x += total_w;
        ic.has_content = true;
        ic.prev_was_space = false;
        return;
    }

    // Generic (non-atomic) inline box: retain per-line border-box
    // fragments for CSSOM reads and defer abs descendants of a positioned
    // box to frame close (#inline-rects). Margin/padding on the inline
    // axis does not advance the shared cursor in this engine (CSS 2.1
    // §10.3.2 inline non-replaced rules are not otherwise modeled); the
    // retained box still includes padding/border per CSSOM View.
    let frame_idx = eng.inline_frames.len;
    eng.inline_frames.push(InlineFrame {
        dense: dense,
        slot: eng.nodes[dense].slot_id,
        pad_l: st.margin_left + st.border_left_w + st.pad_left,
        pad_r: st.pad_right + st.border_right_w + st.margin_right,
        pad_t: st.border_top_w + st.pad_top,
        pad_b: st.pad_bottom + st.border_bottom_w,
        start_x: ic.x,
        start_y: ic.y + st.margin_top,
        in_pre: in_pre,
        positioned: if st.position == POS_RELATIVE { 1 } else { 0 },
        rel_dx: if st.position == POS_RELATIVE {
                    if st.pos_left > -1e8 { st.pos_left }
                    else if st.pos_right > -1e8 { -st.pos_right }
                    else { 0.0 }
                } else { 0.0 },
        rel_dy: if st.position == POS_RELATIVE {
                    if st.pos_top > -1e8 { st.pos_top }
                    else if st.pos_bottom > -1e8 { -st.pos_bottom }
                    else { 0.0 }
                } else { 0.0 },
        clip_x: clip.x, clip_y: clip.y, clip_w: clip.w, clip_h: clip.h,
    });
    eng.frame_def_n.push(0);
    emit_pseudo_content(eng, eng.nodes[dense].before_style, ic, cur_y, in_pre, dense, clip);
    var ch = eng.nodes[dense].first_child;
    while ch != NONE_U32 {
        layout_inline_subtree(eng, ch, ic, cur_y, in_pre, clip);
        ch = eng.nodes[ch].next_sibling;
    }
    emit_pseudo_content(eng, eng.nodes[dense].after_style, ic, cur_y, in_pre, dense, clip);
    // CSS 2.1 §9.4.3: a relatively positioned inline box and its in-flow
    // content paint offset; the retained fragments follow, and deferred
    // abs descendants (below) already see the offset padding box.
    if eng.inline_frames[frame_idx].rel_dx != 0.0 || eng.inline_frames[frame_idx].rel_dy != 0.0 {
        let rdx = eng.inline_frames[frame_idx].rel_dx;
        let rdy = eng.inline_frames[frame_idx].rel_dy;
        let rslot = eng.inline_frames[frame_idx].slot;
        var rk = 0;
        while rk < eng.scene.len {
            if slot_in_subtree(eng, eng.scene[rk].dom_slot, dense) {
                eng.scene[rk].x += rdx;
                eng.scene[rk].y += rdy;
            }
            rk += 1;
        }
        var rb = 0;
        while rb < eng.box_rects.len {
            if eng.box_rects[rb].slot == rslot {
                eng.box_rects[rb].x += rdx;
                eng.box_rects[rb].y += rdy;
            }
            rb += 1;
        }
    }
    // Close the frame: copy the deferred list out, drop the frame, flush
    // this box's fragments at final positions, then lay out deferred abs
    // descendants against its padding box. The frame is removed before
    // those subtrees lay out so they do not re-enter it (their own inline
    // children open fresh frames above any outer positioned inline).
    let nd = eng.frame_def_n[frame_idx];
    let def_start = (eng.frame_defs.len - nd) as i64;
    // Keep the packed tail in place until the deferred layout below has
    // consumed it; nested frames push above it and pop their own tails.
    let fr_clip = ClipRect { x: eng.inline_frames[frame_idx].clip_x, y: eng.inline_frames[frame_idx].clip_y, w: eng.inline_frames[frame_idx].clip_w, h: eng.inline_frames[frame_idx].clip_h };
    let fr_in_pre = eng.inline_frames[frame_idx].in_pre;
    let frag0 = eng.box_rects.len;
    flush_inline_frame_line(eng, frame_idx, -1e9, 1e9);
    if eng.inline_frames.len == frame_idx + 1 { eng.inline_frames.pop(); eng.frame_def_n.pop(); }
    if nd > 0 {
        layout_deferred_inline_abs(eng, dense, def_start, nd, frag0, ic, cur_y, fr_in_pre, fr_clip);
    }
}

// Returns true if node `dense` is a block-level (or flex) container element.
fn is_block_elem(eng: Engine&, dense: u32) -> bool {
    if eng.nodes[dense].kind != NODE_ELEMENT { return false; }
    let d = eng.styles[eng.nodes[dense].style_idx].display;
    d == DISPLAY_BLOCK || d == DISPLAY_FLEX || d == DISPLAY_GRID
}

// Returns true if `dense` is a left or right float box taken out of normal flow (CSS 2.1 §9.1).
fn is_float_elem(eng: Engine&, dense: u32) -> bool {
    eng.nodes[dense].kind == NODE_ELEMENT
        && (eng.styles[eng.nodes[dense].style_idx].float == 1
            || eng.styles[eng.nodes[dense].style_idx].float == 2)
}

// Returns true if `dense` is a <select> element (HTML §4.10.7), by its HTML tree tag.
fn is_select_elem(eng: Engine&, dense: u32) -> bool {
    if eng.nodes[dense].kind != NODE_ELEMENT { return false; }
    return eng.nodes[dense].html_tag == HtmlTag.Select;
}

// Returns the selected <option> of a <select> (HTML §4.10.12), or the first.
fn selected_option(eng: Engine&, select_dense: u32) -> u32 {
    var first: u32 = NONE_U32;
    var ch = eng.nodes[select_dense].first_child;
    while ch != NONE_U32 {
        let nd .= eng.nodes[ch];
        if nd.kind == NODE_ELEMENT && nd.html_tag == HtmlTag.Option {
            if first == NONE_U32 { first = ch; }
            if has_attr(eng, ch, "selected") { return ch; }
        }
        ch = eng.nodes[ch].next_sibling;
    }
    first
}

// True if the node in `slot` sits inside an inline-block below line owner `stop`.
fn inside_atomic(eng: Engine&, slot: u32, stop: u32) -> bool {
    guard slot < eng.slots.len else { return false; }
    var n = eng.slots[slot].dense;
    while n != NONE_U32 && n < eng.nodes.len && n != stop {
        if eng.nodes[n].kind == NODE_ELEMENT && (eng.styles[eng.nodes[n].style_idx].display == DISPLAY_INLINE_BLOCK || eng.styles[eng.nodes[n].style_idx].display == DISPLAY_INLINE_FLEX || eng.styles[eng.nodes[n].style_idx].display == DISPLAY_INLINE_GRID) { return true; }
        n = eng.nodes[n].parent;
    }
    false
}

// True if the node in `slot` is, or sits inside, a fixed box below ancestor `stop`.
fn under_fixed(eng: Engine&, slot: u32, stop: u32) -> bool {
    guard slot < eng.slots.len else { return false; }
    var n = eng.slots[slot].dense;
    while n != NONE_U32 && n < eng.nodes.len && n != stop {
        if eng.nodes[n].kind == NODE_ELEMENT && eng.styles[eng.nodes[n].style_idx].position == POS_FIXED { return true; }
        n = eng.nodes[n].parent;
    }
    false
}

// True for a box removed from the current normal flow by positioning.
// visibility:hidden only suppresses paint, not positioning, so it is not
// consulted here.
fn is_out_of_flow(eng: Engine&, dense: u32) -> bool {
    if eng.nodes[dense].kind != NODE_ELEMENT { return false; }
    let st = eng.styles[eng.nodes[dense].style_idx];
    st.display != DISPLAY_NONE &&
        (st.position == POS_ABSOLUTE || st.position == POS_FIXED)
}

// Adapted from Anser layout/table.goose (85c13db87577), table_append_row
// and table_resolve_columns. Copyright (c) 2026 The Anser Contributors,
// Apache-2.0. Replay the bounded column walk rather than retaining cell boxes.
struct TableColumns {
    widths: f32[32] = [0.0; 32],
    count: i64 = 0,
    has_colspan: bool = false,
    overflow: bool = false,
}

enum TablePass {
    Measure,
    MeasureSpans,
    Place,
}

// Parse the HTML non-negative integer prefix, stopping at the HTML rowspan
// limit before multiplication can overflow. Invalid or absent spans mean one.
fn table_span(eng: Engine&, cell: u32, name: const u8[:]) -> i64 {
    if eng.nodes[cell].tag != TAG_TD && eng.nodes[cell].tag != TAG_TH {
        return 1;
    }
    let attribute = find_attr(eng, cell, name);
    if attribute.val_len == 0 {
        return 1;
    }
    let start = attribute.val_off as i64;
    let value = css_trim_ws(eng.text_buf[start..start + (attribute.val_len as i64)]);
    var index: i64 = 0;
    if value.len > 0 && value[0] == '+' {
        index += 1;
    }
    if index == value.len || value[index] < '0' || value[index] > '9' {
        return 1;
    }
    var span: i64 = 0;
    while index < value.len && value[index] >= '0' && value[index] <= '9' {
        span = span * 10 + ((value[index] - '0') as i64);
        if span >= 65534 {
            return 65534;
        }
        index += 1;
    }
    return span;
}

// Walk visible rows in DOM order for each sizing/placement pass. Occupancy
// expires at an exclusive row index; zero spans last until the group changes.
// Only placement writes Scene IR and advances the table's vertical cursor.
fn walk_table_rows(eng: Engine&, table: u32, columns: TableColumns&, phase: TablePass,
                   inner_x: f32, cursor_y: f32&, in_pre: bool, clip: ClipRect) {
    var occupied_until: i64[32] = [0; 32];
    var row_index: i64 = 0;
    var row = eng.nodes[table].first_child;
    while row != NONE_U32 {
        let parent = eng.nodes[row].parent;
        let current = row;
        row = eng.nodes[current].next_sibling;
        if eng.nodes[current].kind == NODE_ELEMENT &&
           eng.styles[eng.nodes[current].style_idx].display != DISPLAY_NONE {
            if eng.nodes[current].tag == TAG_TR {
                walk_table_row(eng, current, columns, phase, occupied_until,
                               row_index, inner_x, cursor_y, in_pre, clip);
                if phase == TablePass.Measure && columns.overflow {
                    return;
                }
                row_index += 1;
            } else if parent == table && eng.nodes[current].first_child != NONE_U32 {
                occupied_until = [0; 32];
                row = eng.nodes[current].first_child;
            }
        }
        if row == NONE_U32 && parent != table {
            occupied_until = [0; 32];
            row = eng.nodes[parent].next_sibling;
        }
    }
}

// Place one cell and include its bottom margin in the row height.
fn place_table_cell(eng: Engine&, cell: u32, x: f32&, width: f32, row_top: f32,
                    cursor_y: f32&, in_pre: bool, clip: ClipRect) {
    var bottom = row_top;
    var margin = MarginState { .. };
    layout_block(eng, cell, x, width, bottom, margin, in_pre, 0, clip);
    bottom += margin_resolve(margin);
    if bottom > cursor_y {
        cursor_y = bottom;
    }
    x += width;
}

// Assign the same slots in all passes. Each column is visited at most once
// per row, including columns reserved by earlier rows. Nested tables own
// independent scratch; no references into Scene IR cross layout_block.
fn walk_table_row(eng: Engine&, row: u32, columns: TableColumns&, phase: TablePass,
                  occupied_until: i64[32]&, row_index: i64, inner_x: f32,
                  cursor_y: f32&, in_pre: bool, clip: ClipRect) {
    let row_top = cursor_y;
    var x = inner_x;
    var column: i64 = 0;
    var child = eng.nodes[row].first_child;
    while child != NONE_U32 {
        let cell = child;
        child = eng.nodes[cell].next_sibling;
        if eng.nodes[cell].kind != NODE_ELEMENT ||
           eng.styles[eng.nodes[cell].style_idx].display == DISPLAY_NONE {
            continue;
        }
        // If measurement exhausted the grid, stream every row from its
        // origin. A partial grid could push the remaining cells offscreen.
        if columns.overflow {
            let width = measure_intrinsic_w(eng, cell);
            place_table_cell(eng, cell, x, width, row_top, cursor_y, in_pre, clip);
            continue;
        }
        while column < occupied_until.len && occupied_until[column] > row_index {
            x += columns.widths[column];
            column += 1;
        }
        if column == occupied_until.len {
            columns.overflow = true;
            break;
        }

        let start = column;
        var span = table_span(eng, cell, "colspan");
        if span == 0 {
            span = 1;
        }
        if column + span > occupied_until.len {
            span = occupied_until.len - column;
        }
        let rows = table_span(eng, cell, "rowspan");
        let end_row = if rows == 0 { NONE_U32 as i64 } else { row_index + rows };
        var width: f32 = 0.0;
        for i in start..start + span {
            if end_row > occupied_until[i] {
                occupied_until[i] = end_row;
            }
            width += columns.widths[i];
        }
        column += span;

        if phase == TablePass.Place {
            place_table_cell(eng, cell, x, width, row_top, cursor_y, in_pre, clip);
        } else if phase == TablePass.Measure && span > 1 {
            columns.has_colspan = true;
        } else if phase == TablePass.Measure || span > 1 {
            let preferred = measure_intrinsic_w(eng, cell);
            if preferred > width {
                let extra = (preferred - width) / (span as f32);
                for i in start..column {
                    columns.widths[i] += extra;
                }
            }
        }
    }
    if column > columns.count {
        columns.count = column;
    }
}

// Resolve single-column widths before distributing any colspan deficit,
// then fit the shared tracks to the available width and place cells (#16).
fn layout_table_contents(eng: Engine&, table: u32, inner_x: f32, inner_w: f32,
                         cursor_y: f32&, in_pre: bool, clip: ClipRect) {
    var columns = TableColumns { .. };
    walk_table_rows(eng, table, columns, TablePass.Measure, inner_x, cursor_y, in_pre, clip);
    if columns.overflow {
        walk_table_rows(eng, table, columns, TablePass.Place, inner_x, cursor_y, in_pre, clip);
        return;
    }
    if columns.count == 0 {
        return;
    }
    if columns.has_colspan {
        walk_table_rows(eng, table, columns, TablePass.MeasureSpans, inner_x, cursor_y, in_pre, clip);
    }
    var total: f32 = 0.0;
    for i in columns.count {
        if columns.widths[i] < 16.0 {
            columns.widths[i] = 16.0;
        }
        total += columns.widths[i];
    }
    if total > inner_w {
        let scale = inner_w / total;
        for i in columns.count {
            columns.widths[i] *= scale;
        }
    }
    walk_table_rows(eng, table, columns, TablePass.Place, inner_x, cursor_y, in_pre, clip);
}

// Lays out a CSS Flexbox row container with flex-basis, flex-grow, flex-shrink,
// justify-content, and align-items (#16). At most 64 items, O(n²) worst case.
// Freeze loop adapted from Anser layout/flex.goose, flex_resolve_line_sizes
// (Copyright 2026 The Anser Contributors, Apache-2.0; see third_party/anser).
// Hokka uses outer sizes, hypothetical line breaks and signed violations (#106).
fn layout_flex_row(eng: Engine&, dense: u32, st: Style, inner_x: f32, inner_w: f32, cur_y: f32&,
                   in_pre: bool, clip: ClipRect) {
    let container_h = definite_box_height(st, -1.0);
    var items: u32[64] = [0; 64];
    var bases: f32[64] = [0.0; 64];
    var factors: f32[64] = [0.0; 64];
    var weights: f32[64] = [0.0; 64];
    var orders: i32[64] = [0; 64];
    var n: i64 = 0;
    var fch = eng.nodes[dense].first_child;
    while fch != NONE_U32 && n < 64 {
        if eng.nodes[fch].kind == NODE_ELEMENT {
            let item_style .= eng.styles[eng.nodes[fch].style_idx];
            if item_style.display != DISPLAY_NONE && !is_out_of_flow(eng, fch) {
                items[n] = fch;
                orders[n] = item_style.flex_order;
                n += 1;
            }
        }
        fch = eng.nodes[fch].next_sibling;
    }
    if n == 0 { return; }
    // CSS Flexbox §4.2: `order` sorts items before layout (stable, by (order, dom)).
    var srt: i64 = 0;
    while srt < n - 1 {
        var s2 = srt + 1;
        while s2 < n {
            if orders[s2] < orders[srt] {
                let ti = items[srt]; items[srt] = items[s2]; items[s2] = ti;
                let to = orders[srt]; orders[srt] = orders[s2]; orders[s2] = to;
            }
            s2 += 1;
        }
        srt += 1;
    }

    // Keep unclamped bases for distribution. Wrap using hypothetical outer
    // widths (§9.3), then reuse those slots for the final targets (§9.7).
    var minimums: f32[64] = [0.0; 64];
    var maximums: f32[64] = [0.0; 64];
    var capped: bool[64] = [false; 64];
    var widths: f32[64] = [0.0; 64];
    for i in 0..n {
        var style = eng.styles[eng.nodes[items[i]].style_idx];
        resolve_box_style(style, inner_w, container_h);
        let chrome = 2.0 * style.border_width + style.pad_left + style.pad_right;
        let margins = style.margin_left + style.margin_right;
        let outer_floor = chrome + margins;
        let extra = if style.box_sizing == 1 { margins } else { outer_floor };
        let basis = if style.flex_basis >= 0.0 { style.flex_basis } else { style.width };
        bases[i] = if basis >= 0.0 { basis + extra } else { measure_intrinsic_w(eng, items[i]) + margins };
        // Only the inner base participates in scaled shrink factors.
        weights[i] = bases[i] - outer_floor;
        capped[i] = style.max_width >= 0.0;
        maximums[i] = style.max_width + extra;
        minimums[i] = outer_floor;
        if style.min_width + extra > outer_floor {
            minimums[i] = style.min_width + extra;
        }
        if style.overflow_hide == 0 && style.min_width == 0.0 &&
           style.flex_basis == 0.0 && style.flex_grow == 0.0 {
            var child = eng.nodes[items[i]].first_child;
            while child != NONE_U32 {
                minimums[i] += measure_intrinsic_w(eng, child);
                child = eng.nodes[child].next_sibling;
            }
            if capped[i] && minimums[i] > maximums[i] {
                minimums[i] = maximums[i];
                if minimums[i] < outer_floor {
                    minimums[i] = outer_floor;
                }
            }
        }
        widths[i] = bases[i];
        if capped[i] && widths[i] > maximums[i] {
            widths[i] = maximums[i];
        }
        if widths[i] < minimums[i] {
            widths[i] = minimums[i];
        }
    }

    var line_start: i64 = 0;
    var row_top = cur_y;
    var max_bot = row_top;
    while line_start < n {
        var line_end = line_start + 1;
        if st.flex_wrap != 0 {
            var acc_w = widths[line_start];
            while line_end < n {
                let next_w = acc_w + st.gap + widths[line_end];
                if next_w > inner_w + 0.5 { break; }
                acc_w = next_w;
                line_end += 1;
            }
        } else {
            line_end = n;
        }
        let ln = line_end - line_start;
        let total_gap = st.gap * (ln - 1);
        var hypothetical_used = total_gap;
        for i in line_start..line_end {
            hypothetical_used += widths[i];
        }
        let growing = hypothetical_used < inner_w;
        // A zero factor marks an item frozen at its hypothetical size.
        for i in line_start..line_end {
            let style .= eng.styles[eng.nodes[items[i]].style_idx];
            if growing && bases[i] <= widths[i] {
                factors[i] = style.flex_grow;
                weights[i] = factors[i];
            } else if !growing && bases[i] >= widths[i] {
                factors[i] = style.flex_shrink;
                weights[i] *= factors[i];
            }
        }

        // Each non-final pass freezes at least one item. Recompute from
        // original bases so an opposing violation can disappear next pass.
        var initial_free: f32 = 0.0;
        var violations: i8[64] = [0; 64];
        for pass_index in 0..ln {
            var used = total_gap;
            var total_factor: f32 = 0.0;
            var total_weight: f32 = 0.0;
            for i in line_start..line_end {
                if factors[i] > 0.0 {
                    used += bases[i];
                    total_factor += factors[i];
                    total_weight += weights[i];
                } else {
                    used += widths[i];
                }
            }
            if total_weight <= 0.0 {
                break;
            }
            var free_space = inner_w - used;
            if pass_index == 0 {
                initial_free = free_space;
            }
            if total_factor < 1.0 && css_fabs(initial_free * total_factor) < css_fabs(free_space) {
                free_space = initial_free * total_factor;
            }
            var total_violation: f32 = 0.0;
            for i in line_start..line_end {
                if factors[i] <= 0.0 {
                    continue;
                }
                let target = bases[i] + free_space * (weights[i] / total_weight);
                widths[i] = target;
                if capped[i] && target > maximums[i] {
                    widths[i] = maximums[i];
                }
                if widths[i] < minimums[i] {
                    widths[i] = minimums[i];
                }
                let adjustment = widths[i] - target;
                total_violation += adjustment;
                violations[i] = if adjustment > 0.0 { 1 } else if adjustment < 0.0 { -1 } else { 0 };
            }
            if total_violation == 0.0 {
                break;
            }
            for i in line_start..line_end {
                if (total_violation > 0.0 && violations[i] > 0) ||
                   (total_violation < 0.0 && violations[i] < 0) {
                    factors[i] = 0.0;
                }
            }
        }
        var used_w = total_gap;
        for i in line_start..line_end {
            used_w += widths[i];
        }

        let rem = if inner_w > used_w { inner_w - used_w } else { 0.0 };
        var fx = inner_x;
        var step_gap = st.gap;
        if st.justify == 1 {
            fx = inner_x + rem * 0.5;
        } else if st.justify == 3 {
            fx = inner_x + rem;
        } else if st.justify == 2 && ln > 1 {
            step_gap = st.gap + rem / (ln - 1);
        } else if st.justify == 4 && ln > 0 {
            let slot = rem / ln;
            fx = inner_x + slot * 0.5;
            step_gap = st.gap + slot;
        }

        var line_bot = row_top;
        var scene_starts: i64[64] = [0; 64];
        var scene_ends: i64[64] = [0; 64];
        var item_bots: f32[64] = [0.0; 64];
        let single_line_h = if st.flex_wrap == 0 { container_h } else { -1.0 };
        for i in line_start..line_end {
            let s0 = eng.scene.len;
            var item_y = row_top;
            var item_m = MarginState { .. };
            var ist = eng.styles[eng.nodes[items[i]].style_idx];
            resolve_box_style(ist, inner_w, container_h);
            let stretch_h = if st.align_items == 0 && ist.height < 0.0 && single_line_h > 0.0 {
                let sh = single_line_h - ist.margin_top - ist.margin_bottom;
                if sh > 0.0 { sh } else { 0.0 }
            } else { -1.0 };
            layout_block_ex(eng, items[i], fx, inner_w, item_y, item_m, in_pre, 0, clip,
                            widths[i] - ist.margin_left - ist.margin_right, stretch_h,
                            inner_x, row_top, inner_w, container_h, container_h);
            item_y += margin_resolve(item_m);
            if item_y > line_bot { line_bot = item_y; }
            scene_starts[i] = s0;
            scene_ends[i] = eng.scene.len;
            item_bots[i] = item_y;
            fx += widths[i] + step_gap;
        }
        let row_h = if single_line_h > (line_bot - row_top) { single_line_h } else { line_bot - row_top };
        for i in line_start..line_end {
            let ist_a = eng.styles[eng.nodes[items[i]].style_idx];
            let eff_align = if ist_a.align_self == 2 { 1 }
                            else if ist_a.align_self == 3 { 2 }
                            else if ist_a.align_self == 4 { 3 }
                            else if ist_a.align_self == 1 { 0 }
                            else { st.align_items };
            if eff_align == 2 || eff_align == 3 {
                let ih = item_bots[i] - row_top;
                let slack = row_h - ih;
                if slack > 0.5 {
                    let dy = if eff_align == 2 { slack * 0.5 } else { slack };
                    for k in scene_starts[i]..scene_ends[i] {
                        eng.scene[k].y += dy;
                        // The item's own overflow clip moves with it; an
                        // ancestor's clip (above the row) stays put.
                        if eng.scene[k].clip_h >= 0.0 && eng.scene[k].clip_y >= row_top {
                            eng.scene[k].clip_y += dy;
                        }
                    }
                    shift_box_rects(eng, scene_starts[i], scene_ends[i], 0.0, dy);
                }
            }
        }
        max_bot = line_bot;
        row_top = line_bot + st.row_gap;
        line_start = line_end;
    }
    cur_y = max_bot;
}

// Parses grid track templates and computes fixed/fr/auto column widths into fixed arrays (§7.8).
fn grid_parse_tracks(eng: Engine&, st: Style, inner_w: f32, container_h: f32,
                     col_kinds: u8[32]&, col_vals: f32[32]&, col_cnt_out: i64&,
                     row_h_out: f32[64]&, explicit_rows_out: i64&) {
    let uctx = UnitCtx {
        font_size_px: st.font_size,
        root_font_size_px: eng.root_font_size,
        vw_px: eng.viewport_w,
        vh_px: eng.viewport_h,
        prefers_dark: eng.preferred_dark != 0,
    };
    var calc_nodes: CalcNode[>..] = [];
    var col_tracks: CssLength[>..] = [];
    var row_tracks: CssLength[>..] = [];
    var col_cnt: i64 = 1;
    var auto_rep = CssGridAutoRepeat.None;
    if st.grid_cols_len > 0 {
        let cs = eng.grid_text[st.grid_cols_off..st.grid_cols_off + st.grid_cols_len];
        let _, cnt, rep, ok = css_parse_grid_template(cs, uctx, calc_nodes, col_tracks);
        if ok && cnt > 0 {
            col_cnt = cnt as i64;
            auto_rep = rep;
        }
    }
    var explicit_rows: i64 = 0;
    if st.grid_rows_len > 0 {
        let rs = eng.grid_text[st.grid_rows_off..st.grid_rows_off + st.grid_rows_len];
        let _, cnt, _, ok = css_parse_grid_template(rs, uctx, calc_nodes, row_tracks);
        if ok && cnt > 0 { explicit_rows = cnt as i64; }
    }
    if auto_rep != CssGridAutoRepeat.None && col_tracks.len > 0 {
        let tpl = col_tracks[0];
        let min_w = if tpl.kind == LengthKind.Px { tpl.val } else { 100.0 };
        let step = if min_w + st.gap > 1.0 { min_w + st.gap } else { 1.0 };
        var fit = ((inner_w + st.gap) / step) as i64;
        if fit < 1 { fit = 1; }
        if fit > 32 { fit = 32; }
        col_cnt = fit;
        while col_tracks.len < col_cnt { col_tracks.push(tpl); }
    }
    if col_cnt < 1 { col_cnt = 1; }
    if col_cnt > 32 { col_cnt = 32; }
    col_cnt_out = col_cnt;
    explicit_rows_out = explicit_rows;
    for c in 0..col_cnt {
        if c < col_tracks.len {
            let tr = col_tracks[c];
            if tr.kind == LengthKind.Px { col_kinds[c] = 1; col_vals[c] = tr.val; }
            else if tr.kind == LengthKind.Percent { col_kinds[c] = 1; col_vals[c] = inner_w * (tr.val * 0.01); }
            else if tr.kind == LengthKind.Fr { col_kinds[c] = 2; col_vals[c] = if tr.val > 0.0 { tr.val } else { 1.0 }; }
            else { col_kinds[c] = 3; col_vals[c] = 0.0; }
        } else {
            col_kinds[c] = 2; col_vals[c] = 1.0;
        }
    }
    for r in 0..64 {
        if r < row_tracks.len {
            let rt = row_tracks[r];
            if rt.kind == LengthKind.Px { row_h_out[r] = rt.val; }
            else if rt.kind == LengthKind.Percent && container_h > 0.0 { row_h_out[r] = container_h * (rt.val * 0.01); }
        }
    }
}

// Lays out a CSS Grid container (#56): explicit/auto tracks (px, %, fr, auto, repeat),
// explicit line/span placement, row/col auto-placement, gaps, and alignment.
fn layout_grid_container(eng: Engine&, dense: u32, st: Style, inner_x: f32, inner_w: f32, cur_y: f32&,
                         in_pre: bool, clip: ClipRect) {
    let container_h = definite_box_height(st, -1.0);
    var col_kinds: u8[32] = [0; 32];
    var col_vals: f32[32] = [0.0; 32];
    var col_cnt: i64 = 1;
    var row_h: f32[64] = [0.0; 64];
    var explicit_rows: i64 = 0;
    grid_parse_tracks(eng, st, inner_w, container_h, col_kinds, col_vals, col_cnt, row_h, explicit_rows);
    var areas: GridAreaDef[..32] = [];
    let template = eng.grid_text[st.grid_areas_off..st.grid_areas_off + st.grid_areas_len];
    if template.len > 0 {
        let columns, rows, valid = parse_grid_area_map(template, areas);
        if valid {
            if columns > col_cnt { col_cnt = columns; }
            if rows > explicit_rows { explicit_rows = rows; }
        }
    }

    var items: u32[64] = [0; 64];
    var item_cs: i64[64] = [0; 64];
    var item_cspan: i64[64] = [1; 64];
    var item_rs: i64[64] = [0; 64];
    var item_rspan: i64[64] = [1; 64];
    var n: i64 = 0;
    var gch = eng.nodes[dense].first_child;
    while gch != NONE_U32 && n < 64 {
        if eng.nodes[gch].kind == NODE_ELEMENT {
            var ist = eng.styles[eng.nodes[gch].style_idx];
            if ist.display != DISPLAY_NONE && !is_out_of_flow(eng, gch) {
                // Names resolve against this container, never the shared Style.
                if ist.grid_name_len > 0 {
                    let name = eng.grid_text[ist.grid_name_off..ist.grid_name_off + ist.grid_name_len];
                    let index = grid_area_index(template, areas[..], name);
                    if index >= 0 {
                        let area = areas[index];
                        if ist.grid_col_start == -1 {
                            ist.grid_col_start = area.col_start as i16;
                            ist.grid_col_span = area.col_span as i16;
                        }
                        if ist.grid_row_start == -1 {
                            ist.grid_row_start = area.row_start as i16;
                            ist.grid_row_span = area.row_span as i16;
                        }
                    }
                }
                items[n] = gch;
                var cs = (ist.grid_col_start as i64) - 1;
                var csp = ist.grid_col_span as i64;
                if csp < 1 { csp = 1; }
                if csp > 32 { csp = 32; }
                if cs > 32 - csp { cs = 32 - csp; }
                if csp > col_cnt { col_cnt = csp; }
                if cs + csp > col_cnt { col_cnt = cs + csp; }
                var rs = (ist.grid_row_start as i64) - 1;
                var rsp = ist.grid_row_span as i64;
                if rsp < 1 { rsp = 1; }
                if rsp > 64 { rsp = 64; }
                if rs > 64 - rsp { rs = 64 - rsp; }
                item_cs[n] = cs;
                item_cspan[n] = csp;
                item_rs[n] = rs;
                item_rspan[n] = rsp;
                n += 1;
            }
        }
        gch = eng.nodes[gch].next_sibling;
    }
    guard n > 0 else { return; }

    // Occupancy grid (up to 32 cols x 64 rows).
    var occ: bool[2048] = [false; 2048];
    var max_row: i64 = explicit_rows;
    // 1. Reserve definite positions before searching for free cells (§8.5).
    for i in 0..n {
        if item_cs[i] >= 0 && item_rs[i] >= 0 {
            let c0 = item_cs[i];
            let r0 = item_rs[i];
            for rr in r0..(r0 + item_rspan[i]) {
                for cc in c0..(c0 + item_cspan[i]) { occ[rr * 32 + cc] = true; }
                if rr + 1 > max_row { max_row = rr + 1; }
            }
        }
    }
    // Row-locked items search independently before the sparse row-flow cursor.
    var next_column: i64[64] = [0; 64];
    var cursor_row: i64 = 0;
    var cursor_column: i64 = 0;
    for phase in 0..2 {
        for index in 0..n {
            let locked_row = item_rs[index] >= 0;
            let locked_column = item_cs[index] >= 0;
            if locked_row && locked_column { continue; }
            if locked_row != (phase == 0) { continue; }
            let width = item_cspan[index];
            let height = item_rspan[index];
            var row = if locked_row { item_rs[index] } else { cursor_row };
            var column = if locked_row { next_column[row] } else { cursor_column };
            if locked_column {
                if item_cs[index] < column { row += 1; }
                column = item_cs[index];
            }
            while row + height <= 64 {
                if column + width > 32 && locked_row { break; }
                if column + width > col_cnt && !locked_row {
                    row += 1;
                    column = 0;
                    continue;
                }
                var free = true;
                for y in row..row + height {
                    for x in column..column + width {
                        if occ[y * 32 + x] { free = false; break; }
                    }
                    if !free { break; }
                }
                if !free {
                    if locked_column { row += 1; } else { column += 1; }
                    continue;
                }
                for y in row..row + height {
                    for x in column..column + width { occ[y * 32 + x] = true; }
                }
                item_cs[index] = column;
                item_rs[index] = row;
                if column + width > col_cnt { col_cnt = column + width; }
                if row + height > max_row { max_row = row + height; }
                if locked_row {
                    next_column[row] = column + width;
                } else {
                    cursor_row = row;
                    cursor_column = column;
                }
                break;
            }
        }
    }
    if max_row < 1 { max_row = 1; }

    // 2. Track sizing for columns: resolve fixed/px/%/auto first, then distribute fr.
    var col_w: f32[32] = [0.0; 32];
    var col_fr: f32[32] = [0.0; 32];
    var used_col_w: f32 = if col_cnt > 1 { st.gap * ((col_cnt - 1) as f32) } else { 0.0 };
    var total_fr: f32 = 0.0;
    for c in 0..col_cnt {
        if col_kinds[c] == 1 {
            col_w[c] = col_vals[c];
        } else if col_kinds[c] == 2 {
            col_fr[c] = col_vals[c];
            total_fr += col_fr[c];
        } else {
            // auto / min-content / max-content: measure single-column items.
            var mw: f32 = 0.0;
            for i in 0..n {
                if item_cs[i] == c && item_cspan[i] == 1 {
                    let iw = measure_intrinsic_w(eng, items[i]);
                    if iw > mw { mw = iw; }
                }
            }
            col_w[c] = mw;
        }
        used_col_w += col_w[c];
    }
    if total_fr > 0.0 && inner_w > used_col_w {
        let rem = inner_w - used_col_w;
        for c in 0..col_cnt {
            if col_fr[c] > 0.0 {
                col_w[c] += rem * (col_fr[c] / total_fr);
            }
        }
    }
    var col_x: f32[32] = [0.0; 32];
    var cx = inner_x;
    for c in 0..col_cnt {
        col_x[c] = cx;
        cx += col_w[c] + st.gap;
    }

    // 3. Layout items row by row, computing row heights dynamically.
    var row_y: f32[64] = [0.0; 64];
    var ry = cur_y;
    for r in 0..max_row {
        row_y[r] = ry;
        var rh: f32 = row_h[r];
        for i in 0..n {
            if item_rs[i] != r || item_cs[i] < 0 || item_cs[i] + item_cspan[i] > col_cnt { continue; }
            let c0 = item_cs[i];
            let csp = item_cspan[i];
            var cw: f32 = 0.0;
            for cc in c0..(c0 + csp) {
                cw += col_w[cc];
                if cc > c0 { cw += st.gap; }
            }
            var ist = eng.styles[eng.nodes[items[i]].style_idx];
            resolve_box_style(ist, cw, container_h);
            let avail_iw = cw - ist.margin_left - ist.margin_right;
            var item_fw = avail_iw;
            if (st.justify_items == 2 || st.justify_items == 3) && ist.width < 0.0 {
                let iw = measure_intrinsic_w(eng, items[i]);
                item_fw = if iw < avail_iw { iw } else { avail_iw };
            }
            var iy = ry;
            var im = MarginState { .. };
            let s0 = eng.scene.len;
            layout_block_ex(eng, items[i], col_x[c0], cw, iy, im, in_pre, 0, clip,
                            item_fw, -1.0,
                            inner_x, ry, inner_w, container_h, container_h);
            iy += margin_resolve(im);
            let ih = iy - ry;
            if item_rspan[i] == 1 && ih > rh { rh = ih; }
            let s1 = eng.scene.len;
            if (st.justify_items == 2 || st.justify_items == 3) && s1 > s0 {
                var max_r = col_x[c0];
                for k in s0..s1 {
                    let r_edge = eng.scene[k].x + eng.scene[k].w;
                    if r_edge > max_r { max_r = r_edge; }
                }
                let slack_x = cw - (max_r - col_x[c0]);
                if slack_x > 0.5 {
                    let dx = if st.justify_items == 2 { slack_x * 0.5 } else { slack_x };
                    for k in s0..s1 {
                        eng.scene[k].x += dx;
                        if eng.scene[k].clip_w >= 0.0 && eng.scene[k].clip_x >= col_x[c0] {
                            eng.scene[k].clip_x += dx;
                        }
                    }
                    shift_box_rects_x(eng, s0, s1, dx);
                }
            }
            if rh > ih && (st.align_items == 2 || st.align_items == 3) {
                let dy = if st.align_items == 2 { (rh - ih) * 0.5 } else { rh - ih };
                for k in s0..s1 {
                    eng.scene[k].y += dy;
                    if eng.scene[k].clip_h >= 0.0 && eng.scene[k].clip_y >= ry { eng.scene[k].clip_y += dy; }
                }
                shift_box_rects(eng, s0, s1, 0.0, dy);
            }
        }
        row_h[r] = rh;
        ry += rh + (if r + 1 < max_row { st.row_gap } else { 0.0 });
    }
    cur_y = ry;
}

// CSS Overflow §3: <body> overflow propagates to the viewport when <html> has
// overflow:visible and no paint containment, so <body> stays non-BFC.
fn body_propagates_overflow(eng: Engine&, dense: u32, st: Style) -> bool {
    let nd .= eng.nodes[dense];
    if nd.tag != TAG_BODY || st.overflow_hide == 0 || st.contain_paint != 0 { return false; }
    if st.display == DISPLAY_NONE || st.display == DISPLAY_CONTENTS { return false; }
    if nd.parent == NONE_U32 || nd.parent >= eng.nodes.len { return false; }
    let p .= eng.nodes[nd.parent];
    if p.tag != TAG_HTML { return false; }
    let pst = eng.styles[p.style_idx];
    pst.overflow_hide == 0 && pst.contain_paint == 0 &&
    pst.display != DISPLAY_NONE && pst.display != DISPLAY_CONTENTS
}

// Convenience wrapper for normal-flow block layout (no forced flex dimensions).
recursive fn layout_block(eng: Engine&, dense: u32, x: f32, avail_w: f32, cur_y: f32&, pending_m: MarginState&,
                          in_pre: bool, li_index: u32, clip: ClipRect) {
    layout_block_ex(eng, dense, x, avail_w, cur_y, pending_m, in_pre, li_index, clip,
                    -1.0, -1.0, 0.0, 0.0, eng.viewport_w, eng.viewport_h, -1.0);
}

// Lays out a block subtree rooted at `dense` inside `(x, avail_w)` at `cur_y`,
// applying CSS 2.1 §8.3.1 vertical margin collapsing and CSS positioning.
// CSS Visibility §2: visibility:hidden boxes lay out normally but paint
// nothing; the wrapper snapshots and truncates so flow state advances.
recursive fn layout_block_ex(eng: Engine&, dense: u32, x: f32, avail_w: f32, cur_y: f32&, pending_m: MarginState&,
                             in_pre: bool, li_index: u32, clip: ClipRect,
                             forced_w: f32, forced_h: f32,
                             cb_x: f32, cb_y: f32, cb_w: f32, cb_h: f32, parent_h: f32) {
    guard dense != NONE_U32 && dense < eng.nodes.len else { return; }
    guard eng.tree_depth < MAX_TREE_DEPTH else { return; }
    if (eng.nodes[dense].flags & NODE_FLAG_DEAD) != 0 { return; }
    eng.tree_depth += 1;
    let hidden = eng.nodes[dense].kind == NODE_ELEMENT
                 && eng.styles[eng.nodes[dense].style_idx].vis_hidden != 0;
    if hidden {
        let snap = eng.scene.len;
        layout_block_inner(eng, dense, x, avail_w, cur_y, pending_m, in_pre, li_index, clip,
                           forced_w, forced_h, cb_x, cb_y, cb_w, cb_h, parent_h);
        if eng.scene.len > snap { eng.scene.resize(snap); }
    } else {
        layout_block_inner(eng, dense, x, avail_w, cur_y, pending_m, in_pre, li_index, clip,
                           forced_w, forced_h, cb_x, cb_y, cb_w, cb_h, parent_h);
    }
    eng.tree_depth -= 1;
}

// Inner block layout: all callers route through layout_block_ex.
recursive fn layout_block_inner(eng: Engine&, dense: u32, x: f32, avail_w: f32, cur_y: f32&, pending_m: MarginState&,
                             in_pre: bool, li_index: u32, clip: ClipRect,
                             forced_w: f32, forced_h: f32,
                             cb_x: f32, cb_y: f32, cb_w: f32, cb_h: f32, parent_h: f32) {
    guard dense != NONE_U32 && dense < eng.nodes.len else { return; }
    if (eng.nodes[dense].flags & NODE_FLAG_DEAD) != 0 { return; }
    let kind = eng.nodes[dense].kind;
    var st = eng.styles[eng.nodes[dense].style_idx];
    if kind == NODE_ELEMENT && st.display == DISPLAY_NONE { return; }

    if kind == NODE_DOCUMENT {
        var ch = eng.nodes[dense].first_child;
        while ch != NONE_U32 {
            layout_block(eng, ch, x, avail_w, cur_y, pending_m, false, 0, clip);
            ch = eng.nodes[ch].next_sibling;
        }
        cur_y += margin_resolve(pending_m);
        margin_clear(pending_m);
        return;
    }

    // CSS Display §2.2: `display: contents` generates no box; children participate in parent flow.
    if st.display == DISPLAY_CONTENTS {
        var ch = eng.nodes[dense].first_child;
        while ch != NONE_U32 {
            if is_block_elem(eng, ch) {
                layout_block_ex(eng, ch, x, avail_w, cur_y, pending_m, in_pre, 0, clip,
                                -1.0, -1.0, cb_x, cb_y, cb_w, cb_h, parent_h);
            }
            ch = eng.nodes[ch].next_sibling;
        }
        return;
    }

    // Out-of-flow CSS positioning (position: absolute / position: fixed) [M:0.5.2§10b].
    if st.position == POS_ABSOLUTE || st.position == POS_FIXED {
        let base_x = if st.position == POS_FIXED { 0.0 } else { cb_x };
        let base_y = if st.position == POS_FIXED { 0.0 } else { cb_y };
        let ref_w = if st.position == POS_FIXED { eng.viewport_w } else { cb_w };
        let ref_h = if st.position == POS_FIXED { eng.viewport_h } else { cb_h };
        resolve_box_style(st, ref_w, ref_h);
        let left = st.pos_left > -1e8;
        let right = st.pos_right > -1e8;
        let top = st.pos_top > -1e8;
        let bottom = ref_h >= 0.0 && st.pos_bottom > -1e8;
        let replaced = eng.nodes[dense].tag == TAG_IMG;
        let horiz_chrome = 2.0 * st.border_width + st.pad_left + st.pad_right;
        let vert_chrome = 2.0 * st.border_width + st.pad_top + st.pad_bottom;
        if replaced {
            if st.width < 0.0 { st.width = parse_html_dim_attr(eng, dense, "width"); }
            if st.height < 0.0 { st.height = parse_html_dim_attr(eng, dense, "height"); }
        }
        // Range inputs position by track geometry, not by UA text size (#253).
        let is_range = replaced == false && eng.nodes[dense].tag == TAG_INPUT && is_range_input(eng, dense);
        if is_range {
            if st.width < 0.0 { st.width = 129.0; }
            if st.height < 0.0 { st.height = 16.0; }
        }
        var bw = if st.width >= 0.0 {
            if st.box_sizing == 1 { st.width } else { st.width + horiz_chrome }
        } else if left && right && !replaced {
            ref_w - st.pos_left - st.pos_right - st.margin_left - st.margin_right
        } else { measure_intrinsic_w(eng, dense) };
        if st.max_width >= 0.0 {
            let mw = if st.box_sizing == 1 { st.max_width } else { st.max_width + horiz_chrome };
            if mw < bw { bw = mw; }
        }
        if st.min_width > 0.0 {
            let mw = if st.box_sizing == 1 { st.min_width } else { st.min_width + horiz_chrome };
            if mw > bw { bw = mw; }
        }
        if bw < horiz_chrome { bw = horiz_chrome; }
        // CSS 2.2 §10.7: compare border boxes throughout. The minimum wins
        // when the constraints conflict, even for a content-dependent height.
        let extra_height = if st.box_sizing == 1 { 0.0 } else { vert_chrome };
        let minimum_height = st.min_height + extra_height;
        let maximum_height = st.max_height + extra_height;
        var fixed_h = if st.height >= 0.0 {
            if st.box_sizing == 1 { st.height } else { st.height + vert_chrome }
        } else if top && bottom && !replaced { ref_h - st.pos_top - st.pos_bottom - st.margin_top - st.margin_bottom }
        else { -1.0 };
        let tentative_height = fixed_h;
        if st.height >= 0.0 || (top && bottom && !replaced) {
            if st.max_height >= 0.0 && fixed_h > maximum_height { fixed_h = maximum_height; }
            if fixed_h < minimum_height { fixed_h = minimum_height; }
            if fixed_h < vert_chrome { fixed_h = vert_chrome; }
        }
        // Unlike inline-axis margins, two vertical auto margins share even
        // negative free space. A single auto top absorbs the whole remainder.
        // A clamped stretch size also becomes definite on the §10.7 retry.
        if top && bottom && (st.height >= 0.0 || fixed_h != tentative_height) &&
           (st.box_units & LEN_AUTO_T) != 0 {
            let remaining = ref_h - st.pos_top - st.pos_bottom - fixed_h - st.margin_bottom;
            st.margin_top = if (st.box_units & LEN_AUTO_B) != 0 { remaining * 0.5 } else { remaining };
        }
        var bx = if left { base_x + st.pos_left + st.margin_left }
                 else if right { base_x + ref_w - st.pos_right - bw - st.margin_right }
                 else { x + st.margin_left };
        if left && right && st.width >= 0.0 && (st.box_units & LEN_AUTO_L) != 0 && (st.box_units & LEN_AUTO_R) != 0 {
            let avail_abs = ref_w - st.pos_left - st.pos_right - bw;
            if avail_abs > 0.0 { bx = base_x + st.pos_left + avail_abs * 0.5; }
        }
        let by = if top { base_y + st.pos_top + st.margin_top }
                 else if bottom && fixed_h >= 0.0 { base_y + ref_h - st.pos_bottom - fixed_h - st.margin_bottom }
                 else { cur_y + st.margin_top };
        var dummy_m = MarginState { .. };
        let self_clip = if st.position == POS_FIXED { ClipRect { .. } } else { clip };
        let oof_scene_start = eng.scene.len;
        var bg_i: i64 = -1;
        if st.bg_color != 0 || st.border_width > 0.0 {
            bg_i = emit_rect(eng, bx, by, bw, 0.0, st.bg_color, st.border_color,
                             st.border_width, st.border_radius, dense, self_clip);
        }
        let children_scene_start = eng.scene.len;
        let init_h = if fixed_h >= 0.0 { fixed_h }
                     else if st.max_height >= 0.0 && st.min_height <= st.max_height { maximum_height }
                     else { 1000000.0 };
        let oof_clip = if st.overflow_hide != 0 {
            overflow_clip_rect(self_clip, bx, by, bw, init_h, st)
        } else {
            self_clip
        };
        var dummy_y = by + st.border_width + st.pad_top;
        let ix = bx + st.border_width + st.pad_left;
        let iw = if bw > horiz_chrome { bw - horiz_chrome } else { 0.0 };
        let abs_h = definite_box_height(st, fixed_h);
        var ic = InlineCursor {
            owner: dense,
            cb_x: bx + st.border_width, cb_y: by + st.border_width,
            cb_w: bw - 2.0 * st.border_width,
            cb_h: if abs_h >= 0.0 { abs_h + st.pad_top + st.pad_bottom } else { -1.0 },
            pct_w: iw,
            clip_x: if st.overflow_hide != 0 { bx + st.border_width } else { ix },
            clip_w: if st.overflow_hide != 0 { iw + st.pad_left + st.pad_right } else { -1.0 },
            x: ix, y: dummy_y, start_x: ix, max_x: ix + iw,
            containing_h: abs_h,
            line_h: 0.0, line_ascent: 0.0, line_start_idx: eng.scene.len,
            line_item_start: eng.line_items.len,
            text_align: st.text_align, has_content: false, prev_was_space: true,
            pending_indent: st.text_indent,
            in_pre: in_pre,
        };
        if replaced {
            st.margin_left = 0.0; st.margin_right = 0.0;
            st.margin_top = 0.0; st.margin_bottom = 0.0;
            layout_img_inline(eng, dense, st, ic, dummy_y, oof_clip);
        }
        // An out-of-flow flex row lays its items out as a flex row too
        // (CSS Flexbox §3 applies to every block-level flex container); its
        // own out-of-flow children then go through the loop below.
        let abs_flex_row = (st.display == DISPLAY_FLEX || st.display == DISPLAY_INLINE_FLEX) && st.flex_dir == 0;
        if abs_flex_row {
            layout_flex_row(eng, dense, st, ix, iw, dummy_y, in_pre, oof_clip);
            ic.y = dummy_y; ic.x = ix; ic.line_start_idx = eng.scene.len;
        }
        var ch = eng.nodes[dense].first_child;
        while ch != NONE_U32 {
            if abs_flex_row && !is_out_of_flow(eng, ch) {
                ch = eng.nodes[ch].next_sibling;
                continue;
            }
            if is_block_elem(eng, ch) {
                flush_inline(eng, ic, dummy_y);
                ic.pending_indent = 0.0;
                layout_block_ex(eng, ch, ix, iw, dummy_y, dummy_m, in_pre, 0, oof_clip,
                                -1.0, -1.0, bx + st.border_width, by + st.border_width,
                                bw - 2.0 * st.border_width,
                                if abs_h >= 0.0 { abs_h + st.pad_top + st.pad_bottom } else { -1.0 }, abs_h);
                ic.y = dummy_y; ic.x = ix; ic.line_start_idx = eng.scene.len;
            } else {
                ic.y = dummy_y;
                layout_inline_subtree(eng, ch, ic, dummy_y, in_pre, oof_clip);
            }
            ch = eng.nodes[ch].next_sibling;
        }
        flush_inline(eng, ic, dummy_y);
        dummy_y += margin_resolve(dummy_m) + st.pad_bottom + st.border_width;
        var bh = if fixed_h >= 0.0 { fixed_h } else { dummy_y - by };
        if fixed_h < 0.0 {
            if st.max_height >= 0.0 && bh > maximum_height { bh = maximum_height; }
            if bh < minimum_height { bh = minimum_height; }
            if bh < vert_chrome { bh = vert_chrome; }
        }
        if bg_i >= 0 { eng.scene[bg_i].h = bh; }
        if st.overflow_hide != 0 {
            let final_clip = overflow_clip_rect(self_clip, bx, by, bw, bh, st);
            apply_final_clip(eng, children_scene_start, final_clip, dense);
        }
        let out_at = if bg_i >= 0 { bg_i } else { children_scene_start };
        let n_out = insert_outline_rects(eng, out_at, bx, by, bw, bh, st, dense, self_clip);
        // Retained border box for CSSOM reads (#252); a relative offset
        // below in the in-flow path moves it with the painted items.
        record_box_rect(eng, dense, bx, by, bw, bh);
        finish_stacking_group(eng, oof_scene_start, children_scene_start + n_out, st);
        return;
    }

    let tag = eng.nodes[dense].tag;
    let eff_parent_h = if tag == TAG_HTML && parent_h < 0.0 { eng.viewport_h } else { parent_h };
    resolve_box_style(st, avail_w, eff_parent_h);
    let scene_start_for_rel = eng.scene.len;

    if tag == TAG_HR {
        margin_add(pending_m, st.margin_top);
        cur_y += margin_resolve(pending_m);
        margin_clear(pending_m);
        let hr_col = if st.border_color != 0 { st.border_color } else { st.color };
        let hr_bw = if st.border_width > 0.0 { st.border_width } else { 1.0 };
        let _ = emit_rect(eng, x, cur_y, avail_w, 2.0 * hr_bw, st.bg_color, hr_col, hr_bw, 0.0, dense, clip);
        record_box_rect(eng, dense, x, cur_y, avail_w, 2.0 * hr_bw);
        cur_y += 2.0 * hr_bw;
        margin_add(pending_m, st.margin_bottom);
        return;
    }

    // 1. Margin collapsing classification (CSS 2.1 §8.3.1) + CSS Overflow §3 body propagation.
    let eff_overflow_hide: u8 = if st.overflow_hide != 0 && !body_propagates_overflow(eng, dense, st) { 1 } else { 0 };
    let bw_t = st.border_top_w;
    let bw_r = st.border_right_w;
    let bw_b = st.border_bottom_w;
    let bw_l = st.border_left_w;
    let uniform_b = bw_t == bw_r && bw_r == bw_b && bw_b == bw_l &&
                    st.border_top_c == st.border_right_c && st.border_right_c == st.border_bottom_c &&
                    st.border_bottom_c == st.border_left_c;
    // Flexbox §4 and Grid §6: each item establishes an independent formatting
    // context. Its top is known before looking at the first painted descendant.
    let parent = eng.nodes[dense].parent;
    let parent_display = if parent == NONE_U32 { DISPLAY_NONE }
                         else { eng.styles[eng.nodes[parent].style_idx].display };
    let independent_item = parent_display == DISPLAY_FLEX || parent_display == DISPLAY_INLINE_FLEX ||
                           parent_display == DISPLAY_GRID || parent_display == DISPLAY_INLINE_GRID;
    let is_bfc = independent_item || (eff_overflow_hide != 0 && overflow_establishes_bfc(st)) || st.display == DISPLAY_FLEX || st.display == DISPLAY_INLINE_FLEX ||
                 st.display == DISPLAY_GRID || st.display == DISPLAY_INLINE_GRID ||
                 st.display == DISPLAY_INLINE_BLOCK || tag == TAG_HTML || tag == TAG_TABLE;
    let has_top_sep = is_bfc || bw_t > 0.0 || st.pad_top > 0.0;
    let has_bot_sep = is_bfc || bw_b > 0.0 || st.pad_bottom > 0.0 || st.height >= 0.0;

    margin_add(pending_m, st.margin_top);
    if has_top_sep {
        cur_y += margin_resolve(pending_m);
        margin_clear(pending_m);
    }

    // 2. Block width: CSS content-box (default) vs border-box [M:H0].
    let horiz_chrome = bw_l + bw_r + st.pad_left + st.pad_right;
    var box_w = avail_w - st.margin_left - st.margin_right;
    if forced_w >= 0.0 {
        box_w = forced_w;
    } else if st.width >= 0.0 {
        box_w = if st.box_sizing == 1 { st.width } else { st.width + horiz_chrome };
    }
    if st.max_width >= 0.0 {
        let mw = if st.box_sizing == 1 { st.max_width } else { st.max_width + horiz_chrome };
        if mw < box_w { box_w = mw; }
    }
    if st.min_width > 0.0 {
        let minw = if st.box_sizing == 1 { st.min_width } else { st.min_width + horiz_chrome };
        if minw > box_w { box_w = minw; }
    }
    if box_w < 0.0 { box_w = 0.0; }
    let free_w = avail_w - st.margin_left - st.margin_right - box_w;
    let auto_offset = if forced_w < 0.0 && free_w > 0.0 && (st.box_units & LEN_AUTO_L) != 0 {
        if (st.box_units & LEN_AUTO_R) != 0 { free_w * 0.5 } else { free_w }
    } else { 0.0 };
    let box_x = x + st.margin_left + auto_offset;

    var box_top = cur_y;
    var top_anchored = has_top_sep;
    // Skip painting bg_color on the node whose background propagated to the viewport canvas.
    let paint_bg = if dense == eng.canvas_bg_node { 0 as u32 } else { st.bg_color };
    var bg_idx: i64 = -1;
    if paint_bg != 0 || (uniform_b && bw_t > 0.0) {
        // CSS Borders §3.1: initial border-color is currentColor (st.color).
        let eff_bcol = if st.border_top_c != 0 { st.border_top_c }
                       else if st.border_color != 0 { st.border_color }
                       else { st.color };
        bg_idx = emit_rect(eng, box_x, box_top, box_w, 0.0, paint_bg, eff_bcol,
                           if uniform_b { bw_t } else { 0.0 }, st.border_radius, dense, clip);
    }

    cur_y += bw_t + st.pad_top;
    let inner_x = box_x + bw_l + st.pad_left;
    var inner_w = box_w - horiz_chrome;
    if inner_w < 0.0 { inner_w = 0.0; }
    let inner_h = definite_box_height(st, forced_h);
    let children_scene_start = eng.scene.len;

    // Clip children if overflow: hidden is set on this block (bound height early when max-height is definite).
    let init_clip_h = if st.max_height >= 0.0 && st.min_height <= st.max_height { st.max_height } else { 1000000.0 };
    let child_clip = if eff_overflow_hide != 0 {
        overflow_clip_rect(clip, box_x, box_top, box_w, init_clip_h, st)
    } else {
        clip
    };

    // Draw list marker for <li> elements (anchors top margin before marker).
    if tag == TAG_LI && st.list_none == 0 {
        if !top_anchored {
            cur_y += margin_resolve(pending_m);
            margin_clear(pending_m);
            box_top = cur_y;
            top_anchored = true;
            if bg_idx >= 0 { eng.scene[bg_idx].y = box_top; }
        }
        let marker_off = eng.text_buf.len as u32;
        if li_index > 0 { format(eng.text_buf, li_index, "."); }
        else { eng.text_buf.append("•"); }
        let marker_len = (eng.text_buf.len as u32) - marker_off;
        emit_text(eng, inner_x - 16.0, cur_y, 14.0, used_line_height(st), st,
                  marker_off, marker_len, dense, child_clip);
    }

    let child_pre = in_pre || tag == TAG_PRE;

    // CSS Flexbox §4.5: column containers stack items in `order` sequence.
    // SKIP: flex-column stretch sizing (align-items) not yet applied — children
    // use normal block width; the portal footer only needs vertical order.
    if (st.display == DISPLAY_FLEX || st.display == DISPLAY_INLINE_FLEX) && st.flex_dir == 1 {
        if !top_anchored {
            cur_y += margin_resolve(pending_m);
            margin_clear(pending_m);
            box_top = cur_y;
            top_anchored = true;
            if bg_idx >= 0 { eng.scene[bg_idx].y = box_top; }
        }
        var items: u32[64] = [0; 64];
        var orders: i32[64] = [0; 64];
        var n: i64 = 0;
        var fch = eng.nodes[dense].first_child;
        while fch != NONE_U32 && n < 64 {
            if eng.nodes[fch].kind == NODE_ELEMENT {
                var ist = eng.styles[eng.nodes[fch].style_idx];
                if ist.display != DISPLAY_NONE && !is_out_of_flow(eng, fch) {
                    items[n] = fch;
                    orders[n] = ist.flex_order;
                    n += 1;
                }
            }
            fch = eng.nodes[fch].next_sibling;
        }
        // Stable sort by (order, DOM index).
        var srt: i64 = 0;
        while srt < n - 1 {
            var s2 = srt + 1;
            while s2 < n {
                if orders[s2] < orders[srt] {
                    let ti = items[srt]; items[srt] = items[s2]; items[s2] = ti;
                    let to = orders[srt]; orders[srt] = orders[s2]; orders[s2] = to;
                }
                s2 += 1;
            }
            srt += 1;
        }
        var item_s0: i64[64] = [0; 64];
        var item_s1: i64[64] = [0; 64];
        var item_at: u8[64] = [0; 64];
        var item_ab: u8[64] = [0; 64];
        var auto_cnt: i64 = 0;
        for i in n {
            if i > 0 { cur_y += st.row_gap; }
            var ist_f = eng.styles[eng.nodes[items[i]].style_idx];
            resolve_box_style(ist_f, inner_w, inner_h);
            if (ist_f.box_units & LEN_AUTO_T) != 0 { item_at[i] = 1; auto_cnt += 1; }
            if (ist_f.box_units & LEN_AUTO_B) != 0 { item_ab[i] = 1; auto_cnt += 1; }
            item_s0[i] = eng.scene.len;
            var item_m = MarginState { .. };
            let child_cb_x = if st.position != POS_STATIC { box_x + st.border_width } else { cb_x };
            let child_cb_y = if st.position != POS_STATIC { box_top + st.border_width } else { cb_y };
            let child_cb_w = if st.position != POS_STATIC { inner_w + st.pad_left + st.pad_right } else { cb_w };
            let child_cb_h = if st.position == POS_STATIC { cb_h }
                             else if inner_h >= 0.0 { inner_h + st.pad_top + st.pad_bottom } else { -1.0 };
            layout_block_ex(eng, items[i], inner_x, inner_w, cur_y, item_m, child_pre, 0, child_clip,
                            -1.0, -1.0, child_cb_x, child_cb_y, child_cb_w, child_cb_h, inner_h);
            cur_y += margin_resolve(item_m);
            item_s1[i] = eng.scene.len;
        }
        // CSS Flexbox §8.1: distribute remaining main-axis space across auto margins.
        if inner_h >= 0.0 && auto_cnt > 0 {
            let free_h = (box_top + bw_t + st.pad_top + inner_h) - cur_y;
            if free_h > 0.5 {
                let each = free_h / (auto_cnt as f32);
                var shift: f32 = 0.0;
                for i in n {
                    if item_at[i] != 0 { shift += each; }
                    if shift > 0.0 {
                        for k in item_s0[i]..item_s1[i] { eng.scene[k].y += shift; }
                        shift_box_rects(eng, item_s0[i], item_s1[i], 0.0, shift);
                    }
                    if item_ab[i] != 0 { shift += each; }
                }
                cur_y += shift;
            }
        }
        // Out-of-flow flex children: place from the content-box start (paint order).
        let prev_has_base_fc = eng.has_line_baseline;
        let prev_base_y_fc = eng.line_baseline_y;
        var ach = eng.nodes[dense].first_child;
        while ach != NONE_U32 {
            if is_out_of_flow(eng, ach) {
                var ay = box_top + st.pad_top;
                var am = MarginState { .. };
                let positioned = st.position != POS_STATIC;
                layout_block_ex(eng, ach, inner_x, inner_w, ay, am, child_pre, 0, child_clip, -1.0, -1.0,
                                if positioned { box_x + st.border_width } else { cb_x },
                                if positioned { box_top + st.border_width } else { cb_y },
                                if positioned { inner_w + st.pad_left + st.pad_right } else { cb_w },
                                if !positioned { cb_h } else if inner_h >= 0.0 { inner_h + st.pad_top + st.pad_bottom } else { -1.0 },
                                inner_h);
            }
            ach = eng.nodes[ach].next_sibling;
        }
        eng.has_line_baseline = prev_has_base_fc;
        eng.line_baseline_y = prev_base_y_fc;
    } else if tag == TAG_TABLE {
        if !top_anchored {
            cur_y += margin_resolve(pending_m);
            margin_clear(pending_m);
            box_top = cur_y;
            top_anchored = true;
            if bg_idx >= 0 { eng.scene[bg_idx].y = box_top; }
        }
        layout_table_contents(eng, dense, inner_x, inner_w, cur_y, child_pre, child_clip);
    } else if (st.display == DISPLAY_FLEX || st.display == DISPLAY_INLINE_FLEX) && st.flex_dir == 0 {
        if !top_anchored {
            cur_y += margin_resolve(pending_m);
            margin_clear(pending_m);
            box_top = cur_y;
            top_anchored = true;
            if bg_idx >= 0 { eng.scene[bg_idx].y = box_top; }
        }
        let flex_top = cur_y;
        layout_flex_row(eng, dense, st, inner_x, inner_w, cur_y, child_pre, child_clip);
        // Absolutely positioned flex children are not flex items; place them from the content-box start.
        // They must paint ABOVE in-flow flex items (CSS Painting Order §3), so
        // they are laid out last: their items land after every flex item.
        let prev_has_base_fr = eng.has_line_baseline;
        let prev_base_y_fr = eng.line_baseline_y;
        var ach = eng.nodes[dense].first_child;
        while ach != NONE_U32 {
            if is_out_of_flow(eng, ach) {
                var ay = flex_top;
                var am = MarginState { .. };
                let positioned = st.position != POS_STATIC;
                layout_block_ex(eng, ach, inner_x, inner_w, ay, am, child_pre, 0, child_clip, -1.0, -1.0,
                                if positioned { box_x + st.border_width } else { cb_x },
                                if positioned { box_top + st.border_width } else { cb_y },
                                if positioned { inner_w + st.pad_left + st.pad_right } else { cb_w },
                                if !positioned { cb_h } else if inner_h >= 0.0 { inner_h + st.pad_top + st.pad_bottom } else { -1.0 },
                                inner_h);
            }
            ach = eng.nodes[ach].next_sibling;
        }
        eng.has_line_baseline = prev_has_base_fr;
        eng.line_baseline_y = prev_base_y_fr;
    } else if st.display == DISPLAY_GRID || st.display == DISPLAY_INLINE_GRID {
        if !top_anchored {
            cur_y += margin_resolve(pending_m);
            margin_clear(pending_m);
            box_top = cur_y;
            top_anchored = true;
            if bg_idx >= 0 { eng.scene[bg_idx].y = box_top; }
        }
        layout_grid_container(eng, dense, st, inner_x, inner_w, cur_y, child_pre, child_clip);
    } else if is_svg_elem(eng, dense) {
        if !top_anchored {
            cur_y += margin_resolve(pending_m);
            margin_clear(pending_m);
            box_top = cur_y;
            top_anchored = true;
            if bg_idx >= 0 { eng.scene[bg_idx].y = box_top; }
        }
        var sic = InlineCursor {
            start_x: inner_x, x: inner_x, y: cur_y, max_x: inner_x + inner_w,
            line_h: used_line_height(st), line_start_idx: eng.scene.len,
            cb_x: cb_x, cb_y: cb_y, cb_w: cb_w, cb_h: cb_h, containing_h: inner_h,
            pct_w: inner_w, ..
        };
        layout_svg_inline(eng, dense, st, sic, cur_y, child_clip);
        flush_inline(eng, sic, cur_y);
    } else if is_select_elem(eng, dense) {
        // HTML §4.10.12: a select renders its selected option's text. Options
        // are display:none, so generic inline layout would paint nothing.
        if !top_anchored {
            cur_y += margin_resolve(pending_m);
            margin_clear(pending_m);
            box_top = cur_y;
            top_anchored = true;
            if bg_idx >= 0 { eng.scene[bg_idx].y = box_top; }
        }
        var ic = InlineCursor {
            owner: dense,
            x: inner_x,
            y: cur_y,
            start_x: inner_x,
            max_x: inner_x + inner_w,
            containing_h: inner_h,
            pct_w: inner_w,
            cb_x: if st.position != POS_STATIC { box_x + st.border_width } else { cb_x },
            cb_y: if st.position != POS_STATIC { box_top + st.border_width } else { cb_y },
            cb_w: if st.position != POS_STATIC { inner_w + st.pad_left + st.pad_right } else { cb_w },
            cb_h: if st.position == POS_STATIC { cb_h } else if inner_h >= 0.0 { inner_h + st.pad_top + st.pad_bottom } else { -1.0 },
            line_h: 0.0,
            line_ascent: 0.0,
            line_start_idx: eng.scene.len,
            line_item_start: eng.line_items.len,
            text_align: st.text_align,
            has_content: false,
            prev_was_space: true,
        };
        let opt = selected_option(eng, dense);
        if opt != NONE_U32 {
            var och = eng.nodes[opt].first_child;
            while och != NONE_U32 {
                if eng.nodes[och].kind == NODE_TEXT {
                    let norm = normalize_inline_text(eng, eng.nodes[och].text_off, eng.nodes[och].text_len, false);
                    if norm.val_len > 0 {
                        layout_inline_text(eng, norm.val_off, norm.val_len, st, ic, cur_y, false, dense, child_clip);
                    }
                }
                och = eng.nodes[och].next_sibling;
            }
        }
        flush_inline(eng, ic, cur_y);
    } else {
        var ic = InlineCursor {
            owner: dense,
            x: inner_x,
            y: cur_y,
            start_x: inner_x,
            max_x: inner_x + inner_w,
            pct_w: inner_w,
            clip_x: if eff_overflow_hide != 0 { box_x + st.border_width } else { inner_x },
            clip_w: if eff_overflow_hide != 0 { inner_w + st.pad_left + st.pad_right } else { -1.0 },
            containing_h: inner_h,
            cb_x: if st.position != POS_STATIC { box_x + st.border_width } else { cb_x },
            cb_y: if st.position != POS_STATIC { box_top + st.border_width } else { cb_y },
            cb_w: if st.position != POS_STATIC { inner_w + st.pad_left + st.pad_right } else { cb_w },
            cb_h: if st.position == POS_STATIC { cb_h } else if inner_h >= 0.0 { inner_h + st.pad_top + st.pad_bottom } else { -1.0 },
            line_h: 0.0,
            line_ascent: 0.0,
            line_start_idx: eng.scene.len,
            line_item_start: eng.line_items.len,
            text_align: st.text_align,
            has_content: false,
            prev_was_space: true,
            pending_indent: st.text_indent,
            in_pre: child_pre,
        };

        var child_li: u32 = 0;
        // CSS 2.1 §9.5.1: floats pack from either edge without advancing
        // normal flow. A clear or overflow drops below the deepest float.
        var float_fx: f32 = inner_x;
        var float_rx: f32 = inner_x + inner_w;
        var float_row_bottom: f32 = cur_y;
        var float_row_top: f32 = cur_y;
        var in_float_run = false;
        // Generated ::before content anchors the block's pending top margin,
        // exactly like the first real inline child would.
        if eng.nodes[dense].before_style != NONE_U32 {
            if !ic.has_content && (pending_m.pos != 0.0 || pending_m.neg != 0.0) {
                cur_y += margin_resolve(pending_m);
                margin_clear(pending_m);
                if !top_anchored {
                    box_top = cur_y;
                    top_anchored = true;
                    if bg_idx >= 0 { eng.scene[bg_idx].y = box_top; }
                }
            }
            ic.y = cur_y;
            emit_pseudo_content(eng, eng.nodes[dense].before_style, ic, cur_y, child_pre, dense, child_clip);
        }
        var ch = eng.nodes[dense].first_child;
        while ch != NONE_U32 {
            if is_out_of_flow(eng, ch) {
                let prev_has_base = eng.has_line_baseline;
                let prev_base_y = eng.line_baseline_y;
                let static_y = cur_y + (if ic.has_content { 0.0 } else { margin_resolve(pending_m) });
                let child_cb_x = if st.position != POS_STATIC { box_x + st.border_width } else { cb_x };
                let child_cb_y = if st.position != POS_STATIC {
                    (if top_anchored { box_top } else { static_y }) + st.border_width
                } else { cb_y };
                let child_cb_w = if st.position != POS_STATIC { inner_w + st.pad_left + st.pad_right } else { cb_w };
                let child_cb_h = if st.position == POS_STATIC { cb_h }
                                 else if inner_h >= 0.0 { inner_h + st.pad_top + st.pad_bottom } else { -1.0 };
                var dummy_y = static_y;
                var dummy_m = MarginState { .. };
                layout_block_ex(eng, ch, ic.x, inner_w, dummy_y, dummy_m, child_pre, 0, child_clip,
                                -1.0, -1.0, child_cb_x, child_cb_y, child_cb_w, child_cb_h, inner_h);
                eng.has_line_baseline = prev_has_base;
                eng.line_baseline_y = prev_base_y;
                if !ic.has_content { ic.line_start_idx = eng.scene.len; }
            } else if is_block_elem(eng, ch) && is_float_elem(eng, ch) {
                // Flushing advances cur_y, but consecutive floats still share
                // the original line top. Leave collapsed margins pending.
                if !in_float_run {
                    let flow_top = cur_y + margin_resolve(pending_m);
                    if flow_top > float_row_top {
                        float_row_top = flow_top;
                        if flow_top >= float_row_bottom {
                            float_fx = inner_x;
                            float_rx = inner_x + inner_w;
                        }
                    }
                    flush_inline(eng, ic, cur_y);
                    in_float_run = true;
                }
                let prev_has_base = eng.has_line_baseline;
                let prev_base_y = eng.line_baseline_y;
                var fst = eng.styles[eng.nodes[ch].style_idx];
                resolve_box_style(fst, inner_w, inner_h);
                let f_chrome = 2.0 * fst.border_width + fst.pad_left + fst.pad_right;
                var f_w = if fst.width >= 0.0 {
                    if fst.box_sizing == 1 { fst.width } else { fst.width + f_chrome }
                } else { measure_intrinsic_w(eng, ch) };
                if fst.min_width > 0.0 {
                    let mw = if fst.box_sizing == 1 { fst.min_width } else { fst.min_width + f_chrome };
                    if mw > f_w { f_w = mw; }
                }
                if fst.max_width >= 0.0 {
                    let mw = if fst.box_sizing == 1 { fst.max_width } else { fst.max_width + f_chrome };
                    if mw < f_w { f_w = mw; }
                }
                let f_outer = fst.margin_left + f_w + fst.margin_right;
                let need_clear = (fst.clear == 3) || (fst.clear == 1 && float_fx > inner_x) || (fst.clear == 2 && float_rx < inner_x + inner_w);
                let fits_row = (float_fx + f_outer) <= (float_rx + 0.5);
                if (float_fx > inner_x || float_rx < inner_x + inner_w) && (need_clear || !fits_row) {
                    float_fx = inner_x;
                    float_rx = inner_x + inner_w;
                    float_row_top = float_row_bottom;
                }
                let child_cb_x = if st.position != POS_STATIC { box_x + st.border_width } else { cb_x };
                let child_cb_y = if st.position != POS_STATIC { box_top + st.border_width } else { cb_y };
                let child_cb_w = if st.position != POS_STATIC { inner_w + st.pad_left + st.pad_right } else { cb_w };
                let child_cb_h = if st.position == POS_STATIC { cb_h }
                                 else if inner_h >= 0.0 { inner_h + st.pad_top + st.pad_bottom } else { -1.0 };
                var f_y = float_row_top;
                var f_m = MarginState { .. };
                let place_x = if fst.float == 2 { float_rx - f_outer } else { float_fx };
                layout_block_ex(eng, ch, place_x, inner_w, f_y, f_m, child_pre, 0, child_clip,
                                f_w, -1.0, child_cb_x, child_cb_y, child_cb_w, child_cb_h, inner_h);
                eng.has_line_baseline = prev_has_base;
                eng.line_baseline_y = prev_base_y;
                let f_bot = f_y + margin_resolve(f_m);
                if f_bot > float_row_bottom { float_row_bottom = f_bot; }
                if fst.float == 2 { float_rx -= f_outer; } else { float_fx += f_outer; }
                ic.y = cur_y;
                if cur_y < float_row_bottom {
                    ic.start_x = float_fx;
                    ic.x = float_fx;
                    ic.max_x = float_rx;
                } else {
                    ic.start_x = inner_x;
                    ic.x = inner_x;
                    ic.max_x = inner_x + inner_w;
                }
                ic.line_start_idx = eng.scene.len;
            } else if is_block_elem(eng, ch) {
                in_float_run = false;
                flush_inline(eng, ic, cur_y);
                ic.pending_indent = 0.0;
                if eng.styles[eng.nodes[ch].style_idx].clear != 0 && cur_y < float_row_bottom {
                    cur_y = float_row_bottom;
                    margin_clear(pending_m);
                    float_fx = inner_x;
                    float_rx = inner_x + inner_w;
                    ic.start_x = inner_x;
                    ic.x = inner_x;
                    ic.max_x = inner_x + inner_w;
                }
                var next_li: u32 = 0;
                if tag == TAG_OL && eng.nodes[ch].tag == TAG_LI {
                    child_li += 1;
                    next_li = child_li;
                }
                let before_scene = eng.scene.len;
                let before_y = cur_y;
                let child_cb_x = if st.position != POS_STATIC { box_x + st.border_width } else { cb_x };
                let child_cb_y = if st.position != POS_STATIC { box_top + st.border_width } else { cb_y };
                let child_cb_w = if st.position != POS_STATIC { inner_w + st.pad_left + st.pad_right } else { cb_w };
                let child_cb_h = if st.position == POS_STATIC { cb_h }
                                 else if inner_h >= 0.0 { inner_h + st.pad_top + st.pad_bottom } else { -1.0 };
                layout_block_ex(eng, ch, inner_x, inner_w, cur_y, pending_m, child_pre, next_li, child_clip,
                                -1.0, -1.0, child_cb_x, child_cb_y, child_cb_w, child_cb_h, inner_h);
                // If this first child flushed our collapsed top margin, sync box_top to where content started.
                if !top_anchored && (eng.scene.len > before_scene || cur_y != before_y) {
                    if eng.scene.len > before_scene {
                        box_top = eng.scene[before_scene].y;
                    } else {
                        box_top = cur_y;
                    }
                    top_anchored = true;
                    if bg_idx >= 0 { eng.scene[bg_idx].y = box_top; }
                }
                ic.y = cur_y;
                ic.x = inner_x;
                ic.line_start_idx = eng.scene.len;
            } else {
                // Skip whitespace-only text nodes when we have no active inline content
                // so formatting whitespace between block siblings never breaks margin collapsing.
                if !ic.has_content && !child_pre && eng.nodes[ch].kind == NODE_TEXT {
                    let s0 = eng.nodes[ch].text_off as i64;
                    let e0 = (eng.nodes[ch].text_off + eng.nodes[ch].text_len) as i64;
                    var only_ws = true;
                    for wi in s0..e0 {
                        if !is_space(eng.text_buf[wi]) { only_ws = false; break; }
                    }
                    if only_ws {
                        ch = eng.nodes[ch].next_sibling;
                        continue;
                    }
                }
                // Real inline content anchors any pending top margin before drawing.
                if !ic.has_content && (pending_m.pos != 0.0 || pending_m.neg != 0.0) {
                    cur_y += margin_resolve(pending_m);
                    margin_clear(pending_m);
                    if !top_anchored {
                        box_top = cur_y;
                        top_anchored = true;
                        if bg_idx >= 0 { eng.scene[bg_idx].y = box_top; }
                    }
                }
                ic.y = cur_y;
                let inline_start_y = cur_y;
                layout_inline_subtree(eng, ch, ic, cur_y, child_pre, child_clip);
                if ic.has_content || cur_y != inline_start_y {
                    in_float_run = false;
                }
            }
            ch = eng.nodes[ch].next_sibling;
        }
        emit_pseudo_content(eng, eng.nodes[dense].after_style, ic, cur_y, child_pre, dense, child_clip);
        flush_inline(eng, ic, cur_y);
        if tag == TAG_INPUT && eng.nodes[dense].first_child == NONE_U32 && !is_range_input(eng, dense) {
            let ta = find_attr(eng, dense, "type");
            let tval = eng.text_buf[(ta.val_off as i64)..((ta.val_off + ta.val_len) as i64)];
            let is_cb = ta.val_len > 0 && (ascii_ieq(tval, "checkbox") || ascii_ieq(tval, "radio") || ascii_ieq(tval, "password"));
            if !is_cb {
                let va = find_attr(eng, dense, "value");
                let pa = find_attr(eng, dense, "placeholder");
                let show_a = if va.val_len > 0 { va } else { pa };
                if show_a.val_len > 0 {
                    var tst = st;
                    if va.val_len == 0 { tst.color = argb(255, 100, 116, 139); }
                    let sl = eng.text_buf[(show_a.val_off as i64)..((show_a.val_off + show_a.val_len) as i64)];
                    let tw = measure_text(eng, sl, tst);
                    let th = tst.font_size * 1.2;
                    var text_y = cur_y;
                    if inner_h > th { text_y = cur_y + (inner_h - th) * 0.5; }
                    emit_text(eng, inner_x, text_y, tw, th, tst, show_a.val_off, show_a.val_len, dense, child_clip);
                    cur_y += th;
                }
            }
        }
        // CSS 2.1 §9.4/§10.6.8 (BFC-lite): a block containing floats must
        // enclose them, or later siblings overlap the floated rows.
        if float_row_bottom > cur_y { cur_y = float_row_bottom; }
    }

    // 4. Finalize box height (forced flex stretch, explicit CSS height, or content height) and bottom margin collapsing.
    let eff_h = if forced_h >= 0.0 { forced_h } else { st.height };
    if eff_h >= 0.0 {
        if !top_anchored {
            cur_y += margin_resolve(pending_m);
            margin_clear(pending_m);
            box_top = cur_y;
            top_anchored = true;
            if bg_idx >= 0 { eng.scene[bg_idx].y = box_top; }
        }
        let target_h = if forced_h >= 0.0 || st.box_sizing == 1 { eff_h } else { eff_h + bw_t + bw_b + st.pad_top + st.pad_bottom };
        margin_clear(pending_m);
        cur_y = box_top + target_h;
    } else if has_bot_sep {
        cur_y += margin_resolve(pending_m);
        margin_clear(pending_m);
        cur_y += st.pad_bottom + bw_b;
    }

    var box_h = if top_anchored { cur_y - box_top } else { 0.0 };
    if st.min_height > 0.0 && box_h < st.min_height {
        box_h = st.min_height;
        cur_y = box_top + box_h;
    }
    if st.max_height >= 0.0 && box_h > st.max_height {
        box_h = st.max_height;
        cur_y = box_top + box_h;
    }
    if bg_idx >= 0 {
        eng.scene[bg_idx].h = box_h;
    }
    if !uniform_b && box_w > 0.0 && box_h > 0.0 {
        if bw_t > 0.0 {
            let c = if (st.border_c_set & 1) != 0 { st.border_top_c } else if st.border_top_c != 0 { st.border_top_c } else { st.color };
            if (c >> 24) != 0 { let _ = emit_rect(eng, box_x, box_top, box_w, bw_t, c, 0, 0.0, 0.0, dense, clip); }
        }
        if bw_r > 0.0 {
            let c = if (st.border_c_set & 2) != 0 { st.border_right_c } else if st.border_right_c != 0 { st.border_right_c } else { st.color };
            if (c >> 24) != 0 { let _ = emit_rect(eng, box_x + box_w - bw_r, box_top, bw_r, box_h, c, 0, 0.0, 0.0, dense, clip); }
        }
        if bw_b > 0.0 {
            let c = if (st.border_c_set & 4) != 0 { st.border_bottom_c } else if st.border_bottom_c != 0 { st.border_bottom_c } else { st.color };
            if (c >> 24) != 0 { let _ = emit_rect(eng, box_x, box_top + box_h - bw_b, box_w, bw_b, c, 0, 0.0, 0.0, dense, clip); }
        }
        if bw_l > 0.0 {
            let c = if (st.border_c_set & 8) != 0 { st.border_left_c } else if st.border_left_c != 0 { st.border_left_c } else { st.color };
            if (c >> 24) != 0 { let _ = emit_rect(eng, box_x, box_top, bw_l, box_h, c, 0, 0.0, 0.0, dense, clip); }
        }
    }
    let final_clip = if eff_overflow_hide != 0 {
        let fc = overflow_clip_rect(clip, box_x, box_top, box_w, box_h, st);
        apply_final_clip(eng, children_scene_start, fc, dense);
        fc
    } else {
        clip
    };
    var own_inserted: i64 = 0;
    // Background image paints over the bg color rect but under content.
    if st.bg_img_len > 0 {
        let before = eng.scene.len;
        emit_background(eng, box_x, box_top, box_w, box_h, st, dense, final_clip);
        if eng.scene.len > before {
            let insert_at: i64 = if bg_idx >= 0 { bg_idx + 1 } else { children_scene_start };
            own_inserted += insert_scene_tail_at(eng, insert_at, before);
        }
    }
    // CSS UI §3: solid outline paints outside the border box behind background/content.
    let out_at = if bg_idx >= 0 { bg_idx } else { children_scene_start };
    own_inserted += insert_outline_rects(eng, out_at, box_x, box_top, box_w, box_h, st, dense, clip);
    // Retained border box for CSSOM reads (#252). A block-level range input
    // paints track/thumb here instead of value text (#253).
    record_box_rect(eng, dense, box_x, box_top, box_w, box_h);
    if tag == TAG_INPUT && is_range_input(eng, dense) {
        let track_y = box_top + box_h * 0.5;
        let track_t = if box_h * 0.22 < 2.0 { 2.0 } else { box_h * 0.22 };
        emit_range_track_thumb(eng, dense, box_x + bw_l + st.pad_left, track_y, box_w - horiz_chrome, track_t, clip);
    }
    // Apply CSS `position: relative` visual offset to all items emitted by this subtree.
    // Clip moves with the box for the same reason as alignment shifts above.
    if st.position == POS_RELATIVE {
        let dx = if st.pos_left > -1e8 { st.pos_left } else if st.pos_right > -1e8 { -st.pos_right } else { 0.0 };
        let dy = if st.pos_top > -1e8 { st.pos_top } else if st.pos_bottom > -1e8 { -st.pos_bottom } else { 0.0 };
        if dx != 0.0 || dy != 0.0 {
            for k in scene_start_for_rel..eng.scene.len {
                if under_fixed(eng, eng.scene[k].dom_slot, dense) { continue; } // fixed boxes ignore ancestor offsets
                eng.scene[k].x += dx;
                eng.scene[k].y += dy;
                if eng.scene[k].clip_w >= 0.0 { eng.scene[k].clip_x += dx; }
                if eng.scene[k].clip_h >= 0.0 { eng.scene[k].clip_y += dy; }
            }
            // Retained boxes in this subtree move with the painted items,
            // except fixed descendants which ignore ancestor offsets (#252).
            for bi in eng.box_rects.len {
                let bslot = eng.box_rects[bi].slot;
                if bslot < eng.slots.len && eng.slots[bslot].alive
                   && !under_fixed(eng, bslot, dense) {
                    var node = eng.slots[bslot].dense;
                    var hops: i32 = 0;
                    while node != NONE_U32 && (node as i64) < eng.nodes.len && hops < 128 {
                        if node == dense {
                            eng.box_rects[bi].x += dx;
                            eng.box_rects[bi].y += dy;
                            break;
                        }
                        node = eng.nodes[node].parent;
                        hops += 1;
                    }
                }
            }
            if eng.has_line_baseline { eng.line_baseline_y += dy; }
        }
    }
    finish_stacking_group(eng, scene_start_for_rel, children_scene_start + own_inserted, st);
    margin_add(pending_m, st.margin_bottom);
}

// Computes full document layout for `viewport_w` and writes directly into eng.scene [M:Y5].
fn layout_document(eng: Engine&, viewport_w: f32) -> u32 {
    eng.viewport_w = if viewport_w > 64.0 { viewport_w } else { 900.0 };
    eng.scene.clear();
    eng.scene_z.clear();
    eng.box_rects.clear();
    eng.inline_frames.clear();
    eng.frame_defs.clear();
    eng.frame_def_n.clear();
    eng.line_items.clear();
    eng.has_line_baseline = false;
    eng.line_baseline_y = 0.0;
    // Reclaim layout-generated text from the previous pass if no DOM/CSS
    // strings were appended since then (#28). A restyle in between is
    // handled earlier by reclaim_derived_text().
    let derived_tail = eng.derived_text_end > 0 && (eng.text_buf.len as u32) == eng.derived_text_end;
    if eng.layout_text_end > 0 && (eng.text_buf.len as u32) == eng.layout_text_end {
        eng.text_buf.resize(eng.layout_text_base as i64);
    }
    eng.layout_text_base = eng.text_buf.len as u32;
    // This pass's text extends the derived region only if it is the tail.
    if !derived_tail { eng.derived_text_base = eng.layout_text_base; }
    eng.content_height = 0.0;
    guard eng.doc_root != NONE_U32 else {
        eng.layout_text_end = eng.text_buf.len as u32;
        eng.derived_text_end = eng.layout_text_end;
        eng.scene_dirty = false;
        return 0;
    }

    var cur_y: f32 = 0.0;
    var pending_m = MarginState { .. };
    layout_block(eng, eng.doc_root, 0.0, eng.viewport_w, cur_y, pending_m, false, 0, ClipRect { .. });
    sort_scene_by_z(eng, 0, eng.scene.len);
    // Finalize retained inline fragments now that every post-layout shift
    // pass has moved the painted items (#inline-rects). Each pending
    // fragment holds the border box at flush time; its content extent on
    // that line is now at the items' final position, so translate the
    // fragment by the content delta and re-derive size from the final
    // extent plus the same insets. vertical-align:bottom items shift
    // their text items inside flush_inline (not via scene ranges), and
    // grow_line_ascent moves whole line items; both are item moves, so
    // reading final item positions covers them.
    var fbi = 0;
    while fbi < eng.box_rects.len {
        if eng.box_rects[fbi].line_pending {
            let fslot = eng.box_rects[fbi].slot;
            let ob .= eng.box_rects[fbi];
            var have = false;
            var lx0: f32 = 0.0;
            var ly0: f32 = 0.0;
            var lx1: f32 = 0.0;
            var ly1: f32 = 0.0;
            var fdense0: u32 = 4294967295;
            if fslot < eng.slots.len && eng.slots[fslot].alive { fdense0 = eng.slots[fslot].dense; }
            var fk = 0;
            while fk < eng.scene.len {
                let fit = eng.scene[fk];
                if fdense0 != 4294967295 && slot_in_subtree(eng, fit.dom_slot, fdense0) && fit.kind != SCENE_GROUP_BEGIN && fit.kind != SCENE_GROUP_END
                   && css_fabs(fit.y - ob.y) <= 0.5 && css_fabs((fit.y + fit.h) - (ob.y + ob.h)) <= 0.5 {
                    if !have {
                        lx0 = fit.x; ly0 = fit.y; lx1 = fit.x + fit.w; ly1 = fit.y + fit.h;
                        have = true;
                    } else {
                        if fit.x < lx0 { lx0 = fit.x; }
                        if fit.y < ly0 { ly0 = fit.y; }
                        if fit.x + fit.w > lx1 { lx1 = fit.x + fit.w; }
                        if fit.y + fit.h > ly1 { ly1 = fit.y + fit.h; }
                    }
                }
                fk += 1;
            }
            if have && fslot < eng.slots.len && eng.slots[fslot].alive {
                let fdense = eng.slots[fslot].dense;
                var fst = eng.styles[eng.nodes[fdense].style_idx];
                resolve_box_style(fst, ic_pct_basis(eng, fdense), -1.0);
                let ipl = fst.margin_left + fst.border_left_w + fst.pad_left;
                let ipr = fst.pad_right + fst.border_right_w + fst.margin_right;
                let ipt = fst.border_top_w + fst.pad_top;
                let ipb = fst.pad_bottom + fst.border_bottom_w;
                eng.box_rects[fbi].x = lx0 - ipl;
                eng.box_rects[fbi].y = ly0 - ipt;
                eng.box_rects[fbi].w = (lx1 - lx0) + ipl + ipr;
                eng.box_rects[fbi].h = (ly1 - ly0) + ipt + ipb;
            }
            eng.box_rects[fbi].line_pending = false;
        }
        fbi += 1;
    }
    eng.scene_z.clear();
    eng.line_items.clear();
    eng.has_line_baseline = false;
    eng.line_baseline_y = 0.0;
    eng.layout_text_end = eng.text_buf.len as u32;
    eng.derived_text_end = eng.layout_text_end;
    eng.content_height = cur_y;
    eng.scene_dirty = false;
    eng.scene.len as u32
}

// Hit-tests `(x, y)` against Scene IR in reverse paint order and returns the value
// of attribute `name` on the hit element or its nearest ancestor that has it, or "".
// Used by hosts to read declarative chrome commands (data-hokka-cmd) [M:HOKKA_UI].
fn hit_test_attr(eng: Engine&, x: f32, y: f32, name: const u8[:]) -> const u8[:] {
    var i = eng.scene.len - 1;
    while i >= 0 {
        let it .= eng.scene[i];
        let in_clip = it.clip_w < 0.0 ||
                      (it.clip_w > 0.0 && it.clip_h > 0.0 &&
                       x >= it.clip_x && x < it.clip_x + it.clip_w &&
                       y >= it.clip_y && y < it.clip_y + it.clip_h);
        if in_clip && x >= it.x && x <= it.x + it.w && y >= it.y && y <= it.y + it.h
                && it.dom_slot < eng.slots.len && eng.slots[it.dom_slot].alive {
            // The topmost hit decides: walk its ancestors, then stop.
            var cur = eng.slots[it.dom_slot].dense;
            var hops: i32 = 0;
            while cur != NONE_U32 && cur < eng.nodes.len && hops < 128 {
                if eng.nodes[cur].kind == NODE_ELEMENT {
                    let a = find_attr(eng, cur, name);
                    if a.val_len > 0 {
                        return eng.text_buf[(a.val_off as i64)..((a.val_off + a.val_len) as i64)];
                    }
                }
                cur = eng.nodes[cur].parent;
                hops += 1;
            }
            return "";
        }
        i -= 1;
    }
    return "";
}

// Hit-tests `(x, y)` against Scene IR in reverse paint order, returning the enclosing
// `<a href="...">` value slice if the hit node is inside a link [M:0.5.2§10d] [M:M2].
fn hit_test_href(eng: Engine&, x: f32, y: f32) -> const u8[:] {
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
                while cur != NONE_U32 && cur < eng.nodes.len && hops < 128 {
                    if eng.nodes[cur].kind == NODE_ELEMENT && eng.nodes[cur].tag == TAG_A {
                        let ha = find_attr(eng, cur, "href");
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
