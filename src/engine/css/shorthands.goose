// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 The Anser Contributors

// CSS shorthand parsers: 4-side box lengths, border, font, grid tracks, and box-shadow.

import std;
import base.character_encoding.utf8;
import base.limits;
import engine.document.atoms;
import engine.css.tokenizer;
import engine.css.values;
import engine.css.color;
import engine.css.length;
import engine.css.keywords;
import engine.css.style_types;

// Splits `raw` into top-level whitespace-separated tokens, keeping parenthesized
// functions (`calc(...)`, `rgb(...)`) and quoted strings intact.
fn css_split_value_tokens(
    raw:    const u8[:],
    starts: i64[16]&,
    ends:   i64[16]&,
) -> i64 {
    let rlen = raw.len;
    var count: i64 = 0;
    var p:     i64 = 0;
    while p < rlen && count < 16 {
        while p < rlen && is_ascii_whitespace(raw[p]) { p += 1; }
        if p >= rlen { break; }
        let s0 = p;
        var pdepth: i64 = 0;
        while p < rlen {
            let b = raw[p];
            if b == '"' || b == '\'' {
                let q = b;
                p += 1;
                while p < rlen {
                    if raw[p] == '\\' {
                        p += 1;
                        if p < rlen { p += 1; }
                        continue;
                    }
                    if raw[p] == q { p += 1; break; }
                    p += 1;
                }
                continue;
            }
            if b == '(' { pdepth += 1; }
            else if b == ')' && pdepth > 0 { pdepth -= 1; }
            else if pdepth == 0 && is_ascii_whitespace(b) { break; }
            p += 1;
        }
        if p > s0 {
            starts[count] = s0;
            ends[count] = p;
            count += 1;
        }
    }
    return count;
}

fn css_parse_box_4_lengths(
    raw:        const u8[:],
    uctx:       UnitCtx,
    calc_nodes: CalcNode[>..]&,
    out_t:      CssLength&,
    out_r:      CssLength&,
    out_b:      CssLength&,
    out_l:      CssLength&,
) -> bool {
    var ts: i64[16] = [0; 16];
    var te: i64[16] = [0; 16];
    let n = css_split_value_tokens(raw, ts, te);
    guard n >= 1 && n <= 4 else { return false; }

    var vals: CssLength[4] = [CssLength { .. }; 4];
    for i in n {
        let l, ok = parse_css_length(raw[ts[i]..te[i]], uctx, calc_nodes);
        guard ok else { return false; }
        vals[i] = l;
    }
    if n == 1 {
        out_t = vals[0];
        out_r = vals[0];
        out_b = vals[0];
        out_l = vals[0];
    } else if n == 2 {
        out_t = vals[0];
        out_b = vals[0];
        out_r = vals[1];
        out_l = vals[1];
    } else if n == 3 {
        out_t = vals[0];
        out_r = vals[1];
        out_l = vals[1];
        out_b = vals[2];
    } else {
        out_t = vals[0];
        out_r = vals[1];
        out_b = vals[2];
        out_l = vals[3];
    }
    return true;
}

fn css_parse_border_shorthand(
    raw:        const u8[:],
    uctx:       UnitCtx,
    calc_nodes: CalcNode[>..]&,
    w_out:      f32&,
    s_out:      CssBorderStyle&,
    c_out:      CssColor&,
) -> bool {
    var ts: i64[16] = [0; 16];
    var te: i64[16] = [0; 16];
    let n = css_split_value_tokens(raw, ts, te);
    guard n >= 1 && n <= 3 else { return false; }

    var w: f32 = 3.0;
    var has_w = false;
    var st = CssBorderStyle.None;
    var has_s = false;
    var col = CssColor { kind: ColorKind.CurrentColor };
    var has_c = false;

    for i in n {
        let tok = raw[ts[i]..te[i]];
        if !has_s {
            let bst, sok = parse_css_border_style(tok);
            if sok { st = bst; has_s = true; continue; }
        }
        if !has_w {
            let bw, wok = parse_css_border_width(tok, uctx, calc_nodes);
            if wok { w = bw; has_w = true; continue; }
        }
        if !has_c {
            let bc, cok = parse_css_color(tok, uctx.prefers_dark);
            if cok { col = bc; has_c = true; continue; }
        }
        return false;
    }
    w_out = if st == CssBorderStyle.None || st == CssBorderStyle.Hidden { 0.0 } else { w };
    s_out = st;
    c_out = col;
    return true;
}

