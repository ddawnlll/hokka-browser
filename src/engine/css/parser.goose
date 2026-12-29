// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 The Anser Contributors

// Iterative CSS stylesheet, @media/@layer/@supports/@import, declaration list parser,
// and document style source collector (`root struct StyleSheet`).

import std;
import base.character_encoding.utf8;
import base.limits;
import engine.document.types;
import engine.html.tags;
import engine.document.atoms;
import engine.dom.tree;
import engine.html.dom;
import engine.css.selector_parser;
import engine.css.tokenizer;
import engine.css.values;
import engine.css.color;
import engine.css.length;
import engine.css.keywords;

const LAYER_UNLAYERED: u32 = 0xFFFFFFFF;
const MAX_BLOCK_DEPTH: i64 = 32;
const MAX_COND_DEPTH:  i64 = 16;
const MAX_NEST_DEPTH:  i64 = 16;

struct Viewport {
    width_px:               f32           = 1280.0,
    height_px:              f32           = 800.0,
    prefers_dark:           bool          = false,
    prefers_reduced_motion: bool          = false,
    scripting:              ScriptingMode = ScriptingMode.Disabled,
}

enum CssOrigin {
    UserAgent,
    Author,
}

struct CssContainerCond {
    name_hash:  u32 = 0,
    cond_start: u32 = 0,
    cond_len:   u32 = 0,
    parent_idx: i32 = -1,
}

struct ParsedCssRule {
    sel_start:     u32       = 0,
    sel_len:       u32       = 0,
    decl_start:    u32       = 0,
    decl_len:      u32       = 0,
    layer_id:      u32       = LAYER_UNLAYERED,
    container_idx: i32       = -1,
    origin:        CssOrigin = CssOrigin.Author,
    order:         u32       = 0,
}

struct CssDecl {
    prop:              CssProp = CssProp.Unknown,
    custom_name_start: u32     = 0,
    custom_name_len:   u32     = 0,
    val_off:         u32     = 0,
    val_len:           u32     = 0,
    important:         bool    = false,
    has_var:           bool    = false,
    wide:              CssWide = CssWide.None,
}

struct CssLayer {
    name_start: u32 = 0,
    name_len:   u32 = 0,
    id:         u32 = 0,
}

struct CssImport {
    url_start:   u32  = 0,
    url_len:     u32  = 0,
    media_start: u32  = 0,
    media_len:   u32  = 0,
    layer_start: u32  = 0,
    layer_len:   u32  = 0,
    has_layer:   bool = false,
}

enum StyleSourceKind {
    InlineStyleTag,
    ExternalLink,
}

struct StyleSource {
    kind:    StyleSourceKind = StyleSourceKind.InlineStyleTag,
    node_id: u32             = NONE_U32,
}

struct CssRegisteredProp {
    name_start:  u32  = 0,
    name_len:    u32  = 0,
    val_off:   u32  = 0,
    val_len:     u32  = 0,
    has_initial: bool = false,
    inherits:    bool = true,
}

root struct StyleSheet {
    limits:          SandboxLimits          = SandboxLimits { .. },
    next_order:      u32                    = 0,
    anon_layer_seq:  u32                    = 0,
    rules:           ParsedCssRule[>..]           = [],
    decls:           CssDecl[>..]           = [],
    layers:          CssLayer[>..]          = [],
    container_conds: CssContainerCond[>..]  = [],
    imports:         CssImport[>..]         = [],
    font_faces:      CssFontFace[>..]       = [],
    reg_props:       CssRegisteredProp[>..] = [],
    raw_buf:         u8[>..]                = [],
}

fn init_stylesheet(sheet: StyleSheet&, limits: SandboxLimits = SandboxLimits { .. }) {
    sheet.limits = limits;
    sheet.next_order = 0;
    sheet.anon_layer_seq = 0;
    if sheet.rules.len > 0 { sheet.rules.clear(); }
    if sheet.decls.len > 0 { sheet.decls.clear(); }
    if sheet.layers.len > 0 { sheet.layers.clear(); }
    if sheet.container_conds.len > 0 { sheet.container_conds.clear(); }
    if sheet.imports.len > 0 { sheet.imports.clear(); }
    if sheet.font_faces.len > 0 { sheet.font_faces.clear(); }
    if sheet.reg_props.len > 0 { sheet.reg_props.clear(); }
    if sheet.raw_buf.len > 0 { sheet.raw_buf.clear(); }
}

fn sheet_raw_slice(sheet: const StyleSheet&, start: u32, slen: u32) -> const u8[:] {
    let s: i64 = start;
    let e = s + slen;
    guard s >= 0 && s <= e && e <= sheet.raw_buf.len else { return ""; }
    return sheet.raw_buf[s..e];
}

fn sheet_push_raw(sheet: StyleSheet&, data: const u8[:]) -> u32, u32, AnserError {
    let max_b: i64 = sheet.limits.max_css_bytes;
    guard sheet.raw_buf.len + data.len <= max_b else {
        return 0, 0, AnserError.CssLimitExceeded;
    }
    let st = sheet.raw_buf.len as! u32;
    if data.len > 0 { sheet.raw_buf.append(data); }
    return st, data.len as! u32, AnserError.Ok;
}

fn sheet_intern_layer_single(sheet: StyleSheet&, name: const u8[:]) -> u32, AnserError {
    for i in sheet.layers.len {
        let lay = sheet.layers[i];
        if lay.name_len == name.len && sheet_raw_slice(sheet, lay.name_start, lay.name_len) == name
        {
            return lay.id, AnserError.Ok;
        }
    }
    let ns, nl, err = sheet_push_raw(sheet, name);
    guard err == AnserError.Ok else { return LAYER_UNLAYERED, err; }
    let id = sheet.layers.len as! u32;
    sheet.layers.push(CssLayer { name_start: ns, name_len: nl, id: id });
    return id, AnserError.Ok;
}

fn sheet_intern_layer(sheet: StyleSheet&, name: const u8[:]) -> u32, AnserError {
    // Ensure every dot-separated parent prefix is registered in declaration order.
    for i in name.len {
        if name[i] == '.' && i > 0 {
            let _, perr = sheet_intern_layer_single(sheet, name[0..i]);
            guard perr == AnserError.Ok else { return LAYER_UNLAYERED, perr; }
        }
    }
    return sheet_intern_layer_single(sheet, name);
}

fn sheet_next_anon_layer_name(sheet: StyleSheet&, out: u8[..64]&) {
    if out.len > 0 { out.clear(); }
    sheet.anon_layer_seq += 1;
    out.push('~');
    out.push('a');
    var n = sheet.anon_layer_seq;
    var rev: u8[..16] = [];
    while n > 0 && rev.len < 16 {
        rev.push(('0' + (n % 10)) as! u8);
        n /= 10;
    }
    var i = rev.len;
    while i > 0 && out.len < 64 {
        i -= 1;
        out.push(rev[i]);
    }
}

fn css_find_matching_delim(s: const u8[:], start: i64, open_b: u8, close_b: u8) -> i64, bool {
    var p = start;
    let n = s.len;
    let last = n - 1;
    guard p >= 0 else { return 0, false; }
    var depth: i64 = 1;
    while p < n {
        let b = s[p];
        if b == '/' && p < last && s[p + 1] == '*' {
            p += 2;
            while p < last && !(s[p] == '*' && s[p + 1] == '/') { p += 1; }
            p = if p < last { p + 2 } else { n };
            continue;
        }
        if b == '\\' {
            p += 1;
            if p < n { p += 1; }
            continue;
        }
        if b == '"' || b == '\'' {
            let q = b;
            p += 1;
            while p < n {
                if s[p] == '\\' {
                    p += 1;
                    if p < n { p += 1; }
                    continue;
                }
                if s[p] == q { p += 1; break; }
                p += 1;
            }
            continue;
        }
        if b == open_b { depth += 1; }
        else if b == close_b {
            depth -= 1;
            if depth == 0 { return p, true; }
        }
        p += 1;
    }
    return p, false;
}

fn css_strip_comments_into(raw: const u8[:], out: u8[>..]&) {
    let n = raw.len;
    let last = n - 1;
    var p: i64 = 0;
    while p < n {
        if raw[p] == '/' && p < last && raw[p + 1] == '*' {
            p += 2;
            while p < last && !(raw[p] == '*' && raw[p + 1] == '/') { p += 1; }
            p = if p < last { p + 2 } else { n };
            continue;
        }
        if raw[p] == '"' || raw[p] == '\'' {
            let q = raw[p];
            out.push(q);
            p += 1;
            while p < n {
                let sb = raw[p];
                out.push(sb);
                p += 1;
                if sb == '\\' && p < n {
                    out.push(raw[p]);
                    p += 1;
                    continue;
                }
                if sb == q { break; }
            }
            continue;
        }
        out.push(raw[p]);
        p += 1;
    }
}

fn css_has_var_call(s: const u8[:]) -> bool {
    let n = s.len;
    guard n >= 5 else { return false; }
    var p: i64 = 0;
    while p < n {
        let b = s[p];
        if b == '"' || b == '\'' {
            let q = b;
            p += 1;
            while p < n {
                if s[p] == '\\' {
                    p += 1;
                    if p < n { p += 1; }
                    continue;
                }
                if s[p] == q { p += 1; break; }
                p += 1;
            }
            continue;
        }
        if (b == 'v' || b == 'V') && p + 4 <= n {
            let prev_ident = p > 0 && (is_ascii_alnum(s[p - 1]) || s[p - 1] == '_' || s[p - 1] == '-');
            if !prev_ident && ascii_eq_ignore_case(s[p..p + 4], "var(") {
                return true;
            }
        }
        p += 1;
    }
    return false;
}

fn css_strip_important(val: const u8[:]) -> const u8[:], bool {
    var end = val.len;
    while end > 0 && is_ascii_whitespace(val[end - 1]) { end -= 1; }
    if end >= 9 && ascii_eq_ignore_case(val[end - 9..end], "important") {
        var p = end - 9;
        while p > 0 && is_ascii_whitespace(val[p - 1]) { p -= 1; }
        if p > 0 && val[p - 1] == '!' {
            var v_end = p - 1;
            while v_end > 0 && is_ascii_whitespace(val[v_end - 1]) { v_end -= 1; }
            return val[0..v_end], true;
        }
    }
    return val[0..end], false;
}

fn css_truncate_u8(buf: u8[>..]&, target: i64) {
    let cur = buf.len;
    guard cur > target && target >= 0 else { return; }
    for _ in cur - target { buf.pop(); }
}

fn css_stage_stripped_trimmed(
    raw:       const u8[:],
    raw_buf:   u8[>..]&,
    max_bytes: i64,
) -> i64, i64, AnserError {
    let tmp = raw_buf.len;
    guard tmp + raw.len <= max_bytes else { return tmp, 0, AnserError.CssLimitExceeded; }
    css_strip_comments_into(raw, raw_buf);
    let rlen = raw_buf.len;
    var lead = tmp;
    while lead < rlen && is_ascii_whitespace(raw_buf[lead]) { lead += 1; }
    var end = rlen;
    while end > lead && is_ascii_whitespace(raw_buf[end - 1]) { end -= 1; }
    return lead, end - lead, AnserError.Ok;
}

