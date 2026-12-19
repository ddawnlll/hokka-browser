// ============================================================================
// core/types.goose — Contiguous data structures for Hokka's engine core
// ============================================================================
//
// WHY
//   Hokka stores DOM nodes, generational handles, styles, CSS rules, Scene IR
//   items, Semantic IR records, and event dispatch state in flat contiguous
//   arrays inside one `root struct Engine` per document, never in scattered
//   heap objects.
//
// WHAT
//   Defines all core structs, constants, and the fixed document engines
//   (`eng_page`, `eng_chrome`) plus `doc_cur`, the one exports act on. Each
//   Engine field lives on its own growable Goose data stack (#206).
//
// WHERE
//   core/hokka.goose ──imports──▶ core/types.goose   (this file)
//   core/hokka.goose exports ──select──▶ eng_page | eng_chrome by doc_cur
//   core/dom.goose, dispatch.goose, html.goose, css.goose, layout.goose,
//   semantic.goose ──read/write──▶ eng.* (an `eng: Engine&` parameter)
//
// INVARIANTS
//   - All cross-structure references use u32 indices or (slot_id, gen) handles,
//     never stored references into growable arrays.
//   - NONE_U32 (0xFFFFFFFF) is the sentinel for "no node / no index".
//   - Every array in `eng` can be cleared and reclaimed via `os::trim_memory()`.
//   - Documents never share storage: no index from one Engine is valid in
//     another, so a page cannot name a chrome node [M:I9].
//
// MONOGRAPH   [M:I1] [M:I6] [M:I9] [M:Y5] [M:HANDLE] [M:EXPORT_CONTRACT]
// ============================================================================

import std;
import os;
import limits;
import tags;
import atoms;

const NONE_U32: u32 = 4294967295;
const MAX_TREE_DEPTH: u32 = 256; // Cap recursive DOM/layout/semantic depth against stack overflow [M:0.5.2§12.1].

// Node kinds in the Indexed DOM [M:I6].
const NODE_DOCUMENT: u8 = 0;
const NODE_ELEMENT:  u8 = 1;
const NODE_TEXT:     u8 = 2;
const NODE_COMMENT:  u8 = 3;
const NODE_DOCTYPE:  u8 = 4;
const NODE_FRAGMENT: u8 = 5;
const NODE_PI:       u8 = 6;

// Known HTML tag IDs (interned small u16 constants for fast dispatch).
const TAG_UNKNOWN:    u16 = 0;
const TAG_HTML:       u16 = 1;
const TAG_HEAD:       u16 = 2;
const TAG_TITLE:      u16 = 3;
const TAG_META:       u16 = 4;
const TAG_LINK:       u16 = 5;
const TAG_STYLE:      u16 = 6;
const TAG_SCRIPT:     u16 = 7;
const TAG_BODY:       u16 = 8;
const TAG_DIV:        u16 = 9;
const TAG_SPAN:       u16 = 10;
const TAG_P:          u16 = 11;
const TAG_H1:         u16 = 12;
const TAG_H2:         u16 = 13;
const TAG_H3:         u16 = 14;
const TAG_H4:         u16 = 15;
const TAG_H5:         u16 = 16;
const TAG_H6:         u16 = 17;
const TAG_A:          u16 = 18;
const TAG_UL:         u16 = 19;
const TAG_OL:         u16 = 20;
const TAG_LI:         u16 = 21;
const TAG_PRE:        u16 = 22;
const TAG_CODE:       u16 = 23;
const TAG_BLOCKQUOTE: u16 = 24;
const TAG_HEADER:     u16 = 25;
const TAG_MAIN:       u16 = 26;
const TAG_FOOTER:     u16 = 27;
const TAG_NAV:        u16 = 28;
const TAG_SECTION:    u16 = 29;
const TAG_ARTICLE:    u16 = 30;
const TAG_STRONG:     u16 = 31;
const TAG_EM:         u16 = 32;
const TAG_BR:         u16 = 33;
const TAG_HR:         u16 = 34;
const TAG_IMG:        u16 = 35;
const TAG_BUTTON:     u16 = 36;
const TAG_INPUT:      u16 = 37;
const TAG_TABLE:      u16 = 38;
const TAG_TR:         u16 = 39;
const TAG_TD:         u16 = 40;
const TAG_TH:         u16 = 41;
const TAG_DL:         u16 = 42;
const TAG_DT:         u16 = 43;
const TAG_DD:         u16 = 44;
const TAG_FORM:       u16 = 45;
const TAG_TEXTAREA:   u16 = 46;

