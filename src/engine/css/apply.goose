// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 The Anser Contributors

// CSS property application (`apply_wide_keyword` and `apply_css_prop`).

import std;
import base.character_encoding.utf8;
import base.limits;
import engine.document.types;
import engine.css.tokenizer;
import engine.css.values;
import engine.css.color;
import engine.css.length;
import engine.css.keywords;
import engine.css.style_types;
import engine.css.shorthands;

fn css_radius_length_valid(l: CssLength) -> bool {
    guard l.kind == LengthKind.Px || l.kind == LengthKind.Percent else { return false; }
    let raw = if l.kind == LengthKind.Percent { l.pct } else { l.val };
    return raw >= 0.0;
}

fn css_apply_radius_corner(dst: ComputedStyle&, corner: u8, l: CssLength) -> bool {
    guard css_radius_length_valid(l) else { return false; }
    let val = if l.kind == LengthKind.Percent { l.pct } else { l.val };
    let bit: u8 = (1 as! u8) << corner;
    if l.kind == LengthKind.Percent {
        dst.border_radius_pct_mask |= bit;
    } else {
        dst.border_radius_pct_mask &= (0xFF ^ bit);
    }
    if corner == 0 {
        dst.border_top_left_radius_px = val;
    } else if corner == 1 {
        dst.border_top_right_radius_px = val;
    } else if corner == 2 {
        dst.border_bottom_right_radius_px = val;
    } else {
        dst.border_bottom_left_radius_px = val;
    }
    return true;
}

