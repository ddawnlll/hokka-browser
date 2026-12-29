// ============================================================================
// src/engine/text/shaper.c — Leaf text shaping, font-family resolution & @font-face
// ============================================================================
//
// WHY
//   Replaces approximate character-width estimates and hardcoded system fonts
//   with real CSS font-family resolution, @font-face registration, and glyph
//   shaping: CoreText on macOS, HarfBuzz + FreeType on Linux [M:0.5.2§10b].
//
// WHAT
//   - Leaf C function `hokka_measure_text_px` called from core/layout.goose.
//   - Shared macOS CoreText resolver `hokka_resolve_ctfont` used by both
//     measurement (this file) and drawing (macos/wgpu_renderer.m).
//   - `@font-face` registration (`hokka_register_font_data`) supporting TTF,
//     OTF, WOFF (zlib-decompressed to SFNT), and WOFF2 via CoreText.
//   - On _WIN32 this file compiles to nothing; windows/shaper_win.cpp (DirectWrite)
//     provides every symbol instead.
//
// WHERE
//   core/layout.goose ──extern fn (leaf)──▶ core/shaper.c (this file)
//   macos/wgpu_renderer.m ──calls──▶ hokka_resolve_ctfont()
//   macos/main.m          ──calls──▶ hokka_register_font_data()
//
// INVARIANTS
//   - Strictly leaf functions: pure computation, zero re-entry into Goose [M:Y8].
//   - Measurement and rendering always resolve through hokka_resolve_ctfont.
//   - Falls back deterministically only if no matching font is installed.
//
// MONOGRAPH   [M:Y8] [M:Y4] [M:0.5.2§10b] [M:M1c]
// ============================================================================

#include "shaper.h"

// Windows gets all symbols from windows/shaper_win.cpp; nothing here compiles
// under MSVC (no POSIX headers, no duplicate symbols).
#ifndef _WIN32

#include <ctype.h>
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#ifdef __APPLE__
#include <CoreFoundation/CoreFoundation.h>
#include <CoreGraphics/CoreGraphics.h>
#include <CoreText/CoreText.h>
#include <zlib.h>

#define MAX_WEB_FONTS 64
#define FONT_CACHE_SZ 64

typedef struct {
    char      css_family[128];
    CGFontRef cg_font;
    int       weight_hint; // 400 or 700 based on traits/name
    int       is_italic;
} WebFontEntry;

typedef struct {
    uint64_t  gen;
    char      family[128];
    float     size;
    uint32_t  weight;
    uint8_t   italic;
    uint8_t   mono;
    CTFontRef font;
} FontCacheEntry;

static WebFontEntry   g_web_fonts[MAX_WEB_FONTS];
static int            g_web_font_count = 0;
static uint64_t       g_font_gen = 1;
static FontCacheEntry g_font_cache[FONT_CACHE_SZ];
static int            g_font_cache_next = 0;

static uint16_t rd_be16(const uint8_t *p) { return (uint16_t)((p[0] << 8) | p[1]); }
static uint32_t rd_be32(const uint8_t *p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}
static void wr_be16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v; }
static void wr_be32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);  p[3] = (uint8_t)v;
}

