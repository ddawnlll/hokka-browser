// ============================================================================
// core/encoding.goose — WHATWG HTML character encoding sniffing & transcoding
// ============================================================================
//
// WHY
//   HTML documents arrive in UTF-8, UTF-16LE/BE, Windows-1252, Windows-1254,
//   ISO-8859-9, and other legacy encodings declared via BOM, HTTP Content-Type,
//   or <meta charset>. Decoding to valid UTF-8 before tokenization prevents
//   mojibake (e.g. Turkish characters) [M:0.5.2§10d].
//
// WHAT
//   Implements WHATWG HTML §13.2.3.2 encoding sniffing (BOM -> transport ->
//   1024-byte <meta> prescan -> UTF-8 default) and transcoding to valid UTF-8.
//
// WHERE
//   core/html.goose ──calls──▶ decode_html_to_utf8() (this file)
//
// INVARIANTS
//   - Invalid UTF-8 sequences and unpaired UTF-16 surrogates emit U+FFFD.
//   - <meta> declarations of utf-16/utf-16le/utf-16be map to UTF-8 per WHATWG.
//   - Output buffer is always valid UTF-8.
//
// MONOGRAPH   [M:0.5.2§10d] [M:K1]
// ============================================================================

import types;

const ENC_UNKNOWN:    u8 = 0;
const ENC_UTF8:       u8 = 1;
const ENC_UTF16LE:    u8 = 2;
const ENC_UTF16BE:    u8 = 3;
const ENC_WIN1252:    u8 = 4;
const ENC_WIN1254:    u8 = 5;
const ENC_ISO8859_9:  u8 = 6;
const ENC_ISO8859_15: u8 = 7;
const ENC_WIN1251:    u8 = 8;

// Appends Unicode codepoint `cp` as UTF-8 bytes into `out`.
fn push_utf8_cp(out: u8[>..]&, cp: u32) {
    if cp < 0x80 {
        out.push(cp as u8);
    } else if cp < 0x800 {
        out.push((0xC0 | (cp >> 6)) as u8);
        out.push((0x80 | (cp & 0x3F)) as u8);
    } else if cp < 0x10000 {
        out.push((0xE0 | (cp >> 12)) as u8);
        out.push((0x80 | ((cp >> 6) & 0x3F)) as u8);
        out.push((0x80 | (cp & 0x3F)) as u8);
    } else if cp <= 0x10FFFF {
        out.push((0xF0 | (cp >> 18)) as u8);
        out.push((0x80 | ((cp >> 12) & 0x3F)) as u8);
        out.push((0x80 | ((cp >> 6) & 0x3F)) as u8);
        out.push((0x80 | (cp & 0x3F)) as u8);
    } else {
        out.push(0xEF); out.push(0xBF); out.push(0xBD);
    }
}

// Appends U+FFFD replacement character in UTF-8.
fn push_fffd(out: u8[>..]&) {
    out.push(0xEF); out.push(0xBF); out.push(0xBD);
}

