// ============================================================================
// tools/font_fuzz_shim.c — Leaf C fuzzing shim for Hokka's shaper boundary
// ============================================================================
//
// WHY
//   Bridges tools/font_fuzz_target.goose to Hokka's actual font decoder and
//   text shaper in core/shaper.c (CoreText/DirectWrite on macOS/Windows,
//   HarfBuzz+FreeType on Linux) without replacing core/shaper.c.
//
// WHAT
//   Provides hokka_fuzz_font_bytes (decodes hostile SFNT/WOFF bytes via the
//   platform backend) and hokka_fuzz_paint_text (exercises hokka_paint_text_rgb).
//
// WHERE
//   tools/font_fuzz_target.goose ──extern fn (leaf)──▶ tools/font_fuzz_shim.c
//                                                         │ calls core/shaper.c
//
// INVARIANTS
//   - Strictly leaf C functions; never re-enter Goose [M:Y8].
//   - All temporary FreeType/HarfBuzz handles are released before return.
//
// MONOGRAPH   [M:Y8] [M:0.5.2§10b]
// ============================================================================

#include "../src/engine/text/shaper.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#ifdef HOKKA_USE_HARFBUZZ
#include <ft2build.h>
#include FT_FREETYPE_H
#include <hb.h>
#include <hb-ft.h>

static FT_Library g_fuzz_ft = NULL;
static int g_fuzz_ft_init = 0;

// Lazily initializes a FreeType library handle for hostile font byte fuzzing.
static FT_Library fuzz_get_ft(void) {
    if (!g_fuzz_ft_init) {
        g_fuzz_ft_init = 1;
        if (FT_Init_FreeType(&g_fuzz_ft) != 0) {
            g_fuzz_ft = NULL;
        }
    }
    return g_fuzz_ft;
}
#endif

// Feeds hostile font container bytes through Hokka's platform font decoder and shaper.
void hokka_fuzz_font_bytes(const uint8_t *data, int64_t len) {
    if (!data || len <= 0) return;

#if defined(__APPLE__) || defined(_WIN32)
    static const char kFamily[] = "HokkaFuzzFont";
    if (hokka_register_font_data(data, (size_t)len, kFamily)) {
        static const char kSample[] = "Ab\xD8\xB3" "1 (x)\xE6\x97\xA5\xF0\x9F\x98\x80";
        (void)hokka_measure_text_px(
            (const uint8_t *)kSample, (int64_t)(sizeof(kSample) - 1),
            16.0f, 400, 0, 0,
            (const uint8_t *)kFamily, (int64_t)(sizeof(kFamily) - 1)
        );
    }
#elif defined(HOKKA_USE_HARFBUZZ)
    FT_Library ft = fuzz_get_ft();
    if (!ft) return;

    FT_Face face = NULL;
    if (FT_New_Memory_Face(ft, (const FT_Byte *)data, (FT_Long)len, 0, &face) != 0 || !face) {
        return;
    }
    FT_Set_Char_Size(face, 0, (FT_F26Dot6)(16.0f * 64.0f), 72, 72);

    hb_font_t *hb_font = hb_ft_font_create_referenced(face);
    hb_buffer_t *hb_buf = hb_buffer_create();
    if (hb_font && hb_buf) {
        static const char kSample[] = "Ab\xD8\xB3" "1 (x)\xE6\x97\xA5\xF0\x9F\x98\x80";
        hb_buffer_add_utf8(hb_buf, kSample, (int)(sizeof(kSample) - 1), 0, (int)(sizeof(kSample) - 1));
        hb_buffer_guess_segment_properties(hb_buf);
        hb_shape(hb_font, hb_buf, NULL, 0);

        unsigned int count = 0;
        hb_glyph_info_t *info = hb_buffer_get_glyph_infos(hb_buf, &count);
        unsigned int lim = count < 8 ? count : 8;
        for (unsigned int i = 0; i < lim; i++) {
            (void)FT_Load_Glyph(face, info[i].codepoint, FT_LOAD_RENDER);
        }
    }
    if (hb_buf) hb_buffer_destroy(hb_buf);
    if (hb_font) hb_font_destroy(hb_font);
    FT_Done_Face(face);
#else
    (void)data;
    (void)len;
#endif
}

// Exercises hokka_paint_text_rgb from core/shaper.c on a fixed 64x32 RGB scratch buffer.
void hokka_fuzz_paint_text(const uint8_t *utf8, int64_t len, float font_size,
                           uint32_t font_weight, uint8_t is_mono, uint8_t is_italic,
                           const uint8_t *font_family, int64_t ff_len) {
    static uint8_t s_rgb[64 * 32 * 3];
    if (!utf8 || len <= 0) return;
    hokka_paint_text_rgb(
        s_rgb, 64, 32, 0, 0, 0, 0, 64, 32, 0xFF000000u,
        utf8, len, font_size, font_weight, is_mono, is_italic,
        font_family, ff_len
    );
}