// CSS display values.
const DISPLAY_BLOCK:        u8 = 0;
const DISPLAY_INLINE:       u8 = 1;
const DISPLAY_NONE:         u8 = 2;
const DISPLAY_FLEX:         u8 = 3;
const DISPLAY_INLINE_BLOCK: u8 = 4;
const DISPLAY_CONTENTS:     u8 = 5;
const DISPLAY_INLINE_FLEX:  u8 = 6;
const DISPLAY_GRID:         u8 = 7;
const DISPLAY_INLINE_GRID:  u8 = 8;

const POS_STATIC:   u8 = 0;
const POS_RELATIVE: u8 = 1;
const POS_ABSOLUTE: u8 = 2;
const POS_FIXED:    u8 = 3;

// Scene IR primitive kinds [M:0.5.2§10b].
const SCENE_RECT:        u8 = 1;
const SCENE_TEXT:        u8 = 2;
const SCENE_IMAGE:       u8 = 3;
const SCENE_GROUP_BEGIN: u8 = 4;
const SCENE_GROUP_END:   u8 = 5;
// Internal range-control track/thumb (#253). Layout emits these as Scene IR;
// every painter (PPM, scene_painter, damage) shares one mapping: kind 6 draws
// a horizontal track line, kind 7 draws the thumb filled rect. They carry the
// owning input's dom_slot so hit-testing and damage keep working.
const SCENE_RANGE_TRACK: u8 = 6;
const SCENE_RANGE_THUMB: u8 = 7;

// Border-box geometry retained by layout for CSSOM reads (#252).
// Layout records one entry per generated box, keyed by DOM slot, so
// getBoundingClientRect can answer for attached boxes that paint no
// Scene IR (empty elements, transparent backgrounds). Entries are
// transient: cleared at the start of every layout_document pass.
struct BoxRect {
    slot:         u32  = 0,
    x:            f32  = 0.0,
    y:            f32  = 0.0,
    w:            f32  = 0.0,
    h:            f32  = 0.0,
    // True for inline fragments materialized at flush_inline_frame and not
    // yet finalized: finalize reads their final scene positions, so every
    // post-layout shift pass (baseline, text-align, flex/grid align)
    // applies to them automatically instead of needing a shift twin.
    line_pending: bool = false,
}

// One open generic-inline element during layout (#inline-rects): the
// traversal records the frame at entry, in-flow children lay out into the
// shared line cursor, and at exit the frame is flushed into pending
// per-line BoxRect fragments. Absolutely positioned descendants of a
// positioned inline box are deferred (packed in Engine.frame_defs) so
// they lay out against its final padding box (CSS 2.1 \u00a79.3.1) once
// the last fragment is known. Clip is stored scalar because ClipRect is
// layout-local and types.goose must compile standalone (#97 tests).
struct InlineFrame {
    dense:      u32  = 0,
    slot:       u32  = 0,
    pad_l:      f32  = 0.0,
    pad_r:      f32  = 0.0,
    pad_t:      f32  = 0.0,
    pad_b:      f32  = 0.0,
    start_x:    f32  = 0.0,
    start_y:    f32  = 0.0,
    in_pre:     bool = false,
    positioned: u8   = 0,
    rel_dx:     f32  = 0.0,
    rel_dy:     f32  = 0.0,
    clip_x:     f32  = 0.0,
    clip_y:     f32  = 0.0,
    clip_w:     f32  = -1.0,
    clip_h:     f32  = -1.0,
}

