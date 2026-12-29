// ============================================================================
// src/engine/layout/box_helpers.goose - Box geometry helpers extracted from layout
// ============================================================================
//
// WHY
//   engine.goose mixed margin collapsing, box-length resolution and cursor
//   state with the main layout walk (#283 E2). These helpers are pure value
//   logic over Style/MarginState with no Scene IR writes, so they live in
//   their own module without changing behavior or paint order.
//
// WHAT
//   MarginState + CSS 2.1 collapsing helpers, InlineCursor state,
//   percentage box-length resolution (resolve_box_length/resolve_box_style),
//   and definite content-height resolution. Moved verbatim from engine.goose.
//
// WHERE
//   engine/layout/engine.goose --imports--> this file
//   reads Style fields from engine.document.types; writes nothing to eng.
//
// INVARIANTS
//   - Pure value logic: no Scene IR writes, no extern calls.
//   - Scene IR emission stays in engine.goose (single authoritative writer).
//
// MONOGRAPH   [M:Y5] [M:I9] [M:0.5.2§10b]
// ============================================================================

import engine.document.types;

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