// Parses a semicolon-separated CSS declaration list (used for both style rule blocks
// and inline `style="..."` attributes) into `decls` and `raw_buf`.
//
// Example:
//   css = "color: red !important; margin: 0" -> appends 2 CssDecl entries, returns Ok
fn parse_declaration_list(
    css:     const u8[:],
    limits:  const SandboxLimits&,
    decls:   CssDecl[>..]&,
    raw_buf: u8[>..]&,
) -> AnserError {
    let n = css.len;
    let last = n - 1;
    let max_decls: i64 = limits.max_css_decls;
    let max_bytes: i64 = limits.max_css_bytes;
    var pos: i64 = 0;

    while pos < n {
        // Scan one declaration up to top-level `;` respecting strings, comments, and brackets.
        let decl_start = pos;
        var paren_d:   i64 = 0;
        var brack_d:   i64 = 0;
        var brace_d:   i64 = 0;
        var colon_pos: i64 = -1;
        var has_comment = false;
        while pos < n {
            let b = css[pos];
            if b == '/' && pos < last && css[pos + 1] == '*' {
                has_comment = true;
                pos += 2;
                while pos < last && !(css[pos] == '*' && css[pos + 1] == '/') { pos += 1; }
                pos = if pos < last { pos + 2 } else { n };
                continue;
            }
            if b == '"' || b == '\'' {
                let q = b;
                pos += 1;
                while pos < n {
                    if css[pos] == '\\' {
                        pos += 1;
                        if pos < n { pos += 1; }
                        continue;
                    }
                    if css[pos] == q { pos += 1; break; }
                    pos += 1;
                }
                continue;
            }
            if b == '(' { paren_d += 1; }
            else if b == ')' && paren_d > 0 { paren_d -= 1; }
            else if b == '[' { brack_d += 1; }
            else if b == ']' && brack_d > 0 { brack_d -= 1; }
            else if b == '{' { brace_d += 1; }
            else if b == '}' && brace_d > 0 { brace_d -= 1; }
            else if b == ':' && colon_pos < 0 && paren_d == 0 && brack_d == 0 && brace_d == 0 {
                colon_pos = pos;
            } else if b == ';' && paren_d == 0 && brack_d == 0 && brace_d == 0 {
                break;
            }
            pos += 1;
        }
        let decl_end = pos;
        if pos < n && css[pos] == ';' { pos += 1; }
        guard decl_start >= 0 && colon_pos > decl_start && colon_pos < decl_end && decl_end <= n
        else { continue; }

        var prop = CssProp.Unknown;
        var custom_ns: u32 = 0;
        var custom_nl: u32 = 0;

        if has_comment {
            let tmp_p = raw_buf.len;
            let p_lead, plen, perr = css_stage_stripped_trimmed(
                css[decl_start..colon_pos], raw_buf, max_bytes,
            );
            guard perr == AnserError.Ok else { return perr; }
            let pend = p_lead + plen;
            if plen > 0 && p_lead >= 0 && p_lead <= pend && pend <= raw_buf.len {
                prop = lookup_css_prop(raw_buf[p_lead..pend]);
            }
            if prop == CssProp.Unknown {
                css_truncate_u8(raw_buf, tmp_p);
                continue;
            }
            guard decls.len < max_decls else {
                css_truncate_u8(raw_buf, tmp_p);
                return AnserError.CssLimitExceeded;
            }
            if prop == CssProp.Custom {
                custom_ns = p_lead as! u32;
                custom_nl = plen as! u32;
                css_truncate_u8(raw_buf, p_lead + plen);
            } else {
                css_truncate_u8(raw_buf, tmp_p);
            }
        } else {
            let prop_name = css_trim_ws(css[decl_start..colon_pos]);
            if prop_name.len == 0 { continue; }
            prop = lookup_css_prop(prop_name);
            if prop == CssProp.Unknown { continue; }
            guard decls.len < max_decls else { return AnserError.CssLimitExceeded; }
            if prop == CssProp.Custom {
                guard raw_buf.len + prop_name.len <= max_bytes
                else { return AnserError.CssLimitExceeded; }
                custom_ns = raw_buf.len as! u32;
                raw_buf.append(prop_name);
                custom_nl = prop_name.len as! u32;
            }
        }

        var vs: u32 = 0;
        var vl: u32 = 0;
        var is_imp = false;
        var has_var = false;
        var wide = CssWide.None;
        if has_comment {
            let tmp_v = raw_buf.len;
            let v_lead, v_raw_len, verr = css_stage_stripped_trimmed(
                css[colon_pos + 1..decl_end], raw_buf, max_bytes,
            );
            guard verr == AnserError.Ok else { return verr; }
            let vend = v_lead + v_raw_len;
            let val_s: const u8[:] = if v_lead >= 0 && v_lead <= vend && vend <= raw_buf.len {
                raw_buf[v_lead..vend]
            } else {
                ""
            };
            let val_clean, imp = css_strip_important(val_s);
            let vlen = val_clean.len;
            has_var = css_has_var_call(val_clean);
            wide = if has_var { CssWide.None } else { parse_css_wide(val_clean) };
            is_imp = imp;
            if prop != CssProp.Custom && vlen == 0 {
                css_truncate_u8(raw_buf, tmp_v);
                continue;
            }
            vs = v_lead as! u32;
            vl = vlen as! u32;
            css_truncate_u8(raw_buf, v_lead + vlen);
        } else {
            let val_trimmed = css_trim_ws(css[colon_pos + 1..decl_end]);
            let val_clean, imp = css_strip_important(val_trimmed);
            is_imp = imp;
            if prop != CssProp.Custom && val_clean.len == 0 { continue; }
            guard raw_buf.len + val_clean.len <= max_bytes else {
                return AnserError.CssLimitExceeded;
            }
            has_var = css_has_var_call(val_clean);
            wide = if has_var { CssWide.None } else { parse_css_wide(val_clean) };
            vs = raw_buf.len as! u32;
            if val_clean.len > 0 { raw_buf.append(val_clean); }
            vl = val_clean.len as! u32;
        }

        decls.push(CssDecl {
            prop:              prop,
            custom_name_start: custom_ns,
            custom_name_len:   custom_nl,
            val_off:         vs,
            val_len:           vl,
            important:         is_imp,
            has_var:           has_var,
            wide:              wide,
        });
    }
    return AnserError.Ok;
}

fn media_parse_calc_px(t: const u8[:], uctx: UnitCtx) -> f32, bool {
    var calc_nodes: CalcNode[>..] = [];
    let l, ok = parse_css_length(t, uctx, calc_nodes);
    guard ok else { return 0.0, false; }
    if l.kind == LengthKind.Px { return l.val, true; }
    if l.kind == LengthKind.CalcLinear {
        guard l.pct == 0.0 else { return 0.0, false; }
        return l.val, true;
    }
    if l.kind == LengthKind.CalcExpr {
        return eval_calc_length(calc_nodes[..], l, 0.0), true;
    }
    return 0.0, false;
}

// Media query evaluation (`eval_media_query`).
fn media_parse_px(raw: const u8[:], vp: Viewport) -> f32, bool {
    let t = css_trim_ws(raw);
    let uctx = UnitCtx {
        font_size_px:      16.0,
        root_font_size_px: 16.0,
        vw_px:             vp.width_px,
        vh_px:             vp.height_px,
    };
    if (t.len > 5 && ascii_eq_ignore_case(t[0..5], "calc("))
        || (t.len > 4 && ascii_eq_ignore_case(t[0..4], "min("))
        || (t.len > 4 && ascii_eq_ignore_case(t[0..4], "max("))
        || (t.len > 6 && ascii_eq_ignore_case(t[0..6], "clamp("))
    {
        return media_parse_calc_px(t, uctx);
    }
    let num, unit, is_pct, ok = css_fast_parse_num_unit(t);
    guard ok && !is_pct else { return 0.0, false; }
    if unit.len == 0 {
        guard num == 0.0 else { return 0.0, false; }
        return 0.0, true;
    }
    return css_unit_to_px(num, unit, uctx);
}

fn media_cmp(op: u8, a: f32, b: f32) -> bool {
    // op codes: 1='<', 2='<=', 3='>', 4='>=', 5='='
    if op == 1 { return a < b; }
    if op == 2 { return a <= b; }
    if op == 3 { return a > b; }
    if op == 4 { return a >= b; }
    if op == 5 { return a == b; }
    return false;
}

fn media_eval_range(s: const u8[:], vp: Viewport) -> bool {
    // Tokenize into up to 5 parts: term0 op0 term1 [op1 term2]
    var t_starts: i64[5] = [0, 0, 0, 0, 0];
    var t_ends:   i64[5] = [0, 0, 0, 0, 0];
    var ops:      u8[2]  = [0, 0];
    var term_n:   i64    = 0;
    var op_n:     i64    = 0;

    let slen = s.len;
    var p:         i64 = 0;
    var seg_start: i64 = 0;
    while p < slen {
        let b = s[p];
        if b == '<' || b == '>' || b == '=' {
            guard term_n < 3 && op_n < 2 else { return false; }
            t_starts[term_n] = seg_start;
            t_ends[term_n] = p;
            term_n += 1;
            var code: u8 = 5;
            if b == '<' {
                if p + 1 < slen && s[p + 1] == '=' { code = 2; p += 2; }
                else { code = 1; p += 1; }
            } else if b == '>' {
                if p + 1 < slen && s[p + 1] == '=' { code = 4; p += 2; }
                else { code = 3; p += 1; }
            } else {
                code = 5;
                p += 1;
            }
            ops[op_n] = code;
            op_n += 1;
            seg_start = p;
            continue;
        }
        p += 1;
    }
    guard op_n >= 1 && term_n < 3 else { return false; }
    t_starts[term_n] = seg_start;
    t_ends[term_n] = s.len;
    term_n += 1;

    var vals: f32[3] = [0.0, 0.0, 0.0];
    for i in term_n {
        let part = css_trim_ws(s[t_starts[i]..t_ends[i]]);
        if ascii_eq_ignore_case(part, "width") || ascii_eq_ignore_case(part, "inline-size") {
            vals[i] = vp.width_px;
        } else if ascii_eq_ignore_case(part, "height") || ascii_eq_ignore_case(part, "block-size") {
            vals[i] = vp.height_px;
        } else {
            let px, ok = media_parse_px(part, vp);
            guard ok else { return false; }
            vals[i] = px;
        }
    }
    if op_n == 1 {
        return media_cmp(ops[0], vals[0], vals[1]);
    }
    return media_cmp(ops[0], vals[0], vals[1]) && media_cmp(ops[1], vals[1], vals[2]);
}

