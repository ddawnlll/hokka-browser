// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 The Anser Contributors

// Flat SoA CSS selector AST (`root struct SelectorList`) and non-recursive
// Selectors Level 4 parser with specificity, pseudo-elements, and rule bucketing.

import std;
import base.character_encoding.utf8;
import base.limits;
import engine.document.types;
import engine.html.tags;
import engine.document.atoms;

const MAX_SEL_DEPTH:     i64 = 8;
const MAX_SEL_ITEMS:     i64 = 262144;
const MAX_SEL_STR_BYTES: i64 = 2097152;
const SEL_GROUP_NONE:    u32 = 0xFFFFFFFF;

enum Combinator {
    None,
    Descendant,
    Child,
    NextSibling,
    SubseqSibling,
}

enum AttrOp {
    Exists,
    Exact,
    Includes,
    DashMatch,
    Prefix,
    Suffix,
    Substring,
}

enum PseudoElem {
    None,
    Before,
    After,
    Other,
}

enum RuleBucketKind {
    Id,
    Class,
    Attr,
    Tag,
    Root,
    Universal,
    NeverMatch,
}

struct Specificity {
    id:         u16 = 0,
    class_attr: u16 = 0,
    tag:        u16 = 0,
}

enum SimpleKind {
    Universal,
    Tag,
    Id,
    Class,
    Attr,
    PseudoRoot,
    PseudoEmpty,
    PseudoFirstChild,
    PseudoLastChild,
    PseudoOnlyChild,
    PseudoFirstOfType,
    PseudoLastOfType,
    PseudoOnlyOfType,
    PseudoNthChild,
    PseudoNthLastChild,
    PseudoNthOfType,
    PseudoNthLastOfType,
    PseudoDisabled,
    PseudoEnabled,
    PseudoChecked,
    PseudoRequired,
    PseudoOptional,
    PseudoReadOnly,
    PseudoReadWrite,
    PseudoOpen,
    PseudoLink,
    PseudoAnyLink,
    PseudoPlaceholderShown,
    PseudoLang,
    PseudoHover,
    PseudoFocus,
    PseudoFocusVisible,
    PseudoFocusWithin,
    PseudoActive,
    PseudoTarget,
    PseudoNeverMatch,
    PseudoNot,
    PseudoIs,
    PseudoWhere,
    PseudoHas,
}

struct SimpleSel {
    kind:             SimpleKind = SimpleKind.Universal,
    tag:              HtmlTag    = HtmlTag.Unknown,
    attr_op:          AttrOp     = AttrOp.Exists,
    case_insensitive: bool       = false,
    name_start:       u32        = 0,
    name_len:         u32        = 0,
    val_off:        u32        = 0,
    val_len:          u32        = 0,
    nth_a:            i32        = 0,
    nth_b:            i32        = 0,
    sub_group:        u32        = SEL_GROUP_NONE,
}

struct CompoundSel {
    simple_start: u32 = 0,
    simple_len:   u32 = 0,
    // Combinator linking the PREVIOUS compound (left) to THIS compound (right).
    comb_from_left: Combinator = Combinator.None,
}

struct ComplexSel {
    comp_start:  u32         = 0,
    comp_len:    u32         = 0,
    spec:        Specificity = Specificity { .. },
    pseudo_elem: PseudoElem  = PseudoElem.None,
    rel_comb:    Combinator  = Combinator.None,
}

struct SelGroup {
    sel_start: u32 = 0,
    sel_len:   u32 = 0,
}

root struct SelectorList {
    root_group: u32              = SEL_GROUP_NONE,
    groups:     SelGroup[>..]    = [],
    selectors:  ComplexSel[>..]  = [],
    compounds:  CompoundSel[>..] = [],
    simples:    SimpleSel[>..]   = [],
    str_buf:    u8[>..]          = [],
}

fn sel_str(list: const SelectorList&, start: u32, slen: u32) -> const u8[:] {
    let s: i64 = start;
    let e = s + slen;
    guard s >= 0 && e <= list.str_buf.len else { return ""; }
    return list.str_buf[s..e];
}

fn spec_sat_add_u16(a: u16, b: u16) -> u16 {
    let sum: u32 = (a as u32) + b;
    if sum > 65535 { return 65535; }
    return sum as! u16;
}

fn spec_add(a: Specificity, b: Specificity) -> Specificity {
    return Specificity {
        id:         spec_sat_add_u16(a.id, b.id),
        class_attr: spec_sat_add_u16(a.class_attr, b.class_attr),
        tag:        spec_sat_add_u16(a.tag, b.tag),
    };
}

fn spec_gt(a: Specificity, b: Specificity) -> bool {
    if a.id != b.id { return a.id > b.id; }
    if a.class_attr != b.class_attr { return a.class_attr > b.class_attr; }
    return a.tag > b.tag;
}

fn sel_skip_ws(css: const u8[:], pos: i64&) {
    var p = pos;
    defer { pos = p; }
    let n = css.len;
    let last = n - 1;
    guard p >= 0 else { return; }
    while p < n {
        if is_ascii_whitespace(css[p]) {
            p += 1;
            continue;
        }
        if p < last && css[p] == '/' && css[p + 1] == '*' {
            p += 2;
            while p < last && !(css[p] == '*' && css[p + 1] == '/') {
                p += 1;
            }
            if p < last {
                p += 2;
            } else {
                p = n;
            }
            continue;
        }
        break;
    }
}

fn sel_is_ident_start(b: u8) -> bool {
    return is_ascii_alpha(b) || b == '_' || b == '-' || b == '\\' || b >= 0x80;
}

fn sel_is_ident_char(b: u8) -> bool {
    return is_ascii_alnum(b) || b == '_' || b == '-' || b == '\\' || b >= 0x80;
}

fn sel_hex_val(b: u8) -> u32 {
    if b >= '0' && b <= '9' { return b - '0'; }
    if b >= 'a' && b <= 'f' { return b - 'a' + 10; }
    return b - 'A' + 10;
}

