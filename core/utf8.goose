// SPDX-License-Identifier: Apache-2.0
// Copyright (c) 2026 The Anser Contributors

// UTF-8 decoding with WHATWG maximal-subpart U+FFFD replacement,
// UTF-8 encoding, and ASCII byte classification/folding helpers.

import std;

const UTF8_REPLACEMENT: u32 = 0xFFFD;

fn ascii_lower_byte(b: u8) -> u8 {
    if b >= 'A' && b <= 'Z' {
        return b + 32;
    }
    return b;
}

fn is_ascii_alpha(b: u8) -> bool {
    return (b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z');
}

fn is_ascii_digit(b: u8) -> bool {
    return b >= '0' && b <= '9';
}

fn is_ascii_alnum(b: u8) -> bool {
    return is_ascii_alpha(b) || is_ascii_digit(b);
}

fn is_ascii_hex_digit(b: u8) -> bool {
    return is_ascii_digit(b) || (b >= 'a' && b <= 'f') || (b >= 'A' && b <= 'F');
}

fn hex_digit_val(b: u8) -> u32 {
    if b >= '0' && b <= '9' {
        return b - '0';
    }
    if b >= 'a' && b <= 'f' {
        return b - 'a' + 10;
    }
    if b >= 'A' && b <= 'F' {
        return b - 'A' + 10;
    }
    return 0;
}

// WHATWG Infra ASCII whitespace: TAB, LF, FF, CR, SPACE.
fn is_ascii_whitespace(b: u8) -> bool {
    return b == ' ' || b == '\t' || b == '\n' || b == '\r' || b == 0x0C;
}

fn ascii_eq_ignore_case(a: const u8[:], b: const u8[:]) -> bool {
    guard a.len == b.len else {
        return false;
    }
    for i in a.len {
        if ascii_lower_byte(a[i]) != ascii_lower_byte(b[i]) {
            return false;
        }
    }
    return true;
}

fn is_cont_byte(b: u8) -> bool {
    return (b & 0xC0) == 0x80;
}

// Decodes one UTF-8 scalar value at `data[pos]` and advances `pos`.
// Invalid sequences consume the maximal subpart per WHATWG Encoding Standard
// and return `(0xFFFD, false)`.
//
// Example:
//   data = [0xC3, 0x28], pos = 0 -> returns 0xFFFD, false, pos = 1
fn decode_utf8(data: const u8[:], pos: i64&) -> u32, bool {
    guard pos >= 0 && pos < data.len else {
        return UTF8_REPLACEMENT, false;
    }
    let b0 = data[pos];
    if b0 < 0x80 {
        pos += 1;
        return b0, true;
    }
    if b0 >= 0xC2 && b0 <= 0xDF {
        if pos + 1 < data.len && is_cont_byte(data[pos + 1]) {
            let cp: u32 = (((b0 & 0x1F) as u32) << 6) | (data[pos + 1] & 0x3F);
            pos += 2;
            return cp, true;
        }
        pos += 1;
        return UTF8_REPLACEMENT, false;
    }
    if b0 >= 0xE0 && b0 <= 0xEF {
        let lo: u8 = if b0 == 0xE0 { 0xA0 } else { 0x80 };
        let hi: u8 = if b0 == 0xED { 0x9F } else { 0xBF };
        if pos + 1 >= data.len || data[pos + 1] < lo || data[pos + 1] > hi {
            pos += 1;
            return UTF8_REPLACEMENT, false;
        }
        if pos + 2 >= data.len || !is_cont_byte(data[pos + 2]) {
            pos += 2;
            return UTF8_REPLACEMENT, false;
        }
        let cp: u32 = (((b0 & 0x0F) as u32) << 12)
            | (((data[pos + 1] & 0x3F) as u32) << 6)
            | (data[pos + 2] & 0x3F);
        pos += 3;
        return cp, true;
    }
    if b0 >= 0xF0 && b0 <= 0xF4 {
        let lo: u8 = if b0 == 0xF0 { 0x90 } else { 0x80 };
        let hi: u8 = if b0 == 0xF4 { 0x8F } else { 0xBF };
        if pos + 1 >= data.len || data[pos + 1] < lo || data[pos + 1] > hi {
            pos += 1;
            return UTF8_REPLACEMENT, false;
        }
        if pos + 2 >= data.len || !is_cont_byte(data[pos + 2]) {
            pos += 2;
            return UTF8_REPLACEMENT, false;
        }
        if pos + 3 >= data.len || !is_cont_byte(data[pos + 3]) {
            pos += 3;
            return UTF8_REPLACEMENT, false;
        }
        let cp: u32 = (((b0 & 0x07) as u32) << 18)
            | (((data[pos + 1] & 0x3F) as u32) << 12)
            | (((data[pos + 2] & 0x3F) as u32) << 6)
            | (data[pos + 3] & 0x3F);
        pos += 4;
        return cp, true;
    }
    pos += 1;
    return UTF8_REPLACEMENT, false;
}

// Encodes Unicode scalar value `cp` into UTF-8 bytes appended to `out`.
// Invalid codepoints (surrogates or > 0x10FFFF) are replaced with U+FFFD.
fn append_utf8(out: u8[>..]&, cp: u32) {
    var v = cp;
    if v > 0x10FFFF || (v >= 0xD800 && v <= 0xDFFF) {
        v = UTF8_REPLACEMENT;
    }
    if v < 0x80 {
        out.push(v as! u8);
    } else if v < 0x800 {
        out.push((0xC0 | (v >> 6)) as! u8);
        out.push((0x80 | (v & 0x3F)) as! u8);
    } else if v < 0x10000 {
        out.push((0xE0 | (v >> 12)) as! u8);
        out.push((0x80 | ((v >> 6) & 0x3F)) as! u8);
        out.push((0x80 | (v & 0x3F)) as! u8);
    } else {
        out.push((0xF0 | (v >> 18)) as! u8);
        out.push((0x80 | ((v >> 12) & 0x3F)) as! u8);
        out.push((0x80 | ((v >> 6) & 0x3F)) as! u8);
        out.push((0x80 | (v & 0x3F)) as! u8);
    }
}
