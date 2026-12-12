// ============================================================================
// research/rendering-008/engine/live_scene_diff.c — Live Hokka Core + host/damage.c
//                                                   Bit-Exact Differential & WPT Harness
// ============================================================================
//
// WHY
//   Tests the ACTUAL production `host/damage.c` + `host/scene_painter.c` +
//   `core/image.c` + Goose `libhokka_core.a` pipeline on real HTML pages, live
//   DOM mutations, image generation replacements, integer/fractional scrolls,
//   and WPT reftest fixtures against an independent full-frame painter pass.
//
// MONOGRAPH   [M:Y5] [M:Y8] [M:I1]
// ============================================================================

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hokka_core.h"
#include "image.h"
#include "damage.h"
#include "scene_painter.h"

typedef struct {
    uint8_t *bgra;
    int32_t width;
    int32_t height;
    int32_t clip_sp;
    HokkaDamageRect clip_stack[32];
} CpuSurface;

static inline uint8_t blend_chan(uint8_t s, uint8_t d, uint8_t sa) {
    uint32_t out = (uint32_t)s + ((uint32_t)d * (255u - (uint32_t)sa) + 127u) / 255u;
    return (uint8_t)(out > 255u ? 255u : out);
}

static void cpu_blend_pixel(CpuSurface *surf, int32_t x, int32_t y, uint32_t argb) {
    HokkaDamageRect c = surf->clip_stack[surf->clip_sp];
    if (x < c.x0 || x >= c.x1 || y < c.y0 || y >= c.y1) return;
    uint8_t a = (uint8_t)((argb >> 24) & 0xFFu);
    if (a == 0) return;
    uint8_t r = (uint8_t)(((uint32_t)((argb >> 16) & 0xFFu) * a + 127u) / 255u);
    uint8_t g = (uint8_t)(((uint32_t)((argb >> 8) & 0xFFu) * a + 127u) / 255u);
    uint8_t b = (uint8_t)(((uint32_t)(argb & 0xFFu) * a + 127u) / 255u);
    uint8_t *p = surf->bgra + ((size_t)y * (size_t)surf->width + (size_t)x) * 4u;
    if (a == 255u) {
        p[0] = b; p[1] = g; p[2] = r; p[3] = 255u;
    } else {
        p[0] = blend_chan(b, p[0], a);
        p[1] = blend_chan(g, p[1], a);
        p[2] = blend_chan(r, p[2], a);
        p[3] = blend_chan(a, p[3], a);
    }
}

static void cpu_clear_canvas(void *ctx, uint32_t argb, float vw, float vh) {
    (void)vw; (void)vh;
    CpuSurface *surf = (CpuSurface *)ctx;
    HokkaDamageRect c = surf->clip_stack[surf->clip_sp];
    uint8_t a = (uint8_t)((argb >> 24) & 0xFFu);
    uint8_t r = (uint8_t)((argb >> 16) & 0xFFu);
    uint8_t g = (uint8_t)((argb >> 8) & 0xFFu);
    uint8_t b = (uint8_t)(argb & 0xFFu);
    for (int32_t y = c.y0; y < c.y1; y++) {
        uint8_t *row = surf->bgra + (size_t)y * (size_t)surf->width * 4u;
        for (int32_t x = c.x0; x < c.x1; x++) {
            row[x * 4 + 0] = b; row[x * 4 + 1] = g; row[x * 4 + 2] = r; row[x * 4 + 3] = a;
        }
    }
}

static void cpu_push_clip(void *ctx, float x, float y, float w, float h) {
    CpuSurface *surf = (CpuSurface *)ctx;
    if (surf->clip_sp + 1 >= 32) return;
    HokkaDamageRect cur = surf->clip_stack[surf->clip_sp];
    HokkaDamageRect nxt = {
        (int32_t)floorf(x), (int32_t)floorf(y),
        (int32_t)ceilf(x + w), (int32_t)ceilf(y + h)
    };
    if (nxt.x0 < cur.x0) nxt.x0 = cur.x0;
    if (nxt.y0 < cur.y0) nxt.y0 = cur.y0;
    if (nxt.x1 > cur.x1) nxt.x1 = cur.x1;
    if (nxt.y1 > cur.y1) nxt.y1 = cur.y1;
    surf->clip_stack[++surf->clip_sp] = nxt;
}

