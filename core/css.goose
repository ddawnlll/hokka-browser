// ============================================================================
// core/css.goose — CSS parser, selector matcher, cascade, and shared styles
// ============================================================================
//
// WHY
//   Computes visual styles for every element in the Indexed DOM using UA
//   defaults, <style> rules, and inline style="..." attributes, storing
//   deduplicated Style records in eng.styles [M:I6] [M:Y1].
//
// WHAT
//   - CSS rule tokenizer (strips /* comments */, splits selector lists)
//   - Selector matching: tag, .class, #id, tag.class, descendant combinator;
//     each rule's selector is parsed once per cascade pass (ParsedRuleSelector)
//   - Hover invalidation: hover_change_restyles decides whether a hover move
//     can change any matched rule, so pointer moves skip needless restyles
//   - Declaration parser: display, color, background(-color), font-size,
//     font-weight, font-style, font-family, line-height, text-align,
//     text-indent, margin, padding, border, border-width, border-color,
//     border-radius, outline, z-index, width, max-width, overflow, max-height,
//     Grid tracks, named areas and numeric placement
//   - Style inheritance (color, font-size, font-weight, font-style, monospace,
//     line-height, text-align, text-indent, white-space) and shared style table deduplication
//
// WHERE
//   core/hokka.goose ──calls──▶ css_compute_styles() (this file)
//                                │ reads  eng.nodes, eng.attrs, eng.css_buf
//                                │ writes eng.css_rules, eng.styles, eng.grid_text,
//                                │        eng.nodes[i].style_idx
//
// INVARIANTS
//   - Invalid CSS rules or properties are skipped cleanly without crashing.
//   - Every node receives a valid index into eng.styles.
//   - Identical Style structs share one record in eng.styles [M:I6].
//
// MONOGRAPH   [M:Y1] [M:I6] [M:K2] [M:0.5.2§5]
// ============================================================================

import types;
import dom;
import css_tokens;
import css_values;
import css_color;
import css_shorthands;
import css_style_types;
import selector_parser;
import selector_matcher;
import html;

// Trims leading and trailing ASCII whitespace from a byte slice.
fn trim_ws(s: const u8[:]) -> const u8[:] {
    var a: i64 = 0;
    var b: i64 = s.len;
    while a < b && is_space(s[a]) { a += 1; }
    while b > a && is_space(s[b - 1]) { b -= 1; }
    s[a..b]
}

// Parses a floating-point CSS number (optional leading '-', digits, optional '.digits').
fn parse_f32_prefix(s: const u8[:]) -> f32 {
    let t = trim_ws(s);
    if t.len == 0 { return 0.0; }
    var i: i64 = 0;
    var neg = false;
    if t[0] == 45 { neg = true; i = 1; }
    else if t[0] == 43 { i = 1; }
    var val: f32 = 0.0;
    while i < t.len && t[i] >= 48 && t[i] <= 57 {
        val = val * 10.0 + ((t[i] - 48) as f32);
        i += 1;
    }
    if i < t.len && t[i] == 46 {
        i += 1;
        var frac: f32 = 0.1;
        while i < t.len && t[i] >= 48 && t[i] <= 57 {
            val += ((t[i] - 48) as f32) * frac;
            frac *= 0.1;
            i += 1;
        }
    }
    if neg { -val } else { val }
}

// Returns true if trimmed `s` starts with an ASCII digit, '.', '+', or '-'.
fn starts_numeric(s: const u8[:]) -> bool {
    let t = trim_ws(s);
    if t.len == 0 { return false; }
    let c = t[0];
    (c >= 48 && c <= 57) || c == 46 || c == 45 || c == 43
}

// Viewport-relative inputs of CSS unit conversion, copied out of the document's
// Engine so the recursive calc() evaluator takes plain values (Goose §7.8).
struct CalcUnits {
    vw:  f32 = 900.0,
    vh:  f32 = 700.0,
    rem: f32 = 16.0,
}

// Snapshots the document's viewport and root font size for unit conversion.
fn unit_ctx(eng: Engine&) -> CalcUnits {
    return CalcUnits { vw: eng.viewport_w, vh: eng.viewport_h, rem: eng.root_font_size };
}

// Converts a numeric value + CSS unit suffix into pixels, or returns -1e9 on unknown unit.
fn unit_to_px(u: CalcUnits, num: f32, unit: const u8[:], base_em: f32) -> f32 {
    if unit.len == 0 { return if num == 0.0 { 0.0 } else { -1000000000.0 }; }
    if ascii_ieq(unit, "px") { return num; }
    if ascii_ieq(unit, "%") { return (num / 100.0) * base_em; }
    if ascii_ieq(unit, "rem") { return num * u.rem; }
    if ascii_ieq(unit, "em") { return num * base_em; }
    if ascii_ieq(unit, "ch") || ascii_ieq(unit, "ex") { return num * base_em * 0.5; }
    if ascii_ieq(unit, "vw") { return (num / 100.0) * u.vw; }
    if ascii_ieq(unit, "vh") { return (num / 100.0) * u.vh; }
    if ascii_ieq(unit, "vmin") {
        let m = if u.vw < u.vh { u.vw } else { u.vh };
        return (num / 100.0) * m;
    }
    if ascii_ieq(unit, "vmax") {
        let m = if u.vw > u.vh { u.vw } else { u.vh };
        return (num / 100.0) * m;
    }
    if ascii_ieq(unit, "pt") { return num * (96.0 / 72.0); }
    if ascii_ieq(unit, "pc") { return num * 16.0; }
    if ascii_ieq(unit, "in") { return num * 96.0; }
    if ascii_ieq(unit, "cm") { return num * (96.0 / 2.54); }
    if ascii_ieq(unit, "mm") { return num * (96.0 / 25.4); }
    if ascii_ieq(unit, "q") { return num * (96.0 / 101.6); }
    -1000000000.0
}

// Evaluates a CSS math expression (`+`, `-`, `*`, `/`, nested parens, `calc`/`min`/`max`/`clamp`).
recursive fn eval_math_expr(u: CalcUnits, s: const u8[:], pos: i64&, base_em: f32, depth: i32, ok: bool&) -> f32 {
    guard depth < 16 && ok else { ok = false; return 0.0; }
    var v = eval_math_term(u, s, pos, base_em, depth + 1, ok);
    while pos < s.len && ok {
        while pos < s.len && is_space(s[pos]) { pos += 1; }
        if pos >= s.len { break; }
        let op = s[pos];
        if op == 43 || op == 45 { // '+' or '-'
            pos += 1;
            let rhs = eval_math_term(u, s, pos, base_em, depth + 1, ok);
            if op == 43 { v += rhs; } else { v -= rhs; }
        } else {
            break;
        }
    }
    v
}

// Evaluates `*` / `/` terms inside a CSS math expression.
recursive fn eval_math_term(u: CalcUnits, s: const u8[:], pos: i64&, base_em: f32, depth: i32, ok: bool&) -> f32 {
    var v = eval_math_factor(u, s, pos, base_em, depth + 1, ok);
    while pos < s.len && ok {
        while pos < s.len && is_space(s[pos]) { pos += 1; }
        if pos >= s.len { break; }
        let op = s[pos];
        if op == 42 || op == 47 { // '*' or '/'
            pos += 1;
            let rhs = eval_math_factor(u, s, pos, base_em, depth + 1, ok);
            if op == 42 { v *= rhs; }
            else if rhs != 0.0 { v /= rhs; }
            else { ok = false; }
        } else {
            break;
        }
    }
    v
}

// Evaluates a primary factor (number+unit, `(...)`, or `calc`/`min`/`max`/`clamp`).
recursive fn eval_math_factor(u: CalcUnits, s: const u8[:], pos: i64&, base_em: f32, depth: i32, ok: bool&) -> f32 {
    guard depth < 16 && ok else { ok = false; return 0.0; }
    while pos < s.len && is_space(s[pos]) { pos += 1; }
    if pos >= s.len { ok = false; return 0.0; }
    if s[pos] == 40 { // '('
        pos += 1;
        let v = eval_math_expr(u, s, pos, base_em, depth + 1, ok);
        while pos < s.len && is_space(s[pos]) { pos += 1; }
        if pos < s.len && s[pos] == 41 { pos += 1; }
        return v;
    }
    // Check nested calc/min/max/clamp
    var fn_kind: u8 = 0; // 1=calc, 2=min, 3=max, 4=clamp
    if pos + 5 <= s.len && ascii_ieq(s[pos..(pos + 5)], "calc(") { fn_kind = 1; pos += 5; }
    else if pos + 4 <= s.len && ascii_ieq(s[pos..(pos + 4)], "min(") { fn_kind = 2; pos += 4; }
    else if pos + 4 <= s.len && ascii_ieq(s[pos..(pos + 4)], "max(") { fn_kind = 3; pos += 4; }
    else if pos + 6 <= s.len && ascii_ieq(s[pos..(pos + 6)], "clamp(") { fn_kind = 4; pos += 6; }
    if fn_kind != 0 {
        var res = eval_math_expr(u, s, pos, base_em, depth + 1, ok);
        var arg_idx: i32 = 1;
        while pos < s.len && ok {
            while pos < s.len && is_space(s[pos]) { pos += 1; }
            if pos < s.len && s[pos] == 44 { // ','
                pos += 1;
                let nxt = eval_math_expr(u, s, pos, base_em, depth + 1, ok);
                if fn_kind == 2 && nxt < res { res = nxt; }
                else if fn_kind == 3 && nxt > res { res = nxt; }
                else if fn_kind == 4 {
                    if arg_idx == 1 && nxt > res { res = nxt; } // max(min_v, val)
                    else if arg_idx == 2 && nxt < res { res = nxt; } // min(..., max_v)
                }
                arg_idx += 1;
            } else {
                break;
            }
        }
        while pos < s.len && is_space(s[pos]) { pos += 1; }
        if pos < s.len && s[pos] == 41 { pos += 1; }
        return res;
    }
    let rest = s[pos..s.len];
    let nend = css_number_end(rest);
    if nend <= 0 { ok = false; return 0.0; }
    let num = parse_f32_prefix(rest[0..nend]);
    pos += nend;
    let us = pos;
    while pos < s.len && ((s[pos] >= 97 && s[pos] <= 122) || (s[pos] >= 65 && s[pos] <= 90) || s[pos] == 37) {
        pos += 1;
    }
    let unit = s[us..pos];
    if unit.len == 0 { return num; }
    let px = unit_to_px(u, num, unit, base_em);
    if px < -500000000.0 { ok = false; return 0.0; }
    px
}

// Parses a CSS length or math expression into pixels (CSS Values §5, §10).
fn parse_length_px(eng: Engine&, s: const u8[:], base_em: f32) -> f32 {
    let t = trim_ws(s);
    if (t.len >= 5 && ascii_ieq(t[0..5], "calc(")) ||
       (t.len >= 4 && (ascii_ieq(t[0..4], "min(") || ascii_ieq(t[0..4], "max("))) ||
       (t.len >= 6 && ascii_ieq(t[0..6], "clamp(")) {
        var pos: i64 = 0;
        var ok = true;
        let v = eval_math_expr(unit_ctx(eng), t, pos, base_em, 0, ok);
        return if ok { v } else { 0.0 };
    }
    if !starts_numeric(t) { return 0.0; }
    let i = css_number_end(t);
    if i <= 0 { return 0.0; }
    let num = parse_f32_prefix(t[0..i]);
    let unit = t[i..t.len];
    if unit.len == 0 { return num; }
    let px = unit_to_px(unit_ctx(eng), num, unit, base_em);
    if px < -500000000.0 { num } else { px }
}

struct BoxLength {
    value: f32 = 0.0,
    kind:  u8  = 0, // 0=invalid, 1=px, 2=percentage, 3=auto/none
}

// Parses a box length, retaining percentages for layout and rejecting unknown units.
fn parse_box_length(eng: Engine&, t: const u8[:], base_em: f32, allow_negative: bool) -> BoxLength {
    if (t.len >= 5 && ascii_ieq(t[0..5], "calc(")) ||
       (t.len >= 4 && (ascii_ieq(t[0..4], "min(") || ascii_ieq(t[0..4], "max("))) ||
       (t.len >= 6 && ascii_ieq(t[0..6], "clamp(")) {
        var pos: i64 = 0;
        var ok = true;
        let v = eval_math_expr(unit_ctx(eng), t, pos, base_em, 0, ok);
        guard ok && v >= -10000000.0 && v <= 10000000.0 && (allow_negative || v >= 0.0) else {
            return BoxLength { .. };
        }
        return BoxLength { value: v, kind: 1 };
    }
    guard starts_numeric(t) else { return BoxLength { .. }; }
    let i = css_number_end(t);
    guard i > 0 else { return BoxLength { .. }; }
    let n = parse_f32_prefix(t[0..i]);
    guard n >= -10000000.0 && n <= 10000000.0 && (allow_negative || n >= 0.0) else { return BoxLength { .. }; }
    let unit = t[i..t.len];
    if ascii_ieq(unit, "%") { return BoxLength { value: n, kind: 2 }; }
    let px = unit_to_px(unit_ctx(eng), n, unit, base_em);
    if px >= -500000000.0 {
        return BoxLength { value: px, kind: 1 };
    }
    BoxLength { .. }
}

// Returns the end of a CSS decimal token, or zero if it has no digits.
fn css_number_end(t: const u8[:]) -> i64 {
    if t.len == 0 { return 0; }
    var i: i64 = if t[0] == 43 || t[0] == 45 { 1 } else { 0 };
    var digits: i64 = 0;
    while i < t.len && t[i] >= 48 && t[i] <= 57 { i += 1; digits += 1; }
    if i + 1 < t.len && t[i] == 46 && t[i + 1] >= 48 && t[i + 1] <= 57 {
        i += 1;
        while i < t.len && t[i] >= 48 && t[i] <= 57 { i += 1; digits += 1; }
    }
    if digits > 0 { i } else { 0 }
}

// Reads a line-height, retaining em/% until the final font size is known.
fn parse_line_height(eng: Engine&, val: const u8[:]) -> BoxLength {
    if ascii_ieq(val, "normal") { return BoxLength { value: 1.2, kind: 1 }; }
    if val.len > 0 && css_number_end(val) == val.len {
        let n = parse_f32_prefix(val);
        if n >= 0.0 && n <= 10000000.0 { return BoxLength { value: n, kind: 1 }; }
        return BoxLength { .. };
    }
    let len = parse_box_length(eng, val, 1.0, false);
    if len.kind == 0 { return len; }
    if len.kind == 2 { return BoxLength { value: len.value / 100.0, kind: 3 }; }
    if ascii_ieq(val[css_number_end(val)..val.len], "em") { return BoxLength { value: len.value, kind: 3 }; }
    BoxLength { value: len.value, kind: 2 }
}

// Stores a validated family list for both the longhand and shorthand.
fn set_font_family(eng: Engine&, st: Style&, val: const u8[:]) {
    st.font_family_off = eng.text_buf.len as u32;
    eng.text_buf.append(val);
    st.font_family_len = val.len as u32;
    st.is_monospace = if find_ci(val, "mono") >= 0 || find_ci(val, "code") >= 0 || find_ci(val, "cour") >= 0 { 1 } else { 0 };
}

// Reads a supported CSS font-size token, returning -1 for invalid input.
fn read_font_size(eng: Engine&, val: const u8[:], parent_em: f32) -> f32 {
    if ascii_ieq(val, "x-small") { return 11.0; }
    if ascii_ieq(val, "small") { return 13.0; }
    if ascii_ieq(val, "medium") { return 16.0; }
    if ascii_ieq(val, "large") { return 18.0; }
    let len = parse_box_length(eng, val, parent_em, false);
    if len.kind == 0 { return -1.0; }
    let px = if len.kind == 2 { len.value * parent_em / 100.0 } else { len.value };
    if px >= 6.0 && px <= 96.0 { px } else { -1.0 }
}

// Applies optional style/weight, required size and family, and optional /line-height.
fn apply_font_short(eng: Engine&, st: Style&, val: const u8[:], parent_em: f32) {
    var i: i64 = 0;
    var size: f32 = -1.0;
    var weight: u16 = 400;
    var italic: u8 = 0;
    while i < val.len {
        let start = i;
        while i < val.len && !is_space(val[i]) && val[i] != 47 { i += 1; }
        let tok = val[start..i];
        size = read_font_size(eng, tok, parent_em);
        if size >= 0.0 { break; }
        if ascii_ieq(tok, "italic") || ascii_ieq(tok, "oblique") { italic = 1; }
        else if ascii_ieq(tok, "bold") { weight = 700; }
        else if !ascii_ieq(tok, "normal") {
            let n = parse_f32_prefix(tok);
            guard tok.len > 0 && css_number_end(tok) == tok.len && n >= 100.0 && n <= 900.0 else { return; }
            weight = n as u16;
        }
        while i < val.len && is_space(val[i]) { i += 1; }
    }
    guard size >= 0.0 else { return; }
    while i < val.len && is_space(val[i]) { i += 1; }
    var lh = BoxLength { value: 1.2, kind: 1 };
    if i < val.len && val[i] == 47 {
        i += 1;
        while i < val.len && is_space(val[i]) { i += 1; }
        let start = i;
        while i < val.len && !is_space(val[i]) { i += 1; }
        lh = parse_line_height(eng, val[start..i]);
    }
    let family = trim_ws(val[i..val.len]);
    guard lh.kind != 0 && family.len > 0 else { return; }
    st.font_size = size;
    st.font_weight = weight;
    st.is_italic = italic;
    st.line_height = lh.value;
    st.line_height_px = lh.kind - 1;
    set_font_family(eng, st, family);
}

// Commits a valid box length without clearing an earlier declaration on error.
fn store_box_length(units: u32&, target: f32&, bit: u32, length: BoxLength) {
    if length.kind == 0 { return; }
    units = units & ~bit;
    if length.kind == 2 { units = units | bit; }
    target = length.value;
}

// Applies a longhand with its property-specific auto/none value and optional auto-margin bit.
fn set_box_length(eng: Engine&, units: u32&, target: f32&, bit: u32, val: const u8[:], base_em: f32,
                  allow_negative: bool, keyword: const u8[:], fallback: f32, auto_bit: u32) {
    let len = if keyword.len > 0 && ascii_ieq(val, keyword) { BoxLength { value: fallback, kind: 3 } }
              else { parse_box_length(eng, val, base_em, allow_negative) };
    if len.kind == 0 { return; }
    units = units & ~auto_bit;
    if len.kind == 3 { units = units | auto_bit; }
    store_box_length(units, target, bit, len);
}

// Packs ARGB bytes into a u32 color (0xAARRGGBB).
fn argb(a: u32, r: u32, g: u32, b: u32) -> u32 {
    ((a & 255) << 24) | ((r & 255) << 16) | ((g & 255) << 8) | (b & 255)
}

// Resolves a CSS color to packed ARGB (bit 32 set), or returns 0 if unresolved.
fn parse_color(eng: Engine&, raw: const u8[:]) -> u64 {
    let cc, ok = parse_css_color(raw, eng.preferred_dark != 0);
    guard ok else { return 0; }
    if cc.kind == ColorKind.Transparent { return 1 as u64 << 32; }
    guard cc.kind == ColorKind.Rgba else { return 0; }
    let argb_val = ((cc.rgba & 255) << 24) | (cc.rgba >> 8);
    (1 as u64 << 32) | (argb_val as u64)
}

