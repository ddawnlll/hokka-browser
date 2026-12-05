// ============================================================================
// core/shaper.c — Leaf text shaping & glyph advance measurement
// ============================================================================
//
// WHY
//   Replaces approximate character-width estimates with real font metrics and
//   glyph shaping: HarfBuzz + FreeType on Linux, CoreText on macOS [M:0.5.2§10b].
//
// WHAT
//   Exports a single pure leaf C function `hokka_measure_text_px` called from
//   core/layout.goose via `extern fn`. Never calls back into Goose [M:Y8].
//
// WHERE
//   core/layout.goose ──extern fn (leaf)──▶ core/shaper.c (this file)
//                                             ├── Linux: HarfBuzz + FreeType
//                                             └── macOS: CoreText
//
// INVARIANTS
//   - Strictly a leaf function: pure computation, zero re-entry into Goose [M:Y8].
//   - Thread-local/main-thread font caches initialized once lazily.
//   - Falls back deterministically only if no system font file is present.
//
// MONOGRAPH   [M:Y8] [M:Y4] [M:0.5.2§10b] [M:M1c]
// ============================================================================

#include <stdint.h>
#include <stddef.h>
#include <string.h>

#ifdef __APPLE__
#include <CoreFoundation/CoreFoundation.h>
#include <CoreText/CoreText.h>

// Measures UTF-8 text advance width in logical pixels using CoreText on macOS.
float hokka_measure_text_px(const uint8_t *utf8, int64_t len, float font_size,
                            uint32_t font_weight, uint8_t is_mono) {
    if (!utf8 || len <= 0) return 0.0f;
    if (font_size <= 0.0f) font_size = 16.0f;

    CFStringRef str = CFStringCreateWithBytes(
        kCFAllocatorDefault, utf8, (CFIndex)len, kCFStringEncodingUTF8, false);
    if (!str) return (float)len * font_size * 0.54f;

    CTFontUIFontType uiType = is_mono
        ? kCTFontUIFontUserFixedPitch
        : (font_weight >= 600 ? kCTFontUIFontEmphasizedSystem : kCTFontUIFontSystem);
    CTFontRef font = CTFontCreateUIFontForLanguage(uiType, (CGFloat)font_size, NULL);
    if (!font) {
        CFRelease(str);
        return (float)len * font_size * 0.54f;
    }

    const void *keys[1] = { kCTFontAttributeName };
    const void *vals[1] = { font };
    CFDictionaryRef attrs = CFDictionaryCreate(
        kCFAllocatorDefault, keys, vals, 1,
        &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CFAttributedStringRef astr = CFAttributedStringCreate(kCFAllocatorDefault, str, attrs);
    CTLineRef line = CTLineCreateWithAttributedString(astr);
    double w = CTLineGetTypographicBounds(line, NULL, NULL, NULL);

    CFRelease(line);
    CFRelease(astr);
    CFRelease(attrs);
    CFRelease(font);
    CFRelease(str);
    return (float)w;
}

#elif defined(HOKKA_USE_HARFBUZZ)
#include <ft2build.h>
#include FT_FREETYPE_H
#include <hb.h>
#include <hb-ft.h>

static FT_Library g_ft = NULL;
static FT_Face    g_face_regular = NULL;
static FT_Face    g_face_bold = NULL;
static FT_Face    g_face_mono = NULL;
static hb_buffer_t *g_hb_buf = NULL;
static int        g_ft_init_done = 0;

static FT_Face load_first_face(const char *const *paths) {
    for (int i = 0; paths[i]; i++) {
        FT_Face face = NULL;
        if (FT_New_Face(g_ft, paths[i], 0, &face) == 0) return face;
    }
    return NULL;
}

static void init_harfbuzz_once(void) {
    if (g_ft_init_done) return;
    g_ft_init_done = 1;
    if (FT_Init_FreeType(&g_ft) != 0) return;

    static const char *const kRegular[] = {
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf",
        "/usr/share/fonts/truetype/freefont/FreeSans.ttf",
        NULL
    };
    static const char *const kBold[] = {
        "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
        "/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        NULL
    };
    static const char *const kMono[] = {
        "/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf",
        "/usr/share/fonts/truetype/liberation/LiberationMono-Regular.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        NULL
    };

    g_face_regular = load_first_face(kRegular);
    g_face_bold    = load_first_face(kBold);
    g_face_mono    = load_first_face(kMono);
    g_hb_buf       = hb_buffer_create();
}

// Measures UTF-8 text advance width in pixels using HarfBuzz + FreeType on Linux [M:0.5.2§10b].
float hokka_measure_text_px(const uint8_t *utf8, int64_t len, float font_size,
                            uint32_t font_weight, uint8_t is_mono) {
    if (!utf8 || len <= 0) return 0.0f;
    if (font_size <= 0.0f) font_size = 16.0f;

    init_harfbuzz_once();
    FT_Face face = is_mono ? g_face_mono : (font_weight >= 600 ? g_face_bold : g_face_regular);
    if (!face || !g_hb_buf) {
        // Fallback only if no TrueType font exists in the environment.
        float cw = is_mono ? font_size * 0.60f : font_size * 0.53f;
        float cnt = 0.0f;
        for (int64_t i = 0; i < len; i++) {
            if ((utf8[i] & 0xC0) != 0x80) cnt += 1.0f;
        }
        return cnt * cw;
    }

    FT_Set_Char_Size(face, 0, (FT_F26Dot6)(font_size * 64.0f), 72, 72);
    hb_font_t *hb_font = hb_ft_font_create_referenced(face);
    hb_buffer_reset(g_hb_buf);
    hb_buffer_add_utf8(g_hb_buf, (const char *)utf8, (int)len, 0, (int)len);
    hb_buffer_guess_segment_properties(g_hb_buf);
    hb_shape(hb_font, g_hb_buf, NULL, 0);

    unsigned int count = 0;
    hb_glyph_position_t *pos = hb_buffer_get_glyph_positions(g_hb_buf, &count);
    int64_t total_26_6 = 0;
    for (unsigned int i = 0; i < count; i++) {
        total_26_6 += pos[i].x_advance;
    }
    hb_font_destroy(hb_font);
    return (float)total_26_6 / 64.0f;
}

#else

float hokka_measure_text_px(const uint8_t *utf8, int64_t len, float font_size,
                            uint32_t font_weight, uint8_t is_mono) {
    (void)font_weight;
    if (!utf8 || len <= 0) return 0.0f;
    float cw = is_mono ? font_size * 0.60f : font_size * 0.53f;
    float cnt = 0.0f;
    for (int64_t i = 0; i < len; i++) {
        if ((utf8[i] & 0xC0) != 0x80) cnt += 1.0f;
    }
    return cnt * cw;
}

#endif