// Semantic roles adapted from Anser a11y/roles.goose [M:0.5.2§10d].
enum A11yRole {
    Engine,
    Heading,
    Navigation,
    Main,
    Banner,
    ContentInfo,
    Complementary,
    Region,
    Article,
    Form,
    Link,
    Button,
    Textbox,
    Searchbox,
    Checkbox,
    Radio,
    Combobox,
    Listbox,
    Option,
    MenuItem,
    Tab,
    Switch,
    Slider,
    Spinbutton,
    Summary,
    Img,
    List,
    ListItem,
    Table,
    Row,
    Cell,
    ColumnHeader,
    Paragraph,
    Blockquote,
    Dialog,
    Group,
    Generic,
    Text,
    Code,
}

// Semantic IR flag bits.
const SEM_FLAG_FOCUSABLE: u8 = 1;
const SEM_FLAG_HIDDEN:    u8 = 2;

// Trampoline step intents returned by hokka_step [M:Y8] [M:TRAMPOLINE].
const ACT_IDLE:       u32 = 0;
const ACT_RUN_SCRIPT: u32 = 1;
const ACT_MICROTASKS: u32 = 2;
const ACT_DISPATCH:   u32 = 3;
const ACT_SUBMIT_GPU: u32 = 4;
const ACT_WAIT_OS:    u32 = 5;

// Event dispatch phases (WHATWG DOM) [M:DISPATCH_SM].
const PHASE_CAPTURE: u8 = 1;
const PHASE_TARGET:  u8 = 2;
const PHASE_BUBBLE:  u8 = 3;

// Contiguous DOM node record [M:I6] [M:0.5.2§5].
struct Node {
    parent:       u32 = 4294967295,
    first_child:  u32 = 4294967295,
    last_child:   u32 = 4294967295,
    next_sibling: u32 = 4294967295,
    prev_sibling: u32 = 4294967295,
    slot_id:      u32 = 0,
    style_idx:    u32 = 0,
    text_off:     u32 = 0,
    text_len:     u32 = 0,
    attr_start:   u32 = 0,
    attr_count:   u32 = 0,
    tag:          u16 = 0,
    kind:         u8  = 0,
    flags:        u8  = 0,
    ns:           Namespace = Namespace.Html,
    html_tag:     HtmlTag = HtmlTag.Unknown,
    tag_atom:     u32 = 4294967295,
    template_contents: u32 = 4294967295,
    before_style: u32 = 4294967295,
    after_style:  u32 = 4294967295,
    doctype_idx:  u32 = 4294967295,
}

// Node flag bits.
const NODE_FLAG_DEAD:     u8 = 1;
const NODE_FLAG_DETACHED: u8 = 2;

// Stable generational handle slot [M:HANDLE] [M:0.5.2§5].
struct Slot {
    gen:   u32  = 1,
    dense: u32  = 4294967295,
    alive: bool = false,
}

// Element attribute stored as offsets into eng.text_buf [M:I6].
struct Attr {
    name_off:  u32 = 0,
    name_len:  u32 = 0,
    val_off:   u32 = 0,
    val_len:   u32 = 0,
    ns:        AttrNamespace = AttrNamespace.None,
    name_atom: u32 = 4294967295,
}

// DOCTYPE metadata for NODE_DOCTYPE nodes (#99).
struct DoctypeData {
    name_start: u32 = 0,
    name_len:   u32 = 0,
    pub_start:  u32 = 0,
    pub_len:    u32 = 0,
    sys_start:  u32 = 0,
    sys_len:    u32 = 0,
}

const OVERFLOW_VISIBLE: u8 = 0;
const OVERFLOW_HIDDEN:  u8 = 1;
const OVERFLOW_CLIP:    u8 = 2;
const OVERFLOW_SCROLL:  u8 = 3;
const OVERFLOW_AUTO:    u8 = 4;

