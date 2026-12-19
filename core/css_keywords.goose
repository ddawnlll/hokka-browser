// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 The Anser Contributors

// Typed CSS keyword, numeric, font-size, transform, gradient, and var() parsers.

import std;
import utf8;
import limits;
import css_tokens;
import css_values;
import css_color;
import css_length;

// Typed keyword value parsers shared between `@supports` and cascade application.
fn parse_css_display(raw: const u8[:]) -> CssDisplay, bool {
    let s = css_trim_ws(raw);
    if ascii_eq_ignore_case(s, "none") { return CssDisplay.None, true; }
    if ascii_eq_ignore_case(s, "block") || ascii_eq_ignore_case(s, "-webkit-box") {
        return CssDisplay.Block, true;
    }
    if ascii_eq_ignore_case(s, "inline") { return CssDisplay.Inline, true; }
    if ascii_eq_ignore_case(s, "inline-block") { return CssDisplay.InlineBlock, true; }
    if ascii_eq_ignore_case(s, "flex") { return CssDisplay.Flex, true; }
    if ascii_eq_ignore_case(s, "inline-flex") { return CssDisplay.InlineFlex, true; }
    if ascii_eq_ignore_case(s, "grid") { return CssDisplay.Grid, true; }
    if ascii_eq_ignore_case(s, "inline-grid") { return CssDisplay.InlineGrid, true; }
    if ascii_eq_ignore_case(s, "table") { return CssDisplay.Table, true; }
    if ascii_eq_ignore_case(s, "inline-table") { return CssDisplay.InlineTable, true; }
    if ascii_eq_ignore_case(s, "table-row") { return CssDisplay.TableRow, true; }
    if ascii_eq_ignore_case(s, "table-cell") { return CssDisplay.TableCell, true; }
    if ascii_eq_ignore_case(s, "table-row-group") { return CssDisplay.TableRowGroup, true; }
    if ascii_eq_ignore_case(s, "table-header-group") { return CssDisplay.TableHeaderGroup, true; }
    if ascii_eq_ignore_case(s, "table-footer-group") { return CssDisplay.TableFooterGroup, true; }
    if ascii_eq_ignore_case(s, "table-column") { return CssDisplay.TableColumn, true; }
    if ascii_eq_ignore_case(s, "table-column-group") { return CssDisplay.TableColumnGroup, true; }
    if ascii_eq_ignore_case(s, "table-caption") { return CssDisplay.TableCaption, true; }
    if ascii_eq_ignore_case(s, "list-item") { return CssDisplay.ListItem, true; }
    if ascii_eq_ignore_case(s, "contents") { return CssDisplay.Contents, true; }
    if ascii_eq_ignore_case(s, "flow-root") { return CssDisplay.FlowRoot, true; }
    return CssDisplay.Inline, false;
}

fn parse_css_visibility(raw: const u8[:]) -> CssVisibility, bool {
    let s = css_trim_ws(raw);
    if ascii_eq_ignore_case(s, "visible") { return CssVisibility.Visible, true; }
    if ascii_eq_ignore_case(s, "hidden") { return CssVisibility.Hidden, true; }
    if ascii_eq_ignore_case(s, "collapse") { return CssVisibility.Collapse, true; }
    return CssVisibility.Visible, false;
}

fn parse_css_position(raw: const u8[:]) -> CssPosition, bool {
    let s = css_trim_ws(raw);
    if ascii_eq_ignore_case(s, "static") { return CssPosition.Static, true; }
    if ascii_eq_ignore_case(s, "relative") { return CssPosition.Relative, true; }
    if ascii_eq_ignore_case(s, "absolute") { return CssPosition.Absolute, true; }
    if ascii_eq_ignore_case(s, "fixed") { return CssPosition.Fixed, true; }
    if ascii_eq_ignore_case(s, "sticky") { return CssPosition.Sticky, true; }
    return CssPosition.Static, false;
}

fn parse_css_box_sizing(raw: const u8[:]) -> CssBoxSizing, bool {
    let s = css_trim_ws(raw);
    if ascii_eq_ignore_case(s, "content-box") { return CssBoxSizing.ContentBox, true; }
    if ascii_eq_ignore_case(s, "border-box") { return CssBoxSizing.BorderBox, true; }
    return CssBoxSizing.ContentBox, false;
}

fn parse_css_overflow(raw: const u8[:]) -> CssOverflow, bool {
    let s = css_trim_ws(raw);
    if ascii_eq_ignore_case(s, "visible") { return CssOverflow.Visible, true; }
    if ascii_eq_ignore_case(s, "hidden") { return CssOverflow.Hidden, true; }
    if ascii_eq_ignore_case(s, "clip") { return CssOverflow.Clip, true; }
    if ascii_eq_ignore_case(s, "scroll") { return CssOverflow.Scroll, true; }
    if ascii_eq_ignore_case(s, "auto") { return CssOverflow.Auto, true; }
    return CssOverflow.Visible, false;
}

fn parse_css_float(raw: const u8[:]) -> CssFloat, bool {
    let s = css_trim_ws(raw);
    if ascii_eq_ignore_case(s, "none") { return CssFloat.None, true; }
    if ascii_eq_ignore_case(s, "left") { return CssFloat.Left, true; }
    if ascii_eq_ignore_case(s, "right") { return CssFloat.Right, true; }
    return CssFloat.None, false;
}

fn parse_css_clear(raw: const u8[:]) -> CssClear, bool {
    let s = css_trim_ws(raw);
    if ascii_eq_ignore_case(s, "none") { return CssClear.None, true; }
    if ascii_eq_ignore_case(s, "left") { return CssClear.Left, true; }
    if ascii_eq_ignore_case(s, "right") { return CssClear.Right, true; }
    if ascii_eq_ignore_case(s, "both") { return CssClear.Both, true; }
    return CssClear.None, false;
}

fn parse_css_flex_dir(raw: const u8[:]) -> CssFlexDir, bool {
    let s = css_trim_ws(raw);
    if ascii_eq_ignore_case(s, "row") { return CssFlexDir.Row, true; }
    if ascii_eq_ignore_case(s, "row-reverse") { return CssFlexDir.RowReverse, true; }
    if ascii_eq_ignore_case(s, "column") { return CssFlexDir.Column, true; }
    if ascii_eq_ignore_case(s, "column-reverse") { return CssFlexDir.ColumnReverse, true; }
    return CssFlexDir.Row, false;
}

fn parse_css_flex_wrap(raw: const u8[:]) -> CssFlexWrap, bool {
    let s = css_trim_ws(raw);
    if ascii_eq_ignore_case(s, "nowrap") { return CssFlexWrap.Nowrap, true; }
    if ascii_eq_ignore_case(s, "wrap") { return CssFlexWrap.Wrap, true; }
    if ascii_eq_ignore_case(s, "wrap-reverse") { return CssFlexWrap.WrapReverse, true; }
    return CssFlexWrap.Nowrap, false;
}

fn parse_css_align(raw: const u8[:]) -> CssAlign, bool {
    let s = css_trim_ws(raw);
    if ascii_eq_ignore_case(s, "auto") { return CssAlign.Auto, true; }
    if ascii_eq_ignore_case(s, "normal") { return CssAlign.Normal, true; }
    if ascii_eq_ignore_case(s, "stretch") { return CssAlign.Stretch, true; }
    if ascii_eq_ignore_case(s, "start") { return CssAlign.Start, true; }
    if ascii_eq_ignore_case(s, "end") { return CssAlign.End, true; }
    if ascii_eq_ignore_case(s, "center") { return CssAlign.Center, true; }
    if ascii_eq_ignore_case(s, "flex-start") { return CssAlign.FlexStart, true; }
    if ascii_eq_ignore_case(s, "flex-end") { return CssAlign.FlexEnd, true; }
    if ascii_eq_ignore_case(s, "baseline") { return CssAlign.Baseline, true; }
    if ascii_eq_ignore_case(s, "space-between") { return CssAlign.SpaceBetween, true; }
    if ascii_eq_ignore_case(s, "space-around") { return CssAlign.SpaceAround, true; }
    if ascii_eq_ignore_case(s, "space-evenly") { return CssAlign.SpaceEvenly, true; }
    return CssAlign.Normal, false;
}

fn parse_css_justify(raw: const u8[:]) -> CssJustify, bool {
    let s = css_trim_ws(raw);
    if ascii_eq_ignore_case(s, "normal") { return CssJustify.Normal, true; }
    if ascii_eq_ignore_case(s, "start") { return CssJustify.Start, true; }
    if ascii_eq_ignore_case(s, "end") { return CssJustify.End, true; }
    if ascii_eq_ignore_case(s, "center") { return CssJustify.Center, true; }
    if ascii_eq_ignore_case(s, "flex-start") { return CssJustify.FlexStart, true; }
    if ascii_eq_ignore_case(s, "flex-end") { return CssJustify.FlexEnd, true; }
    if ascii_eq_ignore_case(s, "left") { return CssJustify.Left, true; }
    if ascii_eq_ignore_case(s, "right") { return CssJustify.Right, true; }
    if ascii_eq_ignore_case(s, "space-between") { return CssJustify.SpaceBetween, true; }
    if ascii_eq_ignore_case(s, "space-around") { return CssJustify.SpaceAround, true; }
    if ascii_eq_ignore_case(s, "space-evenly") { return CssJustify.SpaceEvenly, true; }
    if ascii_eq_ignore_case(s, "stretch") { return CssJustify.Stretch, true; }
    return CssJustify.Normal, false;
}