fn media_eval_feature(inner: const u8[:], vp: Viewport) -> bool {
    let s = css_trim_ws(inner);
    guard s.len > 0 else { return false; }

    var colon: i64 = -1;
    var has_cmp = false;
    for i in s.len {
        if s[i] == ':' && colon < 0 { colon = i; }
        if s[i] == '<' || s[i] == '>' || s[i] == '=' { has_cmp = true; }
    }
    if has_cmp && colon < 0 {
        return media_eval_range(s, vp);
    }
    if colon < 0 {
        if ascii_eq_ignore_case(s, "color") || ascii_eq_ignore_case(s, "prefers-color-scheme") {
            return true;
        }
        if ascii_eq_ignore_case(s, "width") || ascii_eq_ignore_case(s, "inline-size") {
            return vp.width_px > 0.0;
        }
        if ascii_eq_ignore_case(s, "height") || ascii_eq_ignore_case(s, "block-size") {
            return vp.height_px > 0.0;
        }
        if ascii_eq_ignore_case(s, "scripting") { return vp.scripting == ScriptingMode.Enabled; }
        return false;
    }

    let feat = css_trim_ws(s[0..colon]);
    let val = css_trim_ws(s[colon + 1..s.len]);

    if ascii_eq_ignore_case(feat, "min-width") || ascii_eq_ignore_case(feat, "min-inline-size") {
        let px, ok = media_parse_px(val, vp);
        return ok && vp.width_px >= px;
    }
    if ascii_eq_ignore_case(feat, "max-width") || ascii_eq_ignore_case(feat, "max-inline-size") {
        let px, ok = media_parse_px(val, vp);
        return ok && vp.width_px <= px;
    }
    if ascii_eq_ignore_case(feat, "width") || ascii_eq_ignore_case(feat, "inline-size") {
        let px, ok = media_parse_px(val, vp);
        return ok && vp.width_px == px;
    }
    if ascii_eq_ignore_case(feat, "min-height") || ascii_eq_ignore_case(feat, "min-block-size") {
        let px, ok = media_parse_px(val, vp);
        return ok && vp.height_px >= px;
    }
    if ascii_eq_ignore_case(feat, "max-height") || ascii_eq_ignore_case(feat, "max-block-size") {
        let px, ok = media_parse_px(val, vp);
        return ok && vp.height_px <= px;
    }
    if ascii_eq_ignore_case(feat, "height") || ascii_eq_ignore_case(feat, "block-size") {
        let px, ok = media_parse_px(val, vp);
        return ok && vp.height_px == px;
    }
    if ascii_eq_ignore_case(feat, "orientation") {
        if ascii_eq_ignore_case(val, "portrait") { return vp.height_px >= vp.width_px; }
        if ascii_eq_ignore_case(val, "landscape") { return vp.width_px > vp.height_px; }
        return false;
    }
    if ascii_eq_ignore_case(feat, "prefers-color-scheme") {
        if ascii_eq_ignore_case(val, "dark") { return vp.prefers_dark; }
        if ascii_eq_ignore_case(val, "light") { return !vp.prefers_dark; }
        return false;
    }
    if ascii_eq_ignore_case(feat, "prefers-reduced-motion") {
        if ascii_eq_ignore_case(val, "reduce") { return vp.prefers_reduced_motion; }
        if ascii_eq_ignore_case(val, "no-preference") { return !vp.prefers_reduced_motion; }
        return false;
    }
    if ascii_eq_ignore_case(feat, "scripting") {
        if ascii_eq_ignore_case(val, "enabled") { return vp.scripting == ScriptingMode.Enabled; }
        if ascii_eq_ignore_case(val, "none") { return vp.scripting != ScriptingMode.Enabled; }
        return false;
    }
    if ascii_eq_ignore_case(feat, "hover") {
        return ascii_eq_ignore_case(val, "hover");
    }
    if ascii_eq_ignore_case(feat, "pointer") {
        return ascii_eq_ignore_case(val, "fine");
    }
    return false;
}

struct CondFrame {
    start:   i64  = 0,
    end:     i64  = 0,
    pos:     i64  = 0,
    acc:     bool = true,
    has_acc: bool = false,
    op_or:   bool = false,
    op_mask: u8   = 0, // 1=seen `and`, 2=seen `or`; both at one level is invalid
    neg_nxt: bool = false,
    neg_all: bool = false,
}

fn cond_is_keyword(s: const u8[:], pos: i64, end: i64, kw: const u8[:]) -> bool {
    guard pos + kw.len <= end else { return false; }
    guard ascii_eq_ignore_case(s[pos..pos + kw.len], kw) else { return false; }
    if pos + kw.len < end {
        let nb = s[pos + kw.len];
        // `not(x)` is a function token, not the `not` keyword.
        if is_ascii_alnum(nb) || nb == '-' || nb == '_' || nb == '(' { return false; }
    }
    return true;
}

fn cond_has_nested_logic(s: const u8[:]) -> bool {
    let n = s.len;
    var p: i64 = 0;
    while p < n && is_ascii_whitespace(s[p]) { p += 1; }
    guard p < n else { return false; }
    if s[p] == '(' { return true; }
    if cond_is_keyword(s, p, n, "not") { return true; }
    if p + 9 <= n && ascii_eq_ignore_case(s[p..p + 9], "selector(") { return true; }
    return false;
}

fn cond_combine(frame: CondFrame&, val: bool) {
    let v = if frame.neg_nxt { !val } else { val };
    frame.neg_nxt = false;
    if !frame.has_acc {
        frame.acc = v;
        frame.has_acc = true;
    } else if frame.op_or {
        frame.acc = frame.acc || v;
    } else {
        frame.acc = frame.acc && v;
    }
}

// Advances top condition frame past whitespace, closing frames, and boolean keywords.
// Returns `0` to continue loop, `1` for final true, `-1` for final false, `2` for clause.
fn cond_step_keywords(s: const u8[:], frames: CondFrame[..16]&) -> i32 {
    let top = frames.len - 1;
    let fend = frames[top].end;
    var pos = frames[top].pos;

    while pos < fend && is_ascii_whitespace(s[pos]) { pos += 1; }
    frames[top].pos = pos;

    if pos >= fend {
        let res = if frames[top].has_acc { frames[top].acc } else { false };
        let final_v = if frames[top].neg_all { !res } else { res };
        frames.pop();
        if frames.len == 0 { return if final_v { 1 } else { -1 }; }
        cond_combine(frames[frames.len - 1], final_v);
        return 0;
    }
    if cond_is_keyword(s, pos, fend, "and") {
        if (frames[top].op_mask & 2) != 0 { return -2; }
        frames[top].op_mask |= 1;
        frames[top].op_or = false;
        frames[top].pos = pos + 3;
        return 0;
    }
    if cond_is_keyword(s, pos, fend, "or") {
        if (frames[top].op_mask & 1) != 0 { return -2; }
        frames[top].op_mask |= 2;
        frames[top].op_or = true;
        frames[top].pos = pos + 2;
        return 0;
    }
    if cond_is_keyword(s, pos, fend, "not") {
        frames[top].neg_nxt = !frames[top].neg_nxt;
        frames[top].pos = pos + 3;
        return 0;
    }
    return 2;
}

fn eval_media_cond_expr(raw: const u8[:], vp: Viewport) -> bool {
    let s = css_trim_ws(raw);
    let n = s.len;
    guard n > 0 else { return true; }

    var frames:   CondFrame[..16] = [];
    var init_pos: i64             = 0;
    var init_neg_all = false;
    var init_has_acc = false;
    var init_acc = true;

    if cond_is_keyword(s, init_pos, n, "only") {
        init_pos += 4;
        while init_pos < n && is_ascii_whitespace(s[init_pos]) { init_pos += 1; }
    } else if cond_is_keyword(s, init_pos, n, "not") {
        var after_not = init_pos + 3;
        while after_not < n && is_ascii_whitespace(s[after_not]) { after_not += 1; }
        if after_not < n && s[after_not] != '(' {
            init_neg_all = true;
            init_pos = after_not;
        }
    }
    if init_pos < n && s[init_pos] != '(' && !cond_is_keyword(s, init_pos, n, "not") {
        let ts = init_pos;
        while init_pos < n
            && (is_ascii_alnum(s[init_pos]) || s[init_pos] == '-' || s[init_pos] == '_')
        {
            init_pos += 1;
        }
        let mtype = s[ts..init_pos];
        init_has_acc = true;
        init_acc = ascii_eq_ignore_case(mtype, "all")
            || ascii_eq_ignore_case(mtype, "screen");
    }

    frames.push(CondFrame {
        start: init_pos, end: n, pos: init_pos,
        acc:   init_acc, has_acc: init_has_acc, neg_all: init_neg_all,
    });

    while frames.len > 0 {
        let st = cond_step_keywords(s, frames);
        if st == 0 { continue; }
        if st != 2 { return st > 0; }
        let top = frames.len - 1;
        let fend = frames[top].end;
        let pos = frames[top].pos;
        guard pos >= 0 && pos < fend && fend <= n else { return false; }
        // CSS Conditional §3.1: an unknown function is general-enclosed and
        // evaluates to false (so `not unknown()` is true).
        if s[pos] != 40 {
            var q = pos;
            while q < fend && (is_ascii_alnum(s[q]) || s[q] == '-' || s[q] == '_') { q += 1; }
            if q > pos && q < fend && s[q] == 40 {
                let fclose, fok = css_find_matching_delim(s[0..fend], q + 1, '(', ')');
                guard fok && fclose <= fend else { return false; }
                frames[top].pos = fclose + 1;
                cond_combine(frames[top], false);
                continue;
            }
        }
        guard s[pos] == '(' else { return false; }
        let close_p, ok = css_find_matching_delim(s[0..fend], pos + 1, '(', ')');
        guard ok && close_p >= pos + 1 && close_p <= fend else { return false; }
        frames[top].pos = close_p + 1;
        let inner = css_trim_ws(s[pos + 1..close_p]);
        if cond_has_nested_logic(inner) {
            guard frames.len < MAX_COND_DEPTH else { return false; }
            frames.push(CondFrame { start: pos + 1, end: close_p, pos: pos + 1 });
            continue;
        }
        cond_combine(frames[top], media_eval_feature(inner, vp));
    }
    return false;
}

// True for the single, unquoted font-format keywords the renderer can load.
fn support_font_format_known(raw: const u8[:]) -> bool {
    guard raw.len > 0 && raw[0] != 34 && raw[0] != 39 else { return false; }
    for i in raw.len {
        if raw[i] == 44 || raw[i] == 32 || raw[i] == 9 || raw[i] == 34 || raw[i] == 39 { return false; }
    }
    for known in ["opentype", "truetype", "woff", "woff2", "collection", "embedded-opentype"] {
        if ascii_eq_ignore_case(raw, known) { return true; }
    }
    false
}

// True for the single font technology keywords HarfBuzz/FreeType can provide.
fn support_font_tech_known(raw: const u8[:]) -> bool {
    guard raw.len > 0 && raw[0] != 34 && raw[0] != 39 else { return false; }
    for i in raw.len {
        if raw[i] == 44 || raw[i] == 32 || raw[i] == 9 || raw[i] == 34 || raw[i] == 39 { return false; }
    }
    for known in ["features-opentype", "features-truetype", "color-COLRv0", "color-COLRv1"] {
        if ascii_eq_ignore_case(raw, known) { return true; }
    }
    false
}

// True if `raw` names an at-rule Hokka recognises, for `@supports at-rule(@name)`.
// Accepts a leading '@' and CSS hex escapes in the name.
fn support_at_rule_known(raw: const u8[:]) -> bool {
    var name: u8[>..] = [];
    var i: i64 = 0;
    if raw.len > 0 && raw[0] == 64 { i = 1; }
    while i < raw.len {
        var b = raw[i];
        if b == 92 && i + 1 < raw.len {
            var cp: u32 = 0;
            var digs: i64 = 0;
            i += 1;
            while i < raw.len && digs < 6 && is_ascii_hex_digit(raw[i]) {
                cp = (cp << 4) | hex_digit_val(raw[i]);
                i += 1;
                digs += 1;
            }
            if digs == 0 {
                b = raw[i];
                i += 1;
            } else {
                if i < raw.len && is_ascii_whitespace(raw[i]) { i += 1; }
                b = if cp < 128 { cp as u8 } else { 63 };
            }
        } else {
            i += 1;
        }
        if b >= 65 && b <= 90 { b += 32; }
        name.push(b);
    }
    let n = name[..];
    for known in ["supports", "media", "font-face", "keyframes", "layer", "container",
                  "import", "charset", "namespace", "page", "property", "counter-style",
                  "font-feature-values", "viewport"] {
        if ascii_eq_ignore_case(n, known) { return true; }
    }
    false
}

// True when no `!` remains after stripping a valid `!important`.
fn val_has_no_bang(val: const u8[:]) -> bool {
    for i in val.len { if val[i] == 33 { return false; } }
    true
}

// Rejects values that cannot be a single declaration value: stray brackets,
// top-level `and`/`or`, a second colon, or statement punctuation.
fn supports_value_sane(val: const u8[:]) -> bool {
    var paren: i64 = 0;
    var brack: i64 = 0;
    var quote: u8 = 0;
    var i: i64 = 0;
    while i < val.len {
        let b = val[i];
        if quote != 0 {
            if b == quote { quote = 0; }
            i += 1;
            continue;
        }
        if b == 34 || b == 39 { quote = b; i += 1; continue; }
        if b == 40 { paren += 1; }
        else if b == 41 { if paren == 0 { return false; } paren -= 1; }
        else if b == 91 { brack += 1; }
        else if b == 93 { if brack == 0 { return false; } brack -= 1; }
        else if paren == 0 && brack == 0 {
            if b == 59 || b == 123 || b == 125 { return false; }
            if b == 58 { return false; }
            if b == 33 { return false; }
            if i >= 1 && is_ascii_whitespace(val[i - 1]) {
                if i + 2 < val.len && is_ascii_whitespace(val[i + 2]) &&
                   ascii_eq_ignore_case(val[i..i + 2], "or") {
                    return false;
                }
                if i + 3 < val.len && is_ascii_whitespace(val[i + 3]) &&
                   ascii_eq_ignore_case(val[i..i + 3], "and") {
                    return false;
                }
            }
        }
        i += 1;
    }
    quote == 0 && paren == 0 && brack == 0
}