fn sel_read_escape_into(
    list: SelectorList&,
    css:  const u8[:],
    pos:  i64,
) -> i64, AnserError {
    var p = pos + 1; // skip '\'
    let n = css.len;
    guard p >= 0 && p < n else { return pos, AnserError.InvalidSelector; }
    if is_ascii_hex_digit(css[p]) {
        var cp:     u32 = 0;
        var digits: i64 = 0;
        while p < n && digits < 6 && is_ascii_hex_digit(css[p]) {
            cp = cp * 16 + sel_hex_val(css[p]);
            p += 1;
            digits += 1;
        }
        if p < n && is_ascii_whitespace(css[p]) {
            if css[p] == '\r' && p + 1 < n && css[p + 1] == '\n' {
                p += 2;
            } else {
                p += 1;
            }
        }
        if cp == 0 || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF) {
            cp = UTF8_REPLACEMENT;
        }
        guard list.str_buf.len + 4 <= MAX_SEL_STR_BYTES else {
            return p, AnserError.SelectorLimitExceeded;
        }
        append_utf8(list.str_buf, cp);
        return p, AnserError.Ok;
    }
    guard css[p] != '\n' && css[p] != '\r' else { return p, AnserError.InvalidSelector; }
    guard list.str_buf.len < MAX_SEL_STR_BYTES else {
        return p, AnserError.SelectorLimitExceeded;
    }
    list.str_buf.push(css[p]);
    p += 1;
    return p, AnserError.Ok;
}

// Reads a CSS identifier (including CSS backslash escapes) at `css[pos]` directly
// into `list.str_buf`, advancing `pos`.
// Fails closed with `SelectorLimitExceeded` if `list.str_buf` exceeds `MAX_SEL_STR_BYTES`.
//
// Example:
//   css = "foreignObject.foo", pos = 0 -> span = "foreignObject", pos = 13, Ok
fn sel_read_ident_into(
    list: SelectorList&,
    css:  const u8[:],
    pos:  i64&,
) -> u32, u32, AnserError {
    var p = pos;
    defer { pos = p; }
    let n = css.len;
    guard p >= 0 && p < n && sel_is_ident_start(css[p]) else {
        return 0, 0, AnserError.InvalidSelector;
    }
    if css[p] == '-' && (p + 1 >= n || !sel_is_ident_char(css[p + 1])) {
        return 0, 0, AnserError.InvalidSelector;
    }
    let start = list.str_buf.len;
    while p < n && sel_is_ident_char(css[p]) {
        if css[p] == '\\' {
            let np, eerr = sel_read_escape_into(list, css, p);
            guard eerr == AnserError.Ok && np >= 0 else { return 0, 0, eerr; }
            p = np;
            continue;
        }
        guard list.str_buf.len < MAX_SEL_STR_BYTES else {
            return 0, 0, AnserError.SelectorLimitExceeded;
        }
        list.str_buf.push(css[p]);
        p += 1;
    }
    let slen = list.str_buf.len - start;
    guard slen > 0 else { return 0, 0, AnserError.InvalidSelector; }
    return start as! u32, slen as! u32, AnserError.Ok;
}

// Reads a quoted CSS string at `css[pos]` directly into `list.str_buf`, advancing `pos`.
// Fails closed with `SelectorLimitExceeded` if `list.str_buf` exceeds `MAX_SEL_STR_BYTES`.
fn sel_read_quoted_into(
    list: SelectorList&,
    css:  const u8[:],
    pos:  i64&,
) -> u32, u32, AnserError {
    var p = pos;
    defer { pos = p; }
    let n = css.len;
    guard p >= 0 && p < n && (css[p] == '"' || css[p] == '\'') else {
        return 0, 0, AnserError.InvalidSelector;
    }
    let q = css[p];
    p += 1;
    let start = list.str_buf.len;
    while p < n {
        let b = css[p];
        if b == q {
            p += 1;
            return start as! u32, (list.str_buf.len - start) as! u32, AnserError.Ok;
        }
        if b == '\\' {
            let np, eerr = sel_read_escape_into(list, css, p);
            guard eerr == AnserError.Ok && np >= 0 else { return 0, 0, eerr; }
            p = np;
            continue;
        }
        guard list.str_buf.len < MAX_SEL_STR_BYTES else {
            return 0, 0, AnserError.SelectorLimitExceeded;
        }
        list.str_buf.push(b);
        p += 1;
    }
    return 0, 0, AnserError.InvalidSelector;
}

// Reads a short ASCII pseudo-class/element keyword into a bounded stack buffer.
fn sel_read_pseudo_name(css: const u8[:], pos: i64&, out: u8[..64]&) -> bool {
    var p = pos;
    defer { pos = p; }
    let n = css.len;
    if out.len > 0 { out.clear(); }
    guard p >= 0 && p < n && (is_ascii_alpha(css[p]) || css[p] == '_' || css[p] == '-') else {
        return false;
    }
    while p < n && (is_ascii_alnum(css[p]) || css[p] == '_' || css[p] == '-') {
        guard out.len < 64 else { return false; }
        out.push(css[p]);
        p += 1;
    }
    return out.len > 0;
}

fn sel_parse_int(s: const u8[:], pos: i64&) -> i32, bool {
    let n = s.len;
    var p = pos;
    guard p >= 0 else { return 0, false; }
    var sign: i32 = 1;
    if p < n && (s[p] == '+' || s[p] == '-') {
        if s[p] == '-' { sign = -1; }
        p += 1;
    }
    let dstart = p;
    var acc: i64 = 0;
    while p < n && is_ascii_digit(s[p]) {
        if acc < 1000000 {
            acc = acc * 10 + (s[p] - '0');
        }
        p += 1;
    }
    guard p > dstart else { return 0, false; }
    pos = p;
    return (acc as! i32) * sign, true;
}