struct ParsedFontShorthand {
    ok:               bool         = false,
    font_size_px:     f32          = 16.0,
    font_weight:      u16          = 400,
    font_style:       CssFontStyle = CssFontStyle.Normal,
    line_height:      f32          = 1.2,
    lh_is_px:         bool         = false,
    font_monospace:   bool         = false,
    font_serif:       bool         = false,
    font_family_hash: u32          = 0,
}

fn css_font_shorthand_fill_family(out: ParsedFontShorthand&, fam_raw: const u8[:]) {
    let mono, mok = parse_css_font_family_mono(fam_raw);
    if mok {
        out.font_monospace = mono;
        let ser, sok = parse_css_font_family_serif(fam_raw);
        out.font_serif = if mono { false } else if sok { ser } else { false };
    }
    out.font_family_hash = parse_css_font_family_hash(fam_raw);
}

fn css_parse_line_height_val(
    raw:          const u8[:],
    font_size_px: f32,
    uctx:         UnitCtx,
    calc_nodes:   CalcNode[>..]&,
) -> f32, bool, bool {
    let s = css_trim_ws(raw);
    guard s.len > 0 else { return 1.2, false, false; }
    if ascii_eq_ignore_case(s, "normal") {
        return 1.2, false, true;
    }
    let n, nok = parse_css_number(s);
    if nok && n >= 0.0 {
        return n, false, true;
    }
    var luctx = uctx;
    luctx.font_size_px = font_size_px;
    let l, lok = parse_css_length(s, luctx, calc_nodes);
    if lok && l.kind == LengthKind.Px && l.val >= 0.0 {
        return l.val, true, true;
    }
    if lok && l.kind == LengthKind.Percent && l.pct >= 0.0 {
        return font_size_px * l.pct / 100.0, true, true;
    }
    return 1.2, false, false;
}

fn css_find_top_level_slash(tok: const u8[:]) -> i64 {
    var pdepth: i64 = 0;
    for i in tok.len {
        let b = tok[i];
        if b == '(' { pdepth += 1; }
        else if b == ')' && pdepth > 0 { pdepth -= 1; }
        else if b == '/' && pdepth == 0 { return i; }
    }
    return -1;
}