// Shared computed style record [M:I6] [M:0.5.2§5].
struct Style {
    display:       u8  = 0,
    font_weight:   u16 = 400,
    is_italic:     u8  = 0,
    is_monospace:  u8  = 0,
    text_align:    u8  = 0, // 0=left, 1=center, 2=right
    font_size:     f32 = 16.0,
    line_height:   f32 = 1.2,
    color:         u32 = 4278190080, // 0xFF000000 (CSS initial black)
    bg_color:      u32 = 0,          // 0x00000000 (transparent)
    border_color:  u32 = 0,
    border_width:  f32 = 0.0,
    border_top_w:    f32 = 0.0,
    border_right_w:  f32 = 0.0,
    border_bottom_w: f32 = 0.0,
    border_left_w:   f32 = 0.0,
    border_top_c:    u32 = 0,
    border_right_c:  u32 = 0,
    border_bottom_c: u32 = 0,
    border_left_c:   u32 = 0,
    border_c_set:    u8  = 0,    // bitmask: 1=top, 2=right, 4=bottom, 8=left explicitly set
    border_radius: f32 = 0.0,
    margin_top:    f32 = 0.0,
    margin_right:  f32 = 0.0,
    margin_bottom: f32 = 0.0,
    margin_left:   f32 = 0.0,
    pad_top:       f32 = 0.0,
    pad_right:     f32 = 0.0,
    pad_bottom:    f32 = 0.0,
    pad_left:      f32 = 0.0,
    width:         f32 = -1.0, // < 0 means auto
    height:        f32 = -1.0, // < 0 means auto
    max_width:     f32 = -1.0, // < 0 means none
    box_sizing:    u8  = 0,    // 0=content-box (CSS default), 1=border-box
    overflow_x:    u8  = 0,    // OVERFLOW_* (CSS Overflow Level 3)
    overflow_y:    u8  = 0,    // OVERFLOW_* (CSS Overflow Level 3)
    overflow_hide: u8  = 0,    // 1 if either axis clips (hidden/clip/scroll/auto)
    flex_dir:        u8  = 0,    // 0=row, 1=column
    flex_wrap:       u8  = 0,    // 0=nowrap, 1=wrap, 2=wrap-reverse
    justify:         u8  = 0,    // 0=flex-start, 1=center, 2=space-between, 3=flex-end, 4=space-around
    align_items:     u8  = 0,    // 0=stretch, 1=flex-start, 2=center, 3=flex-end
    justify_items:   u8  = 0,    // 0=stretch, 1=start, 2=center, 3=end
    gap:             f32 = 0.0,  // column-gap
    row_gap:         f32 = 0.0,  // row-gap
    flex_grow:       f32 = 0.0,
    flex_shrink:     f32 = 1.0,
    flex_basis:      f32 = -1.0, // < 0 means auto
    flex_order:      i32 = 0,    // CSS Flexbox order (sorted before layout)
    outline_width:   f32 = 0.0,  // CSS outline drawn outside the border box
    outline_color:   u32 = 0,
    outline_style:   u8  = 0,    // 0=none/hidden, 1=solid/visible
    font_family_off: u32 = 0,
    font_family_len: u32 = 0,
    list_none:       u8  = 0,    // 1=list-style:none (inherited)
    vis_hidden:      u8  = 0,    // 1=visibility:hidden / clipped (in-flow box, paint suppressed)
    color_scheme:    u8  = 0,    // 0=normal/light, 1=dark, 2=light dark (inherited)
    text_deco:       u8  = 0,    // 0=none, 1=underline, 2=line-through
    contain_paint:   u8  = 0,    // 1=contain: paint/layout/content/strict (blocks body bg propagation)
    position:        u8  = 0,    // 0=static, 1=relative, 2=absolute, 3=fixed
    line_height_px:  u8  = 0,    // 0=multiplier, 1=pixels, 2=em before cascade ends
    content_off:     u32 = 0,
    content_len:     u32 = 0,
    has_content:     u8  = 0,    // 0=none/normal, 1=string
    bg_current:      u8  = 0,    // 1=background-color: currentcolor, resolve at use time
    outline_current: u8  = 0,    // 1=outline-color: currentcolor
    border_current:  u8  = 0,    // bitmask of sides set to currentcolor
    white_space:     u8  = 0,    // 0=normal, 1=nowrap, 2=pre
    align_self:      u8  = 0,    // 0=auto, 1=stretch, 2=flex-start, 3=center, 4=flex-end
    grid_cols_off:   u32 = 0,
    grid_cols_len:   u32 = 0,
    grid_rows_off:   u32 = 0,
    grid_rows_len:   u32 = 0,
    grid_areas_off:  u32 = 0,
    grid_areas_len:  u32 = 0,
    grid_name_off:   u32 = 0,
    grid_name_len:   u32 = 0,
    grid_col_start:  i16 = 0,    // 1-based line, 0=auto, -1=named area
    grid_col_span:   i16 = 1,
    grid_row_start:  i16 = 0,
    grid_row_span:   i16 = 1,
    grid_auto_flow:  u8  = 0,    // 0=row, 1=column
    pos_top:         f32 = -1e9, // -1e9 means auto
    pos_left:        f32 = -1e9,
    pos_right:       f32 = -1e9,
    pos_bottom:      f32 = -1e9,
    z_index:         i32 = 0,
    min_width:       f32 = 0.0,
    min_height:      f32 = 0.0,
    max_height:      f32 = -1.0, // < 0 means none
    box_units:       u32 = 0,    // percentage and auto-margin bits for the numeric fields
    // Minimal background-image (CSS Backgrounds 3 §3): url() slice in text_buf
    // plus position/size/repeat for sprite sheets. Not inherited.
    bg_img_off:      u32 = 0,
    bg_img_len:      u32 = 0,
    bg_pos_x:        f32 = 0.0,
    bg_pos_y:        f32 = 0.0,
    bg_size_w:       f32 = -1.0, // < 0 means auto (natural size)
    bg_size_h:       f32 = -1.0,
    bg_size_pct:     u8  = 0,    // 1 when background-size used % (of element box)
    bg_repeat:       u8  = 1,    // x-axis: 0=no-repeat, 1=repeat (CSS Backgrounds §3.5)
    bg_repeat_y:     u8  = 1,    // y-axis repeat (repeat-x/repeat-y split it)
    vertical_align:  u8  = 0,    // 0=baseline, 1=middle, 2=top, 3=bottom
    float:           u8  = 0,    // 0=none, 1=left, 2=right (left-only layout)
    clear:           u8  = 0,    // 0=none, 1=left, 2=right, 3=both
    opacity:         f32 = 1.0,  // CSS opacity (1 = fully opaque)
    text_indent:     f32 = 0.0,  // CSS Text §4.1 first-line indent (inherited)
    // Custom properties (CSS Variables §2): --name / value slices in text_buf.
    // Resolved from the :root/html rule at compute time; not inherited here.
    // Stored as parallel off/len pairs via css_vars (see Engine).
}