fn parse_css_border_style(raw: const u8[:]) -> CssBorderStyle, bool {
    let s = css_trim_ws(raw);
    if ascii_eq_ignore_case(s, "none") { return CssBorderStyle.None, true; }
    if ascii_eq_ignore_case(s, "hidden") { return CssBorderStyle.Hidden, true; }
    if ascii_eq_ignore_case(s, "dotted") { return CssBorderStyle.Dotted, true; }
    if ascii_eq_ignore_case(s, "dashed") { return CssBorderStyle.Dashed, true; }
    if ascii_eq_ignore_case(s, "solid") { return CssBorderStyle.Solid, true; }
    if ascii_eq_ignore_case(s, "double") { return CssBorderStyle.Double, true; }
    if ascii_eq_ignore_case(s, "groove") { return CssBorderStyle.Groove, true; }
    if ascii_eq_ignore_case(s, "ridge") { return CssBorderStyle.Ridge, true; }
    if ascii_eq_ignore_case(s, "inset") { return CssBorderStyle.Inset, true; }
    if ascii_eq_ignore_case(s, "outset") { return CssBorderStyle.Outset, true; }
    return CssBorderStyle.None, false;
}

fn parse_css_font_style(raw: const u8[:]) -> CssFontStyle, bool {
    let s = css_trim_ws(raw);
    if ascii_eq_ignore_case(s, "normal") { return CssFontStyle.Normal, true; }
    if ascii_eq_ignore_case(s, "italic") { return CssFontStyle.Italic, true; }
    if ascii_eq_ignore_case(s, "oblique") { return CssFontStyle.Oblique, true; }
    return CssFontStyle.Normal, false;
}

fn parse_css_text_align(raw: const u8[:]) -> CssTextAlign, bool {
    let s = css_trim_ws(raw);
    if ascii_eq_ignore_case(s, "start") { return CssTextAlign.Start, true; }
    if ascii_eq_ignore_case(s, "end") { return CssTextAlign.End, true; }
    if ascii_eq_ignore_case(s, "left") { return CssTextAlign.Left, true; }
    if ascii_eq_ignore_case(s, "right") { return CssTextAlign.Right, true; }
    if ascii_eq_ignore_case(s, "center") { return CssTextAlign.Center, true; }
    if ascii_eq_ignore_case(s, "justify") { return CssTextAlign.Justify, true; }
    return CssTextAlign.Start, false;
}

fn parse_css_text_transform(raw: const u8[:]) -> CssTextTransform, bool {
    let s = css_trim_ws(raw);
    if ascii_eq_ignore_case(s, "none") { return CssTextTransform.None, true; }
    if ascii_eq_ignore_case(s, "capitalize") { return CssTextTransform.Capitalize, true; }
    if ascii_eq_ignore_case(s, "uppercase") { return CssTextTransform.Uppercase, true; }
    if ascii_eq_ignore_case(s, "lowercase") { return CssTextTransform.Lowercase, true; }
    return CssTextTransform.None, false;
}

fn parse_css_text_overflow(raw: const u8[:]) -> CssTextOverflow, bool {
    let s = css_trim_ws(raw);
    if ascii_eq_ignore_case(s, "clip") { return CssTextOverflow.Clip, true; }
    if ascii_eq_ignore_case(s, "ellipsis") { return CssTextOverflow.Ellipsis, true; }
    return CssTextOverflow.Clip, false;
}

// Parses a CSS `direction` keyword (`ltr` or `rtl`).
//
// Example:
//   raw = "rtl" -> returns CssDirection.Rtl, true
fn parse_css_direction(raw: const u8[:]) -> CssDirection, bool {
    let s = css_trim_ws(raw);
    if ascii_eq_ignore_case(s, "ltr") { return CssDirection.Ltr, true; }
    if ascii_eq_ignore_case(s, "rtl") { return CssDirection.Rtl, true; }
    return CssDirection.Ltr, false;
}

fn parse_css_word_break(raw: const u8[:]) -> CssWordBreak, bool {
    let s = css_trim_ws(raw);
    if ascii_eq_ignore_case(s, "normal") { return CssWordBreak.Normal, true; }
    if ascii_eq_ignore_case(s, "break-all") { return CssWordBreak.BreakAll, true; }
    if ascii_eq_ignore_case(s, "keep-all") { return CssWordBreak.KeepAll, true; }
    if ascii_eq_ignore_case(s, "break-word") { return CssWordBreak.BreakWord, true; }
    return CssWordBreak.Normal, false;
}

// Parses a CSS `list-style-type` keyword (`none`, `disc`, `circle`, `square`, `decimal`).
//
// Example:
//   raw = "decimal" -> returns CssListStyleType.Decimal, true
fn parse_css_list_style_type(raw: const u8[:]) -> CssListStyleType, bool {
    let s = css_trim_ws(raw);
    if ascii_eq_ignore_case(s, "none") { return CssListStyleType.None, true; }
    if ascii_eq_ignore_case(s, "disc") { return CssListStyleType.Disc, true; }
    if ascii_eq_ignore_case(s, "circle") { return CssListStyleType.Circle, true; }
    if ascii_eq_ignore_case(s, "square") { return CssListStyleType.Square, true; }
    if ascii_eq_ignore_case(s, "decimal") || ascii_eq_ignore_case(s, "decimal-leading-zero") {
        return CssListStyleType.Decimal, true;
    }
    return CssListStyleType.Disc, false;
}

fn parse_css_overflow_wrap(raw: const u8[:]) -> CssOverflowWrap, bool {
    let s = css_trim_ws(raw);
    if ascii_eq_ignore_case(s, "normal") { return CssOverflowWrap.Normal, true; }
    if ascii_eq_ignore_case(s, "break-word") { return CssOverflowWrap.BreakWord, true; }
    if ascii_eq_ignore_case(s, "anywhere") { return CssOverflowWrap.Anywhere, true; }
    return CssOverflowWrap.Normal, false;
}

fn parse_css_line_clamp(raw: const u8[:]) -> u16, bool {
    let s = css_trim_ws(raw);
    if ascii_eq_ignore_case(s, "none") { return 0, true; }
    let n, ok = parse_css_number(s);
    guard ok && n >= 1.0 && n <= 1000.0 else { return 0, false; }
    let iv = n as! i32;
    let fv: f32 = iv;
    guard fv == n else { return 0, false; }
    return iv as! u16, true;
}

fn parse_css_white_space(raw: const u8[:]) -> CssWhiteSpace, bool {
    let s = css_trim_ws(raw);
    if ascii_eq_ignore_case(s, "normal") { return CssWhiteSpace.Normal, true; }
    if ascii_eq_ignore_case(s, "nowrap") { return CssWhiteSpace.Nowrap, true; }
    if ascii_eq_ignore_case(s, "pre") { return CssWhiteSpace.Pre, true; }
    if ascii_eq_ignore_case(s, "pre-wrap") { return CssWhiteSpace.PreWrap, true; }
    if ascii_eq_ignore_case(s, "pre-line") { return CssWhiteSpace.PreLine, true; }
    if ascii_eq_ignore_case(s, "break-spaces") { return CssWhiteSpace.BreakSpaces, true; }
    return CssWhiteSpace.Normal, false;
}

fn parse_css_cursor(raw: const u8[:]) -> CssCursor, bool {
    let s = css_trim_ws(raw);
    if ascii_eq_ignore_case(s, "auto") { return CssCursor.Auto, true; }
    if ascii_eq_ignore_case(s, "default") { return CssCursor.Default, true; }
    if ascii_eq_ignore_case(s, "pointer") { return CssCursor.Pointer, true; }
    if ascii_eq_ignore_case(s, "text") { return CssCursor.Text, true; }
    if ascii_eq_ignore_case(s, "move") { return CssCursor.Move, true; }
    if ascii_eq_ignore_case(s, "not-allowed") { return CssCursor.NotAllowed, true; }
    if ascii_eq_ignore_case(s, "wait") { return CssCursor.Wait, true; }
    if ascii_eq_ignore_case(s, "crosshair") { return CssCursor.Crosshair, true; }
    if ascii_eq_ignore_case(s, "grab") { return CssCursor.Grab, true; }
    if ascii_eq_ignore_case(s, "grabbing") { return CssCursor.Grabbing, true; }
    if ascii_eq_ignore_case(s, "none") { return CssCursor.None, true; }
    return CssCursor.Auto, false;
}