// Applies a valid 1..4-value shorthand in top/right/bottom/left order, atomically.
fn apply_box_shorthand(eng: Engine&, st: Style&, val: const u8[:], margin: bool) {
    var lengths: BoxLength[4] = [BoxLength { .. }; 4];
    var cnt: i64 = 0;
    var i: i64 = 0;
    while i < val.len {
        while i < val.len && is_space(val[i]) { i += 1; }
        let start = i;
        while i < val.len && !is_space(val[i]) { i += 1; }
        if i > start {
            if cnt == 4 { return; }
            let token = val[start..i];
            let len = if margin && ascii_ieq(token, "auto") { BoxLength { kind: 3, .. } }
                      else { parse_box_length(eng, token, st.font_size, margin) };
            if len.kind == 0 { return; }
            lengths[cnt] = len;
            cnt += 1;
        }
    }
    guard cnt > 0 else { return; }
    let r = lengths[if cnt > 1 { 1 } else { 0 }];
    let b = lengths[if cnt > 2 { 2 } else { 0 }];
    let l = if cnt == 4 { lengths[3] } else { r };
    if margin {
        st.box_units = st.box_units & ~(LEN_AUTO_L | LEN_AUTO_R | LEN_AUTO_T | LEN_AUTO_B);
        if l.kind == 3 { st.box_units = st.box_units | LEN_AUTO_L; }
        if r.kind == 3 { st.box_units = st.box_units | LEN_AUTO_R; }
        if lengths[0].kind == 3 { st.box_units = st.box_units | LEN_AUTO_T; }
        if b.kind == 3 { st.box_units = st.box_units | LEN_AUTO_B; }
        store_box_length(st.box_units, st.margin_top, LEN_MARGIN_T, lengths[0]);
        store_box_length(st.box_units, st.margin_right, LEN_MARGIN_R, r);
        store_box_length(st.box_units, st.margin_bottom, LEN_MARGIN_B, b);
        store_box_length(st.box_units, st.margin_left, LEN_MARGIN_L, l);
    } else {
        store_box_length(st.box_units, st.pad_top, LEN_PAD_T, lengths[0]);
        store_box_length(st.box_units, st.pad_right, LEN_PAD_R, r);
        store_box_length(st.box_units, st.pad_bottom, LEN_PAD_B, b);
        store_box_length(st.box_units, st.pad_left, LEN_PAD_L, l);
    }
}

// True if `raw` contains `!important`.
fn has_important(raw: const u8[:]) -> bool {
    let s = trim_ws(raw);
    s.len >= 10 && find_ci(s, "!important") >= 0
}

// Strips trailing `!important` and whitespace from a CSS declaration value.
fn strip_important(raw: const u8[:]) -> const u8[:] {
    let s = trim_ws(raw);
    if s.len >= 10 {
        let idx = find_ci(s, "!important");
        if idx >= 0 { return trim_ws(s[0..idx]); }
    }
    s
}

// If `raw` is `var(--name, fallback)`, returns the trimmed fallback value; otherwise `raw`.
fn unwrap_var_fallback(raw: const u8[:]) -> const u8[:] {
    var s = trim_ws(raw);
    var hops: i32 = 0;
    while hops < 3 && s.len > 5 && ascii_ieq(s[0..4], "var(") && s[s.len - 1] == 41 {
        let inner = s[4..(s.len - 1)];
        var depth: i32 = 0;
        var comma: i64 = -1;
        for i in inner.len {
            if inner[i] == 40 { depth += 1; }
            else if inner[i] == 41 { depth -= 1; }
            else if inner[i] == 44 && depth == 0 { comma = i; break; }
        }
        if comma < 0 { break; }
        s = trim_ws(inner[(comma + 1)..inner.len]);
        hops += 1;
    }
    s
}

// Returns the value of custom property `--name` on `node_idx` or its nearest
// ancestor (CSS Variables §2 inheritance), or empty if unset.
fn css_var_lookup(eng: Engine&, node_idx: u32, name_sl: const u8[:]) -> const u8[:] {
    let name = trim_ws(name_sl);
    var cur = node_idx;
    while cur != NONE_U32 && cur < eng.css_var_start.len {
        let s = eng.css_var_start[cur];
        let e = eng.css_var_end[cur];
        for i in s..e {
            let n .= eng.css_var_names[i];
            let v .= eng.css_var_vals[i];
            let ns = eng.text_buf[(n.val_off as i64)..((n.val_off + n.val_len) as i64)];
            if bytes_eq(ns, name) {
                return eng.text_buf[(v.val_off as i64)..((v.val_off + v.val_len) as i64)];
            }
        }
        cur = eng.nodes[cur].parent;
    }
    ""
}

// Substitutes every `var(--name)` / `var(--name, fallback)` in `raw` using
// per-element inherited custom properties (CSS Variables §2), iterating up to
// 8 passes to resolve nested `var()` references without cyclic loops.
fn substitute_vars(eng: Engine&, node_idx: u32, raw: const u8[:], out: u8[>..]&) {
    out.clear();
    for b in 0..raw.len { out.push(raw[b]); }
    var pass: i32 = 0;
    while pass < 8 && find_ci(out[..], "var(") >= 0 {
        pass += 1;
        eng.var_sub_buf.clear();
        for b in 0..out.len { eng.var_sub_buf.push(out[b]); }
        let src = eng.var_sub_buf[..];
        out.clear();
        var i: i64 = 0;
        var var_count: i32 = 0;
        var changed = false;
        while i < src.len {
            if i + 4 <= src.len && ascii_ieq(src[i..(i + 4)], "var(") {
                if var_count >= 32 { break; }
                var_count += 1;
                var pdepth: i32 = 1;
                var j = i + 4;
                while j < src.len && pdepth > 0 {
                    if src[j] == 40 { pdepth += 1; }
                    else if src[j] == 41 { pdepth -= 1; }
                    if pdepth > 0 { j += 1; }
                }
                let inner = src[(i + 4)..j];
                var comma: i64 = -1;
                var d2: i32 = 0;
                for k in inner.len {
                    if inner[k] == 40 { d2 += 1; }
                    else if inner[k] == 41 { d2 -= 1; }
                    else if inner[k] == 44 && d2 == 0 { comma = k; break; }
                }
                let name = if comma >= 0 { trim_ws(inner[0..comma]) } else { trim_ws(inner) };
                let found = css_var_lookup(eng, node_idx, name);
                if found.len > 0 {
                    for b in 0..found.len { out.push(found[b]); }
                    changed = true;
                } else if comma >= 0 {
                    let fb = trim_ws(inner[(comma + 1)..inner.len]);
                    for b in 0..fb.len { out.push(fb[b]); }
                    changed = true;
                } else {
                    // Invalid at computed-value time: leave the text so the outer
                    // declaration parser rejects it as an unknown token.
                    for b in i..(j + 1) { out.push(src[b]); }
                }
                i = j + 1;
            } else {
                out.push(src[i]);
                i += 1;
            }
        }
        if !changed { break; }
    }
}

// Collects `--name: value` declarations from `decls` for the active node
// range starting at `var_start`, overwriting any prior entry with the same name
// so specificity, source order, inline style, and !important cascade cleanly.
fn collect_node_css_vars(eng: Engine&, var_start: u32, decls: const u8[:], want_important: bool) {
    var i: i64 = 0;
    while i < decls.len {
        var semi = i;
        var depth: i32 = 0;
        while semi < decls.len {
            if decls[semi] == 40 { depth += 1; }
            else if decls[semi] == 41 { depth -= 1; }
            else if decls[semi] == 59 && depth == 0 { break; }
            semi += 1;
        }
        let decl = decls[i..semi];
        var colon: i64 = 0;
        while colon < decl.len && decl[colon] != 58 { colon += 1; }
        if colon < decl.len {
            let prop = trim_ws(decl[0..colon]);
            let val_raw = decl[(colon + 1)..decl.len];
            if prop.len >= 2 && prop[0] == 45 && prop[1] == 45 && has_important(val_raw) == want_important {
                let val = strip_important(val_raw);
                let voff = eng.text_buf.len as u32;
                eng.text_buf.append(val);
                var updated = false;
                for k in var_start..eng.css_var_names.len {
                    let n .= eng.css_var_names[k];
                    let ns = eng.text_buf[(n.val_off as i64)..((n.val_off + n.val_len) as i64)];
                    if bytes_eq(ns, prop) {
                        eng.css_var_vals[k] = Attr { name_off: 0, name_len: 0, val_off: voff, val_len: val.len as u32 };
                        updated = true;
                        break;
                    }
                }
                if !updated {
                    let noff = eng.text_buf.len as u32;
                    eng.text_buf.append(prop);
                    eng.css_var_names.push(Attr { name_off: 0, name_len: 0, val_off: noff, val_len: prop.len as u32 });
                    eng.css_var_vals.push(Attr { name_off: 0, name_len: 0, val_off: voff, val_len: val.len as u32 });
                }
            }
        }
        i = semi + 1;
    }
}

// Keep resolved Grid values until the next cascade, not for the DOM's lifetime.
fn store_grid_text(eng: Engine&, value: const u8[:]) -> u32 {
    let offset = eng.grid_text.len as u32;
    eng.grid_text.append(value);
    return offset;
}

// Parses CSS grid-column / grid-row values: `N`, `span N`, `N / M`, `N / span M` (#56).
fn parse_grid_placement(val: const u8[:], start_out: i16&, span_out: i16&) {
    var start: i32 = 0;
    var end: i32 = 0;
    var span: u16 = 0;
    guard css_parse_grid_shorthand(val, start, end, span) else { return; }
    // The shared parser bounds lines to 10000 and spans to 64.
    start_out = if start > 0 { start as i16 } else { 0 };
    span_out = if span > 0 { span as i16 } else { 1 };
    if start > 0 && end > 0 && start != end {
        // CSS Grid §8.3.1 swaps reversed lines before resolving the span.
        start_out = if start < end { start as i16 } else { end as i16 };
        span_out = if start < end { (end - start) as i16 } else { (start - end) as i16 };
    } else if start == 0 && end > span_out {
        start_out = (end - span_out) as i16;
    }
}

// Resolves `content: attr(name[, fallback])` from the originating element.
// CSS Values 5 §7: a missing attribute yields the fallback, or the empty string.
fn apply_attr_content(eng: Engine&, node_idx: u32, cv: const u8[:], st: Style&) {
    let inner = trim_ws(cv[5..(cv.len - 1)]);
    var name = inner;
    var fallback: const u8[:] = "";
    for i in inner.len {
        if inner[i] == 44 { // ','
            name = trim_ws(inner[0..i]);
            fallback = trim_ws(inner[(i + 1)..inner.len]);
            break;
        }
    }
    if fallback.len >= 2 && ((fallback[0] == 34 && fallback[fallback.len - 1] == 34) ||
                             (fallback[0] == 39 && fallback[fallback.len - 1] == 39)) {
        fallback = fallback[1..(fallback.len - 1)];
    } else {
        fallback = "";
    }
    let a = find_attr(eng, node_idx, name);
    let value = if a.val_len > 0 { eng.text_buf[(a.val_off as i64)..((a.val_off + a.val_len) as i64)] } else { fallback };
    guard value.len > 0 else { st.has_content = 0; st.content_off = 0; st.content_len = 0; return; }
    st.content_off = append_text_bytes(eng, value);
    st.content_len = value.len as u32;
    st.has_content = 1;
}

// Applies one declaration with inherited values provided by the parent's computed style.
fn apply_declaration(eng: Engine&, node_idx: u32, st: Style&, prop_raw: const u8[:], val_raw: const u8[:], parent: Style, want_important: bool) {
    if has_important(val_raw) != want_important { return; }
    let prop = trim_ws(prop_raw);
    // Custom properties are collected separately; never applied as styles.
    if prop.len >= 2 && prop[0] == 45 && prop[1] == 45 { return; }
    let stripped = strip_important(val_raw);
    if ascii_ieq(prop, "content") {
        let cv = trim_ws(stripped);
        if ascii_ieq(cv, "none") || ascii_ieq(cv, "normal") {
            st.has_content = 0;
            st.content_off = 0;
            st.content_len = 0;
        } else if cv.len >= 6 && ascii_ieq(cv[0..5], "attr(") && cv[cv.len - 1] == 41 {
            apply_attr_content(eng, node_idx, cv, st);
        } else {
            // Shared parser: quoted strings with CSS escapes, concatenation
            // and `none`; appends directly into the text buffer.
            var content_buf: u8[>..] = [];
            let gen_box, ok = parse_css_content(cv, content_buf);
            if ok && gen_box && content_buf.len > 0 {
                st.content_off = append_text_bytes(eng, content_buf);
                st.content_len = content_buf.len as u32;
                st.has_content = 1;
            } else {
                st.has_content = 0;
                st.content_off = 0;
                st.content_len = 0;
            }
        }
        return;
    }
    if find_ci(stripped, "var(") >= 0 {
        var owned_copy: u8[>..] = [];
        substitute_vars(eng, node_idx, stripped, owned_copy);
        apply_declaration_value(eng, st, prop, owned_copy[..], parent);
        return;
    }
    let val = unwrap_var_fallback(stripped);
    apply_declaration_value(eng, st, prop, val, parent);
}

// True if CSS `color_scheme` (0=normal/light, 1=dark, 2=light dark) resolves to dark mode.
fn scheme_is_dark(eng: Engine&, cs: u8) -> bool {
    cs == 1 || (cs == 2 && eng.preferred_dark != 0)
}

// Resolves `color` / `background-color` value including CSS Color 4 system colors
// (`Canvas`, `CanvasText`) against `color_scheme`.
fn parse_color_with_scheme(eng: Engine&, raw: const u8[:], cs: u8) -> u64 {
    let t = trim_ws(raw);
    if ascii_ieq(t, "canvas") {
        let c = if scheme_is_dark(eng, cs) { argb(255, 18, 18, 18) } else { argb(255, 255, 255, 255) };
        return (1 as u64 << 32) | (c as u64);
    }
    if ascii_ieq(t, "canvastext") {
        let c = if scheme_is_dark(eng, cs) { argb(255, 255, 255, 255) } else { argb(255, 0, 0, 0) };
        return (1 as u64 << 32) | (c as u64);
    }
    parse_color(eng, t)
}

// True if `tok` is a non-color component of the `background` shorthand.
// Lets the shorthand reject an unknown component instead of applying part of it.
fn is_background_component(tok: const u8[:]) -> bool {
    if tok.len == 1 && tok[0] == 47 { return true; }   // `/` between position and size
    if ascii_ieq(tok, "repeat") || ascii_ieq(tok, "repeat-x") || ascii_ieq(tok, "repeat-y") ||
       ascii_ieq(tok, "no-repeat") || ascii_ieq(tok, "space") || ascii_ieq(tok, "round") ||
       ascii_ieq(tok, "scroll") || ascii_ieq(tok, "fixed") || ascii_ieq(tok, "local") ||
       ascii_ieq(tok, "border-box") || ascii_ieq(tok, "padding-box") ||
       ascii_ieq(tok, "content-box") || ascii_ieq(tok, "left") || ascii_ieq(tok, "right") ||
       ascii_ieq(tok, "top") || ascii_ieq(tok, "bottom") || ascii_ieq(tok, "center") ||
       ascii_ieq(tok, "cover") || ascii_ieq(tok, "contain") || ascii_ieq(tok, "auto") ||
       ascii_ieq(tok, "none") {
        return true;
    }
    if find_ci(tok, "url(") == 0 || find_ci(tok, "gradient(") >= 0 { return true; }
    if find_ci(tok, "image(") == 0 || find_ci(tok, "image-set(") == 0 ||
       find_ci(tok, "cross-fade(") == 0 || find_ci(tok, "element(") == 0 {
        return true;
    }
    // Position/size functions are valid components even though they are not
    // colors and carry no numeric prefix.
    if find_ci(tok, "calc(") == 0 || find_ci(tok, "min(") == 0 ||
       find_ci(tok, "max(") == 0 || find_ci(tok, "clamp(") == 0 ||
       find_ci(tok, "inset(") == 0 || find_ci(tok, "var(") == 0 {
        return true;
    }
    // Numeric lengths and percentages are position or size components.
    let t = trim_ws(tok);
    guard t.len > 0 else { return false; }
    let c = t[0];
    (c == 43 || c == 45 || c == 46 || (c >= 48 && c <= 57))
}

// Sentinel returned by parse_background_color for a `currentcolor` component.
// The caller resolves it from the element's own `color` property.
const CURRENT_COLOR: u64 = 2 as u64 << 32;

// Finds the color of the final background layer, keeping functions intact.
//
// Returns 0 when any layer has an unknown component or more than one color:
// CSS Backgrounds §2.3 then makes the whole declaration invalid.
// `has_color` reports whether a color token was present. A `currentcolor`
// component returns CURRENT_COLOR so the caller can resolve it from `color`.
fn parse_background_color(eng: Engine&, raw: const u8[:], has_color: bool&) -> u64 {
    var starts: i64[16] = [0; 16];
    var ends: i64[16] = [0; 16];
    let layers = css_split_top_commas(raw, starts, ends);
    var color: u64 = 0;
    var found = false;
    var li: i64 = 0;
    while li < layers {
        let layer = raw[starts[li]..ends[li]];
        // Separate bounds: css_split_value_tokens overwrites its outputs, and
        // reusing the comma bounds would corrupt the next layer's slice.
        var t_starts: i64[16] = [0; 16];
        var t_ends: i64[16] = [0; 16];
        let parts = css_split_value_tokens(layer, t_starts, t_ends);
        guard parts > 0 else { return 0; }
        var i: i64 = 0;
        while i < parts {
            let tok = layer[t_starts[i]..t_ends[i]];
            let candidate = parse_color(eng, tok);
            if candidate != 0 || ascii_ieq(tok, "currentcolor") {
                // CSS Backgrounds §2.3: only the final layer may carry a color.
                guard li + 1 == layers && !found else { return 0; }
                found = true;
                color = if ascii_ieq(tok, "currentcolor") { CURRENT_COLOR } else { candidate };
            } else {
                guard is_background_component(tok) else { return 0; }
            }
            i += 1;
        }
        li += 1;
    }
    has_color = found;
    if found { color } else { 1 as u64 << 32 }
}

// Sets uniform border width and color across all 4 sides (for UA defaults).
fn set_ua_border(st: Style&, w: f32, c: u32) {
    st.border_width = w; st.border_top_w = w; st.border_right_w = w; st.border_bottom_w = w; st.border_left_w = w;
    st.border_color = c; st.border_top_c = c; st.border_right_c = c; st.border_bottom_c = c; st.border_left_c = c;
}

// Parses a CSS border-width token (thin/medium/thick or length) into pixels.
fn parse_border_w_tok(eng: Engine&, tok: const u8[:], font_size: f32) -> f32 {
    if ascii_ieq(tok, "thin") { return 1.0; }
    if ascii_ieq(tok, "medium") { return 3.0; }
    if ascii_ieq(tok, "thick") { return 5.0; }
    parse_length_px(eng, tok, font_size)
}