// Parses CSS `An+B` syntax (`odd`, `even`, `2n+1`, `-n+3`, `4`).
//
// Example:
//   raw = "-n+2" -> returns -1, 2, true
fn sel_parse_an_plus_b(raw: const u8[:]) -> i32, i32, bool {
    var p: i64 = 0;
    sel_skip_ws(raw, p);
    var end = raw.len;
    while end > p && is_ascii_whitespace(raw[end - 1]) {
        end -= 1;
    }
    guard p < end else { return 0, 0, false; }
    let s = raw[p..end];
    if ascii_eq_ignore_case(s, "odd") { return 2, 1, true; }
    if ascii_eq_ignore_case(s, "even") { return 2, 0, true; }

    var n_idx: i64 = -1;
    for i in s.len {
        if s[i] == 'n' || s[i] == 'N' {
            n_idx = i;
            break;
        }
    }
    if n_idx < 0 {
        var ip: i64 = 0;
        let b, ok = sel_parse_int(s, ip);
        guard ok && ip == s.len else { return 0, 0, false; }
        return 0, b, true;
    }

    var a: i32 = 1;
    if n_idx == 0 {
        a = 1;
    } else if n_idx == 1 && s[0] == '+' {
        a = 1;
    } else if n_idx == 1 && s[0] == '-' {
        a = -1;
    } else {
        var ap: i64 = 0;
        let av, aok = sel_parse_int(s[0..n_idx], ap);
        guard aok && ap == n_idx else { return 0, 0, false; }
        a = av;
    }

    let sn = s.len;
    var bp = n_idx + 1;
    sel_skip_ws(s, bp);
    if bp >= sn {
        return a, 0, true;
    }
    guard s[bp] == '+' || s[bp] == '-' else { return 0, 0, false; }
    let bsign: i32 = if s[bp] == '-' { -1 } else { 1 };
    bp += 1;
    sel_skip_ws(s, bp);
    let dstart = bp;
    var bacc: i64 = 0;
    while bp < sn && is_ascii_digit(s[bp]) {
        if bacc < 1000000 { bacc = bacc * 10 + (s[bp] - '0'); }
        bp += 1;
    }
    guard bp > dstart && bp == sn else { return 0, 0, false; }
    return a, (bacc as! i32) * bsign, true;
}

fn sel_parse_attr(list: SelectorList&, css: const u8[:], pos: i64&, out: SimpleSel&) -> AnserError {
    var p = pos;
    defer { pos = p; }
    let n = css.len;
    p += 1; // skip '['
    sel_skip_ws(css, p);
    let ns, nl, nerr = sel_read_ident_into(list, css, p);
    guard nerr == AnserError.Ok else { return nerr; }
    sel_skip_ws(css, p);
    guard p >= 0 && p < n else { return AnserError.InvalidSelector; }

    out = SimpleSel {
        kind:       SimpleKind.Attr,
        attr_op:    AttrOp.Exists,
        name_start: ns,
        name_len:   nl,
    };
    if css[p] == ']' {
        p += 1;
        return AnserError.Ok;
    }

    var op = AttrOp.Exact;
    let b = css[p];
    if b == '=' {
        p += 1;
    } else if p + 1 < n && css[p + 1] == '=' {
        if b == '~' { op = AttrOp.Includes; }
        else if b == '|' { op = AttrOp.DashMatch; }
        else if b == '^' { op = AttrOp.Prefix; }
        else if b == '$' { op = AttrOp.Suffix; }
        else if b == '*' { op = AttrOp.Substring; }
        else { return AnserError.InvalidSelector; }
        p += 2;
    } else {
        return AnserError.InvalidSelector;
    }

    sel_skip_ws(css, p);
    guard p >= 0 && p < n else { return AnserError.InvalidSelector; }
    var vs: u32 = 0;
    var vl: u32 = 0;
    if css[p] == '"' || css[p] == '\'' {
        let s, l, qerr = sel_read_quoted_into(list, css, p);
        guard qerr == AnserError.Ok else { return qerr; }
        vs = s;
        vl = l;
    } else {
        let s, l, ierr = sel_read_ident_into(list, css, p);
        guard ierr == AnserError.Ok else { return ierr; }
        vs = s;
        vl = l;
    }
    out.attr_op = op;
    out.val_off = vs;
    out.val_len = vl;

    sel_skip_ws(css, p);
    if p >= 0 && p < n && (css[p] == 'i' || css[p] == 'I' || css[p] == 's' || css[p] == 'S') {
        out.case_insensitive = css[p] == 'i' || css[p] == 'I';
        p += 1;
        sel_skip_ws(css, p);
    }
    guard p >= 0 && p < n && css[p] == ']' else { return AnserError.InvalidSelector; }
    p += 1;
    return AnserError.Ok;
}

// Finds the matching `)` for an already-consumed `(` at `css[pos..]` respecting quotes.
fn sel_find_matching_paren(css: const u8[:], pos: i64) -> i64, bool {
    var p = pos;
    let n = css.len;
    guard p >= 0 else { return 0, false; }
    var depth: i64 = 1;
    while p < n {
        let b = css[p];
        if b == '"' || b == '\'' {
            let q = b;
            p += 1;
            while p < n {
                if css[p] == '\\' {
                    p += 1;
                    if p < n { p += 1; }
                    continue;
                }
                if css[p] == q {
                    p += 1;
                    break;
                }
                p += 1;
            }
            continue;
        }
        if b == '(' {
            depth += 1;
        } else if b == ')' {
            depth -= 1;
            if depth == 0 { return p, true; }
        }
        p += 1;
    }
    return p, false;
}

// Advances `pos` past the next top-level `,` in `css[pos..end]`, skipping
// balanced `()`, `[]`, and quoted strings (used for forgiving selector recovery).
fn sel_skip_to_next_comma(css: const u8[:], pos: i64&, end: i64) {
    var paren_depth: i64 = 0;
    var brack_depth: i64 = 0;
    while pos < end {
        let b = css[pos];
        if b == '"' || b == '\'' {
            let q = b;
            pos += 1;
            while pos < end {
                if css[pos] == '\\' {
                    pos += 1;
                    if pos < end { pos += 1; }
                    continue;
                }
                if css[pos] == q {
                    pos += 1;
                    break;
                }
                pos += 1;
            }
            continue;
        }
        if b == '(' { paren_depth += 1; }
        else if b == ')' && paren_depth > 0 { paren_depth -= 1; }
        else if b == '[' { brack_depth += 1; }
        else if b == ']' && brack_depth > 0 { brack_depth -= 1; }
        else if b == ',' && paren_depth == 0 && brack_depth == 0 {
            pos += 1;
            return;
        }
        pos += 1;
    }
}

struct PendingGroup {
    group_id:    u32  = 0,
    start:       i64  = 0,
    end:         i64  = 0,
    depth:       i64  = 0,
    forgiving:   bool = false,
    is_relative: bool = false,
}