fn apply_wide_from_sources(
    dst:  ComputedStyle&,
    src:  const ComputedStyle&,
    inh:  const ComputedStyle&,
    prop: CssProp,
) {
    match prop {
        Display => { dst.display = src.display; },
        Visibility => { dst.visibility = inh.visibility; },
        Opacity => { dst.opacity = src.opacity; },
        Position => { dst.position = src.position; },
        ZIndex => {
            dst.z_index = src.z_index;
            dst.z_index_auto = src.z_index_auto;
        },
        BoxSizing => { dst.box_sizing = src.box_sizing; },
        Overflow => {
            dst.overflow_x = src.overflow_x;
            dst.overflow_y = src.overflow_y;
        },
        OverflowX => { dst.overflow_x = src.overflow_x; },
        OverflowY => { dst.overflow_y = src.overflow_y; },
        Float => { dst.float_val = src.float_val; },
        Clear => { dst.clear_val = src.clear_val; },
        Width => { dst.width = src.width; },
        Height => { dst.height = src.height; },
        MinWidth => { dst.min_width = src.min_width; },
        MinHeight => { dst.min_height = src.min_height; },
        MaxWidth => { dst.max_width = src.max_width; },
        MaxHeight => { dst.max_height = src.max_height; },
        Top => { dst.top = src.top; },
        Right => { dst.right = src.right; },
        Bottom => { dst.bottom = src.bottom; },
        Left => { dst.left = src.left; },
        Inset => {
            dst.top = src.top;
            dst.right = src.right;
            dst.bottom = src.bottom;
            dst.left = src.left;
        },
        InsetInline => {
            dst.left = src.left;
            dst.right = src.right;
        },
        InsetBlock => {
            dst.top = src.top;
            dst.bottom = src.bottom;
        },
        Margin => {
            dst.margin_top = src.margin_top;
            dst.margin_right = src.margin_right;
            dst.margin_bottom = src.margin_bottom;
            dst.margin_left = src.margin_left;
        },
        MarginInline => {
            dst.margin_left = src.margin_left;
            dst.margin_right = src.margin_right;
        },
        MarginBlock => {
            dst.margin_top = src.margin_top;
            dst.margin_bottom = src.margin_bottom;
        },
        MarginTop => { dst.margin_top = src.margin_top; },
        MarginRight => { dst.margin_right = src.margin_right; },
        MarginBottom => { dst.margin_bottom = src.margin_bottom; },
        MarginLeft => { dst.margin_left = src.margin_left; },
        Padding => {
            dst.padding_top = src.padding_top;
            dst.padding_right = src.padding_right;
            dst.padding_bottom = src.padding_bottom;
            dst.padding_left = src.padding_left;
        },
        PaddingInline => {
            dst.padding_left = src.padding_left;
            dst.padding_right = src.padding_right;
        },
        PaddingBlock => {
            dst.padding_top = src.padding_top;
            dst.padding_bottom = src.padding_bottom;
        },
        PaddingTop => { dst.padding_top = src.padding_top; },
        PaddingRight => { dst.padding_right = src.padding_right; },
        PaddingBottom => { dst.padding_bottom = src.padding_bottom; },
        PaddingLeft => { dst.padding_left = src.padding_left; },
        Border => {
            dst.border_top_width_px = src.border_top_width_px;
            dst.border_right_width_px = src.border_right_width_px;
            dst.border_bottom_width_px = src.border_bottom_width_px;
            dst.border_left_width_px = src.border_left_width_px;
            dst.border_top_style = src.border_top_style;
            dst.border_right_style = src.border_right_style;
            dst.border_bottom_style = src.border_bottom_style;
            dst.border_left_style = src.border_left_style;
            dst.border_top_color = src.border_top_color;
            dst.border_right_color = src.border_right_color;
            dst.border_bottom_color = src.border_bottom_color;
            dst.border_left_color = src.border_left_color;
        },
        BorderTop => {
            dst.border_top_width_px = src.border_top_width_px;
            dst.border_top_style = src.border_top_style;
            dst.border_top_color = src.border_top_color;
        },
        BorderRight => {
            dst.border_right_width_px = src.border_right_width_px;
            dst.border_right_style = src.border_right_style;
            dst.border_right_color = src.border_right_color;
        },
        BorderBottom => {
            dst.border_bottom_width_px = src.border_bottom_width_px;
            dst.border_bottom_style = src.border_bottom_style;
            dst.border_bottom_color = src.border_bottom_color;
        },
        BorderLeft => {
            dst.border_left_width_px = src.border_left_width_px;
            dst.border_left_style = src.border_left_style;
            dst.border_left_color = src.border_left_color;
        },
        BorderWidth => {
            dst.border_top_width_px = src.border_top_width_px;
            dst.border_right_width_px = src.border_right_width_px;
            dst.border_bottom_width_px = src.border_bottom_width_px;
            dst.border_left_width_px = src.border_left_width_px;
        },
        BorderTopWidth => { dst.border_top_width_px = src.border_top_width_px; },
        BorderRightWidth => { dst.border_right_width_px = src.border_right_width_px; },
        BorderBottomWidth => { dst.border_bottom_width_px = src.border_bottom_width_px; },
        BorderLeftWidth => { dst.border_left_width_px = src.border_left_width_px; },
        BorderStyle => {
            dst.border_top_style = src.border_top_style;
            dst.border_right_style = src.border_right_style;
            dst.border_bottom_style = src.border_bottom_style;
            dst.border_left_style = src.border_left_style;
        },
        BorderTopStyle => { dst.border_top_style = src.border_top_style; },
        BorderRightStyle => { dst.border_right_style = src.border_right_style; },
        BorderBottomStyle => { dst.border_bottom_style = src.border_bottom_style; },
        BorderLeftStyle => { dst.border_left_style = src.border_left_style; },
        BorderColor => {
            dst.border_top_color = src.border_top_color;
            dst.border_right_color = src.border_right_color;
            dst.border_bottom_color = src.border_bottom_color;
            dst.border_left_color = src.border_left_color;
        },
        BorderTopColor => { dst.border_top_color = src.border_top_color; },
        BorderRightColor => { dst.border_right_color = src.border_right_color; },
        BorderBottomColor => { dst.border_bottom_color = src.border_bottom_color; },
        BorderLeftColor => { dst.border_left_color = src.border_left_color; },
        BorderRadius => {
            dst.border_top_left_radius_px = src.border_top_left_radius_px;
            dst.border_top_right_radius_px = src.border_top_right_radius_px;
            dst.border_bottom_right_radius_px = src.border_bottom_right_radius_px;
            dst.border_bottom_left_radius_px = src.border_bottom_left_radius_px;
            dst.border_radius_pct_mask = src.border_radius_pct_mask;
        },
        BorderTopLeftRadius => {
            dst.border_top_left_radius_px = src.border_top_left_radius_px;
            dst.border_radius_pct_mask = (dst.border_radius_pct_mask & 0xFE) | (src.border_radius_pct_mask & 0x01);
        },
        BorderTopRightRadius => {
            dst.border_top_right_radius_px = src.border_top_right_radius_px;
            dst.border_radius_pct_mask = (dst.border_radius_pct_mask & 0xFD) | (src.border_radius_pct_mask & 0x02);
        },
        BorderBottomRightRadius => {
            dst.border_bottom_right_radius_px = src.border_bottom_right_radius_px;
            dst.border_radius_pct_mask = (dst.border_radius_pct_mask & 0xFB) | (src.border_radius_pct_mask & 0x04);
        },
        BorderBottomLeftRadius => {
            dst.border_bottom_left_radius_px = src.border_bottom_left_radius_px;
            dst.border_radius_pct_mask = (dst.border_radius_pct_mask & 0xF7) | (src.border_radius_pct_mask & 0x08);
        },
        Outline => {
            dst.outline_width_px = src.outline_width_px;
            dst.outline_style = src.outline_style;
            dst.outline_color = src.outline_color;
        },
        OutlineWidth => { dst.outline_width_px = src.outline_width_px; },
        OutlineStyle => { dst.outline_style = src.outline_style; },
        OutlineColor => { dst.outline_color = src.outline_color; },
        FlexDirection => { dst.flex_direction = src.flex_direction; },
        FlexWrap => { dst.flex_wrap = src.flex_wrap; },
        FlexFlow => {
            dst.flex_direction = src.flex_direction;
            dst.flex_wrap = src.flex_wrap;
        },
        FlexGrow => { dst.flex_grow = src.flex_grow; },
        FlexShrink => { dst.flex_shrink = src.flex_shrink; },
        FlexBasis => { dst.flex_basis = src.flex_basis; },
        Flex => {
            dst.flex_grow = src.flex_grow;
            dst.flex_shrink = src.flex_shrink;
            dst.flex_basis = src.flex_basis;
        },
        JustifyContent => { dst.justify_content = src.justify_content; },
        JustifyItems => { dst.justify_items = src.justify_items; },
        JustifySelf => { dst.justify_self = src.justify_self; },
        AlignItems => { dst.align_items = src.align_items; },
        AlignSelf => { dst.align_self = src.align_self; },
        AlignContent => { dst.align_content = src.align_content; },
        PlaceItems => {
            dst.align_items = src.align_items;
            dst.justify_items = src.justify_items;
        },
        PlaceContent => {
            dst.align_content = src.align_content;
            dst.justify_content = src.justify_content;
        },
        PlaceSelf => {
            dst.align_self = src.align_self;
            dst.justify_self = src.justify_self;
        },
        Order => { dst.order = src.order; },
        Gap => {
            dst.row_gap = src.row_gap;
            dst.column_gap = src.column_gap;
        },
        RowGap => { dst.row_gap = src.row_gap; },
        ColumnGap => { dst.column_gap = src.column_gap; },
        GridAutoFlow => { dst.grid_auto_flow = src.grid_auto_flow; },
        GridAutoRows => {
            dst.grid_auto_rows_start = src.grid_auto_rows_start;
            dst.grid_auto_rows_len = src.grid_auto_rows_len;
        },
        GridAutoColumns => {
            dst.grid_auto_cols_start = src.grid_auto_cols_start;
            dst.grid_auto_cols_len = src.grid_auto_cols_len;
        },
        ColorScheme => { dst.color_scheme = inh.color_scheme; },
        ContainerType => { dst.container_type = src.container_type; },
        ContainerName => { dst.container_name_hash = src.container_name_hash; },
        Container => {
            dst.container_type = src.container_type;
            dst.container_name_hash = src.container_name_hash;
        },
        Fill => {
            dst.svg_fill_kind = inh.svg_fill_kind;
            dst.svg_fill = inh.svg_fill;
        },
        Stroke => {
            dst.svg_stroke_kind = inh.svg_stroke_kind;
            dst.svg_stroke = inh.svg_stroke;
        },
        Color => { dst.color = inh.color; },
        BackgroundColor => { dst.background_color = src.background_color; },
        Background => {
            dst.background_color = src.background_color;
            dst.bg_gradient_idx = src.bg_gradient_idx;
            dst.bg_url_start = src.bg_url_start;
            dst.bg_url_len = src.bg_url_len;
            dst.bg_size = src.bg_size;
            dst.bg_repeat = src.bg_repeat;
            dst.bg_pos_x_pct = src.bg_pos_x_pct;
            dst.bg_pos_y_pct = src.bg_pos_y_pct;
        },
        BackgroundImage => {
            dst.bg_gradient_idx = src.bg_gradient_idx;
            dst.bg_url_start = src.bg_url_start;
            dst.bg_url_len = src.bg_url_len;
        },
        BackgroundSize => { dst.bg_size = src.bg_size; },
        BackgroundRepeat => { dst.bg_repeat = src.bg_repeat; },
        BackgroundPosition => {
            dst.bg_pos_x_pct = src.bg_pos_x_pct;
            dst.bg_pos_y_pct = src.bg_pos_y_pct;
        },
        ObjectPosition => {
            dst.obj_pos_x_pct = src.obj_pos_x_pct;
            dst.obj_pos_y_pct = src.obj_pos_y_pct;
        },
        AspectRatio => { dst.aspect_ratio = src.aspect_ratio; },
        Content => {
            dst.has_content = src.has_content;
            dst.content_is_url = src.content_is_url;
            dst.content_start = src.content_start;
            dst.content_len = src.content_len;
        },
        FontSize => { dst.font_size_px = inh.font_size_px; },
        FontWeight => { dst.font_weight = inh.font_weight; },
        FontStyle => { dst.font_style = inh.font_style; },
        LineHeight => {
            dst.line_height = inh.line_height;
            dst.line_height_is_px = inh.line_height_is_px;
        },
        Font => {
            dst.font_size_px = inh.font_size_px;
            dst.font_weight = inh.font_weight;
            dst.font_style = inh.font_style;
            dst.line_height = inh.line_height;
            dst.line_height_is_px = inh.line_height_is_px;
            dst.font_monospace = inh.font_monospace;
            dst.font_serif = inh.font_serif;
            dst.font_family_hash = inh.font_family_hash;
        },
        TextAlign => { dst.text_align = inh.text_align; },
        Direction => { dst.direction = inh.direction; },
        VerticalAlign => { dst.vertical_align = src.vertical_align; },
        TextTransform => { dst.text_transform = inh.text_transform; },
        TextOverflow => { dst.text_overflow = src.text_overflow; },
        WordBreak => { dst.word_break = inh.word_break; },
        OverflowWrap => { dst.overflow_wrap = inh.overflow_wrap; },
        LineClamp => { dst.line_clamp = src.line_clamp; },
        WhiteSpace => { dst.white_space = inh.white_space; },
        LetterSpacing => { dst.letter_spacing_px = inh.letter_spacing_px; },
        PointerEvents => { dst.pointer_events = inh.pointer_events; },
        Cursor => { dst.cursor = inh.cursor; },
        FontFamily => {
            dst.font_monospace = inh.font_monospace;
            dst.font_serif = inh.font_serif;
            dst.font_family_hash = inh.font_family_hash;
        },
        TextDecoration => { dst.text_decoration = src.text_decoration; },
        BoxShadow => {
            dst.has_box_shadow = src.has_box_shadow;
            dst.box_shadow_x_px = src.box_shadow_x_px;
            dst.box_shadow_y_px = src.box_shadow_y_px;
            dst.box_shadow_blur_px = src.box_shadow_blur_px;
            dst.box_shadow_spread_px = src.box_shadow_spread_px;
            dst.box_shadow_color = src.box_shadow_color;
            dst.has_inset_shadow = src.has_inset_shadow;
            dst.inset_shadow_x_px = src.inset_shadow_x_px;
            dst.inset_shadow_y_px = src.inset_shadow_y_px;
            dst.inset_shadow_blur_px = src.inset_shadow_blur_px;
            dst.inset_shadow_spread_px = src.inset_shadow_spread_px;
            dst.inset_shadow_color = src.inset_shadow_color;
        },
        GridTemplateColumns => {
            dst.grid_cols_start = src.grid_cols_start;
            dst.grid_cols_len = src.grid_cols_len;
            dst.grid_cols_auto_repeat = src.grid_cols_auto_repeat;
        },
        GridTemplateRows => {
            dst.grid_rows_start = src.grid_rows_start;
            dst.grid_rows_len = src.grid_rows_len;
        },
        GridTemplate => {
            dst.grid_cols_start = src.grid_cols_start;
            dst.grid_cols_len = src.grid_cols_len;
            dst.grid_cols_auto_repeat = src.grid_cols_auto_repeat;
            dst.grid_rows_start = src.grid_rows_start;
            dst.grid_rows_len = src.grid_rows_len;
        },
        GridTemplateAreas => {
            dst.grid_areas_start = src.grid_areas_start;
            dst.grid_areas_len = src.grid_areas_len;
        },
        GridArea => {
            dst.grid_area_hash = src.grid_area_hash;
            dst.grid_row_start = src.grid_row_start;
            dst.grid_row_end = src.grid_row_end;
            dst.grid_row_span = src.grid_row_span;
            dst.grid_col_start = src.grid_col_start;
            dst.grid_col_end = src.grid_col_end;
            dst.grid_col_span = src.grid_col_span;
        },
        Mask, MaskImage => {
            dst.has_mask_image = src.has_mask_image;
            dst.mask_url_start = src.mask_url_start;
            dst.mask_url_len = src.mask_url_len;
        },
        ListStyle, ListStyleType => { dst.list_style_type = inh.list_style_type; },
        BorderCollapse => { dst.border_collapse = inh.border_collapse; },
        BorderSpacing => { dst.border_spacing_px = inh.border_spacing_px; },
        _ => {},
    }
}