// Applies width/color/style to a bitmask of border sides (1=top, 2=right, 4=bottom, 8=left).
fn apply_border_side(eng: Engine&, st: Style&, sides: u8, val: const u8[:], mode: u8) {
    var set_w = false;
    var w: f32 = 0.0;
    var set_c = false;
    var c: u32 = 0;
    if mode == 1 {
        set_w = true;
        w = parse_border_w_tok(eng, val, st.font_size);
    } else if mode == 2 {
        if ascii_ieq(trim_ws(val), "currentcolor") {
            st.border_current |= sides;
        } else {
            st.border_current &= ~sides;
            let pc = parse_color_with_scheme(eng, val, st.color_scheme);
            if (pc >> 32) != 0 { set_c = true; c = (pc & 4294967295) as u32; }
        }
    } else if mode == 3 {
        if ascii_ieq(val, "none") || ascii_ieq(val, "hidden") { set_w = true; w = 0.0; }
    } else {
        var i: i64 = 0;
        var has_none = false;
        while i < val.len {
            while i < val.len && is_space(val[i]) { i += 1; }
            let s = i;
            while i < val.len && !is_space(val[i]) { i += 1; }
            if i > s {
                let tok = val[s..i];
                if ascii_ieq(tok, "none") || ascii_ieq(tok, "hidden") {
                    has_none = true;
                } else {
                    if ascii_ieq(tok, "currentcolor") {
                        st.border_current |= sides;
                        continue;
                    }
                    let pc = parse_color_with_scheme(eng, tok, st.color_scheme);
                    if (pc >> 32) != 0 {
                        st.border_current &= ~sides;
                        set_c = true; c = (pc & 4294967295) as u32;
                    } else if (tok[0] >= 48 && tok[0] <= 57) || ascii_ieq(tok, "thin") || ascii_ieq(tok, "medium") || ascii_ieq(tok, "thick") {
                        set_w = true; w = parse_border_w_tok(eng, tok, st.font_size);
                    }
                }
            }
        }
        if has_none { set_w = true; w = 0.0; }
    }
    if (sides & 1) != 0 { if set_w { st.border_top_w = w; } if set_c { st.border_top_c = c; st.border_c_set |= 1; } }
    if (sides & 2) != 0 { if set_w { st.border_right_w = w; } if set_c { st.border_right_c = c; st.border_c_set |= 2; } }
    if (sides & 4) != 0 { if set_w { st.border_bottom_w = w; } if set_c { st.border_bottom_c = c; st.border_c_set |= 4; } }
    if (sides & 8) != 0 { if set_w { st.border_left_w = w; } if set_c { st.border_left_c = c; st.border_c_set |= 8; } }
    if sides == 15 {
        if set_w { st.border_width = w; }
        if set_c { st.border_color = c; }
    }
}

// Applies an already-substituted declaration value.
fn apply_declaration_value(eng: Engine&, st: Style&, prop: const u8[:], val: const u8[:], parent: Style) {
    if prop.len == 0 || val.len == 0 { return; }
    if val.len >= 4 && ascii_ieq(val[0..4], "var(") { return; }

    if ascii_ieq(prop, "all") {
        if ascii_ieq(val, "initial") {
            st = Style { display: DISPLAY_INLINE, .. };
        } else if ascii_ieq(val, "inherit") {
            // CSS Cascade §all-shorthand: even display and sizing inherit.
            // Custom properties live outside Style.
            st = parent;
        } else if ascii_ieq(val, "unset") {
            // Earlier declarations on this element are not inherited values.
            st = Style {
                display: DISPLAY_INLINE,
                color: parent.color,
                color_scheme: parent.color_scheme,
                font_size: parent.font_size,
                font_weight: parent.font_weight,
                font_family_off: parent.font_family_off,
                font_family_len: parent.font_family_len,
                is_italic: parent.is_italic,
                is_monospace: parent.is_monospace,
                line_height: parent.line_height,
                line_height_px: parent.line_height_px,
                list_none: parent.list_none,
                text_align: parent.text_align,
                text_indent: parent.text_indent,
                box_units: parent.box_units & LEN_TEXT_INDENT,
                vis_hidden: parent.vis_hidden,
                white_space: parent.white_space,
                text_deco: parent.text_deco,
                ..
            };
        }
        return;
    }

    if ascii_ieq(prop, "display") {
        if ascii_ieq(val, "none") { st.display = DISPLAY_NONE; }
        else if ascii_ieq(val, "contents") { st.display = DISPLAY_CONTENTS; }
        else if ascii_ieq(val, "inline-block") { st.display = DISPLAY_INLINE_BLOCK; }
        else if ascii_ieq(val, "inline-flex") { st.display = DISPLAY_INLINE_FLEX; }
        else if ascii_ieq(val, "inline-grid") { st.display = DISPLAY_INLINE_GRID; }
        else if ascii_ieq(val, "inline") { st.display = DISPLAY_INLINE; }
        else if ascii_ieq(val, "flex") { st.display = DISPLAY_FLEX; }
        else if ascii_ieq(val, "grid") { st.display = DISPLAY_GRID; }
        else { st.display = DISPLAY_BLOCK; }
    } else if ascii_ieq(prop, "position") {
        if ascii_ieq(val, "relative") { st.position = POS_RELATIVE; }
        else if ascii_ieq(val, "absolute") { st.position = POS_ABSOLUTE; }
        else if ascii_ieq(val, "fixed") { st.position = POS_FIXED; }
        else { st.position = POS_STATIC; }
    } else if ascii_ieq(prop, "top") {
        set_box_length(eng, st.box_units, st.pos_top, LEN_TOP, val, st.font_size, true, "auto", -1e9, 0);
    } else if ascii_ieq(prop, "left") {
        set_box_length(eng, st.box_units, st.pos_left, LEN_LEFT, val, st.font_size, true, "auto", -1e9, 0);
    } else if ascii_ieq(prop, "right") {
        set_box_length(eng, st.box_units, st.pos_right, LEN_RIGHT, val, st.font_size, true, "auto", -1e9, 0);
    } else if ascii_ieq(prop, "bottom") {
        set_box_length(eng, st.box_units, st.pos_bottom, LEN_BOTTOM, val, st.font_size, true, "auto", -1e9, 0);
    } else if ascii_ieq(prop, "z-index") {
        if ascii_ieq(val, "auto") { st.z_index = 0; }
        else { st.z_index = parse_f32_prefix(val) as i32; }
    } else if ascii_ieq(prop, "min-width") {
        set_box_length(eng, st.box_units, st.min_width, LEN_MIN_WIDTH, val, st.font_size, false, "auto", 0.0, 0);
    } else if ascii_ieq(prop, "min-height") {
        set_box_length(eng, st.box_units, st.min_height, LEN_MIN_HEIGHT, val, st.font_size, false, "auto", 0.0, 0);
    } else if ascii_ieq(prop, "max-height") {
        set_box_length(eng, st.box_units, st.max_height, LEN_MAX_HEIGHT, val, st.font_size, false, "none", -1.0, 0);
    } else if ascii_ieq(prop, "font") {
        if ascii_ieq(val, "inherit") {
            st.font_size = parent.font_size;
            st.font_weight = parent.font_weight;
            st.is_italic = parent.is_italic;
            st.line_height = parent.line_height;
            st.line_height_px = parent.line_height_px;
            st.font_family_off = parent.font_family_off;
            st.font_family_len = parent.font_family_len;
            st.is_monospace = parent.is_monospace;
        } else { apply_font_short(eng, st, val, parent.font_size); }
    } else if ascii_ieq(prop, "visibility") {
        if ascii_ieq(val, "hidden") || ascii_ieq(val, "collapse") { st.vis_hidden = 1; }
        else if ascii_ieq(val, "visible") { st.vis_hidden = 0; }
    } else if ascii_ieq(prop, "clip") || ascii_ieq(prop, "clip-path") {
        if find_ci(val, "rect(1px") >= 0 || find_ci(val, "rect(0") >= 0 || find_ci(val, "inset(50%") >= 0 {
            st.vis_hidden = 1;
        }
    } else if ascii_ieq(prop, "list-style") || ascii_ieq(prop, "list-style-type") {
        st.list_none = if find_ci(val, "none") >= 0 { 1 } else { 0 };
    } else if ascii_ieq(prop, "text-decoration") || ascii_ieq(prop, "text-decoration-line") {
        if find_ci(val, "none") >= 0 { st.text_deco = 0; }
        else if find_ci(val, "underline") >= 0 { st.text_deco = 1; }
        else if find_ci(val, "line-through") >= 0 { st.text_deco = 2; }
    } else if ascii_ieq(prop, "contain") {
        st.contain_paint = if find_ci(val, "paint") >= 0 || find_ci(val, "layout") >= 0 ||
                              find_ci(val, "strict") >= 0 || find_ci(val, "content") >= 0 { 1 } else { 0 };
    } else if ascii_ieq(prop, "color-scheme") {
        let prev_dark = scheme_is_dark(eng, st.color_scheme);
        let has_dark = find_ci(val, "dark") >= 0;
        let has_light = find_ci(val, "light") >= 0;
        if has_dark && has_light { st.color_scheme = 2; }
        else if has_dark { st.color_scheme = 1; }
        else { st.color_scheme = 0; }
        let now_dark = scheme_is_dark(eng, st.color_scheme);
        let prev_ua = if prev_dark { argb(255, 255, 255, 255) } else { argb(255, 0, 0, 0) };
        if st.color == prev_ua {
            st.color = if now_dark { argb(255, 255, 255, 255) } else { argb(255, 0, 0, 0) };
        }
    } else if ascii_ieq(prop, "color") {
        if ascii_ieq(trim_ws(val), "currentcolor") {
            st.color = parent.color;
        } else {
            let c = parse_color_with_scheme(eng, val, st.color_scheme);
            if (c >> 32) != 0 { st.color = (c & 4294967295) as u32; }
        }
    } else if ascii_ieq(prop, "vertical-align") {
        if ascii_ieq(val, "middle") { st.vertical_align = 1; }
        else if ascii_ieq(val, "top") { st.vertical_align = 2; }
        else if ascii_ieq(val, "bottom") { st.vertical_align = 3; }
        else { st.vertical_align = 0; }
    } else if ascii_ieq(prop, "opacity") {
        let o = parse_f32_prefix(val);
        if o >= 0.0 && o <= 1.0 { st.opacity = o; }
    } else if ascii_ieq(prop, "background-color") {
        if ascii_ieq(trim_ws(val), "currentcolor") {
            st.bg_current = 1;
        } else {
            st.bg_current = 0;
            let c = parse_color_with_scheme(eng, val, st.color_scheme);
            if (c >> 32) != 0 { st.bg_color = (c & 4294967295) as u32; }
        }
    } else if ascii_ieq(prop, "background-image") {
        set_bg_image_url(eng, st, val);
    } else if ascii_ieq(prop, "mask-image") || ascii_ieq(prop, "-webkit-mask-image") || ascii_ieq(prop, "mask") {
        if st.bg_img_len == 0 { set_bg_image_url(eng, st, val); }
    } else if ascii_ieq(prop, "background-position") {
        apply_bg_position(eng, st, val);
    } else if ascii_ieq(prop, "background-size") {
        apply_bg_size(eng, st, val);
    } else if ascii_ieq(prop, "background-repeat") {
        // CSS Backgrounds §3.5: repeat on both axes, no-repeat on neither,
        // repeat-x = repeat/repeat-x only, repeat-y = only y.
        let has_x = find_ci(val, "repeat-x") >= 0;
        let has_y = find_ci(val, "repeat-y") >= 0;
        if find_ci(val, "no-repeat") >= 0 {
            st.bg_repeat = 0;
            st.bg_repeat_y = 0;
        } else if has_x {
            st.bg_repeat = 1;
            st.bg_repeat_y = 0;
        } else if has_y {
            st.bg_repeat = 0;
            st.bg_repeat_y = 1;
        } else if ascii_ieq(val, "repeat") {
            st.bg_repeat = 1;
            st.bg_repeat_y = 1;
        }
    } else if ascii_ieq(prop, "background") {
        // Shorthand: extract color, url(), and repeat position/size layers.
        var has_color = false;
        let c = parse_background_color(eng, val, has_color);
        guard c != 0 else { return; }   // unknown component: keep the previous value
        if has_color {
            if c == CURRENT_COLOR {
                st.bg_current = 1;
            } else {
                st.bg_current = 0;
                st.bg_color = (c & 4294967295) as u32;
            }
        }
        if find_ci(val, "url(") >= 0 { set_bg_image_url(eng, st, val); }
        if find_ci(val, "no-repeat") >= 0 { st.bg_repeat = 0; st.bg_repeat_y = 0; }
        else if find_ci(val, "repeat-x") >= 0 { st.bg_repeat = 1; st.bg_repeat_y = 0; }
        else if find_ci(val, "repeat-y") >= 0 { st.bg_repeat = 0; st.bg_repeat_y = 1; }
    } else if ascii_ieq(prop, "outline") {
        // CSS UI §3: `outline: <width> <style> <color>`; `outline: none` clears it.
        var i: i64 = 0;
        var saw_style = false;
        var saw_width = false;
        var saw_color = false;
        while i < val.len {
            while i < val.len && is_space(val[i]) { i += 1; }
            let s = i;
            var depth: i32 = 0;
            while i < val.len && (!is_space(val[i]) || depth > 0) {
                if val[i] == 40 { depth += 1; }
                else if val[i] == 41 && depth > 0 { depth -= 1; }
                i += 1;
            }
            if i > s {
                let tok = val[s..i];
                if ascii_ieq(tok, "none") || ascii_ieq(tok, "hidden") {
                    st.outline_style = 0;
                    saw_style = true;
                } else if ascii_ieq(tok, "solid") || ascii_ieq(tok, "dotted") || ascii_ieq(tok, "dashed") ||
                          ascii_ieq(tok, "double") || ascii_ieq(tok, "groove") || ascii_ieq(tok, "ridge") ||
                          ascii_ieq(tok, "inset") || ascii_ieq(tok, "outset") || ascii_ieq(tok, "auto") {
                    st.outline_style = 1;
                    saw_style = true;
                } else if ascii_ieq(tok, "thin") {
                    st.outline_width = 1.0; saw_width = true;
                } else if ascii_ieq(tok, "medium") {
                    st.outline_width = 3.0; saw_width = true;
                } else if ascii_ieq(tok, "thick") {
                    st.outline_width = 5.0; saw_width = true;
                } else if ascii_ieq(tok, "currentcolor") {
                    st.outline_current = 1;
                    saw_color = true;
                } else {
                    let c = parse_color(eng, tok);
                    if (c >> 32) != 0 {
                        st.outline_current = 0;
                        st.outline_color = (c & 4294967295) as u32;
                        saw_color = true;
                    } else if starts_numeric(tok) {
                        let ow = parse_length_px(eng, tok, st.font_size);
                        st.outline_width = if ow > 0.0 { ow } else { 0.0 };
                        saw_width = true;
                    }
                }
            }
        }
        if !saw_style { st.outline_style = 0; }
        if st.outline_style != 0 && !saw_width { st.outline_width = 3.0; }
        if st.outline_style != 0 && !saw_color { st.outline_current = 1; }
    } else if ascii_ieq(prop, "outline-width") {
        if ascii_ieq(val, "thin") { st.outline_width = 1.0; }
        else if ascii_ieq(val, "medium") { st.outline_width = 3.0; }
        else if ascii_ieq(val, "thick") { st.outline_width = 5.0; }
        else if starts_numeric(val) {
            let ow = parse_length_px(eng, val, st.font_size);
            st.outline_width = if ow > 0.0 { ow } else { 0.0 };
        }
    } else if ascii_ieq(prop, "outline-color") {
        if ascii_ieq(trim_ws(val), "currentcolor") {
            st.outline_current = 1;
        } else {
            st.outline_current = 0;
            let c = parse_color(eng, val);
            if (c >> 32) != 0 { st.outline_color = (c & 4294967295) as u32; }
        }
    } else if ascii_ieq(prop, "outline-style") {
        if ascii_ieq(val, "none") || ascii_ieq(val, "hidden") { st.outline_style = 0; }
        else {
            st.outline_style = 1;
            if st.outline_width == 0.0 { st.outline_width = 3.0; }
            if st.outline_color == 0 { st.outline_color = st.color; }
        }
    } else if ascii_ieq(prop, "float") {
        // CSS 2.1 §9.1: only left floats are packed into rows; right floats
        // fall back to normal block flow (not used by the portal grids).
        if ascii_ieq(val, "left") { st.float = 1; }
        else if ascii_ieq(val, "right") { st.float = 2; }
        else { st.float = 0; }
    } else if ascii_ieq(prop, "clear") {
        // CSS 2.1 §9.4.2: left/both start a new float row below all floats.
        if ascii_ieq(val, "left") { st.clear = 1; }
        else if ascii_ieq(val, "right") { st.clear = 2; }
        else if ascii_ieq(val, "both") { st.clear = 3; }
        else { st.clear = 0; }
    } else if ascii_ieq(prop, "font-size") {
        let px = read_font_size(eng, val, parent.font_size);
        if px >= 0.0 { st.font_size = px; }
    } else if ascii_ieq(prop, "font-weight") {
        if ascii_ieq(val, "bold") { st.font_weight = 700; }
        else if ascii_ieq(val, "normal") { st.font_weight = 400; }
        else {
            let w = parse_f32_prefix(val) as i32;
            if w >= 100 && w <= 900 { st.font_weight = w as u16; }
        }
    } else if ascii_ieq(prop, "font-style") {
        st.is_italic = if ascii_ieq(val, "italic") { 1 } else { 0 };
    } else if ascii_ieq(prop, "font-family") {
        set_font_family(eng, st, val);
    } else if ascii_ieq(prop, "line-height") {
        let lh = parse_line_height(eng, val);
        if lh.kind != 0 {
            st.line_height = lh.value;
            st.line_height_px = lh.kind - 1;
        }
    } else if ascii_ieq(prop, "text-align") {
        if ascii_ieq(val, "center") { st.text_align = 1; }
        else if ascii_ieq(val, "right") { st.text_align = 2; }
        else { st.text_align = 0; }
    } else if ascii_ieq(prop, "text-indent") {
        // CSS Text §4.1: <length> | <percentage> | inherit (negative allowed).
        if ascii_ieq(val, "inherit") {
            st.text_indent = parent.text_indent;
            st.box_units = (st.box_units & ~LEN_TEXT_INDENT) | (parent.box_units & LEN_TEXT_INDENT);
        } else {
            set_box_length(eng, st.box_units, st.text_indent, LEN_TEXT_INDENT, val, st.font_size, true, "", 0.0, 0);
        }
    } else if ascii_ieq(prop, "margin") {
        apply_box_shorthand(eng, st, val, true);
    } else if ascii_ieq(prop, "margin-top") { set_box_length(eng, st.box_units, st.margin_top, LEN_MARGIN_T, val, st.font_size, true, "auto", 0.0, LEN_AUTO_T); }
    else if ascii_ieq(prop, "margin-right") { set_box_length(eng, st.box_units, st.margin_right, LEN_MARGIN_R, val, st.font_size, true, "auto", 0.0, LEN_AUTO_R); }
    else if ascii_ieq(prop, "margin-bottom") { set_box_length(eng, st.box_units, st.margin_bottom, LEN_MARGIN_B, val, st.font_size, true, "auto", 0.0, LEN_AUTO_B); }
    else if ascii_ieq(prop, "margin-left") { set_box_length(eng, st.box_units, st.margin_left, LEN_MARGIN_L, val, st.font_size, true, "auto", 0.0, LEN_AUTO_L); }
    else if ascii_ieq(prop, "padding") {
        apply_box_shorthand(eng, st, val, false);
    } else if ascii_ieq(prop, "padding-top") { set_box_length(eng, st.box_units, st.pad_top, LEN_PAD_T, val, st.font_size, false, "", 0.0, 0); }
    else if ascii_ieq(prop, "padding-right") { set_box_length(eng, st.box_units, st.pad_right, LEN_PAD_R, val, st.font_size, false, "", 0.0, 0); }
    else if ascii_ieq(prop, "padding-bottom") { set_box_length(eng, st.box_units, st.pad_bottom, LEN_PAD_B, val, st.font_size, false, "", 0.0, 0); }
    else if ascii_ieq(prop, "padding-left") { set_box_length(eng, st.box_units, st.pad_left, LEN_PAD_L, val, st.font_size, false, "", 0.0, 0); }
    else if ascii_ieq(prop, "border-width") { apply_border_side(eng, st, 15, val, 1); }
    else if ascii_ieq(prop, "border-color") { apply_border_side(eng, st, 15, val, 2); }
    else if ascii_ieq(prop, "border-style") { apply_border_side(eng, st, 15, val, 3); }
    else if ascii_ieq(prop, "border-radius") { st.border_radius = parse_length_px(eng, val, st.font_size); }
    else if ascii_ieq(prop, "border") { apply_border_side(eng, st, 15, val, 0); }
    else if ascii_ieq(prop, "border-top") { apply_border_side(eng, st, 1, val, 0); }
    else if ascii_ieq(prop, "border-right") { apply_border_side(eng, st, 2, val, 0); }
    else if ascii_ieq(prop, "border-bottom") { apply_border_side(eng, st, 4, val, 0); }
    else if ascii_ieq(prop, "border-left") { apply_border_side(eng, st, 8, val, 0); }
    else if ascii_ieq(prop, "border-top-width") { apply_border_side(eng, st, 1, val, 1); }
    else if ascii_ieq(prop, "border-right-width") { apply_border_side(eng, st, 2, val, 1); }
    else if ascii_ieq(prop, "border-bottom-width") { apply_border_side(eng, st, 4, val, 1); }
    else if ascii_ieq(prop, "border-left-width") { apply_border_side(eng, st, 8, val, 1); }
    else if ascii_ieq(prop, "border-top-color") { apply_border_side(eng, st, 1, val, 2); }
    else if ascii_ieq(prop, "border-right-color") { apply_border_side(eng, st, 2, val, 2); }
    else if ascii_ieq(prop, "border-bottom-color") { apply_border_side(eng, st, 4, val, 2); }
    else if ascii_ieq(prop, "border-left-color") { apply_border_side(eng, st, 8, val, 2); }
    else if ascii_ieq(prop, "border-top-style") { apply_border_side(eng, st, 1, val, 3); }
    else if ascii_ieq(prop, "border-right-style") { apply_border_side(eng, st, 2, val, 3); }
    else if ascii_ieq(prop, "border-bottom-style") { apply_border_side(eng, st, 4, val, 3); }
    else if ascii_ieq(prop, "border-left-style") { apply_border_side(eng, st, 8, val, 3); } else if ascii_ieq(prop, "width") {
        set_box_length(eng, st.box_units, st.width, LEN_WIDTH, val, st.font_size, false, "auto", -1.0, 0);
    } else if ascii_ieq(prop, "height") {
        set_box_length(eng, st.box_units, st.height, LEN_HEIGHT, val, st.font_size, false, "auto", -1.0, 0);
    } else if ascii_ieq(prop, "max-width") {
        set_box_length(eng, st.box_units, st.max_width, LEN_MAX_WIDTH, val, st.font_size, false, "none", -1.0, 0);
    } else if ascii_ieq(prop, "box-sizing") {
        st.box_sizing = if ascii_ieq(val, "border-box") { 1 } else { 0 };
    } else if ascii_ieq(prop, "overflow") || ascii_ieq(prop, "overflow-x") || ascii_ieq(prop, "overflow-y") {
        st.overflow_hide = if ascii_ieq(val, "hidden") || ascii_ieq(val, "clip") { 1 } else { 0 };
    } else if ascii_ieq(prop, "order") {
        st.flex_order = parse_f32_prefix(val) as i32;
    } else if ascii_ieq(prop, "flex-direction") {
        st.flex_dir = if ascii_ieq(val, "column") { 1 } else { 0 };
    } else if ascii_ieq(prop, "justify-content") {
        if ascii_ieq(val, "center") { st.justify = 1; }
        else if ascii_ieq(val, "space-between") { st.justify = 2; }
        else if ascii_ieq(val, "flex-end") || ascii_ieq(val, "end") { st.justify = 3; }
        else if ascii_ieq(val, "space-around") { st.justify = 4; }
        else { st.justify = 0; }
    } else if ascii_ieq(prop, "align-items") {
        if ascii_ieq(val, "flex-start") || ascii_ieq(val, "start") { st.align_items = 1; }
        else if ascii_ieq(val, "center") { st.align_items = 2; }
        else if ascii_ieq(val, "flex-end") || ascii_ieq(val, "end") { st.align_items = 3; }
        else { st.align_items = 0; }
    } else if ascii_ieq(prop, "justify-items") {
        if ascii_ieq(val, "start") || ascii_ieq(val, "flex-start") { st.justify_items = 1; }
        else if ascii_ieq(val, "center") { st.justify_items = 2; }
        else if ascii_ieq(val, "end") || ascii_ieq(val, "flex-end") { st.justify_items = 3; }
        else { st.justify_items = 0; }
    } else if ascii_ieq(prop, "align-self") {
        if ascii_ieq(val, "stretch") { st.align_self = 1; }
        else if ascii_ieq(val, "flex-start") || ascii_ieq(val, "start") { st.align_self = 2; }
        else if ascii_ieq(val, "center") { st.align_self = 3; }
        else if ascii_ieq(val, "flex-end") || ascii_ieq(val, "end") { st.align_self = 4; }
        else { st.align_self = 0; }
    } else if ascii_ieq(prop, "white-space") {
        if ascii_ieq(val, "nowrap") { st.white_space = 1; }
        else if ascii_ieq(val, "pre") || ascii_ieq(val, "pre-wrap") { st.white_space = 2; }
        else { st.white_space = 0; }
    } else if ascii_ieq(prop, "grid-template") {
        if ascii_ieq(val, "none") {
            st.grid_rows_len = 0;
            st.grid_cols_len = 0;
            st.grid_areas_len = 0;
            return;
        }
        let slash = css_find_top_level_slash(val);
        guard slash > 0 else { return; }
        let rows = trim_ws(val[0..slash]);
        let columns = trim_ws(val[slash + 1..val.len]);
        // Validate both sides before resetting any earlier longhands.
        var tracks: CssLength[>..] = [];
        var calculations: CalcNode[>..] = [];
        let _, _, _, valid_rows = css_parse_grid_template(rows, UnitCtx { .. }, calculations, tracks);
        let _, _, _, valid_columns = css_parse_grid_template(columns, UnitCtx { .. }, calculations, tracks);
        guard valid_rows && valid_columns else { return; }
        st.grid_rows_off = store_grid_text(eng, rows);
        st.grid_rows_len = rows.len as u32;
        st.grid_cols_off = store_grid_text(eng, columns);
        st.grid_cols_len = columns.len as u32;
        st.grid_areas_len = 0;
    } else if ascii_ieq(prop, "grid-template-areas") {
        if ascii_ieq(val, "none") || ascii_ieq(val, "initial") || ascii_ieq(val, "unset") {
            st.grid_areas_len = 0;
            return;
        }
        var areas: GridAreaDef[..32] = [];
        let _, _, valid = parse_grid_area_map(val, areas);
        guard valid else { return; }
        st.grid_areas_off = store_grid_text(eng, val);
        st.grid_areas_len = val.len as u32;
    } else if ascii_ieq(prop, "grid-area") {
        // SKIP: escaped area names and named line fallback need token decoding (#56).
        guard css_starts_ident(val, 0) else { return; }
        for byte in val {
            if !css_is_ident_byte(byte) { return; }
        }
        if ascii_ieq(val, "span") || ascii_ieq(val, "default") ||
           ascii_ieq(val, "revert") || ascii_ieq(val, "revert-layer") { return; }
        if ascii_ieq(val, "inherit") {
            st.grid_name_off = parent.grid_name_off;
            st.grid_name_len = parent.grid_name_len;
            st.grid_col_start = parent.grid_col_start;
            st.grid_row_start = parent.grid_row_start;
            st.grid_col_span = parent.grid_col_span;
            st.grid_row_span = parent.grid_row_span;
            return;
        }
        let named = !ascii_ieq(val, "auto") && !ascii_ieq(val, "initial") && !ascii_ieq(val, "unset");
        st.grid_name_len = if named { val.len as u32 } else { 0 };
        if named { st.grid_name_off = store_grid_text(eng, val); }
        // Each axis may be independently overridden by grid-row or grid-column.
        st.grid_col_start = if named { -1 } else { 0 };
        st.grid_row_start = st.grid_col_start;
        st.grid_col_span = 1;
        st.grid_row_span = 1;
    } else if ascii_ieq(prop, "grid-template-columns") {
        st.grid_cols_off = store_grid_text(eng, val);
        st.grid_cols_len = val.len as u32;
    } else if ascii_ieq(prop, "grid-template-rows") {
        st.grid_rows_off = store_grid_text(eng, val);
        st.grid_rows_len = val.len as u32;
    } else if ascii_ieq(prop, "grid-auto-flow") {
        st.grid_auto_flow = if find_ci(val, "column") >= 0 { 1 } else { 0 };
    } else if ascii_ieq(prop, "grid-column") {
        parse_grid_placement(val, st.grid_col_start, st.grid_col_span);
    } else if ascii_ieq(prop, "grid-row") {
        parse_grid_placement(val, st.grid_row_start, st.grid_row_span);
    } else if ascii_ieq(prop, "flex-grow") {
        let g = parse_f32_prefix(val);
        if g >= 0.0 { st.flex_grow = g; }
    } else if ascii_ieq(prop, "flex-shrink") {
        let s = parse_f32_prefix(val);
        if s >= 0.0 { st.flex_shrink = s; }
    } else if ascii_ieq(prop, "flex-basis") {
        if ascii_ieq(val, "auto") || ascii_ieq(val, "content") { st.flex_basis = -1.0; }
        else if starts_numeric(val) { st.flex_basis = parse_length_px(eng, val, st.font_size); }
    } else if ascii_ieq(prop, "flex") {
        if ascii_ieq(val, "none") {
            st.flex_grow = 0.0; st.flex_shrink = 0.0; st.flex_basis = -1.0;
        } else if ascii_ieq(val, "auto") {
            st.flex_grow = 1.0; st.flex_shrink = 1.0; st.flex_basis = -1.0;
        } else {
            var tok_idx: i32 = 0;
            var pi: i64 = 0;
            while pi < val.len && tok_idx < 3 {
                while pi < val.len && is_space(val[pi]) { pi += 1; }
                let ps = pi;
                while pi < val.len && !is_space(val[pi]) { pi += 1; }
                if pi > ps {
                    let tok = val[ps..pi];
                    if tok_idx == 0 {
                        st.flex_grow = parse_f32_prefix(tok);
                        st.flex_shrink = 1.0;
                        st.flex_basis = 0.0;
                    } else if tok_idx == 1 {
                        if ascii_ieq(tok, "auto") { st.flex_basis = -1.0; }
                        else if tok.len >= 2 && (tok[tok.len - 1] == 120 || tok[tok.len - 1] == 109 || tok[tok.len - 1] == 37) {
                            st.flex_basis = parse_length_px(eng, tok, st.font_size);
                        } else {
                            st.flex_shrink = parse_f32_prefix(tok);
                        }
                    } else {
                        if ascii_ieq(tok, "auto") { st.flex_basis = -1.0; }
                        else { st.flex_basis = parse_length_px(eng, tok, st.font_size); }
                    }
                    tok_idx += 1;
                }
            }
        }
    } else if ascii_ieq(prop, "flex-wrap") {
        if ascii_ieq(val, "wrap") { st.flex_wrap = 1; }
        else if ascii_ieq(val, "wrap-reverse") { st.flex_wrap = 2; }
        else { st.flex_wrap = 0; }
    } else if ascii_ieq(prop, "flex-flow") {
        var fi: i64 = 0;
        while fi < val.len {
            while fi < val.len && is_space(val[fi]) { fi += 1; }
            if fi >= val.len { break; }
            let fs = fi;
            while fi < val.len && !is_space(val[fi]) { fi += 1; }
            let tok = val[fs..fi];
            if ascii_ieq(tok, "column") || ascii_ieq(tok, "column-reverse") { st.flex_dir = 1; }
            else if ascii_ieq(tok, "row") || ascii_ieq(tok, "row-reverse") { st.flex_dir = 0; }
            else if ascii_ieq(tok, "wrap") { st.flex_wrap = 1; }
            else if ascii_ieq(tok, "wrap-reverse") { st.flex_wrap = 2; }
            else if ascii_ieq(tok, "nowrap") { st.flex_wrap = 0; }
        }
    } else if ascii_ieq(prop, "row-gap") {
        st.row_gap = parse_length_px(eng, val, st.font_size);
    } else if ascii_ieq(prop, "column-gap") {
        st.gap = parse_length_px(eng, val, st.font_size);
    } else if ascii_ieq(prop, "gap") {
        var gi: i64 = 0;
        while gi < val.len && !is_space(val[gi]) { gi += 1; }
        let g1 = parse_length_px(eng, val[0..gi], st.font_size);
        st.row_gap = g1;
        let rest = trim_ws(val[gi..val.len]);
        st.gap = if rest.len > 0 { parse_length_px(eng, rest, st.font_size) } else { g1 };
    }
}

