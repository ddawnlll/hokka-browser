// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 The Anser Contributors

// CSS Syntax Level 3 zero-allocation-per-token iterative tokenizer.

import std;
import utf8;
import limits;

enum CssTokKind {
    Ident,
    Function,
    AtKeyword,
    Hash,
    String,
    Url,
    BadString,
    BadUrl,
    Number,
    Percentage,
    Dimension,
    Delim,
    Whitespace,
    Colon,
    Semicolon,
    Comma,
    LParen,
    RParen,
    LBracket,
    RBracket,
    LBrace,
    RBrace,
    Cdo,
    Cdc,
    Eof,
}

struct CssTokenizer {
    limits:    SandboxLimits = SandboxLimits { .. },
    pos:       i64           = 0,
    tok_count: u32           = 0,
    start_pos: i64           = 0,
    end_pos:   i64           = 0,
    num_val:   f32           = 0.0,
    is_int:    bool          = false,
    is_id:     bool          = false,
    delim:     u8            = 0,
    unit_buf:  u8[..32]      = [],
    text_buf:  u8[..1024]    = [],
}

fn init_css_tokenizer(tok: CssTokenizer&, limits: SandboxLimits = SandboxLimits { .. }) {
    tok.limits = limits;
    tok.pos = 0;
    tok.tok_count = 0;
    tok.start_pos = 0;
    tok.end_pos = 0;
    tok.num_val = 0.0;
    tok.is_int = false;
    tok.is_id = false;
    tok.delim = 0;
    if tok.text_buf.len > 0 { tok.text_buf.clear(); }
    if tok.unit_buf.len > 0 { tok.unit_buf.clear(); }
}

fn css_is_nl(b: u8) -> bool {
    return b == '\n' || b == '\r' || b == 0x0C;
}

fn css_is_ws(b: u8) -> bool {
    return b == ' ' || b == '\t' || b == '\n' || b == '\r' || b == 0x0C;
}

fn css_is_ident_start_byte(b: u8) -> bool {
    return is_ascii_alpha(b) || b == '_' || b >= 0x80;
}

fn css_is_ident_byte(b: u8) -> bool {
    return is_ascii_alnum(b) || b == '_' || b == '-' || b >= 0x80;
}

fn css_is_valid_escape(input: const u8[:], pos: i64) -> bool {
    guard pos >= 0 && pos + 1 < input.len && input[pos] == '\\' else { return false; }
    return !css_is_nl(input[pos + 1]);
}

fn css_starts_ident(input: const u8[:], pos: i64) -> bool {
    guard pos >= 0 && pos < input.len else { return false; }
    let b = input[pos];
    if b == '-' {
        if pos + 1 >= input.len { return false; }
        let b2 = input[pos + 1];
        return css_is_ident_start_byte(b2) || b2 == '-' || css_is_valid_escape(input, pos + 1);
    }
    if css_is_ident_start_byte(b) { return true; }
    return css_is_valid_escape(input, pos);
}

fn css_starts_number(input: const u8[:], pos: i64) -> bool {
    guard pos >= 0 && pos < input.len else { return false; }
    let b = input[pos];
    if is_ascii_digit(b) { return true; }
    if b == '+' || b == '-' {
        if pos + 1 < input.len && is_ascii_digit(input[pos + 1]) { return true; }
        return pos + 2 < input.len && input[pos + 1] == '.' && is_ascii_digit(input[pos + 2]);
    }
    if b == '.' {
        return pos + 1 < input.len && is_ascii_digit(input[pos + 1]);
    }
    return false;
}

fn css_hex_digit(b: u8) -> u32 {
    if b >= '0' && b <= '9' { return b - '0'; }
    if b >= 'a' && b <= 'f' { return b - 'a' + 10; }
    return b - 'A' + 10;
}