// Decompresses a WOFF 1.0 buffer ('wOFF') into a newly allocated SFNT (TTF/OTF) buffer.
static uint8_t *unpack_woff1(const uint8_t *data, size_t len, size_t *out_len) {
    if (len < 44 || memcmp(data, "wOFF", 4) != 0) return NULL;
    uint32_t flavor = rd_be32(data + 4);
    uint16_t num_tables = rd_be16(data + 12);
    uint32_t total_sfnt = rd_be32(data + 16);
    if (num_tables == 0 || total_sfnt < 12 || total_sfnt > 32u * 1024u * 1024u) return NULL;
    if (44u + (size_t)num_tables * 20u > len) return NULL;

    uint8_t *sfnt = (uint8_t *)calloc(1, total_sfnt);
    if (!sfnt) return NULL;

    uint16_t sr = 1, es = 0;
    while ((sr << 1) <= num_tables) { sr <<= 1; es++; }
    sr <<= 4;
    uint16_t rs = (uint16_t)(num_tables * 16 - sr);

    wr_be32(sfnt + 0, flavor);
    wr_be16(sfnt + 4, num_tables);
    wr_be16(sfnt + 6, sr);
    wr_be16(sfnt + 8, es);
    wr_be16(sfnt + 10, rs);

    size_t out_off = 12u + (size_t)num_tables * 16u;
    for (uint16_t i = 0; i < num_tables; i++) {
        const uint8_t *te = data + 44u + (size_t)i * 20u;
        uint32_t tag      = rd_be32(te + 0);
        uint32_t offset   = rd_be32(te + 4);
        uint32_t comp_len = rd_be32(te + 8);
        uint32_t orig_len = rd_be32(te + 12);
        uint32_t checksum = rd_be32(te + 16);

        if ((size_t)offset + comp_len > len || out_off + orig_len > total_sfnt) {
            free(sfnt);
            return NULL;
        }
        if (comp_len < orig_len) {
            uLongf dst_len = (uLongf)orig_len;
            if (uncompress(sfnt + out_off, &dst_len, data + offset, (uLong)comp_len) != Z_OK) {
                free(sfnt);
                return NULL;
            }
        } else {
            memcpy(sfnt + out_off, data + offset, orig_len);
        }

        uint8_t *dir = sfnt + 12u + (size_t)i * 16u;
        wr_be32(dir + 0, tag);
        wr_be32(dir + 4, checksum);
        wr_be32(dir + 8, (uint32_t)out_off);
        wr_be32(dir + 12, orig_len);
        out_off = (out_off + orig_len + 3u) & ~3u;
    }
    *out_len = total_sfnt;
    return sfnt;
}

static void release_malloc_buf(void *info, const void *data, size_t size) {
    (void)info; (void)size;
    free((void *)data);
}

// Registers @font-face font bytes (TTF, OTF, WOFF, WOFF2) via CTFontManagerRegisterGraphicsFont.
int hokka_register_font_data(const uint8_t *data, size_t len, const char *css_family) {
    if (!data || len < 12 || !css_family || !css_family[0]) return 0;

    CGFontRef cgFont = NULL;
    // 1. WOFF 1.0 -> unpack to SFNT first.
    if (memcmp(data, "wOFF", 4) == 0) {
        size_t sfnt_len = 0;
        uint8_t *sfnt = unpack_woff1(data, len, &sfnt_len);
        if (sfnt) {
            CGDataProviderRef prov = CGDataProviderCreateWithData(NULL, sfnt, sfnt_len, release_malloc_buf);
            if (prov) {
                cgFont = CGFontCreateWithDataProvider(prov);
                CGDataProviderRelease(prov);
            } else {
                free(sfnt);
            }
        }
    } else if (memcmp(data, "wOF2", 4) == 0) {
        // 2. WOFF 2.0 -> use CoreText native descriptor decoding on macOS 11+.
        CFDataRef cfData = CFDataCreate(kCFAllocatorDefault, data, (CFIndex)len);
        if (cfData) {
            CFArrayRef descs = CTFontManagerCreateFontDescriptorsFromData(cfData);
            if (descs && CFArrayGetCount(descs) > 0) {
                CTFontDescriptorRef desc = (CTFontDescriptorRef)CFArrayGetValueAtIndex(descs, 0);
                CTFontRef ct = CTFontCreateWithFontDescriptor(desc, 16.0, NULL);
                if (ct) {
                    cgFont = CTFontCopyGraphicsFont(ct, NULL);
                    CFRelease(ct);
                }
            }
            if (descs) CFRelease(descs);
            CFRelease(cfData);
        }
    } else {
        // 3. Raw TTF / OTF (SFNT).
        uint8_t *copy = (uint8_t *)malloc(len);
        if (copy) {
            memcpy(copy, data, len);
            CGDataProviderRef prov = CGDataProviderCreateWithData(NULL, copy, len, release_malloc_buf);
            if (prov) {
                cgFont = CGFontCreateWithDataProvider(prov);
                CGDataProviderRelease(prov);
            } else {
                free(copy);
            }
        }
    }

    if (!cgFont) return 0;

    CFErrorRef err = NULL;
    // Register with CoreText process-wide (already-registered returns false with kCTFontManagerErrorAlreadyRegistered, which is fine).
    CTFontManagerRegisterGraphicsFont(cgFont, &err);
    if (err) CFRelease(err);

    // Inspect font traits to distinguish bold / italic faces registered under the same family.
    int weight_hint = 400;
    int is_italic = 0;
    CTFontRef probe = CTFontCreateWithGraphicsFont(cgFont, 16.0, NULL, NULL);
    if (probe) {
        CTFontSymbolicTraits traits = CTFontGetSymbolicTraits(probe);
        if (traits & kCTFontTraitBold) weight_hint = 700;
        if (traits & kCTFontTraitItalic) is_italic = 1;
        CFRelease(probe);
    }

    if (g_web_font_count < MAX_WEB_FONTS) {
        WebFontEntry *e = &g_web_fonts[g_web_font_count++];
        snprintf(e->css_family, sizeof(e->css_family), "%s", css_family);
        e->cg_font = cgFont; // transfer +1 ownership
        e->weight_hint = weight_hint;
        e->is_italic = is_italic;
    } else {
        CGFontRelease(cgFont);
    }
    g_font_gen++;
    return 1;
}

