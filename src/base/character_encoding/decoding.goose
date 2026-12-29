// ============================================================================
// src/base/character_encoding/decoding.goose — WHATWG HTML encoding sniffing & decoding policy
// ============================================================================
//
// WHY
//   HTML documents arrive in UTF-8, UTF-16 and many legacy encodings
//   declared via BOM, HTTP Content-Type, or <meta charset>. The label table
//   and the legacy codecs are large and must match WHATWG exactly, so they
//   come from the pinned Lexbor Encoding module (#176) through a leaf C
//   bridge. Hokka keeps only the sniffing policy, which is browser-specific.
//
// WHAT
//   1. BOM -> transport charset -> <meta> prescan -> UTF-8 (WHATWG §13.2.3.2).
//   2. Valid UTF-8 is borrowed from the input without a copy.
//   3. Other input is decoded by Lexbor into a bounded output buffer sized
//      3*n+4, the proven upper bound for every WHATWG decoder.
//
// WHERE
//   core/hokka.goose ──calls──▶ decode_html_to_utf8() (this file)
//                                │ extern fn (leaf)
//                                ▼
//                              core/encoding_lexbor.c ──calls──▶ third_party/lexbor
//                                │ UTF-8 validation uses core/utf8.goose
//
// INVARIANTS
//   - Lexbor is the only label and codec table. No ad hoc mapping lives here.
//   - ENC_* values mirror lxb_encoding_t in third_party/lexbor (PIN). Lexbor
//     returns -1 for unknown labels; the policy treats that as "not declared".
//   - The borrowed path returns the body offset in the input. The decoded
//     path fills `out` and returns -1, so the caller reads the right buffer.
//   - Malformed bytes become U+FFFD; decoding never fails on input data.
//
// MONOGRAPH   [M:0.5.2§10d] [M:K1] [M:Y8]
// ============================================================================

import engine.document.types;
import base.character_encoding.utf8;

// Leaf C functions from core/encoding_lexbor.c. Neither calls back into Goose [M:Y8].
extern fn hokka_encoding_lookup(label: const u8&, len: i64) -> i32;
extern fn hokka_encoding_decode_utf8(enc: i32, src: const u8&, n: i64,
                                     out: u8&, cap: i64) -> i64;

// Values mirror lxb_encoding_t in third_party/lexbor/source/lexbor/encoding/const.h.
const ENC_UNKNOWN: i32 = -1;
const ENC_UTF16BE: i32 = 0x19;
const ENC_UTF16LE: i32 = 0x1a;
const ENC_UTF8:    i32 = 0x1b;

// Maps a charset label to a Lexbor encoding id, or ENC_UNKNOWN.
// Trims ASCII whitespace; Lexbor performs the case-insensitive WHATWG lookup.
fn resolve_enc_label(raw: const u8[:]) -> i32 {
    var s: i64 = 0;
    var e = raw.len;
    while s < e && (raw[s] <= 32) { s += 1; }
    while e > s && (raw[e - 1] <= 32) { e -= 1; }
    if e <= s { return ENC_UNKNOWN; }
    return hokka_encoding_lookup(raw[s], e - s);
}