fn apply_wide_keyword(
    dst:    ComputedStyle&,
    parent: const ComputedStyle&,
    ua:     const ComputedStyle&,
    prop:   CssProp,
    wide:   CssWide,
) {
    let init = ComputedStyle { .. };
    match wide {
        Revert => { apply_wide_from_sources(dst, ua, ua, prop); },
        Inherit => { apply_wide_from_sources(dst, parent, parent, prop); },
        Initial => { apply_wide_from_sources(dst, init, init, prop); },
        _ => { apply_wide_from_sources(dst, init, parent, prop); },
    }
}

fn apply_background_layer_tokens(
    dst:          ComputedStyle&,
    layer:        const u8[:],
    is_top:       bool,
    bg:           CssColor&,
    has_top_img:  bool&,
    gradients:    CssGradient[>..]&,
    bg_url_buf:   u8[>..]&,
    prefers_dark: bool = false,
) {
    var ts: i64[16] = [0; 16];
    var te: i64[16] = [0; 16];
    let cnt = css_split_value_tokens(layer, ts, te);
    var pos_seen: i32 = 0;
    for i in cnt {
        let tok = layer[ts[i]..te[i]];
        if ascii_eq_ignore_case(tok, "none") { continue; }
        let rep, rok = parse_css_bg_repeat(tok);
        if rok {
            if is_top { dst.bg_repeat = rep; }
            continue;
        }
        let u, uok = parse_css_url(tok);
        if uok && bg_url_buf.len + u.len <= 262144 {
            if !has_top_img {
                dst.bg_url_start = bg_url_buf.len as! u32;
                dst.bg_url_len = u.len as! u32;
                bg_url_buf.append(u);
                has_top_img = true;
            }
            continue;
        }
        let c, ok = parse_css_color(tok, prefers_dark);
        if ok { bg = c; continue; }
        let g, gok = parse_css_gradient(tok, prefers_dark);
        if gok && gradients.len < 4096 {
            if !has_top_img {
                dst.bg_gradient_idx = gradients.len as! u32;
                gradients.push(g);
                has_top_img = true;
            }
            continue;
        }
        let pv, pok = parse_css_bg_pos_axis(tok);
        if !pok || !is_top { continue; }
        if pos_seen == 0 {
            dst.bg_pos_x_pct = pv;
            dst.bg_pos_y_pct = 0.5;
        } else if pos_seen == 1 {
            dst.bg_pos_y_pct = pv;
        }
        pos_seen += 1;
    }
}

fn apply_background_shorthand(
    dst:          ComputedStyle&,
    s:            const u8[:],
    gradients:    CssGradient[>..]&,
    bg_url_buf:   u8[>..]&,
    prefers_dark: bool = false,
) -> bool {
    var bg = CssColor { kind: ColorKind.Transparent, rgba: 0 };
    dst.bg_gradient_idx = GRAD_NONE;
    dst.bg_url_start = 0;
    dst.bg_url_len = 0;
    dst.bg_size = CssBgSize.Auto;
    dst.bg_repeat = CssBgRepeat.Repeat;
    dst.bg_pos_x_pct = 0.0;
    dst.bg_pos_y_pct = 0.0;
    var has_top_img = false;
    var ls:     i64[8] = [0; 8];
    var le:     i64[8] = [0; 8];
    var lcnt:   i64    = 0;
    var lstart: i64    = 0;
    var pdepth: i64    = 0;
    for ci in s.len {
        let ch = s[ci];
        if ch == '(' {
            pdepth += 1;
        } else if ch == ')' && pdepth > 0 {
            pdepth -= 1;
        } else if ch == ',' && pdepth == 0 && lcnt < 7 {
            ls[lcnt] = lstart;
            le[lcnt] = ci;
            lcnt += 1;
            lstart = ci + 1;
        }
    }
    ls[lcnt] = lstart;
    le[lcnt] = s.len;
    lcnt += 1;
    for li in lcnt {
        let layer = css_trim_ws(s[ls[li]..le[li]]);
        if layer.len > 0 {
            apply_background_layer_tokens(
                dst, layer, li == 0, bg, has_top_img, gradients, bg_url_buf, prefers_dark,
            );
        }
    }
    dst.background_color = bg;
    return true;
}

// Parses a CSS `<integer>` for `z-index`, clamping overflow to `i32` bounds
// instead of rounding through `f32` (CSS 2.2 §9.9.1 / CSS Values L4).
//
// Example:
//   raw = "2147483644" -> returns 2147483644, true
//   raw = "9999999999" -> returns 2147483647, true
fn parse_css_z_index(raw: const u8[:]) -> i32, bool {
    let s = css_trim_ws(raw);
    guard s.len > 0 else { return 0, false; }
    let n = s.len;
    var p: i64 = 0;
    var neg = false;
    if s[0] == '-' {
        neg = true;
        p = 1;
    } else if s[0] == '+' {
        p = 1;
    }
    guard p < n && s[p] >= '0' && s[p] <= '9' else { return 0, false; }
    var acc: i64 = 0;
    while p < n {
        let ch = s[p];
        guard ch >= '0' && ch <= '9' else { return 0, false; }
        if acc < 2147483648 {
            acc = acc * 10 + (ch - '0');
        }
        p += 1;
    }
    if neg {
        if acc >= 2147483648 { return -2147483648, true; }
        return (-acc) as! i32, true;
    }
    if acc >= 2147483647 { return 2147483647, true; }
    return acc as! i32, true;
}

// Parses a 1- or 2-token CSS Box Alignment `place-*` shorthand (`<align> <justify>?`).
//
// Example:
//   s = "center start" -> returns CssAlign.Center, true, CssJustify.FlexStart, true
fn parse_css_place_pair(s: const u8[:]) -> CssAlign, bool, CssJustify, bool {
    var ts: i64[16] = [0; 16];
    var te: i64[16] = [0; 16];
    let cnt = css_split_value_tokens(s, ts, te);
    guard cnt >= 1 && cnt <= 2 else { return CssAlign.Stretch, false, CssJustify.FlexStart, false; }
    let s0 = ts[0];
    let e0 = te[0];
    guard s0 >= 0 && s0 <= e0 && e0 <= s.len else {
        return CssAlign.Stretch, false, CssJustify.FlexStart, false;
    }
    let t0 = s[s0..e0];
    let a, aok = parse_css_align(t0);
    var t1 = t0;
    if cnt >= 2 {
        let s1 = ts[1];
        let e1 = te[1];
        if s1 >= 0 && s1 <= e1 && e1 <= s.len {
            t1 = s[s1..e1];
        }
    }
    let j, jok = parse_css_justify(t1);
    return a, aok, j, jok;
}

fn apply_border_width_shorthand(
    dst:        ComputedStyle&,
    s:          const u8[:],
    uctx:       UnitCtx,
    calc_nodes: CalcNode[>..]&,
) -> bool {
    var ts: i64[16] = [0; 16];
    var te: i64[16] = [0; 16];
    let cnt = css_split_value_tokens(s, ts, te);
    guard cnt >= 1 && cnt <= 4 else { return false; }
    var ws: f32[4] = [0.0; 4];
    for i in cnt {
        let w, ok = parse_css_border_width(s[ts[i]..te[i]], uctx, calc_nodes);
        guard ok else { return false; }
        ws[i] = w;
    }
    dst.border_top_width_px = ws[0];
    dst.border_right_width_px = if cnt >= 2 { ws[1] } else { ws[0] };
    dst.border_bottom_width_px = if cnt >= 3 { ws[2] } else { ws[0] };
    dst.border_left_width_px = if cnt == 4 { ws[3] } else if cnt >= 2 { ws[1] } else { ws[0] };
    return true;
}

fn apply_border_style_shorthand(dst: ComputedStyle&, s: const u8[:]) -> bool {
    var ts: i64[16] = [0; 16];
    var te: i64[16] = [0; 16];
    let cnt = css_split_value_tokens(s, ts, te);
    guard cnt >= 1 && cnt <= 4 else { return false; }
    var ss: CssBorderStyle[4] = [CssBorderStyle.None; 4];
    for i in cnt {
        let st, ok = parse_css_border_style(s[ts[i]..te[i]]);
        guard ok else { return false; }
        ss[i] = st;
    }
    dst.border_top_style = ss[0];
    dst.border_right_style = if cnt >= 2 { ss[1] } else { ss[0] };
    dst.border_bottom_style = if cnt >= 3 { ss[2] } else { ss[0] };
    dst.border_left_style = if cnt == 4 { ss[3] } else if cnt >= 2 { ss[1] } else { ss[0] };
    return true;
}