fn eval_supports_cond_with_sels(raw: const u8[:], sels: SelectorList&) -> bool {
    let s = css_trim_ws(raw);
    let n = s.len;
    guard n > 0 else { return false; }

    var frames: CondFrame[..16] = [];
    frames.push(CondFrame { start: 0, end: n, pos: 0, acc: true });

    while frames.len > 0 {
        let st = cond_step_keywords(s, frames);
        if st == 0 { continue; }
        if st != 2 { return st > 0; }
        let top = frames.len - 1;
        let fend = frames[top].end;
        let pos = frames[top].pos;
        guard pos >= 0 && pos < fend && fend <= n else { return false; }
        if pos + 12 <= fend && ascii_eq_ignore_case(s[pos..pos + 12], "font-format(") {
            let close_p, ok = css_find_matching_delim(s[0..fend], pos + 12, '(', ')');
            guard ok && close_p >= pos + 12 && close_p <= fend else { return false; }
            frames[top].pos = close_p + 1;
            cond_combine(frames[top], support_font_format_known(css_trim_ws(s[pos + 12..close_p])));
            continue;
        }
        if pos + 10 <= fend && ascii_eq_ignore_case(s[pos..pos + 10], "font-tech(") {
            let close_p, ok = css_find_matching_delim(s[0..fend], pos + 10, '(', ')');
            guard ok && close_p >= pos + 10 && close_p <= fend else { return false; }
            frames[top].pos = close_p + 1;
            cond_combine(frames[top], support_font_tech_known(css_trim_ws(s[pos + 10..close_p])));
            continue;
        }
        if pos + 8 <= fend && ascii_eq_ignore_case(s[pos..pos + 8], "at-rule(") {
            let close_p, ok = css_find_matching_delim(s[0..fend], pos + 8, '(', ')');
            guard ok && close_p >= pos + 8 && close_p <= fend else { return false; }
            frames[top].pos = close_p + 1;
            cond_combine(frames[top], support_at_rule_known(css_trim_ws(s[pos + 8..close_p])));
            continue;
        }
        if pos + 9 <= fend && ascii_eq_ignore_case(s[pos..pos + 9], "selector(") {
            let close_p, ok = css_find_matching_delim(s[0..fend], pos + 9, '(', ')');
            guard ok && close_p >= pos + 9 && close_p <= fend else { return false; }
            frames[top].pos = close_p + 1;
            // `selector()` accepts one complex selector, not a list.
            let arg = s[pos + 9..close_p];
            var pdepth: i64 = 0;
            var comma = false;
            for ai in arg.len {
                if arg[ai] == 40 || arg[ai] == 91 { pdepth += 1; }
                else if (arg[ai] == 41 || arg[ai] == 93) && pdepth > 0 { pdepth -= 1; }
                else if arg[ai] == 44 && pdepth == 0 { comma = true; break; }
            }
            cond_combine(frames[top], !comma && is_valid_selector_in(sels, arg));
            continue;
        }
        guard s[pos] == '(' else { return false; }
        let close_p, ok = css_find_matching_delim(s[0..fend], pos + 1, '(', ')');
        guard ok && close_p >= pos + 1 && close_p <= fend else { return false; }
        frames[top].pos = close_p + 1;
        let inner = css_trim_ws(s[pos + 1..close_p]);
        if cond_has_nested_logic(inner) {
            guard frames.len < MAX_COND_DEPTH else { return false; }
            frames.push(CondFrame { start: pos + 1, end: close_p, pos: pos + 1 });
            continue;
        }
        var leaf_ok = false;
        var cpos: i64 = -1;
        for i in inner.len {
            if inner[i] == ':' { cpos = i; break; }
        }
        if cpos > 0 {
            let pname = css_trim_ws(inner[0..cpos]);
            let pval, _ = css_strip_important(css_trim_ws(inner[cpos + 1..inner.len]));
            let prop = lookup_css_prop(pname);
            leaf_ok = if prop == CssProp.Custom {
                val_has_no_bang(pval)
            } else {
                supports_value_sane(pval) && is_supported_css_decl(prop, pval)
            };
        }
        cond_combine(frames[top], leaf_ok);
    }
    return false;
}

// Evaluates a CSS Media Queries Level 4 query list against `vp`.
//
// Example:
//   raw = "screen and (min-width: 768px)", vp.width_px = 1280 -> true
fn eval_media_query(raw: const u8[:], vp: Viewport) -> bool {
    let trimmed = css_trim_ws(raw);
    let n = trimmed.len;
    if n == 0 { return true; }

    var pos: i64 = 0;
    while pos < n {
        let seg_start = pos;
        var pdepth: i64 = 0;
        while pos < n {
            let b = trimmed[pos];
            if b == '(' { pdepth += 1; }
            else if b == ')' && pdepth > 0 { pdepth -= 1; }
            else if b == ',' && pdepth == 0 { break; }
            pos += 1;
        }
        let seg = css_trim_ws(trimmed[seg_start..pos]);
        if seg.len > 0 && eval_media_cond_expr(seg, vp) {
            return true;
        }
        if pos < n && trimmed[pos] == ',' { pos += 1; }
    }
    return false;
}

// Evaluates a CSS Conditional Rules Level 3/4 `@supports` condition iteratively.
//
// Example:
//   raw = "(display: grid) and not (bogus: 1)" -> true
fn eval_supports_cond(raw: const u8[:]) -> bool {
    var tmp_sel = SelectorList { .. };
    return eval_supports_cond_with_sels(raw, tmp_sel);
}

// Splits a `@container [<name>] <condition>` prelude into `(name_hash, condition_slice)`.
//
// Example:
//   raw = "card (min-width: 300px)" -> fnv1a("card"), "(min-width: 300px)"
fn css_parse_container_prelude(raw: const u8[:]) -> u32, const u8[:] {
    let s = css_trim_ws(raw);
    let n = s.len;
    guard n > 0 else { return 0, s; }
    var p:  i64 = 0;
    var nh: u32 = 0;
    if s[p] != '(' && !cond_is_keyword(s, p, n, "not") {
        while p < n && !is_ascii_whitespace(s[p]) && s[p] != '(' {
            p += 1;
        }
        if p > 0 { nh = fnv1a_bytes(s[0..p]); }
        while p < n && is_ascii_whitespace(s[p]) { p += 1; }
    }
    guard p < n else { return nh, ""; }
    return nh, s[p..n];
}

// Evaluates a CSS Containment Level 3 `@container` size query against `vp`.
fn eval_container_query(raw: const u8[:], vp: Viewport) -> bool {
    let _, cond = css_parse_container_prelude(raw);
    guard cond.len > 0 else { return true; }
    return eval_media_cond_expr(cond, vp);
}

enum BlockKind {
    Media,
    Supports,
    Container,
    Layer,
}

struct CssBlockFrame {
    kind:               BlockKind = BlockKind.Media,
    active:             bool      = true,
    prev_layer_id:      u32       = LAYER_UNLAYERED,
    prev_prefix_len:    i64       = 0,
    prev_container_idx: i32       = -1,
}

fn css_scan_prelude(
    css: const u8[:],
    pos: i64&,
) -> i64, i64, u8 {
    var p = pos;
    defer { pos = p; }
    let n = css.len;
    guard p >= 0 else { return 0, 0, 0; }
    let start = p;
    var paren_d: i64 = 0;
    var brack_d: i64 = 0;
    while p < n {
        let b = css[p];
        if b == '/' && p + 1 < n && css[p + 1] == '*' {
            p += 2;
            while p + 1 < n && !(css[p] == '*' && css[p + 1] == '/') { p += 1; }
            p = if p + 1 < n { p + 2 } else { n };
            continue;
        }
        if b == '\\' {
            p += 1;
            if p < n { p += 1; }
            continue;
        }
        if b == '"' || b == '\'' {
            let q = b;
            p += 1;
            while p < n {
                if css[p] == '\\' {
                    p += 1;
                    if p < n { p += 1; }
                    continue;
                }
                if css[p] == q { p += 1; break; }
                p += 1;
            }
            continue;
        }
        if b == '(' { paren_d += 1; }
        else if b == ')' && paren_d > 0 { paren_d -= 1; }
        else if b == '[' { brack_d += 1; }
        else if b == ']' && brack_d > 0 { brack_d -= 1; }
        else if paren_d == 0 && brack_d == 0 && (b == '{' || b == ';' || b == '}') {
            let end = p;
            if b != '}' { p += 1; }
            return start, end, b;
        }
        p += 1;
    }
    return start, p, 0;
}

fn css_skip_ws_comments(css: const u8[:], pos: i64&) {
    var p = pos;
    defer { pos = p; }
    let n = css.len;
    guard p >= 0 else { return; }
    while p < n {
        if is_ascii_whitespace(css[p]) {
            p += 1;
            continue;
        }
        if css[p] == '/' && p + 1 < n && css[p + 1] == '*' {
            p += 2;
            while p + 1 < n && !(css[p] == '*' && css[p + 1] == '/') { p += 1; }
            p = if p + 1 < n { p + 2 } else { n };
            continue;
        }
        if css[p] == '<' && p + 3 < n && css[p + 1] == '!'
            && css[p + 2] == '-' && css[p + 3] == '-'
        {
            p += 4;
            continue;
        }
        if css[p] == '-' && p + 2 < n && css[p + 1] == '-' && css[p + 2] == '>' {
            p += 3;
            continue;
        }
        break;
    }
}

fn css_push_bounded(dst: u8[..256]&, src: const u8[:]) {
    for b in src {
        if dst.len < 256 { dst.push(b); }
    }
}

fn css_push_bounded512(dst: u8[..512]&, src: const u8[:]) {
    for b in src {
        if dst.len < 512 { dst.push(b); }
    }
}

fn css_parse_import_url(
    tok:     CssTokenizer&,
    prelude: const u8[:],
    url_buf: u8[..1024]&,
) -> bool, AnserError {
    let k, err = css_next_non_ws(tok, prelude);
    guard err == AnserError.Ok else { return false, err; }
    if k == CssTokKind.String || k == CssTokKind.Url {
        for b in tok.text_buf[..] {
            if url_buf.len < 1024 { url_buf.push(b); }
        }
        return url_buf.len > 0, AnserError.Ok;
    }
    guard k == CssTokKind.Function && ascii_eq_ignore_case(tok.text_buf[..], "url") else {
        return false, AnserError.Ok;
    }
    let sk, serr = css_next_non_ws(tok, prelude);
    guard serr == AnserError.Ok && sk == CssTokKind.String else { return false, AnserError.Ok; }
    for b in tok.text_buf[..] {
        if url_buf.len < 1024 { url_buf.push(b); }
    }
    let rk, rerr = css_next_non_ws(tok, prelude);
    guard rerr == AnserError.Ok && rk == CssTokKind.RParen else { return false, AnserError.Ok; }
    return url_buf.len > 0, AnserError.Ok;
}