// Extracts `charset=...` from a Content-Type string (e.g. "text/html; charset=windows-1254").
fn extract_charset_param(ct: const u8[:]) -> i32 {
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

// State gathered from one <meta> tag while prescanning (WHATWG §13.2.3.2).
// need_pragma: -1 = null, 0 = false (charset attribute), 1 = true (content attribute).
struct MetaScan {
    got_pragma:  bool = false,
    need_pragma: i32 = -1,
    charset:     i32 = ENC_UNKNOWN,
}

fn is_html_ws(b: u8) -> bool {
    return b == 9 || b == 10 || b == 12 || b == 13 || b == 32;
}

// Returns the index just past the next '>' at or after `pos`, or src.len.
fn skip_past_gt(src: const u8[:], pos: i64) -> i64 {
    var p = pos;
    while p < src.len && src[p] != 62 { p += 1; }
    if p < src.len { return p + 1; }
    src.len
}

// Applies one <meta> attribute to `ms` (http-equiv=content-type, content=..., charset=...).
fn apply_meta_attr(name: const u8[:], value: const u8[:], ms: MetaScan&) {
    if ascii_ieq(name, "http-equiv") && ascii_ieq(value, "content-type") {
        ms.got_pragma = true;
    }
    if ascii_ieq(name, "content") && ms.charset == ENC_UNKNOWN {
        let enc = extract_charset_param(value);
        if enc != ENC_UNKNOWN {
            ms.charset = enc;
            ms.need_pragma = 1;
        }
    }
    if ascii_ieq(name, "charset") {
        ms.charset = resolve_enc_label(value);
        ms.need_pragma = 0;
    }
}

// Reads the attributes of the tag whose name ended at `pos`, up to its '>' (not consumed).
// Quoted values may contain '>'. `ms` is updated only when `is_meta` is true.
fn scan_tag_attrs(src: const u8[:], pos: i64&, is_meta: bool, ms: MetaScan&) {
    while pos < src.len {
        while pos < src.len && (is_html_ws(src[pos]) || src[pos] == 47) { pos += 1; }
        if pos >= src.len || src[pos] == 62 { return; }
        // Attribute name: at least one byte, then up to '=', whitespace, '/' or '>'.
        let ns = pos;
        pos += 1;
        while pos < src.len && src[pos] != 61 && !is_html_ws(src[pos]) &&
              src[pos] != 47 && src[pos] != 62 {
            pos += 1;
        }
        let ne = pos;
        while pos < src.len && is_html_ws(src[pos]) { pos += 1; }
        var vs: i64 = pos;
        var ve: i64 = pos;
        if pos < src.len && src[pos] == 61 { // '='
            pos += 1;
            while pos < src.len && is_html_ws(src[pos]) { pos += 1; }
            if pos < src.len && (src[pos] == 34 || src[pos] == 39) {
                let q = src[pos];
                pos += 1;
                vs = pos;
                while pos < src.len && src[pos] != q { pos += 1; }
                ve = pos;
                if pos < src.len { pos += 1; }
            } else {
                vs = pos;
                while pos < src.len && !is_html_ws(src[pos]) && src[pos] != 62 { pos += 1; }
                ve = pos;
            }
        }
        if is_meta {
            apply_meta_attr(src[ns..ne], src[vs..ve], ms);
        }
    }
}

// Prescans the first 1024 bytes for a <meta> charset declaration (WHATWG §13.2.3.2).
// Comments and bogus markup are skipped; other tags are skipped with their attributes,
// so a `<meta` inside a quoted attribute value is not read as a declaration.
fn prescan_meta_encoding(src: const u8[:]) -> i32 {
    let window = if src.len < 1024 { src.len } else { 1024 };
    let s = src[0..window];
    var pos: i64 = 0;
    while pos < s.len {
        if s[pos] != 60 { // '<'
            pos += 1;
            continue;
        }
        // "<!--" ... "-->"
        if pos + 3 < s.len && s[pos + 1] == 33 && s[pos + 2] == 45 && s[pos + 3] == 45 {
            var e = pos + 4;
            var found = false;
            while e + 2 < s.len {
                if s[e] == 45 && s[e + 1] == 45 && s[e + 2] == 62 {
                    found = true;
                    break;
                }
                e += 1;
            }
            if !found { return ENC_UNKNOWN; }
            pos = e + 3;
            continue;
        }
        // "</", "<!", "<?": bogus comment or end tag, skip to '>'.
        if pos + 1 < s.len && (s[pos + 1] == 47 || s[pos + 1] == 33 || s[pos + 1] == 63) {
            pos = skip_past_gt(s, pos + 2);
            continue;
        }
        if pos + 1 < s.len && is_ascii_alpha(s[pos + 1]) {
            var p = pos + 1;
            let is_meta = pos + 5 < s.len && ascii_ieq(s[(pos + 1)..(pos + 5)], "meta") &&
                          (is_html_ws(s[pos + 5]) || s[pos + 5] == 47);
            var ms = MetaScan { .. };
            scan_tag_attrs(s, p, is_meta, ms);
            if is_meta && ms.charset != ENC_UNKNOWN && ms.need_pragma != -1 &&
               (ms.need_pragma == 0 || ms.got_pragma) {
                // WHATWG §13.2.3.2: utf-16 declarations are treated as utf-8.
                if ms.charset == ENC_UTF16LE || ms.charset == ENC_UTF16BE { return ENC_UTF8; }
                return ms.charset;
            }
            pos = skip_past_gt(s, p);
            continue;
        }
        pos += 1;
    }
    ENC_UNKNOWN
}

// True if `b` is well-formed UTF-8 under the WHATWG decoder in core/utf8.goose.
fn utf8_is_valid(b: const u8[:]) -> bool {
    var pos: i64 = 0;
    while pos < b.len {
        let _cp, ok = decode_utf8(b, pos);
        if !ok { return false; }
    }
    true
}

// Decodes `raw` to UTF-8 with the sniffed encoding [M:0.5.2§10d].
// Returns the body offset in `raw` when the body is already valid UTF-8 and
// is borrowed as-is (no copy). Otherwise fills `out` and returns -1.
fn decode_html_to_utf8(raw: const u8[:], transport_charset: const u8[:], out: u8[>..]&, sniffed: i32&) -> i64 {
    var skip: i64 = 0;
    var enc: i32 = ENC_UNKNOWN;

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
    sniffed = enc;

    let body = raw[skip..raw.len];
    out.clear();
    if body.len == 0 { return skip; }
    if enc == ENC_UTF8 && utf8_is_valid(body) { return skip; }

    // Output is at most 3 bytes per input byte plus one U+FFFD (see encoding_lexbor.c).
    let cap: i64 = body.len * 3 + 4;
    out.resize(cap, 0);
    let written = hokka_encoding_decode_utf8(enc, body[0], body.len, out[0], cap);
    if written < 0 {
        out.clear();
        return -1;
    }
    out.resize(written);
    -1
}