fn sel_classify_pseudo_elem(name: const u8[:]) -> PseudoElem, bool {
    if ascii_eq_ignore_case(name, "before") { return PseudoElem.Before, true; }
    if ascii_eq_ignore_case(name, "after") { return PseudoElem.After, true; }
    if ascii_eq_ignore_case(name, "first-line")
        || ascii_eq_ignore_case(name, "first-letter")
        || ascii_eq_ignore_case(name, "placeholder")
        || ascii_eq_ignore_case(name, "marker")
        || ascii_eq_ignore_case(name, "selection")
        || ascii_eq_ignore_case(name, "backdrop")
        || ascii_eq_ignore_case(name, "file-selector-button")
        || ascii_eq_ignore_case(name, "cue")
        || ascii_eq_ignore_case(name, "target-text")
        || ascii_eq_ignore_case(name, "details-content")
        || ascii_eq_ignore_case(name, "picker")
        || ascii_eq_ignore_case(name, "picker-icon")
        || ascii_eq_ignore_case(name, "spelling-error")
        || ascii_eq_ignore_case(name, "grammar-error")
    {
        return PseudoElem.Other, true;
    }
    if name.len >= 5 && name[0] == '-' {
        if (name.len > 8 && ascii_eq_ignore_case(name[0..8], "-webkit-"))
            || (name.len > 5 && ascii_eq_ignore_case(name[0..5], "-moz-"))
            || (name.len > 4 && ascii_eq_ignore_case(name[0..4], "-ms-"))
        {
            return PseudoElem.Other, true;
        }
    }
    return PseudoElem.None, false;
}

fn sel_classify_static_pseudo(name: const u8[:]) -> SimpleKind, bool {
    if ascii_eq_ignore_case(name, "root") { return SimpleKind.PseudoRoot, true; }
    if ascii_eq_ignore_case(name, "empty") { return SimpleKind.PseudoEmpty, true; }
    if ascii_eq_ignore_case(name, "first-child") { return SimpleKind.PseudoFirstChild, true; }
    if ascii_eq_ignore_case(name, "last-child") { return SimpleKind.PseudoLastChild, true; }
    if ascii_eq_ignore_case(name, "only-child") { return SimpleKind.PseudoOnlyChild, true; }
    if ascii_eq_ignore_case(name, "first-of-type") { return SimpleKind.PseudoFirstOfType, true; }
    if ascii_eq_ignore_case(name, "last-of-type") { return SimpleKind.PseudoLastOfType, true; }
    if ascii_eq_ignore_case(name, "only-of-type") { return SimpleKind.PseudoOnlyOfType, true; }
    if ascii_eq_ignore_case(name, "disabled") { return SimpleKind.PseudoDisabled, true; }
    if ascii_eq_ignore_case(name, "enabled") { return SimpleKind.PseudoEnabled, true; }
    if ascii_eq_ignore_case(name, "checked") { return SimpleKind.PseudoChecked, true; }
    if ascii_eq_ignore_case(name, "required") { return SimpleKind.PseudoRequired, true; }
    if ascii_eq_ignore_case(name, "optional") { return SimpleKind.PseudoOptional, true; }
    if ascii_eq_ignore_case(name, "read-only") { return SimpleKind.PseudoReadOnly, true; }
    if ascii_eq_ignore_case(name, "read-write") { return SimpleKind.PseudoReadWrite, true; }
    if ascii_eq_ignore_case(name, "open") { return SimpleKind.PseudoOpen, true; }
    if ascii_eq_ignore_case(name, "link") { return SimpleKind.PseudoLink, true; }
    if ascii_eq_ignore_case(name, "any-link") { return SimpleKind.PseudoAnyLink, true; }
    if ascii_eq_ignore_case(name, "placeholder-shown") {
        return SimpleKind.PseudoPlaceholderShown, true;
    }
    if ascii_eq_ignore_case(name, "hover") { return SimpleKind.PseudoHover, true; }
    if ascii_eq_ignore_case(name, "focus") { return SimpleKind.PseudoFocus, true; }
    if ascii_eq_ignore_case(name, "focus-visible") { return SimpleKind.PseudoFocusVisible, true; }
    if ascii_eq_ignore_case(name, "focus-within") { return SimpleKind.PseudoFocusWithin, true; }
    if ascii_eq_ignore_case(name, "active") { return SimpleKind.PseudoActive, true; }
    if ascii_eq_ignore_case(name, "target") { return SimpleKind.PseudoTarget, true; }
    if ascii_eq_ignore_case(name, "visited")
        || ascii_eq_ignore_case(name, "default")
        || ascii_eq_ignore_case(name, "indeterminate")
        || ascii_eq_ignore_case(name, "valid")
        || ascii_eq_ignore_case(name, "invalid")
        || ascii_eq_ignore_case(name, "in-range")
        || ascii_eq_ignore_case(name, "out-of-range")
        || ascii_eq_ignore_case(name, "autofill")
        || ascii_eq_ignore_case(name, "modal")
        || ascii_eq_ignore_case(name, "fullscreen")
        || ascii_eq_ignore_case(name, "user-valid")
        || ascii_eq_ignore_case(name, "user-invalid")
        || ascii_eq_ignore_case(name, "defined")
        || ascii_eq_ignore_case(name, "popover-open")
        || ascii_eq_ignore_case(name, "scope")
        || ascii_eq_ignore_case(name, "host")
    {
        return SimpleKind.PseudoNeverMatch, true;
    }
    return SimpleKind.Universal, false;
}

// Finds the top-level ` of ` separator in an `An+B of S` argument.
fn sel_find_nth_of(arg: const u8[:]) -> i64 {
    var paren: i64 = 0;
    var brack: i64 = 0;
    var quote: u8 = 0;
    var i: i64 = 0;
    while i + 1 < arg.len {
        let b = arg[i];
        if quote != 0 {
            if b == quote { quote = 0; }
            i += 1;
            continue;
        }
        if b == 34 || b == 39 { quote = b; i += 1; continue; }
        if b == 40 { paren += 1; }
        else if b == 41 && paren > 0 { paren -= 1; }
        else if b == 91 { brack += 1; }
        else if b == 93 && brack > 0 { brack -= 1; }
        else if paren == 0 && brack == 0 && (b == 111 || b == 79) &&
                (i == 0 || is_ascii_whitespace(arg[i - 1])) &&
                i + 1 < arg.len && (arg[i + 1] == 102 || arg[i + 1] == 70) &&
                (i + 2 >= arg.len ||
                 (!is_ascii_alnum(arg[i + 2]) && arg[i + 2] != '-' && arg[i + 2] != '_')) {
            return i;
        }
        i += 1;
    }
    -1
}