fn css_eval_import_supports(
    prelude: const u8[:],
    tok:     CssTokenizer&,
    sels:    SelectorList&,
) -> bool {
    let close_p, ok = css_find_matching_delim(prelude, tok.pos, '(', ')');
    guard ok else { return false; }
    let cond = css_trim_ws(prelude[tok.pos..close_p]);
    tok.pos = close_p + 1;
    if cond.len > 0 && cond[0] != '(' && !cond_is_keyword(cond, 0, cond.len, "not") {
        var wrapped: u8[..512] = [];
        wrapped.push('(');
        css_push_bounded512(wrapped, cond);
        if wrapped.len < 512 { wrapped.push(')'); }
        return eval_supports_cond_with_sels(wrapped[..], sels);
    }
    return eval_supports_cond_with_sels(cond, sels);
}

fn css_parse_import_prelude(
    sheet:   StyleSheet&,
    sels:    SelectorList&,
    prelude: const u8[:],
) -> AnserError {
    var tok = CssTokenizer { .. };
    init_css_tokenizer(tok, sheet.limits);
    var url_buf: u8[..1024] = [];
    let has_url, uerr = css_parse_import_url(tok, prelude, url_buf);
    guard uerr == AnserError.Ok else { return uerr; }
    guard has_url else { return AnserError.Ok; }

    var has_layer = false;
    var layer_buf: u8[..256] = [];
    var media_buf: u8[..512] = [];

    // Scan remaining optional `layer` / `layer(name)`, `supports(...)`, and media query tokens.
    while true {
        let nk, nerr = css_next_non_ws(tok, prelude);
        guard nerr == AnserError.Ok else { return nerr; }
        if nk == CssTokKind.Eof { break; }
        if nk == CssTokKind.Ident && ascii_eq_ignore_case(tok.text_buf[..], "layer") && !has_layer {
            has_layer = true;
            continue;
        }
        if nk == CssTokKind.Function && ascii_eq_ignore_case(tok.text_buf[..], "layer") && !has_layer {
            let close_p, ok = css_find_matching_delim(prelude, tok.pos, '(', ')');
            guard ok else { return AnserError.Ok; }
            has_layer = true;
            let lname = css_trim_ws(prelude[tok.pos..close_p]);
            if lname.len > 0 { css_push_bounded(layer_buf, lname); }
            tok.pos = close_p + 1;
            continue;
        }
        if nk == CssTokKind.Function && ascii_eq_ignore_case(tok.text_buf[..], "supports") {
            guard css_eval_import_supports(prelude, tok, sels) else { return AnserError.Ok; }
            continue;
        }
        if media_buf.len > 0 && nk != CssTokKind.Comma && media_buf.len < 512 { media_buf.push(' '); }
        if nk == CssTokKind.LParen {
            let close_p, ok = css_find_matching_delim(prelude, tok.pos, '(', ')');
            if ok {
                css_push_bounded512(media_buf, prelude[tok.start_pos..close_p + 1]);
                tok.pos = close_p + 1;
                continue;
            }
        }
        css_push_bounded512(media_buf, prelude[tok.start_pos..tok.end_pos]);
    }

    let us, ul, e1 = sheet_push_raw(sheet, url_buf[..]);
    guard e1 == AnserError.Ok else { return e1; }
    let ms, ml, e2 = sheet_push_raw(sheet, media_buf[..]);
    guard e2 == AnserError.Ok else { return e2; }
    let ls, ll, e3 = sheet_push_raw(sheet, layer_buf[..]);
    guard e3 == AnserError.Ok else { return e3; }
    sheet.imports.push(CssImport {
        url_start:   us, url_len: ul, media_start: ms, media_len: ml,
        layer_start: ls, layer_len: ll, has_layer: has_layer,
    });
    return AnserError.Ok;
}

fn css_register_layer_name(
    sheet:  StyleSheet&,
    prefix: const u8[:],
    part:   const u8[:],
) -> u32, AnserError {
    var full: u8[..256] = [];
    if prefix.len > 0 {
        for b in prefix {
            if full.len < 256 { full.push(b); }
        }
        if part.len > 0 && full.len < 256 { full.push('.'); }
    }
    for b in part {
        if full.len < 256 { full.push(b); }
    }
    return sheet_intern_layer(sheet, full[..]);
}

struct CssSheetState {
    blocks:            CssBlockFrame[..32] = [],
    layer_prefix:      u8[..256]           = [],
    cur_layer_id:      u32                 = LAYER_UNLAYERED,
    cur_container_idx: i32                 = -1,
    is_active:         bool                = true,
    seen_regular_rule: bool                = false,
}

fn css_skip_block(css: const u8[:], pos: i64&) {
    let end_b, ok = css_find_matching_delim(css, pos, '{', '}');
    pos = if ok { end_b + 1 } else { css.len };
}

fn css_pop_block(st: CssSheetState&) {
    guard st.blocks.len > 0 else { return; }
    let fr = st.blocks[st.blocks.len - 1];
    st.blocks.pop();
    st.cur_layer_id = fr.prev_layer_id;
    st.cur_container_idx = fr.prev_container_idx;
    while st.layer_prefix.len > fr.prev_prefix_len { st.layer_prefix.pop(); }
    st.is_active = true;
    for i in st.blocks.len {
        if !st.blocks[i].active {
            st.is_active = false;
            break;
        }
    }
}

fn css_handle_layer_statement(
    sheet:   StyleSheet&,
    st:      const CssSheetState&,
    prelude: const u8[:],
) -> AnserError {
    guard st.is_active else { return AnserError.Ok; }
    let plen = prelude.len;
    var lp: i64 = 0;
    while lp < plen {
        let s0 = lp;
        while lp < plen && prelude[lp] != ',' { lp += 1; }
        let item = css_trim_ws(prelude[s0..lp]);
        if item.len > 0 {
            let _, lerr = css_register_layer_name(sheet, st.layer_prefix[..], item);
            guard lerr == AnserError.Ok else { return lerr; }
        }
        if lp < plen && prelude[lp] == ',' { lp += 1; }
    }
    return AnserError.Ok;
}

fn css_handle_layer_at_rule(
    sheet:   StyleSheet&,
    st:      CssSheetState&,
    css:     const u8[:],
    pos:     i64&,
    prelude: const u8[:],
    term:    u8,
) -> AnserError {
    if term == ';' || term == 0 {
        return css_handle_layer_statement(sheet, st, prelude);
    }
    guard term == '{' else { return AnserError.Ok; }

    st.seen_regular_rule = true;
    if st.blocks.len >= MAX_BLOCK_DEPTH {
        css_skip_block(css, pos);
        return AnserError.Ok;
    }
    let prev_id = st.cur_layer_id;
    let prev_plen = st.layer_prefix.len;
    if st.is_active {
        var part_buf: u8[..64] = [];
        if prelude.len > 0 {
            for b in prelude {
                if part_buf.len < 64 { part_buf.push(b); }
            }
        } else {
            sheet_next_anon_layer_name(sheet, part_buf);
        }
        if st.layer_prefix.len > 0 && st.layer_prefix.len < 256 {
            st.layer_prefix.push('.');
        }
        css_push_bounded(st.layer_prefix, part_buf[..]);
        let lid, lerr = sheet_intern_layer(sheet, st.layer_prefix[..]);
        guard lerr == AnserError.Ok else { return lerr; }
        st.cur_layer_id = lid;
    }
    st.blocks.push(CssBlockFrame {
        kind:               BlockKind.Layer,
        active:             st.is_active,
        prev_layer_id:      prev_id,
        prev_prefix_len:    prev_plen,
        prev_container_idx: st.cur_container_idx,
    });
    return AnserError.Ok;
}

fn css_push_container_cond(
    sheet:    StyleSheet&,
    prelude:  const u8[:],
    prev_idx: i32,
) -> i32, AnserError {
    let nh, cond = css_parse_container_prelude(prelude);
    let cs, cl, err = sheet_push_raw(sheet, cond);
    guard err == AnserError.Ok else { return prev_idx, err; }
    let idx = sheet.container_conds.len as! i32;
    sheet.container_conds.push(CssContainerCond {
        name_hash:  nh,
        cond_start: cs,
        cond_len:   cl,
        parent_idx: prev_idx,
    });
    return idx, AnserError.Ok;
}

fn css_handle_cond_at_rule(
    sheet:    StyleSheet&,
    sels:     SelectorList&,
    st:       CssSheetState&,
    kw:       const u8[:],
    css:      const u8[:],
    pos:      i64&,
    prelude:  const u8[:],
    term:     u8,
    viewport: Viewport,
) -> AnserError {
    st.seen_regular_rule = true;
    guard term == '{' else { return AnserError.Ok; }
    if st.blocks.len >= MAX_BLOCK_DEPTH {
        css_skip_block(css, pos);
        return AnserError.Ok;
    }
    let is_media = ascii_eq_ignore_case(kw, "media");
    let is_cont = ascii_eq_ignore_case(kw, "container");
    let prev_cidx = st.cur_container_idx;
    var cond_ok = st.is_active;
    if cond_ok && is_media {
        cond_ok = eval_media_query(prelude, viewport);
    } else if cond_ok && is_cont {
        let new_cidx, cerr = css_push_container_cond(sheet, prelude, prev_cidx);
        guard cerr == AnserError.Ok else { return cerr; }
        st.cur_container_idx = new_cidx;
    } else if cond_ok {
        cond_ok = eval_supports_cond_with_sels(prelude, sels);
    }
    let kind = if is_media {
        BlockKind.Media
    } else if is_cont {
        BlockKind.Container
    } else {
        BlockKind.Supports
    };
    st.blocks.push(CssBlockFrame {
        kind:               kind,
        active:             cond_ok,
        prev_layer_id:      st.cur_layer_id,
        prev_prefix_len:    st.layer_prefix.len,
        prev_container_idx: prev_cidx,
    });
    st.is_active = st.is_active && cond_ok;
    return AnserError.Ok;
}

// Parses a single CSS at-rule starting at `@` (`pos`), updating `st` and advancing `pos`.
//
fn css_font_format_priority(hint: const u8[:]) -> i32 {
    let s = css_trim_ws(hint);
    if ascii_eq_ignore_case(s, "truetype") || ascii_eq_ignore_case(s, "opentype") { return 3; }
    if ascii_eq_ignore_case(s, "woff") { return 2; }
    if ascii_eq_ignore_case(s, "woff2") { return 1; }
    return 0;
}

fn css_data_font_priority(url: const u8[:], fmt_hint: const u8[:]) -> i32 {
    var me = url.len;
    for i in 5..url.len {
        let b = url[i];
        if b == ';' || b == ',' {
            me = i;
            break;
        }
    }
    let mime = css_trim_ws(url[5..me]);
    if ascii_eq_ignore_case(mime, "font/ttf")
        || ascii_eq_ignore_case(mime, "font/otf")
        || ascii_eq_ignore_case(mime, "font/sfnt")
        || ascii_eq_ignore_case(mime, "application/x-font-ttf")
        || ascii_eq_ignore_case(mime, "application/x-font-truetype")
        || ascii_eq_ignore_case(mime, "application/x-font-opentype")
        || ascii_eq_ignore_case(mime, "application/font-sfnt")
    {
        return 3;
    }
    if ascii_eq_ignore_case(mime, "font/woff")
        || ascii_eq_ignore_case(mime, "application/font-woff")
    {
        return 2;
    }
    if ascii_eq_ignore_case(mime, "font/woff2")
        || ascii_eq_ignore_case(mime, "application/font-woff2")
    {
        return 1;
    }
    let fh = css_font_format_priority(fmt_hint);
    if fh > 0 { return fh; }
    if ascii_eq_ignore_case(mime, "application/octet-stream") { return 1; }
    return 0;
}

