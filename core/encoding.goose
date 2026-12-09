// ============================================================================
// core/encoding.goose — WHATWG HTML encoding sniffing & decoding policy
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

import types;
import utf8;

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

// Prescans up to 1024 bytes for <meta charset=...> or <meta http-equiv="content-type" content="...">.
fn prescan_meta_encoding(src: const u8[:]) -> i32 {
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
fn decode_html_to_utf8(raw: const u8[:], transport_charset: const u8[:], out: u8[>..]&) -> i64 {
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