// Applies bold/italic traits to `base` if requested, returning a retained CTFontRef.
static CTFontRef apply_traits(CTFontRef base, uint32_t font_weight, uint8_t is_italic) {
    CTFontSymbolicTraits want = 0;
    if (font_weight >= 600) want |= kCTFontTraitBold;
    if (is_italic) want |= kCTFontTraitItalic;
    if (want == 0) return base;
    CTFontRef mod = CTFontCreateCopyWithSymbolicTraits(base, 0.0, NULL, want, want);
    if (mod) {
        CFRelease(base);
        return mod;
    }
    return base;
}

// Resolves a single trimmed, unquoted CSS family token, or returns NULL if unavailable.
static CTFontRef resolve_single_family(const char *fam, float font_size,
                                       uint32_t font_weight, uint8_t is_italic) {
    if (!fam || !fam[0]) return NULL;

    // 1. Check registered @font-face entries first (best match for weight & italic).
    int best_idx = -1;
    int best_score = 10000;
    for (int i = 0; i < g_web_font_count; i++) {
        if (strcasecmp(g_web_fonts[i].css_family, fam) == 0) {
            int dw = abs(g_web_fonts[i].weight_hint - (int)font_weight);
            int di = (g_web_fonts[i].is_italic != (is_italic ? 1 : 0)) ? 500 : 0;
            int score = dw + di;
            if (score < best_score) {
                best_score = score;
                best_idx = i;
            }
        }
    }
    if (best_idx >= 0) {
        CTFontRef f = CTFontCreateWithGraphicsFont(g_web_fonts[best_idx].cg_font, (CGFloat)font_size, NULL, NULL);
        if (f) return f;
    }

    // 2. CSS generic families.
    if (strcasecmp(fam, "system-ui") == 0 || strcasecmp(fam, "-apple-system") == 0 ||
        strcasecmp(fam, "BlinkMacSystemFont") == 0 || strcasecmp(fam, "sans-serif") == 0) {
        CTFontUIFontType t = (font_weight >= 600) ? kCTFontUIFontEmphasizedSystem : kCTFontUIFontSystem;
        CTFontRef f = CTFontCreateUIFontForLanguage(t, (CGFloat)font_size, NULL);
        if (f && is_italic) f = apply_traits(f, 400, 1);
        return f;
    }
    if (strcasecmp(fam, "monospace") == 0 || strcasecmp(fam, "ui-monospace") == 0) {
        CTFontRef f = CTFontCreateUIFontForLanguage(kCTFontUIFontUserFixedPitch, (CGFloat)font_size, NULL);
        if (f) f = apply_traits(f, font_weight, is_italic);
        return f;
    }
    if (strcasecmp(fam, "serif") == 0 || strcasecmp(fam, "ui-serif") == 0) {
        fam = "Times";
    } else if (strcasecmp(fam, "cursive") == 0) {
        fam = "Snell Roundhand";
    } else if (strcasecmp(fam, "fantasy") == 0) {
        fam = "Papyrus";
    }

    // 3. Installed system / user font via CoreText descriptor; verify exact family match.
    CFStringRef cfName = CFStringCreateWithCString(kCFAllocatorDefault, fam, kCFStringEncodingUTF8);
    if (!cfName) return NULL;
    const void *keys[1] = { kCTFontFamilyNameAttribute };
    const void *vals[1] = { cfName };
    CFDictionaryRef attrs = CFDictionaryCreate(
        kCFAllocatorDefault, keys, vals, 1,
        &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CTFontDescriptorRef desc = CTFontDescriptorCreateWithAttributes(attrs);
    CTFontRef cand = CTFontCreateWithFontDescriptor(desc, (CGFloat)font_size, NULL);
    CFRelease(desc);
    CFRelease(attrs);

    int matched = 0;
    if (cand) {
        CFStringRef actual = CTFontCopyFamilyName(cand);
        if (actual) {
            if (CFStringCompare(actual, cfName, kCFCompareCaseInsensitive) == kCFCompareEqualTo) {
                matched = 1;
            }
            CFRelease(actual);
        }
    }
    CFRelease(cfName);

    if (matched && cand) {
        return apply_traits(cand, font_weight, is_italic);
    }
    if (cand) CFRelease(cand);
    return NULL;
}

// Resolves a CSS font-family list to a retained CTFontRef (+1, caller releases).
CTFontRef hokka_resolve_ctfont(const uint8_t *family_list, int64_t ff_len,
                               float font_size, uint32_t font_weight,
                               uint8_t is_italic, uint8_t is_mono) {
    if (font_size <= 0.0f) font_size = 16.0f;
    char key[128];
    size_t klen = (family_list && ff_len > 0) ? (size_t)ff_len : 0;
    if (klen >= sizeof(key)) klen = sizeof(key) - 1;
    if (klen > 0) memcpy(key, family_list, klen);
    key[klen] = '\0';

    // Check small cache first so layout and rendering share the exact same CTFontRef.
    for (int i = 0; i < FONT_CACHE_SZ; i++) {
        FontCacheEntry *c = &g_font_cache[i];
        if (c->font && c->gen == g_font_gen && c->size == font_size &&
            c->weight == font_weight && c->italic == is_italic && c->mono == is_mono &&
            strcmp(c->family, key) == 0) {
            CFRetain(c->font);
            return c->font;
        }
    }

    CTFontRef resolved = NULL;
    if (klen > 0) {
        // Walk comma-separated CSS font-family list.
        const char *p = key;
        while (*p && !resolved) {
            const char *comma = strchr(p, ',');
            const char *end = comma ? comma : (p + strlen(p));
            while (p < end && isspace((unsigned char)*p)) p++;
            while (end > p && isspace((unsigned char)end[-1])) end--;
            if (end - p >= 2 && ((p[0] == '"' && end[-1] == '"') || (p[0] == '\'' && end[-1] == '\''))) {
                p++;
                end--;
            }
            if (end > p) {
                char tok[128];
                size_t tlen = (size_t)(end - p);
                if (tlen >= sizeof(tok)) tlen = sizeof(tok) - 1;
                memcpy(tok, p, tlen);
                tok[tlen] = '\0';
                resolved = resolve_single_family(tok, font_size, font_weight, is_italic);
            }
            p = comma ? (comma + 1) : end;
        }
    }

    if (!resolved) {
        if (is_mono) {
            resolved = CTFontCreateUIFontForLanguage(kCTFontUIFontUserFixedPitch, (CGFloat)font_size, NULL);
            if (resolved) resolved = apply_traits(resolved, font_weight, is_italic);
        } else {
            // WHATWG/CSS default generic font family is serif (Times on macOS).
            resolved = resolve_single_family("Times", font_size, font_weight, is_italic);
            if (!resolved) {
                CTFontUIFontType uiType = (font_weight >= 600)
                    ? kCTFontUIFontEmphasizedSystem : kCTFontUIFontSystem;
                resolved = CTFontCreateUIFontForLanguage(uiType, (CGFloat)font_size, NULL);
                if (resolved && is_italic) resolved = apply_traits(resolved, 400, 1);
            }
        }
    }

    if (resolved) {
        FontCacheEntry *slot = &g_font_cache[g_font_cache_next];
        g_font_cache_next = (g_font_cache_next + 1) % FONT_CACHE_SZ;
        if (slot->font) CFRelease(slot->font);
        slot->gen = g_font_gen;
        memcpy(slot->family, key, klen + 1);
        slot->size = font_size;
        slot->weight = font_weight;
        slot->italic = is_italic;
        slot->mono = is_mono;
        slot->font = resolved;
        CFRetain(slot->font); // cache holds +1, caller gets +1
    }
    return resolved;
}

// Measures UTF-8 text advance width in logical pixels using CoreText on macOS.
float hokka_measure_text_px(const uint8_t *utf8, int64_t len, float font_size,
                            uint32_t font_weight, uint8_t is_mono, uint8_t is_italic,
                            const uint8_t *font_family, int64_t ff_len) {
    if (!utf8 || len <= 0) return 0.0f;
    if (font_size <= 0.0f) font_size = 16.0f;

    CFStringRef str = CFStringCreateWithBytes(
        kCFAllocatorDefault, utf8, (CFIndex)len, kCFStringEncodingUTF8, false);
    if (!str) {
        fprintf(stderr, "fatal: CoreText failed to decode UTF-8 text\n");
        abort();
    }

    CTFontRef font = hokka_resolve_ctfont(font_family, ff_len, font_size, font_weight, is_italic, is_mono);
    if (!font) {
        font = CTFontCreateUIFontForLanguage(kCTFontUIFontSystem, font_size, NULL);
    }
    if (!font) {
        CFRelease(str);
        fprintf(stderr, "fatal: CoreText failed to resolve any system font\n");
        abort();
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
static FT_Face    g_face_italic = NULL;
static FT_Face    g_face_serif = NULL;
static FT_Face    g_face_serif_bold = NULL;
static FT_Face    g_face_serif_italic = NULL;
static FT_Face    g_face_mono = NULL;
static FT_Face    g_face_mono_bold = NULL;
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
    static const char *const kItalic[] = {
        "/usr/share/fonts/truetype/dejavu/DejaVuSans-Oblique.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        NULL
    };
    static const char *const kSerif[] = {
        "/usr/share/fonts/truetype/dejavu/DejaVuSerif.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        NULL
    };
    static const char *const kSerifBold[] = {
        "/usr/share/fonts/truetype/dejavu/DejaVuSerif-Bold.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSerif.ttf",
        NULL
    };
    static const char *const kSerifItalic[] = {
        "/usr/share/fonts/truetype/dejavu/DejaVuSerif-Italic.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSerif.ttf",
        NULL
    };
    static const char *const kMono[] = {
        "/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf",
        "/usr/share/fonts/truetype/liberation/LiberationMono-Regular.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        NULL
    };
    static const char *const kMonoBold[] = {
        "/usr/share/fonts/truetype/dejavu/DejaVuSansMono-Bold.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf",
        NULL
    };

    g_face_regular      = load_first_face(kRegular);
    g_face_bold         = load_first_face(kBold);
    g_face_italic       = load_first_face(kItalic);
    g_face_serif        = load_first_face(kSerif);
    g_face_serif_bold   = load_first_face(kSerifBold);
    g_face_serif_italic = load_first_face(kSerifItalic);
    g_face_mono         = load_first_face(kMono);
    g_face_mono_bold    = load_first_face(kMonoBold);
    g_hb_buf            = hb_buffer_create();
}

// Resolves CSS font-family list + weight/italic/mono to a FreeType face (#48).
static FT_Face resolve_linux_ft_face(const uint8_t *font_family, int64_t ff_len,
                                       uint32_t font_weight, uint8_t is_mono, uint8_t is_italic) {
    init_harfbuzz_once();
    int want_serif = 0;
    int want_mono = is_mono ? 1 : 0;
    if (font_family && ff_len > 0 && !want_mono) {
        for (int64_t i = 0; i < ff_len; i++) {
            if (i + 9 <= ff_len && strncasecmp((const char *)font_family + i, "monospace", 9) == 0) {
                want_mono = 1; break;
            }
            if (i + 4 <= ff_len && strncasecmp((const char *)font_family + i, "mono", 4) == 0) {
                want_mono = 1; break;
            }
            if (i + 10 <= ff_len && strncasecmp((const char *)font_family + i, "sans-serif", 10) == 0) {
                want_serif = 0; break;
            }
            if (i + 5 <= ff_len && (strncasecmp((const char *)font_family + i, "serif", 5) == 0 ||
                strncasecmp((const char *)font_family + i, "times", 5) == 0 ||
                strncasecmp((const char *)font_family + i, "georgia", 7) == 0)) {
                want_serif = 1; break;
            }
        }
    }
    if (want_mono) {
        return (font_weight >= 600 && g_face_mono_bold) ? g_face_mono_bold : g_face_mono;
    }
    if (want_serif) {
        if (font_weight >= 600 && g_face_serif_bold) return g_face_serif_bold;
        if (is_italic && g_face_serif_italic) return g_face_serif_italic;
        return g_face_serif;
    }
    if (font_weight >= 600 && g_face_bold) return g_face_bold;
    if (is_italic && g_face_italic) return g_face_italic;
    return g_face_regular;
}

// Measures UTF-8 text advance width in pixels using HarfBuzz + FreeType on Linux [M:0.5.2§10b].
float hokka_measure_text_px(const uint8_t *utf8, int64_t len, float font_size,
                            uint32_t font_weight, uint8_t is_mono, uint8_t is_italic,
                            const uint8_t *font_family, int64_t ff_len) {
    if (!utf8 || len <= 0) return 0.0f;
    if (font_size <= 0.0f) font_size = 16.0f;

    FT_Face face = resolve_linux_ft_face(font_family, ff_len, font_weight, is_mono, is_italic);
    if (!face || !g_hb_buf) {
        fprintf(stderr, "fatal: HarfBuzz/FreeType font backend failed to initialize (#46)\n");
        abort();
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

// Shapes and paints UTF-8 text into `rgb` using the exact same FreeType + HarfBuzz pipeline (#47, #52).
void hokka_paint_text_rgb(uint8_t *rgb, int W, int H, int x, int y,
                          int clip_x, int clip_y, int clip_w, int clip_h,
                          uint32_t argb_color, const uint8_t *utf8, int64_t len,
                          float font_size, uint32_t font_weight, uint8_t is_mono,
                          uint8_t is_italic, const uint8_t *font_family, int64_t ff_len) {
    if (!rgb || !utf8 || len <= 0) return;
    if (font_size <= 0.0f) font_size = 16.0f;
    FT_Face face = resolve_linux_ft_face(font_family, ff_len, font_weight, is_mono, is_italic);
    if (!face || !g_hb_buf) return;

    FT_Set_Char_Size(face, 0, (FT_F26Dot6)(font_size * 64.0f), 72, 72);
    hb_font_t *hb_font = hb_ft_font_create_referenced(face);
    hb_buffer_reset(g_hb_buf);
    hb_buffer_add_utf8(g_hb_buf, (const char *)utf8, (int)len, 0, (int)len);
    hb_buffer_guess_segment_properties(g_hb_buf);
    hb_shape(hb_font, g_hb_buf, NULL, 0);

    unsigned int count = 0;
    hb_glyph_info_t *info = hb_buffer_get_glyph_infos(g_hb_buf, &count);
    hb_glyph_position_t *pos = hb_buffer_get_glyph_positions(g_hb_buf, &count);

    double pen_x = (double)x;
    double base_y = (double)y + (double)(face->size->metrics.ascender) / 64.0;
    uint8_t sr = (uint8_t)((argb_color >> 16) & 0xFF);
    uint8_t sg = (uint8_t)((argb_color >> 8) & 0xFF);
    uint8_t sb = (uint8_t)(argb_color & 0xFF);
    uint8_t sa = (uint8_t)((argb_color >> 24) & 0xFF);

    for (unsigned int i = 0; i < count; i++) {
        if (FT_Load_Glyph(face, info[i].codepoint, FT_LOAD_RENDER) == 0) {
            FT_GlyphSlot g = face->glyph;
            int gx = (int)(pen_x + (double)pos[i].x_offset / 64.0) + g->bitmap_left;
            int gy = (int)(base_y - (double)pos[i].y_offset / 64.0) - g->bitmap_top;
            for (unsigned int row = 0; row < g->bitmap.rows; row++) {
                for (unsigned int col = 0; col < g->bitmap.width; col++) {
                    uint8_t cov = g->bitmap.buffer[row * (unsigned int)g->bitmap.pitch + col];
                    if (cov == 0) continue;
                    int px = gx + (int)col, py = gy + (int)row;
                    if (px < 0 || px >= W || py < 0 || py >= H) continue;
                    if (clip_w >= 0 && (px < clip_x || px >= clip_x + clip_w)) continue;
                    if (clip_h >= 0 && (py < clip_y || py >= clip_y + clip_h)) continue;
                    uint8_t *dst = rgb + (py * W + px) * 3;
                    uint32_t alpha = ((uint32_t)cov * (uint32_t)sa) / 255U;
                    dst[0] = (uint8_t)((dst[0] * (255U - alpha) + sr * alpha) / 255U);
                    dst[1] = (uint8_t)((dst[1] * (255U - alpha) + sg * alpha) / 255U);
                    dst[2] = (uint8_t)((dst[2] * (255U - alpha) + sb * alpha) / 255U);
                }
            }
        }
        pen_x += (double)pos[i].x_advance / 64.0;
    }
    hb_font_destroy(hb_font);
}

#elif defined(HOKKA_ALLOW_APPROX_METRICS)

float hokka_measure_text_px(const uint8_t *utf8, int64_t len, float font_size,
                            uint32_t font_weight, uint8_t is_mono, uint8_t is_italic,
                            const uint8_t *font_family, int64_t ff_len) {
    (void)font_weight; (void)is_italic; (void)font_family; (void)ff_len;
    if (!utf8 || len <= 0) return 0.0f;
    float cw = is_mono ? font_size * 0.60f : font_size * 0.53f;
    float cnt = 0.0f;
    for (int64_t i = 0; i < len; i++) {
        if ((utf8[i] & 0xC0) != 0x80) cnt += 1.0f;
    }
    return cnt * cw;
}

#else
#error "Native release build requires CoreText (__APPLE__) or HarfBuzz+FreeType (HOKKA_USE_HARFBUZZ) (#46)"

#endif

#include <time.h>

// Monotonic clock helper in microseconds for stage instrumentation (leaf C, [M:Y8]).
double hokka_monotonic_us(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1e6 + (double)ts.tv_nsec / 1e3;
}

#endif // !_WIN32
