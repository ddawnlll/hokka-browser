// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 The Anser Contributors

// ComputedStyle, ExternalStyleSheet, StyleTree, UA default CSS, and inheritance.

import std;
import base.limits;
import engine.css.values;

struct ComputedStyle {
    display:                       CssDisplay        = CssDisplay.Inline,
    visibility:                    CssVisibility     = CssVisibility.Visible,
    opacity:                       f32               = 1.0,
    position:                      CssPosition       = CssPosition.Static,
    z_index:                       i32               = 0,
    z_index_auto:                  bool              = true,
    box_sizing:                    CssBoxSizing      = CssBoxSizing.ContentBox,
    overflow_x:                    CssOverflow       = CssOverflow.Visible,
    overflow_y:                    CssOverflow       = CssOverflow.Visible,
    float_val:                     CssFloat          = CssFloat.None,
    clear_val:                     CssClear          = CssClear.None,
    width:                         CssLength         = CssLength { kind: LengthKind.Auto },
    height:                        CssLength         = CssLength { kind: LengthKind.Auto },
    min_width:                     CssLength         = CssLength { kind: LengthKind.Auto },
    min_height:                    CssLength         = CssLength { kind: LengthKind.Auto },
    max_width:                     CssLength         = CssLength { kind: LengthKind.None },
    max_height:                    CssLength         = CssLength { kind: LengthKind.None },
    aspect_ratio:                  f32               = 0.0,
    margin_top:                    CssLength         = CssLength { kind: LengthKind.Px, val: 0.0 },
    margin_right:                  CssLength         = CssLength { kind: LengthKind.Px, val: 0.0 },
    margin_bottom:                 CssLength         = CssLength { kind: LengthKind.Px, val: 0.0 },
    margin_left:                   CssLength         = CssLength { kind: LengthKind.Px, val: 0.0 },
    padding_top:                   CssLength         = CssLength { kind: LengthKind.Px, val: 0.0 },
    padding_right:                 CssLength         = CssLength { kind: LengthKind.Px, val: 0.0 },
    padding_bottom:                CssLength         = CssLength { kind: LengthKind.Px, val: 0.0 },
    padding_left:                  CssLength         = CssLength { kind: LengthKind.Px, val: 0.0 },
    top:                           CssLength         = CssLength { kind: LengthKind.Auto },
    right:                         CssLength         = CssLength { kind: LengthKind.Auto },
    bottom:                        CssLength         = CssLength { kind: LengthKind.Auto },
    left:                          CssLength         = CssLength { kind: LengthKind.Auto },
    border_top_width_px:           f32               = 0.0,
    border_right_width_px:         f32               = 0.0,
    border_bottom_width_px:        f32               = 0.0,
    border_left_width_px:          f32               = 0.0,
    border_top_style:              CssBorderStyle    = CssBorderStyle.None,
    border_right_style:            CssBorderStyle    = CssBorderStyle.None,
    border_bottom_style:           CssBorderStyle    = CssBorderStyle.None,
    border_left_style:             CssBorderStyle    = CssBorderStyle.None,
    border_top_color:              CssColor          = CssColor { kind: ColorKind.CurrentColor },
    border_right_color:            CssColor          = CssColor { kind: ColorKind.CurrentColor },
    border_bottom_color:           CssColor          = CssColor { kind: ColorKind.CurrentColor },
    border_left_color:             CssColor          = CssColor { kind: ColorKind.CurrentColor },
    border_top_left_radius_px:     f32               = 0.0,
    border_top_right_radius_px:    f32               = 0.0,
    border_bottom_right_radius_px: f32               = 0.0,
    border_bottom_left_radius_px:  f32               = 0.0,
    border_radius_pct_mask:        u8                = 0,
    outline_width_px:              f32               = 0.0,
    outline_style:                 CssBorderStyle    = CssBorderStyle.None,
    outline_color:                 CssColor          = CssColor { kind: ColorKind.CurrentColor },
    flex_direction:                CssFlexDir        = CssFlexDir.Row,
    flex_wrap:                     CssFlexWrap       = CssFlexWrap.Nowrap,
    flex_grow:                     f32               = 0.0,
    flex_shrink:                   f32               = 1.0,
    flex_basis:                    CssLength         = CssLength { kind: LengthKind.Auto },
    justify_content:               CssJustify        = CssJustify.Normal,
    justify_items:                 CssJustify        = CssJustify.Normal,
    justify_self:                  CssJustify        = CssJustify.Normal,
    align_items:                   CssAlign          = CssAlign.Normal,
    align_self:                    CssAlign          = CssAlign.Auto,
    align_content:                 CssAlign          = CssAlign.Normal,
    order:                         i32               = 0,
    row_gap:                       CssLength         = CssLength { kind: LengthKind.Px, val: 0.0 },
    column_gap:                    CssLength         = CssLength { kind: LengthKind.Px, val: 0.0 },
    grid_col_start:                i32               = 0,
    grid_col_end:                  i32               = 0,
    grid_col_span:                 u16               = 0,
    grid_row_start:                i32               = 0,
    grid_row_end:                  i32               = 0,
    grid_row_span:                 u16               = 0,
    grid_cols_start:               u32               = 0,
    grid_cols_len:                 u16               = 0,
    grid_cols_auto_repeat:         CssGridAutoRepeat = CssGridAutoRepeat.None,
    grid_rows_start:               u32               = 0,
    grid_rows_len:                 u16               = 0,
    grid_auto_rows_start:          u32               = 0,
    grid_auto_rows_len:            u16               = 0,
    grid_auto_cols_start:          u32               = 0,
    grid_auto_cols_len:            u16               = 0,
    grid_areas_start:              u32               = 0,
    grid_areas_len:                u16               = 0,
    grid_area_hash:                u32               = 0,
    grid_auto_flow:                CssGridAutoFlow   = CssGridAutoFlow.Row,
    color_scheme:                  CssColorScheme    = CssColorScheme.Normal,
    container_type:                CssContainerType  = CssContainerType.Normal,
    container_name_hash:           u32               = 0,
    border_collapse:               bool              = false,
    border_spacing_px:             f32               = 0.0,
    color:                         CssColor          = CssColor { kind: ColorKind.Rgba, rgba: 0x000000FF },
    svg_fill_kind:                 CssSvgPaintKind   = CssSvgPaintKind.Unset,
    svg_fill:                      CssColor          = CssColor { kind: ColorKind.CurrentColor },
    svg_stroke_kind:               CssSvgPaintKind   = CssSvgPaintKind.Unset,
    svg_stroke:                    CssColor          = CssColor { kind: ColorKind.CurrentColor },
    background_color:              CssColor          = CssColor { kind: ColorKind.Transparent, rgba: 0 },
    bg_gradient_idx:               u32               = GRAD_NONE,
    bg_url_start:                  u32               = 0,
    bg_url_len:                    u32               = 0,
    bg_size:                       CssBgSize         = CssBgSize.Auto,
    bg_size_w:                     CssLength         = CssLength { kind: LengthKind.Auto },
    bg_size_h:                     CssLength         = CssLength { kind: LengthKind.Auto },
    bg_repeat:                     CssBgRepeat       = CssBgRepeat.Repeat,
    bg_pos_x_pct:                  f32               = 0.0,
    bg_pos_y_pct:                  f32               = 0.0,
    has_mask_image:                bool              = false,
    mask_url_start:                u32               = 0,
    mask_url_len:                  u32               = 0,
    has_content:                   bool              = false,
    content_is_url:                bool              = false,
    content_start:                 u32               = 0,
    content_len:                   u32               = 0,
    clip_zero:                     bool              = false,
    object_fit:                    CssObjectFit      = CssObjectFit.Fill,
    obj_pos_x_pct:                 f32               = 0.5,
    obj_pos_y_pct:                 f32               = 0.5,
    transform_tx_px:               f32               = 0.0,
    transform_ty_px:               f32               = 0.0,
    transform_tx_pct:              f32               = 0.0,
    transform_ty_pct:              f32               = 0.0,
    transform_rotate_deg:          f32               = 0.0,
    transform_scale_zero:          bool              = false,
    has_box_shadow:                bool              = false,
    box_shadow_x_px:               f32               = 0.0,
    box_shadow_y_px:               f32               = 0.0,
    box_shadow_blur_px:            f32               = 0.0,
    box_shadow_spread_px:          f32               = 0.0,
    box_shadow_color:              CssColor          = CssColor { kind: ColorKind.Transparent, rgba: 0 },
    has_inset_shadow:              bool              = false,
    inset_shadow_x_px:             f32               = 0.0,
    inset_shadow_y_px:             f32               = 0.0,
    inset_shadow_blur_px:          f32               = 0.0,
    inset_shadow_spread_px:        f32               = 0.0,
    inset_shadow_color:            CssColor          = CssColor { kind: ColorKind.Transparent, rgba: 0 },
    list_style_type:               CssListStyleType  = CssListStyleType.Disc,
    font_size_px:                  f32               = 16.0,
    font_weight:                   u16               = 400,
    font_style:                    CssFontStyle      = CssFontStyle.Normal,
    font_monospace:                bool              = false,
    font_serif:                    bool              = false,
    font_family_hash:              u32               = 0,
    line_height:                   f32               = 1.2,
    line_height_is_px:             bool              = false,
    direction:                     CssDirection      = CssDirection.Ltr,
    text_align:                    CssTextAlign      = CssTextAlign.Start,
    vertical_align:                CssVerticalAlign  = CssVerticalAlign.Baseline,
    text_decoration:               u8                = TEXT_DECO_NONE,
    text_overflow:                 CssTextOverflow   = CssTextOverflow.Clip,
    text_transform:                CssTextTransform  = CssTextTransform.None,
    white_space:                   CssWhiteSpace     = CssWhiteSpace.Normal,
    word_break:                    CssWordBreak      = CssWordBreak.Normal,
    overflow_wrap:                 CssOverflowWrap   = CssOverflowWrap.Normal,
    line_clamp:                    u16               = 0,
    letter_spacing_px:             f32               = 0.0,
    cursor:                        CssCursor         = CssCursor.Auto,
    pointer_events:                CssPointerEvents  = CssPointerEvents.Auto,
}