fn sel_parse_pseudo(
    list:       SelectorList&,
    css:        const u8[:],
    pos:        i64&,
    depth:      i64,
    pending:    PendingGroup[..128]&,
    out:        SimpleSel&,
    pseudo_out: PseudoElem&,
    emit_out:   bool&,
) -> AnserError {
    emit_out = true;
    let n = css.len;
    var p = pos + 1; // skip ':'
    defer { pos = p; }
    guard p >= 0 && p < n else { return AnserError.InvalidSelector; }

    var is_double_colon = false;
    if css[p] == ':' {
        is_double_colon = true;
        p += 1;
    }

    var name_buf: u8[..64] = [];
    guard sel_read_pseudo_name(css, p, name_buf) else { return AnserError.InvalidSelector; }
    guard p >= 0 else { return AnserError.InvalidSelector; }
    let pname = name_buf[..];

    if is_double_colon {
        // `::before`/`::after` may chain after a tree-abiding pseudo-element
        // such as `::details-content`.
        let chains = pseudo_out == PseudoElem.Other &&
                     (ascii_eq_ignore_case(pname, "before") || ascii_eq_ignore_case(pname, "after"));
        guard depth == 0 && (pseudo_out == PseudoElem.None || chains) else {
            return AnserError.InvalidSelector;
        }
        if p < n && css[p] == '(' {
            guard ascii_eq_ignore_case(pname, "part")
                || ascii_eq_ignore_case(pname, "slotted")
                || ascii_eq_ignore_case(pname, "highlight")
                || ascii_eq_ignore_case(pname, "picker")
            else {
                return AnserError.InvalidSelector;
            }
            let close_pos, found = sel_find_matching_paren(css, p + 1);
            guard found else { return AnserError.InvalidSelector; }
            p = close_pos + 1;
            pseudo_out = PseudoElem.Other;
            emit_out = false;
            return AnserError.Ok;
        }
        let pe, pe_ok = sel_classify_pseudo_elem(pname);
        guard pe_ok else { return AnserError.InvalidSelector; }
        pseudo_out = pe;
        emit_out = false;
        return AnserError.Ok;
    }

    // Legacy single-colon CSS2 pseudo-elements (`:before`, `:after`, `:first-line`, `:first-letter`).
    if (p >= n || css[p] != '(')
        && (ascii_eq_ignore_case(pname, "before")
            || ascii_eq_ignore_case(pname, "after")
            || ascii_eq_ignore_case(pname, "first-line")
            || ascii_eq_ignore_case(pname, "first-letter"))
    {
        // `::before`/`::after` may chain after a tree-abiding pseudo-element
        // such as `::details-content`.
        let chains = pseudo_out == PseudoElem.Other &&
                     (ascii_eq_ignore_case(pname, "before") || ascii_eq_ignore_case(pname, "after"));
        guard depth == 0 && (pseudo_out == PseudoElem.None || chains) else {
            return AnserError.InvalidSelector;
        }
        let pe, _ = sel_classify_pseudo_elem(pname);
        pseudo_out = pe;
        emit_out = false;
        return AnserError.Ok;
    }

    let sk, sk_ok = sel_classify_static_pseudo(pname);
    if sk_ok {
        guard p >= n || css[p] != '(' else { return AnserError.InvalidSelector; }
        out = SimpleSel { kind: sk };
        return AnserError.Ok;
    }

    guard p < n && css[p] == '(' else { return AnserError.InvalidSelector; }
    let arg_start = p + 1;
    let close_pos, found = sel_find_matching_paren(css, arg_start);
    guard found && close_pos >= arg_start && close_pos <= n else { return AnserError.InvalidSelector; }
    p = close_pos + 1;
    let arg = css[arg_start..close_pos];

    if ascii_eq_ignore_case(pname, "nth-child")
        || ascii_eq_ignore_case(pname, "nth-last-child")
        || ascii_eq_ignore_case(pname, "nth-of-type")
        || ascii_eq_ignore_case(pname, "nth-last-of-type")
    {
        let is_child = ascii_eq_ignore_case(pname, "nth-child")
            || ascii_eq_ignore_case(pname, "nth-last-child");
        // Selectors 4 §6.6.2: `An+B of <selector-list>` is valid for the
        // child-indexed pseudos only.
        let of_pos = if is_child { sel_find_nth_of(arg) } else { -1 };
        if of_pos >= 0 {
            let a, b, ok = sel_parse_an_plus_b(arg[0..of_pos]);
            guard ok else { return AnserError.InvalidSelector; }
            var sp = of_pos + 2;
            while sp < arg.len && is_ascii_whitespace(arg[sp]) { sp += 1; }
            guard sp < arg.len else { return AnserError.InvalidSelector; }
            guard depth < MAX_SEL_DEPTH && pending.len < 128 else {
                return AnserError.SelectorLimitExceeded;
            }
            let gid = list.groups.len as! u32;
            list.groups.push(SelGroup { .. });
            pending.push(PendingGroup {
                group_id:    gid,
                start:       arg_start + sp,
                end:         close_pos,
                depth:       depth + 1,
                forgiving:   false,
                is_relative: false,
            });
            let k = if ascii_eq_ignore_case(pname, "nth-last-child") {
                SimpleKind.PseudoNthLastChild
            } else {
                SimpleKind.PseudoNthChild
            };
            out = SimpleSel { kind: k, nth_a: a, nth_b: b, sub_group: gid };
            return AnserError.Ok;
        }
        let a2, b2, ok2 = sel_parse_an_plus_b(arg);
        guard ok2 else { return AnserError.InvalidSelector; }
        var k = SimpleKind.PseudoNthChild;
        if ascii_eq_ignore_case(pname, "nth-last-child") { k = SimpleKind.PseudoNthLastChild; }
        else if ascii_eq_ignore_case(pname, "nth-of-type") { k = SimpleKind.PseudoNthOfType; }
        else if ascii_eq_ignore_case(pname, "nth-last-of-type") {
            k = SimpleKind.PseudoNthLastOfType;
        }
        out = SimpleSel { kind: k, nth_a: a2, nth_b: b2 };
        return AnserError.Ok;
    }

    if ascii_eq_ignore_case(pname, "lang") {
        var lp: i64 = 0;
        sel_skip_ws(arg, lp);
        var lend = arg.len;
        while lend > lp && is_ascii_whitespace(arg[lend - 1]) { lend -= 1; }
        guard lp < lend else { return AnserError.InvalidSelector; }
        let lslice = arg[lp..lend];
        guard list.str_buf.len + lslice.len <= MAX_SEL_STR_BYTES else {
            return AnserError.SelectorLimitExceeded;
        }
        let lstart = list.str_buf.len as! u32;
        list.str_buf.append(lslice);
        out = SimpleSel {
            kind:       SimpleKind.PseudoLang,
            name_start: lstart,
            name_len:   lslice.len as! u32,
        };
        return AnserError.Ok;
    }

    var pk = SimpleKind.PseudoNot;
    var sub_forgiving = false;
    if ascii_eq_ignore_case(pname, "not") {
        pk = SimpleKind.PseudoNot;
        sub_forgiving = false;
    } else if ascii_eq_ignore_case(pname, "is") {
        pk = SimpleKind.PseudoIs;
        sub_forgiving = true;
    } else if ascii_eq_ignore_case(pname, "where") {
        pk = SimpleKind.PseudoWhere;
        sub_forgiving = true;
    } else if ascii_eq_ignore_case(pname, "has") {
        pk = SimpleKind.PseudoHas;
        sub_forgiving = true;
    } else {
        return AnserError.InvalidSelector;
    }

    guard depth < MAX_SEL_DEPTH && pending.len < 128 else {
        return AnserError.SelectorLimitExceeded;
    }
    let gid = list.groups.len as! u32;
    list.groups.push(SelGroup { .. });
    pending.push(PendingGroup {
        group_id:    gid,
        start:       arg_start,
        end:         close_pos,
        depth:       depth + 1,
        forgiving:   sub_forgiving,
        is_relative: pk == SimpleKind.PseudoHas,
    });
    out = SimpleSel { kind: pk, sub_group: gid };
    return AnserError.Ok;
}