// Maps an ASCII encoding label (trimmed) to an ENC_* constant per WHATWG Encoding §4.2.
fn resolve_enc_label(raw: const u8[:]) -> u8 {
    var s: i64 = 0;
    var e = raw.len;
    while s < e && (raw[s] <= 32) { s += 1; }
    while e > s && (raw[e - 1] <= 32) { e -= 1; }
    if e <= s { return ENC_UNKNOWN; }
    let lbl = raw[s..e];
    if ascii_ieq(lbl, "utf-8") || ascii_ieq(lbl, "utf8") || ascii_ieq(lbl, "unicode-1-1-utf-8") {
        return ENC_UTF8;
    }
    if ascii_ieq(lbl, "utf-16le") || ascii_ieq(lbl, "utf-16") { return ENC_UTF16LE; }
    if ascii_ieq(lbl, "utf-16be") { return ENC_UTF16BE; }
    if ascii_ieq(lbl, "windows-1252") || ascii_ieq(lbl, "iso-8859-1") || ascii_ieq(lbl, "iso_8859-1") ||
       ascii_ieq(lbl, "latin1") || ascii_ieq(lbl, "l1") || ascii_ieq(lbl, "us-ascii") ||
       ascii_ieq(lbl, "ascii") || ascii_ieq(lbl, "cp1252") || ascii_ieq(lbl, "x-cp1252") {
        return ENC_WIN1252;
    }
    if ascii_ieq(lbl, "windows-1254") || ascii_ieq(lbl, "cp1254") || ascii_ieq(lbl, "x-cp1254") {
        return ENC_WIN1254;
    }
    if ascii_ieq(lbl, "iso-8859-9") || ascii_ieq(lbl, "iso_8859-9") || ascii_ieq(lbl, "latin5") ||
       ascii_ieq(lbl, "l5") || ascii_ieq(lbl, "csisolatin5") {
        return ENC_ISO8859_9;
    }
    if ascii_ieq(lbl, "iso-8859-15") || ascii_ieq(lbl, "iso_8859-15") || ascii_ieq(lbl, "latin9") {
        return ENC_ISO8859_15;
    }
    if ascii_ieq(lbl, "windows-1251") || ascii_ieq(lbl, "cp1251") || ascii_ieq(lbl, "x-cp1251") {
        return ENC_WIN1251;
    }
    ENC_UNKNOWN
}

// Extracts `charset=...` from a Content-Type string (e.g. "text/html; charset=windows-1254").
fn extract_charset_param(ct: const u8[:]) -> u8 {
    var i: i64 = 0;
    while i + 7 < ct.len {
        if (ct[i] == 99 || ct[i] == 67) && ascii_ieq(ct[i..(i + 7)], "charset") {
            var j = i + 7;
            while j < ct.len && ct[j] <= 32 { j += 1; }
            if j < ct.len && ct[j] == 61 { // '='
                j += 1;
                while j < ct.len && ct[j] <= 32 { j += 1; }
                var q: u8 = 0;
                if j < ct.len && (ct[j] == 34 || ct[j] == 39) {
                    q = ct[j];
                    j += 1;
                }
                let start = j;
                while j < ct.len {
                    let c = ct[j];
                    if q != 0 {
                        if c == q { break; }
                    } else if c == 59 || c <= 32 || c == 34 || c == 39 || c == 62 {
                        break;
                    }
                    j += 1;
                }
                let enc = resolve_enc_label(ct[start..j]);
                if enc != ENC_UNKNOWN { return enc; }
            }
        }
        i += 1;
    }
    ENC_UNKNOWN
}

// Prescans up to 1024 bytes for <meta charset=...> or <meta http-equiv="content-type" content="...">.
fn prescan_meta_encoding(src: const u8[:]) -> u8 {
    let limit = if src.len < 1024 { src.len } else { 1024 };
    var i: i64 = 0;
    while i + 5 < limit {
        if src[i] == 60 { // '<'
            // Skip HTML comments <!-- ... -->
            if i + 3 < limit && src[i + 1] == 33 && src[i + 2] == 45 && src[i + 3] == 45 {
                i += 4;
                while i + 2 < limit && !(src[i] == 45 && src[i + 1] == 45 && src[i + 2] == 62) {
                    i += 1;
                }
                i += 3;
                continue;
            }
            if i + 5 < limit && ascii_ieq(src[(i + 1)..(i + 5)], "meta") &&
               (src[i + 5] <= 32 || src[i + 5] == 47 || src[i + 5] == 62) {
                let tag_start = i + 5;
                var tag_end = tag_start;
                while tag_end < limit && src[tag_end] != 62 { tag_end += 1; }
                let tag_body = src[tag_start..tag_end];
                let enc = extract_charset_param(tag_body);
                if enc != ENC_UNKNOWN {
                    // WHATWG §13.2.3.2: <meta> utf-16 labels map to utf-8.
                    if enc == ENC_UTF16LE || enc == ENC_UTF16BE { return ENC_UTF8; }
                    return enc;
                }
                i = tag_end + 1;
                continue;
            }
        }
        i += 1;
    }
    ENC_UNKNOWN
}