fn apply_border_color_shorthand(
    dst:          ComputedStyle&,
    s:            const u8[:],
    prefers_dark: bool = false,
) -> bool {
    var ts: i64[16] = [0; 16];
    var te: i64[16] = [0; 16];
    let cnt = css_split_value_tokens(s, ts, te);
    guard cnt >= 1 && cnt <= 4 else { return false; }
    var cs: CssColor[4] = [CssColor { .. }; 4];
    for i in cnt {
        let c, ok = parse_css_color(s[ts[i]..te[i]], prefers_dark);
        guard ok else { return false; }
        cs[i] = c;
    }
    dst.border_top_color = cs[0];
    dst.border_right_color = if cnt >= 2 { cs[1] } else { cs[0] };
    dst.border_bottom_color = if cnt >= 3 { cs[2] } else { cs[0] };
    dst.border_left_color = if cnt == 4 { cs[3] } else if cnt >= 2 { cs[1] } else { cs[0] };
    return true;
}

fn apply_border_radius_shorthand(
    dst:        ComputedStyle&,
    s:          const u8[:],
    uctx:       UnitCtx,
    calc_nodes: CalcNode[>..]&,
) -> bool {
    var horiz = s;
    for bi in s.len {
        if s[bi] == '/' {
            horiz = css_trim_ws(s[..bi]);
            break;
        }
    }
    var rt = CssLength { .. };
    var rr = CssLength { .. };
    var rb = CssLength { .. };
    var rl = CssLength { .. };
    guard css_parse_box_4_lengths(horiz, uctx, calc_nodes, rt, rr, rb, rl) else { return false; }
    guard css_radius_length_valid(rt) && css_radius_length_valid(rr)
        && css_radius_length_valid(rb) && css_radius_length_valid(rl)
    else { return false; }
    let _ = css_apply_radius_corner(dst, 0, rt);
    let _ = css_apply_radius_corner(dst, 1, rr);
    let _ = css_apply_radius_corner(dst, 2, rb);
    let _ = css_apply_radius_corner(dst, 3, rl);
    return true;
}

fn apply_flex_flow_shorthand(dst: ComputedStyle&, s: const u8[:]) -> bool {
    var ts: i64[16] = [0; 16];
    var te: i64[16] = [0; 16];
    let cnt = css_split_value_tokens(s, ts, te);
    guard cnt >= 1 && cnt <= 2 else { return false; }
    var any_ok = false;
    for i in cnt {
        let tk = s[ts[i]..te[i]];
        let d, dok = parse_css_flex_dir(tk);
        if dok { dst.flex_direction = d; any_ok = true; continue; }
        let w, wok = parse_css_flex_wrap(tk);
        if wok { dst.flex_wrap = w; any_ok = true; continue; }
        return false;
    }
    return any_ok;
}

fn apply_bg_image_prop(
    dst:          ComputedStyle&,
    s:            const u8[:],
    gradients:    CssGradient[>..]&,
    bg_url_buf:   u8[>..]&,
    prefers_dark: bool = false,
) -> bool {
    if ascii_eq_ignore_case(s, "none") {
        dst.bg_gradient_idx = GRAD_NONE;
        dst.bg_url_start = 0;
        dst.bg_url_len = 0;
        return true;
    }
    // Per CSS Backgrounds Level 3 §3.1, the first comma-separated layer is on top.
    var first_end = s.len;
    var pdepth: i64 = 0;
    for ci in s.len {
        if s[ci] == '(' { pdepth += 1; }
        else if s[ci] == ')' && pdepth > 0 { pdepth -= 1; }
        else if s[ci] == ',' && pdepth == 0 { first_end = ci; break; }
    }
    let top_layer = css_trim_ws(s[0..first_end]);
    let u, uok = parse_css_url(top_layer);
    if uok && bg_url_buf.len + u.len <= 262144 {
        dst.bg_gradient_idx = GRAD_NONE;
        dst.bg_url_start = bg_url_buf.len as! u32;
        dst.bg_url_len = u.len as! u32;
        bg_url_buf.append(u);
        return true;
    }
    let g, gok = parse_css_gradient(top_layer, prefers_dark);
    if gok && gradients.len < 4096 {
        dst.bg_url_start = 0;
        dst.bg_url_len = 0;
        dst.bg_gradient_idx = gradients.len as! u32;
        gradients.push(g);
        return true;
    }
    return true;
}

fn apply_bg_size_prop(
    dst:        ComputedStyle&,
    s:          const u8[:],
    uctx:       UnitCtx,
    calc_nodes: CalcNode[>..]&,
) -> bool {
    var first_end = s.len;
    for ci in s.len {
        if s[ci] == ',' { first_end = ci; break; }
    }
    let bs = css_trim_ws(s[0..first_end]);
    let v, ok = parse_css_bg_size(bs);
    if ok {
        dst.bg_size = v;
        dst.bg_size_w = CssLength { kind: LengthKind.Auto };
        dst.bg_size_h = CssLength { kind: LengthKind.Auto };
        return true;
    }
    var ts: i64[16] = [0; 16];
    var te: i64[16] = [0; 16];
    let n = css_split_value_tokens(bs, ts, te);
    guard n >= 1 && n <= 2 else { return false; }
    let lw, okw = parse_css_length(bs[ts[0]..te[0]], uctx, calc_nodes);
    guard okw else { return false; }
    var lh = CssLength { kind: LengthKind.Auto };
    if n == 2 {
        let lh2, okh = parse_css_length(bs[ts[1]..te[1]], uctx, calc_nodes);
        guard okh else { return false; }
        lh = lh2;
    }
    dst.bg_size = CssBgSize.Length;
    dst.bg_size_w = lw;
    dst.bg_size_h = lh;
    return true;
}

fn apply_content_prop(
    dst:             ComputedStyle&,
    s:               const u8[:],
    pseudo_text_buf: u8[>..]&,
) -> bool {
    let start = pseudo_text_buf.len;
    if s.len >= 5 && ascii_eq_ignore_case(s[0..4], "url(") {
        guard parse_css_content_url(s, pseudo_text_buf, CSS_MAX_PSEUDO_TEXT_BYTES) else {
            return false;
        }
        dst.has_content = true;
        dst.content_is_url = true;
        dst.content_start = start as! u32;
        dst.content_len = (pseudo_text_buf.len - start) as! u32;
        return true;
    }
    let gen_box, ok = parse_css_content(s, pseudo_text_buf, CSS_MAX_PSEUDO_TEXT_BYTES);
    guard ok else { return false; }
    dst.has_content = gen_box;
    dst.content_is_url = false;
    if gen_box && pseudo_text_buf.len > start {
        dst.content_start = start as! u32;
        dst.content_len = (pseudo_text_buf.len - start) as! u32;
    } else {
        dst.content_start = 0;
        dst.content_len = 0;
    }
    return true;
}

struct ParentStyleHints {
    color:        CssColor = CssColor { kind: ColorKind.Rgba, rgba: 0x000000FF },
    font_size_px: f32      = 16.0,
    font_weight:  u16      = 400,
}

// Parses a CSS `color-scheme` property value (`normal | light | dark | light dark`).
//
// Example:
//   s = "light dark" -> CssColorScheme.LightDark, true
fn parse_css_color_scheme(s: const u8[:]) -> CssColorScheme, bool {
    var ts: i64[16] = [0; 16];
    var te: i64[16] = [0; 16];
    let n = css_split_value_tokens(s, ts, te);
    guard n >= 1 else { return CssColorScheme.Normal, false; }
    var has_light = false;
    var has_dark = false;
    for i in n {
        let tk = s[ts[i]..te[i]];
        if ascii_eq_ignore_case(tk, "normal") && n == 1 { return CssColorScheme.Normal, true; }
        if ascii_eq_ignore_case(tk, "light") { has_light = true; continue; }
        if ascii_eq_ignore_case(tk, "dark") { has_dark = true; continue; }
        if ascii_eq_ignore_case(tk, "only") { continue; }
        return CssColorScheme.Normal, false;
    }
    if has_light && has_dark { return CssColorScheme.LightDark, true; }
    if has_light { return CssColorScheme.Light, true; }
    if has_dark { return CssColorScheme.Dark, true; }
    return CssColorScheme.Normal, false;
}

// Parses a CSS Containment `container-type` keyword (`normal | inline-size | size`).
//
// Example:
//   s = "inline-size" -> CssContainerType.InlineSize, true
fn parse_css_container_type(s: const u8[:]) -> CssContainerType, bool {
    if ascii_eq_ignore_case(s, "normal") { return CssContainerType.Normal, true; }
    if ascii_eq_ignore_case(s, "inline-size") { return CssContainerType.InlineSize, true; }
    if ascii_eq_ignore_case(s, "size") { return CssContainerType.Size, true; }
    return CssContainerType.Normal, false;
}