fn sel_parse_compound(
    list:       SelectorList&,
    css:        const u8[:],
    pos:        i64&,
    end:        i64,
    depth:      i64,
    comb:       Combinator,
    pending:    PendingGroup[..128]&,
    pseudo_out: PseudoElem&,
) -> AnserError {
    let simple_start = list.simples.len as! u32;
    var count: u32 = 0;

    if pos < end {
        let b = css[pos];
        if b == '*' {
            pos += 1;
            list.simples.push(SimpleSel { kind: SimpleKind.Universal });
            count += 1;
        } else if sel_is_ident_start(b) {
            let ns, nl, terr = sel_read_ident_into(list, css[0..end], pos);
            guard terr == AnserError.Ok else { return terr; }
            let tag = lookup_html_tag(sel_str(list, ns, nl));
            list.simples.push(SimpleSel {
                kind:       SimpleKind.Tag,
                tag:        tag,
                name_start: ns,
                name_len:   nl,
            });
            count += 1;
        }
    }

    while pos < end {
        let b = css[pos];
        if b == '#' || b == '.' {
            pos += 1;
            let ns, nl, ierr = sel_read_ident_into(list, css[0..end], pos);
            guard ierr == AnserError.Ok else { return ierr; }
            let k = if b == '#' { SimpleKind.Id } else { SimpleKind.Class };
            list.simples.push(SimpleSel { kind: k, name_start: ns, name_len: nl });
            count += 1;
            continue;
        }
        if b == '[' {
            var s = SimpleSel { .. };
            let err = sel_parse_attr(list, css[0..end], pos, s);
            guard err == AnserError.Ok else { return err; }
            list.simples.push(s);
            count += 1;
            continue;
        }
        if b == ':' {
            var s = SimpleSel { .. };
            var emit = true;
            let err = sel_parse_pseudo(
                list,
                css[0..end],
                pos,
                depth,
                pending,
                s,
                pseudo_out,
                emit,
            );
            guard err == AnserError.Ok else { return err; }
            if emit {
                list.simples.push(s);
                count += 1;
            }
            continue;
        }
        break;
    }

    guard count > 0 || pseudo_out != PseudoElem.None else { return AnserError.InvalidSelector; }
    guard list.simples.len <= MAX_SEL_ITEMS && list.compounds.len < MAX_SEL_ITEMS else {
        return AnserError.SelectorLimitExceeded;
    }
    list.compounds.push(CompoundSel {
        simple_start:   simple_start,
        simple_len:     count,
        comb_from_left: comb,
    });
    return AnserError.Ok;
}

fn sel_rollback_pools(
    list:         SelectorList&,
    orig_groups:  i64,
    orig_sels:    i64,
    orig_comps:   i64,
    orig_simples: i64,
    orig_strs:    i64,
) {
    while list.groups.len > orig_groups { list.groups.pop(); }
    while list.selectors.len > orig_sels { list.selectors.pop(); }
    while list.compounds.len > orig_comps { list.compounds.pop(); }
    while list.simples.len > orig_simples { list.simples.pop(); }
    while list.str_buf.len > orig_strs { list.str_buf.pop(); }
}