struct ExternalStyleSheet {
    css_start:      u32  = 0,
    css_len:        u32  = 0,
    media_start:    u32  = 0,
    media_len:      u32  = 0,
    layer_start:    u32  = 0,
    layer_len:      u32  = 0,
    has_layer:      bool = false,
    source_order:   u32  = 0,
    base_url_start: u32  = 0,
    base_url_len:   u32  = 0,
}

struct GridAreaDef {
    name_hash: u32 = 0,
    name_offset: u32 = 0, // Relative to the template, for exact name matching.
    name_length: u32 = 0,
    row_start: u16 = 0,
    row_span:  u16 = 1,
    col_start: u16 = 0,
    col_span:  u16 = 1,
}

root struct StyleTree {
    nodes:           ComputedStyle[>..]   = [],
    calc_nodes:      CalcNode[>..]        = [],
    grid_tracks:     CssLength[>..]       = [],
    grid_areas:      GridAreaDef[>..]     = [],
    gradients:       CssGradient[>..]     = [],
    bg_url_buf:      u8[>..]              = [],
    pseudo_text_buf: u8[>..]              = [],
    before_style:    u32[>..]             = [],
    after_style:     u32[>..]             = [],
    custom_props:    CustomPropEntry[>..] = [],
    custom_buf:      u8[>..]              = [],
    font_faces:      CssFontFace[>..]     = [],
    has_hover_rules: bool                 = false,
    hover_universal: bool                 = false,
    hover_bits:      u64[16]              = [0; 16],
}