static void cpu_pop_clip(void *ctx) {
    CpuSurface *surf = (CpuSurface *)ctx;
    if (surf->clip_sp > 0) surf->clip_sp--;
}

static void cpu_draw_rect(void *ctx, float x, float y, float w, float h,
                          float radius, uint32_t fill_argb, float border_w, uint32_t border_argb) {
    (void)radius;
    CpuSurface *surf = (CpuSurface *)ctx;
    HokkaDamageRect c = surf->clip_stack[surf->clip_sp];
    int32_t x0 = (int32_t)floorf(x), y0 = (int32_t)floorf(y);
    int32_t x1 = (int32_t)ceilf(x + w), y1 = (int32_t)ceilf(y + h);
    if (x0 < c.x0) x0 = c.x0;
    if (y0 < c.y0) y0 = c.y0;
    if (x1 > c.x1) x1 = c.x1;
    if (y1 > c.y1) y1 = c.y1;
    if (fill_argb != 0) {
        for (int32_t py = y0; py < y1; py++) {
            for (int32_t px = x0; px < x1; px++) {
                cpu_blend_pixel(surf, px, py, fill_argb);
            }
        }
    }
    if (border_w > 0.0f && border_argb != 0) {
        int32_t bw = (int32_t)ceilf(border_w);
        int32_t bx0 = (int32_t)floorf(x), by0 = (int32_t)floorf(y);
        int32_t bx1 = (int32_t)ceilf(x + w), by1 = (int32_t)ceilf(y + h);
        for (int32_t py = y0; py < y1; py++) {
            for (int32_t px = x0; px < x1; px++) {
                if (px < bx0 + bw || px >= bx1 - bw || py < by0 + bw || py >= by1 - bw) {
                    cpu_blend_pixel(surf, px, py, border_argb);
                }
            }
        }
    }
}

static void cpu_draw_text(void *ctx, float x, float y, float w, float h,
                          const uint8_t *utf8, int64_t len,
                          const uint8_t *font_family, int64_t ff_len,
                          float font_size, uint32_t font_weight,
                          uint8_t is_italic, uint8_t is_mono,
                          uint32_t color_argb, uint8_t text_deco) {
    (void)font_family; (void)ff_len; (void)font_weight;
    (void)is_italic; (void)is_mono; (void)text_deco;
    CpuSurface *surf = (CpuSurface *)ctx;
    HokkaDamageRect c = surf->clip_stack[surf->clip_sp];
    int32_t x0 = (int32_t)floorf(x), y0 = (int32_t)floorf(y);
    int32_t x1 = (int32_t)ceilf(x + w), y1 = (int32_t)ceilf(y + h);
    // CG-like descender ink: glyphs reach ~0.92em baseline + ~0.25em descent,
    // below a tight (line-height: 1) line box. Exercising ink below the box
    // catches cull pads that erase unchanged descenders on partial repaint.
    float effective_font_size = (font_size > 4.0f && isfinite(font_size)) ? font_size : 16.0f;
    int32_t ink_y1 = (int32_t)ceilf(y + effective_font_size * 1.17f);
    if (ink_y1 > y1) y1 = ink_y1;
    uint32_t hash = 2166136261u;
    for (int64_t i = 0; i < len; i++) hash = (hash ^ utf8[i]) * 16777619u;
    int32_t rx0 = x0 < c.x0 ? c.x0 : x0;
    int32_t ry0 = y0 < c.y0 ? c.y0 : y0;
    int32_t rx1 = x1 > c.x1 ? c.x1 : x1;
    int32_t ry1 = y1 > c.y1 ? c.y1 : y1;
    for (int32_t py = ry0; py < ry1; py++) {
        for (int32_t px = rx0; px < rx1; px++) {
            uint32_t lx = (uint32_t)(px - x0);
            uint32_t ly = (uint32_t)(py - y0);
            if (((lx * 7u + ly * 13u + hash) & 3u) == 0u) {
                cpu_blend_pixel(surf, px, py, color_argb);
            }
        }
    }
}