fn css_parse_font_shorthand(
    raw:           const u8[:],
    parent_weight: u16,
    parent_uctx:   UnitCtx,
    calc_nodes:    CalcNode[>..]&,
) -> ParsedFontShorthand {
    var ts: i64[16] = [0; 16];
    var te: i64[16] = [0; 16];
    let n = css_split_value_tokens(raw, ts, te);
    guard n >= 2 else { return ParsedFontShorthand { .. }; }

    var out = ParsedFontShorthand { .. };
    var i: i64 = 0;
    while i < n {
        let tok = raw[ts[i]..te[i]];
        let slash = css_find_top_level_slash(tok);
        if slash > 0 {
            let fs, fsok = parse_css_font_size(tok[0..slash], parent_uctx, calc_nodes);
            guard fsok else { return ParsedFontShorthand { .. }; }
            out.font_size_px = fs;
            let rhs = tok[slash + 1..tok.len];
            if rhs.len > 0 {
                guard i + 1 < n else { return ParsedFontShorthand { .. }; }
                let lh, is_px, lhok = css_parse_line_height_val(rhs, fs, parent_uctx, calc_nodes);
                guard lhok else { return ParsedFontShorthand { .. }; }
                out.line_height = lh;
                out.lh_is_px = is_px;
                css_font_shorthand_fill_family(out, raw[ts[i + 1]..raw.len]);
            } else {
                guard i + 2 < n else { return ParsedFontShorthand { .. }; }
                let lh, is_px, lhok = css_parse_line_height_val(
                    raw[ts[i + 1]..te[i + 1]],
                    fs,
                    parent_uctx,
                    calc_nodes,
                );
                guard lhok else { return ParsedFontShorthand { .. }; }
                out.line_height = lh;
                out.lh_is_px = is_px;
                css_font_shorthand_fill_family(out, raw[ts[i + 2]..raw.len]);
            }
            out.ok = true;
            return out;
        }

        if ascii_eq_ignore_case(tok, "normal") || ascii_eq_ignore_case(tok, "small-caps") {
            i += 1;
            continue;
        }
        let fst, fst_ok = parse_css_font_style(tok);
        if fst_ok {
            out.font_style = fst;
            i += 1;
            continue;
        }
        let fw, fw_ok = parse_css_font_weight(tok, parent_weight);
        if fw_ok {
            out.font_weight = fw;
            i += 1;
            continue;
        }

        let fs, fsok = parse_css_font_size(tok, parent_uctx, calc_nodes);
        guard fsok else { return ParsedFontShorthand { .. }; }
        out.font_size_px = fs;

        if i + 1 < n && raw[ts[i + 1]..te[i + 1]] == "/" {
            guard i + 3 < n else { return ParsedFontShorthand { .. }; }
            let lh, is_px, lhok = css_parse_line_height_val(
                raw[ts[i + 2]..te[i + 2]],
                fs,
                parent_uctx,
                calc_nodes,
            );
            guard lhok else { return ParsedFontShorthand { .. }; }
            out.line_height = lh;
            out.lh_is_px = is_px;
            css_font_shorthand_fill_family(out, raw[ts[i + 3]..raw.len]);
            out.ok = true;
            return out;
        }
        if i + 1 < n && raw[ts[i + 1]] == '/' {
            guard i + 2 < n else { return ParsedFontShorthand { .. }; }
            let lh_tok = raw[ts[i + 1] + 1..te[i + 1]];
            let lh, is_px, lhok = css_parse_line_height_val(lh_tok, fs, parent_uctx, calc_nodes);
            guard lhok else { return ParsedFontShorthand { .. }; }
            out.line_height = lh;
            out.lh_is_px = is_px;
            css_font_shorthand_fill_family(out, raw[ts[i + 2]..raw.len]);
            out.ok = true;
            return out;
        }
        guard i + 1 < n else { return ParsedFontShorthand { .. }; }
        css_font_shorthand_fill_family(out, raw[ts[i + 1]..raw.len]);
        out.ok = true;
        return out;
    }
    return ParsedFontShorthand { .. };
}

fn css_parse_track_atom(
    tok:        const u8[:],
    uctx:       UnitCtx,
    calc_nodes: CalcNode[>..]&,
) -> CssLength, bool {
    let s = css_trim_ws(tok);
    guard s.len > 0 else { return CssLength { .. }, false; }
    if ascii_eq_ignore_case(s, "min-content") {
        return CssLength { kind: LengthKind.MinContent, .. }, true;
    }
    if ascii_eq_ignore_case(s, "max-content") {
        return CssLength { kind: LengthKind.MaxContent, .. }, true;
    }
    if s.len > 12 && ascii_eq_ignore_case(s[0..12], "fit-content(") && s[s.len - 1] == ')' {
        return CssLength { kind: LengthKind.FitContent, .. }, true;
    }
    return parse_css_length(s, uctx, calc_nodes);
}