// Applies a semicolon-separated CSS declaration block onto `st`.
fn apply_decl_block(eng: Engine&, node_idx: u32, st: Style&, decls: const u8[:], parent: Style, want_important: bool) {
    var i: i64 = 0;
    while i < decls.len {
        // Split on top-level ';' only, so data: URLs with ';' inside url()
        // do not truncate the declaration.
        var semi = i;
        var depth: i32 = 0;
        while semi < decls.len {
            if decls[semi] == 40 { depth += 1; }
            else if decls[semi] == 41 { depth -= 1; }
            else if decls[semi] == 59 && depth == 0 { break; }
            semi += 1;
        }
        let decl = decls[i..semi];
        // Split on first top-level ':' so url(data:...) keeps its colon.
        var colon: i64 = 0;
        var d2: i32 = 0;
        while colon < decl.len {
            if decl[colon] == 40 { d2 += 1; }
            else if decl[colon] == 41 { d2 -= 1; }
            else if decl[colon] == 58 && d2 == 0 { break; }
            colon += 1;
        }
        if colon < decl.len {
            apply_declaration(eng, node_idx, st, decl[0..colon], decl[(colon + 1)..decl.len], parent, want_important);
        }
        i = semi + 1;
    }
}

// Strips surrounding single or double quotes and whitespace from a CSS token.
fn unquote_css(raw: const u8[:]) -> const u8[:] {
    let s = trim_ws(raw);
    if s.len >= 2 && ((s[0] == 34 && s[s.len - 1] == 34) || (s[0] == 39 && s[s.len - 1] == 39)) {
        return s[1..(s.len - 1)];
    }
    s
}

// Finds the first `url(...)` token in `val` at or after `from`; returns the
// byte offset of `url(` or -1. Used only to test presence.
fn find_url_token(val: const u8[:], from: i64) -> i64 {
    var p = from;
    while p + 4 <= val.len {
        if ascii_ieq(val[p..(p + 4)], "url(") { return p; }
        p += 1;
    }
    -1
}

// Copies the nth `url(...)` inner text in `val` into text_buf; returns Attr
// with val_off/val_len set, or val_len 0 when absent. Skips data: URLs whose
// payload contains ')' (percent-encoded SVGs) by matching quotes first.
fn nth_url_into_buf(eng: Engine&, val: const u8[:], nth: i32) -> Attr {
    var seen: i32 = 0;
    var p: i64 = 0;
    while p + 4 <= val.len {
        if ascii_ieq(val[p..(p + 4)], "url(") {
            var q = p + 4;
            while q < val.len && is_space(val[q]) { q += 1; }
            var inner_start: i64 = q;
            var inner_end: i64 = q;
            if q < val.len && (val[q] == 34 || val[q] == 39) {
                let quote = val[q];
                let s = q + 1;
                var e = s;
                while e < val.len && val[e] != quote { e += 1; }
                inner_start = s;
                inner_end = e;
                q = e + 1;
                while q < val.len && val[q] != 41 { q += 1; }
            } else {
                let s = q;
                while q < val.len && val[q] != 41 { q += 1; }
                let trimmed = trim_ws(val[s..q]);
                // Recompute start/end after trim.
                inner_start = s;
                while inner_start < q && is_space(val[inner_start]) { inner_start += 1; }
                inner_end = q;
                while inner_end > inner_start && is_space(val[inner_end - 1]) { inner_end -= 1; }
                let _ = trimmed;
            }
            if seen == nth {
                if inner_end <= inner_start { return Attr { .. }; }
                let off = eng.text_buf.len as u32;
                eng.text_buf.append(val[inner_start..inner_end]);
                return Attr { name_off: 0, name_len: 0, val_off: off, val_len: (inner_end - inner_start) as u32 };
            }
            seen += 1;
            p = q + 1;
        } else {
            p += 1;
        }
    }
    Attr { .. }
}

// Parses `background-image` / `background` url() into the style. The first
// url() layer wins (last layer is on top in CSS, but Hokka paints one layer
// and gradient/transparent layers carry no raster). `none` clears the image.
fn set_bg_image_url(eng: Engine&, st: Style&, val: const u8[:]) {
    if ascii_ieq(val, "none") {
        st.bg_img_len = 0;
        return;
    }
    let u = nth_url_into_buf(eng, val, 0);
    if u.val_len > 0 {
        st.bg_img_off = u.val_off;
        st.bg_img_len = u.val_len;
    }
}

// Parses one axis token of background-position: length or keyword.
fn parse_bg_pos_token(eng: Engine&, tok: const u8[:], is_x: bool, font_size: f32) -> f32 {
    if ascii_ieq(tok, "left") || ascii_ieq(tok, "top") { return 0.0; }
    if ascii_ieq(tok, "right") || ascii_ieq(tok, "bottom") { return -1.0; } // marker: handled below
    if ascii_ieq(tok, "center") { return -2.0; }
    if starts_numeric(tok) { return parse_length_px(eng, tok, font_size); }
    0.0
}

// Applies `background-position` (px lengths and left/center/right keywords).
// Percentages resolve against the element box at paint time via bg_size_pct.
fn apply_bg_position(eng: Engine&, st: Style&, val: const u8[:]) {
    var toks: f32[2] = [0.0, 0.0];
    var ntok: i32 = 0;
    var pct_x = false;
    var pct_y = false;
    var i: i64 = 0;
    while i < val.len && ntok < 2 {
        while i < val.len && is_space(val[i]) { i += 1; }
        let s = i;
        while i < val.len && !is_space(val[i]) && val[i] != 47 { i += 1; }
        if i > s {
            let tok = val[s..i];
            if tok.len > 0 && tok[tok.len - 1] == 37 {
                let n = parse_f32_prefix(tok);
                if ntok == 0 { toks[0] = n; pct_x = true; } else { toks[1] = n; pct_y = true; }
            } else if ascii_ieq(tok, "right") || ascii_ieq(tok, "bottom") {
                if ntok == 0 { toks[0] = 100.0; pct_x = true; } else { toks[1] = 100.0; pct_y = true; }
            } else if ascii_ieq(tok, "center") {
                if ntok == 0 { toks[0] = 50.0; pct_x = true; } else { toks[1] = 50.0; pct_y = true; }
            } else if ascii_ieq(tok, "left") || ascii_ieq(tok, "top") {
                if ntok == 0 { toks[0] = 0.0; pct_x = true; } else { toks[1] = 0.0; pct_y = true; }
            } else {
                if ntok == 0 { toks[0] = parse_length_px(eng, tok, st.font_size); }
                else { toks[1] = parse_length_px(eng, tok, st.font_size); }
            }
            ntok += 1;
        }
    }
    // Store percentages as negative markers resolved in layout against box size.
    // layout.emit_background resolves: value < -1000 means percent / 100.
    if pct_x { st.bg_pos_x = -1000.0 - toks[0]; } else { st.bg_pos_x = toks[0]; }
    if pct_y { st.bg_pos_y = -1000.0 - toks[1]; } else if ntok > 1 { st.bg_pos_y = toks[1]; } else { st.bg_pos_y = 0.0; }
    // bg_size_pct is reused as flag that either axis used % (layout checks markers).
}