fn parse_css_pointer_events(raw: const u8[:]) -> CssPointerEvents, bool {
    let s = css_trim_ws(raw);
    if ascii_eq_ignore_case(s, "auto") { return CssPointerEvents.Auto, true; }
    if ascii_eq_ignore_case(s, "none") { return CssPointerEvents.None, true; }
    return CssPointerEvents.Auto, false;
}

fn parse_css_vertical_align(raw: const u8[:]) -> CssVerticalAlign, bool {
    let s = css_trim_ws(raw);
    if ascii_eq_ignore_case(s, "baseline") { return CssVerticalAlign.Baseline, true; }
    if ascii_eq_ignore_case(s, "top") || ascii_eq_ignore_case(s, "text-top") {
        return CssVerticalAlign.Top, true;
    }
    if ascii_eq_ignore_case(s, "middle") { return CssVerticalAlign.Middle, true; }
    if ascii_eq_ignore_case(s, "bottom") || ascii_eq_ignore_case(s, "text-bottom") {
        return CssVerticalAlign.Bottom, true;
    }
    return CssVerticalAlign.Baseline, false;
}

// Extracts the unquoted URL slice from a CSS `url(...)` token.
//
// Example:
//   raw = "url('https://example.com/logo.svg')" -> "https://example.com/logo.svg", true
fn parse_css_url(raw: const u8[:]) -> const u8[:], bool {
    let s = css_trim_ws(raw);
    guard s.len >= 5 && ascii_eq_ignore_case(s[0..4], "url(") else { return "", false; }
    let n = s.len;
    var end = n - 1;
    // Allow trailing comma-separated fallback layers (`url(...), url(...)`): take first layer.
    var depth: i64 = 0;
    var quote: u8  = 0;
    var i:     i64 = 3;
    while i < n {
        let b = s[i];
        if quote != 0 {
            if b == '\\' && i + 1 < n { i += 2; continue; }
            if b == quote { quote = 0; }
            i += 1;
            continue;
        }
        if b == '"' || b == '\'' { quote = b; i += 1; continue; }
        if b == '(' { depth += 1; }
        else if b == ')' {
            depth -= 1;
            if depth == 0 {
                end = i;
                break;
            }
        }
        i += 1;
    }
    guard depth == 0 && end > 4 else { return "", false; }
    var inner = css_trim_ws(s[4..end]);
    if inner.len >= 2 && ((inner[0] == '"' && inner[inner.len - 1] == '"')
        || (inner[0] == '\'' && inner[inner.len - 1] == '\''))
    {
        inner = css_trim_ws(inner[1..inner.len - 1]);
    }
    guard inner.len > 0 else { return "", false; }
    return inner, true;
}

const CSS_MAX_PSEUDO_TEXT_BYTES: i64 = 262144;

// Appends a CSS `url(...)` payload into `out` (bounded by `max_bytes`), stripping
// CSS string backslash-newline continuations (`\<LF>` / `\<CRLF>`) per CSS Syntax L3 §4.3.5.
//
// Example:
//   raw = "url('data:image/svg+xml,<svg \\\n/>')" -> appends "data:image/svg+xml,<svg />", true
fn parse_css_content_url(
    raw:       const u8[:],
    out:       u8[>..]&,
    max_bytes: i64 = CSS_MAX_PSEUDO_TEXT_BYTES,
) -> bool {
    let u, ok = parse_css_url(raw);
    guard ok else { return false; }
    let start_len = out.len;
    var committed = false;
    defer if !committed {
        while out.len > start_len { out.pop(); }
    };
    let ulen = u.len;
    var i: i64 = 0;
    while i < ulen {
        if u[i] == '\\' && i + 1 < ulen {
            let nxt = u[i + 1];
            if nxt == '\n' || nxt == 0x0C {
                i += 2;
                continue;
            }
            if nxt == '\r' {
                i += if i + 2 < ulen && u[i + 2] == '\n' { 3 } else { 2 };
                continue;
            }
            if nxt == '\'' || nxt == '"' || nxt == '\\' {
                guard out.len < max_bytes else { return false; }
                out.push(nxt);
                i += 2;
                continue;
            }
        }
        guard out.len < max_bytes else { return false; }
        out.push(u[i]);
        i += 1;
    }
    guard out.len > start_len else { return false; }
    committed = true;
    return true;
}

fn parse_css_bg_size(raw: const u8[:]) -> CssBgSize, bool {
    let s = css_trim_ws(raw);
    guard s.len > 0 else { return CssBgSize.Auto, false; }
    if ascii_eq_ignore_case(s, "contain") { return CssBgSize.Contain, true; }
    if ascii_eq_ignore_case(s, "cover") { return CssBgSize.Cover, true; }
    if ascii_eq_ignore_case(s, "auto") || ascii_eq_ignore_case(s, "auto auto") {
        return CssBgSize.Auto, true;
    }
    if ascii_eq_ignore_case(s, "100% 100%") { return CssBgSize.Fill, true; }
    if ascii_eq_ignore_case(s, "100%") || ascii_eq_ignore_case(s, "100% auto")
        || ascii_eq_ignore_case(s, "auto 100%")
    {
        return CssBgSize.Contain, true;
    }
    return CssBgSize.Auto, false;
}

fn parse_css_bg_repeat(raw: const u8[:]) -> CssBgRepeat, bool {
    let s = css_trim_ws(raw);
    if ascii_eq_ignore_case(s, "no-repeat") { return CssBgRepeat.NoRepeat, true; }
    if ascii_eq_ignore_case(s, "repeat") { return CssBgRepeat.Repeat, true; }
    if ascii_eq_ignore_case(s, "repeat-x") { return CssBgRepeat.RepeatX, true; }
    if ascii_eq_ignore_case(s, "repeat-y") { return CssBgRepeat.RepeatY, true; }
    return CssBgRepeat.Repeat, false;
}

fn parse_css_bg_pos_axis(tok: const u8[:]) -> f32, bool {
    let s = css_trim_ws(tok);
    if ascii_eq_ignore_case(s, "center") { return 0.5, true; }
    if ascii_eq_ignore_case(s, "left") || ascii_eq_ignore_case(s, "top") || s == "0" || s == "0px" {
        return 0.0, true;
    }
    if ascii_eq_ignore_case(s, "right") || ascii_eq_ignore_case(s, "bottom") { return 1.0, true; }
    let fnum, funit, fpct, fok = css_fast_parse_num_unit(s);
    if fok && fpct && funit.len == 0 {
        var r = fnum / 100.0;
        if r < 0.0 { r = 0.0; }
        if r > 1.0 { r = 1.0; }
        return r, true;
    }
    return 0.0, false;
}

fn parse_css_bg_position(raw: const u8[:]) -> f32, f32, bool {
    let s = css_trim_ws(raw);
    guard s.len > 0 else { return 0.0, 0.0, false; }
    var ts: i64[16] = [0; 16];
    var te: i64[16] = [0; 16];
    let cnt = css_split_value_tokens(s, ts, te);
    guard cnt >= 1 else { return 0.0, 0.0, false; }
    let t0 = s[ts[0]..te[0]];
    if cnt == 1 {
        if ascii_eq_ignore_case(t0, "top") { return 0.5, 0.0, true; }
        if ascii_eq_ignore_case(t0, "bottom") { return 0.5, 1.0, true; }
        let x, ok = parse_css_bg_pos_axis(t0);
        return x, 0.5, ok;
    }
    let t1 = s[ts[1]..te[1]];
    let t0_vert = ascii_eq_ignore_case(t0, "top") || ascii_eq_ignore_case(t0, "bottom");
    let t1_lr = ascii_eq_ignore_case(t1, "left") || ascii_eq_ignore_case(t1, "right");
    let t0_center = ascii_eq_ignore_case(t0, "center");
    let t1_center = ascii_eq_ignore_case(t1, "center");
    if (t0_vert && (t1_lr || t1_center)) || (t0_center && t1_lr) {
        let x, okx = parse_css_bg_pos_axis(t1);
        let y, oky = parse_css_bg_pos_axis(t0);
        return x, y, okx && oky;
    }
    let x, okx = parse_css_bg_pos_axis(t0);
    let y, oky = parse_css_bg_pos_axis(t1);
    return x, y, okx && oky;
}