fn css_append_utf8_1024(out: u8[..1024]&, cp: u32) {
    if cp < 0x80 {
        if out.len < 1024 { out.push(cp as! u8); }
    } else if cp < 0x800 {
        if out.len + 2 <= 1024 {
            out.push((0xC0 | (cp >> 6)) as! u8);
            out.push((0x80 | (cp & 0x3F)) as! u8);
        }
    } else if cp < 0x10000 {
        if out.len + 3 <= 1024 {
            out.push((0xE0 | (cp >> 12)) as! u8);
            out.push((0x80 | ((cp >> 6) & 0x3F)) as! u8);
            out.push((0x80 | (cp & 0x3F)) as! u8);
        }
    } else if cp <= 0x10FFFF {
        if out.len + 4 <= 1024 {
            out.push((0xF0 | (cp >> 18)) as! u8);
            out.push((0x80 | ((cp >> 12) & 0x3F)) as! u8);
            out.push((0x80 | ((cp >> 6) & 0x3F)) as! u8);
            out.push((0x80 | (cp & 0x3F)) as! u8);
        }
    }
}

// Consumes a CSS backslash escape after `\` at `input[pos]` into `out`.
//
// Example:
//   input = "20foo", pos = 0 -> appends ' ' to out, pos = 2
fn css_consume_escape(input: const u8[:], pos: i64&, out: u8[..1024]&) {
    var p = pos;
    defer { pos = p; }
    let n = input.len;
    if p < 0 || p >= n {
        css_append_utf8_1024(out, UTF8_REPLACEMENT);
        return;
    }
    if is_ascii_hex_digit(input[p]) {
        var cp:    u32 = 0;
        var count: i64 = 0;
        while p < n && count < 6 && is_ascii_hex_digit(input[p]) {
            cp = cp * 16 + css_hex_digit(input[p]);
            p += 1;
            count += 1;
        }
        if p < n && css_is_ws(input[p]) {
            if input[p] == '\r' && p + 1 < n && input[p + 1] == '\n' {
                p += 2;
            } else {
                p += 1;
            }
        }
        if cp == 0 || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF) {
            cp = UTF8_REPLACEMENT;
        }
        css_append_utf8_1024(out, cp);
        return;
    }
    if input[p] == 0 {
        css_append_utf8_1024(out, UTF8_REPLACEMENT);
    } else if out.len < 1024 {
        out.push(input[p]);
    }
    p += 1;
}

// Consumes a CSS identifier starting at `input[pos]` into `out`, advancing `pos`.
//
// Example:
//   input = "font-size: 14px", pos = 0 -> out = "font-size", pos = 9
fn css_consume_ident_into(input: const u8[:], pos: i64&, out: u8[..1024]&) {
    var p = pos;
    defer { pos = p; }
    let n = input.len;
    guard p >= 0 else { return; }
    while p < n {
        let b = input[p];
        if css_is_ident_byte(b) {
            if out.len < 1024 { out.push(b); }
            p += 1;
            continue;
        }
        if css_is_valid_escape(input, p) {
            p += 1;
            css_consume_escape(input, p, out);
            guard p >= 0 else { return; }
            continue;
        }
        break;
    }
}

// Consumes a quoted CSS string after the opening `quote` byte into `out`, advancing `pos`.
//
// Example:
//   input = "hello\"", pos = 0, quote = '"' -> out = "hello", pos = 6, CssTokKind.String
fn css_consume_string(input: const u8[:], pos: i64&, quote: u8, out: u8[..1024]&) -> CssTokKind {
    var p = pos;
    defer { pos = p; }
    let n = input.len;
    guard p >= 0 else { return CssTokKind.String; }
    while p < n {
        let b = input[p];
        if b == quote {
            p += 1;
            return CssTokKind.String;
        }
        if css_is_nl(b) {
            return CssTokKind.BadString;
        }
        if b == '\\' {
            p += 1;
            if p >= n {
                return CssTokKind.String;
            }
            if css_is_nl(input[p]) {
                if input[p] == '\r' && p + 1 < n && input[p + 1] == '\n' {
                    p += 2;
                } else {
                    p += 1;
                }
                continue;
            }
            css_consume_escape(input, p, out);
            guard p >= 0 else { return CssTokKind.String; }
            continue;
        }
        if b == 0 {
            css_append_utf8_1024(out, UTF8_REPLACEMENT);
        } else if out.len < 1024 {
            out.push(b);
        }
        p += 1;
    }
    return CssTokKind.String;
}