fn css_parse_single_track(
    tok:        const u8[:],
    uctx:       UnitCtx,
    calc_nodes: CalcNode[>..]&,
) -> CssLength, bool {
    let s = css_trim_ws(tok);
    guard s.len > 0 else { return CssLength { .. }, false; }
    if s.len > 7 && ascii_eq_ignore_case(s[0..7], "minmax(") && s[s.len - 1] == ')' {
        let inner = s[7..s.len - 1];
        var comma: i64 = -1;
        var pd:    i64 = 0;
        for i in inner.len {
            if inner[i] == '(' { pd += 1; }
            else if inner[i] == ')' && pd > 0 { pd -= 1; }
            else if inner[i] == ',' && pd == 0 { comma = i; break; }
        }
        guard comma > 0 && comma + 1 < inner.len else { return CssLength { .. }, false; }
        let min_s = css_trim_ws(inner[0..comma]);
        var max_tr, ok = css_parse_track_atom(inner[comma + 1..inner.len], uctx, calc_nodes);
        if ok && max_tr.kind == LengthKind.Px && max_tr.val > 0.0
            && (min_s == "0"
                || ascii_eq_ignore_case(min_s, "0px")
                || ascii_eq_ignore_case(min_s, "min-content")
                || ascii_eq_ignore_case(min_s, "auto"))
        {
            // Flag shrinkable `minmax(0, max_px)` tracks with `pct = 1.0`.
            max_tr.pct = 1.0;
        } else if ok && max_tr.kind == LengthKind.Fr {
            // Preserve definite px minimum of `minmax(min_px, Nfr)` in `pct`.
            let min_tr, min_ok = css_parse_track_atom(min_s, uctx, calc_nodes);
            if min_ok && min_tr.kind == LengthKind.Px && min_tr.val > 0.0 {
                max_tr.pct = min_tr.val;
            }
        }
        return max_tr, ok;
    }
    return css_parse_track_atom(s, uctx, calc_nodes);
}

// Splits a CSS Grid track list into track tokens while skipping `[line-name ...]`
// named grid line bracket groups (CSS Grid Level 1 §7.2).
fn css_split_grid_track_tokens(s: const u8[:], ts: i64[32]&, te: i64[32]&) -> i64 {
    let n = s.len;
    var p:   i64 = 0;
    var cnt: i64 = 0;
    while p < n && cnt < 32 {
        while p < n && is_ascii_whitespace(s[p]) { p += 1; }
        if p >= n { break; }
        if s[p] == '[' {
            p += 1;
            while p < n && s[p] != ']' { p += 1; }
            if p < n { p += 1; }
            continue;
        }
        let start = p;
        var pd: i64 = 0;
        while p < n {
            let b = s[p];
            if b == '(' { pd += 1; }
            else if b == ')' && pd > 0 { pd -= 1; }
            else if pd == 0 && (is_ascii_whitespace(b) || b == '[') { break; }
            p += 1;
        }
        if p > start {
            ts[cnt] = start;
            te[cnt] = p;
            cnt += 1;
        }
    }
    return cnt;
}