fn css_font_url_priority(url: const u8[:], fmt_hint: const u8[:] = "") -> i32 {
    guard url.len > 0 else { return 0; }
    if url.len >= 5 && ascii_eq_ignore_case(url[0..5], "data:") {
        return css_data_font_priority(url, fmt_hint);
    }
    var end = url.len;
    for i in url.len {
        if url[i] == '?' || url[i] == '#' {
            end = i;
            break;
        }
    }
    let path = url[0..end];
    if path.len >= 4
        && (ascii_eq_ignore_case(path[path.len - 4..path.len], ".ttf")
            || ascii_eq_ignore_case(path[path.len - 4..path.len], ".otf"))
    {
        return 3;
    }
    if path.len >= 5 && ascii_eq_ignore_case(path[path.len - 5..path.len], ".woff") { return 2; }
    if path.len >= 6 && ascii_eq_ignore_case(path[path.len - 6..path.len], ".woff2") { return 1; }
    return css_font_format_priority(fmt_hint);
}

fn css_scan_font_format_hint(raw: const u8[:], start: i64) -> const u8[:] {
    let rlen = raw.len;
    var p = start;
    while p < rlen && is_ascii_whitespace(raw[p]) { p += 1; }
    guard p + 7 < rlen && ascii_eq_ignore_case(raw[p..p + 7], "format(") else {
        return raw[0..0];
    }
    var fe = p + 7;
    var in_q: u8 = 0;
    while fe < rlen {
        let b = raw[fe];
        if in_q != 0 {
            if b == in_q { in_q = 0; }
        } else if b == '"' || b == '\'' {
            in_q = b;
        } else if b == ')' {
            break;
        }
        fe += 1;
    }
    guard fe < rlen else { return raw[0..0]; }
    let inner = css_trim_ws(raw[p + 7..fe]);
    if inner.len >= 2
        && ((inner[0] == '"' && inner[inner.len - 1] == '"')
            || (inner[0] == '\'' && inner[inner.len - 1] == '\''))
    {
        return inner[1..inner.len - 1];
    }
    return inner;
}

// Picks the highest-priority font URL (`.ttf`/`.otf` > `.woff` > `.woff2`) from
// a CSS `@font-face` `src` descriptor list.
//
// Example:
//   raw = "url('a.woff2') format('woff2'), url('a.woff') format('woff')" -> returns "a.woff"
fn css_pick_font_face_src_url(raw: const u8[:]) -> const u8[:] {
    let rlen = raw.len;
    var best:      const u8[:] = raw[0..0];
    var best_prio: i32         = 0;
    var p:         i64         = 0;
    while p + 4 < rlen {
        if !ascii_eq_ignore_case(raw[p..p + 4], "url(") {
            p += 1;
            continue;
        }
        var e = p + 4;
        var in_q: u8 = 0;
        while e < rlen {
            let b = raw[e];
            if in_q != 0 {
                if b == in_q { in_q = 0; }
            } else if b == '"' || b == '\'' {
                in_q = b;
            } else if b == ')' {
                break;
            }
            e += 1;
        }
        guard e < rlen else { break; }
        let u, ok = parse_css_url(raw[p..e + 1]);
        p = e + 1;
        if !ok { continue; }
        let fmt_hint = css_scan_font_format_hint(raw, p);
        let pr = css_font_url_priority(u, fmt_hint);
        if pr > best_prio {
            best_prio = pr;
            best = u;
        }
    }
    return best;
}

fn css_classify_unicode_range(raw: const u8[:]) -> u8 {
    let s = css_trim_ws(raw);
    guard s.len > 0 else { return FONT_URANGE_ALL; }
    for i in s.len {
        if i + 5 <= s.len && ascii_eq_ignore_case(s[i..i + 5], "u+00?") { return FONT_URANGE_LATIN; }
        if i + 6 <= s.len && ascii_eq_ignore_case(s[i..i + 6], "u+0000") { return FONT_URANGE_LATIN; }
        if i + 4 <= s.len && ascii_eq_ignore_case(s[i..i + 4], "u+0-") { return FONT_URANGE_LATIN; }
        if i + 6 <= s.len && ascii_eq_ignore_case(s[i..i + 6], "u+0400") { return FONT_URANGE_CYRILLIC; }
    }
    return FONT_URANGE_OTHER;
}

fn css_parse_font_face_weight(raw: const u8[:]) -> u16 {
    let s = css_trim_ws(raw);
    if ascii_eq_ignore_case(s, "bold") { return 700; }
    if ascii_eq_ignore_case(s, "normal") { return 400; }
    var ts: i64[16] = [0; 16];
    var te: i64[16] = [0; 16];
    let cnt = css_split_value_tokens(s, ts, te);
    guard cnt >= 1 else { return 400; }
    let w0, ok0 = parse_css_number(s[ts[0]..te[0]]);
    guard ok0 && w0 >= 1.0 && w0 <= 1000.0 else { return 400; }
    if cnt >= 2 {
        let w1, ok1 = parse_css_number(s[ts[1]..te[1]]);
        if ok1 && w0 <= 400.0 && w1 >= 400.0 { return 400; }
    }
    return w0 as! u16;
}

fn css_scan_font_face_val_end(body: const u8[:], start: i64) -> i64 {
    let blen = body.len;
    var p = start;
    guard p >= 0 else { return 0; }
    var in_q: u8  = 0;
    var pd:   i64 = 0;
    while p < blen {
        let b = body[p];
        if in_q != 0 {
            if b == in_q { in_q = 0; }
        } else if b == '"' || b == '\'' {
            in_q = b;
        } else if b == '(' {
            pd += 1;
        } else if b == ')' && pd > 0 {
            pd -= 1;
        } else if b == ';' && pd == 0 {
            break;
        }
        p += 1;
    }
    return p;
}

// Parses a CSS `@font-face` `size-adjust` percentage into a scale multiplier (default 1.0).
//
// Example:
//   raw = "95%" -> returns 0.95
fn css_parse_font_face_size_adjust(raw: const u8[:]) -> f32 {
    let s = css_trim_ws(raw);
    guard s.len > 1 && s[s.len - 1] == '%' else { return 1.0; }
    let pct, ok = parse_css_number(s[0..s.len - 1]);
    guard ok && pct > 10.0 && pct <= 500.0 else { return 1.0; }
    return pct / 100.0;
}

// Parses a CSS `@font-face { ... }` block and appends a `CssFontFace` descriptor
// to `sheet.font_faces` when both `font-family` and a supported `src` URL are present.
//
// Example:
//   body = "font-family: 'FA'; font-weight: 900; src: url('fa.woff2');" -> pushes 1 CssFontFace
fn css_parse_font_face_block(sheet: StyleSheet&, body: const u8[:]) {
    guard sheet.font_faces.len < 512 else { return; }
    let blen = body.len;
    var ff = CssFontFace { .. };
    var url: const u8[:] = body[0..0];
    var p:   i64         = 0;
    while p < blen {
        while p < blen && (is_ascii_whitespace(body[p]) || body[p] == ';') { p += 1; }
        if p >= blen { break; }
        let ns = p;
        while p < blen && body[p] != ':' && body[p] != ';' { p += 1; }
        if p >= blen || body[p] != ':' { continue; }
        let name = css_trim_ws(body[ns..p]);
        p += 1;
        let ve = css_scan_font_face_val_end(body, p);
        let val = if ve >= p && ve <= blen { css_trim_ws(body[p..ve]) } else { "" };
        if ve < p || ve > blen { break; }
        p = ve;
        if ascii_eq_ignore_case(name, "font-family") {
            ff.family_hash = css_hash_font_family_name(val);
        } else if ascii_eq_ignore_case(name, "font-weight") {
            ff.weight = css_parse_font_face_weight(val);
        } else if ascii_eq_ignore_case(name, "font-style") {
            ff.italic = ascii_eq_ignore_case(val, "italic") || ascii_eq_ignore_case(val, "oblique");
        } else if ascii_eq_ignore_case(name, "unicode-range") {
            ff.urange = css_classify_unicode_range(val);
        } else if ascii_eq_ignore_case(name, "size-adjust") {
            ff.size_adjust = css_parse_font_face_size_adjust(val);
        } else if ascii_eq_ignore_case(name, "src") {
            let picked = css_pick_font_face_src_url(val);
            if picked.len > 0 { url = picked; }
        }
    }
    guard ff.family_hash != 0 && url.len > 0 else { return; }
    let max_b: i64 = sheet.limits.max_css_bytes;
    guard sheet.raw_buf.len + url.len <= max_b else { return; }
    ff.url_start = sheet.raw_buf.len as! u32;
    ff.url_len = url.len as! u32;
    sheet.raw_buf.append(url);
    sheet.font_faces.push(ff);
}

// Parses a CSS Properties & Values L1 `@property --name { ... }` rule and records
// its `inherits` and optional `initial-value` descriptors on `sheet.reg_props`.
//
// Example:
//   prelude = "--tw-shadow", body = "syntax:\"*\";inherits:false;initial-value:0 0 #0000" -> pushes 1 reg_prop
fn css_parse_property_at_rule(sheet: StyleSheet&, prelude: const u8[:], body: const u8[:]) {
    let pname = css_trim_ws(prelude);
    guard pname.len >= 3 && pname[0] == '-' && pname[1] == '-' else { return; }
    guard sheet.reg_props.len < 512 else { return; }
    let blen = body.len;
    var init_val: const u8[:] = body[0..0];
    var has_init = false;
    var inherits = true;
    var has_inherits = false;
    var p: i64 = 0;
    while p < blen {
        while p < blen && (is_ascii_whitespace(body[p]) || body[p] == ';') { p += 1; }
        if p >= blen { break; }
        let ns = p;
        while p < blen && body[p] != ':' && body[p] != ';' { p += 1; }
        if p >= blen || body[p] != ':' { continue; }
        let dname = css_trim_ws(body[ns..p]);
        p += 1;
        let ve = css_scan_font_face_val_end(body, p);
        let dval = if ve >= p && ve <= blen { css_trim_ws(body[p..ve]) } else { "" };
        if ve < p || ve > blen { break; }
        p = ve;
        if ascii_eq_ignore_case(dname, "initial-value") {
            init_val = dval;
            has_init = true;
        } else if ascii_eq_ignore_case(dname, "inherits") {
            if ascii_eq_ignore_case(dval, "false") {
                inherits = false;
                has_inherits = true;
            } else if ascii_eq_ignore_case(dval, "true") {
                inherits = true;
                has_inherits = true;
            }
        }
    }
    guard has_inherits || has_init else { return; }
    let max_b: i64 = sheet.limits.max_css_bytes;
    guard sheet.raw_buf.len + pname.len + init_val.len <= max_b else { return; }
    let vs = sheet.raw_buf.len as! u32;
    if has_init && init_val.len > 0 { sheet.raw_buf.append(init_val); }
    let vl: u32 = if has_init { init_val.len as! u32 } else { 0 };
    for i in sheet.reg_props.len {
        let ex = sheet.reg_props[i];
        if ex.name_len == pname.len && sheet_raw_slice(sheet, ex.name_start, ex.name_len) == pname {
            sheet.reg_props[i].val_off = vs;
            sheet.reg_props[i].val_len = vl;
            sheet.reg_props[i].has_initial = has_init;
            sheet.reg_props[i].inherits = inherits;
            return;
        }
    }
    let ns = sheet.raw_buf.len as! u32;
    sheet.raw_buf.append(pname);
    sheet.reg_props.push(CssRegisteredProp {
        name_start:  ns,
        name_len:    pname.len as! u32,
        val_off:   vs,
        val_len:     vl,
        has_initial: has_init,
        inherits:    inherits,
    });
}