fn css_skip_escape(input: const u8[:], pos: i64&) {
    var p = pos;
    defer { pos = p; }
    let n = input.len;
    guard p >= 0 && p < n else { return; }
    if is_ascii_hex_digit(input[p]) {
        var digits: i64 = 0;
        while p < n && digits < 6 && is_ascii_hex_digit(input[p]) {
            p += 1;
            digits += 1;
        }
        if p < n && css_is_ws(input[p]) {
            if input[p] == '\r' && p + 1 < n && input[p + 1] == '\n' {
                p += 2;
            } else {
                p += 1;
            }
        }
        return;
    }
    p += 1;
}

// Copy plain unit bytes directly; decode an escaped suffix as a CSS identifier.
fn css_consume_unit_into(input: const u8[:], pos: i64&, out: u8[..32]&, scratch: u8[..1024]&) {
    var p = pos;
    defer { pos = p; }
    let n = input.len;
    guard p >= 0 else { return; }
    while p < n {
        let b = input[p];
        if css_is_ident_byte(b) {
            if out.len < 32 { out.push(b); }
            p += 1;
            continue;
        }
        if css_is_valid_escape(input, p) {
            // Dimension tokens leave the tokenizer's text buffer unused.
            css_consume_ident_into(input, p, scratch);
            var index: i64 = 0;
            while index < scratch.len && out.len < 32 {
                out.push(scratch[index]);
                index += 1;
            }
            scratch.clear();
        }
        break;
    }
}

fn css_consume_bad_url_remnants(input: const u8[:], pos: i64&) {
    var p = pos;
    defer { pos = p; }
    let n = input.len;
    guard p >= 0 else { return; }
    while p < n {
        let b = input[p];
        p += 1;
        if b == ')' { return; }
        if b == '\\' && p < n && !css_is_nl(input[p]) {
            css_skip_escape(input, p);
            guard p >= 0 else { return; }
        }
    }
}

// Consumes an unquoted `url(...)` payload starting after `url(` into `out`, advancing `pos`.
//
// Example:
//   input = "a.png)", pos = 0 -> out = "a.png", pos = 6, CssTokKind.Url
fn css_consume_unquoted_url(input: const u8[:], pos: i64&, out: u8[..1024]&) -> CssTokKind {
    var p = pos;
    defer { pos = p; }
    let n = input.len;
    if out.len > 0 { out.clear(); }
    guard p >= 0 else { return CssTokKind.Url; }
    while p < n && css_is_ws(input[p]) { p += 1; }
    while p < n {
        let b = input[p];
        if b == ')' {
            p += 1;
            return CssTokKind.Url;
        }
        if css_is_ws(b) {
            while p < n && css_is_ws(input[p]) { p += 1; }
            if p >= n { return CssTokKind.Url; }
            if input[p] == ')' {
                p += 1;
                return CssTokKind.Url;
            }
            css_consume_bad_url_remnants(input, p);
            return CssTokKind.BadUrl;
        }
        if b == '"' || b == '\'' || b == '(' || b <= 0x08 || b == 0x0B || (b >= 0x0E && b <= 0x1F)
            || b == 0x7F
        {
            css_consume_bad_url_remnants(input, p);
            return CssTokKind.BadUrl;
        }
        if b == '\\' {
            if css_is_valid_escape(input, p) {
                p += 1;
                css_consume_escape(input, p, out);
                guard p >= 0 else { return CssTokKind.Url; }
                continue;
            }
            css_consume_bad_url_remnants(input, p);
            return CssTokKind.BadUrl;
        }
        if out.len < 1024 { out.push(b); }
        p += 1;
    }
    return CssTokKind.Url;
}