// Box lengths keep their percentage unit until the containing box is known.
const LEN_WIDTH:      u32 = 1 << 0;
const LEN_HEIGHT:     u32 = 1 << 1;
const LEN_MIN_WIDTH:  u32 = 1 << 2;
const LEN_MIN_HEIGHT: u32 = 1 << 3;
const LEN_MAX_WIDTH:  u32 = 1 << 4;
const LEN_MAX_HEIGHT: u32 = 1 << 5;
const LEN_TOP:        u32 = 1 << 6;
const LEN_RIGHT:      u32 = 1 << 7;
const LEN_BOTTOM:     u32 = 1 << 8;
const LEN_LEFT:       u32 = 1 << 9;
const LEN_MARGIN_T:   u32 = 1 << 10;
const LEN_MARGIN_R:   u32 = 1 << 11;
const LEN_MARGIN_B:   u32 = 1 << 12;
const LEN_MARGIN_L:   u32 = 1 << 13;
const LEN_PAD_T:      u32 = 1 << 14;
const LEN_PAD_R:      u32 = 1 << 15;
const LEN_PAD_B:      u32 = 1 << 16;
const LEN_PAD_L:      u32 = 1 << 17;
const LEN_AUTO_R:     u32 = 1 << 18;
const LEN_AUTO_L:     u32 = 1 << 19;
const LEN_TEXT_INDENT: u32 = 1 << 20;
const LEN_AUTO_T:     u32 = 1 << 21;
const LEN_AUTO_B:     u32 = 1 << 22;

