// ============================================================================
// src/engine/text/shaper.h — Shared text shaping, font resolution & @font-face registry
// ============================================================================
//
// WHY
//   Layout measurement (core/shaper.c) and GPU rasterization (macos/wgpu_renderer.m)
//   must resolve the exact same CTFontRef for every CSS font-family list and
//   @font-face font so line wrapping and glyph drawing never drift [M:0.5.2§10b].
//
// WHAT
//   Declares hokka_measure_text_px (leaf extern fn for Goose), plus macOS
//   CoreText font resolution (hokka_resolve_ctfont) and @font-face registration
//   (hokka_register_font_data).
//
// WHERE
//   core/layout.goose      ──extern fn (leaf)──▶ core/shaper.c
//   macos/wgpu_renderer.m  ──calls──▶ hokka_resolve_ctfont (core/shaper.c)
//   macos/main.m           ──calls──▶ hokka_register_font_data (core/shaper.c)
//
// INVARIANTS
//   - Strictly leaf C functions: never re-enter Goose [M:Y8].
//   - Returned CTFontRef from hokka_resolve_ctfont is owned (+1); caller releases.
//
// MONOGRAPH   [M:Y8] [M:0.5.2§10b] [M:M1c]
// ============================================================================

#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

float hokka_measure_text_px(const uint8_t *utf8, int64_t len, float font_size,
                            uint32_t font_weight, uint8_t is_mono, uint8_t is_italic,
                            const uint8_t *font_family, int64_t ff_len);
double hokka_monotonic_us(void);

// Unified HarfBuzz+FreeType text painter for headless PPM output (#47, #48, #52).
void hokka_paint_text_rgb(uint8_t *rgb, int W, int H, int x, int y,
                          int clip_x, int clip_y, int clip_w, int clip_h,
                          uint32_t argb_color, const uint8_t *utf8, int64_t len,
                          float font_size, uint32_t font_weight, uint8_t is_mono,
                          uint8_t is_italic, const uint8_t *font_family, int64_t ff_len);

#if defined(__APPLE__) || defined(_WIN32)
// Registers @font-face font bytes (TTF, OTF, WOFF, WOFF2) and binds them to
// `css_family`. Returns 1 on success, 0 on failure.
int hokka_register_font_data(const uint8_t *data, size_t len, const char *css_family);
#endif

#ifdef __APPLE__
#include <CoreText/CoreText.h>

// Resolves a CSS font-family list to a retained CTFontRef (+1, caller calls CFRelease).
// Uses registered @font-face fonts first, then installed families, then generic fallbacks.
CTFontRef hokka_resolve_ctfont(const uint8_t *family_list, int64_t ff_len,
                               float font_size, uint32_t font_weight,
                               uint8_t is_italic, uint8_t is_mono);

#endif

#ifdef _WIN32
// Clears all registered @font-face fonts on the DirectWrite backend, bumping the
// font generation so cached IDWriteTextFormat objects are rebuilt.
void hokka_win_shaper_reset_fonts(void);

// Draws UTF-8 text into a Direct2D render target at (x, y), clipped to max_w/max_h.
// argb_color is the 0xAARRGGBB fill colour; text_deco bit 0 = underline, bit 1 = line-through.
// Returns 0 on success, non-zero on failure.
int hokka_win_draw_text(void *d2d_rt, float x, float y, float max_w, float max_h,
                        uint32_t argb_color, const uint8_t *utf8, int64_t len,
                        float font_size, uint32_t font_weight, uint8_t is_mono,
                        uint8_t is_italic, const uint8_t *font_family, int64_t ff_len,
                        uint8_t text_deco);
#endif

#ifdef __cplusplus
} // extern "C"
#endif