// Applies `background-size`: `auto`, `cover`, `contain`, or W H lengths/%.
fn apply_bg_size(eng: Engine&, st: Style&, val: const u8[:]) {
    if find_ci(val, "cover") >= 0 || find_ci(val, "contain") >= 0 {
        st.bg_size_w = -2.0; // cover/contain marker
        st.bg_size_h = -1.0;
        st.bg_size_pct = 1;
        return;
    }
    var vals: f32[2] = [-1.0, -1.0];
    var pcts: u8 = 0;
    var n: i32 = 0;
    var i: i64 = 0;
    while i < val.len && n < 2 {
        while i < val.len && is_space(val[i]) { i += 1; }
        let s = i;
        while i < val.len && !is_space(val[i]) { i += 1; }
        if i > s {
            let tok = val[s..i];
            if ascii_ieq(tok, "auto") { vals[n] = -1.0; }
            else if tok.len > 0 && tok[tok.len - 1] == 37 {
                vals[n] = parse_f32_prefix(tok);
                pcts = 1;
            } else {
                vals[n] = parse_length_px(eng, tok, st.font_size);
            }
            n += 1;
        }
    }
    if n > 0 {
        st.bg_size_w = vals[0];
        st.bg_size_h = if n > 1 { vals[1] } else { -1.0 };
        st.bg_size_pct = pcts;
    }
}

// Extracts @font-face family and url(...) entries into eng.font_faces [M:0.5.2§10b].
fn parse_font_face_block(eng: Engine&, decls: const u8[:]) {
    var fam_off: u32 = 0;
    var fam_len: u32 = 0;
    var src_start: i64 = 0;
    var src_end: i64 = 0;

    var i: i64 = 0;
    while i < decls.len {
        var semi = i;
        while semi < decls.len && decls[semi] != 59 { semi += 1; }
        let decl = decls[i..semi];
        var colon: i64 = 0;
        while colon < decl.len && decl[colon] != 58 { colon += 1; }
        if colon < decl.len {
            let prop = trim_ws(decl[0..colon]);
            let val = trim_ws(decl[(colon + 1)..decl.len]);
            if ascii_ieq(prop, "font-family") {
                let fam = unquote_css(val);
                if fam.len > 0 {
                    fam_off = eng.text_buf.len as u32;
                    eng.text_buf.append(fam);
                    fam_len = fam.len as u32;
                }
            } else if ascii_ieq(prop, "src") {
                src_start = i + colon + 1;
                src_end = semi;
            }
        }
        i = semi + 1;
    }

    if fam_len == 0 || src_end <= src_start { return; }
    let src_val = decls[src_start..src_end];
    var p: i64 = 0;
    while p + 4 < src_val.len {
        if ascii_ieq(src_val[p..(p + 4)], "url(") {
            var q = p + 4;
            while q < src_val.len && src_val[q] != 41 { q += 1; } // ')'
            let u = unquote_css(src_val[(p + 4)..q]);
            if u.len > 0 {
                let u_off = eng.text_buf.len as u32;
                eng.text_buf.append(u);
                eng.font_faces.push(Attr {
                    name_off: fam_off,
                    name_len: fam_len,
                    val_off: u_off,
                    val_len: u.len as u32,
                });
            }
            p = q + 1;
        } else {
            p += 1;
        }
    }
}

// Evaluates a single media feature expression `(feat)` or `(feat: val)`.
// Returns 1=true, 0=false, -1=unknown (Kleene 3-valued logic for MQ4 `not`).
fn eval_media_feature(eng: Engine&, feat_raw: const u8[:]) -> i32 {
    let f = trim_ws(feat_raw);
    if f.len == 0 { return -1; }
    var colon: i64 = -1;
    for k in f.len { if f[k] == 58 { colon = k; break; } }
    if colon < 0 { return -1; } // bare `(unknown)` is unknown in MQ4
    let name = trim_ws(f[0..colon]);
    let val = trim_ws(f[(colon + 1)..f.len]);
    let vw = eng.viewport_w;
    let vh = eng.viewport_h;
    if ascii_ieq(name, "prefers-color-scheme") {
        if ascii_ieq(val, "light") { return if eng.preferred_dark == 0 { 1 } else { 0 }; }
        if ascii_ieq(val, "dark") { return if eng.preferred_dark != 0 { 1 } else { 0 }; }
        return -1;
    }
    let px = if val.len > 5 && ascii_ieq(val[0..5], "calc(") {
        parse_length_px(eng, val[5..val.len], 16.0)
    } else {
        parse_length_px(eng, val, 16.0)
    };
    if ascii_ieq(name, "min-width") { return if vw >= px { 1 } else { 0 }; }
    if ascii_ieq(name, "max-width") { return if vw <= px { 1 } else { 0 }; }
    if ascii_ieq(name, "width") { return if vw == px { 1 } else { 0 }; }
    if ascii_ieq(name, "min-height") { return if vh >= px { 1 } else { 0 }; }
    if ascii_ieq(name, "max-height") { return if vh <= px { 1 } else { 0 }; }
    if ascii_ieq(name, "height") { return if vh == px { 1 } else { 0 }; }
    -1
}

// Evaluates one comma-free @media query item per Media Queries Level 4.
fn single_media_query_matches(eng: Engine&, q_raw: const u8[:]) -> bool {
    var q = trim_ws(q_raw);
    if q.len == 0 { return true; }
    var negate = false;
    if q.len >= 4 && ascii_ieq(q[0..3], "not") && q[3] <= 32 {
        negate = true;
        q = trim_ws(q[3..q.len]);
    } else if q.len >= 5 && ascii_ieq(q[0..4], "only") && q[4] <= 32 {
        q = trim_ws(q[4..q.len]);
    }
    var res: i32 = 1; // 1=true, 0=false, -1=unknown
    var i: i64 = 0;
    var needs_and = false;
    if q.len > 0 && q[0] != 40 {
        var tok = CssTokenizer { .. };
        let kind, err = next_css_token(tok, q);
        guard err == AnserError.Ok && kind == CssTokKind.Ident else { return false; }
        let mtype = tok.text_buf[..];
        guard !ascii_ieq(mtype, "not") && !ascii_ieq(mtype, "only") &&
              !ascii_ieq(mtype, "and") && !ascii_ieq(mtype, "or") else { return false; }
        // As in the donor, an unsupported media type is false before query negation.
        res = if ascii_ieq(mtype, "all") || ascii_ieq(mtype, "screen") { 1 } else { 0 };
        i = tok.end_pos;
        needs_and = true;
    }
    while i < q.len {
        while i < q.len && q[i] <= 32 { i += 1; }
        if i >= q.len { break; }
        if needs_and {
            guard i + 3 < q.len && ascii_ieq(q[i..(i + 3)], "and") && q[i + 3] <= 32 else { return false; }
            i += 3;
            while i < q.len && q[i] <= 32 { i += 1; }
        }
        guard i < q.len && q[i] == 40 else { return false; }
        var depth: i32 = 1;
        let fs = i + 1;
        i += 1;
        while i < q.len && depth > 0 {
            if q[i] == 40 { depth += 1; }
            else if q[i] == 41 { depth -= 1; }
            if depth > 0 { i += 1; }
        }
        guard depth == 0 else { return false; }
        let fres = eval_media_feature(eng, q[fs..i]);
        i += 1;
        if fres == -1 { return false; } // unknown feature -> false even under `not`
        if fres == 0 { res = 0; }
        needs_and = true;
    }
    if negate { res == 0 } else { res == 1 }
}

// Evaluates a CSS @media prelude list against `eng.viewport_w` / `eng.viewport_h` (MQ4).
fn media_query_matches(eng: Engine&, prelude: const u8[:]) -> bool {
    let p = trim_ws(prelude);
    if p.len == 0 { return true; }
    var s: i64 = 0;
    var paren: i32 = 0;
    for i in 0..p.len {
        if p[i] == 40 { paren += 1; }
        else if p[i] == 41 { paren -= 1; }
        else if p[i] == 44 && paren == 0 {
            if single_media_query_matches(eng, p[s..i]) { return true; }
            s = i + 1;
        }
    }
    single_media_query_matches(eng, p[s..p.len])
}

// Interns a CSS @layer name in declaration order, returning its 0-based priority (#103).
fn intern_css_layer(eng: Engine&, name: const u8[:]) -> u32 {
    let t = trim_ws(name);
    if t.len > 0 {
        for idx in 0..eng.css_layers.len {
            let l .= eng.css_layers[idx];
            if l.name_len > 0 {
                let existing = eng.text_buf[(l.name_off as i64)..((l.name_off + l.name_len) as i64)];
                if existing == t { return idx as u32; }
            }
        }
    }
    let off = append_text_bytes(eng, t);
    let id = eng.css_layers.len as u32;
    eng.css_layers.push(Attr { name_off: off, name_len: t.len as u32, .. });
    id
}

// Parses CSS rules within `src[range_start..range_end]`, recursing into @media / @supports / @layer.
recursive fn parse_css_range(eng: Engine&, src: const u8[:], range_start: i64, range_end: i64, order: u32&, cur_layer: u32) {
    guard eng.tree_depth < 64 else { return; }
    eng.tree_depth += 1;
    var i: i64 = range_start;
    while i < range_end {
        while i < range_end && is_space(src[i]) { i += 1; }
        if i >= range_end { break; }
        // Skip CSS comments /* ... */
        if i + 1 < range_end && src[i] == 47 && src[i + 1] == 42 {
            i += 2;
            while i + 1 < range_end && !(src[i] == 42 && src[i + 1] == 47) { i += 1; }
            if i + 1 < range_end { i += 2; } else { i = range_end; }
            continue;
        }
        let sel_start = i;
        while i < range_end && src[i] != 123 && src[i] != 59 { i += 1; } // '{' or ';'
        if i >= range_end { break; }
        if src[i] == 59 {
            let stmt = trim_ws(src[sel_start..i]);
            if stmt.len >= 6 && ascii_ieq(stmt[0..6], "@layer") {
                var p: i64 = 6;
                while p < stmt.len {
                    var q = p;
                    while q < stmt.len && stmt[q] != 44 { q += 1; }
                    let lname = trim_ws(stmt[p..q]);
                    if lname.len > 0 { let _ = intern_css_layer(eng, lname); }
                    p = q + 1;
                }
            }
            i += 1;
            continue;
        }
        let sel_end = i;
        i += 1;
        let decl_start = i;
        var depth: i32 = 1;
        while i < range_end && depth > 0 {
            if src[i] == 123 { depth += 1; }
            else if src[i] == 125 { depth -= 1; }
            if depth > 0 { i += 1; }
        }
        let decl_end = i;
        if i < range_end { i += 1; }

        let full_sel = trim_ws(src[sel_start..sel_end]);
        if full_sel.len == 0 { continue; }
        if full_sel[0] == 64 {
            if ascii_ieq(full_sel, "@font-face") {
                parse_font_face_block(eng, src[decl_start..decl_end]);
            } else if full_sel.len >= 6 && ascii_ieq(full_sel[0..6], "@media") {
                if media_query_matches(eng, full_sel[6..full_sel.len]) {
                    parse_css_range(eng, src, decl_start, decl_end, order, cur_layer);
                }
            } else if full_sel.len >= 9 && ascii_ieq(full_sel[0..9], "@supports") {
                if eval_supports_cond(full_sel[9..full_sel.len]) {
                    parse_css_range(eng, src, decl_start, decl_end, order, cur_layer);
                }
            } else if full_sel.len >= 6 && ascii_ieq(full_sel[0..6], "@layer") {
                let lname = trim_ws(full_sel[6..full_sel.len]);
                let sub_layer = if cur_layer == 4294967295 { intern_css_layer(eng, lname) } else { cur_layer };
                parse_css_range(eng, src, decl_start, decl_end, order, sub_layer);
            }
            continue;
        }

        // CSS Selectors §4.1: if any selector in a comma-separated list has an undeclared
        // namespace prefix (e.g. `foo|div`), the entire rule is invalid and dropped.
        var has_invalid_ns = false;
        var brk: i32 = 0;
        for si in sel_start..sel_end {
            let ch = src[si];
            if ch == 91 { brk += 1; }
            else if ch == 93 && brk > 0 { brk -= 1; }
            else if ch == 124 && brk == 0 {
                // Allow `|tag` or `*|tag`, reject `prefix|tag` unless followed by `=` (`[a|=b]`).
                if si + 1 < sel_end && src[si + 1] != 61 && si > sel_start &&
                   src[si - 1] != 42 && src[si - 1] > 32 && src[si - 1] != 44 && src[si - 1] != 40 {
                    has_invalid_ns = true;
                    break;
                }
            }
        }
        if has_invalid_ns { continue; }

        // Split comma-separated selector list into individual CssRule entries.
        var p = sel_start;
        while p < sel_end {
            var c = p;
            var paren: i32 = 0;
            while c < sel_end {
                if src[c] == 40 { paren += 1; }
                else if src[c] == 41 { paren -= 1; }
                else if src[c] == 44 && paren == 0 { break; }
                c += 1;
            }
            var a = p;
            var b = c;
            while a < b && is_space(src[a]) { a += 1; }
            while b > a && is_space(src[b - 1]) { b -= 1; }
            var pseudo: u8 = 0;
            if b - a >= 8 && ascii_ieq(src[(b - 8)..b], "::before") {
                pseudo = 1; b -= 8;
            } else if b - a >= 7 && ascii_ieq(src[(b - 7)..b], ":before") {
                pseudo = 1; b -= 7;
            } else if b - a >= 7 && ascii_ieq(src[(b - 7)..b], "::after") {
                pseudo = 2; b -= 7;
            } else if b - a >= 6 && ascii_ieq(src[(b - 6)..b], ":after") {
                pseudo = 2; b -= 6;
            }
            while b > a && is_space(src[b - 1]) { b -= 1; }
            if b > a {
                // Compute specificity: #id=100, .class=10, tag=1.
                var spec: u32 = 0;
                for k in a..b {
                    if src[k] == 35 { spec += 100; }
                    else if src[k] == 46 { spec += 10; }
                }
                if src[a] != 35 && src[a] != 46 && src[a] != 42 { spec += 1; }
                if pseudo != 0 { spec += 1; }
                eng.css_rules.push(CssRule {
                    sel_off: a as u32,
                    sel_len: (b - a) as u32,
                    decl_off: decl_start as u32,
                    decl_len: (decl_end - decl_start) as u32,
                    spec: spec,
                    order: order,
                    layer_order: cur_layer,
                    pseudo: pseudo,
                });
                order += 1;
            }
            p = c + 1;
        }
    }
    eng.tree_depth -= 1;
}

// Parses eng.css_buf into eng.css_rules (stripping /* comments */ and evaluating @media).
fn parse_doc_stylesheet(eng: Engine&) {
    eng.css_rules.clear();
    eng.css_layers.clear();
    eng.font_faces.clear();
    let src = eng.css_buf[..];
    var order: u32 = 0;
    parse_css_range(eng, src, 0, src.len, order, 4294967295);
}

// Returns true if space-separated class attribute of `dense` contains `cls`.
fn element_has_class(eng: Engine&, dense: u32, cls: const u8[:]) -> bool {
    let a = find_attr(eng, dense, "class");
    if a.val_len == 0 { return false; }
    let val = eng.text_buf[(a.val_off as i64)..((a.val_off + a.val_len) as i64)];
    var i: i64 = 0;
    while i < val.len {
        while i < val.len && is_space(val[i]) { i += 1; }
        let s = i;
        while i < val.len && !is_space(val[i]) { i += 1; }
        if i > s && ascii_ieq(val[s..i], cls) { return true; }
    }
    false
}

