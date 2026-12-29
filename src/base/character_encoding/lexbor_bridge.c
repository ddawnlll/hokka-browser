// ============================================================================
// src/base/character_encoding/lexbor_bridge.c — leaf C bridge from Goose to vendored Lexbor Encoding
// ============================================================================
//
// WHY
//   Legacy HTML encodings (Shift_JIS, EUC-JP, GBK/GB18030, Big5, EUC-KR,
//   ISO-2022-JP and the single-byte families) need WHATWG-exact tables.
//   Hand-written tables covered a few labels and got replacement behaviour
//   wrong (#176). Lexbor Encoding is a vetted WHATWG implementation pinned in
//   third_party/lexbor/PIN. Goose cannot call its C API directly with
//   per-codepoint streaming, so this file is the one leaf between them.
//
// WHAT
//   hokka_encoding_lookup()        WHATWG label -> lxb_encoding_t, or -1.
//   hokka_encoding_decode_utf8()   decodes a byte run to UTF-8 in one call.
//   hokka_encoding_encode_bytes()  encodes codepoints to legacy bytes (#243).
//
// WHERE
//   core/encoding.goose ──extern fn (leaf)──▶ this file ──calls──▶ third_party/lexbor
//
// INVARIANTS
//   - Leaf only: never calls a Goose export [M:Y8]. Lexbor never calls back.
//   - No heap allocation. Decoding uses one fixed 256-codepoint scratch array
//     on the stack, so scratch is bounded regardless of input size.
//   - Output never exceeds `cap`. The caller sizes `cap` to 3*n + 4, which
//     bounds every WHATWG decoder: each output codepoint costs at most three
//     UTF-8 bytes per input byte consumed (4-byte codepoints consume >= 2
//     input bytes), and end-of-input emits at most one U+FFFD.
//   - Malformed input becomes U+FFFD via Lexbor's replacement mechanism; it
//     never aborts and never returns an error status for bad bytes.
//   - Encoding: unmappable codepoints become the caller's replacement bytes
//     (the `&#NNNN;` form the URL query serialiser requires); the RAW bytes
//     are written without percent-encoding so the caller can %-escape them.
//
// MONOGRAPH   [M:0.5.2§10d] [M:Y8]
// ============================================================================

#include <stddef.h>
#include <stdint.h>

#include "lexbor/encoding/encoding.h"

#define HOKKA_LXB_SCRATCH 256

// Returns the lxb_encoding_t for a trimmed ASCII label, or -1 if unknown.
// Lookup is ASCII case-insensitive per WHATWG Encoding §4.2.
int32_t hokka_encoding_lookup(const uint8_t *label, int64_t len) {
    if (!label || len <= 0 || len > 64) return -1;
    const lxb_encoding_data_t *data =
        lxb_encoding_data_by_name((const lxb_char_t *)label, (size_t)len);
    if (!data) return -1;
    return (int32_t)lxb_encoding_data_encoding((lxb_encoding_data_t *)data);
}

// Appends one codepoint as UTF-8 at out[*w]. Returns false if it would not fit.
static int emit_utf8(uint8_t *out, int64_t cap, int64_t *w, uint32_t cp) {
    if (cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) cp = 0xFFFD;
    int64_t need = cp < 0x80 ? 1 : cp < 0x800 ? 2 : cp < 0x10000 ? 3 : 4;
    if (*w + need > cap) return 0;
    int64_t k = *w;
    if (need == 1) {
        out[k] = (uint8_t)cp;
    } else if (need == 2) {
        out[k] = (uint8_t)(0xC0 | (cp >> 6));
        out[k + 1] = (uint8_t)(0x80 | (cp & 0x3F));
    } else if (need == 3) {
        out[k] = (uint8_t)(0xE0 | (cp >> 12));
        out[k + 1] = (uint8_t)(0x80 | ((cp >> 6) & 0x3F));
        out[k + 2] = (uint8_t)(0x80 | (cp & 0x3F));
    } else {
        out[k] = (uint8_t)(0xF0 | (cp >> 18));
        out[k + 1] = (uint8_t)(0x80 | ((cp >> 12) & 0x3F));
        out[k + 2] = (uint8_t)(0x80 | ((cp >> 6) & 0x3F));
        out[k + 3] = (uint8_t)(0x80 | (cp & 0x3F));
    }
    *w += need;
    return 1;
}

// Flushes `count` codepoints from the scratch array. Returns false on overflow.
static int flush_cps(const lxb_codepoint_t *cps, size_t count, uint8_t *out,
                     int64_t cap, int64_t *w) {
    for (size_t i = 0; i < count; i++) {
        if (!emit_utf8(out, cap, w, (uint32_t)cps[i])) return 0;
    }
    return 1;
}