fn style_font_face_url(styles: const StyleTree&, ff: CssFontFace) -> const u8[:] {
    guard ff.url_len > 0 else { return ""; }
    let s: i64 = ff.url_start;
    let e = s + ff.url_len;
    guard s >= 0 && s <= e && e <= styles.bg_url_buf.len else { return ""; }
    return styles.bg_url_buf[s..e];
}

fn style_font_face_base_url(styles: const StyleTree&, ff: CssFontFace) -> const u8[:] {
    guard ff.base_url_len > 0 else { return ""; }
    let s: i64 = ff.base_url_start;
    let e = s + ff.base_url_len;
    guard s >= 0 && s <= e && e <= styles.bg_url_buf.len else { return ""; }
    return styles.bg_url_buf[s..e];
}

fn style_bg_url_slice(styles: const StyleTree&, st: const ComputedStyle&) -> const u8[:] {
    guard st.bg_url_len > 0 else { return ""; }
    let s: i64 = st.bg_url_start;
    let e = s + st.bg_url_len;
    guard s >= 0 && s <= e && e <= styles.bg_url_buf.len else { return ""; }
    return styles.bg_url_buf[s..e];
}

fn style_mask_url_slice(styles: const StyleTree&, st: const ComputedStyle&) -> const u8[:] {
    guard st.mask_url_len > 0 else { return ""; }
    let s: i64 = st.mask_url_start;
    let e = s + st.mask_url_len;
    guard s >= 0 && s <= e && e <= styles.bg_url_buf.len else { return ""; }
    return styles.bg_url_buf[s..e];
}