// Returns true if simple selector `part` (tag, .class, #id, [attr], :not(...)) matches `dense`.
recursive fn match_simple_selector(eng: Engine&, dense: u32, part: const u8[:]) -> bool {
    if part.len == 0 { return false; }
    if part.len == 1 && part[0] == 42 { return true; } // '*'

    var i: i64 = 0;
    // Optional leading tag name.
    if part[0] != 46 && part[0] != 35 && part[0] != 58 && part[0] != 91 {
        while i < part.len && part[i] != 46 && part[i] != 35 && part[i] != 58 && part[i] != 91 { i += 1; }
        let tslice = part[0..i];
        if !(tslice.len == 1 && tslice[0] == 42) {
            let want_tag = lookup_tag(tslice);
            if want_tag != TAG_UNKNOWN {
                if eng.nodes[dense].tag != want_tag { return false; }
            } else {
                let nd .= eng.nodes[dense];
                if nd.tag != TAG_UNKNOWN || nd.text_len == 0 { return false; }
                if !ascii_ieq(eng.text_buf[(nd.text_off as i64)..((nd.text_off + nd.text_len) as i64)], tslice) {
                    return false;
                }
            }
        }
    }
    // Zero or more .class, #id, [attr], or :pseudo qualifiers.
    while i < part.len {
        let kind = part[i];
        i += 1;
        if kind == 91 { // '[' attribute selector
            let s = i;
            while i < part.len && part[i] != 93 { i += 1; }
            let inside = part[s..i];
            if i < part.len { i += 1; }
            var eq: i64 = 0;
            while eq < inside.len && inside[eq] != 61 { eq += 1; }
            if eq == inside.len {
                if !has_attr(eng, dense, trim_ws(inside)) { return false; }
            } else {
                let aname = trim_ws(inside[0..eq]);
                let aval = unquote_css(inside[(eq + 1)..inside.len]);
                let a = find_attr(eng, dense, aname);
                if a.val_len == 0 { return false; }
                if !ascii_ieq(eng.text_buf[(a.val_off as i64)..((a.val_off + a.val_len) as i64)], aval) {
                    return false;
                }
            }
            continue;
        }
        if kind == 58 { // ':' pseudo-class / pseudo-element
            if i < part.len && part[i] == 58 { return false; } // ::before / ::after
            let s = i;
            while i < part.len && part[i] != 46 && part[i] != 35 && part[i] != 58 && part[i] != 91 && part[i] != 40 {
                i += 1;
            }
            let pname = part[s..i];
            if i < part.len && part[i] == 40 {
                let ps = i + 1;
                var d: i32 = 1;
                i += 1;
                while i < part.len && d > 0 {
                    if part[i] == 40 { d += 1; }
                    else if part[i] == 41 { d -= 1; }
                    if d > 0 { i += 1; }
                }
                let inner = trim_ws(part[ps..i]);
                if i < part.len { i += 1; }
                if ascii_ieq(pname, "not") {
                    if match_simple_selector(eng, dense, inner) { return false; }
                    continue;
                }
                if ascii_ieq(pname, "nth-child") {
                    // Count 1-based element index among parent's element children.
                    var idx: i32 = 1;
                    var psib = eng.nodes[dense].prev_sibling;
                    while psib != NONE_U32 {
                        if eng.nodes[psib].kind == NODE_ELEMENT { idx += 1; }
                        psib = eng.nodes[psib].prev_sibling;
                    }
                    if ascii_ieq(inner, "odd") {
                        if (idx % 2) != 1 { return false; }
                        continue;
                    }
                    if ascii_ieq(inner, "even") {
                        if (idx % 2) != 0 { return false; }
                        continue;
                    }
                    let want = parse_f32_prefix(inner) as i32;
                    if want <= 0 || idx != want { return false; }
                    continue;
                }
                return false;
            }
            if ascii_ieq(pname, "root") {
                if eng.nodes[dense].tag != TAG_HTML { return false; }
                continue;
            }
            if ascii_ieq(pname, "first-child") {
                var psib = eng.nodes[dense].prev_sibling;
                while psib != NONE_U32 {
                    if eng.nodes[psib].kind == NODE_ELEMENT { return false; }
                    psib = eng.nodes[psib].prev_sibling;
                }
                continue;
            }
            if ascii_ieq(pname, "visited") {
                // An <a href=""> targets the current document URL, which is visited per HTML/WPT.
                if eng.nodes[dense].tag == TAG_A && has_attr(eng, dense, "href") {
                    let ha = find_attr(eng, dense, "href");
                    if ha.val_len == 0 { continue; }
                }
                return false;
            }
            // :focus matches the live focused element (form.goose owns the
            // focus model); autofocus elements also match on load so authors'
            // focus styles paint exactly as in Chrome. Attribute names are
            // case-normalized to lowercase at parse time (find_attr is the
            // case-insensitive lookup; has_attr is exact, so it cannot see
            // them). #255/#256: focus_dense is live, not autofocus-only.
            if ascii_ieq(pname, "focus") {
                if dense == eng.focus_dense { continue; }
                if find_attr(eng, dense, "autofocus").val_len > 0 || has_attr(eng, dense, "autofocus") { continue; }
                return false;
            }
            if ascii_ieq(pname, "focus-visible") {
                // Keyboard focus always shows the ring; text-entry controls
                // show it for mouse focus too (Selectors 4 heuristic, mirrored
                // in selector_matcher.goose sel_is_text_input_control).
                let live_focus = dense == eng.focus_dense;
                let auto_focus = !live_focus && (find_attr(eng, dense, "autofocus").val_len > 0 || has_attr(eng, dense, "autofocus"));
                if !live_focus && !auto_focus { return false; }
                if eng.focus_from_keyboard || auto_focus { continue; }
                let tag = eng.nodes[dense].tag;
                if tag == TAG_TEXTAREA { continue; }
                if tag == TAG_INPUT {
                    let ta = find_attr(eng, dense, "type");
                    if ta.val_len == 0 { continue; }
                    let tv = eng.text_buf[(ta.val_off as i64)..((ta.val_off + ta.val_len) as i64)];
                    if ascii_ieq(tv, "button") || ascii_ieq(tv, "submit") || ascii_ieq(tv, "reset") ||
                       ascii_ieq(tv, "checkbox") || ascii_ieq(tv, "radio") || ascii_ieq(tv, "range") ||
                       ascii_ieq(tv, "color") || ascii_ieq(tv, "file") || ascii_ieq(tv, "image") ||
                       ascii_ieq(tv, "hidden") { return false; }
                    continue;
                }
                let ce = find_attr(eng, dense, "contenteditable");
                if ce.val_len > 0 {
                    let cv = eng.text_buf[(ce.val_off as i64)..((ce.val_off + ce.val_len) as i64)];
                    if !ascii_ieq(cv, "false") { continue; }
                }
                if live_focus && dense == eng.focus_dense && eng.focus_from_keyboard { continue; }
                return false;
            }
            if ascii_ieq(pname, "focus-within") {
                var cur = eng.focus_dense;
                var hops: i32 = 0;
                var found = false;
                while cur != NONE_U32 && (cur as i64) < eng.nodes.len && hops < 128 {
                    if cur == dense { found = true; break; }
                    cur = eng.nodes[cur].parent;
                    hops += 1;
                }
                if !found { return false; }
                continue;
            }
            // :hover matches the pointer's element chain. Setting hover_rules tells
            // core/pointer.goose that a hover move must restyle the page.
            if ascii_ieq(pname, "hover") {
                eng.hover_rules = true;
                if !in_hover_chain(eng, dense) { return false; }
                continue;
            }
            // Other dynamic states (:checked, :active) are false in static render.
            return false;
        }
        let s = i;
        while i < part.len && part[i] != 46 && part[i] != 35 && part[i] != 58 && part[i] != 91 { i += 1; }
        let ident = part[s..i];
        if kind == 46 {
            if !element_has_class(eng, dense, ident) { return false; }
        } else if kind == 35 {
            let id_attr = find_attr(eng, dense, "id");
            if id_attr.val_len == 0 { return false; }
            let id_val = eng.text_buf[(id_attr.val_off as i64)..((id_attr.val_off + id_attr.val_len) as i64)];
            if !ascii_ieq(id_val, ident) { return false; }
        }
    }
    true
}

// True if moving the hover from `previous` to `next` can change any element's
// matched rules, so the page must restyle. False means no style can change.
//
// Why it is safe: a rule's result can flip only through a :hover compound
// placed on an element whose hover state flipped (in exactly one of the two
// hover chains). In the state where the rule matches, the selector prefix
// that ends at that compound matches at that element. With the hover moved
// to the element itself, the element and its ancestors keep that hover state
// and siblings stay unhovered, so the same prefix still matches. If no prefix
// matches any flipped element, no rule result changes.
//
// Called by   pointer_set_hover (core/pointer.goose).
// Fails       returns true (restyle) for :hover inside parentheses, legacy
//             single-colon pseudo-elements, or chains past 128 levels.
// Cost        O(rules × selector length + hover rules × flipped elements).
// See         [M:0.5.2§9.2]
fn hover_change_restyles(eng: Engine&, previous: u32, next: u32) -> bool {
    // 1. Elements whose hover state flips: in exactly one of the two chains.
    var previous_chain: u32[>..] = [];
    var next_chain: u32[>..] = [];
    if !collect_hover_chain(eng, previous, previous_chain) { return true; }
    if !collect_hover_chain(eng, next, next_chain) { return true; }
    var flipped: u32[>..] = [];
    append_missing_elements(eng, previous_chain, next_chain, flipped);
    append_missing_elements(eng, next_chain, previous_chain, flipped);
    if flipped.len == 0 { return false; }

    // 2. Test each :hover prefix with the hover placed on each flipped element.
    let saved_hover = eng.hover_dense;
    var restyle = false;
    for r in eng.css_rules.len {
        let rule .= eng.css_rules[r];
        let sel = eng.css_buf[(rule.sel_off as i64)..((rule.sel_off + rule.sel_len) as i64)];
        if find_ci(sel, ":hover") < 0 { continue; }
        if hover_prefixes_match(eng, sel, flipped) { restyle = true; break; }
    }
    eng.hover_dense = saved_hover;
    return restyle;
}

// Pushes `start` and its ancestors onto `chain`; false if the walk is too deep.
fn collect_hover_chain(eng: Engine&, start: u32, chain: u32[>..]&) -> bool {
    var cur = start;
    var hops: i32 = 0;
    while cur != NONE_U32 && cur < eng.nodes.len {
        if hops >= 128 { return false; }
        chain.push(cur);
        cur = eng.nodes[cur].parent;
        hops += 1;
    }
    return true;
}

// Appends the elements of `from` that do not appear in `other` to `out`.
fn append_missing_elements(eng: Engine&, from: const u32[:], other: const u32[:], out: u32[>..]&) {
    for i in from.len {
        let node = from[i];
        if eng.nodes[node].kind != NODE_ELEMENT { continue; }
        var shared = false;
        for j in other.len {
            if other[j] == node { shared = true; break; }
        }
        if !shared { out.push(node); }
    }
}

// True if some prefix of `sel` that ends at a :hover compound matches one of
// `flipped` with the hover placed on that element. Sets eng.hover_dense; the
// caller restores it. Returns true for forms it cannot reason about.
fn hover_prefixes_match(eng: Engine&, sel: const u8[:], flipped: const u32[:]) -> bool {
    var depth: i32 = 0;            // ( and [ nesting
    var compound_has_hover = false;
    var cut: i64 = -1;             // start of a trailing ::pseudo-element, if any
    var i: i64 = 0;
    while i <= sel.len {
        let at_end = i == sel.len;
        let c: u8 = if at_end { 32 } else { sel[i] };
        if !at_end && (c == 40 || c == 91) { depth += 1; i += 1; continue; }
        if !at_end && (c == 41 || c == 93) { depth -= 1; i += 1; continue; }
        if !at_end && c == 58 && hover_token_at(sel, i) {
            if depth > 0 { return true; }  // :not(:hover), :is(...), :has(...)
            compound_has_hover = true;
            i += 6;
            continue;
        }
        if !at_end && c == 58 && depth == 0 {
            if i + 1 < sel.len && sel[i + 1] == 58 {
                if cut < 0 { cut = i; }
                i += 2;            // skip both colons of ::name
                continue;
            }
            if legacy_pseudo_element_at(sel, i) { return true; }
        }
        let boundary = depth == 0 && (is_space(c) || c == 62 || c == 43 || c == 126);
        if boundary {
            if compound_has_hover {
                let end = if cut >= 0 { cut } else { i };
                let prefix = trim_ws(sel[0..end]);
                for f in flipped.len {
                    eng.hover_dense = flipped[f];
                    if prefix.len > 0 && match_selector(eng, flipped[f], prefix) { return true; }
                }
            }
            compound_has_hover = false;
            cut = -1;
        }
        i += 1;
    }
    return false;
}

// True if `sel[i..]` is the pseudo-class `:hover` (not a longer identifier).
fn hover_token_at(sel: const u8[:], i: i64) -> bool {
    if i + 6 > sel.len || !ascii_ieq(sel[i..(i + 6)], ":hover") { return false; }
    if i + 6 == sel.len { return true; }
    let after = sel[i + 6];
    let ident = (after >= 97 && after <= 122) || (after >= 65 && after <= 90) ||
                (after >= 48 && after <= 57) || after == 45 || after == 95;
    return !ident;
}

// True if `sel[i..]` starts a CSS2 single-colon pseudo-element (:first-line, :first-letter).
fn legacy_pseudo_element_at(sel: const u8[:], i: i64) -> bool {
    let rest = sel[(i + 1)..sel.len];
    return (rest.len >= 10 && ascii_ieq(rest[0..10], "first-line")) ||
           (rest.len >= 12 && ascii_ieq(rest[0..12], "first-letter")) ||
           (rest.len >= 6 && ascii_ieq(rest[0..6], "before")) ||
           (rest.len >= 5 && ascii_ieq(rest[0..5], "after"));
}

// Returns true if selector `sel` (supporting space descendant and `>` child combinators) matches `dense`.
fn match_selector(eng: Engine&, dense: u32, sel: const u8[:]) -> bool {
    let s = trim_ws(sel);
    if s.len == 0 { return false; }
    if find_ci(s, ":hover") >= 0 { eng.hover_rules = true; }
    if eng.atom_spans.len > 0 && (eng.nodes[dense].html_tag != HtmlTag.Unknown || eng.nodes[dense].tag_atom != ATOM_NONE) {
        let matched, err = matches_selector_str(eng, dense, s, InteractionState { hovered_node: eng.hover_dense, focused_node: eng.focus_dense, focus_from_keyboard: eng.focus_from_keyboard });
        if err == AnserError.Ok { return matched; }
    }
    // Walk right-to-left over simple selector parts separated by whitespace or '>'.
    var end = s.len;
    var cur = dense;
    var first = true;
    var direct_child = false;
    while end > 0 {
        while end > 0 && is_space(s[end - 1]) { end -= 1; }
        if end == 0 { break; }
        if s[end - 1] == 62 { // '>'
            direct_child = true;
            end -= 1;
            continue;
        }
        if s[end - 1] == 126 || s[end - 1] == 43 { // '~' or '+' sibling combinators
            return false;
        }
        var start = end;
        var paren: i32 = 0;
        var brack: i32 = 0;
        while start > 0 {
            let c = s[start - 1];
            if c == 41 { paren += 1; }
            else if c == 40 { paren -= 1; }
            else if c == 93 { brack += 1; }
            else if c == 91 { brack -= 1; }
            else if paren == 0 && brack == 0 && (is_space(c) || c == 62 || c == 126 || c == 43) {
                break;
            }
            start -= 1;
        }
        let part = s[start..end];
        if first {
            if !match_simple_selector(eng, cur, part) { return false; }
            first = false;
        } else if direct_child {
            let p = eng.nodes[cur].parent;
            if p == NONE_U32 || eng.nodes[p].kind != NODE_ELEMENT || !match_simple_selector(eng, p, part) {
                return false;
            }
            cur = p;
            direct_child = false;
        } else {
            var anc = eng.nodes[cur].parent;
            var found = false;
            while anc != NONE_U32 {
                if eng.nodes[anc].kind == NODE_ELEMENT && match_simple_selector(eng, anc, part) {
                    cur = anc;
                    found = true;
                    break;
                }
                anc = eng.nodes[anc].parent;
            }
            if !found { return false; }
        }
        end = start;
    }
    !first
}

// Produces the default UA Style for element `dense`, inheriting inheritable fields from `parent_st`.
// Element name for UA defaults: the HTML tree name when the tree builder set one,
// else the legacy stored text. Without this, known tags like <bdi> lose their defaults.
fn element_name(eng: Engine&, dense: u32) -> const u8[:] {
    let nd .= eng.nodes[dense];
    if nd.html_tag != HtmlTag.Unknown || nd.text_len == 0 { return html_tag_name(nd.html_tag); }
    return eng.text_buf[(nd.text_off as i64)..((nd.text_off + nd.text_len) as i64)];
}

// User-agent box for a <select> control: inline-block, bordered, fixed size (HTML §4.10.7).
fn ua_select_style(st: Style&) {
    st.display = DISPLAY_INLINE_BLOCK;
    st.width = 160.0; st.height = 28.0;
    set_ua_border(st, 1.0, 0xFF94A3B8); st.border_radius = 4.0;
    st.bg_color = 0xFFFFFFFF;
    st.pad_top = 4.0; st.pad_bottom = 4.0; st.pad_left = 6.0; st.pad_right = 6.0;
}