// Scale before narrowing to f32: large exponents can cancel a tiny fraction
// or a large integer. Keep each factor finite, even for zero times 10^999.
fn css_scale_decimal(significand: f64, exp: i32) -> f64 {
    var value = significand;
    var e = exp;
    var neg = false;
    if e < 0 {
        neg = true;
        e = -e;
    }
    while e > 300 {
        value *= if neg { 1.0e-300 } else { 1.0e300 };
        e -= 300;
    }
    var res:  f64 = 1.0;
    var base: f64 = 10.0;
    while e > 0 {
        if (e & 1) != 0 { res *= base; }
        base *= base;
        e >>= 1;
    }
    if neg { return value / res; }
    return value * res;
}

fn css_consume_numeric(tok: CssTokenizer&, input: const u8[:]) -> CssTokKind {
    var p = tok.pos;
    defer { tok.pos = p; }
    let n = input.len;
    var sign: f64 = 1.0;
    tok.is_int = true;
    guard p >= 0 else { return CssTokKind.Number; }
    if p < n && (input[p] == '+' || input[p] == '-') {
        if input[p] == '-' { sign = -1.0; }
        p += 1;
    }
    var val: f64 = 0.0;
    while p < n && is_ascii_digit(input[p]) {
        val = val * 10.0 + (input[p] - '0');
        p += 1;
    }
    if p < n && input[p] == '.' && p + 1 < n && is_ascii_digit(input[p + 1]) {
        tok.is_int = false;
        p += 1;
        var scale: f64 = 0.1;
        while p < n && is_ascii_digit(input[p]) {
            val += (input[p] - '0') * scale;
            scale *= 0.1;
            p += 1;
        }
    }
    if p < n && (input[p] == 'e' || input[p] == 'E') {
        var ep = p + 1;
        var esign: i32 = 1;
        if ep < n && (input[ep] == '+' || input[ep] == '-') {
            if input[ep] == '-' { esign = -1; }
            ep += 1;
        }
        if ep < n && is_ascii_digit(input[ep]) {
            tok.is_int = false;
            var exp: i32 = 0;
            while ep < n && is_ascii_digit(input[ep]) {
                if exp < 400 { exp = exp * 10 + (input[ep] - '0'); }
                ep += 1;
            }
            p = ep;
            val = css_scale_decimal(val, exp * esign);
        }
    }
    tok.num_val = (val * sign) as f32;

    if css_starts_ident(input, p) {
        css_consume_unit_into(input, p, tok.unit_buf, tok.text_buf);
        return CssTokKind.Dimension;
    }
    if p < n && input[p] == '%' {
        p += 1;
        return CssTokKind.Percentage;
    }
    return CssTokKind.Number;
}