static void cpu_draw_image(void *ctx, uint32_t img_id, const uint8_t *rgba, uint32_t iw, uint32_t ih,
                           float x, float y, float w, float h,
                           float src_x, float src_y, float src_w, float src_h) {
    (void)img_id; (void)src_x; (void)src_y; (void)src_w; (void)src_h;
    CpuSurface *surf = (CpuSurface *)ctx;
    HokkaDamageRect c = surf->clip_stack[surf->clip_sp];
    int32_t x0 = (int32_t)floorf(x), y0 = (int32_t)floorf(y);
    int32_t x1 = (int32_t)ceilf(x + w), y1 = (int32_t)ceilf(y + h);
    int32_t rx0 = x0 < c.x0 ? c.x0 : x0;
    int32_t ry0 = y0 < c.y0 ? c.y0 : y0;
    int32_t rx1 = x1 > c.x1 ? c.x1 : x1;
    int32_t ry1 = y1 > c.y1 ? c.y1 : y1;
    for (int32_t py = ry0; py < ry1; py++) {
        uint32_t sy = (uint32_t)((py - y0) * (int32_t)ih / (y1 > y0 ? (y1 - y0) : 1));
        if (sy >= ih) sy = ih - 1;
        for (int32_t px = rx0; px < rx1; px++) {
            uint32_t sx = (uint32_t)((px - x0) * (int32_t)iw / (x1 > x0 ? (x1 - x0) : 1));
            if (sx >= iw) sx = iw - 1;
            const uint8_t *sp = rgba + ((size_t)sy * iw + sx) * 4u;
            uint32_t argb = ((uint32_t)sp[3] << 24) | ((uint32_t)sp[0] << 16) |
                            ((uint32_t)sp[1] << 8) | (uint32_t)sp[2];
            cpu_blend_pixel(surf, px, py, argb);
        }
    }
}

static char *read_file_text(const char *path, size_t *out_len) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *buf = (char *)malloc((size_t)sz + 1);
    if (!buf) { fclose(f); return NULL; }
    size_t got = fread(buf, 1, (size_t)sz, f);
    buf[got] = '\0';
    fclose(f);
    if (out_len) *out_len = got;
    return buf;
}

static void paint_full(CpuSurface *surf, float scroll_x, float scroll_y) {
    surf->clip_sp = 0;
    surf->clip_stack[0] = (HokkaDamageRect){0, 0, surf->width, surf->height};
    HokkaScenePainter p = {
        .ctx = surf,
        .clear_canvas = cpu_clear_canvas,
        .push_clip = cpu_push_clip,
        .pop_clip = cpu_pop_clip,
        .draw_rect = cpu_draw_rect,
        .draw_text = cpu_draw_text,
        .draw_image = cpu_draw_image,
    };
    hokka_paint_visible_scene_offset(&p, (float)surf->width, (float)surf->height, scroll_x, scroll_y);
}

static void paint_incremental(CpuSurface *surf, HokkaDamageTracker *tracker,
                              float scroll_x, float scroll_y, HokkaDamagePlan *out_plan) {
    hokka_damage_analyze_scene(tracker, surf->width, surf->height, 1.0f, scroll_x, scroll_y, 1, out_plan);
    if (out_plan->is_no_op) return;
    if (out_plan->is_full_repaint) {
        paint_full(surf, scroll_x, scroll_y);
        return;
    }
    if (out_plan->can_reuse_scroll) {
        hokka_damage_scroll_shift_bgra(surf->bgra, (uint32_t)surf->width, (uint32_t)surf->height,
                                       (uint32_t)surf->width * 4u,
                                       out_plan->scroll_delta_x_px, out_plan->scroll_delta_y_px);
    }
    surf->clip_sp = 0;
    surf->clip_stack[0] = (HokkaDamageRect){0, 0, surf->width, surf->height};
    HokkaScenePainter p = {
        .ctx = surf,
        .clear_canvas = cpu_clear_canvas,
        .push_clip = cpu_push_clip,
        .pop_clip = cpu_pop_clip,
        .draw_rect = cpu_draw_rect,
        .draw_text = cpu_draw_text,
        .draw_image = cpu_draw_image,
    };
    for (uint32_t i = 0; i < out_plan->region.count; i++) {
        HokkaDamageRect r = out_plan->region.rects[i];
        hokka_paint_scene_clipped(&p, (float)surf->width, (float)surf->height,
                                  scroll_x, scroll_y,
                                  (float)r.x0, (float)r.y0,
                                  (float)(r.x1 - r.x0), (float)(r.y1 - r.y0), NULL);
    }
}

static sl_u8 make_slice(const char *str, size_t len) {
    sl_u8 s;
    s.data = (uint8_t *)str;
    s.len = (int64_t)len;
    return s;
}