fn css_unescape_string_span(
    s:         const u8[:],
    start:     i64,
    end:       i64,
    out:       u8[>..]&,
    max_bytes: i64 = CSS_MAX_PSEUDO_TEXT_BYTES,
) -> bool {
    var i = start;
    while i < end {
        let b = s[i];
        if b != '\\' || i + 1 >= end {
            guard out.len < max_bytes else { return false; }
            out.push(b);
            i += 1;
            continue;
        }
        i += 1;
        let esc = s[i];
        if is_ascii_hex_digit(esc) {
            var cp:   u32 = 0;
            var digs: i64 = 0;
            while i < end && digs < 6 && is_ascii_hex_digit(s[i]) {
                cp = (cp << 4) | hex_digit_val(s[i]);
                i += 1;
                digs += 1;
            }
            if i < end && s[i] == '\r' && i + 1 < end && s[i + 1] == '\n' {
                i += 2;
            } else if i < end && is_ascii_whitespace(s[i]) {
                i += 1;
            }
            guard out.len + 4 <= max_bytes else { return false; }
            append_utf8(out, if cp == 0 { UTF8_REPLACEMENT } else { cp });
            continue;
        }
        if esc == 'n' {
            guard out.len < max_bytes else { return false; }
            out.push('\n');
        } else if esc != '\n' && esc != '\r' {
            guard out.len < max_bytes else { return false; }
            out.push(esc);
        }
        i += 1;
    }
    return true;
}

// Parses a CSS `content` value (`none`, `normal`, quoted strings with `\HHHH` escapes,
// and optional CSS Content Level 3 `/ "alt"` suffix). Returns `(generates_box, valid)`
// and appends decoded UTF-8 bytes to `out` (bounded by `max_bytes`).
//
// Example:
//   raw = "\"\\25b3\"" -> true, true (appends "\xE2\x96\xB3")
//   raw = "\"\\f002\" / \"\"" -> true, true (appends "\xEF\x80\x82")
//   raw = "none" -> false, true
fn parse_css_content(
    raw:       const u8[:],
    out:       u8[>..]&,
    max_bytes: i64 = CSS_MAX_PSEUDO_TEXT_BYTES,
) -> bool, bool {
    let s = css_trim_ws(raw);
    let slen = s.len;
    guard slen > 0 else { return false, false; }
    if ascii_eq_ignore_case(s, "none") || ascii_eq_ignore_case(s, "normal") {
        return false, true;
    }
    let start_len = out.len;
    var committed = false;
    defer if !committed {
        while out.len > start_len { out.pop(); }
    };

    var p: i64 = 0;
    var saw_piece = false;
    while p < slen {
        while p < slen && is_ascii_whitespace(s[p]) { p += 1; }
        if p >= slen || s[p] == '/' { break; }
        let q = s[p];
        guard q == '"' || q == '\'' else { return false, false; }
        p += 1;
        let str_start = p;
        var closed = false;
        while p < slen {
            if s[p] == '\\' && p + 1 < slen {
                p += 2;
                continue;
            }
            if s[p] == q {
                closed = true;
                break;
            }
            p += 1;
        }
        guard closed else { return false, false; }
        guard css_unescape_string_span(s, str_start, p, out, max_bytes) else {
            return false, false;
        }
        p += 1;
        saw_piece = true;
    }
    guard saw_piece else { return false, false; }
    committed = true;
    return true, true;
}

fn parse_css_text_decoration(raw: const u8[:]) -> u8, bool {
    let s = css_trim_ws(raw);
    guard s.len > 0 else { return TEXT_DECO_NONE, false; }
    if ascii_eq_ignore_case(s, "none") { return TEXT_DECO_NONE, true; }
    let n = s.len;
    var flags: u8 = TEXT_DECO_NONE;
    var ok = false;
    var p: i64 = 0;
    while p < n {
        while p < n && is_ascii_whitespace(s[p]) { p += 1; }
        let st = p;
        while p < n && !is_ascii_whitespace(s[p]) { p += 1; }
        if p <= st { break; }
        let tok = s[st..p];
        if ascii_eq_ignore_case(tok, "underline") {
            flags = flags | TEXT_DECO_UNDERLINE;
            ok = true;
        } else if ascii_eq_ignore_case(tok, "line-through") {
            flags = flags | TEXT_DECO_LINE_THROUGH;
            ok = true;
        } else if ascii_eq_ignore_case(tok, "overline") {
            flags = flags | TEXT_DECO_OVERLINE;
            ok = true;
        } else if ascii_eq_ignore_case(tok, "solid") || ascii_eq_ignore_case(tok, "dotted")
            || ascii_eq_ignore_case(tok, "dashed") || ascii_eq_ignore_case(tok, "wavy")
            || ascii_eq_ignore_case(tok, "double")
        {
            ok = true;
        }
    }
    return flags, ok;
}

fn css_is_generic_font_family(seg: const u8[:]) -> bool {
    return ascii_eq_ignore_case(seg, "sans-serif")
        || ascii_eq_ignore_case(seg, "serif")
        || ascii_eq_ignore_case(seg, "monospace")
        || ascii_eq_ignore_case(seg, "system-ui")
        || ascii_eq_ignore_case(seg, "ui-sans-serif")
        || ascii_eq_ignore_case(seg, "ui-serif")
        || ascii_eq_ignore_case(seg, "ui-monospace")
        || ascii_eq_ignore_case(seg, "ui-rounded")
        || ascii_eq_ignore_case(seg, "cursive")
        || ascii_eq_ignore_case(seg, "fantasy")
        || ascii_eq_ignore_case(seg, "emoji")
        || ascii_eq_ignore_case(seg, "math")
        || ascii_eq_ignore_case(seg, "fangsong")
        || ascii_eq_ignore_case(seg, "-apple-system")
        || ascii_eq_ignore_case(seg, "blinkmacsystemfont");
}

// Normalizes a single CSS font family name (unquoting, unescaping `\ `, collapsing
// ASCII whitespace, lowercasing) and returns its 32-bit FNV-1a hash (0 if empty).
//
// Example:
//   raw = "Source Sans\\ 3" -> same hash as "\"source sans 3\""
fn css_hash_font_family_name(raw: const u8[:]) -> u32 {
    var seg = css_trim_ws(raw);
    if seg.len >= 2 && ((seg[0] == '"' && seg[seg.len - 1] == '"')
        || (seg[0] == '\'' && seg[seg.len - 1] == '\''))
    {
        seg = css_trim_ws(seg[1..seg.len - 1]);
    }
    let n = seg.len;
    guard n > 0 else { return 0; }
    var h: u32 = 2166136261;
    var i: i64 = 0;
    var prev_sp = false;
    var any = false;
    while i < n {
        var b = seg[i];
        if b == '\\' && i + 1 < n {
            i += 1;
            b = seg[i];
        }
        i += 1;
        if is_ascii_whitespace(b) {
            if !any || prev_sp { continue; }
            b = ' ';
            prev_sp = true;
        } else {
            prev_sp = false;
            if b >= 'A' && b <= 'Z' { b = b + 32; }
        }
        any = true;
        h = (h ^ b) * 16777619;
    }
    return if any { h } else { 0 };
}

// Extracts the FNV-1a hash of the first non-generic family name from a CSS
// `font-family` list (or 0 if only generic families are listed).
//
// Example:
//   raw = "\"Font Awesome 7 Free\", sans-serif" -> non-zero hash for "font awesome 7 free"
fn parse_css_font_family_hash(raw: const u8[:]) -> u32 {
    let s = css_trim_ws(raw);
    let n = s.len;
    var p: i64 = 0;
    while p < n {
        var e = p;
        var in_q: u8 = 0;
        while e < n {
            let b = s[e];
            if in_q != 0 {
                if b == in_q { in_q = 0; }
            } else if b == '"' || b == '\'' {
                in_q = b;
            } else if b == ',' {
                break;
            }
            e += 1;
        }
        var seg = css_trim_ws(s[p..e]);
        if seg.len >= 2 && ((seg[0] == '"' && seg[seg.len - 1] == '"')
            || (seg[0] == '\'' && seg[seg.len - 1] == '\''))
        {
            seg = css_trim_ws(seg[1..seg.len - 1]);
        }
        if seg.len > 0 && !css_is_generic_font_family(seg) {
            return css_hash_font_family_name(seg);
        }
        p = if e < n { e + 1 } else { n };
    }
    return 0;
}

// Detects whether a CSS `font-family` list prefers a serif typeface before any
// sans-serif or monospace family. Returns `(is_serif, ok)`.
//
// Example:
//   raw = "Georgia, serif" -> returns true, true
//   raw = "Inter, sans-serif" -> returns false, true
fn parse_css_font_family_serif(raw: const u8[:]) -> bool, bool {
    let s = css_trim_ws(raw);
    let n = s.len;
    guard n > 0 else { return false, false; }
    var p: i64 = 0;
    while p < n {
        var e = p;
        while e < n && s[e] != ',' { e += 1; }
        var seg = css_trim_ws(s[p..e]);
        if seg.len >= 2 && ((seg[0] == '"' && seg[seg.len - 1] == '"')
            || (seg[0] == '\'' && seg[seg.len - 1] == '\''))
        {
            seg = css_trim_ws(seg[1..seg.len - 1]);
        }
        if ascii_eq_ignore_case(seg, "sans-serif") || ascii_eq_ignore_case(seg, "system-ui")
            || ascii_eq_ignore_case(seg, "ui-sans-serif") || ascii_eq_ignore_case(seg, "monospace")
            || ascii_eq_ignore_case(seg, "arial") || ascii_eq_ignore_case(seg, "helvetica")
            || ascii_eq_ignore_case(seg, "inter") || ascii_eq_ignore_case(seg, "segoe ui")
        {
            return false, true;
        }
        if ascii_eq_ignore_case(seg, "serif") || ascii_eq_ignore_case(seg, "ui-serif")
            || ascii_eq_ignore_case(seg, "georgia") || ascii_eq_ignore_case(seg, "times")
            || ascii_eq_ignore_case(seg, "times new roman") || ascii_eq_ignore_case(seg, "linux libertine")
            || ascii_eq_ignore_case(seg, "libertinus serif") || ascii_eq_ignore_case(seg, "cambria")
            || ascii_eq_ignore_case(seg, "garamond") || ascii_eq_ignore_case(seg, "palatino")
        {
            return true, true;
        }
        p = if e < n { e + 1 } else { n };
    }
    return false, true;
}