fn sel_parse_one_complex(
    list:        SelectorList&,
    css:         const u8[:],
    pos:         i64&,
    end:         i64,
    depth:       i64,
    is_relative: bool,
    pending:     PendingGroup[..128]&,
) -> AnserError {
    let comp_start = list.compounds.len as! u32;
    var comp_count: u32 = 0;
    var comb = Combinator.None;
    var rel_comb = Combinator.None;
    var pe = PseudoElem.None;

    if is_relative {
        rel_comb = Combinator.Descendant;
        if pos < end {
            let lb = css[pos];
            if lb == '>' {
                rel_comb = Combinator.Child;
                pos += 1;
                sel_skip_ws(css[0..end], pos);
            } else if lb == '+' {
                rel_comb = Combinator.NextSibling;
                pos += 1;
                sel_skip_ws(css[0..end], pos);
            } else if lb == '~' {
                rel_comb = Combinator.SubseqSibling;
                pos += 1;
                sel_skip_ws(css[0..end], pos);
            }
        }
        guard pos < end else { return AnserError.InvalidSelector; }
    }

    while true {
        var comp_pe = PseudoElem.None;
        let cerr = sel_parse_compound(list, css, pos, end, depth, comb, pending, comp_pe);
        guard cerr == AnserError.Ok else { return cerr; }
        if comp_pe != PseudoElem.None {
            guard pe == PseudoElem.None else { return AnserError.InvalidSelector; }
            pe = comp_pe;
        }
        comp_count += 1;

        let ws_before = pos;
        sel_skip_ws(css[0..end], pos);
        let saw_ws = pos > ws_before;
        if pos >= end || css[pos] == ',' {
            break;
        }
        // Pseudo-elements are only allowed on the rightmost compound selector.
        guard pe == PseudoElem.None else { return AnserError.InvalidSelector; }

        let b = css[pos];
        if b == '>' {
            comb = Combinator.Child;
            pos += 1;
            sel_skip_ws(css[0..end], pos);
        } else if b == '+' {
            comb = Combinator.NextSibling;
            pos += 1;
            sel_skip_ws(css[0..end], pos);
        } else if b == '~' {
            comb = Combinator.SubseqSibling;
            pos += 1;
            sel_skip_ws(css[0..end], pos);
        } else if saw_ws {
            comb = Combinator.Descendant;
        } else {
            return AnserError.InvalidSelector;
        }
        guard pos < end else { return AnserError.InvalidSelector; }
    }

    guard list.selectors.len < MAX_SEL_ITEMS else {
        return AnserError.SelectorLimitExceeded;
    }
    list.selectors.push(ComplexSel {
        comp_start:  comp_start,
        comp_len:    comp_count,
        pseudo_elem: pe,
        rel_comb:    rel_comb,
    });
    return AnserError.Ok;
}

fn sel_parse_group_slice(
    list:    SelectorList&,
    css:     const u8[:],
    pg:      PendingGroup,
    pending: PendingGroup[..128]&,
) -> AnserError {
    var pos = pg.start;
    let end = pg.end;
    let sel_start = list.selectors.len as! u32;
    var sel_count: u32 = 0;

    while true {
        sel_skip_ws(css[0..end], pos);
        if pos >= end {
            guard pg.forgiving else { return AnserError.InvalidSelector; }
            break;
        }

        let snap_groups = list.groups.len;
        let snap_sels = list.selectors.len;
        let snap_comps = list.compounds.len;
        let snap_simples = list.simples.len;
        let snap_strs = list.str_buf.len;
        let snap_pending = pending.len;

        let err = sel_parse_one_complex(list, css, pos, end, pg.depth, pg.is_relative, pending);
        if err != AnserError.Ok {
            if pg.forgiving && err == AnserError.InvalidSelector {
                sel_rollback_pools(
                    list,
                    snap_groups,
                    snap_sels,
                    snap_comps,
                    snap_simples,
                    snap_strs,
                );
                while pending.len > snap_pending { pending.pop(); }
                sel_skip_to_next_comma(css, pos, end);
                continue;
            }
            return err;
        }
        sel_count += 1;

        if pos >= end {
            break;
        }
        if css[pos] == ',' {
            pos += 1;
            continue;
        }
        return AnserError.InvalidSelector;
    }

    list.groups[pg.group_id] = SelGroup { sel_start: sel_start, sel_len: sel_count };
    return AnserError.Ok;
}

fn sel_compute_specificity(list: SelectorList&, first_group: i64) {
    var gi = list.groups.len - 1;
    while gi >= first_group {
        let grp = list.groups[gi];
        for off in grp.sel_len {
            let si: i64 = (grp.sel_start as i64) + off;
            let csel = list.selectors[si];
            var sp = Specificity { .. };
            if csel.pseudo_elem != PseudoElem.None {
                sp.tag = 1;
            }
            for ci in csel.comp_len {
                let comp = list.compounds[(csel.comp_start as i64) + ci];
                for ki in comp.simple_len {
                    let s = list.simples[(comp.simple_start as i64) + ki];
                    match s.kind {
                        Universal => {},
                        PseudoWhere => {},
                        Tag => { sp = spec_add(sp, Specificity { tag: 1 }); },
                        Id => { sp = spec_add(sp, Specificity { id: 1 }); },
                        PseudoIs, PseudoNot, PseudoHas => {
                            var best = Specificity { .. };
                            if s.sub_group < list.groups.len {
                                let sub_g = list.groups[s.sub_group];
                                for sj in sub_g.sel_len {
                                    let sub_sp = list.selectors[(sub_g.sel_start as i64) + sj].spec;
                                    if spec_gt(sub_sp, best) { best = sub_sp; }
                                }
                            }
                            sp = spec_add(sp, best);
                        },
                        PseudoNthChild, PseudoNthLastChild => {
                            sp = spec_add(sp, Specificity { class_attr: 1 });
                            if s.sub_group < list.groups.len {
                                var best = Specificity { .. };
                                let sub_g = list.groups[s.sub_group];
                                for sj in sub_g.sel_len {
                                    let sub_sp = list.selectors[(sub_g.sel_start as i64) + sj].spec;
                                    if spec_gt(sub_sp, best) { best = sub_sp; }
                                }
                                sp = spec_add(sp, best);
                            }
                        },
                        _ => { sp = spec_add(sp, Specificity { class_attr: 1 }); },
                    }
                }
            }
            list.selectors[si].spec = sp;
        }
        gi -= 1;
    }
}