// Maps Windows-1252 0x80..0x9F byte to Unicode codepoint (WHATWG Encoding §10).
fn win1252_c1(b: u8) -> u32 {
    if b == 0x80 { return 0x20AC; }
    if b == 0x82 { return 0x201A; }
    if b == 0x83 { return 0x0192; }
    if b == 0x84 { return 0x201E; }
    if b == 0x85 { return 0x2026; }
    if b == 0x86 { return 0x2020; }
    if b == 0x87 { return 0x2021; }
    if b == 0x88 { return 0x02C6; }
    if b == 0x89 { return 0x2030; }
    if b == 0x8A { return 0x0160; }
    if b == 0x8B { return 0x2039; }
    if b == 0x8C { return 0x0152; }
    if b == 0x8E { return 0x017D; }
    if b == 0x91 { return 0x2018; }
    if b == 0x92 { return 0x2019; }
    if b == 0x93 { return 0x201C; }
    if b == 0x94 { return 0x201D; }
    if b == 0x95 { return 0x2022; }
    if b == 0x96 { return 0x2013; }
    if b == 0x97 { return 0x2014; }
    if b == 0x98 { return 0x02DC; }
    if b == 0x99 { return 0x2122; }
    if b == 0x9A { return 0x0161; }
    if b == 0x9B { return 0x203A; }
    if b == 0x9C { return 0x0153; }
    if b == 0x9E { return 0x017E; }
    if b == 0x9F { return 0x0178; }
    b as u32
}

// Decodes a single-byte legacy encoding (win1252, win1254, iso-8859-9, iso-8859-15, win1251) to UTF-8.
fn decode_single_byte(src: const u8[:], enc: u8, out: u8[>..]&) {
    for i in 0..src.len {
        let b = src[i];
        if b < 0x80 {
            out.push(b);
            continue;
        }
        var cp: u32 = b as u32;
        if enc == ENC_WIN1252 {
            cp = win1252_c1(b);
        } else if enc == ENC_WIN1254 || enc == ENC_ISO8859_9 {
            if enc == ENC_WIN1254 && b < 0xA0 {
                cp = win1252_c1(b);
            } else if b == 0xD0 { cp = 0x011E; }      // Ğ
            else if b == 0xDD { cp = 0x0130; }        // İ
            else if b == 0xDE { cp = 0x015E; }        // Ş
            else if b == 0xF0 { cp = 0x011F; }        // ğ
            else if b == 0xFD { cp = 0x0131; }        // ı
            else if b == 0xFE { cp = 0x015F; }        // ş
        } else if enc == ENC_ISO8859_15 {
            if b == 0xA4 { cp = 0x20AC; }
            else if b == 0xA6 { cp = 0x0160; }
            else if b == 0xA8 { cp = 0x0161; }
            else if b == 0xB4 { cp = 0x017D; }
            else if b == 0xB8 { cp = 0x017E; }
            else if b == 0xBC { cp = 0x0152; }
            else if b == 0xBD { cp = 0x0153; }
            else if b == 0xBE { cp = 0x0178; }
        } else if enc == ENC_WIN1251 {
            if b >= 0xC0 { cp = 0x0410 + ((b - 0xC0) as u32); }
            else if b == 0xA8 { cp = 0x0401; }
            else if b == 0xB8 { cp = 0x0451; }
        }
        push_utf8_cp(out, cp);
    }
}

// Decodes UTF-16LE or UTF-16BE bytes into UTF-8 with surrogate pair & U+FFFD handling.
fn decode_utf16(src: const u8[:], little_endian: bool, out: u8[>..]&) {
    var i: i64 = 0;
    while i + 1 < src.len {
        let u1: u32 = if little_endian {
            (src[i] as u32) | ((src[i + 1] as u32) << 8)
        } else {
            ((src[i] as u32) << 8) | (src[i + 1] as u32)
        };
        i += 2;
        if u1 >= 0xD800 && u1 <= 0xDBFF {
            if i + 1 < src.len {
                let u2: u32 = if little_endian {
                    (src[i] as u32) | ((src[i + 1] as u32) << 8)
                } else {
                    ((src[i] as u32) << 8) | (src[i + 1] as u32)
                };
                if u2 >= 0xDC00 && u2 <= 0xDFFF {
                    i += 2;
                    let cp = 0x10000 + (((u1 - 0xD800) << 10) | (u2 - 0xDC00));
                    push_utf8_cp(out, cp);
                    continue;
                }
            }
            push_fffd(out);
        } else if u1 >= 0xDC00 && u1 <= 0xDFFF {
            push_fffd(out);
        } else {
            push_utf8_cp(out, u1);
        }
    }
    if i < src.len { push_fffd(out); } // trailing odd byte
}