fn parse_css_font_family_mono(raw: const u8[:]) -> bool, bool {
    let s = css_trim_ws(raw);
    let n = s.len;
    guard n > 0 else { return false, false; }
    var p: i64 = 0;
    while p < n {
        var e = p;
        while e < n && s[e] != ',' { e += 1; }
        var seg = css_trim_ws(s[p..e]);
        if seg.len >= 2 && ((seg[0] == '"' && seg[seg.len - 1] == '"')
            || (seg[0] == '\'' && seg[seg.len - 1] == '\''))
        {
            seg = css_trim_ws(seg[1..seg.len - 1]);
        }
        if ascii_eq_ignore_case(seg, "monospace") || ascii_eq_ignore_case(seg, "ui-monospace")
            || ascii_eq_ignore_case(seg, "courier") || ascii_eq_ignore_case(seg, "courier new")
            || ascii_eq_ignore_case(seg, "consolas") || ascii_eq_ignore_case(seg, "menlo")
            || ascii_eq_ignore_case(seg, "monaco") || ascii_eq_ignore_case(seg, "fira code")
            || ascii_eq_ignore_case(seg, "jetbrains mono")
        {
            return true, true;
        }
        p = if e < n { e + 1 } else { n };
    }
    return false, true;
}

fn parse_css_number(raw: const u8[:]) -> f32, bool {
    let s = css_trim_ws(raw);
    guard s.len > 0 else { return 0.0, false; }
    let fnum, funit, fpct, fok = css_fast_parse_num_unit(s);
    if fok {
        return fnum, !fpct && funit.len == 0;
    }
    return 0.0, false;
}

fn parse_css_border_width(raw: const u8[:], uctx: UnitCtx, calc_nodes: CalcNode[>..]&) -> f32, bool {
    let s = css_trim_ws(raw);
    if ascii_eq_ignore_case(s, "thin") { return 1.0, true; }
    if ascii_eq_ignore_case(s, "medium") { return 3.0, true; }
    if ascii_eq_ignore_case(s, "thick") { return 5.0, true; }
    let l, ok = parse_css_length(s, uctx, calc_nodes);
    guard ok && l.kind == LengthKind.Px && l.val >= 0.0 else { return 0.0, false; }
    return l.val, true;
}

fn parse_css_font_weight(raw: const u8[:], parent_weight: u16) -> u16, bool {
    let s = css_trim_ws(raw);
    if ascii_eq_ignore_case(s, "normal") { return 400, true; }
    if ascii_eq_ignore_case(s, "bold") { return 700, true; }
    if ascii_eq_ignore_case(s, "bolder") {
        if parent_weight < 350 { return 400, true; }
        if parent_weight < 550 { return 700, true; }
        return 900, true;
    }
    if ascii_eq_ignore_case(s, "lighter") {
        if parent_weight > 750 { return 700, true; }
        if parent_weight > 550 { return 400, true; }
        return 100, true;
    }
    let n, ok = parse_css_number(s);
    guard ok && n >= 1.0 && n <= 1000.0 else { return 400, false; }
    return (n + 0.5) as! u16, true;
}

fn parse_css_font_size(raw: const u8[:], uctx: UnitCtx, calc_nodes: CalcNode[>..]&) -> f32, bool {
    let s = css_trim_ws(raw);
    if ascii_eq_ignore_case(s, "xx-small") { return 9.0, true; }
    if ascii_eq_ignore_case(s, "x-small") { return 10.0, true; }
    if ascii_eq_ignore_case(s, "small") { return 13.0, true; }
    if ascii_eq_ignore_case(s, "medium") { return 16.0, true; }
    if ascii_eq_ignore_case(s, "large") { return 18.0, true; }
    if ascii_eq_ignore_case(s, "x-large") { return 24.0, true; }
    if ascii_eq_ignore_case(s, "xx-large") { return 32.0, true; }
    if ascii_eq_ignore_case(s, "smaller") { return uctx.font_size_px * 0.833333, true; }
    if ascii_eq_ignore_case(s, "larger") { return uctx.font_size_px * 1.2, true; }
    let l, ok = parse_css_length(s, uctx, calc_nodes);
    guard ok else { return 16.0, false; }
    if l.kind == LengthKind.Px && l.val >= 0.0 { return l.val, true; }
    if l.kind == LengthKind.Percent && l.pct >= 0.0 {
        return uctx.font_size_px * l.pct / 100.0, true;
    }
    if l.kind == LengthKind.CalcLinear || l.kind == LengthKind.CalcExpr {
        let ev = eval_calc_length(calc_nodes[..], l, uctx.font_size_px);
        if ev >= 0.0 { return ev, true; }
    }
    return 16.0, false;
}

// Evaluates whether `(prop: raw_val)` is recognized and valid for `@supports`.
fn is_supported_css_decl(prop: CssProp, raw_val: const u8[:]) -> bool {
    guard prop != CssProp.Unknown else { return false; }
    let s = css_trim_ws(raw_val);
    if prop == CssProp.Custom { return true; }
    guard s.len > 0 else { return false; }
    if parse_css_wide(s) != CssWide.None { return true; }
    // `var()` is syntactically valid at parse time for any known CSS property.
    if s.len >= 4 {
        for i in s.len - 3 {
            if ascii_eq_ignore_case(s[i..i + 4], "var(") { return true; }
        }
    }

    var scratch_calc: CalcNode[>..] = [];
    let uctx = UnitCtx { .. };
    match prop {
        Display => { let _, ok = parse_css_display(s); return ok; },
        Visibility => { let _, ok = parse_css_visibility(s); return ok; },
        Position => { let _, ok = parse_css_position(s); return ok; },
        BoxSizing => { let _, ok = parse_css_box_sizing(s); return ok; },
        Overflow, OverflowX, OverflowY => { let _, ok = parse_css_overflow(s); return ok; },
        Float => { let _, ok = parse_css_float(s); return ok; },
        Clear => { let _, ok = parse_css_clear(s); return ok; },
        FlexDirection => { let _, ok = parse_css_flex_dir(s); return ok; },
        FlexWrap => { let _, ok = parse_css_flex_wrap(s); return ok; },
        AlignItems, AlignSelf, AlignContent => { let _, ok = parse_css_align(s); return ok; },
        JustifyContent, JustifyItems, JustifySelf => {
            let _, ok = parse_css_justify(s);
            return ok;
        },
        BorderTopStyle, BorderRightStyle, BorderBottomStyle, BorderLeftStyle, OutlineStyle => {
            let _, ok = parse_css_border_style(s);
            return ok;
        },
        Color, BackgroundColor, BorderTopColor, BorderRightColor, BorderBottomColor,
        BorderLeftColor, OutlineColor => {
            let _, ok = parse_css_color(s);
            return ok;
        },
        Width, Height, MinWidth, MinHeight, MaxWidth, MaxHeight, Top, Right, Bottom, Left,
        MarginTop, MarginRight, MarginBottom, MarginLeft, PaddingTop, PaddingRight,
        PaddingBottom, PaddingLeft, FlexBasis, RowGap, ColumnGap => {
            let _, ok = parse_css_length(s, uctx, scratch_calc);
            return ok;
        },
        FontSize => { let _, ok = parse_css_font_size(s, uctx, scratch_calc); return ok; },
        FontWeight => { let _, ok = parse_css_font_weight(s, 400); return ok; },
        FontStyle => { let _, ok = parse_css_font_style(s); return ok; },
        TextAlign => { let _, ok = parse_css_text_align(s); return ok; },
        Direction => { let _, ok = parse_css_direction(s); return ok; },
        TextTransform => { let _, ok = parse_css_text_transform(s); return ok; },
        WhiteSpace => { let _, ok = parse_css_white_space(s); return ok; },
        ListStyleType => { let _, ok = parse_css_list_style_type(s); return ok; },
        Cursor => { let _, ok = parse_css_cursor(s); return ok; },
        PointerEvents => { let _, ok = parse_css_pointer_events(s); return ok; },
        Opacity, FlexGrow, FlexShrink, Order => {
            let _, ok = parse_css_number(s);
            return ok;
        },
        ZIndex => {
            if ascii_eq_ignore_case(s, "auto") { return true; }
            let _, ok = parse_css_number(s);
            return ok;
        },
        // Hokka has no alpha-masking compositor; do not advertise mask support
        // to @supports / CSS.supports, or authors drop background-image fallbacks.
        Mask, MaskImage => { return false; },
        _ => { return true; },
    }
}