fn css_apply_container_shorthand(dst: ComputedStyle&, s: const u8[:]) -> bool {
    let slash = css_find_top_level_slash(s);
    if slash < 0 {
        if ascii_eq_ignore_case(s, "none") {
            dst.container_name_hash = 0;
            dst.container_type = CssContainerType.Normal;
            return true;
        }
        var ts: i64[16] = [0; 16];
        var te: i64[16] = [0; 16];
        let n = css_split_value_tokens(s, ts, te);
        guard n >= 1 else { return false; }
        dst.container_name_hash = fnv1a_bytes(s[ts[0]..te[0]]);
        dst.container_type = CssContainerType.Normal;
        return true;
    }
    let left = css_trim_ws(s[0..slash]);
    let right = css_trim_ws(s[slash + 1..s.len]);
    let ct, ctok = parse_css_container_type(right);
    guard ctok else { return false; }
    if left.len == 0 || ascii_eq_ignore_case(left, "none") {
        dst.container_name_hash = 0;
    } else {
        var ts: i64[16] = [0; 16];
        var te: i64[16] = [0; 16];
        let n = css_split_value_tokens(left, ts, te);
        guard n >= 1 else { return false; }
        dst.container_name_hash = fnv1a_bytes(left[ts[0]..te[0]]);
    }
    dst.container_type = ct;
    return true;
}

