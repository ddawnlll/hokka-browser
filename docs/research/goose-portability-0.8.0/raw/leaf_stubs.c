/* Minimal deterministic leaf stubs for the Hokka core cross-target probe.
 * The real leaves are C (Lexbor encoding, HarfBuzz/CoreText shaper, SVG, l10n
 * catalogs); for the Goose portability gate we keep the Hokka Goose core
 * (HTML parser, DOM, CSS, layout, IRs, ledger) identical on every target and
 * replace only these leaf C calls with portable, behaviour-stable stubs.
 * Scratch investigation code; not part of the Hokka repository. */
#include <stdint.h>
#include <stddef.h>
#include "hokka_core.h"

/* UTF-8 label lookup, matching the WHATWG label the fixture uses. */
int32_t hokka_encoding_lookup(const uint8_t *label, int64_t len) {
    static const char *names[] = { "utf-8", "utf8", "us-ascii", "ascii" };
    for (int k = 0; k < 4; k++) {
        const char *s = names[k];
        int64_t i = 0;
        while (s[i] && i < len) {
            uint8_t a = label[i], b = (uint8_t)s[i];
            if (a >= 'A' && a <= 'Z') a = (uint8_t)(a + 32);
            if (a != b) break;
            i++;
        }
        if (i == len && s[i] == 0) return 0x1b; /* ENC_UTF8 */
    }
    return -1;
}

/* UTF-8 passthrough decode into out (cap bounded). */
int64_t hokka_encoding_decode_utf8(int32_t enc, const uint8_t *src, int64_t n,
                                   uint8_t *out, int64_t cap) {
    (void)enc;
    if (!src || !out || n < 0 || cap < 0) return -1;
    int64_t w = n < cap ? n : cap;
    for (int64_t i = 0; i < w; i++) out[i] = src[i];
    return w;
}

void hokka_svg_begin(uint32_t w, uint32_t h) { (void)w; (void)h; }
uint32_t hokka_svg_finish(void) { return 0; }
void hokka_svg_path(uint8_t *d, int64_t len, float x, float y, float sx, float sy,
                    uint32_t color, uint8_t fill) {
    (void)d; (void)len; (void)x; (void)y; (void)sx; (void)sy; (void)color; (void)fill;
}
void hokka_svg_stroke(uint8_t *d, int64_t len, float x, float y, float sx, float sy,
                      uint32_t color, float width, uint8_t cap) {
    (void)d; (void)len; (void)x; (void)y; (void)sx; (void)sy; (void)color; (void)width; (void)cap;
}

int64_t hokka_l10n_copy(int32_t id, uint8_t *out, int64_t cap) {
    (void)id; (void)out; (void)cap;
    return 0;
}
int32_t hokka_l10n_current_locale_i32(void) { return 0; }
int32_t hokka_l10n_set_locale_bytes(const uint8_t *tag, int64_t len) {
    (void)tag; (void)len;
    return 0;
}