fn css_parse_grid_template(
    raw:         const u8[:],
    uctx:        UnitCtx,
    calc_nodes:  CalcNode[>..]&,
    grid_tracks: CssLength[>..]&,
) -> u32, u16, CssGridAutoRepeat, bool {
    let s = css_trim_ws(raw);
    guard s.len > 0 else { return 0, 0, CssGridAutoRepeat.None, false; }
    if ascii_eq_ignore_case(s, "none") {
        return 0, 0, CssGridAutoRepeat.None, true;
    }
    var ts: i64[32] = [0; 32];
    var te: i64[32] = [0; 32];
    let n = css_split_grid_track_tokens(s, ts, te);
    guard n >= 1 else { return 0, 0, CssGridAutoRepeat.None, false; }

    var parsed: CssLength[..64] = [];
    var auto_rep = CssGridAutoRepeat.None;
    for i in n {
        let tok = s[ts[i]..te[i]];
        if tok.len > 7 && ascii_eq_ignore_case(tok[0..7], "repeat(") && tok[tok.len - 1] == ')' {
            let inner = tok[7..tok.len - 1];
            var comma: i64 = -1;
            var pd:    i64 = 0;
            for j in inner.len {
                if inner[j] == '(' { pd += 1; }
                else if inner[j] == ')' && pd > 0 { pd -= 1; }
                else if inner[j] == ',' && pd == 0 { comma = j; break; }
            }
            guard comma > 0 && comma + 1 < inner.len else {
                return 0, 0, CssGridAutoRepeat.None, false;
            }
            let cnt_s = css_trim_ws(inner[0..comma]);
            let cnt_f, cnt_ok = parse_css_number(cnt_s);
            var rep_n: i64 = 1;
            if cnt_ok && cnt_f >= 1.0 {
                let raw_rep: i64 = if cnt_f < 64.0 { (cnt_f + 0.001) as! i64 } else { 64 };
                rep_n = if raw_rep > 64 { 64 } else { raw_rep };
            } else if ascii_eq_ignore_case(cnt_s, "auto-fill") {
                if n == 1 { auto_rep = CssGridAutoRepeat.AutoFill; }
            } else if ascii_eq_ignore_case(cnt_s, "auto-fit") {
                if n == 1 { auto_rep = CssGridAutoRepeat.AutoFit; }
            } else {
                return 0, 0, CssGridAutoRepeat.None, false;
            }
            let pat = css_trim_ws(inner[comma + 1..inner.len]);
            var pts: i64[32] = [0; 32];
            var pte: i64[32] = [0; 32];
            let pn = css_split_grid_track_tokens(pat, pts, pte);
            guard pn >= 1 && pn <= 32 else { return 0, 0, CssGridAutoRepeat.None, false; }
            var pat_tracks: CssLength[..32] = [];
            for pi in pn {
                let tr, ok = css_parse_single_track(pat[pts[pi]..pte[pi]], uctx, calc_nodes);
                guard ok else { return 0, 0, CssGridAutoRepeat.None, false; }
                if pat_tracks.len < 32 { pat_tracks.push(tr); }
            }
            for _ in rep_n {
                for pi in pat_tracks.len {
                    if parsed.len < 64 { parsed.push(pat_tracks[pi]); }
                }
            }
            continue;
        }
        let tr, ok = css_parse_single_track(tok, uctx, calc_nodes);
        guard ok else { return 0, 0, CssGridAutoRepeat.None, false; }
        if parsed.len < 64 { parsed.push(tr); }
    }
    guard parsed.len > 0 else { return 0, 0, CssGridAutoRepeat.None, false; }
    let start = grid_tracks.len as! u32;
    for i in parsed.len {
        grid_tracks.push(parsed[i]);
    }
    return start, parsed.len as! u16, auto_rep, true;
}

fn css_parse_grid_line_part(raw: const u8[:]) -> i32, u16, bool {
    let s = css_trim_ws(raw);
    guard s.len > 0 else { return 0, 0, false; }
    if ascii_eq_ignore_case(s, "auto") { return 0, 0, true; }
    var ts: i64[16] = [0; 16];
    var te: i64[16] = [0; 16];
    let n = css_split_value_tokens(s, ts, te);
    if n == 1 {
        let v, ok = parse_css_number(s[ts[0]..te[0]]);
        guard ok && v == v else { return 0, 0, false; }
        let clamped = if v > 10000.0 { 10000.0 } else if v < -10000.0 { -10000.0 } else { v };
        return clamped as! i32, 0, true;
    }
    if n == 2 && ascii_eq_ignore_case(s[ts[0]..te[0]], "span") {
        let v, ok = parse_css_number(s[ts[1]..te[1]]);
        guard ok && v >= 1.0 else { return 0, 0, false; }
        if !(v < 64.0) { return 0, 64, true; }
        var sp = (v + 0.001) as! i32;
        if sp > 64 { sp = 64; }
        return 0, sp as! u16, true;
    }
    return 0, 0, false;
}

fn css_parse_grid_shorthand(
    raw:       const u8[:],
    start_out: i32&,
    end_out:   i32&,
    span_out:  u16&,
) -> bool {
    let slash = css_find_top_level_slash(raw);
    if slash < 0 {
        let ln, sp, ok = css_parse_grid_line_part(raw);
        guard ok else { return false; }
        start_out = ln;
        end_out = 0;
        span_out = sp;
        return true;
    }
    let l1, sp1, ok1 = css_parse_grid_line_part(raw[0..slash]);
    let l2, sp2, ok2 = css_parse_grid_line_part(raw[slash + 1..raw.len]);
    guard ok1 && ok2 else { return false; }
    start_out = l1;
    end_out = l2;
    span_out = if sp2 > 0 { sp2 } else { sp1 };
    return true;
}