fn css_cp_entry_blocked(e: CustomPropEntry, cur_owner: u32) -> bool {
    return e.no_inherit && cur_owner != NODE_NONE
        && e.owner_node != NODE_NONE && e.owner_node != cur_owner;
}

fn css_lookup_custom_prop_fast(
    name:          const u8[:],
    scope_head:    u32,
    entries:       const CustomPropEntry[:],
    buf:           const u8[:],
    root_cp_heads: const u32[:],
    root_cp_end:   u32,
    cur_owner:     u32 = NODE_NONE,
) -> u32 {
    let elen = entries.len;
    let h = fnv1a_bytes(name);
    let has_root_idx = root_cp_heads.len == 512 && root_cp_end != CUSTOM_PROP_NONE;
    var cur = scope_head;
    var steps: i64 = 0;
    while cur != CUSTOM_PROP_NONE && cur < elen && steps < 65536 {
        if has_root_idx && cur <= root_cp_end {
            var rcur = root_cp_heads[h & 511];
            var rsteps: i64 = 0;
            while rcur != CUSTOM_PROP_NONE && rcur < elen && rsteps < 4096 {
                let re = entries[rcur];
                let skip_ni = css_cp_entry_blocked(re, cur_owner);
                if !skip_ni && re.name_hash == h && re.name_len == name.len {
                    let ns: i64 = re.name_start;
                    let ne = ns + re.name_len;
                    if ns >= 0 && ne <= buf.len && buf[ns..ne] == name {
                        return rcur;
                    }
                }
                rcur = re.root_next;
                rsteps += 1;
            }
            return CUSTOM_PROP_NONE;
        }
        let e = entries[cur];
        let skip_ni = css_cp_entry_blocked(e, cur_owner);
        if !skip_ni && e.name_hash == h && e.name_len == name.len {
            let ns: i64 = e.name_start;
            let ne = ns + e.name_len;
            if ns >= 0 && ne <= buf.len && buf[ns..ne] == name {
                return cur;
            }
        }
        cur = e.parent_prev;
        steps += 1;
    }
    return CUSTOM_PROP_NONE;
}

fn css_find_var_close(src: const u8[:], start: i64, end: i64) -> i64, bool {
    var p = start;
    var depth: i64 = 1;
    while p < end {
        let b = src[p];
        if b == '"' || b == '\'' {
            let q = b;
            p += 1;
            while p < end {
                if src[p] == '\\' {
                    p += 1;
                    if p < end { p += 1; }
                    continue;
                }
                if src[p] == q { p += 1; break; }
                p += 1;
            }
            continue;
        }
        if b == '(' { depth += 1; }
        else if b == ')' {
            depth -= 1;
            if depth == 0 { return p, true; }
        }
        p += 1;
    }
    return p, false;
}

struct VarFrame {
    src_is_raw:   bool = false,
    start:        i64  = 0,
    pos:          i64  = 0,
    end:          i64  = 0,
    active_entry: u32  = CUSTOM_PROP_NONE,
    has_fb:       bool = false,
    fb_is_raw:    bool = false,
    fb_start:     i64  = 0,
    fb_end:       i64  = 0,
    out_snap:     i64  = 0,
}

fn var_frame_active_index(frames: const VarFrame[:], entry_idx: u32) -> i64 {
    for i in frames.len {
        if frames[i].active_entry == entry_idx { return i; }
    }
    return -1;
}

// Iteratively expands `var(--name[, fallback])` references in `raw` into `out`.
// Detects direct/indirect cycles via the active-frame stack (depth <= 16) and caps
// expanded length at `MAX_VAR_EXPAND_LEN` (4096 bytes) to defeat billion-laughs CSS bombs.
// Returns `false` and rolls back `out` when a declaration becomes guaranteed-invalid.
//
// Example:
//   raw = "padding: var(--a)" with --a -> "12px" -> out = "padding: 12px", true
fn expand_css_vars_indexed(
    raw:            const u8[:],
    scope_head:     u32,
    initial_active: u32,
    entries:        const CustomPropEntry[:],
    buf:            const u8[:],
    root_cp_heads:  const u32[:],
    root_cp_end:    u32,
    out:            u8[>..]&,
    cur_owner:      u32 = NODE_NONE,
) -> bool {
    let orig_len = out.len;
    var committed = false;
    defer if !committed {
        while out.len > orig_len { out.pop(); }
    };

    var frames: VarFrame[..17] = [];
    frames.push(VarFrame {
        src_is_raw:   true,
        start:        0,
        pos:          0,
        end:          raw.len,
        active_entry: initial_active,
    });

    while frames.len > 0 {
        let top = frames.len - 1;
        let is_raw = frames[top].src_is_raw;
        let src = if is_raw { raw } else { buf };
        let fend = frames[top].end;
        var pos = frames[top].pos;
        guard pos >= 0 && fend <= src.len else { return false; }

        var pushed = false;
        var failed_invalid = false;
        var unwind_max_frame: i64 = frames.len - 1;

        while pos < fend {
            let b = src[pos];
            // Copy string literals verbatim without expanding `var(` inside quotes.
            if b == '"' || b == '\'' {
                let q = b;
                guard out.len - orig_len < MAX_VAR_EXPAND_LEN else { return false; }
                out.push(b);
                pos += 1;
                while pos < fend {
                    let sb = src[pos];
                    guard out.len - orig_len < MAX_VAR_EXPAND_LEN else { return false; }
                    out.push(sb);
                    pos += 1;
                    if sb == '\\' && pos < fend {
                        guard out.len - orig_len < MAX_VAR_EXPAND_LEN else { return false; }
                        out.push(src[pos]);
                        pos += 1;
                        continue;
                    }
                    if sb == q { break; }
                }
                continue;
            }

            let prev_is_ident = pos > frames[top].start && css_is_ident_byte(src[pos - 1]);
            let is_var_call = !prev_is_ident && pos + 4 <= fend
                && ascii_eq_ignore_case(src[pos..pos + 4], "var(");
            if !is_var_call {
                guard out.len - orig_len < MAX_VAR_EXPAND_LEN else { return false; }
                out.push(b);
                pos += 1;
                continue;
            }

            let close_p, found = css_find_var_close(src, pos + 4, fend);
            guard found && close_p >= pos + 4 && close_p <= fend else { return false; }
            frames[top].pos = close_p + 1;

            var np = pos + 4;
            while np < close_p && is_ascii_whitespace(src[np]) { np += 1; }
            let nstart = np;
            while np < close_p && css_is_ident_byte(src[np]) { np += 1; }
            let nend = np;
            guard nend - nstart >= 3 && src[nstart] == '-' && src[nstart + 1] == '-' else {
                return false;
            }
            while np < close_p && is_ascii_whitespace(src[np]) { np += 1; }
            var has_fb = false;
            var fb_start = np;
            var fb_end = close_p;
            if np < close_p {
                guard src[np] == ',' else { return false; }
                has_fb = true;
                fb_start = np + 1;
                while fb_start < fb_end && is_ascii_whitespace(src[fb_start]) { fb_start += 1; }
                while fb_end > fb_start && is_ascii_whitespace(src[fb_end - 1]) { fb_end -= 1; }
            }

            let found_idx = css_lookup_custom_prop_fast(
                src[nstart..nend],
                scope_head,
                entries,
                buf,
                root_cp_heads,
                root_cp_end,
                cur_owner,
            );
            let is_invalid_entry = found_idx != CUSTOM_PROP_NONE
                && found_idx < entries.len && entries[found_idx].invalid;
            let active_pos = if found_idx != CUSTOM_PROP_NONE {
                var_frame_active_index(frames[..], found_idx)
            } else {
                -1
            };
            let is_cycle = active_pos >= 0;
            let use_fallback = found_idx == CUSTOM_PROP_NONE || is_invalid_entry || is_cycle;
            if use_fallback && (is_cycle || !has_fb) {
                failed_invalid = true;
                if is_cycle { unwind_max_frame = active_pos; }
                break;
            }
            if use_fallback {
                guard frames.len <= MAX_VAR_DEPTH else { return false; }
                frames.push(VarFrame { src_is_raw: is_raw, start: fb_start, pos: fb_start, end: fb_end });
                pushed = true;
                break;
            }

            guard frames.len <= MAX_VAR_DEPTH else { return false; }
            let e = entries[found_idx];
            frames.push(VarFrame {
                src_is_raw:   false,
                start:        e.val_start,
                pos:          e.val_start,
                end:          (e.val_start as i64) + e.val_len,
                active_entry: found_idx,
                has_fb:       has_fb,
                fb_is_raw:    is_raw,
                fb_start:     fb_start,
                fb_end:       fb_end,
                out_snap:     out.len,
            });
            pushed = true;
            break;
        }

        if pushed { continue; }
        if failed_invalid {
            // Unwind frames until one has a saved fallback, or fail the whole expansion.
            var recovered = false;
            while frames.len > 0 {
                let fi = frames.len - 1;
                if fi <= unwind_max_frame && frames[fi].has_fb {
                    let snap = frames[fi].out_snap;
                    while out.len > snap { out.pop(); }
                    frames[fi] = VarFrame {
                        src_is_raw:   frames[fi].fb_is_raw,
                        start:        frames[fi].fb_start,
                        pos:          frames[fi].fb_start,
                        end:          frames[fi].fb_end,
                        active_entry: CUSTOM_PROP_NONE,
                    };
                    recovered = true;
                    break;
                }
                frames.pop();
            }
            if !recovered { return false; }
            continue;
        }

        frames.pop();
    }

    committed = true;
    return true;
}