// Parsed CSS selector + declaration range into eng.css_buf.
struct CssRule {
    sel_off:     u32 = 0,
    sel_len:     u32 = 0,
    decl_off:    u32 = 0,
    decl_len:    u32 = 0,
    spec:        u32 = 0,
    order:       u32 = 0,
    layer_order: u32 = 4294967295, // 0xFFFFFFFF = unlayered
    pseudo:      u8  = 0,          // 0=none, 1=::before, 2=::after
}

// Persistent Scene IR record written directly by layout [M:Y5] [M:I9] [M:0.5.2§10b].
struct SceneItem {
    kind:         u8  = 0,
    is_monospace: u8  = 0,
    is_italic:    u8  = 0,
    text_deco:    u8  = 0, // 0=none, 1=underline, 2=line-through
    font_weight:  u16 = 400,
    pad1:         u16 = 0,
    x:            f32 = 0.0,
    y:            f32 = 0.0,
    w:            f32 = 0.0,
    h:            f32 = 0.0,
    color:        u32 = 0,
    border_color: u32 = 0,
    border_width: f32 = 0.0,
    radius:       f32 = 0.0,
    font_size:    f32 = 16.0,
    text_off:     u32 = 0,
    text_len:     u32 = 0,
    dom_slot:     u32 = 0,
    dom_gen:      u32 = 0,
    clip_x:       f32 = 0.0,
    clip_y:       f32 = 0.0,
    clip_w:          f32 = -1.0, // < 0 means unclipped
    clip_h:          f32 = -1.0,
    img_id:          u32 = 0,
    font_family_off: u32 = 0,
    font_family_len: u32 = 0,
    // Source rect of a sprite cell inside the decoded image (CSS
    // Backgrounds §3). w/h <= 0 means the whole image. The renderer
    // draws only this sub-rect scaled into (x,y,w,h).
    src_x:           f32 = 0.0,
    src_y:           f32 = 0.0,
    src_w:           f32 = -1.0,
    src_h:           f32 = -1.0,
    opacity:         f32 = 1.0,
}

// On-demand Semantic IR record [M:0.5.2§10d].
struct SemanticNode {
    role:          A11yRole = A11yRole.Generic,
    level:         u8  = 0, // 1..6 for headings
    flags:         u8  = 0,
    dom_slot:      u32 = 0,
    parent:        u32 = 4294967295,
    name_off:      u32 = 0,
    name_len:      u32 = 0,
    href_off:      u32 = 0,
    href_len:      u32 = 0,
}

// Document metadata extracted during parsing [M:0.5.2§10d].
struct DocMeta {
    title_off:     u32 = 0,
    title_len:     u32 = 0,
    lang_off:      u32 = 0,
    lang_len:      u32 = 0,
    desc_off:      u32 = 0,
    desc_len:      u32 = 0,
    canonical_off: u32 = 0,
    canonical_len: u32 = 0,
    robots_off:    u32 = 0,
    robots_len:    u32 = 0,
}

// Event listener registered on a DOM slot [M:DISPATCH_SM] [M:Y8].
struct Listener {
    id:       u32  = 0,
    slot_id:  u32  = 0,
    kind:     u32  = 0,
    capture:  bool = false,
    once:     bool = false,
    removed:  bool = false,
}

// Resumable event dispatch frame stored on an explicit stack [M:DISPATCH_SM].
struct DispatchFrame {
    frame_id:   u32  = 0,
    kind:       u32  = 0,
    target:     u32  = 0,
    path_start: u32  = 0,
    path_len:   u32  = 0,
    path_idx:   u32  = 0,
    phase:      u8   = 1,
    lis_cursor: u32  = 0,
    lis_limit:  u32  = 0,
    stopped:    bool = false,
    canceled:   bool = false,
}

// Image metadata entry discovered during HTML parsing and populated by host decoder [M:M1c].
// dom_dense == NONE_U32 marks a CSS background-image resource (no <img> owner);
// its src_off/src_len index Engine.bg_url_buf, not text_buf, because the style
// copy of the URL is reclaimed on every restyle. Layout resolves it by matching
// src bytes against Style.bg_img_* (image_src_bytes()).
struct ImageMeta {
    dom_dense: u32 = 4294967295,
    src_off:   u32 = 0,
    src_len:   u32 = 0,
    img_id:    u32 = 0,
    nat_w:     u32 = 0,
    nat_h:     u32 = 0,
    dec_w:     u32 = 0,
    dec_h:     u32 = 0,
    failed:    u8  = 0,
}