struct ParsedBoxShadowLayer {
    ok:        bool     = false,
    is_inset:  bool     = false,
    visible:   bool     = false,
    x_px:      f32      = 0.0,
    y_px:      f32      = 0.0,
    blur_px:   f32      = 0.0,
    spread_px: f32      = 0.0,
    color:     CssColor = CssColor { kind: ColorKind.CurrentColor },
}

// Parses a single layer of a CSS `box-shadow` list into offsets, blur, spread, color, and inset flag.
//
// Example:
//   layer = "inset 0 0 0 1px #03071214" -> is_inset = true, spread_px = 1.0, visible = true
fn css_parse_box_shadow_layer(
    layer:      const u8[:],
    uctx:       UnitCtx,
    calc_nodes: CalcNode[>..]&,
) -> ParsedBoxShadowLayer {
    var ts: i64[16] = [0; 16];
    var te: i64[16] = [0; 16];
    let n = css_split_value_tokens(layer, ts, te);
    guard n >= 2 else { return ParsedBoxShadowLayer { .. }; }

    var lens: f32[4] = [0.0; 4];
    var lcnt: i64    = 0;
    var col = CssColor { kind: ColorKind.CurrentColor };
    var has_col = false;
    var is_inset = false;
    for i in n {
        let tok = layer[ts[i]..te[i]];
        if ascii_eq_ignore_case(tok, "inset") {
            guard !is_inset else { return ParsedBoxShadowLayer { .. }; }
            is_inset = true;
            continue;
        }
        if !has_col {
            let c, cok = parse_css_color(tok, uctx.prefers_dark);
            if cok { col = c; has_col = true; continue; }
        }
        let l, lok = parse_css_length(tok, uctx, calc_nodes);
        if lok && l.kind == LengthKind.Px && lcnt < 4 {
            lens[lcnt] = l.val;
            lcnt += 1;
            continue;
        }
        return ParsedBoxShadowLayer { .. };
    }
    guard lcnt >= 2 else { return ParsedBoxShadowLayer { .. }; }
    guard lcnt < 3 || lens[2] >= 0.0 else { return ParsedBoxShadowLayer { .. }; }
    let blur = if lcnt >= 3 { lens[2] } else { 0.0 };
    let spread = if lcnt >= 4 { lens[3] } else { 0.0 };
    let transparent_col = col.kind == ColorKind.Transparent
        || (col.kind == ColorKind.Rgba && (col.rgba & 0xFF) == 0);
    let zero_geom = lens[0] == 0.0 && lens[1] == 0.0 && blur == 0.0 && spread == 0.0;
    return ParsedBoxShadowLayer {
        ok:        true,
        is_inset:  is_inset,
        visible:   !transparent_col && !zero_geom,
        x_px:      lens[0],
        y_px:      lens[1],
        blur_px:   blur,
        spread_px: spread,
        color:     col,
    };
}

// Parses a comma-separated CSS `box-shadow` list (CSS Backgrounds Level 3 §7.1),
// recording the topmost visible outer shadow and topmost visible `inset` shadow.
//
// Example:
//   raw = "0 0 #0000, inset 0 0 0 1px #03071214" -> sets has_inset_shadow = true, spread = 1.0
fn css_parse_box_shadow(
    raw:        const u8[:],
    uctx:       UnitCtx,
    calc_nodes: CalcNode[>..]&,
    dst:        ComputedStyle&,
) -> bool {
    let s = css_trim_ws(raw);
    guard s.len > 0 else { return false; }
    if ascii_eq_ignore_case(s, "none") {
        dst.has_box_shadow = false;
        dst.has_inset_shadow = false;
        return true;
    }
    var cs: i64[16] = [0; 16];
    var ce: i64[16] = [0; 16];
    let n = css_split_top_commas(s, cs, ce);
    guard n >= 1 else { return false; }

    var outer = ParsedBoxShadowLayer { .. };
    var inset = ParsedBoxShadowLayer { .. };
    for li in n {
        let layer = css_trim_ws(s[cs[li]..ce[li]]);
        guard layer.len > 0 else { return false; }
        let parsed = css_parse_box_shadow_layer(layer, uctx, calc_nodes);
        guard parsed.ok else { return false; }
        if !parsed.visible { continue; }
        if parsed.is_inset {
            if !inset.visible { inset = parsed; }
        } else if !outer.visible {
            outer = parsed;
        }
    }
    dst.has_box_shadow = outer.visible;
    dst.box_shadow_x_px = outer.x_px;
    dst.box_shadow_y_px = outer.y_px;
    dst.box_shadow_blur_px = outer.blur_px;
    dst.box_shadow_spread_px = outer.spread_px;
    dst.box_shadow_color = outer.color;
    dst.has_inset_shadow = inset.visible;
    dst.inset_shadow_x_px = inset.x_px;
    dst.inset_shadow_y_px = inset.y_px;
    dst.inset_shadow_blur_px = inset.blur_px;
    dst.inset_shadow_spread_px = inset.spread_px;
    dst.inset_shadow_color = inset.color;
    return true;
}