fn expand_css_vars(
    raw:        const u8[:],
    scope_head: u32,
    entries:    const CustomPropEntry[:],
    buf:        const u8[:],
    out:        u8[>..]&,
) -> bool {
    let empty_heads: u32[0] = [];
    return expand_css_vars_indexed(
        raw, scope_head, CUSTOM_PROP_NONE, entries, buf, empty_heads[..], CUSTOM_PROP_NONE, out,
    );
}

fn parse_css_aspect_ratio(raw: const u8[:]) -> f32, bool {
    let s = css_trim_ws(raw);
    guard s.len > 0 else { return 0.0, false; }
    if ascii_eq_ignore_case(s, "auto") { return 0.0, true; }
    var sl: i64 = -1;
    for i in s.len {
        if s[i] == '/' { sl = i; break; }
    }
    if sl >= 0 {
        var left_s = css_trim_ws(s[0..sl]);
        if left_s.len > 5 && ascii_eq_ignore_case(left_s[0..4], "auto") && is_ascii_whitespace(left_s[4]) {
            left_s = css_trim_ws(left_s[4..left_s.len]);
        }
        var right_s = css_trim_ws(s[sl + 1..s.len]);
        if right_s.len > 5 && ascii_eq_ignore_case(right_s[right_s.len - 4..right_s.len], "auto")
            && is_ascii_whitespace(right_s[right_s.len - 5])
        {
            right_s = css_trim_ws(right_s[0..right_s.len - 4]);
        }
        let w, wok = parse_css_number(left_s);
        let h, hok = parse_css_number(right_s);
        guard wok && hok && w > 0.0 && h > 0.0 else { return 0.0, false; }
        return w / h, true;
    }
    var num_s = s;
    if num_s.len > 5 && ascii_eq_ignore_case(num_s[0..4], "auto") && is_ascii_whitespace(num_s[4]) {
        num_s = css_trim_ws(num_s[4..num_s.len]);
    }
    let v, ok = parse_css_number(num_s);
    guard ok && v > 0.0 else { return 0.0, false; }
    return v, true;
}

fn parse_css_object_fit(raw: const u8[:]) -> CssObjectFit, bool {
    let s = css_trim_ws(raw);
    if ascii_eq_ignore_case(s, "fill") { return CssObjectFit.Fill, true; }
    if ascii_eq_ignore_case(s, "contain") { return CssObjectFit.Contain, true; }
    if ascii_eq_ignore_case(s, "cover") { return CssObjectFit.Cover, true; }
    if ascii_eq_ignore_case(s, "none") { return CssObjectFit.None, true; }
    if ascii_eq_ignore_case(s, "scale-down") { return CssObjectFit.ScaleDown, true; }
    return CssObjectFit.Fill, false;
}

// Detects screen-reader-only zero-area clip declarations (`clip: rect(0,0,0,0)`,
// `clip: rect(1px,1px,1px,1px)`, `clip-path: rect(0 0 0 0)`, `clip-path: inset(50%)`).
fn parse_css_clip_zero(raw: const u8[:]) -> bool, bool {
    let s = css_trim_ws(raw);
    guard s.len > 0 else { return false, false; }
    if ascii_eq_ignore_case(s, "auto") || ascii_eq_ignore_case(s, "none") {
        return false, true;
    }
    if s.len >= 6 && ascii_eq_ignore_case(s[0..5], "rect(") && s[s.len - 1] == ')' {
        let inner = css_trim_ws(s[5..s.len - 1]);
        var tok = CssTokenizer { .. };
        init_css_tokenizer(tok);
        var vals: f32[4] = [0.0; 4];
        var cnt:  i64    = 0;
        while cnt < 4 {
            let k, err = css_next_non_ws(tok, inner);
            guard err == AnserError.Ok else { break; }
            if k == CssTokKind.Eof { break; }
            if k == CssTokKind.Comma { continue; }
            if k == CssTokKind.Number || k == CssTokKind.Dimension {
                vals[cnt] = tok.num_val;
                cnt += 1;
            } else {
                return false, true;
            }
        }
        if cnt == 4 {
            let empty_h = vals[2] <= vals[0] + 1.01;
            let empty_w = vals[1] <= vals[3] + 1.01;
            let all_zero = vals[0] == 0.0 && vals[1] == 0.0 && vals[2] == 0.0 && vals[3] == 0.0;
            return all_zero || (empty_h && empty_w), true;
        }
        return false, true;
    }
    if s.len >= 7 && ascii_eq_ignore_case(s[0..6], "inset(") && s[s.len - 1] == ')' {
        let inner = css_trim_ws(s[6..s.len - 1]);
        var tok = CssTokenizer { .. };
        init_css_tokenizer(tok);
        let k, err = css_next_non_ws(tok, inner);
        if err == AnserError.Ok && k == CssTokKind.Percentage && tok.num_val >= 50.0 {
            return true, true;
        }
        return false, true;
    }
    return false, true;
}

fn parse_css_grid_auto_flow(raw: const u8[:]) -> CssGridAutoFlow, bool {
    let s = css_trim_ws(raw);
    guard s.len > 0 else { return CssGridAutoFlow.Row, false; }
    var ts: i64[16] = [0; 16];
    var te: i64[16] = [0; 16];
    let n = css_split_value_tokens(s, ts, te);
    guard n >= 1 && n <= 2 else { return CssGridAutoFlow.Row, false; }
    var dir = CssGridAutoFlow.Row;
    var saw_dir = false;
    var saw_dense = false;
    for i in n {
        let tk = s[ts[i]..te[i]];
        if ascii_eq_ignore_case(tk, "row") && !saw_dir {
            dir = CssGridAutoFlow.Row;
            saw_dir = true;
        } else if ascii_eq_ignore_case(tk, "column") && !saw_dir {
            dir = CssGridAutoFlow.Column;
            saw_dir = true;
        } else if ascii_eq_ignore_case(tk, "dense") && !saw_dense {
            saw_dense = true;
        } else {
            return CssGridAutoFlow.Row, false;
        }
    }
    return dir, true;
}

fn css_parse_transform_len(
    raw:        const u8[:],
    uctx:       UnitCtx,
    calc_nodes: CalcNode[>..]&,
) -> f32, f32, bool {
    let s = css_trim_ws(raw);
    guard s.len > 0 else { return 0.0, 0.0, false; }
    let fnum, funit, fpct, fok = css_fast_parse_num_unit(s);
    if fok {
        if fpct { return 0.0, fnum, true; }
        if funit.len == 0 {
            if fnum == 0.0 { return 0.0, 0.0, true; }
            return 0.0, 0.0, false;
        }
        let px, uok = css_unit_to_px(fnum, funit, uctx);
        if uok { return px, 0.0, true; }
        return 0.0, 0.0, false;
    }
    let l, ok = parse_css_length(s, uctx, calc_nodes);
    guard ok else { return 0.0, 0.0, false; }
    if l.kind == LengthKind.Px { return l.val, 0.0, true; }
    if l.kind == LengthKind.Percent { return 0.0, l.pct, true; }
    if l.kind == LengthKind.CalcLinear { return l.val, l.pct, true; }
    return 0.0, 0.0, false;
}