fn style_content_url_slice(styles: const StyleTree&, st: const ComputedStyle&) -> const u8[:] {
    guard st.content_is_url && st.content_len > 0 else { return ""; }
    let s: i64 = st.content_start;
    let e = s + st.content_len;
    guard s >= 0 && s <= e && e <= styles.pseudo_text_buf.len else { return ""; }
    return styles.pseudo_text_buf[s..e];
}

fn style_pseudo_text_slice(styles: const StyleTree&, st: const ComputedStyle&) -> const u8[:] {
    guard !st.content_is_url && st.content_len > 0 else { return ""; }
    let s: i64 = st.content_start;
    let e = s + st.content_len;
    guard s >= 0 && s <= e && e <= styles.pseudo_text_buf.len else { return ""; }
    return styles.pseudo_text_buf[s..e];
}

fn ua_default_css() -> const u8[:] {
    return "head, title, meta, link, style, script, template, [hidden], option, optgroup, datalist { display: none; } input[type=\"hidden\"] { display: none !important; } details:not([open]) > :not(summary) { display: none; } dialog:not([open]) { display: none; } html, body, div, p, h1, h2, h3, h4, h5, h6, ul, ol, main, nav, header, footer, aside, article, section, form, fieldset, details, blockquote, pre, figure, figcaption, dl, dt, dd, hr, address, search, dialog, center { display: block; } summary { display: list-item; list-style-type: none; } body { margin: 8px; } p, blockquote, figure, pre, dl, ul, ol { margin-top: 1em; margin-bottom: 1em; } ul ul, ol ul, ul ol, ol ol { margin-top: 0; margin-bottom: 0; } ul, ol { padding-left: 40px; } ul { list-style-type: disc; } ul ul { list-style-type: circle; } ul ul ul { list-style-type: square; } ol { list-style-type: decimal; } dd { margin-left: 40px; } blockquote { margin-left: 40px; margin-right: 40px; } center { text-align: center; } center > table { margin-left: auto; margin-right: auto; } button, input, select, textarea { display: inline-block; box-sizing: border-box; font-size: 13.333px; color: #000000; } button { padding: 1px 6px; } input { padding: 1px 2px; } input, textarea, select { border: 1px solid #747775; border-radius: 4px; background-color: #ffffff; } input[type=\"checkbox\"], input[type=\"radio\"] { padding: 0; border: 0; border-radius: 0; background-color: transparent; } table { display: table; text-align: start; } thead { display: table-header-group; } tbody { display: table-row-group; } tfoot { display: table-footer-group; } tr { display: table-row; } td, th { display: table-cell; } thead, tbody, tfoot, tr, td, th { vertical-align: middle; } caption { display: table-caption; } li { display: list-item; } h1 { font-size: 2em; font-weight: 700; margin-top: 0.67em; margin-bottom: 0.67em; } h2 { font-size: 1.5em; font-weight: 700; margin-top: 0.83em; margin-bottom: 0.83em; } h3 { font-size: 1.17em; font-weight: 700; margin-top: 1em; margin-bottom: 1em; } h4 { font-size: 1em; font-weight: 700; margin-top: 1.33em; margin-bottom: 1.33em; } h5 { font-size: 0.83em; font-weight: 700; margin-top: 1.67em; margin-bottom: 1.67em; } h6 { font-size: 0.67em; font-weight: 700; margin-top: 2.33em; margin-bottom: 2.33em; } b, strong, th { font-weight: 700; } i, em, cite, dfn, var, address { font-style: italic; } a { text-decoration: underline; } a:any-link { color: #0000ee; } pre { white-space: pre; } pre, code, kbd, samp, tt { font-family: monospace; }";
}