// Transient atomic-box alignment record for the active line box (CSS 2.1 §10.8.1).
struct LineBoxItem {
    scene_start: i64 = 0,
    scene_end:   i64 = 0,
    valign:      u8  = 0,
    height:      f32 = 0.0,
}

// Tab lifecycle record tracked in Hokka's central resource ledger [M:HOKKA_LEDGER].
struct TabRecord {
    id:        u32 = 0,
    state:     u8  = 0,
    reason:    u8  = 0,
    pad1:      u16 = 0,
    gpu_bytes: u64 = 0,
}

// Monotonic per-stage timings inside the Goose core (microseconds) [M:0.5.2§10b].
struct StageTimings {
    html_parse_us:  f64 = 0.0,
    css_compute_us: f64 = 0.0,
    layout_us:      f64 = 0.0,
}

// One highlighted selection rectangle in document pixels (returned by value to hosts).
struct SelRect {
    x: f32 = 0.0,
    y: f32 = 0.0,
    w: f32 = 0.0,
    h: f32 = 0.0,
}

// Global engine root struct: every dynamic field owns its own Goose data stack [M:EXPORT_CONTRACT].
root struct Engine {
    nodes:          Node[>..]          = [],
    slots:          Slot[>..]          = [],
    free_slots:     u32[>..]           = [],
    text_buf:       u8[>..]            = [],
    layout_text_base: u32              = 0,
    layout_text_end:  u32              = 0,
    // text_buf[derived_text_base..derived_text_end] is text the last style and
    // layout pass derived (CSS values, collapsed whitespace, list markers);
    // end 0 = none. reclaim_derived_text() drops it before the next restyle.
    derived_text_base: u32             = 0,
    derived_text_end:  u32             = 0,
    attrs:          Attr[>..]          = [],
    styles:         Style[>..]         = [],
    css_buf:        u8[>..]            = [],
    grid_text:      u8[>..]            = [], // Track lists and area names; lifetime of styles.
    css_rules:      CssRule[>..]       = [],
    css_layers:     Attr[>..]          = [],
    ext_css:        Attr[>..]          = [],
    font_faces:     Attr[>..]          = [],
    images:         ImageMeta[>..]     = [],
    bg_url_buf:     u8[>..]            = [], // CSS background image URLs (images with dom_dense = NONE_U32); outlives restyles
    // CSS custom-property table (--name -> value slices in text_buf),
    // scoped per node via [css_var_start[n] .. css_var_end[n]) so var(--x)
    // inherits and cascades per element [CSS Variables §2].
    css_var_names:  Attr[>..]          = [],
    css_var_vals:   Attr[>..]          = [],
    css_var_start:  u32[>..]           = [],
    css_var_end:    u32[>..]           = [],
    // Scratch buffer for var() substitution results. Separate from out_buf
    // so the compiler can prove substitution does not invalidate `val`.
    var_sub_buf:    u8[>..]            = [],
    scripts:        Attr[>..]          = [],
    script_flags:   u8[>..]            = [],
    scene:          SceneItem[>..]     = [],
    scene_z:        i32[>..]           = [], // transient stacking-context z-index during layout
    // Transient border boxes from the latest layout pass, keyed by DOM slot
    // (#252). Cleared at the start of layout_document; read by the CSSOM
    // rect query so attached boxes need not paint to have geometry.
    box_rects:      BoxRect[>..]       = [],
    inline_frames:  InlineFrame[>..]  = [], // transient open generic-inline frames (#inline-rects), cleared per layout pass
    frame_defs:     u32[>..]          = [], // packed deferred abs dense ids per open frame (#inline-rects)
    frame_def_n:    u32[>..]          = [], // deferred count per open frame, parallel to inline_frames
    line_items:     LineBoxItem[>..]   = [], // transient atomic line-box items for CSS 2.1 §10.8.1
    has_line_baseline: bool            = false, // true when an in-flow line box has flushed in scope
    line_baseline_y:   f32             = 0.0,   // absolute Y of last in-flow line box baseline
    semantic:       SemanticNode[>..]  = [],
    sem_text:       u8[>..]            = [],
    out_buf:        u8[>..]            = [],
    listeners:      Listener[>..]      = [],
    dispatch_path:  u32[>..]           = [],
    frames:         DispatchFrame[>..] = [],
    stress_buf:     u8[>..]            = [],
    tabs:           TabRecord[>..]     = [],
    budget_bytes:   u64                = 1073741824, // 1 GiB Hokka contract [M:0.5.2§6.3]
    doc_meta:       DocMeta            = DocMeta { .. },
    doc_root:       u32                = 4294967295,
    content_height: f32                = 0.0,
    canvas_bg:      u32                = 4294967295, // 0xFFFFFFFF opaque white CSS canvas default
    canvas_bg_node: u32                = 4294967295, // node whose background propagated to canvas
    preferred_dark: u8                 = 0,          // host dark hint for color-scheme: light dark
    // Pointer state owned by core/pointer.goose: the element under the pointer,
    // whether any :hover selector has been evaluated, and the text selection.
    hover_dense:      u32              = 4294967295,
    hover_rules:      bool             = false,
    sel_active:       bool             = false,
    sel_anchor_item:  u32              = 4294967295,
    sel_anchor_off:   u32              = 0,
    sel_focus_item:   u32              = 4294967295,
    sel_focus_off:    u32              = 0,
    sel_rects:        SelRect[>..]     = [],
    // Focus: dense index of the focused element (any focusable) or NONE_U32.
    // form.goose owns it; shells only forward keys [M:Y8] (#255/#256).
    focus_dense:     u32              = 4294967295,
    focus_from_keyboard: bool         = false,
    focus_caret:     u32              = 4294967295,
    viewport_w:     f32                = 900.0,
    root_font_size: f32                = 16.0,
    viewport_h:     f32                = 700.0,
    scene_dirty:    bool               = true,
    style_dirty:    bool               = true,
    semantic_dirty: bool               = true,
    semantic_epoch: u64                = 0,
    next_lis_id:    u32                = 1,
    next_frame_id:  u32                = 1,
    orphan_frames:  u32                = 0,
    default_runs:   u32                = 0,
    pending_intent: u32                = 0,
    pending_arg:    u64                = 0,
    timings:        StageTimings       = StageTimings { .. },
    tree_depth:     u32                = 0,
    doc_charset:    u8[>..]            = [],
    doc_encoding:   i32                = 0x1b, // sniffed WHATWG encoding id (UTF-8 default) [M:0.5.2§10d]
    decoded_html:   u8[>..]            = [],
    js_enabled:     u8                 = 0,
    atom_bytes:     u8[>..]            = [],
    atom_spans:     StrSpan[>..]       = [],
    atom_buckets:   u32[>..]           = [],
    base_atom_bytes: i64               = 0,
    doctypes:       DoctypeData[>..]   = [],
    quirks:         QuirksMode         = QuirksMode.NoQuirks,
    scripting:      ScriptingMode      = ScriptingMode.Disabled,
    limits:         SandboxLimits      = SandboxLimits { .. },
    doc_tag:        u32                = 0, // handle tag: 0 page, DOC_CHROME_TAG chrome (#206)
}

// Document engines [M:I1]. Each fixed document owns a whole Engine, so documents
// never share node arrays and closing one returns all of its pages (#206).
// Exports act on the engine `doc_cur` selects; internal code gets it as `eng`.
const DOC_PAGE: u32 = 0;
const DOC_CHROME: u32 = 1;
const DOC_COUNT: u32 = 2;
const DOC_CHROME_TAG: u32 = 2147483648; // top bit of a handle's generation field
var eng_page: Engine = Engine { .. };
var eng_chrome: Engine = Engine { .. };
var doc_cur: u32 = 0;