// Zero-stack fast parser for trimmed single CSS numbers, percentages, and ASCII dimensions
// (e.g. "16px", "-1.5rem", "100%", "0", "0.95", "180deg") without allocating a `CssTokenizer`.
// Returns `(num_val, unit_slice, is_pct, ok)`. Rejects comments, escapes, or trailing tokens.
fn css_fast_parse_num_unit(s: const u8[:]) -> f32, const u8[:], bool, bool {
    let n = s.len;
    guard n > 0 else { return 0.0, "", false, false; }
    var p:    i64 = 0;
    var sign: f64 = 1.0;
    if s[0] == '+' {
        p = 1;
    } else if s[0] == '-' {
        sign = -1.0;
        p = 1;
    }
    guard p < n else { return 0.0, "", false, false; }

    var val: f64 = 0.0;
    var has_digits = false;
    while p < n && is_ascii_digit(s[p]) {
        val = val * 10.0 + (s[p] - '0');
        has_digits = true;
        p += 1;
    }
    if p < n && s[p] == '.' {
        guard p + 1 < n && is_ascii_digit(s[p + 1]) else {
            return 0.0, "", false, false;
        }
        p += 1;
        var scale: f64 = 0.1;
        while p < n && is_ascii_digit(s[p]) {
            val += (s[p] - '0') * scale;
            scale *= 0.1;
            has_digits = true;
            p += 1;
        }
    }
    guard has_digits else { return 0.0, "", false, false; }

    if p < n && (s[p] == 'e' || s[p] == 'E') {
        var ep = p + 1;
        var esign: i32 = 1;
        if ep < n && (s[ep] == '+' || s[ep] == '-') {
            if s[ep] == '-' { esign = -1; }
            ep += 1;
        }
        if ep < n && is_ascii_digit(s[ep]) {
            var exp: i32 = 0;
            while ep < n && is_ascii_digit(s[ep]) {
                if exp < 400 { exp = exp * 10 + (s[ep] - '0'); }
                ep += 1;
            }
            p = ep;
            val = css_scale_decimal(val, exp * esign);
        }
    }

    let num = (val * sign) as f32;
    if p == n { return num, "", false, true; }
    if s[p] == '%' {
        return num, "", true, p + 1 == n;
    }
    let ustart = p;
    while p < n {
        let b = s[p];
        if is_ascii_alnum(b) || b == '-' || b == '_' {
            p += 1;
        } else {
            return 0.0, "", false, false;
        }
    }
    return num, s[ustart..n], false, true;
}

fn css_skip_comments(input: const u8[:], pos: i64&) {
    var p = pos;
    defer { pos = p; }
    let n = input.len;
    let last = n - 1;
    guard p >= 0 else { return; }
    while p < last && input[p] == '/' && input[p + 1] == '*' {
        p += 2;
        while p < last && !(input[p] == '*' && input[p + 1] == '/') {
            p += 1;
        }
        if p < last {
            p += 2;
        } else {
            p = n;
        }
    }
}