fn apply_css_prop_value(
    dst:             ComputedStyle&,
    phints:          ParentStyleHints,
    prop:            CssProp,
    raw:             const u8[:],
    uctx:            UnitCtx,
    calc_nodes:      CalcNode[>..]&,
    grid_tracks:     CssLength[>..]&,
    grid_areas:      GridAreaDef[>..]&,
    gradients:       CssGradient[>..]&,
    bg_url_buf:      u8[>..]&,
    pseudo_text_buf: u8[>..]&,
) -> bool {
    let s = css_trim_ws(raw);
    guard s.len > 0 else { return false; }

    match prop {
        Display => {
            let v, ok = parse_css_display(s);
            if ok { dst.display = v; }
            return ok;
        },
        Visibility => {
            let v, ok = parse_css_visibility(s);
            if ok { dst.visibility = v; }
            return ok;
        },
        Opacity => {
            let n, ok = parse_css_number(s);
            if ok {
                dst.opacity = if n < 0.0 { 0.0 } else if n > 1.0 { 1.0 } else { n };
            }
            return ok;
        },
        Position => {
            let v, ok = parse_css_position(s);
            if ok { dst.position = v; }
            return ok;
        },
        ZIndex => {
            if ascii_eq_ignore_case(s, "auto") {
                dst.z_index_auto = true;
                dst.z_index = 0;
                return true;
            }
            let z, ok = parse_css_z_index(s);
            if ok { dst.z_index_auto = false; dst.z_index = z; }
            return ok;
        },
        BoxSizing => {
            let v, ok = parse_css_box_sizing(s);
            if ok { dst.box_sizing = v; }
            return ok;
        },
        Overflow => {
            var ts: i64[16] = [0; 16];
            var te: i64[16] = [0; 16];
            let cnt = css_split_value_tokens(s, ts, te);
            if cnt == 1 {
                let v, ok = parse_css_overflow(s[ts[0]..te[0]]);
                if ok { dst.overflow_x = v; dst.overflow_y = v; }
                return ok;
            }
            if cnt == 2 {
                let vx, okx = parse_css_overflow(s[ts[0]..te[0]]);
                let vy, oky = parse_css_overflow(s[ts[1]..te[1]]);
                if okx && oky { dst.overflow_x = vx; dst.overflow_y = vy; return true; }
            }
            return false;
        },
        OverflowX => {
            let v, ok = parse_css_overflow(s);
            if ok { dst.overflow_x = v; }
            return ok;
        },
        OverflowY => {
            let v, ok = parse_css_overflow(s);
            if ok { dst.overflow_y = v; }
            return ok;
        },
        Float => {
            let v, ok = parse_css_float(s);
            if ok { dst.float_val = v; }
            return ok;
        },
        Clear => {
            let v, ok = parse_css_clear(s);
            if ok { dst.clear_val = v; }
            return ok;
        },
        Width => { let l, ok = parse_css_length(s, uctx, calc_nodes); if ok { dst.width = l; } return ok; },
        Height => { let l, ok = parse_css_length(s, uctx, calc_nodes); if ok { dst.height = l; } return ok; },
        MinWidth => { let l, ok = parse_css_length(s, uctx, calc_nodes); if ok { dst.min_width = l; } return ok; },
        MinHeight => { let l, ok = parse_css_length(s, uctx, calc_nodes); if ok { dst.min_height = l; } return ok; },
        MaxWidth => { let l, ok = parse_css_length(s, uctx, calc_nodes); if ok { dst.max_width = l; } return ok; },
        MaxHeight => { let l, ok = parse_css_length(s, uctx, calc_nodes); if ok { dst.max_height = l; } return ok; },
        Top => { let l, ok = parse_css_length(s, uctx, calc_nodes); if ok { dst.top = l; } return ok; },
        Right => { let l, ok = parse_css_length(s, uctx, calc_nodes); if ok { dst.right = l; } return ok; },
        Bottom => { let l, ok = parse_css_length(s, uctx, calc_nodes); if ok { dst.bottom = l; } return ok; },
        Left => { let l, ok = parse_css_length(s, uctx, calc_nodes); if ok { dst.left = l; } return ok; },
        Inset => {
            return css_parse_box_4_lengths(s, uctx, calc_nodes, dst.top, dst.right, dst.bottom, dst.left);
        },
        InsetInline => {
            var d1 = CssLength { .. };
            var d2 = CssLength { .. };
            return css_parse_box_4_lengths(s, uctx, calc_nodes, dst.left, dst.right, d1, d2);
        },
        InsetBlock => {
            var d1 = CssLength { .. };
            var d2 = CssLength { .. };
            return css_parse_box_4_lengths(s, uctx, calc_nodes, dst.top, dst.bottom, d1, d2);
        },
        Margin => {
            return css_parse_box_4_lengths(
                s,
                uctx,
                calc_nodes,
                dst.margin_top,
                dst.margin_right,
                dst.margin_bottom,
                dst.margin_left,
            );
        },
        MarginInline => {
            var ts: i64[16] = [0; 16];
            var te: i64[16] = [0; 16];
            let cnt = css_split_value_tokens(s, ts, te);
            if cnt == 1 {
                let l, ok = parse_css_length(s[ts[0]..te[0]], uctx, calc_nodes);
                if ok { dst.margin_left = l; dst.margin_right = l; }
                return ok;
            }
            if cnt == 2 {
                let l1, ok1 = parse_css_length(s[ts[0]..te[0]], uctx, calc_nodes);
                let l2, ok2 = parse_css_length(s[ts[1]..te[1]], uctx, calc_nodes);
                if ok1 && ok2 { dst.margin_left = l1; dst.margin_right = l2; return true; }
            }
            return false;
        },
        MarginBlock => {
            var ts: i64[16] = [0; 16];
            var te: i64[16] = [0; 16];
            let cnt = css_split_value_tokens(s, ts, te);
            if cnt == 1 {
                let l, ok = parse_css_length(s[ts[0]..te[0]], uctx, calc_nodes);
                if ok { dst.margin_top = l; dst.margin_bottom = l; }
                return ok;
            }
            if cnt == 2 {
                let l1, ok1 = parse_css_length(s[ts[0]..te[0]], uctx, calc_nodes);
                let l2, ok2 = parse_css_length(s[ts[1]..te[1]], uctx, calc_nodes);
                if ok1 && ok2 { dst.margin_top = l1; dst.margin_bottom = l2; return true; }
            }
            return false;
        },
        MarginTop => { let l, ok = parse_css_length(s, uctx, calc_nodes); if ok { dst.margin_top = l; } return ok; },
        MarginRight => { let l, ok = parse_css_length(s, uctx, calc_nodes); if ok { dst.margin_right = l; } return ok; },
        MarginBottom => { let l, ok = parse_css_length(s, uctx, calc_nodes); if ok { dst.margin_bottom = l; } return ok; },
        MarginLeft => { let l, ok = parse_css_length(s, uctx, calc_nodes); if ok { dst.margin_left = l; } return ok; },
        Padding => {
            return css_parse_box_4_lengths(
                s,
                uctx,
                calc_nodes,
                dst.padding_top,
                dst.padding_right,
                dst.padding_bottom,
                dst.padding_left,
            );
        },
        PaddingInline => {
            var ts: i64[16] = [0; 16];
            var te: i64[16] = [0; 16];
            let cnt = css_split_value_tokens(s, ts, te);
            if cnt == 1 {
                let l, ok = parse_css_length(s[ts[0]..te[0]], uctx, calc_nodes);
                if ok { dst.padding_left = l; dst.padding_right = l; }
                return ok;
            }
            if cnt == 2 {
                let l1, ok1 = parse_css_length(s[ts[0]..te[0]], uctx, calc_nodes);
                let l2, ok2 = parse_css_length(s[ts[1]..te[1]], uctx, calc_nodes);
                if ok1 && ok2 { dst.padding_left = l1; dst.padding_right = l2; return true; }
            }
            return false;
        },
        PaddingBlock => {
            var ts: i64[16] = [0; 16];
            var te: i64[16] = [0; 16];
            let cnt = css_split_value_tokens(s, ts, te);
            if cnt == 1 {
                let l, ok = parse_css_length(s[ts[0]..te[0]], uctx, calc_nodes);
                if ok { dst.padding_top = l; dst.padding_bottom = l; }
                return ok;
            }
            if cnt == 2 {
                let l1, ok1 = parse_css_length(s[ts[0]..te[0]], uctx, calc_nodes);
                let l2, ok2 = parse_css_length(s[ts[1]..te[1]], uctx, calc_nodes);
                if ok1 && ok2 { dst.padding_top = l1; dst.padding_bottom = l2; return true; }
            }
            return false;
        },
        PaddingTop => { let l, ok = parse_css_length(s, uctx, calc_nodes); if ok { dst.padding_top = l; } return ok; },
        PaddingRight => { let l, ok = parse_css_length(s, uctx, calc_nodes); if ok { dst.padding_right = l; } return ok; },
        PaddingBottom => { let l, ok = parse_css_length(s, uctx, calc_nodes); if ok { dst.padding_bottom = l; } return ok; },
        PaddingLeft => { let l, ok = parse_css_length(s, uctx, calc_nodes); if ok { dst.padding_left = l; } return ok; },
        Border => {
            var bw: f32 = 0.0;
            var bs = CssBorderStyle.None;
            var bc = CssColor { kind: ColorKind.CurrentColor };
            if css_parse_border_shorthand(s, uctx, calc_nodes, bw, bs, bc) {
                dst.border_top_width_px = bw;
                dst.border_right_width_px = bw;
                dst.border_bottom_width_px = bw;
                dst.border_left_width_px = bw;
                dst.border_top_style = bs;
                dst.border_right_style = bs;
                dst.border_bottom_style = bs;
                dst.border_left_style = bs;
                dst.border_top_color = bc;
                dst.border_right_color = bc;
                dst.border_bottom_color = bc;
                dst.border_left_color = bc;
                return true;
            }
            return false;
        },
        BorderTop => {
            return css_parse_border_shorthand(
                s,
                uctx,
                calc_nodes,
                dst.border_top_width_px,
                dst.border_top_style,
                dst.border_top_color,
            );
        },
        BorderRight => {
            return css_parse_border_shorthand(
                s,
                uctx,
                calc_nodes,
                dst.border_right_width_px,
                dst.border_right_style,
                dst.border_right_color,
            );
        },
        BorderBottom => {
            return css_parse_border_shorthand(
                s,
                uctx,
                calc_nodes,
                dst.border_bottom_width_px,
                dst.border_bottom_style,
                dst.border_bottom_color,
            );
        },
        BorderLeft => {
            return css_parse_border_shorthand(
                s,
                uctx,
                calc_nodes,
                dst.border_left_width_px,
                dst.border_left_style,
                dst.border_left_color,
            );
        },
        BorderInline => {
            var bw: f32 = 0.0;
            var bs = CssBorderStyle.None;
            var bc = CssColor { kind: ColorKind.CurrentColor };
            if css_parse_border_shorthand(s, uctx, calc_nodes, bw, bs, bc) {
                dst.border_left_width_px = bw;
                dst.border_right_width_px = bw;
                dst.border_left_style = bs;
                dst.border_right_style = bs;
                dst.border_left_color = bc;
                dst.border_right_color = bc;
                return true;
            }
            return false;
        },
        BorderBlock => {
            var bw: f32 = 0.0;
            var bs = CssBorderStyle.None;
            var bc = CssColor { kind: ColorKind.CurrentColor };
            if css_parse_border_shorthand(s, uctx, calc_nodes, bw, bs, bc) {
                dst.border_top_width_px = bw;
                dst.border_bottom_width_px = bw;
                dst.border_top_style = bs;
                dst.border_bottom_style = bs;
                dst.border_top_color = bc;
                dst.border_bottom_color = bc;
                return true;
            }
            return false;
        },
        BorderInlineWidth => {
            let w, ok = parse_css_border_width(s, uctx, calc_nodes);
            if ok { dst.border_left_width_px = w; dst.border_right_width_px = w; }
            return ok;
        },
        BorderBlockWidth => {
            let w, ok = parse_css_border_width(s, uctx, calc_nodes);
            if ok { dst.border_top_width_px = w; dst.border_bottom_width_px = w; }
            return ok;
        },
        BorderInlineStyle => {
            let v, ok = parse_css_border_style(s);
            if ok { dst.border_left_style = v; dst.border_right_style = v; }
            return ok;
        },
        BorderBlockStyle => {
            let v, ok = parse_css_border_style(s);
            if ok { dst.border_top_style = v; dst.border_bottom_style = v; }
            return ok;
        },
        BorderInlineColor => {
            let c, ok = parse_css_color(s, uctx.prefers_dark);
            if ok { dst.border_left_color = c; dst.border_right_color = c; }
            return ok;
        },
        BorderBlockColor => {
            let c, ok = parse_css_color(s, uctx.prefers_dark);
            if ok { dst.border_top_color = c; dst.border_bottom_color = c; }
            return ok;
        },
        Outline => {
            return css_parse_border_shorthand(
                s,
                uctx,
                calc_nodes,
                dst.outline_width_px,
                dst.outline_style,
                dst.outline_color,
            );
        },
        BorderWidth => { return apply_border_width_shorthand(dst, s, uctx, calc_nodes); },
        BorderTopWidth => { let w, ok = parse_css_border_width(s, uctx, calc_nodes); if ok { dst.border_top_width_px = w; } return ok; },
        BorderRightWidth => { let w, ok = parse_css_border_width(s, uctx, calc_nodes); if ok { dst.border_right_width_px = w; } return ok; },
        BorderBottomWidth => { let w, ok = parse_css_border_width(s, uctx, calc_nodes); if ok { dst.border_bottom_width_px = w; } return ok; },
        BorderLeftWidth => { let w, ok = parse_css_border_width(s, uctx, calc_nodes); if ok { dst.border_left_width_px = w; } return ok; },
        OutlineWidth => { let w, ok = parse_css_border_width(s, uctx, calc_nodes); if ok { dst.outline_width_px = w; } return ok; },
        BorderStyle => { return apply_border_style_shorthand(dst, s); },
        BorderTopStyle => { let v, ok = parse_css_border_style(s); if ok { dst.border_top_style = v; } return ok; },
        BorderRightStyle => { let v, ok = parse_css_border_style(s); if ok { dst.border_right_style = v; } return ok; },
        BorderBottomStyle => { let v, ok = parse_css_border_style(s); if ok { dst.border_bottom_style = v; } return ok; },
        BorderLeftStyle => { let v, ok = parse_css_border_style(s); if ok { dst.border_left_style = v; } return ok; },
        OutlineStyle => { let v, ok = parse_css_border_style(s); if ok { dst.outline_style = v; } return ok; },
        BorderColor => { return apply_border_color_shorthand(dst, s, uctx.prefers_dark); },
        BorderTopColor => {
            let c, ok = parse_css_color(s, uctx.prefers_dark);
            if ok { dst.border_top_color = c; }
            return ok;
        },
        BorderRightColor => {
            let c, ok = parse_css_color(s, uctx.prefers_dark);
            if ok { dst.border_right_color = c; }
            return ok;
        },
        BorderBottomColor => {
            let c, ok = parse_css_color(s, uctx.prefers_dark);
            if ok { dst.border_bottom_color = c; }
            return ok;
        },
        BorderLeftColor => {
            let c, ok = parse_css_color(s, uctx.prefers_dark);
            if ok { dst.border_left_color = c; }
            return ok;
        },
        OutlineColor => {
            let c, ok = parse_css_color(s, uctx.prefers_dark);
            if ok { dst.outline_color = c; }
            return ok;
        },
        BorderRadius => { return apply_border_radius_shorthand(dst, s, uctx, calc_nodes); },
        BorderTopLeftRadius => {
            let l, ok = parse_css_length(s, uctx, calc_nodes);
            if ok { return css_apply_radius_corner(dst, 0, l); }
            return false;
        },
        BorderTopRightRadius => {
            let l, ok = parse_css_length(s, uctx, calc_nodes);
            if ok { return css_apply_radius_corner(dst, 1, l); }
            return false;
        },
        BorderBottomRightRadius => {
            let l, ok = parse_css_length(s, uctx, calc_nodes);
            if ok { return css_apply_radius_corner(dst, 2, l); }
            return false;
        },
        BorderBottomLeftRadius => {
            let l, ok = parse_css_length(s, uctx, calc_nodes);
            if ok { return css_apply_radius_corner(dst, 3, l); }
            return false;
        },
        FlexDirection => { let v, ok = parse_css_flex_dir(s); if ok { dst.flex_direction = v; } return ok; },
        FlexWrap => { let v, ok = parse_css_flex_wrap(s); if ok { dst.flex_wrap = v; } return ok; },
        FlexFlow => { return apply_flex_flow_shorthand(dst, s); },
        FlexGrow => { let n, ok = parse_css_number(s); if ok && n >= 0.0 { dst.flex_grow = n; return true; } return false; },
        FlexShrink => { let n, ok = parse_css_number(s); if ok && n >= 0.0 { dst.flex_shrink = n; return true; } return false; },
        FlexBasis => { let l, ok = parse_css_length(s, uctx, calc_nodes); if ok { dst.flex_basis = l; } return ok; },
        Flex => {
            if ascii_eq_ignore_case(s, "none") {
                dst.flex_grow = 0.0;
                dst.flex_shrink = 0.0;
                dst.flex_basis = CssLength { kind: LengthKind.Auto };
                return true;
            }
            if ascii_eq_ignore_case(s, "auto") {
                dst.flex_grow = 1.0;
                dst.flex_shrink = 1.0;
                dst.flex_basis = CssLength { kind: LengthKind.Auto };
                return true;
            }
            var ts: i64[16] = [0; 16];
            var te: i64[16] = [0; 16];
            let cnt = css_split_value_tokens(s, ts, te);
            if cnt == 1 {
                let g, gok = parse_css_number(s[ts[0]..te[0]]);
                if gok && g >= 0.0 {
                    dst.flex_grow = g;
                    dst.flex_shrink = 1.0;
                    dst.flex_basis = CssLength { kind: LengthKind.Px, val: 0.0 };
                    return true;
                }
                let b, bok = parse_css_length(s[ts[0]..te[0]], uctx, calc_nodes);
                if bok { dst.flex_grow = 1.0; dst.flex_shrink = 1.0; dst.flex_basis = b; return true; }
                return false;
            }
            if cnt == 2 {
                let g, gok = parse_css_number(s[ts[0]..te[0]]);
                if gok && g >= 0.0 {
                    let sh, shok = parse_css_number(s[ts[1]..te[1]]);
                    if shok && sh >= 0.0 {
                        dst.flex_grow = g;
                        dst.flex_shrink = sh;
                        dst.flex_basis = CssLength { kind: LengthKind.Px, val: 0.0 };
                        return true;
                    }
                    let b, bok = parse_css_length(s[ts[1]..te[1]], uctx, calc_nodes);
                    if bok { dst.flex_grow = g; dst.flex_shrink = 1.0; dst.flex_basis = b; return true; }
                }
                return false;
            }
            if cnt == 3 {
                let g, gok = parse_css_number(s[ts[0]..te[0]]);
                let sh, shok = parse_css_number(s[ts[1]..te[1]]);
                let b, bok = parse_css_length(s[ts[2]..te[2]], uctx, calc_nodes);
                if gok && g >= 0.0 && shok && sh >= 0.0 && bok {
                    dst.flex_grow = g;
                    dst.flex_shrink = sh;
                    dst.flex_basis = b;
                    return true;
                }
            }
            return false;
        },
        JustifyContent => { let v, ok = parse_css_justify(s); if ok { dst.justify_content = v; } return ok; },
        JustifyItems => { let v, ok = parse_css_justify(s); if ok { dst.justify_items = v; } return ok; },
        JustifySelf => { let v, ok = parse_css_justify(s); if ok { dst.justify_self = v; } return ok; },
        AlignItems => { let v, ok = parse_css_align(s); if ok { dst.align_items = v; } return ok; },
        AlignSelf => { let v, ok = parse_css_align(s); if ok { dst.align_self = v; } return ok; },
        AlignContent => { let v, ok = parse_css_align(s); if ok { dst.align_content = v; } return ok; },
        PlaceItems => {
            let a, aok, j, jok = parse_css_place_pair(s);
            if aok { dst.align_items = a; }
            if jok { dst.justify_items = j; }
            return aok || jok;
        },
        PlaceContent => {
            let a, aok, j, jok = parse_css_place_pair(s);
            if aok { dst.align_content = a; }
            if jok { dst.justify_content = j; }
            return aok || jok;
        },
        PlaceSelf => {
            let a, aok, j, jok = parse_css_place_pair(s);
            if aok { dst.align_self = a; }
            if jok { dst.justify_self = j; }
            return aok || jok;
        },
        Order => { let n, ok = parse_css_number(s); if ok { dst.order = n as! i32; } return ok; },
        Gap => {
            var ts: i64[16] = [0; 16];
            var te: i64[16] = [0; 16];
            let cnt = css_split_value_tokens(s, ts, te);
            if cnt == 1 {
                let l, ok = parse_css_length(s[ts[0]..te[0]], uctx, calc_nodes);
                if ok { dst.row_gap = l; dst.column_gap = l; }
                return ok;
            }
            if cnt == 2 {
                let l1, ok1 = parse_css_length(s[ts[0]..te[0]], uctx, calc_nodes);
                let l2, ok2 = parse_css_length(s[ts[1]..te[1]], uctx, calc_nodes);
                if ok1 && ok2 { dst.row_gap = l1; dst.column_gap = l2; return true; }
            }
            return false;
        },
        RowGap => { let l, ok = parse_css_length(s, uctx, calc_nodes); if ok { dst.row_gap = l; } return ok; },
        ColumnGap => { let l, ok = parse_css_length(s, uctx, calc_nodes); if ok { dst.column_gap = l; } return ok; },
        ColorScheme => {
            let cs, ok = parse_css_color_scheme(s);
            if ok { dst.color_scheme = cs; }
            return ok;
        },
        ContainerType => {
            let ct, ok = parse_css_container_type(s);
            if ok { dst.container_type = ct; }
            return ok;
        },
        ContainerName => {
            if ascii_eq_ignore_case(s, "none") {
                dst.container_name_hash = 0;
                return true;
            }
            var ts: i64[16] = [0; 16];
            var te: i64[16] = [0; 16];
            let n = css_split_value_tokens(s, ts, te);
            guard n >= 1 else { return false; }
            dst.container_name_hash = fnv1a_bytes(s[ts[0]..te[0]]);
            return true;
        },
        Container => { return css_apply_container_shorthand(dst, s); },
        Color => {
            let c, ok = parse_css_color(s, uctx.prefers_dark);
            if ok {
                dst.color = if c.kind == ColorKind.CurrentColor { phints.color } else { c };
            }
            return ok;
        },
        BackgroundColor => {
            let c, ok = parse_css_color(s, uctx.prefers_dark);
            if ok { dst.background_color = c; }
            return ok;
        },
        Background => {
            return apply_background_shorthand(dst, s, gradients, bg_url_buf, uctx.prefers_dark);
        },
        BackgroundImage => {
            return apply_bg_image_prop(dst, s, gradients, bg_url_buf, uctx.prefers_dark);
        },
        BackgroundSize => { return apply_bg_size_prop(dst, s, uctx, calc_nodes); },
        BackgroundRepeat => {
            let v, ok = parse_css_bg_repeat(s);
            if ok { dst.bg_repeat = v; }
            return ok;
        },
        BackgroundPosition => {
            let px, py, ok = parse_css_bg_position(s);
            if ok { dst.bg_pos_x_pct = px; dst.bg_pos_y_pct = py; }
            return ok;
        },
        Mask, MaskImage => {
            if ascii_eq_ignore_case(s, "none") {
                dst.has_mask_image = false;
                dst.mask_url_start = 0;
                dst.mask_url_len = 0;
                return true;
            }
            dst.has_mask_image = true;
            let u, uok = css_parse_mask_url(s);
            if uok && bg_url_buf.len + u.len <= 262144 {
                dst.mask_url_start = bg_url_buf.len as! u32;
                dst.mask_url_len = u.len as! u32;
                bg_url_buf.append(u);
            } else {
                dst.mask_url_start = 0;
                dst.mask_url_len = 0;
            }
            return true;
        },
        Content => { return apply_content_prop(dst, s, pseudo_text_buf); },
        ListStyleType => {
            let v, ok = parse_css_list_style_type(s);
            if ok { dst.list_style_type = v; }
            return ok;
        },
        ListStyle => { return css_parse_list_style_shorthand(s, dst); },
        Clip, ClipPath => {
            let cz, ok = parse_css_clip_zero(s);
            if ok { dst.clip_zero = cz; }
            return ok;
        },
        ObjectFit => {
            let of, ok = parse_css_object_fit(s);
            if ok { dst.object_fit = of; }
            return ok;
        },
        ObjectPosition => {
            let px, py, ok = parse_css_bg_position(s);
            if ok {
                dst.obj_pos_x_pct = px;
                dst.obj_pos_y_pct = py;
            }
            return ok;
        },
        AspectRatio => {
            let ar, ok = parse_css_aspect_ratio(s);
            if ok { dst.aspect_ratio = ar; }
            return ok;
        },
        GridAutoFlow => {
            let v, ok = parse_css_grid_auto_flow(s);
            if ok { dst.grid_auto_flow = v; }
            return ok;
        },
        Fill => {
            if ascii_eq_ignore_case(s, "none") {
                dst.svg_fill_kind = CssSvgPaintKind.None;
                return true;
            }
            let c, ok = parse_css_color(s, uctx.prefers_dark);
            if ok {
                dst.svg_fill_kind = CssSvgPaintKind.Color;
                dst.svg_fill = c;
            }
            return ok;
        },
        Stroke => {
            if ascii_eq_ignore_case(s, "none") {
                dst.svg_stroke_kind = CssSvgPaintKind.None;
                return true;
            }
            let c, ok = parse_css_color(s, uctx.prefers_dark);
            if ok {
                dst.svg_stroke_kind = CssSvgPaintKind.Color;
                dst.svg_stroke = c;
            }
            return ok;
        },
        Transform => {
            let tf, ok = parse_css_transform(s, uctx, calc_nodes);
            if ok {
                dst.transform_tx_px = tf.tx_px;
                dst.transform_ty_px = tf.ty_px;
                dst.transform_tx_pct = tf.tx_pct;
                dst.transform_ty_pct = tf.ty_pct;
                dst.transform_rotate_deg = tf.rotate_deg;
                dst.transform_scale_zero = tf.scale_zero;
            }
            return ok;
        },
        FontWeight => {
            let w, ok = parse_css_font_weight(s, phints.font_weight);
            if ok { dst.font_weight = w; }
            return ok;
        },
        FontStyle => { let v, ok = parse_css_font_style(s); if ok { dst.font_style = v; } return ok; },
        Font => {
            var fuctx = uctx;
            fuctx.font_size_px = phints.font_size_px;
            let pf = css_parse_font_shorthand(s, phints.font_weight, fuctx, calc_nodes);
            if pf.ok {
                dst.font_style = pf.font_style;
                dst.font_weight = pf.font_weight;
                dst.line_height = pf.line_height;
                dst.line_height_is_px = pf.lh_is_px;
                dst.font_monospace = pf.font_monospace;
                dst.font_serif = pf.font_serif;
                dst.font_family_hash = pf.font_family_hash;
                return true;
            }
            return false;
        },
        LineHeight => {
            let lh, is_px, ok = css_parse_line_height_val(s, uctx.font_size_px, uctx, calc_nodes);
            if ok {
                dst.line_height = lh;
                dst.line_height_is_px = is_px;
            }
            return ok;
        },
        TextAlign => { let v, ok = parse_css_text_align(s); if ok { dst.text_align = v; } return ok; },
        Direction => { let v, ok = parse_css_direction(s); if ok { dst.direction = v; } return ok; },
        VerticalAlign => { let v, ok = parse_css_vertical_align(s); if ok { dst.vertical_align = v; } return ok; },
        TextTransform => { let v, ok = parse_css_text_transform(s); if ok { dst.text_transform = v; } return ok; },
        TextOverflow => { let v, ok = parse_css_text_overflow(s); if ok { dst.text_overflow = v; } return ok; },
        WordBreak => { let v, ok = parse_css_word_break(s); if ok { dst.word_break = v; } return ok; },
        OverflowWrap => { let v, ok = parse_css_overflow_wrap(s); if ok { dst.overflow_wrap = v; } return ok; },
        LineClamp => { let v, ok = parse_css_line_clamp(s); if ok { dst.line_clamp = v; } return ok; },
        WhiteSpace => { let v, ok = parse_css_white_space(s); if ok { dst.white_space = v; } return ok; },
        LetterSpacing => {
            if ascii_eq_ignore_case(s, "normal") {
                dst.letter_spacing_px = 0.0;
                return true;
            }
            let l, ok = parse_css_length(s, uctx, calc_nodes);
            if ok && l.kind == LengthKind.Px { dst.letter_spacing_px = l.val; return true; }
            return false;
        },
        Cursor => { let v, ok = parse_css_cursor(s); if ok { dst.cursor = v; } return ok; },
        PointerEvents => { let v, ok = parse_css_pointer_events(s); if ok { dst.pointer_events = v; } return ok; },
        TextDecoration => {
            let f, ok = parse_css_text_decoration(s);
            if ok { dst.text_decoration = f; }
            return ok;
        },
        FontFamily => {
            let mono, ok = parse_css_font_family_mono(s);
            if ok {
                dst.font_monospace = mono;
                let ser, sok = parse_css_font_family_serif(s);
                dst.font_serif = if mono { false } else if sok { ser } else { false };
                dst.font_family_hash = parse_css_font_family_hash(s);
            }
            return ok;
        },
        BoxShadow => { return css_parse_box_shadow(s, uctx, calc_nodes, dst); },
        GridTemplate => {
            if ascii_eq_ignore_case(s, "none") {
                dst.grid_cols_len = 0;
                dst.grid_cols_auto_repeat = CssGridAutoRepeat.None;
                dst.grid_rows_len = 0;
                return true;
            }
            let slash = css_find_top_level_slash(s);
            guard slash >= 0 else { return false; }
            let rs, rl, _, rok = css_parse_grid_template(s[0..slash], uctx, calc_nodes, grid_tracks);
            let cs, cl, carep, cok = css_parse_grid_template(s[slash + 1..s.len], uctx, calc_nodes, grid_tracks);
            if rok { dst.grid_rows_start = rs; dst.grid_rows_len = rl; }
            if cok { dst.grid_cols_start = cs; dst.grid_cols_len = cl; dst.grid_cols_auto_repeat = carep; }
            return rok || cok;
        },
        GridTemplateAreas => {
            let st, ln, ok = css_parse_grid_template_areas(s, grid_areas);
            if ok { dst.grid_areas_start = st; dst.grid_areas_len = ln; }
            return ok;
        },
        GridArea => { return css_parse_grid_area_decl(s, dst); },
        GridTemplateColumns => {
            let st, ln, arep, ok = css_parse_grid_template(s, uctx, calc_nodes, grid_tracks);
            if ok { dst.grid_cols_start = st; dst.grid_cols_len = ln; dst.grid_cols_auto_repeat = arep; }
            return ok;
        },
        GridTemplateRows => {
            let st, ln, _, ok = css_parse_grid_template(s, uctx, calc_nodes, grid_tracks);
            if ok { dst.grid_rows_start = st; dst.grid_rows_len = ln; }
            return ok;
        },
        GridAutoRows => {
            let st, ln, _, ok = css_parse_grid_template(s, uctx, calc_nodes, grid_tracks);
            if ok { dst.grid_auto_rows_start = st; dst.grid_auto_rows_len = ln; }
            return ok;
        },
        GridAutoColumns => {
            let st, ln, _, ok = css_parse_grid_template(s, uctx, calc_nodes, grid_tracks);
            if ok { dst.grid_auto_cols_start = st; dst.grid_auto_cols_len = ln; }
            return ok;
        },
        GridColumn => {
            return css_parse_grid_shorthand(s, dst.grid_col_start, dst.grid_col_end, dst.grid_col_span);
        },
        GridColumnStart => {
            let ln, sp, ok = css_parse_grid_line_part(s);
            if ok { dst.grid_col_start = ln; if sp > 0 { dst.grid_col_span = sp; } }
            return ok;
        },
        GridColumnEnd => {
            let ln, sp, ok = css_parse_grid_line_part(s);
            if ok { dst.grid_col_end = ln; if sp > 0 { dst.grid_col_span = sp; } }
            return ok;
        },
        GridRow => {
            return css_parse_grid_shorthand(s, dst.grid_row_start, dst.grid_row_end, dst.grid_row_span);
        },
        GridRowStart => {
            let ln, sp, ok = css_parse_grid_line_part(s);
            if ok { dst.grid_row_start = ln; if sp > 0 { dst.grid_row_span = sp; } }
            return ok;
        },
        GridRowEnd => {
            let ln, sp, ok = css_parse_grid_line_part(s);
            if ok { dst.grid_row_end = ln; if sp > 0 { dst.grid_row_span = sp; } }
            return ok;
        },
        BorderCollapse => {
            if ascii_eq_ignore_case(s, "collapse") { dst.border_collapse = true; return true; }
            if ascii_eq_ignore_case(s, "separate") { dst.border_collapse = false; return true; }
            return false;
        },
        BorderSpacing => {
            var ts: i64[16] = [0; 16];
            var te: i64[16] = [0; 16];
            let cnt = css_split_value_tokens(s, ts, te);
            guard cnt >= 1 && cnt <= 2 else { return false; }
            let l, ok = parse_css_length(s[ts[0]..te[0]], uctx, calc_nodes);
            if ok && l.kind == LengthKind.Px && l.val >= 0.0 {
                dst.border_spacing_px = l.val;
                return true;
            }
            return false;
        },
        _ => { return true; },
    }
}