// Parses the CSS `list-style` shorthand, updating `dst.list_style_type`.
//
// Example:
//   raw = "none outside" -> sets dst.list_style_type = CssListStyleType.None, returns true
fn css_parse_list_style_shorthand(raw: const u8[:], dst: ComputedStyle&) -> bool {
    var ts: i64[16] = [0; 16];
    var te: i64[16] = [0; 16];
    let cnt = css_split_value_tokens(raw, ts, te);
    guard cnt >= 1 && cnt <= 3 else { return false; }
    var saw_none = false;
    var matched = false;
    var res = CssListStyleType.Disc;
    for i in cnt {
        let tk = raw[ts[i]..te[i]];
        if ascii_eq_ignore_case(tk, "inside") || ascii_eq_ignore_case(tk, "outside") {
            continue;
        }
        let _, uok = parse_css_url(tk);
        if uok { continue; }
        let lv, lok = parse_css_list_style_type(tk);
        guard lok else { return false; }
        if lv == CssListStyleType.None {
            saw_none = true;
        } else {
            res = lv;
            matched = true;
        }
    }
    if matched {
        dst.list_style_type = res;
    } else if saw_none {
        dst.list_style_type = CssListStyleType.None;
    }
    return true;
}

// Extracts the first `url(...)` source inside a CSS `mask` / `mask-image` value.
//
// Example:
//   raw = "url(icon.svg) no-repeat" -> returns "icon.svg", true
fn css_parse_mask_url(raw: const u8[:]) -> const u8[:], bool {
    let s = css_trim_ws(raw);
    guard s.len >= 5 else { return "", false; }
    for i in s.len - 4 {
        if ascii_eq_ignore_case(s[i..i + 4], "url(") {
            return parse_css_url(s[i..s.len]);
        }
    }
    return "", false;
}

// Matches case-sensitive area names, including when two names share a hash.
fn grid_area_index(template: const u8[:], areas: const GridAreaDef[:], name: const u8[:]) -> i64 {
    let hash = fnv1a_bytes(name);
    for index in areas.len {
        let area = areas[index];
        let start = area.name_offset as i64;
        if area.name_hash == hash && template[start..start + area.name_length] == name {
            return index;
        }
    }
    return -1;
}