fn ua_default_style(eng: Engine&, dense: u32, tag: u16, parent_st: Style) -> Style {
    var st = Style {
        display: DISPLAY_BLOCK,
        font_weight: parent_st.font_weight,
        is_italic: parent_st.is_italic,
        is_monospace: parent_st.is_monospace,
        text_align: parent_st.text_align,
        font_size: parent_st.font_size,
        line_height: parent_st.line_height,
        line_height_px: parent_st.line_height_px,
        color: parent_st.color,
        bg_color: 0,
        border_color: 0,
        border_width: 0.0,
        border_radius: 0.0,
        margin_top: 0.0,
        margin_right: 0.0,
        margin_bottom: 0.0,
        margin_left: 0.0,
        pad_top: 0.0,
        pad_right: 0.0,
        pad_bottom: 0.0,
        pad_left: 0.0,
        width: -1.0,
        height: -1.0,
        max_width: -1.0,
        font_family_off: parent_st.font_family_off,
        font_family_len: parent_st.font_family_len,
        list_none: parent_st.list_none,
        vis_hidden: 0,
        color_scheme: parent_st.color_scheme,
        text_deco: parent_st.text_deco,
        text_indent: parent_st.text_indent,
        white_space: parent_st.white_space,   // inherited (CSS Text 3 §3)
        box_units: parent_st.box_units & LEN_TEXT_INDENT,
    };

    if has_attr(eng, dense, "hidden") {
        st.display = DISPLAY_NONE;
        return st;
    }

    // WHATWG HTML §4.14.2: a <dialog> without `open` is either closed
    // (never rendered) or shown as a top-layer modal. Both leave normal
    // flow; showModal() adds `open`, so the closed case must not generate
    // a box or shift the page (unlike a generic block).
    if tag == TAG_UNKNOWN {
        let nd .= eng.nodes[dense];
        if nd.text_len > 0
           && ascii_ieq(eng.text_buf[(nd.text_off as i64)..((nd.text_off + nd.text_len) as i64)], "dialog")
           && !has_attr(eng, dense, "open") {
            st.display = DISPLAY_NONE;
            return st;
        }
    }

    if eng.nodes[dense].html_tag == HtmlTag.Center {
        st.text_align = 1;
    }

    if tag == TAG_HEAD || tag == TAG_TITLE || tag == TAG_META ||
       tag == TAG_LINK || tag == TAG_STYLE || tag == TAG_SCRIPT {
        st.display = DISPLAY_NONE;
    } else if tag == TAG_IMG || eng.nodes[dense].html_tag == HtmlTag.Svg {
        st.display = DISPLAY_INLINE;
    } else if tag == TAG_INPUT {
        let ta = find_attr(eng, dense, "type");
        let tval = eng.text_buf[(ta.val_off as i64)..((ta.val_off + ta.val_len) as i64)];
        if ta.val_len > 0 && ascii_ieq(tval, "hidden") {
            st.display = DISPLAY_NONE;
        } else {
            st.display = DISPLAY_INLINE_BLOCK;
            set_ua_border(st, 1.0, 0xFF94A3B8);
            st.border_radius = 4.0;
            st.bg_color = 0xFFFFFFFF;
            if ta.val_len > 0 && (ascii_ieq(tval, "checkbox") || ascii_ieq(tval, "radio")) {
                st.width = 16.0; st.height = 16.0;
                st.margin_right = 4.0;
            } else if ta.val_len > 0 && ascii_ieq(tval, "range") {
                // HTML §4.10.5.1.13: range has no text field chrome (#253).
                st.width = 129.0; st.height = 16.0;
                st.border_width = 0.0; st.border_top_w = 0.0; st.border_right_w = 0.0;
                st.border_bottom_w = 0.0; st.border_left_w = 0.0;
                st.border_radius = 0.0; st.bg_color = 0;
                st.pad_top = 0.0; st.pad_bottom = 0.0; st.pad_left = 0.0; st.pad_right = 0.0;
            } else if ta.val_len > 0 && (ascii_ieq(tval, "submit") || ascii_ieq(tval, "button") || ascii_ieq(tval, "reset")) {
                st.bg_color = 0xFFE2E8F0;
                st.pad_top = 4.0; st.pad_bottom = 4.0; st.pad_left = 10.0; st.pad_right = 10.0;
            } else {
                st.width = 180.0; st.height = 28.0;
                st.pad_top = 4.0; st.pad_bottom = 4.0; st.pad_left = 6.0; st.pad_right = 6.0;
            }
        }
    } else if tag == TAG_BUTTON {
        st.display = DISPLAY_INLINE_BLOCK;
        set_ua_border(st, 1.0, 0xFF94A3B8);
        st.border_radius = 4.0;
        st.bg_color = 0xFFE2E8F0;
        st.pad_top = 4.0; st.pad_bottom = 4.0; st.pad_left = 10.0; st.pad_right = 10.0;
    } else if tag == TAG_TABLE {
        st.margin_top = 10.0; st.margin_bottom = 14.0;
    } else if tag == TAG_TH {
        st.font_weight = 700;
        st.pad_top = 4.0; st.pad_bottom = 4.0; st.pad_left = 8.0; st.pad_right = 8.0;
    } else if tag == TAG_TD {
        st.pad_top = 4.0; st.pad_bottom = 4.0; st.pad_left = 8.0; st.pad_right = 8.0;
    } else if tag == TAG_UNKNOWN {
        let tn = element_name(eng, dense);
        if tn.len > 0 {
            if ascii_ieq(tn, "svg") {
                st.display = DISPLAY_INLINE_BLOCK;
                let sw = parse_html_dim_attr(eng, dense, "width");
                let sh = parse_html_dim_attr(eng, dense, "height");
                if sw > 0.0 { st.width = sw; }
                if sh > 0.0 { st.height = sh; }
            } else if ascii_ieq(tn, "template") || ascii_ieq(tn, "noscript") ||
               ascii_ieq(tn, "audio") || ascii_ieq(tn, "video") || ascii_ieq(tn, "canvas") ||
               ascii_ieq(tn, "iframe") || ascii_ieq(tn, "option") {
                st.display = DISPLAY_NONE;
            } else if ascii_ieq(tn, "textarea") {
                st.display = DISPLAY_INLINE_BLOCK;
                st.width = 220.0; st.height = 64.0;
                set_ua_border(st, 1.0, 0xFF94A3B8); st.border_radius = 4.0;
                st.bg_color = 0xFFFFFFFF;
                st.pad_top = 4.0; st.pad_bottom = 4.0; st.pad_left = 6.0; st.pad_right = 6.0;
            } else if ascii_ieq(tn, "select") {
                ua_select_style(st);
            } else if ascii_ieq(tn, "label") {
                st.display = DISPLAY_INLINE;
            } else if ascii_ieq(tn, "address") {
                st.is_italic = 1;
            } else if ascii_ieq(tn, "center") {
                st.text_align = 1;
            } else if ascii_ieq(tn, "figure") {
                st.margin_top = st.font_size; st.margin_bottom = st.font_size;
                st.margin_left = 40.0; st.margin_right = 40.0;
            } else if ascii_ieq(tn, "sup") || ascii_ieq(tn, "sub") || ascii_ieq(tn, "small") {
                st.display = DISPLAY_INLINE;
                st.font_size = parent_st.font_size * 0.83;
            } else if ascii_ieq(tn, "u") || ascii_ieq(tn, "ins") {
                st.display = DISPLAY_INLINE;
                st.text_deco = 1;
            } else if ascii_ieq(tn, "s") || ascii_ieq(tn, "del") {
                st.display = DISPLAY_INLINE;
                st.text_deco = 2;
            } else if ascii_ieq(tn, "kbd") || ascii_ieq(tn, "samp") || ascii_ieq(tn, "tt") {
                st.display = DISPLAY_INLINE;
                st.is_monospace = 1;
            } else if ascii_ieq(tn, "cite") || ascii_ieq(tn, "dfn") || ascii_ieq(tn, "var") {
                st.display = DISPLAY_INLINE;
                st.is_italic = 1;
            } else if ascii_ieq(tn, "label") || ascii_ieq(tn, "abbr") ||
                      ascii_ieq(tn, "time") || ascii_ieq(tn, "bdi") || ascii_ieq(tn, "bdo") ||
                      ascii_ieq(tn, "q") || ascii_ieq(tn, "mark") ||
                      ascii_ieq(tn, "data") || ascii_ieq(tn, "wbr") {
                st.display = DISPLAY_INLINE;
            }
        }
    } else if tag == TAG_BODY {
        // WHATWG HTML §15.3.2: body has 8px margin and transparent background.
        st.margin_top = 8.0; st.margin_right = 8.0;
        st.margin_bottom = 8.0; st.margin_left = 8.0;
    } else if tag == TAG_H1 {
        st.font_size = parent_st.font_size * 2.0; st.font_weight = 700;
        st.margin_top = st.font_size * 0.67; st.margin_bottom = st.font_size * 0.67;
    } else if tag == TAG_H2 {
        st.font_size = parent_st.font_size * 1.5; st.font_weight = 700;
        st.margin_top = st.font_size * 0.83; st.margin_bottom = st.font_size * 0.83;
    } else if tag == TAG_H3 {
        st.font_size = parent_st.font_size * 1.17; st.font_weight = 700;
        st.margin_top = st.font_size; st.margin_bottom = st.font_size;
    } else if tag == TAG_H4 {
        st.font_size = parent_st.font_size; st.font_weight = 700;
        st.margin_top = st.font_size * 1.33; st.margin_bottom = st.font_size * 1.33;
    } else if tag == TAG_H5 {
        st.font_size = parent_st.font_size * 0.83; st.font_weight = 700;
        st.margin_top = st.font_size * 1.67; st.margin_bottom = st.font_size * 1.67;
    } else if tag == TAG_H6 {
        st.font_size = parent_st.font_size * 0.67; st.font_weight = 700;
        st.margin_top = st.font_size * 2.33; st.margin_bottom = st.font_size * 2.33;
    } else if tag == TAG_P {
        st.margin_top = st.font_size; st.margin_bottom = st.font_size;
    } else if eng.nodes[dense].html_tag == HtmlTag.Center {
        st.text_align = 1;
    } else if tag == TAG_UL || tag == TAG_OL {
        st.margin_top = st.font_size; st.margin_bottom = st.font_size; st.pad_left = 40.0;
    } else if tag == TAG_LI {
        st.margin_top = 0.0; st.margin_bottom = 0.0;
    } else if tag == TAG_DL {
        st.margin_top = st.font_size; st.margin_bottom = st.font_size;
    } else if tag == TAG_DT {
        st.display = DISPLAY_BLOCK;
    } else if tag == TAG_DD {
        st.display = DISPLAY_BLOCK;
        st.margin_left = 40.0;
    } else if tag == TAG_PRE {
        st.is_monospace = 1; st.font_size = 13.0;
        st.margin_top = st.font_size; st.margin_bottom = st.font_size;
    } else if tag == TAG_BLOCKQUOTE {
        st.margin_top = st.font_size; st.margin_bottom = st.font_size;
        st.margin_left = 40.0; st.margin_right = 40.0;
    } else if tag == TAG_HR {
        st.color = argb(255, 128, 128, 128);
        st.border_color = st.color;
        st.border_width = 1.0;
        st.margin_top = st.font_size * 0.5; st.margin_bottom = st.font_size * 0.5;
        let ca = find_attr(eng, dense, "color");
        if ca.val_len > 0 {
            let cval = eng.text_buf[(ca.val_off as i64)..((ca.val_off + ca.val_len) as i64)];
            let parsed = parse_color(eng, cval);
            if (parsed >> 32) != 0 {
                let col = (parsed & 4294967295) as u32;
                st.color = col;
                st.border_color = col;
            }
        }
    } else if tag == TAG_TR {
        let ha = find_attr(eng, dense, "height");
        if ha.val_len > 0 {
            let hval = eng.text_buf[(ha.val_off as i64)..((ha.val_off + ha.val_len) as i64)];
            if starts_numeric(hval) { st.height = parse_length_px(eng, hval, st.font_size); }
        }
    } else if tag == TAG_SPAN {
        st.display = DISPLAY_INLINE;
    } else if tag == TAG_A {
        st.display = DISPLAY_INLINE;
        if has_attr(eng, dense, "href") {
            st.color = argb(255, 0, 0, 238); // #0000EE standard unvisited link
            st.text_deco = 1;
        }
    } else if tag == TAG_STRONG {
        st.display = DISPLAY_INLINE;
        st.font_weight = 700;
    } else if tag == TAG_EM {
        st.display = DISPLAY_INLINE;
        st.is_italic = 1;
    } else if tag == TAG_CODE {
        st.display = DISPLAY_INLINE;
        st.is_monospace = 1;
    } else if tag == TAG_BR {
        st.display = DISPLAY_INLINE;
    }
    // UA focus ring (#255/#256): the focused element (and autofocus stand-ins)
    // gets a solid outline unless the author already styled one. Author
    // outline rules cascade after this default in css_compute_styles.
    if dense == eng.focus_dense || find_attr(eng, dense, "autofocus").val_len > 0 {
        if st.outline_style == 0 {
            st.outline_style = 1;
            st.outline_width = 2.0;
            st.outline_color = 0xFF0066CC;
            st.outline_current = 0;
        }
    }
    st
}

// Equal CSS text can come from different rules or different inline attributes.
fn grid_text_equal(eng: Engine&, left: u32, left_length: u32, right: u32, right_length: u32) -> bool {
    if left_length != right_length { return false; }
    if left_length == 0 || left == right { return true; }
    return bytes_eq(eng.grid_text[left..left + left_length], eng.grid_text[right..right + right_length]);
}

// Returns true if two Style records are field-for-field equal.
fn style_eq(eng: Engine&, a: Style, b: Style) -> bool {
    a.display == b.display && a.font_weight == b.font_weight &&
    a.is_italic == b.is_italic && a.is_monospace == b.is_monospace &&
    a.text_align == b.text_align && a.font_size == b.font_size &&
    a.line_height == b.line_height && a.line_height_px == b.line_height_px && a.color == b.color &&
    a.bg_color == b.bg_color && a.border_color == b.border_color &&
    a.border_width == b.border_width && a.border_radius == b.border_radius &&
    a.border_top_w == b.border_top_w && a.border_right_w == b.border_right_w &&
    a.border_bottom_w == b.border_bottom_w && a.border_left_w == b.border_left_w &&
    a.border_top_c == b.border_top_c && a.border_right_c == b.border_right_c &&
    a.border_bottom_c == b.border_bottom_c && a.border_left_c == b.border_left_c &&
    a.margin_top == b.margin_top && a.margin_right == b.margin_right &&
    a.margin_bottom == b.margin_bottom && a.margin_left == b.margin_left &&
    a.pad_top == b.pad_top && a.pad_right == b.pad_right &&
    a.pad_bottom == b.pad_bottom && a.pad_left == b.pad_left &&
    a.width == b.width && a.height == b.height && a.max_width == b.max_width &&
    a.box_sizing == b.box_sizing && a.overflow_hide == b.overflow_hide &&
    a.grid_col_start == b.grid_col_start && a.grid_col_span == b.grid_col_span &&
    a.grid_row_start == b.grid_row_start && a.grid_row_span == b.grid_row_span &&
    a.grid_auto_flow == b.grid_auto_flow &&
    grid_text_equal(eng, a.grid_cols_off, a.grid_cols_len, b.grid_cols_off, b.grid_cols_len) &&
    grid_text_equal(eng, a.grid_rows_off, a.grid_rows_len, b.grid_rows_off, b.grid_rows_len) &&
    grid_text_equal(eng, a.grid_areas_off, a.grid_areas_len, b.grid_areas_off, b.grid_areas_len) &&
    grid_text_equal(eng, a.grid_name_off, a.grid_name_len, b.grid_name_off, b.grid_name_len) &&
    a.flex_dir == b.flex_dir && a.flex_wrap == b.flex_wrap && a.justify == b.justify && a.align_items == b.align_items && a.justify_items == b.justify_items &&
    a.gap == b.gap && a.row_gap == b.row_gap && a.flex_grow == b.flex_grow && a.flex_shrink == b.flex_shrink &&
    a.flex_basis == b.flex_basis && a.flex_order == b.flex_order && a.outline_width == b.outline_width && a.outline_color == b.outline_color && a.outline_style == b.outline_style &&
    a.list_none == b.list_none && a.vis_hidden == b.vis_hidden &&
    a.color_scheme == b.color_scheme && a.text_deco == b.text_deco &&
    a.contain_paint == b.contain_paint &&
    a.position == b.position && a.pos_top == b.pos_top && a.pos_left == b.pos_left &&
    a.pos_right == b.pos_right && a.pos_bottom == b.pos_bottom && a.z_index == b.z_index &&
    a.min_width == b.min_width && a.min_height == b.min_height && a.max_height == b.max_height &&
    a.box_units == b.box_units &&
    a.bg_img_len == b.bg_img_len && a.bg_pos_x == b.bg_pos_x && a.bg_pos_y == b.bg_pos_y &&
    a.bg_size_w == b.bg_size_w && a.bg_size_h == b.bg_size_h && a.bg_size_pct == b.bg_size_pct &&
    a.bg_repeat == b.bg_repeat && a.bg_repeat_y == b.bg_repeat_y && a.vertical_align == b.vertical_align && a.opacity == b.opacity &&
    a.text_indent == b.text_indent && a.white_space == b.white_space &&
    a.has_content == b.has_content && a.content_len == b.content_len &&
    (a.content_len == 0 || a.content_off == b.content_off) &&
    a.bg_img_off == b.bg_img_off &&
    a.font_family_len == b.font_family_len &&
    (a.font_family_len == 0 || a.font_family_off == b.font_family_off ||
     bytes_eq(eng.text_buf[(a.font_family_off as i64)..((a.font_family_off + a.font_family_len) as i64)],
              eng.text_buf[(b.font_family_off as i64)..((b.font_family_off + b.font_family_len) as i64)]))
}

// Resolves deferred `currentcolor` values against the element's final color.
fn resolve_currentcolor(st: Style&) {
    if st.bg_current != 0 {
        st.bg_color = st.color;
        st.bg_current = 0;
    }
    if st.outline_current != 0 {
        st.outline_color = st.color;
        st.outline_current = 0;
    }
    if st.border_current != 0 {
        if (st.border_current & 1) != 0 { st.border_top_c = st.color; }
        if (st.border_current & 2) != 0 { st.border_right_c = st.color; }
        if (st.border_current & 4) != 0 { st.border_bottom_c = st.color; }
        if (st.border_current & 8) != 0 { st.border_left_c = st.color; }
        if st.border_current == 15 { st.border_color = st.color; }
        st.border_current = 0;
    }
}

// Interns `st` into eng.styles so elements with identical styles share one record [M:I6].
fn intern_style(eng: Engine&, st: Style) -> u32 {
    for i in eng.styles.len {
        if style_eq(eng, eng.styles[i], st) {
            return i as u32;
        }
    }
    let idx = eng.styles.len as u32;
    eng.styles.push(st);
    idx
}

// Rule subject bucket kinds for selector candidate indexing (#26).
const KEY_UNIV:  u8 = 0;
const KEY_ID:    u8 = 1;
const KEY_CLASS: u8 = 2;
const KEY_TAG:   u8 = 3;

struct RuleKey {
    kind:   u8  = 0,
    bucket: u32 = 0,
}

// Computes an ASCII case-insensitive FNV-1a hash for selector candidate bucketing.
fn hash_ci(s: const u8[:]) -> u32 {
    var h: u32 = 2166136261;
    for i in s.len {
        var c = s[i];
        if c >= 65 && c <= 90 { c += 32; }
        h = (h ^ (c as u32)) * 16777619;
    }
    h
}

// Extracts the rightmost compound selector slice from `sel` outside (...) and [...].
fn subject_compound_slice(sel: const u8[:]) -> const u8[:] {
    let s = trim_ws(sel);
    if s.len == 0 { return s; }
    var start = s.len;
    var paren: i32 = 0;
    var brack: i32 = 0;
    while start > 0 {
        let c = s[start - 1];
        if c == 41 { paren += 1; }
        else if c == 40 { paren -= 1; }
        else if c == 93 { brack += 1; }
        else if c == 91 { brack -= 1; }
        else if paren == 0 && brack == 0 && (is_space(c) || c == 62 || c == 126 || c == 43) {
            break;
        }
        start -= 1;
    }
    s[start..s.len]
}

// Classifies a rightmost compound selector into ID, class, known tag, or universal bucket.
fn classify_subject_key(part: const u8[:]) -> RuleKey {
    if part.len == 0 { return RuleKey { kind: KEY_UNIV, bucket: 0 }; }
    var i: i64 = 0;
    var has_cls = false;
    var cls_hash: u32 = 0;
    var tag_bucket: u32 = 0;
    var has_tag = false;
    if part[0] != 46 && part[0] != 35 && part[0] != 58 && part[0] != 91 {
        while i < part.len && part[i] != 46 && part[i] != 35 && part[i] != 58 && part[i] != 91 { i += 1; }
        let tslice = part[0..i];
        if !(tslice.len == 1 && tslice[0] == 42) {
            let wt = lookup_tag(tslice);
            if wt != TAG_UNKNOWN {
                has_tag = true;
                tag_bucket = (wt as u32) & 255;
            }
        }
    }
    while i < part.len {
        let k = part[i];
        i += 1;
        if k == 91 {
            while i < part.len && part[i] != 93 { i += 1; }
            if i < part.len { i += 1; }
            continue;
        }
        if k == 58 {
            if i < part.len && part[i] == 58 { i += 1; }
            while i < part.len && part[i] != 46 && part[i] != 35 && part[i] != 58 && part[i] != 91 && part[i] != 40 { i += 1; }
            if i < part.len && part[i] == 40 {
                var d: i32 = 1;
                i += 1;
                while i < part.len && d > 0 {
                    if part[i] == 40 { d += 1; }
                    else if part[i] == 41 { d -= 1; }
                    i += 1;
                }
            }
            continue;
        }
        let s = i;
        while i < part.len && part[i] != 46 && part[i] != 35 && part[i] != 58 && part[i] != 91 { i += 1; }
        if i > s {
            if k == 35 { return RuleKey { kind: KEY_ID, bucket: hash_ci(part[s..i]) & 255 }; }
            if k == 46 && !has_cls {
                has_cls = true;
                cls_hash = hash_ci(part[s..i]) & 255;
            }
        }
    }
    if has_cls { return RuleKey { kind: KEY_CLASS, bucket: cls_hash }; }
    if has_tag { return RuleKey { kind: KEY_TAG, bucket: tag_bucket }; }
    RuleKey { kind: KEY_UNIV, bucket: 0 }
}

// Appends matching rules from intrusive bucket `head` to `matched`, deduplicated by `seen_stamp`.
fn collect_bucket_rules(eng: Engine&, dense: u32, head: u32, rule_next: const u32[:], stamp: u32, seen_stamp: u32[:], matched: u32[>..]&,
                        rule_selectors: const SelectorList&, parsed_rules: const ParsedRuleSelector[:]) {
    var cur = head;
    while cur != NONE_U32 {
        if seen_stamp[cur] != stamp {
            seen_stamp[cur] = stamp;
            let rule .= eng.css_rules[cur];
            let sel = eng.css_buf[(rule.sel_off as i64)..((rule.sel_off + rule.sel_len) as i64)];
            if match_rule_selector(eng, dense, sel, rule_selectors, parsed_rules[cur]) {
                matched.push(cur);
            }
        }
        cur = rule_next[cur];
    }
}

// One css_rules entry's selector, parsed once per cascade pass into a shared
// SelectorList (a root struct, so it cannot sit in an array per rule).
struct ParsedRuleSelector {
    sel_start: u32  = 0,
    sel_len:   u32  = 0,
    parsed:    bool = false,   // the strict parse succeeded
    fast:      bool = false,   // matches_selector_str answers it without parsing
    has_hover: bool = false,
}

// Parses trimmed selector `sel` into `list` and records how match_selector
// would evaluate it.
fn parse_rule_selector(list: SelectorList&, sel: const u8[:]) -> ParsedRuleSelector {
    var out = ParsedRuleSelector { has_hover: find_ci(sel, ":hover") >= 0 };
    if sel.len == 0 { return out; }
    let fast_kind, _, _ = sel_classify_fast(sel);
    out.fast = fast_kind != FastSelKind.None;
    if out.fast { return out; }
    let start, len, err = parse_selector_list_append(list, sel, false);
    out.parsed = err == AnserError.Ok && len > 0;
    out.sel_start = start;
    out.sel_len = len;
    return out;
}

// Same result as match_selector(eng, dense, sel), reusing the selector parsed
// by parse_rule_selector instead of parsing `sel` again. Selectors that take
// the fast path, fail to parse, or meet a node without tag data go through
// match_selector unchanged.
fn match_rule_selector(eng: Engine&, dense: u32, sel: const u8[:], rule_selectors: const SelectorList&,
                       parsed: ParsedRuleSelector) -> bool {
    let has_tag_data = eng.nodes[dense].html_tag != HtmlTag.Unknown || eng.nodes[dense].tag_atom != ATOM_NONE;
    if !parsed.parsed || eng.atom_spans.len == 0 || !has_tag_data {
        return match_selector(eng, dense, sel);
    }
    if parsed.has_hover { eng.hover_rules = true; }
    let state = InteractionState { hovered_node: eng.hover_dense, focused_node: eng.focus_dense, focus_from_keyboard: eng.focus_from_keyboard };
    return sel_match_range(eng, dense, rule_selectors, parsed.sel_start, parsed.sel_start + parsed.sel_len, PseudoElem.None, state);
}