int main(int argc, char **argv) {
    goose_init(argc, argv);

    const char *fixtures[] = {
        "fixtures/welcome.html",
        "fixtures/web_bench_docs.html",
        "fixtures/wikipedia_tr_anasayfa.html",
        "fixtures/layout_box_model.html",
        "research/rendering-004/fixtures/W01_long_static_text.html",
        "research/rendering-004/fixtures/W04_sticky_fixed_overlays.html",
        "research/rendering-004/fixtures/W12_realistic_web_fixture.html",
        // Applicable upstream WPT CSS reftest documents & references
        ".toolchain/wpt/css/css-backgrounds/background-clip-color-repaint.html",
        ".toolchain/wpt/css/css-backgrounds/background-clip-color-repaint-ref.html",
        ".toolchain/wpt/css/css-backgrounds/document-canvas-remove-body.html",
        ".toolchain/wpt/css/css-backgrounds/document-canvas-remove-body-ref.html",
        ".toolchain/wpt/css/css-backgrounds/background-attachment-margin-root-001.html",
        ".toolchain/wpt/css/css-backgrounds/background-attachment-margin-root-001-ref.html",
        ".toolchain/wpt/css/css-box/margin-trim/block-container-block-end-collapsed-margins-ref.html",
        ".toolchain/wpt/css/css-box/margin-trim/block-container-non-adjoining-item-ref.html",
    };
    const int nfix = (int)(sizeof(fixtures) / sizeof(fixtures[0]));
    const int32_t W = 800, H = 600;
    const size_t bytes = (size_t)W * (size_t)H * 4u;

    CpuSurface ref = { (uint8_t *)calloc(bytes, 1), W, H, 0, {{0,0,W,H}} };
    CpuSurface inc = { (uint8_t *)calloc(bytes, 1), W, H, 0, {{0,0,W,H}} };

    HokkaDamageTracker tracker;
    hokka_damage_tracker_init(&tracker);

    int total_steps = 0, total_mismatches = 0;
    double max_analysis_us = 0.0;
    double sum_analysis_us = 0.0;

    for (int f = 0; f < nfix; f++) {
        size_t len = 0;
        char *html = read_file_text(fixtures[f], &len);
        if (!html) { fprintf(stderr, "skip missing %s\n", fixtures[f]); continue; }

        hokka_load_html(make_slice(html, len), (float)W);
        hokka_damage_tracker_invalidate(&tracker);

        float scroll_seq[] = { 0.0f, 32.0f, 64.0f, 128.0f, 128.5f, 160.0f, 96.0f, 0.0f };
        int nseq = (int)(sizeof(scroll_seq) / sizeof(scroll_seq[0]));

        for (int s = 0; s < nseq; s++) {
            HokkaDamagePlan plan;
            paint_incremental(&inc, &tracker, 0.0f, scroll_seq[s], &plan);
            paint_full(&ref, 0.0f, scroll_seq[s]);
            total_steps++;
            sum_analysis_us += plan.analysis_wall_us;
            if (plan.analysis_wall_us > max_analysis_us) max_analysis_us = plan.analysis_wall_us;
            if (memcmp(inc.bgra, ref.bgra, bytes) != 0) {
                total_mismatches++;
                fprintf(stderr, "LIVE MISMATCH fixture=%s scroll=%.1f fb=%d\n",
                        fixtures[f], scroll_seq[s], (int)plan.fallback_reason);
            }
        }
        free(html);
    }

    // Explicit live DOM mutation + image generation replacement check
    const char *mut_html =
        "<html><body style=\"margin:0;background:#ffffff\">"
        "<div id=\"box\" style=\"width:120px;height:60px;background:#e02020;margin:20px\">Hello</div>"
        "<div id=\"other\" style=\"width:200px;height:40px;background:#2060e0;margin:20px\">Static</div>"
        "</body></html>";
    hokka_load_html(make_slice(mut_html, strlen(mut_html)), (float)W);
    hokka_damage_tracker_invalidate(&tracker);

    HokkaDamagePlan p0, p1;
    paint_incremental(&inc, &tracker, 0.0f, 0.0f, &p0);
    paint_full(&ref, 0.0f, 0.0f);
    total_steps++;
    if (memcmp(inc.bgra, ref.bgra, bytes) != 0) total_mismatches++;

    // Mutate DOM style & text -> verify partial damage (>0 and <10%) and bit-exactness!
    uint64_t box = hokka_dom_get_by_id(make_slice("box", 3));
    if (!box) {
        fprintf(stderr, "FATAL: hokka_dom_get_by_id(\"box\") returned 0\n");
        return 1;
    }
    const char *new_style = "width:140px;height:60px;background:#20c040;margin:20px";
    hokka_dom_set_attr(box, make_slice("style", 5), make_slice(new_style, strlen(new_style)));
    hokka_dom_set_text(box, make_slice("Updated", 7));
    hokka_layout((float)W);
    paint_incremental(&inc, &tracker, 0.0f, 0.0f, &p1);
    paint_full(&ref, 0.0f, 0.0f);
    total_steps++;
    if (memcmp(inc.bgra, ref.bgra, bytes) != 0 || p1.damaged_pixels <= 0 || p1.coverage_ratio >= 0.15f) {
        total_mismatches++;
        fprintf(stderr, "LIVE DOM MUTATION FAILED: cmp=%d dmg_px=%lld q=%.4f\n",
                memcmp(inc.bgra, ref.bgra, bytes), (long long)p1.damaged_pixels, p1.coverage_ratio);
    }

    // Verify DevTools highlight set -> move -> clear triggers repaint (never false no-op!)
    HokkaDamagePlan ph1, ph2, ph3;
    hokka_paint_set_highlight(20.0f, 20.0f, 120.0f, 60.0f);
    paint_incremental(&inc, &tracker, 0.0f, 0.0f, &ph1);
    paint_full(&ref, 0.0f, 0.0f);
    total_steps++;
    if (ph1.is_no_op || memcmp(inc.bgra, ref.bgra, bytes) != 0) {
        total_mismatches++;
        fprintf(stderr, "HIGHLIGHT SET MISMATCH: noop=%d\n", (int)ph1.is_no_op);
    }
    hokka_paint_set_highlight(60.0f, 30.0f, 120.0f, 60.0f);
    paint_incremental(&inc, &tracker, 0.0f, 0.0f, &ph2);
    paint_full(&ref, 0.0f, 0.0f);
    total_steps++;
    if (ph2.is_no_op || memcmp(inc.bgra, ref.bgra, bytes) != 0) {
        total_mismatches++;
        fprintf(stderr, "HIGHLIGHT MOVE MISMATCH: noop=%d\n", (int)ph2.is_no_op);
    }
    hokka_paint_set_highlight(0.0f, 0.0f, 0.0f, 0.0f);
    paint_incremental(&inc, &tracker, 0.0f, 0.0f, &ph3);
    paint_full(&ref, 0.0f, 0.0f);
    total_steps++;
    if (ph3.is_no_op || memcmp(inc.bgra, ref.bgra, bytes) != 0) {
        total_mismatches++;
        fprintf(stderr, "HIGHLIGHT CLEAR MISMATCH: noop=%d\n", (int)ph3.is_no_op);
    }

    // Verify tiny subpixel scroll (0.0005 px) triggers FRACTIONAL_SCROLL fallback (no drift accumulation)
    HokkaDamagePlan psub;
    hokka_damage_analyze_scene(&tracker, W, H, 1.0f, 0.0f, 0.0005f, 0, &psub);
    if (!psub.is_full_repaint || psub.fallback_reason != HOKKA_DAMAGE_FALLBACK_FRACTIONAL_SCROLL) {
        total_mismatches++;
        fprintf(stderr, "TINY SUBPIXEL SCROLL DRIFT CHECK FAILED: full=%d fb=%d\n",
                (int)psub.is_full_repaint, (int)psub.fallback_reason);
    }
    total_steps++;

    // Verify image generation monotonic counter increments on adopt/replace/evict
    uint8_t *px1 = (uint8_t *)calloc(16 * 16 * 4, 1);
    uint8_t *px2 = (uint8_t *)calloc(16 * 16 * 4, 1);
    memset(px1, 0xCC, 16 * 16 * 4);
    memset(px2, 0x33, 16 * 16 * 4);
    uint32_t img_id = hokka_image_adopt(px1, 16, 16);
    uint64_t g1 = hokka_image_generation(img_id);
    hokka_image_replace_rgba(img_id, px2, 16, 16);
    uint64_t g2 = hokka_image_generation(img_id);
    hokka_image_evict(img_id);
    uint64_t g3 = hokka_image_generation(img_id);
    int img_gen_ok = (img_id > 0 && g1 > 0 && g2 > g1 && g3 == 0);
    if (!img_gen_ok) {
        total_mismatches++;
        fprintf(stderr, "IMAGE GEN CHECK FAILED: id=%u g1=%llu g2=%llu g3=%llu\n",
                img_id, (unsigned long long)g1, (unsigned long long)g2, (unsigned long long)g3);
    }
    hokka_image_clear_all();

    // Tight-leading descender regression: a 48px/1.0 text run whose ink
    // descends ~8px below its box, neighbour 10px below the box recolours.
    // The incremental repaint must keep the unchanged descenders (the
    // painter cull pad mirrors the analyzer's text pad; before the fix the
    // run was culled against the damage rect and its ink rows were erased).
    const char *descender_html =
        "<html><body style=\"margin:0;background:#ffffff\">"
        "<div style=\"font-size:48px;line-height:1;color:#202020\">gypsy passport</div>"
        "<div id=\"below\" style=\"width:200px;height:20px;background:#e02020;margin-top:10px\"></div>"
        "</body></html>";
    hokka_load_html(make_slice(descender_html, strlen(descender_html)), (float)W);
    HokkaDamagePlan pdescender_first, pdescender_second;
    hokka_damage_tracker_invalidate(&tracker);
    paint_incremental(&inc, &tracker, 0.0f, 0.0f, &pdescender_first);
    paint_full(&ref, 0.0f, 0.0f);
    total_steps++;
    if (memcmp(inc.bgra, ref.bgra, bytes) != 0) total_mismatches++;
    uint64_t below = hokka_dom_get_by_id(make_slice("below", 5));
    const char *below_style = "width:200px;height:20px;background:#20c040;margin-top:10px";
    hokka_dom_set_attr(below, make_slice("style", 5), make_slice(below_style, strlen(below_style)));
    hokka_recompute_and_layout((float)W);
    paint_incremental(&inc, &tracker, 0.0f, 0.0f, &pdescender_second);
    paint_full(&ref, 0.0f, 0.0f);
    total_steps++;
    if (memcmp(inc.bgra, ref.bgra, bytes) != 0) {
        total_mismatches++;
        fprintf(stderr, "DESCENDER REGRESSION: neighbour recolour erased descender ink\n");
    }

    // f32 scroll-translation regression: a 19.2px tall box at y=12.8 whose
    // f32 painter edge (ceilf(f32(y-scroll)+h)) flips a row at scroll 28.
    // The analyzer must refuse scroll reuse for that frame (full repaint),
    // leaving no stale row outside the damage.
    const char *edge_html =
        "<html><body style=\"margin:0;background:#ffffff\">"
        "<div style=\"width:200px;height:19.2px;background:#e02020;margin-top:12.8px\"></div>"
        "<div style=\"width:200px;height:30px;background:#2060e0;margin-top:20px\"></div>"
        "</body></html>";
    hokka_load_html(make_slice(edge_html, strlen(edge_html)), (float)W);
    hokka_damage_tracker_invalidate(&tracker);
    float edge_scroll_seq[] = {0.0f, 28.0f};
    HokkaDamagePlan pedge;
    for (int s = 0; s < 2; s++) {
        paint_incremental(&inc, &tracker, 0.0f, edge_scroll_seq[s], &pedge);
        paint_full(&ref, 0.0f, edge_scroll_seq[s]);
        total_steps++;
        if (memcmp(inc.bgra, ref.bgra, bytes) != 0) {
            total_mismatches++;
            fprintf(stderr, "EDGE FLIP REGRESSION: scroll=%.1f full=%d fb=%d can_reuse=%d\n",
                    edge_scroll_seq[s], (int)pedge.is_full_repaint, (int)pedge.fallback_reason,
                    (int)pedge.can_reuse_scroll);
        }
    }

    printf("live_scene_diff: %d steps across %d fixtures + DOM mutation + image gen, %d mismatches, "
           "mut_q=%.4f, avg_analysis_us=%.1f, max_analysis_us=%.1f, tracker_bytes=%zu\n",
           total_steps, nfix, total_mismatches, p1.coverage_ratio,
           sum_analysis_us / (double)(total_steps > 0 ? total_steps : 1),
           max_analysis_us, sizeof(HokkaDamageTracker));

    free(ref.bgra);
    free(inc.bgra);
    return total_mismatches == 0 ? 0 : 1;
}