// CSS Grid 1 §7.3. Tokenize quoted rows into bounded layout scratch.
// Reject ragged rows and non-rectangles before committing any declaration.
fn parse_grid_area_map(template: const u8[:], areas: GridAreaDef[..32]&) -> i64, i64, bool {
    var counts: u16[32] = [0; 32];
    var rows: u16 = 0;
    var columns: u16 = 0;
    var position: i64 = 0;
    while position < template.len {
        let quote = template[position];
        if css_is_ws(quote) { position += 1; continue; }
        guard (quote == '\'' || quote == '"') && rows < 64 else { return 0, 0, false; }
        position += 1;
        rows += 1;
        var column: u16 = 0;
        while position < template.len && template[position] != quote {
            if css_is_ws(template[position]) { position += 1; continue; }
            guard column < 32 else { return 0, 0, false; }
            column += 1;
            if template[position] == '.' {
                while position < template.len && template[position] == '.' { position += 1; }
                continue;
            }
            let start = position;
            while position < template.len && css_is_ident_byte(template[position]) { position += 1; }
            guard position > start else { return 0, 0, false; }
            let name = template[start..position];
            var index = grid_area_index(template, areas[..], name);
            if index < 0 {
                guard areas.len < 32 else { return 0, 0, false; }
                index = areas.len;
                areas.push(GridAreaDef {
                    name_hash: fnv1a_bytes(name), name_offset: start as u32,
                    name_length: name.len as u32, row_start: rows, col_start: column, ..
                });
            }
            let area .= areas[index];
            guard column >= area.col_start else { return 0, 0, false; }
            let width = column - area.col_start + 1;
            if width > area.col_span { area.col_span = width; }
            area.row_span = rows - area.row_start + 1;
            counts[index] += 1;
        }
        guard position < template.len && column > 0 else { return 0, 0, false; }
        if rows > 1 && column != columns { return 0, 0, false; }
        columns = column;
        position += 1;
    }
    for index in areas.len {
        let area = areas[index];
        if counts[index] != area.row_span * area.col_span { return 0, 0, false; }
    }
    return columns, rows, rows > 0;
}

// Append only a complete, validated map to the typed style tree.
fn css_parse_grid_template_areas(
    raw:        const u8[:],
    grid_areas: GridAreaDef[>..]&,
) -> u32, u16, bool {
    let s = css_trim_ws(raw);
    let n = s.len;
    guard n > 0 else { return 0, 0, false; }
    if ascii_eq_ignore_case(s, "none") { return 0, 0, true; }

    var defs: GridAreaDef[..32] = [];
    let _, _, valid = parse_grid_area_map(s, defs);
    guard valid else { return 0, 0, false; }
    let start = grid_areas.len as! u32;
    for i in defs.len {
        grid_areas.push(defs[i]);
    }
    return start, defs.len as! u16, true;
}

fn css_parse_grid_area_decl(raw: const u8[:], dst: ComputedStyle&) -> bool {
    let s = css_trim_ws(raw);
    guard s.len > 0 else { return false; }
    let slash = css_find_top_level_slash(s);
    if slash < 0 {
        let _, _, line_ok = css_parse_grid_line_part(s);
        if line_ok {
            dst.grid_area_hash = 0;
            return css_parse_grid_shorthand(s, dst.grid_row_start, dst.grid_row_end, dst.grid_row_span);
        }
        var is_ws = false;
        for b in s {
            if is_ascii_whitespace(b) { is_ws = true; break; }
        }
        guard !is_ws else { return false; }
        dst.grid_area_hash = fnv1a_bytes(s);
        return true;
    }

    let p0 = css_trim_ws(s[0..slash]);
    let rest1 = s[slash + 1..s.len];
    let sl2 = css_find_top_level_slash(rest1);
    let p1 = if sl2 < 0 { css_trim_ws(rest1) } else { css_trim_ws(rest1[0..sl2]) };
    let r1, rsp, ok1 = css_parse_grid_line_part(p0);
    let c1, csp, ok2 = css_parse_grid_line_part(p1);
    guard ok1 && ok2 else { return false; }
    dst.grid_area_hash = 0;
    dst.grid_row_start = r1;
    dst.grid_row_span = rsp;
    dst.grid_col_start = c1;
    dst.grid_col_span = csp;
    if sl2 >= 0 {
        let rest2 = rest1[sl2 + 1..rest1.len];
        let sl3 = css_find_top_level_slash(rest2);
        let p2 = if sl3 < 0 { css_trim_ws(rest2) } else { css_trim_ws(rest2[0..sl3]) };
        let r2, rsp2, ok3 = css_parse_grid_line_part(p2);
        if ok3 {
            dst.grid_row_end = r2;
            if rsp2 > 0 { dst.grid_row_span = rsp2; }
        }
        if sl3 >= 0 {
            let p3 = css_trim_ws(rest2[sl3 + 1..rest2.len]);
            let c2, csp2, ok4 = css_parse_grid_line_part(p3);
            if ok4 {
                dst.grid_col_end = c2;
                if csp2 > 0 { dst.grid_col_span = csp2; }
            }
        }
    }
    return true;
}