// Parses CSS `transform` translate/scale functions into a compact `CssTransform`.
fn parse_css_transform(
    raw:        const u8[:],
    uctx:       UnitCtx,
    calc_nodes: CalcNode[>..]&,
) -> CssTransform, bool {
    let s = css_trim_ws(raw);
    var out = CssTransform { .. };
    guard s.len > 0 else { return out, false; }
    if ascii_eq_ignore_case(s, "none") { return out, true; }

    let slen = s.len;
    var pos: i64 = 0;
    var any = false;
    while pos < slen {
        while pos < slen && is_ascii_whitespace(s[pos]) { pos += 1; }
        if pos >= slen { break; }
        let fn_start = pos;
        while pos < slen && s[pos] != '(' && !is_ascii_whitespace(s[pos]) { pos += 1; }
        guard pos < slen && s[pos] == '(' else { break; }
        let fname = s[fn_start..pos];
        pos += 1;
        let arg_start = pos;
        var depth: i64 = 1;
        while pos < slen && depth > 0 {
            if s[pos] == '(' { depth += 1; }
            else if s[pos] == ')' { depth -= 1; }
            if depth > 0 { pos += 1; }
        }
        guard depth == 0 else { break; }
        let arg_str = s[arg_start..pos];
        pos += 1;

        var cs: i64[16] = [0; 16];
        var ce: i64[16] = [0; 16];
        let n = css_split_top_commas(arg_str, cs, ce);
        if ascii_eq_ignore_case(fname, "translatex") && n >= 1 {
            let px, pct, ok = css_parse_transform_len(arg_str[cs[0]..ce[0]], uctx, calc_nodes);
            if ok { out.tx_px += px; out.tx_pct += pct; any = true; }
        } else if ascii_eq_ignore_case(fname, "translatey") && n >= 1 {
            let px, pct, ok = css_parse_transform_len(arg_str[cs[0]..ce[0]], uctx, calc_nodes);
            if ok { out.ty_px += px; out.ty_pct += pct; any = true; }
        } else if (ascii_eq_ignore_case(fname, "translate") || ascii_eq_ignore_case(fname, "translate3d"))
            && n >= 1
        {
            let px0, pct0, ok0 = css_parse_transform_len(arg_str[cs[0]..ce[0]], uctx, calc_nodes);
            if ok0 { out.tx_px += px0; out.tx_pct += pct0; any = true; }
            if n >= 2 {
                let px1, pct1, ok1 = css_parse_transform_len(arg_str[cs[1]..ce[1]], uctx, calc_nodes);
                if ok1 { out.ty_px += px1; out.ty_pct += pct1; any = true; }
            }
        } else if (ascii_eq_ignore_case(fname, "scale")
            || ascii_eq_ignore_case(fname, "scalex")
            || ascii_eq_ignore_case(fname, "scaley")) && n >= 1
        {
            let sv, sok = parse_css_number(arg_str[cs[0]..ce[0]]);
            if sok {
                any = true;
                if sv == 0.0 { out.scale_zero = true; }
            }
            if n >= 2 {
                let sv2, sok2 = parse_css_number(arg_str[cs[1]..ce[1]]);
                if sok2 && sv2 == 0.0 { out.scale_zero = true; }
            }
        } else if (ascii_eq_ignore_case(fname, "rotate") || ascii_eq_ignore_case(fname, "rotatez"))
            && n >= 1
        {
            let deg, dok = parse_css_rotate_deg(arg_str[cs[0]..ce[0]]);
            if dok {
                out.rotate_deg += deg;
                any = true;
            }
        }
    }
    return out, any;
}

// Parses a CSS `<angle>` token (`deg`, `turn`, `grad`, `rad`, or unitless `0`)
// into degrees. Returns `(degrees, ok)`.
//
// Example:
//   raw = "90deg" -> returns 90.0, true
//   raw = "0.5turn" -> returns 180.0, true
fn parse_css_rotate_deg(raw: const u8[:]) -> f32, bool {
    let fnum, u, fpct, fok = css_fast_parse_num_unit(css_trim_ws(raw));
    guard fok && !fpct else { return 0.0, false; }
    if u.len == 0 && fnum == 0.0 { return 0.0, true; }
    if ascii_eq_ignore_case(u, "deg") { return fnum, true; }
    if ascii_eq_ignore_case(u, "turn") { return fnum * 360.0, true; }
    if ascii_eq_ignore_case(u, "grad") { return fnum * 0.9, true; }
    if ascii_eq_ignore_case(u, "rad") { return fnum * 57.2957795, true; }
    return 0.0, false;
}

fn css_parse_grad_angle(raw: const u8[:]) -> f32, bool {
    let s = css_trim_ws(raw);
    if ascii_eq_ignore_case(s, "to top") { return 0.0, true; }
    if ascii_eq_ignore_case(s, "to right") { return 90.0, true; }
    if ascii_eq_ignore_case(s, "to bottom") { return 180.0, true; }
    if ascii_eq_ignore_case(s, "to left") { return 270.0, true; }
    if ascii_eq_ignore_case(s, "to top right") || ascii_eq_ignore_case(s, "to right top") { return 45.0, true; }
    if ascii_eq_ignore_case(s, "to bottom right") || ascii_eq_ignore_case(s, "to right bottom") { return 135.0, true; }
    if ascii_eq_ignore_case(s, "to bottom left") || ascii_eq_ignore_case(s, "to left bottom") { return 225.0, true; }
    if ascii_eq_ignore_case(s, "to top left") || ascii_eq_ignore_case(s, "to left top") { return 315.0, true; }

    let fnum, u, fpct, fok = css_fast_parse_num_unit(s);
    guard fok && !fpct && u.len > 0 else { return 180.0, false; }
    if ascii_eq_ignore_case(u, "deg") { return fnum, true; }
    if ascii_eq_ignore_case(u, "turn") { return fnum * 360.0, true; }
    if ascii_eq_ignore_case(u, "grad") { return fnum * 0.9, true; }
    if ascii_eq_ignore_case(u, "rad") { return fnum * 57.2957795, true; }
    return 180.0, false;
}

fn css_gradient_fill_stops(out: CssGradient&, has_pos: bool[8]&, cnt: i64) {
    if !has_pos[0] { out.stop_pos[0] = 0.0; has_pos[0] = true; }
    if !has_pos[cnt - 1] { out.stop_pos[cnt - 1] = 1.0; has_pos[cnt - 1] = true; }
    var i: i64 = 0;
    while i < cnt {
        if !has_pos[i] {
            var j = i + 1;
            while j < cnt && !has_pos[j] { j += 1; }
            let p_lo = out.stop_pos[i - 1];
            let p_hi = out.stop_pos[j];
            let steps: f32 = j - (i - 1);
            for k in i..j {
                out.stop_pos[k] = p_lo + (p_hi - p_lo) * ((k - (i - 1)) / steps);
                has_pos[k] = true;
            }
            i = j;
        }
        i += 1;
    }
    out.stop_count = cnt as! u8;
}

// Parses a `linear-gradient(...)` or `radial-gradient(...)` expression into up to 8 RGBA stops.
//
// Example:
//   raw = "linear-gradient(to right, #000, #fff)" -> stop_count = 2, true
fn parse_css_gradient(raw: const u8[:], prefers_dark: bool = false) -> CssGradient, bool {
    let s = css_trim_ws(raw);
    var out = CssGradient { .. };
    var inner_start: i64 = 0;
    if s.len > 17 && ascii_eq_ignore_case(s[0..16], "linear-gradient(") {
        out.is_radial = false;
        inner_start = 16;
    } else if s.len > 17 && ascii_eq_ignore_case(s[0..16], "radial-gradient(") {
        out.is_radial = true;
        inner_start = 16;
    } else {
        return out, false;
    }
    let slen = s.len;
    var depth: i64 = 1;
    var p = inner_start;
    while p < slen && depth > 0 {
        if s[p] == '(' { depth += 1; } else if s[p] == ')' { depth -= 1; }
        if depth > 0 { p += 1; }
    }
    guard depth == 0 && p > inner_start else { return out, false; }
    let inner = s[inner_start..p];
    var cs: i64[16] = [0; 16];
    var ce: i64[16] = [0; 16];
    let n = css_split_top_commas(inner, cs, ce);
    guard n >= 2 else { return out, false; }
    var start_idx: i64 = 0;
    if !out.is_radial {
        let ang, aok = css_parse_grad_angle(inner[cs[0]..ce[0]]);
        if aok { out.angle_deg = ang; start_idx = 1; }
    } else {
        let _, _, _, cok = css_parse_mix_arg(inner[cs[0]..ce[0]], prefers_dark, 0);
        if !cok { start_idx = 1; }
    }
    var has_pos: bool[8] = [false; 8];
    var cnt:     i64     = 0;
    for i in start_idx..n {
        if cnt >= 8 { break; }
        let seg = css_trim_ws(inner[cs[i]..ce[i]]);
        if seg.len == 0 { continue; }
        let col, pct, hp, ok = css_parse_mix_arg(seg, prefers_dark, 0);
        if !ok { continue; }
        out.stop_rgba[cnt] = if col.kind == ColorKind.Rgba { col.rgba } else { 0 };
        if hp {
            var p0 = pct / 100.0;
            if p0 < 0.0 { p0 = 0.0; } else if p0 > 1.0 { p0 = 1.0; }
            out.stop_pos[cnt] = p0;
            has_pos[cnt] = true;
        }
        cnt += 1;
    }
    guard cnt >= 2 else { return out, false; }
    css_gradient_fill_stops(out, has_pos, cnt);
    return out, true;
}