// Advances `tok` to the next CSS Syntax Level 3 token in `input`.
// Populates `tok.text_buf`, `tok.unit_buf`, `tok.num_val`, `tok.is_id`, `tok.delim`,
// and byte range `[tok.start_pos..tok.end_pos]`.
//
// Example:
//   input = "1.5e2px" -> CssTokKind.Dimension, num_val = 150.0, unit_buf = "px"
fn next_css_token(tok: CssTokenizer&, input: const u8[:]) -> CssTokKind, AnserError {
    let n = input.len;
    let max_bytes: i64 = tok.limits.max_css_bytes;
    guard n <= max_bytes else { return CssTokKind.Eof, AnserError.CssLimitExceeded; }

    css_skip_comments(input, tok.pos);
    tok.start_pos = tok.pos;
    if tok.pos < 0 || tok.pos >= n {
        tok.end_pos = tok.pos;
        return CssTokKind.Eof, AnserError.Ok;
    }

    guard tok.tok_count < tok.limits.max_tokens else {
        return CssTokKind.Eof, AnserError.CssLimitExceeded;
    }
    tok.tok_count += 1;

    if tok.text_buf.len > 0 { tok.text_buf.clear(); }
    if tok.unit_buf.len > 0 { tok.unit_buf.clear(); }
    tok.num_val = 0.0;
    tok.is_int = false;
    tok.is_id = false;
    tok.delim = 0;

    let b = input[tok.pos];

    if css_is_ws(b) {
        var wp = tok.pos;
        while wp < n && css_is_ws(input[wp]) { wp += 1; }
        tok.pos = wp;
        tok.end_pos = wp;
        return CssTokKind.Whitespace, AnserError.Ok;
    }

    if b == '"' || b == '\'' {
        tok.pos += 1;
        let k = css_consume_string(input, tok.pos, b, tok.text_buf);
        tok.end_pos = tok.pos;
        return k, AnserError.Ok;
    }

    if b == '#' {
        tok.pos += 1;
        if tok.pos < n
            && (css_is_ident_byte(input[tok.pos]) || css_is_valid_escape(input, tok.pos))
        {
            tok.is_id = css_starts_ident(input, tok.pos);
            css_consume_ident_into(input, tok.pos, tok.text_buf);
            tok.end_pos = tok.pos;
            return CssTokKind.Hash, AnserError.Ok;
        }
        tok.delim = '#';
        tok.end_pos = tok.pos;
        return CssTokKind.Delim, AnserError.Ok;
    }

    if b == '(' { tok.pos += 1; tok.end_pos = tok.pos; return CssTokKind.LParen, AnserError.Ok; }
    if b == ')' { tok.pos += 1; tok.end_pos = tok.pos; return CssTokKind.RParen, AnserError.Ok; }
    if b == ',' { tok.pos += 1; tok.end_pos = tok.pos; return CssTokKind.Comma, AnserError.Ok; }
    if b == ':' { tok.pos += 1; tok.end_pos = tok.pos; return CssTokKind.Colon, AnserError.Ok; }
    if b == ';' { tok.pos += 1; tok.end_pos = tok.pos; return CssTokKind.Semicolon, AnserError.Ok; }
    if b == '[' { tok.pos += 1; tok.end_pos = tok.pos; return CssTokKind.LBracket, AnserError.Ok; }
    if b == ']' { tok.pos += 1; tok.end_pos = tok.pos; return CssTokKind.RBracket, AnserError.Ok; }
    if b == '{' { tok.pos += 1; tok.end_pos = tok.pos; return CssTokKind.LBrace, AnserError.Ok; }
    if b == '}' { tok.pos += 1; tok.end_pos = tok.pos; return CssTokKind.RBrace, AnserError.Ok; }

    if b == '<' && tok.pos + 3 < n
        && input[tok.pos + 1] == '!'
        && input[tok.pos + 2] == '-'
        && input[tok.pos + 3] == '-'
    {
        tok.pos += 4;
        tok.end_pos = tok.pos;
        return CssTokKind.Cdo, AnserError.Ok;
    }

    if b == '-' && tok.pos + 2 < n
        && input[tok.pos + 1] == '-'
        && input[tok.pos + 2] == '>'
    {
        tok.pos += 3;
        tok.end_pos = tok.pos;
        return CssTokKind.Cdc, AnserError.Ok;
    }

    if css_starts_number(input, tok.pos) {
        let k = css_consume_numeric(tok, input);
        tok.end_pos = tok.pos;
        return k, AnserError.Ok;
    }

    if b == '@' {
        tok.pos += 1;
        if css_starts_ident(input, tok.pos) {
            css_consume_ident_into(input, tok.pos, tok.text_buf);
            tok.end_pos = tok.pos;
            return CssTokKind.AtKeyword, AnserError.Ok;
        }
        tok.delim = '@';
        tok.end_pos = tok.pos;
        return CssTokKind.Delim, AnserError.Ok;
    }

    if css_starts_ident(input, tok.pos) {
        css_consume_ident_into(input, tok.pos, tok.text_buf);
        if tok.pos >= 0 && tok.pos < n && input[tok.pos] == '(' {
            tok.pos += 1;
            if ascii_eq_ignore_case(tok.text_buf[..], "url") {
                var peek = tok.pos;
                while peek < n && css_is_ws(input[peek]) { peek += 1; }
                if peek >= n || (input[peek] != '"' && input[peek] != '\'') {
                    let uk = css_consume_unquoted_url(input, tok.pos, tok.text_buf);
                    tok.end_pos = tok.pos;
                    return uk, AnserError.Ok;
                }
            }
            tok.end_pos = tok.pos;
            return CssTokKind.Function, AnserError.Ok;
        }
        tok.end_pos = tok.pos;
        return CssTokKind.Ident, AnserError.Ok;
    }

    tok.delim = b;
    tok.pos += 1;
    tok.end_pos = tok.pos;
    return CssTokKind.Delim, AnserError.Ok;
}