// Example:
//   css = "@media (min-width: 1px) { ... }", pos = 0 -> pushes Media block, advances pos past `{`
fn css_parse_at_rule(
    sheet:    StyleSheet&,
    sels:     SelectorList&,
    st:       CssSheetState&,
    css:      const u8[:],
    pos:      i64&,
    viewport: Viewport,
) -> AnserError {
    let css_len = css.len;
    var p = pos + 1;
    guard p >= 0 && p <= css_len else { return AnserError.Ok; }
    let ks = p;
    while p < css_len && (is_ascii_alnum(css[p]) || css[p] == '-' || css[p] == '_') {
        p += 1;
    }
    pos = p;
    let kw = css[ks..p];
    let ps, pe, term = css_scan_prelude(css, pos);
    let prelude = if ps >= 0 && pe >= ps && pe <= css_len {
        css_trim_ws(css[ps..pe])
    } else {
        ""
    };

    if ascii_eq_ignore_case(kw, "charset") || ascii_eq_ignore_case(kw, "namespace") {
        if term == '{' { css_skip_block(css, pos); }
        return AnserError.Ok;
    }
    if ascii_eq_ignore_case(kw, "import") {
        if term == '{' {
            css_skip_block(css, pos);
            return AnserError.Ok;
        }
        if st.blocks.len == 0 && !st.seen_regular_rule && st.is_active {
            return css_parse_import_prelude(sheet, sels, prelude);
        }
        return AnserError.Ok;
    }
    if ascii_eq_ignore_case(kw, "layer") {
        return css_handle_layer_at_rule(sheet, st, css, pos, prelude, term);
    }
    if ascii_eq_ignore_case(kw, "media")
        || ascii_eq_ignore_case(kw, "supports")
        || ascii_eq_ignore_case(kw, "container")
    {
        return css_handle_cond_at_rule(sheet, sels, st, kw, css, pos, prelude, term, viewport);
    }

    if ascii_eq_ignore_case(kw, "font-face") {
        st.seen_regular_rule = true;
        if term == '{' {
            let bstart = pos;
            let close_b, found_c = css_find_matching_delim(css, bstart, '{', '}');
            let bend = if found_c { close_b } else { css.len };
            pos = if found_c { close_b + 1 } else { css.len };
            if st.is_active {
                css_parse_font_face_block(sheet, css[bstart..bend]);
            }
        }
        return AnserError.Ok;
    }

    if ascii_eq_ignore_case(kw, "property") {
        st.seen_regular_rule = true;
        if term == '{' {
            let bstart = pos;
            let close_b, found_c = css_find_matching_delim(css, bstart, '{', '}');
            let bend = if found_c { close_b } else { css.len };
            pos = if found_c { close_b + 1 } else { css.len };
            if st.is_active {
                css_parse_property_at_rule(sheet, prelude, css[bstart..bend]);
            }
        }
        return AnserError.Ok;
    }

    // Unsupported/ignored at-rules (`@keyframes`, `@page`, etc.).
    st.seen_regular_rule = true;
    if term == '{' { css_skip_block(css, pos); }
    return AnserError.Ok;
}

fn css_skip_string_or_comment(s: const u8[:], p: i64&) -> bool {
    let n = s.len;
    guard p >= 0 && p < n else { return false; }
    let b = s[p];
    if b == '/' && p + 1 < n && s[p + 1] == '*' {
        p += 2;
        while p + 1 < n && !(s[p] == '*' && s[p + 1] == '/') { p += 1; }
        p = if p + 1 < n { p + 2 } else { n };
        return true;
    }
    if b == '\\' {
        p += 1;
        if p < n { p += 1; }
        return true;
    }
    if b == '"' || b == '\'' {
        p += 1;
        while p < n {
            if s[p] == '\\' { p += if p + 1 < n { 2 } else { 1 }; continue; }
            let done = s[p] == b;
            p += 1;
            if done { break; }
        }
        return true;
    }
    return false;
}

fn css_body_has_top_brace(body: const u8[:]) -> bool {
    let n = body.len;
    var p:  i64 = 0;
    var pd: i64 = 0;
    var bd: i64 = 0;
    while p < n {
        if css_skip_string_or_comment(body, p) { continue; }
        let b = body[p];
        if b == '(' { pd += 1; }
        else if b == ')' && pd > 0 { pd -= 1; }
        else if b == '[' { bd += 1; }
        else if b == ']' && bd > 0 { bd -= 1; }
        else if b == '{' && pd == 0 && bd == 0 { return true; }
        p += 1;
    }
    return false;
}

fn css_append_slice_8192(out: u8[..8192]&, s: const u8[:]) {
    for b in s {
        if out.len < 8192 { out.push(b); }
    }
}

fn css_append_parent_sel(out: u8[..8192]&, parent_sel: const u8[:], wrap_is: bool) {
    if wrap_is {
        css_append_slice_8192(out, ":is(");
        css_append_slice_8192(out, parent_sel);
        if out.len < 8192 { out.push(')'); }
        return;
    }
    css_append_slice_8192(out, parent_sel);
}

fn css_append_desugared_part(
    parent_sel: const u8[:],
    wrap_is:    bool,
    sub:        const u8[:],
    out:        u8[..8192]&,
) {
    let sub_len = sub.len;
    var has_amp = false;
    var p: i64 = 0;
    while p < sub_len {
        if css_skip_string_or_comment(sub, p) { continue; }
        if sub[p] == '&' { has_amp = true; break; }
        p += 1;
    }
    if !has_amp {
        css_append_parent_sel(out, parent_sel, wrap_is);
        if out.len < 8192 { out.push(' '); }
        css_append_slice_8192(out, sub);
        return;
    }
    p = 0;
    while p < sub_len {
        let prev = p;
        if css_skip_string_or_comment(sub, p) {
            css_append_slice_8192(out, sub[prev..p]);
            continue;
        }
        if sub[p] == '&' {
            let direct = !wrap_is && (p == 0 || sub[p - 1] == ' ' || sub[p - 1] == '>'
                || sub[p - 1] == '+' || sub[p - 1] == '~' || sub[p - 1] == '('
                || sub[p - 1] == ',' || sub[p - 1] == ':');
            css_append_parent_sel(out, parent_sel, !direct);
        } else if out.len < 8192 {
            out.push(sub[p]);
        }
        p += 1;
    }
}

// Expands CSS Nesting selector `sub_sel` against `parent_sel` into `out`.
//
// Example:
//   parent_sel = ".card", sub_sel = "&.active, h2" -> out = ".card.active, .card h2"
fn css_desugar_nested_selector(
    parent_sel: const u8[:],
    sub_sel:    const u8[:],
    out:        u8[..8192]&,
) -> bool {
    if out.len > 0 { out.clear(); }
    let p_trim = css_trim_ws(parent_sel);
    let s_trim = css_trim_ws(sub_sel);
    let plen = p_trim.len;
    let slen = s_trim.len;
    guard plen > 0 && slen > 0 else { return false; }

    var wrap_is = false;
    var p0: i64 = 0;
    var pd: i64 = 0;
    var bd: i64 = 0;
    while p0 < plen {
        if css_skip_string_or_comment(p_trim, p0) { continue; }
        let b = p_trim[p0];
        if b == '(' { pd += 1; } else if b == ')' && pd > 0 { pd -= 1; }
        else if b == '[' { bd += 1; } else if b == ']' && bd > 0 { bd -= 1; }
        else if b == ',' && pd == 0 && bd == 0 { wrap_is = true; break; }
        p0 += 1;
    }

    var sp:    i64 = 0;
    var seg_s: i64 = 0;
    var wrote: i64 = 0;
    pd = 0;
    bd = 0;
    while sp <= slen {
        let at_end = sp == slen;
        if !at_end && css_skip_string_or_comment(s_trim, sp) { continue; }
        let sb: u8 = if at_end { ',' } else { s_trim[sp] };
        if !at_end && sb == '(' { pd += 1; } else if !at_end && sb == ')' && pd > 0 { pd -= 1; }
        else if !at_end && sb == '[' { bd += 1; } else if !at_end && sb == ']' && bd > 0 { bd -= 1; }
        else if sb == ',' && pd == 0 && bd == 0 {
            let part = css_trim_ws(s_trim[seg_s..sp]);
            if part.len > 0 {
                if wrote > 0 { css_append_slice_8192(out, ", "); }
                css_append_desugared_part(p_trim, wrap_is, part, out);
                wrote += 1;
            }
            seg_s = sp + 1;
        }
        sp += 1;
    }
    return wrote > 0 && out.len < 8192;
}

fn css_emit_rule(
    sheet:         StyleSheet&,
    sels:          SelectorList&,
    sel_raw:       const u8[:],
    decl_css:      const u8[:],
    origin:        CssOrigin,
    layer_id:      u32,
    container_idx: i32,
) -> AnserError {
    let max_rules: i64 = sheet.limits.max_css_rules;
    guard sheet.rules.len < max_rules else { return AnserError.CssLimitExceeded; }
    let trimmed_sel = css_trim_ws(sel_raw);
    let sel_start, sel_len, serr = parse_selector_list_append(sels, trimmed_sel, false);
    if serr == AnserError.SelectorLimitExceeded { return AnserError.CssLimitExceeded; }
    if serr != AnserError.Ok || sel_len == 0 { return AnserError.Ok; }

    let decl_start = sheet.decls.len as! u32;
    let derr = parse_declaration_list(decl_css, sheet.limits, sheet.decls, sheet.raw_buf);
    guard derr == AnserError.Ok else { return derr; }
    let decl_len = (sheet.decls.len as! u32) - decl_start;

    sheet.rules.push(ParsedCssRule {
        sel_start:     sel_start,
        sel_len:       sel_len,
        decl_start:    decl_start,
        decl_len:      decl_len,
        layer_id:      layer_id,
        container_idx: container_idx,
        origin:        origin,
        order:         sheet.next_order,
    });
    sheet.next_order += 1;
    return AnserError.Ok;
}

struct CssNestFrame {
    sel_start:      u16  = 0,
    sel_len:        u16  = 0,
    prev_arena_len: i64  = 0,
    pos:            i64  = 0,
    end:            i64  = 0,
    decl_start:     i64  = -1,
    decl_end:       i64  = -1,
    active:         bool = true,
    layer_id:       u32  = LAYER_UNLAYERED,
    container_idx:  i32  = -1,
}

// Scans the next statement inside a nested rule body from `pos..end`.
// Returns `(term, stmt_start, stmt_end)` where `term` is `@`, `{`, `;`, or `0`.
//
// Example:
//   css = "color: red; &.a {}" -> returns ';', 0, 10 and advances pos past ';'
fn css_nest_scan_stmt(css: const u8[:], pos: i64&, end: i64) -> u8, i64, i64 {
    var p = pos;
    while p < end {
        if is_ascii_whitespace(css[p]) { p += 1; continue; }
        if css[p] == '/' && p + 1 < end && css[p + 1] == '*' {
            let _ = css_skip_string_or_comment(css, p);
            continue;
        }
        break;
    }
    pos = p;
    guard p < end else { return 0, end, end; }
    if css[p] == '@' { return '@', p, p; }
    let start = p;
    var pd: i64 = 0;
    var bd: i64 = 0;
    while p < end {
        if css_skip_string_or_comment(css, p) { continue; }
        let b = css[p];
        if b == '(' { pd += 1; } else if b == ')' && pd > 0 { pd -= 1; }
        else if b == '[' { bd += 1; } else if b == ']' && bd > 0 { bd -= 1; }
        else if pd == 0 && bd == 0 && (b == ';' || b == '{') {
            pos = p + 1;
            return b, start, p;
        }
        p += 1;
    }
    pos = end;
    return 0, start, end;
}

fn css_nest_push_frame(
    sel_arena: u8[..8192]&,
    stack:     CssNestFrame[..16]&,
    sel_raw:   const u8[:],
    bstart:    i64,
    bend:      i64,
    active:    bool,
    layer_id:  u32,
    cont_idx:  i32,
) {
    let prev_len = sel_arena.len;
    guard prev_len + sel_raw.len <= 8192 && stack.len < MAX_NEST_DEPTH else { return; }
    sel_arena.append(sel_raw);
    stack.push(CssNestFrame {
        sel_start:      prev_len as! u16,
        sel_len:        sel_raw.len as! u16,
        prev_arena_len: prev_len,
        pos:            bstart,
        end:            bend,
        active:         active,
        layer_id:       layer_id,
        container_idx:  cont_idx,
    });
}