// Validates UTF-8 bytes and replaces invalid byte sequences with U+FFFD.
fn decode_utf8_validated(src: const u8[:], out: u8[>..]&) {
    var i: i64 = 0;
    while i < src.len {
        let b0 = src[i];
        if b0 < 0x80 {
            out.push(b0);
            i += 1;
            continue;
        }
        if b0 >= 0xC2 && b0 <= 0xDF && i + 1 < src.len {
            let b1 = src[i + 1];
            if (b1 & 0xC0) == 0x80 {
                out.push(b0); out.push(b1);
                i += 2;
                continue;
            }
        } else if b0 >= 0xE0 && b0 <= 0xEF && i + 2 < src.len {
            let b1 = src[i + 1];
            let b2 = src[i + 2];
            let ok = (b1 & 0xC0) == 0x80 && (b2 & 0xC0) == 0x80 &&
                     !(b0 == 0xE0 && b1 < 0xA0) &&
                     !(b0 == 0xED && b1 >= 0xA0); // reject UTF-16 surrogates
            if ok {
                out.push(b0); out.push(b1); out.push(b2);
                i += 3;
                continue;
            }
        } else if b0 >= 0xF0 && b0 <= 0xF4 && i + 3 < src.len {
            let b1 = src[i + 1];
            let b2 = src[i + 2];
            let b3 = src[i + 3];
            let ok = (b1 & 0xC0) == 0x80 && (b2 & 0xC0) == 0x80 && (b3 & 0xC0) == 0x80 &&
                     !(b0 == 0xF0 && b1 < 0x90) &&
                     !(b0 == 0xF4 && b1 >= 0x90);
            if ok {
                out.push(b0); out.push(b1); out.push(b2); out.push(b3);
                i += 4;
                continue;
            }
        }
        push_fffd(out);
        i += 1;
    }
}

// Sniffs HTML document encoding (BOM -> transport -> <meta> prescan -> UTF-8) and
// decodes `raw` into valid UTF-8 in `out` [M:0.5.2§10d].
fn decode_html_to_utf8(raw: const u8[:], transport_charset: const u8[:], out: u8[>..]&) {
    out.clear();
    var skip: i64 = 0;
    var enc: u8 = ENC_UNKNOWN;

    // 1. BOM sniffing (highest precedence, WHATWG §13.2.3.2).
    if raw.len >= 3 && raw[0] == 0xEF && raw[1] == 0xBB && raw[2] == 0xBF {
        enc = ENC_UTF8;
        skip = 3;
    } else if raw.len >= 2 && raw[0] == 0xFE && raw[1] == 0xFF {
        enc = ENC_UTF16BE;
        skip = 2;
    } else if raw.len >= 2 && raw[0] == 0xFF && raw[1] == 0xFE {
        enc = ENC_UTF16LE;
        skip = 2;
    }

    // 2. Transport Content-Type charset.
    if enc == ENC_UNKNOWN && transport_charset.len > 0 {
        enc = extract_charset_param(transport_charset);
        if enc == ENC_UNKNOWN { enc = resolve_enc_label(transport_charset); }
    }

    // 3. <meta> prescan (first 1024 bytes).
    if enc == ENC_UNKNOWN {
        enc = prescan_meta_encoding(raw);
    }

    // 4. Default UTF-8.
    if enc == ENC_UNKNOWN { enc = ENC_UTF8; }

    let body = raw[skip..raw.len];
    if enc == ENC_UTF8 {
        decode_utf8_validated(body, out);
    } else if enc == ENC_UTF16LE {
        decode_utf16(body, true, out);
    } else if enc == ENC_UTF16BE {
        decode_utf16(body, false, out);
    } else {
        decode_single_byte(body, enc, out);
    }
}