// Decodes `n` bytes of encoding `enc` (a value from hokka_encoding_lookup) to
// UTF-8 in `out`. Returns bytes written, or -1 on bad arguments or overflow.
int64_t hokka_encoding_decode_utf8(int32_t enc, const uint8_t *src, int64_t n,
                                   uint8_t *out, int64_t cap) {
    if (!out || !src || n < 0 || cap < 0) return -1;
    const lxb_encoding_data_t *data = lxb_encoding_data((lxb_encoding_t)enc);
    if (!data) return -1;

    static const lxb_codepoint_t replacement = 0xFFFD;
    lxb_codepoint_t cps[HOKKA_LXB_SCRATCH];
    lxb_encoding_decode_t ctx;
    lxb_status_t st;
    const lxb_char_t *p = (const lxb_char_t *)src;
    const lxb_char_t *end = p + n;
    int64_t w = 0;

    lxb_encoding_decode_init(&ctx, data, cps, HOKKA_LXB_SCRATCH);
    if (lxb_encoding_decode_replace_set(&ctx, &replacement, 1) != LXB_STATUS_OK) {
        return -1;
    }

    // Drive the decoder until input is consumed; a full scratch returns
    // SMALL_BUFFER with `p` advanced, so we flush and continue.
    while (p < end) {
        const lxb_char_t *before = p;
        lxb_encoding_decode_buf_set(&ctx, cps, HOKKA_LXB_SCRATCH);
        st = lxb_encoding_data_call_decode((lxb_encoding_data_t *)data, &ctx, &p, end);
        // CONTINUE means "consumed some input, call again"; SMALL_BUFFER means "flush".
        if (st != LXB_STATUS_OK && st != LXB_STATUS_CONTINUE &&
            st != LXB_STATUS_SMALL_BUFFER) {
            return -1;
        }
        size_t used = lxb_encoding_decode_buf_used(&ctx);
        if (!flush_cps(cps, used, out, cap, &w)) return -1;
        if (p == before && used == 0) return -1;  // no progress: decoder bug guard
    }

    // End of input: emit any pending replacement (truncated sequence, or the
    // ISO-2022-JP end-of-stream state).
    lxb_encoding_decode_buf_set(&ctx, cps, HOKKA_LXB_SCRATCH);
    st = lxb_encoding_decode_finish(&ctx);
    if (st != LXB_STATUS_OK) return -1;
    if (!flush_cps(cps, lxb_encoding_decode_buf_used(&ctx), out, cap, &w)) return -1;
    return w;
}

// Encodes `n` codepoints of encoding `enc` to raw bytes in `out` (no percent
// escaping; the URL caller escapes). Unmappable codepoints become `repl`
// (`repl_len` bytes, e.g. "&#10498;"). UTF-8/UTF-16 encodings always succeed:
// their Lexbor encoders emit the codepoints' own bytes, which the caller then
// percent-escapes to the familiar UTF-8 form. Returns bytes written, or -1 on
// bad arguments or `cap` overflow. See WHATWG URL §5.5 / Encoding §4.3.
int64_t hokka_encoding_encode_bytes(int32_t enc, const uint32_t *cps, int64_t n,
                                    const uint8_t *repl, int64_t repl_len,
                                    uint8_t *out, int64_t cap) {
    if (!out || !cps || n < 0 || cap < 0 || repl_len < 0) return -1;
    if (repl_len > 0 && !repl) return -1;
    const lxb_encoding_data_t *data = lxb_encoding_data((lxb_encoding_t)enc);
    if (!data || !data->encode) return -1;

    // One output window per drive: big enough for any single codepoint plus a
    // replacement, and the only scratch besides the caller's output buffer.
    uint8_t window[64];
    lxb_encoding_encode_t ctx;
    lxb_status_t st;
    int64_t w = 0;

    if (lxb_encoding_encode_init(&ctx, data, window, sizeof window) != LXB_STATUS_OK) {
        return -1;
    }
    if (repl_len > 0 &&
        lxb_encoding_encode_replace_set(&ctx, repl, (size_t)repl_len) != LXB_STATUS_OK) {
        return -1;
    }

    const lxb_codepoint_t *p = (const lxb_codepoint_t *)cps;
    const lxb_codepoint_t *end = p + n;
    while (p < end) {
        const lxb_codepoint_t *before = p;
        lxb_encoding_encode_buf_set(&ctx, window, sizeof window);
        st = lxb_encoding_data_call_encode((lxb_encoding_data_t *)data, &ctx, &p, end);
        if (st != LXB_STATUS_OK && st != LXB_STATUS_CONTINUE &&
            st != LXB_STATUS_SMALL_BUFFER) {
            return -1;
        }
        size_t used = lxb_encoding_encode_buf_used(&ctx);
        if (used > 0) {
            if (w + (int64_t)used > cap) return -1;
            for (size_t i = 0; i < used; i++) out[w++] = window[i];
        }
        // No input consumed means the encoder is stuck (it wants a replacement
        // this call did not provide, or needs a bigger window): fail, never spin.
        if (p == before) return -1;
    }

    // End of stream: flushes ISO-2022-JP escape state (ASCII reset) once.
    lxb_encoding_encode_buf_set(&ctx, window, sizeof window);
    st = lxb_encoding_encode_finish(&ctx);
    if (st != LXB_STATUS_OK) return -1;
    size_t used = lxb_encoding_encode_buf_used(&ctx);
    if (used > 0) {
        if (w + (int64_t)used > cap) return -1;
        for (size_t i = 0; i < used; i++) out[w++] = window[i];
    }
    return w;
}