fn inherit_style_from_parent(parent: const ComputedStyle&) -> ComputedStyle {
    return ComputedStyle {
        visibility:        parent.visibility,
        border_collapse:   parent.border_collapse,
        border_spacing_px: parent.border_spacing_px,
        color_scheme:      parent.color_scheme,
        color:             parent.color,
        svg_fill_kind:     parent.svg_fill_kind,
        svg_fill:          parent.svg_fill,
        svg_stroke_kind:   parent.svg_stroke_kind,
        svg_stroke:        parent.svg_stroke,
        list_style_type:   parent.list_style_type,
        font_size_px:      parent.font_size_px,
        font_weight:       parent.font_weight,
        font_style:        parent.font_style,
        font_monospace:    parent.font_monospace,
        font_serif:        parent.font_serif,
        font_family_hash:  parent.font_family_hash,
        line_height:       parent.line_height,
        line_height_is_px: parent.line_height_is_px,
        direction:         parent.direction,
        text_align:        parent.text_align,
        text_transform:    parent.text_transform,
        white_space:       parent.white_space,
        word_break:        parent.word_break,
        overflow_wrap:     parent.overflow_wrap,
        letter_spacing_px: parent.letter_spacing_px,
        cursor:            parent.cursor,
        pointer_events:    parent.pointer_events,
    };
}

// Copies only the 22 CSS inherited scalar fields (~70 bytes) directly from `nodes[p_id]`
// into default-initialized `nodes[cur]` without copying the ~800-byte `ComputedStyle`.
fn inherit_style_nodes_at(nodes: ComputedStyle[:], p_id: u32, cur: u32) {
    guard p_id < nodes.len && cur < nodes.len else { return; }
    nodes[cur].visibility = nodes[p_id].visibility;
    nodes[cur].border_collapse = nodes[p_id].border_collapse;
    nodes[cur].border_spacing_px = nodes[p_id].border_spacing_px;
    nodes[cur].color_scheme = nodes[p_id].color_scheme;
    nodes[cur].color = nodes[p_id].color;
    nodes[cur].svg_fill_kind = nodes[p_id].svg_fill_kind;
    nodes[cur].svg_fill = nodes[p_id].svg_fill;
    nodes[cur].svg_stroke_kind = nodes[p_id].svg_stroke_kind;
    nodes[cur].svg_stroke = nodes[p_id].svg_stroke;
    nodes[cur].list_style_type = nodes[p_id].list_style_type;
    nodes[cur].font_size_px = nodes[p_id].font_size_px;
    nodes[cur].font_weight = nodes[p_id].font_weight;
    nodes[cur].font_style = nodes[p_id].font_style;
    nodes[cur].font_monospace = nodes[p_id].font_monospace;
    nodes[cur].font_serif = nodes[p_id].font_serif;
    nodes[cur].font_family_hash = nodes[p_id].font_family_hash;
    nodes[cur].line_height = nodes[p_id].line_height;
    nodes[cur].line_height_is_px = nodes[p_id].line_height_is_px;
    nodes[cur].direction = nodes[p_id].direction;
    nodes[cur].text_align = nodes[p_id].text_align;
    nodes[cur].text_transform = nodes[p_id].text_transform;
    nodes[cur].white_space = nodes[p_id].white_space;
    nodes[cur].word_break = nodes[p_id].word_break;
    nodes[cur].overflow_wrap = nodes[p_id].overflow_wrap;
    nodes[cur].letter_spacing_px = nodes[p_id].letter_spacing_px;
    nodes[cur].cursor = nodes[p_id].cursor;
    nodes[cur].pointer_events = nodes[p_id].pointer_events;
}

fn init_style_tree(styles: StyleTree&, node_count: i64) {
    if styles.calc_nodes.len > 0 { styles.calc_nodes.clear(); }
    if styles.grid_tracks.len > 0 { styles.grid_tracks.clear(); }
    if styles.grid_areas.len > 0 { styles.grid_areas.clear(); }
    if styles.gradients.len > 0 { styles.gradients.clear(); }
    if styles.bg_url_buf.len > 0 { styles.bg_url_buf.clear(); }
    if styles.pseudo_text_buf.len > 0 { styles.pseudo_text_buf.clear(); }
    if styles.custom_props.len > 0 { styles.custom_props.clear(); }
    if styles.custom_buf.len > 0 { styles.custom_buf.clear(); }
    if styles.font_faces.len > 0 { styles.font_faces.clear(); }
    styles.has_hover_rules = false;
    styles.hover_universal = false;
    for i in 16 { styles.hover_bits[i] = 0; }
    while styles.nodes.len > node_count { styles.nodes.pop(); }
    while styles.before_style.len > node_count { styles.before_style.pop(); }
    while styles.after_style.len > node_count { styles.after_style.pop(); }
    let def_st = ComputedStyle { .. };
    while styles.nodes.len < node_count { styles.nodes.push(def_st); }
    while styles.before_style.len < node_count { styles.before_style.push(NODE_NONE); }
    while styles.after_style.len < node_count { styles.after_style.push(NODE_NONE); }
}
