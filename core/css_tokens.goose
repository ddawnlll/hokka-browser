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
    // Preserve the parsed number for conversions sensitive to byte rounding.
    precise_number: f64      = 0.0,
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
    tok.precise_number = 0.0;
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

// After cancellation, 10^100 already exceeds the entire f32 range for
// our bounded significand. Keep the factor finite even for zero times 10^999.
fn css_scale_decimal(value: f64, exp: i64) -> f64 {
    var e = exp;
    var neg = false;
    if e < 0 {
        neg = true;
        e = -e;
    }
    if e > 100 {
        e = 100;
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

// Compare the unretained digits with the exact distance to the binary midpoint.
// The denominator is at most 2^54, so each decimal step fits in u64.
fn css_tail_rounds_up(tail: const u8[:], distance: u64, denominator: u64, odd: bool) -> bool {
    if distance >= denominator {
        return false;
    }
    var remaining = distance;
    for i in 0..tail.len {
        if tail[i] == '.' {
            continue;
        }
        remaining *= 10;
        let digit = (tail[i] - '0') as u64;
        if digit != remaining / denominator {
            return digit > remaining / denominator;
        }
        remaining %= denominator;
    }
    return remaining == 0 && odd;
}

// Divide a wide significand by 10^places (0..26) before rounding to f64.
// Keep powers of two in the exact binary scale: twice 5^26 fits in u64.
fn css_wide_decimal(digits: u64, places: i64, tail: const u8[:], tail_factor: u64) -> f64 {
    var divisor: u64 = 1;
    var scale: f64 = 1.0;
    var remaining = places;
    while remaining > 0 {
        divisor *= 5;
        scale *= 0.5;
        remaining -= 1;
    }
    while digits / divisor >= 9007199254740992 {
        divisor *= 2;
        scale *= 2.0;
    }

    // Generate 53 significant bits, then round once to nearest, ties to even.
    var quotient = digits / divisor;
    var remainder = digits % divisor;
    var denominator = 2 * tail_factor;
    while quotient < 4503599627370496 {
        denominator *= 2;
        remainder *= 2;
        quotient *= 2;
        if remainder >= divisor {
            remainder -= divisor;
            quotient += 1;
        }
        scale *= 0.5;
    }
    // Each doubling also doubles the omitted fraction of the significand.
    if remainder * 2 > divisor
        || css_tail_rounds_up(tail, divisor - remainder * 2, denominator, (quotient & 1) != 0)
    {
        quotient += 1;
    }
    return quotient * scale;
}

// Consume a confirmed number prefix for both tokenizer and fast value paths.
// Bound the significand and combine decimal shifts before scaling.
fn css_consume_number(input: const u8[:], position: i64&) -> f64, bool {
    var p = position;
    defer { position = p; }
    let n = input.len;
    var sign: f64 = 1.0;
    var is_integer = true;
    if p < n && (input[p] == '+' || input[p] == '-') {
        if input[p] == '-' { sign = -1.0; }
        p += 1;
    }
    // The sign is separate, so all 19 retained digits fit in u64.
    var tail_start = n;
    var digits: u64 = 0;
    var shift: i64 = 0;
    while p < n && is_ascii_digit(input[p]) {
        if digits < 1000000000000000000 {
            digits = digits * 10 + (input[p] - '0');
        } else {
            if tail_start == n {
                tail_start = p;
            }
            shift += 1;
        }
        p += 1;
    }
    if p < n && input[p] == '.' && p + 1 < n && is_ascii_digit(input[p + 1]) {
        is_integer = false;
        p += 1;
        while p < n && is_ascii_digit(input[p]) {
            if digits < 1000000000000000000 {
                digits = digits * 10 + (input[p] - '0');
                shift -= 1;
            } else if tail_start == n {
                tail_start = p;
            }
            p += 1;
        }
    }
    let tail_end = p;
    if p < n && (input[p] == 'e' || input[p] == 'E') {
        var cursor = p + 1;
        var exponent_sign: i64 = 1;
        if cursor < n && (input[cursor] == '+' || input[cursor] == '-') {
            if input[cursor] == '-' {
                exponent_sign = -1;
            }
            cursor += 1;
        }
        if cursor < n && is_ascii_digit(input[cursor]) {
            is_integer = false;
            var exponent: i64 = 0;
            while cursor < n && is_ascii_digit(input[cursor]) {
                // At most n digit positions can cancel the exponent.
                if exponent < n + 100 {
                    exponent = exponent * 10 + (input[cursor] - '0');
                }
                cursor += 1;
            }
            p = cursor;
            shift += exponent * exponent_sign;
        }
    }
    // Even at zero shift, discarded digits can break a binary64 tie.
    if digits > 9007199254740992 && shift >= -26 && (shift < 0 || (shift == 0 && tail_start < n)) {
        if tail_start == n {
            tail_start = tail_end;
        }
        return css_wide_decimal(digits, -shift, input[tail_start..tail_end], 1) * sign, is_integer;
    }
    // Keep the odd factor exact until conversion. The remaining power of
    // two scales without rounding; stop before multiplying past u64 max.
    if digits > 9007199254740992 && shift > 0 {
        var product = digits;
        var scale: f64 = 1.0;
        var places = shift;
        while places > 0 && product <= 3689348814741910323 {
            product *= 5;
            scale *= 2.0;
            places -= 1;
        }
        if places == 0 {
            // With 19 retained digits only one factor of five fits. Apply
            // it to the omitted fraction too, before rounding the product.
            if tail_start < tail_end {
                return css_wide_decimal(product, 0, input[tail_start..tail_end], 5) * scale * sign, is_integer;
            }
            return product * scale * sign, is_integer;
        }
    }
    // 10^22 is the last exact binary64 power of ten. Move excess places
    // into the integer while it still fits in 53 bits so only the product rounds.
    if shift > 22 && digits > 0 {
        var expanded = digits;
        var places = shift;
        while places > 22 && expanded <= 900719925474099 {
            expanded *= 10;
            places -= 1;
        }
        if places == 22 {
            return css_scale_decimal(expanded, places) * sign, is_integer;
        }
    }
    var significand = digits as! f64;
    if shift != 0 {
        significand = css_scale_decimal(significand, shift);
    }
    return significand * sign, is_integer;
}

// Classify a numeric token by the suffix immediately following its number.
fn css_consume_numeric(tok: CssTokenizer&, input: const u8[:]) -> CssTokKind {
    var p = tok.pos;
    defer { tok.pos = p; }
    let n = input.len;
    guard p >= 0 else { return CssTokKind.Number; }
    let number, is_integer = css_consume_number(input, p);
    tok.precise_number = number;
    tok.num_val = number as f32;
    tok.is_int = is_integer;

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
    guard css_starts_number(s, 0) else { return 0.0, "", false, false; }
    var p: i64 = 0;
    let number, _ = css_consume_number(s, p);
    let num = number as f32;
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
    tok.precise_number = 0.0;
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