// Appends a parsed CSS selector list into shared `list` pools without clearing
// existing selectors. Rolls back all pool mutations on failure.
// Returns `(sel_start, sel_len, err)` into `list.selectors`.
//
// Example:
//   css = ":is(:bogus, #b2), div .card", forgiving = false -> (0, 2, Ok)
fn parse_selector_list_append(
    list:      SelectorList&,
    css:       const u8[:],
    forgiving: bool,
) -> u32, u32, AnserError {
    var p: i64 = 0;
    sel_skip_ws(css, p);
    guard p < css.len else { return 0, 0, AnserError.InvalidSelector; }

    let orig_groups = list.groups.len;
    let orig_sels = list.selectors.len;
    let orig_comps = list.compounds.len;
    let orig_simples = list.simples.len;
    let orig_strs = list.str_buf.len;
    let orig_root = list.root_group;
    var committed = false;
    defer if !committed {
        sel_rollback_pools(list, orig_groups, orig_sels, orig_comps, orig_simples, orig_strs);
        list.root_group = orig_root;
    };

    guard list.groups.len < MAX_SEL_ITEMS else {
        return 0, 0, AnserError.SelectorLimitExceeded;
    }
    let root_gid = list.groups.len as! u32;
    list.groups.push(SelGroup { .. });
    list.root_group = root_gid;

    var pending: PendingGroup[..128] = [];
    pending.push(PendingGroup {
        group_id:  root_gid,
        start:     0,
        end:       css.len,
        depth:     0,
        forgiving: forgiving,
    });

    var wi: i64 = 0;
    while true {
        if wi >= pending.len { break; }
        let pg = pending[wi];
        wi += 1;
        let err = sel_parse_group_slice(list, css, pg, pending);
        guard err == AnserError.Ok else { return 0, 0, err; }
    }

    sel_compute_specificity(list, orig_groups);
    let grp = list.groups[root_gid];
    if !forgiving && grp.sel_len == 0 {
        return 0, 0, AnserError.InvalidSelector;
    }
    committed = true;
    return grp.sel_start, grp.sel_len, AnserError.Ok;
}

// Parses a strict CSS selector list into flat SoA pools inside `list`.
//
// Example:
//   css = "article > p.lead" -> populates `list`, returns AnserError.Ok
fn parse_selector(list: SelectorList&, css: const u8[:]) -> AnserError {
    list.root_group = SEL_GROUP_NONE;
    if list.groups.len > 0 { list.groups.clear(); }
    if list.selectors.len > 0 { list.selectors.clear(); }
    if list.compounds.len > 0 { list.compounds.clear(); }
    if list.simples.len > 0 { list.simples.clear(); }
    if list.str_buf.len > 0 { list.str_buf.clear(); }
    let _, _, err = parse_selector_list_append(list, css, false);
    return err;
}

// Validates a strict CSS selector list by probing into `list` and unconditionally
// rolling back all pool mutations so `@supports selector(...)` needs zero extra stacks.
fn is_valid_selector_in(list: SelectorList&, css: const u8[:]) -> bool {
    let orig_groups = list.groups.len;
    let orig_sels = list.selectors.len;
    let orig_comps = list.compounds.len;
    let orig_simples = list.simples.len;
    let orig_strs = list.str_buf.len;
    let orig_root = list.root_group;
    defer {
        sel_rollback_pools(list, orig_groups, orig_sels, orig_comps, orig_simples, orig_strs);
        list.root_group = orig_root;
    };
    let _, _, err = parse_selector_list_append(list, css, false);
    return err == AnserError.Ok;
}

// Extracts the most selective rightmost bucket key (`Id` > `Class` > `Attr` > `Tag` > `Root` > `Universal`,
// or `NeverMatch` if any top-level compound contains a statically-unmatchable pseudo-class like `:hover`)
// for fast O(1) cascade rule indexing in `css/style.goose`.
fn selector_rightmost_key(
    list:    const SelectorList&,
    sel_idx: u32,
) -> RuleBucketKind, HtmlTag, const u8[:] {
    guard sel_idx < list.selectors.len else {
        return RuleBucketKind.Universal, HtmlTag.Unknown, "";
    }
    let csel = list.selectors[sel_idx];
    guard csel.comp_len > 0 else {
        return RuleBucketKind.Universal, HtmlTag.Unknown, "";
    }
    for ci in csel.comp_len {
        let cc = list.compounds[(csel.comp_start as i64) + ci];
        for si in cc.simple_len {
            if list.simples[(cc.simple_start as i64) + si].kind == SimpleKind.PseudoNeverMatch {
                return RuleBucketKind.NeverMatch, HtmlTag.Unknown, "";
            }
        }
    }
    let comp = list.compounds[(csel.comp_start as i64) + csel.comp_len - 1];

    var has_class = false;
    var cls_start: u32 = 0;
    var cls_len:   u32 = 0;
    var tb_has_attr = false;
    var attr_start: u32 = 0;
    var attr_len:   u32 = 0;
    var has_tag = false;
    var tag_val = HtmlTag.Unknown;
    var tag_start: u32 = 0;
    var tag_len:   u32 = 0;
    var has_root = false;

    for i in comp.simple_len {
        let s = list.simples[(comp.simple_start as i64) + i];
        if s.kind == SimpleKind.Id {
            return RuleBucketKind.Id, HtmlTag.Unknown, sel_str(list, s.name_start, s.name_len);
        }
        if !has_class && s.kind == SimpleKind.Class {
            has_class = true;
            cls_start = s.name_start;
            cls_len = s.name_len;
        }
        if !tb_has_attr && s.kind == SimpleKind.Attr && s.name_len > 0 {
            tb_has_attr = true;
            attr_start = s.name_start;
            attr_len = s.name_len;
        }
        if !has_tag && s.kind == SimpleKind.Tag {
            has_tag = true;
            tag_val = s.tag;
            tag_start = s.name_start;
            tag_len = s.name_len;
        }
        if s.kind == SimpleKind.PseudoRoot {
            has_root = true;
        }
    }
    if has_class {
        return RuleBucketKind.Class, HtmlTag.Unknown, sel_str(list, cls_start, cls_len);
    }
    if tb_has_attr {
        return RuleBucketKind.Attr, HtmlTag.Unknown, sel_str(list, attr_start, attr_len);
    }
    if has_tag {
        return RuleBucketKind.Tag, tag_val, sel_str(list, tag_start, tag_len);
    }
    if has_root {
        return RuleBucketKind.Root, HtmlTag.Unknown, "";
    }
    return RuleBucketKind.Universal, HtmlTag.Unknown, "";
}