fn css_nest_handle_at(
    sheet:     StyleSheet&,
    sels:      SelectorList&,
    sel_arena: u8[..8192]&,
    stack:     CssNestFrame[..16]&,
    css:       const u8[:],
    viewport:  Viewport,
) -> AnserError {
    let top = stack.len - 1;
    let fr = stack[top];
    var p = fr.pos + 1;
    while p < fr.end && (is_ascii_alnum(css[p]) || css[p] == '-' || css[p] == '_') { p += 1; }
    let kw = css[fr.pos + 1..p];
    let ps, pe, term = css_scan_prelude(css[0..fr.end], p);
    if term != '{' { stack[top].pos = p; return AnserError.Ok; }
    let bstart = p;
    let cb, ok = css_find_matching_delim(css[0..fr.end], bstart, '{', '}');
    let bend = if ok { cb } else { fr.end };
    stack[top].pos = if ok { cb + 1 } else { fr.end };
    guard fr.active && stack.len < MAX_NEST_DEPTH else { return AnserError.Ok; }

    let prelude = if ps >= 0 && pe >= ps && pe <= fr.end { css_trim_ws(css[ps..pe]) } else { "" };
    var next_act = fr.active;
    var next_cidx = fr.container_idx;
    if ascii_eq_ignore_case(kw, "media") {
        next_act = eval_media_query(prelude, viewport);
    } else if ascii_eq_ignore_case(kw, "supports") {
        next_act = eval_supports_cond_with_sels(prelude, sels);
    } else if ascii_eq_ignore_case(kw, "container") {
        let nc, cerr = css_push_container_cond(sheet, prelude, fr.container_idx);
        guard cerr == AnserError.Ok else { return cerr; }
        next_cidx = nc;
    } else {
        return AnserError.Ok;
    }
    let psel = sel_arena[fr.sel_start..fr.sel_start + fr.sel_len];
    var copy_sel: u8[..8192] = [];
    if psel.len <= 8192 { copy_sel.append(psel); }
    css_nest_push_frame(sel_arena, stack, copy_sel[..], bstart, bend, next_act, fr.layer_id, next_cidx);
    return AnserError.Ok;
}

fn css_nest_flush_frame_decls(
    sheet:     StyleSheet&,
    sels:      SelectorList&,
    sel_arena: const u8[:],
    fr:        CssNestFrame&,
    css:       const u8[:],
    origin:    CssOrigin,
) -> AnserError {
    guard fr.decl_start >= 0 && fr.decl_end > fr.decl_start else {
        fr.decl_start = -1;
        fr.decl_end = -1;
        return AnserError.Ok;
    }
    let ds = fr.decl_start;
    let de = fr.decl_end;
    fr.decl_start = -1;
    fr.decl_end = -1;
    guard fr.active else { return AnserError.Ok; }
    let sel_raw = sel_arena[fr.sel_start..fr.sel_start + fr.sel_len];
    return css_emit_rule(sheet, sels, sel_raw, css[ds..de], origin, fr.layer_id, fr.container_idx);
}

fn css_parse_nested_rule_body(
    sheet:    StyleSheet&,
    sels:     SelectorList&,
    st:       const CssSheetState&,
    css:      const u8[:],
    root_sel: const u8[:],
    bstart:   i64,
    bend:     i64,
    origin:   CssOrigin,
    viewport: Viewport,
) -> AnserError {
    var sel_arena: u8[..8192]         = [];
    var desugared: u8[..8192]         = [];
    var stack:     CssNestFrame[..16] = [];
    css_nest_push_frame(
        sel_arena, stack, root_sel, bstart, bend, st.is_active, st.cur_layer_id, st.cur_container_idx,
    );

    while stack.len > 0 {
        let top = stack.len - 1;
        let term, s0, s1 = css_nest_scan_stmt(css, stack[top].pos, stack[top].end);
        if term == 0 {
            if s1 > s0 {
                if stack[top].decl_start < 0 { stack[top].decl_start = s0; }
                stack[top].decl_end = s1;
            }
            let ferr = css_nest_flush_frame_decls(sheet, sels, sel_arena[..], stack[top], css, origin);
            guard ferr == AnserError.Ok else { return ferr; }
            let prev_len = stack[top].prev_arena_len;
            stack.pop();
            while sel_arena.len > prev_len { sel_arena.pop(); }
            continue;
        }
        if term == ';' {
            if stack[top].decl_start < 0 { stack[top].decl_start = s0; }
            stack[top].decl_end = s1;
            continue;
        }
        let ferr = css_nest_flush_frame_decls(sheet, sels, sel_arena[..], stack[top], css, origin);
        guard ferr == AnserError.Ok else { return ferr; }
        if term == '@' {
            let aerr = css_nest_handle_at(sheet, sels, sel_arena, stack, css, viewport);
            guard aerr == AnserError.Ok else { return aerr; }
            continue;
        }
        let cb, ok = css_find_matching_delim(css[0..stack[top].end], stack[top].pos, '{', '}');
        let cstart = stack[top].pos;
        let cend = if ok { cb } else { stack[top].end };
        stack[top].pos = if ok { cb + 1 } else { stack[top].end };
        let psel = sel_arena[stack[top].sel_start..stack[top].sel_start + stack[top].sel_len];
        if stack[top].active && css_desugar_nested_selector(psel, css[s0..s1], desugared) {
            let fr = stack[top];
            css_nest_push_frame(
                sel_arena, stack, desugared[..], cstart, cend, fr.active, fr.layer_id, fr.container_idx,
            );
        }
    }
    return AnserError.Ok;
}

// Parses one qualified style rule `<selector-prelude> { <declarations> }` and advances `pos`.
//
// Example:
//   css = ".a { color: red; }", pos = 0 -> appends 1 ParsedCssRule, advances pos past `}`
fn css_parse_qualified_rule(
    sheet:    StyleSheet&,
    sels:     SelectorList&,
    st:       CssSheetState&,
    css:      const u8[:],
    pos:      i64&,
    origin:   CssOrigin,
    viewport: Viewport,
) -> AnserError {
    st.seen_regular_rule = true;
    let ps, pe, term = css_scan_prelude(css, pos);
    guard term == '{' else { return AnserError.Ok; }

    let body_start = pos;
    let close_b, found_close = css_find_matching_delim(css, body_start, '{', '}');
    let body_end = if found_close { close_b } else { css.len };
    pos = if found_close { close_b + 1 } else { css.len };

    guard st.is_active else { return AnserError.Ok; }
    let sel_raw = css_trim_ws(css[ps..pe]);
    if css_body_has_top_brace(css[body_start..body_end]) {
        return css_parse_nested_rule_body(
            sheet, sels, st, css, sel_raw, body_start, body_end, origin, viewport,
        );
    }
    return css_emit_rule(
        sheet, sels, sel_raw, css[body_start..body_end], origin, st.cur_layer_id, st.cur_container_idx,
    );
}

// Parses a CSS stylesheet iteratively into `sheet` (flat SoA rules, decls, layers, imports).
// Evaluates `@media` against `viewport` and `@supports` inline; skips unknown/unsupported
// at-rules (`@keyframes`, `@font-face`, `@page`, etc.) safely without aborting.
//
// Example:
//   css = ".a { display: none; }" -> adds 1 ParsedCssRule and 1 CssDecl, returns AnserError.Ok
fn parse_stylesheet(
    sheet:      StyleSheet&,
    sels:       SelectorList&,
    css:        const u8[:],
    viewport:   Viewport,
    origin:     CssOrigin   = CssOrigin.Author,
    base_layer: const u8[:] = "",
) -> AnserError {
    let max_b: i64 = sheet.limits.max_css_bytes;
    guard css.len <= max_b && sheet.raw_buf.len + css.len <= max_b else {
        return AnserError.CssLimitExceeded;
    }

    var st = CssSheetState { .. };
    if base_layer.len > 0 {
        css_push_bounded(st.layer_prefix, base_layer);
        let lid, lerr = sheet_intern_layer(sheet, st.layer_prefix[..]);
        guard lerr == AnserError.Ok else { return lerr; }
        st.cur_layer_id = lid;
    }

    let css_len = css.len;
    var pos: i64 = 0;

    while pos < css_len {
        css_skip_ws_comments(css, pos);
        if pos < 0 || pos >= css_len { break; }

        let b = css[pos];
        if b == '}' {
            pos += 1;
            css_pop_block(st);
            continue;
        }
        if b == ';' {
            pos += 1;
            continue;
        }
        if b == '@' {
            let aerr = css_parse_at_rule(sheet, sels, st, css, pos, viewport);
            guard aerr == AnserError.Ok else { return aerr; }
            continue;
        }
        let qerr = css_parse_qualified_rule(sheet, sels, st, css, pos, origin, viewport);
        guard qerr == AnserError.Ok else { return qerr; }
    }
    return AnserError.Ok;
}

fn css_rel_has_token(rel: const u8[:], token: const u8[:]) -> bool {
    let n = rel.len;
    var i: i64 = 0;
    while i < n {
        while i < n && is_ascii_whitespace(rel[i]) { i += 1; }
        let s = i;
        while i < n && !is_ascii_whitespace(rel[i]) { i += 1; }
        if i > s && ascii_eq_ignore_case(rel[s..i], token) { return true; }
    }
    return false;
}

// Iteratively collects `<style>` tags and `<link rel="stylesheet">` elements in
// document order from `doc`, plus the first `<base href>`, skipping `<template>` fragments.
fn collect_document_style_sources(
    doc:           const Engine&,
    out:           StyleSource[>..]&,
    base_href_out: u8[>..]&,
) -> AnserError {
    guard doc.doc_root < doc.nodes.len else { return AnserError.Ok; }
    var cur = doc.nodes[doc.doc_root].first_child;
    var depth: u32 = 1;
    let disabled_atom = lookup_atom(doc, "disabled");

    while cur != NONE_U32 {
        let nd = doc.nodes[cur];
        if nd.kind == NODE_ELEMENT && nd.ns == Namespace.Html {
            if nd.html_tag == HtmlTag.Base && base_href_out.len == 0 {
                let hv, ok = get_attr(doc, cur, ATTR_HREF);
                if ok && hv.len > 0 {
                    base_href_out.append(hv);
                }
            } else if nd.html_tag == HtmlTag.Style {
                out.push(StyleSource {
                    kind:    StyleSourceKind.InlineStyleTag,
                    node_id: cur,
                });
            } else if nd.html_tag == HtmlTag.Link {
                let rel, rok = get_attr(doc, cur, ATTR_REL);
                let is_disabled = disabled_atom != ATOM_NONE && tb_has_attr(doc, cur, disabled_atom);
                if rok && !is_disabled && css_rel_has_token(rel, "stylesheet")
                    && !css_rel_has_token(rel, "alternate")
                    && tb_has_attr(doc, cur, ATTR_HREF)
                {
                    out.push(StyleSource {
                        kind:    StyleSourceKind.ExternalLink,
                        node_id: cur,
                    });
                }
            }
        }

        let skip_ch = nd.kind == NODE_FRAGMENT
            || (nd.kind == NODE_ELEMENT && nd.html_tag == HtmlTag.Noscript
                && doc.scripting == ScriptingMode.Enabled);
        let ch = if skip_ch { NONE_U32 } else { nd.first_child };
        if ch != NONE_U32 && depth < doc.limits.max_depth {
            cur = ch;
            depth += 1;
            continue;
        }
        while cur != doc.doc_root && doc.nodes[cur].next_sibling == NONE_U32 {
            cur = doc.nodes[cur].parent;
            if depth > 0 { depth -= 1; }
            if cur == NONE_U32 { return AnserError.Ok; }
        }
        if cur == doc.doc_root { break; }
        cur = doc.nodes[cur].next_sibling;
    }
    return AnserError.Ok;
}