// Drops the text the previous style and layout pass derived into text_buf
// (custom property values, font families, url()s, collapsed whitespace,
// list markers) when nothing was appended after it. Without this every
// restyle (hover, resize, class change) stranded a full pass of text.
//
// Called by   exports that run css_compute_styles() and then layout_document()
//             before returning; never by ensure_semantic(), which keeps the scene.
// Fails       no-op when DOM text was appended after the region; that pass's
//             text stays until the document closes.
// Cost        O(1).
fn reclaim_derived_text(eng: Engine&) {
    if eng.derived_text_end == 0 || eng.derived_text_end < eng.derived_text_base {
        return;
    }
    // SKIP: DOM text appended after the region strands that one pass; reclaiming
    // it needs text_buf compaction or a separate derived-text arena (DEBT.md).
    if (eng.text_buf.len as u32) != eng.derived_text_end {
        return;
    }
    eng.text_buf.resize(eng.derived_text_base as i64);
    // The scene and the styles pointed into the dropped text; the caller
    // rebuilds both before anything paints.
    eng.scene.clear();
    eng.scene_dirty = true;
    eng.layout_text_end = 0;
    eng.derived_text_end = 0;
}

// URL bytes of image record `im`: <img> sources live in text_buf, CSS
// background URLs in bg_url_buf (see ImageMeta).
fn image_src_bytes(eng: Engine&, im: ImageMeta) -> const u8[:] {
    if im.dom_dense == NONE_U32 {
        return eng.bg_url_buf[(im.src_off as i64)..((im.src_off + im.src_len) as i64)];
    }
    return eng.text_buf[(im.src_off as i64)..((im.src_off + im.src_len) as i64)];
}

// Computes styles for every node in eng.nodes in pre-order (parents before children) [M:K2].
fn css_compute_styles(eng: Engine&) {
    // Text appended from here on is derived; it joins the previous pass's
    // region only while that region is still the buffer's tail.
    if eng.derived_text_end == 0 || (eng.text_buf.len as u32) != eng.derived_text_end {
        eng.derived_text_base = eng.text_buf.len as u32;
    }
    eng.root_font_size = 16.0; // rem on the root's font-size uses the initial font size.
    parse_doc_stylesheet(eng);
    // Build subject-keyed selector candidate buckets (#26) to avoid O(N*R) exhaustive matching.
    var id_head:   u32[>..] = [];
    var cls_head:  u32[>..] = [];
    var tag_head:  u32[>..] = [];
    for _ in 0..256 {
        id_head.push(NONE_U32);
        cls_head.push(NONE_U32);
        tag_head.push(NONE_U32);
    }
    var rule_next:  u32[>..] = [];
    var seen_stamp: u32[>..] = [];
    var univ_rules: u32[>..] = [];
    for r in eng.css_rules.len {
        rule_next.push(NONE_U32);
        seen_stamp.push(0);
        let rule .= eng.css_rules[r];
        let sel = eng.css_buf[(rule.sel_off as i64)..((rule.sel_off + rule.sel_len) as i64)];
        let rk = classify_subject_key(subject_compound_slice(sel));
        let ri = r as u32;
        if rk.kind == KEY_ID {
            rule_next[r] = id_head[rk.bucket];
            id_head[rk.bucket] = ri;
        } else if rk.kind == KEY_CLASS {
            rule_next[r] = cls_head[rk.bucket];
            cls_head[rk.bucket] = ri;
        } else if rk.kind == KEY_TAG {
            rule_next[r] = tag_head[rk.bucket];
            tag_head[rk.bucket] = ri;
        } else {
            univ_rules.push(ri);
        }
    }
    // Parse every rule's selector once for this pass. Matching used to re-parse
    // the selector text for each (element, rule) candidate pair.
    var rule_selectors = SelectorList { .. };
    var parsed_rules: ParsedRuleSelector[>..] = [];
    for r in eng.css_rules.len {
        let rule .= eng.css_rules[r];
        let sel = trim_ws(eng.css_buf[(rule.sel_off as i64)..((rule.sel_off + rule.sel_len) as i64)]);
        parsed_rules.push(parse_rule_selector(rule_selectors, sel));
    }
    // Custom properties (CSS Variables §2) cascade and inherit per element.
    eng.css_var_names.clear();
    eng.css_var_vals.clear();
    eng.css_var_start.clear();
    eng.css_var_end.clear();
    for _ in 0..eng.nodes.len {
        eng.css_var_start.push(0);
        eng.css_var_end.push(0);
    }
    eng.styles.clear();
    eng.grid_text.clear();
    // Pre-scan <meta name="color-scheme"> so root UA CanvasText inherits coherently (#53).
    var meta_cs: u8 = 0;
    for i in eng.nodes.len {
        if eng.nodes[i].kind == NODE_ELEMENT && eng.nodes[i].tag == TAG_META {
            let ma = find_attr(eng, i as u32, "name");
            if ma.val_len > 0 && ascii_ieq(eng.text_buf[(ma.val_off as i64)..((ma.val_off + ma.val_len) as i64)], "color-scheme") {
                let ca = find_attr(eng, i as u32, "content");
                if ca.val_len > 0 {
                    let cv = eng.text_buf[(ca.val_off as i64)..((ca.val_off + ca.val_len) as i64)];
                    let hd = find_ci(cv, "dark") >= 0;
                    let hl = find_ci(cv, "light") >= 0;
                    if hd && hl { meta_cs = 2; }
                    else if hd { meta_cs = 1; }
                }
            }
        }
    }
    let root_fg = if scheme_is_dark(eng, meta_cs) { argb(255, 255, 255, 255) } else { argb(255, 0, 0, 0) };
    eng.styles.push(Style { color_scheme: meta_cs, color: root_fg, .. });

    for i in eng.nodes.len {
        let node .= eng.nodes[i];
        if (node.flags & NODE_FLAG_DEAD) != 0 { continue; }
        var p_sidx: u32 = 0;
        if node.parent != NONE_U32 && node.parent < eng.nodes.len {
            let cand = eng.nodes[node.parent].style_idx;
            if cand < eng.styles.len { p_sidx = cand; }
        }
        let parent_st = eng.styles[p_sidx];
        if node.kind != NODE_ELEMENT {
            eng.nodes[i].style_idx = p_sidx;
            continue;
        }

        var st = ua_default_style(eng, i as u32, node.tag, parent_st);

        // Apply matching stylesheet rules sorted by (specificity, source order).
        // Query indexed candidate buckets (universal, tag, #id, .class) instead of all rules (#26).
        var matched: u32[>..] = [];
        let stamp = (i as u32) + 1;
        for u in univ_rules.len {
            let r = univ_rules[u];
            if seen_stamp[r] != stamp {
                seen_stamp[r] = stamp;
                let rule .= eng.css_rules[r];
                let sel = eng.css_buf[(rule.sel_off as i64)..((rule.sel_off + rule.sel_len) as i64)];
                if match_rule_selector(eng, i as u32, sel, rule_selectors, parsed_rules[r]) { matched.push(r); }
            }
        }
        if node.tag != TAG_UNKNOWN {
            let tb = (node.tag as u32) & 255;
            collect_bucket_rules(eng, i as u32, tag_head[tb], rule_next, stamp, seen_stamp, matched, rule_selectors, parsed_rules);
        }
        let id_a = find_attr(eng, i as u32, "id");
        if id_a.val_len > 0 {
            let id_v = eng.text_buf[(id_a.val_off as i64)..((id_a.val_off + id_a.val_len) as i64)];
            collect_bucket_rules(eng, i as u32, id_head[hash_ci(id_v) & 255], rule_next, stamp, seen_stamp, matched, rule_selectors, parsed_rules);
        }
        let cls_a = find_attr(eng, i as u32, "class");
        if cls_a.val_len > 0 {
            let cls_v = eng.text_buf[(cls_a.val_off as i64)..((cls_a.val_off + cls_a.val_len) as i64)];
            var ci: i64 = 0;
            while ci < cls_v.len {
                while ci < cls_v.len && is_space(cls_v[ci]) { ci += 1; }
                let cs = ci;
                while ci < cls_v.len && !is_space(cls_v[ci]) { ci += 1; }
                if ci > cs {
                    let hb = hash_ci(cls_v[cs..ci]) & 255;
                    collect_bucket_rules(eng, i as u32, cls_head[hb], rule_next, stamp, seen_stamp, matched, rule_selectors, parsed_rules);
                }
            }
        }
        // Insertion sort by (layer_order, spec, order) per CSS Cascade Level 5.
        for a in 1..matched.len {
            let key = matched[a];
            let klay = eng.css_rules[key].layer_order;
            let kspec = eng.css_rules[key].spec;
            let kord = eng.css_rules[key].order;
            var j = a - 1;
            while j >= 0 {
                let rj = matched[j];
                let l = eng.css_rules[rj].layer_order;
                let s = eng.css_rules[rj].spec;
                let o = eng.css_rules[rj].order;
                if l > klay || (l == klay && (s > kspec || (s == kspec && o > kord))) {
                    matched[j + 1] = rj;
                    j -= 1;
                } else {
                    break;
                }
            }
            matched[j + 1] = key;
        }
        // Inline style="..." overrides normal stylesheet rules.
        let inline_a = find_attr(eng, i as u32, "style");

        // Cascade --* custom properties for this element before resolving var().
        let var_start = eng.css_var_names.len as u32;
        for m in matched.len {
            let rule .= eng.css_rules[matched[m]];
            if rule.pseudo != 0 { continue; }
            let decl = eng.css_buf[(rule.decl_off as i64)..((rule.decl_off + rule.decl_len) as i64)];
            collect_node_css_vars(eng, var_start, decl, false);
        }
        if inline_a.val_len > 0 {
            let iblk = eng.text_buf[(inline_a.val_off as i64)..((inline_a.val_off + inline_a.val_len) as i64)];
            collect_node_css_vars(eng, var_start, iblk, false);
        }
        for m in matched.len {
            let rule .= eng.css_rules[matched[m]];
            if rule.pseudo != 0 { continue; }
            let decl = eng.css_buf[(rule.decl_off as i64)..((rule.decl_off + rule.decl_len) as i64)];
            collect_node_css_vars(eng, var_start, decl, true);
        }
        if inline_a.val_len > 0 {
            let iblk = eng.text_buf[(inline_a.val_off as i64)..((inline_a.val_off + inline_a.val_len) as i64)];
            collect_node_css_vars(eng, var_start, iblk, true);
        }
        eng.css_var_start[i] = var_start;
        eng.css_var_end[i] = eng.css_var_names.len as u32;

        for m in matched.len {
            let rule .= eng.css_rules[matched[m]];
            if rule.pseudo != 0 { continue; }
            let decl = eng.css_buf[(rule.decl_off as i64)..((rule.decl_off + rule.decl_len) as i64)];
            apply_decl_block(eng, i as u32, st, decl, parent_st, false);
        }

        if inline_a.val_len > 0 {
            let iblk = eng.text_buf[(inline_a.val_off as i64)..((inline_a.val_off + inline_a.val_len) as i64)];
            apply_decl_block(eng, i as u32, st, iblk, parent_st, false);
        }

        // !important declarations override normal inline styles (#24) and invert @layer priority (#103).
        // Unlayered !important applies first, then layered !important from highest layer_order down to 0.
        for m in matched.len {
            let rule .= eng.css_rules[matched[m]];
            if rule.pseudo != 0 || rule.layer_order != 4294967295 { continue; }
            let decl = eng.css_buf[(rule.decl_off as i64)..((rule.decl_off + rule.decl_len) as i64)];
            apply_decl_block(eng, i as u32, st, decl, parent_st, true);
        }
        if eng.css_layers.len > 0 {
            // Apply layered !important in reverse layer order (earlier layers win over later layers).
            var rev_l = (eng.css_layers.len as i64) - 1;
            while rev_l >= 0 {
                for m in matched.len {
                    let rule .= eng.css_rules[matched[m]];
                    if rule.pseudo != 0 || (rule.layer_order as i64) != rev_l { continue; }
                    let decl = eng.css_buf[(rule.decl_off as i64)..((rule.decl_off + rule.decl_len) as i64)];
                    apply_decl_block(eng, i as u32, st, decl, parent_st, true);
                }
                rev_l -= 1;
            }
        }
        if inline_a.val_len > 0 {
            let iblk = eng.text_buf[(inline_a.val_off as i64)..((inline_a.val_off + inline_a.val_len) as i64)];
            apply_decl_block(eng, i as u32, st, iblk, parent_st, true);
        }

        if st.line_height_px == 2 {
            st.line_height *= st.font_size;
            st.line_height_px = 1;
        }
        if eng.nodes[i].tag == TAG_HTML {
            eng.root_font_size = st.font_size;
        }
        // HTML Rendering §15.5.4: <button> with `display: inline` computes to `inline-block`.
        if eng.nodes[i].tag == TAG_BUTTON && st.display == DISPLAY_INLINE {
            st.display = DISPLAY_INLINE_BLOCK;
        }
        resolve_currentcolor(st);
        eng.nodes[i].style_idx = intern_style(eng, st);
        eng.nodes[i].before_style = NONE_U32;
        eng.nodes[i].after_style = NONE_U32;
        // Compute ::before and ::after synthetic styles without duplicating DOM nodes (#104).
        for pk in 1..3 {
            var has_p = false;
            for m in matched.len {
                if (eng.css_rules[matched[m]].pseudo as i64) == pk { has_p = true; break; }
            }
            if !has_p { continue; }
            var pst = Style {
                display: DISPLAY_INLINE,
                font_weight: st.font_weight,
                is_italic: st.is_italic,
                is_monospace: st.is_monospace,
                text_align: st.text_align,
                font_size: st.font_size,
                line_height: st.line_height,
                line_height_px: st.line_height_px,
                color: st.color,
                font_family_off: st.font_family_off,
                font_family_len: st.font_family_len,
                list_none: st.list_none,
                vis_hidden: st.vis_hidden,
                color_scheme: st.color_scheme,
                text_deco: st.text_deco,
                white_space: st.white_space,
                ..
            };
            for m in matched.len {
                let rule .= eng.css_rules[matched[m]];
                if (rule.pseudo as i64) != pk { continue; }
                let decl = eng.css_buf[(rule.decl_off as i64)..((rule.decl_off + rule.decl_len) as i64)];
                apply_decl_block(eng, i as u32, pst, decl, st, false);
            }
            for m in matched.len {
                let rule .= eng.css_rules[matched[m]];
                if (rule.pseudo as i64) != pk { continue; }
                let decl = eng.css_buf[(rule.decl_off as i64)..((rule.decl_off + rule.decl_len) as i64)];
                apply_decl_block(eng, i as u32, pst, decl, st, true);
            }
            if pst.has_content == 1 && pst.display != DISPLAY_NONE {
                resolve_currentcolor(pst);
                let pidx = intern_style(eng, pst);
                if pk == 1 { eng.nodes[i].before_style = pidx; }
                else { eng.nodes[i].after_style = pidx; }
            }
        }
    }
    // Register background-image URLs as fetchable resources (dom_dense =
    // NONE_U32) so the host decodes them like <img> src. Deduplicated by URL
    // bytes: the style's copy moves on every restyle, so an offset match
    // re-registered every background on every hover. The record keeps its
    // own copy in bg_url_buf.
    for si in eng.styles.len {
        let st .= eng.styles[si];
        if st.bg_img_len == 0 { continue; }
        let url_start = st.bg_img_off as i64;
        let url_end = (st.bg_img_off + st.bg_img_len) as i64;
        var known = false;
        for k in eng.images.len {
            let im .= eng.images[k];
            if im.dom_dense != NONE_U32 || im.src_len != st.bg_img_len { continue; }
            if bytes_eq(eng.bg_url_buf[(im.src_off as i64)..((im.src_off + im.src_len) as i64)],
                        eng.text_buf[url_start..url_end]) {
                known = true;
                break;
            }
        }
        if !known {
            let src_off = eng.bg_url_buf.len as u32;
            eng.bg_url_buf.append(eng.text_buf[url_start..url_end]);
            eng.images.push(ImageMeta {
                dom_dense: NONE_U32,
                src_off: src_off,
                src_len: st.bg_img_len,
                img_id: 0,
                nat_w: 0,
                nat_h: 0,
                failed: 0,
            });
        }
    }
    resolve_canvas_background(eng);
    eng.derived_text_end = eng.text_buf.len as u32;
    eng.style_dirty = false;
    eng.scene_dirty = true;
}

// Propagates root (<html>) or <body> background to the infinite viewport canvas
// per CSS Backgrounds Level 3 §2.11.2, independent of macOS shell appearance [M:0.5.2§10b].
fn resolve_canvas_background(eng: Engine&) {
    var html_dense: u32 = NONE_U32;
    var body_dense: u32 = NONE_U32;
    var meta_scheme: u8 = 0;

    // 1. Locate <html>, its first <body> child, and any <meta name="color-scheme">.
    for i in eng.nodes.len {
        let nd .= eng.nodes[i];
        if (nd.flags & NODE_FLAG_DEAD) != 0 || nd.kind != NODE_ELEMENT { continue; }
        if nd.tag == TAG_HTML && html_dense == NONE_U32 {
            html_dense = i as u32;
        } else if nd.tag == TAG_BODY && body_dense == NONE_U32 && nd.parent == html_dense {
            body_dense = i as u32;
        } else if nd.tag == TAG_META {
            let n = find_attr(eng, i as u32, "name");
            let c = find_attr(eng, i as u32, "content");
            if n.val_len > 0 && c.val_len > 0 {
                let nv = eng.text_buf[(n.val_off as i64)..((n.val_off + n.val_len) as i64)];
                if ascii_ieq(nv, "color-scheme") {
                    let cv = eng.text_buf[(c.val_off as i64)..((c.val_off + c.val_len) as i64)];
                    let hd = find_ci(cv, "dark") >= 0;
                    let hl = find_ci(cv, "light") >= 0;
                    if hd && hl { meta_scheme = 2; }
                    else if hd { meta_scheme = 1; }
                }
            }
        }
    }

    // 2. Determine default canvas color from color-scheme (never from shell alone).
    var scheme = meta_scheme;
    if html_dense != NONE_U32 {
        let hs = eng.styles[eng.nodes[html_dense].style_idx].color_scheme;
        if hs != 0 { scheme = hs; }
    }
    let use_dark = scheme == 1 || (scheme == 2 && eng.preferred_dark != 0);
    let default_bg = if use_dark { argb(255, 18, 18, 18) } else { argb(255, 255, 255, 255) };

    // 3. Explicit <html> background wins; else <body> propagates when <html> is transparent.
    // CSS Backgrounds §2.11.2: neither <html> nor <body> propagates if display is none or contents.
    eng.canvas_bg = default_bg;
    eng.canvas_bg_node = NONE_U32;
    let html_disp = if html_dense != NONE_U32 { eng.styles[eng.nodes[html_dense].style_idx].display } else { DISPLAY_BLOCK };
    if html_disp == DISPLAY_NONE || html_disp == DISPLAY_CONTENTS {
        return;
    }
    if html_dense != NONE_U32 {
        let hbg = eng.styles[eng.nodes[html_dense].style_idx].bg_color;
        if hbg != 0 {
            eng.canvas_bg = hbg;
            eng.canvas_bg_node = html_dense;
            return;
        }
    }
    if body_dense != NONE_U32 {
        let html_contained = html_dense != NONE_U32 && eng.styles[eng.nodes[html_dense].style_idx].contain_paint != 0;
        let body_st = eng.styles[eng.nodes[body_dense].style_idx];
        let body_no_box = body_st.display == DISPLAY_NONE || body_st.display == DISPLAY_CONTENTS;
        if !html_contained && !body_no_box && body_st.contain_paint == 0 && body_st.bg_color != 0 {
            eng.canvas_bg = body_st.bg_color;
            eng.canvas_bg_node = body_dense;
        }
    }
}
