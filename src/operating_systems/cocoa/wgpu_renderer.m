// ============================================================================
// src/operating_systems/cocoa/wgpu_renderer.m — macOS CoreGraphics/CoreText rasterizer + hokka_backend
// ============================================================================
//
// WHY
//   Binds a macOS CAMetalLayer to Hokka's portable host bridge
//   (host/hokka_backend.c + host/scene_painter.c) and implements only the
//   7 CoreGraphics/CoreText leaf drawing callbacks [M:I9] [M:Y5] [M:0.5.2§10b].
//   The presentation tier comes from the startup probe [M:HOKKA_BACKEND].
//
// WHAT
//   1. Opens a HokkaBackend over the CAMetalLayer (probe picks the tier).
//   2. Maintains the CPU BGRA8 CGBitmapContext and a bounded CGImageRef cache.
//   3. Calls hokka_paint_visible_scene() with CG/CT leaf callbacks, then
//      delegates upload, blit, bounded staging, and present to the backend.
//
// WHERE
//   macos/main.m ──calls──▶ macos/wgpu_renderer.m (this file)
//                            ├──calls──▶ host/scene_painter.c (Scene IR walk)
//                            └──calls──▶ host/hokka_backend.c (tiers → webgpu.h)
//
// INVARIANTS
//   - Strictly draw-on-demand: zero frames submitted when nothing changed.
//   - Never calls back into Goose from a WebGPU callback [M:Y8].
//
// MONOGRAPH   [M:I9] [M:Y5] [M:Y8] [M:0.5.2§10b] [M:HOKKA_BACKEND] [M:M1c]
// ============================================================================

#import <Cocoa/Cocoa.h>
#import <CoreGraphics/CoreGraphics.h>
#import <CoreText/CoreText.h>
#import <QuartzCore/CAMetalLayer.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "engine/text/shaper.h"
#include "render/rasterization/cpu/scene_painter.h"
#include "hokka_core.h"
#include "render/compositing/ar_scc.h"
#include "render/compositing/damage.h"
#include "render/gpu/backend.h"
#include "render/gpu/wgpu_present.h"
#include "wgpu_renderer.h"
#include "engine/images/decoder.h"

#define IMG_CACHE_CAP 128

typedef enum {
    HOKKA_RMODE_CG              = 0, // Baseline CoreGraphics + wgpu_present_pixels
    HOKKA_RMODE_CG_ARSCC        = 1, // Legacy Exp 003: AR-SCC plan -> CoreGraphics
    HOKKA_RMODE_GPU_RAW         = 2, // Config A: unreduced GPU shader
    HOKKA_RMODE_GPU_SCC         = 3, // Config B: Exp 002 SCC flags -> GPU shader
    HOKKA_RMODE_GPU_ARSCC       = 4, // Config C: AR-SCC (no cache) -> GPU shader
    HOKKA_RMODE_GPU_ARSCC_CACHE = 5, // Config D: AR-SCC + bounded spatial band cache -> GPU shader
} HokkaRenderMode;

static const char *render_mode_name(HokkaRenderMode m) {
    switch (m) {
        case HOKKA_RMODE_CG:              return "cg";
        case HOKKA_RMODE_CG_ARSCC:        return "cg_arscc";
        case HOKKA_RMODE_GPU_RAW:         return "gpu_raw";
        case HOKKA_RMODE_GPU_SCC:         return "gpu_scc";
        case HOKKA_RMODE_GPU_ARSCC:       return "gpu_arscc";
        case HOKKA_RMODE_GPU_ARSCC_CACHE: return "gpu_arscc_cached";
    }
    return "unknown";
}

static double renderer_wall_us(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1e6 + (double)ts.tv_nsec * 1e-3;
}

static double renderer_cpu_us(void) {
    struct timespec ts;
    clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ts);
    return (double)ts.tv_sec * 1e6 + (double)ts.tv_nsec * 1e-3;
}

typedef struct {
    uint32_t img_id;
    uint64_t generation;
    const uint8_t *rgba_ptr;
    uint32_t w;
    uint32_t h;
    CGImageRef cg_img;
} ImgCacheEntry;

struct HokkaRenderer {
    HokkaBackend *backend;     // probe-chosen presentation tier [M:HOKKA_BACKEND]
    HokkaBackendProbe probe;
    uint32_t width_px;
    uint32_t height_px;
    uint8_t *pixel_buf;
    CGColorSpaceRef color_space;
    CGContextRef bitmap_ctx;
    ImgCacheEntry img_cache[IMG_CACHE_CAP];
    uint32_t img_cache_next;
    int profile_render;
    int trace_render;
    int use_ar_scc;
    int enable_damage;
    int cpu_buf_stale;
    HokkaRenderMode render_mode;
    ArSccBandCache band_cache;
    HokkaDamageTracker damage_tracker;
    uint64_t gpu_ar_scc_frames;
    uint64_t cg_fallback_frames;
    uint64_t damage_partial_frames;
    uint64_t damage_full_frames;
    uint64_t damage_noop_frames;
    uint64_t total_upload_bytes;
    uint64_t total_raster_px;
    uint64_t fb_reason_counts[6]; // 0=none,1=disabled,2=unsupported,3=depth,4=ops,5=scroll_x
    uint64_t total_cache_hits;
    uint64_t total_cache_misses;
    uint64_t total_cache_evictions;
};

// Rebuilds the CPU CGBitmapContext at the backend's preferred row stride,
// so presenting needs no repack.
static void rebuild_cpu_bitmap(HokkaRenderer *r, uint32_t w, uint32_t h) {
    if (w < 1) w = 1;
    if (h < 1) h = 1;
    r->width_px = w;
    r->height_px = h;

    if (r->bitmap_ctx) { CGContextRelease(r->bitmap_ctx); r->bitmap_ctx = NULL; }
    free(r->pixel_buf);
    r->pixel_buf = NULL;

    uint32_t bpr = hokka_backend_row_stride(r->backend);
    size_t bytes = (size_t)bpr * (size_t)h;
    if (bpr == 0 || bytes == 0) return;

    r->pixel_buf = (uint8_t *)calloc(bytes, 1);
    if (!r->color_space) r->color_space = CGColorSpaceCreateDeviceRGB();
    if (r->pixel_buf && r->color_space) {
        CGBitmapInfo bi = kCGBitmapByteOrder32Little | kCGImageAlphaPremultipliedFirst; // BGRA8
        r->bitmap_ctx = CGBitmapContextCreate(r->pixel_buf, w, h, 8, bpr, r->color_space, bi);
    }
}

HokkaRenderer *hokka_renderer_create(CAMetalLayer *metalLayer, uint32_t width_px, uint32_t height_px,
                                     HokkaBackendTier want) {
    HokkaRenderer *r = (HokkaRenderer *)calloc(1, sizeof(HokkaRenderer));
    if (!r) return NULL;

    HokkaBackendTarget target = { HOKKA_SURFACE_METAL_LAYER, NULL, (__bridge void *)metalLayer };
    r->backend = hokka_backend_open(&target, width_px, height_px, want, &r->probe);
    fprintf(stderr, "[hokka-backend] tier=%s probe_ms=%.3f reason=%s\n",
            hokka_backend_tier_name(r->probe.tier), r->probe.probe_ms, r->probe.reason);
    if (!r->backend) { free(r); return NULL; }

    r->profile_render = (getenv("HOKKA_PROFILE_RENDER") != NULL) ? 1 : 0;
    r->trace_render   = (getenv("HOKKA_TRACE_RENDER") != NULL && getenv("HOKKA_TRACE_RENDER")[0] == '1') ? 1 : 0;
    r->use_ar_scc     = (getenv("HOKKA_AR_SCC") != NULL && getenv("HOKKA_AR_SCC")[0] == '1') ? 1 : 0;
    r->enable_damage  = (getenv("HOKKA_DAMAGE") != NULL && getenv("HOKKA_DAMAGE")[0] == '1') ? 1 : 0;
    hokka_damage_tracker_init(&r->damage_tracker);
    const char *damage_threshold_env = getenv("HOKKA_DAMAGE_THRESHOLD");
    if (damage_threshold_env) {
        float threshold_value = (float)atof(damage_threshold_env);
        if (threshold_value > 0.0f && threshold_value <= 1.0f) {
            r->damage_tracker.fallback_ratio = threshold_value;
        }
    }
    r->render_mode    = r->use_ar_scc ? HOKKA_RMODE_CG_ARSCC : HOKKA_RMODE_CG;
    const char *rm = getenv("HOKKA_RENDER_MODE");
    if (rm) {
        if (strcmp(rm, "cg") == 0)                    r->render_mode = HOKKA_RMODE_CG;
        else if (strcmp(rm, "cg_arscc") == 0)         r->render_mode = HOKKA_RMODE_CG_ARSCC;
        else if (strcmp(rm, "gpu_raw") == 0)          r->render_mode = HOKKA_RMODE_GPU_RAW;
        else if (strcmp(rm, "gpu_scc") == 0)          r->render_mode = HOKKA_RMODE_GPU_SCC;
        else if (strcmp(rm, "gpu_arscc") == 0)        r->render_mode = HOKKA_RMODE_GPU_ARSCC;
        else if (strcmp(rm, "gpu_arscc_cached") == 0) r->render_mode = HOKKA_RMODE_GPU_ARSCC_CACHE;
    }
    uint64_t budget_kb = 64;
    const char *benv = getenv("HOKKA_AR_SCC_CACHE_KB");
    if (benv && atoi(benv) >= 0) budget_kb = (uint64_t)atoi(benv);
    ar_scc_cache_init(&r->band_cache, budget_kb * 1024ULL);
    rebuild_cpu_bitmap(r, width_px, height_px);
    return r;
}

void hokka_renderer_resize(HokkaRenderer *r, uint32_t width_px, uint32_t height_px) {
    if (!r || !r->backend) return;
    if (width_px == r->width_px && height_px == r->height_px) return;
    hokka_damage_tracker_invalidate(&r->damage_tracker);
    hokka_backend_resize(r->backend, width_px, height_px);
    rebuild_cpu_bitmap(r, width_px, height_px);
}

// Converts Hokka 0xAARRGGBB color to CGColor components.
static void set_cg_color(CGContextRef ctx, uint32_t argb, int stroke) {
    CGFloat a = ((argb >> 24) & 0xFF) / 255.0;
    CGFloat red = ((argb >> 16) & 0xFF) / 255.0;
    CGFloat grn = ((argb >> 8) & 0xFF) / 255.0;
    CGFloat blu = (argb & 0xFF) / 255.0;
    if (stroke) {
        CGContextSetRGBStrokeColor(ctx, red, grn, blu, a);
    } else {
        CGContextSetRGBFillColor(ctx, red, grn, blu, a);
    }
}

// Releases the pinned CPU pixel backing when CGDataProvider drops its last reference [M:I1].
static void cg_release_pinned_pixels(void *info, const void *data, size_t size) {
    (void)data; (void)size;
    if (info) hokka_image_unpin_pixels(info);
}

// Returns a borrowed CGImageRef for `img_id` (validated by monotonic generation counter).
static CGImageRef cached_cg_image(HokkaRenderer *r, uint32_t img_id,
                                  const uint8_t *rgba, uint32_t iw, uint32_t ih) {
    uint64_t cur_gen = hokka_image_generation(img_id);
    for (uint32_t i = 0; i < IMG_CACHE_CAP; i++) {
        ImgCacheEntry *e = &r->img_cache[i];
        if (e->cg_img && e->img_id == img_id && e->generation == cur_gen &&
            e->rgba_ptr == rgba && e->w == iw && e->h == ih) {
            return e->cg_img;
        }
    }
    void *pin_token = NULL;
    uint32_t pw = iw, ph = ih;
    const uint8_t *pinned = hokka_image_pin_pixels(img_id, &pw, &ph, &pin_token);
    const uint8_t *src_ptr = pinned ? pinned : rgba;
    CGDataProviderRef dp = CGDataProviderCreateWithData(
        pin_token, src_ptr, (size_t)pw * ph * 4,
        pin_token ? cg_release_pinned_pixels : NULL);
    if (!dp) {
        if (pin_token) hokka_image_unpin_pixels(pin_token);
        return NULL;
    }
    CGImageRef cgImg = CGImageCreate(
        pw, ph, 8, 32, (size_t)pw * 4, r->color_space,
        kCGImageAlphaPremultipliedLast | kCGBitmapByteOrder32Big,
        dp, NULL, true, kCGRenderingIntentDefault);
    CGDataProviderRelease(dp);
    if (!cgImg) return NULL;

    ImgCacheEntry *slot = &r->img_cache[r->img_cache_next];
    r->img_cache_next = (r->img_cache_next + 1) % IMG_CACHE_CAP;
    if (slot->cg_img) CGImageRelease(slot->cg_img);
    slot->img_id = img_id;
    slot->generation = cur_gen;
    slot->rgba_ptr = rgba;
    slot->w = iw;
    slot->h = ih;
    slot->cg_img = cgImg;
    return cgImg;
}

void hokka_renderer_clear_image_cache(HokkaRenderer *r) {
    if (!r) return;
    hokka_damage_tracker_invalidate(&r->damage_tracker);
    for (uint32_t i = 0; i < IMG_CACHE_CAP; i++) {
        if (r->img_cache[i].cg_img) {
            CGImageRelease(r->img_cache[i].cg_img);
            r->img_cache[i].cg_img = NULL;
        }
        r->img_cache[i].img_id = 0;
        r->img_cache[i].generation = 0;
        r->img_cache[i].rgba_ptr = NULL;
    }
    r->img_cache_next = 0;
}

// Clears the full viewport to the CSS-propagated document canvas color.
static void cg_clear_canvas(void *ctx_ptr, uint32_t argb, float vw, float vh) {
    HokkaRenderer *r = (HokkaRenderer *)ctx_ptr;
    set_cg_color(r->bitmap_ctx, argb, 0);
    CGContextFillRect(r->bitmap_ctx, CGRectMake(0, 0, vw, vh));
}

// Pushes a clip rect onto the CoreGraphics state stack.
static void cg_push_clip(void *ctx_ptr, float x, float y, float w, float h) {
    HokkaRenderer *r = (HokkaRenderer *)ctx_ptr;
    CGContextSaveGState(r->bitmap_ctx);
    CGContextClipToRect(r->bitmap_ctx, CGRectMake(x, y, w, h));
}

// Pops the CoreGraphics clip state pushed by cg_push_clip.
static void cg_pop_clip(void *ctx_ptr) {
    HokkaRenderer *r = (HokkaRenderer *)ctx_ptr;
    CGContextRestoreGState(r->bitmap_ctx);
}

// Draws a filled/bordered rectangle (with optional corner radius) via CoreGraphics.
static void cg_draw_rect(void *ctx_ptr, float x, float y, float w, float h,
                         float radius, uint32_t fill_argb, float border_w, uint32_t border_argb) {
    CGContextRef ctx = ((HokkaRenderer *)ctx_ptr)->bitmap_ctx;
    CGRect rect = CGRectMake(x, y, w, h);
    if (radius > 0.5f) {
        CGPathRef path = CGPathCreateWithRoundedRect(rect, radius, radius, NULL);
        if (fill_argb != 0) {
            set_cg_color(ctx, fill_argb, 0);
            CGContextAddPath(ctx, path);
            CGContextFillPath(ctx);
        }
        if (border_w > 0.0f && border_argb != 0) {
            set_cg_color(ctx, border_argb, 1);
            CGContextSetLineWidth(ctx, border_w);
            CGContextAddPath(ctx, path);
            CGContextStrokePath(ctx);
        }
        CGPathRelease(path);
        return;
    }
    if (fill_argb != 0) {
        set_cg_color(ctx, fill_argb, 0);
        CGContextFillRect(ctx, rect);
    }
    if (border_w > 0.0f && border_argb != 0) {
        set_cg_color(ctx, border_argb, 1);
        CGContextSetLineWidth(ctx, border_w);
        CGContextStrokeRect(ctx, rect);
    }
}

// Draws a UTF-8 text run via CoreText using the shared shaper font resolver.
static void cg_draw_text(void *ctx_ptr, float x, float y, float w, float h,
                         const uint8_t *utf8, int64_t len,
                         const uint8_t *font_family, int64_t ff_len,
                         float font_size, uint32_t font_weight,
                         uint8_t is_italic, uint8_t is_mono,
                         uint32_t color_argb, uint8_t text_deco) {
    (void)h;
    CGContextRef ctx = ((HokkaRenderer *)ctx_ptr)->bitmap_ctx;
    NSString *str = [[NSString alloc] initWithBytes:utf8 length:(NSUInteger)len encoding:NSUTF8StringEncoding];
    if (!str) return;

    CGFloat fsize = (CGFloat)(font_size > 4.0f ? font_size : 16.0f);
    CTFontRef ctFont = hokka_resolve_ctfont(font_family, ff_len, (float)fsize,
                                            font_weight, is_italic, is_mono);
    if (!ctFont) return;

    CGFloat a = ((color_argb >> 24) & 0xFF) / 255.0;
    CGFloat red = ((color_argb >> 16) & 0xFF) / 255.0;
    CGFloat grn = ((color_argb >> 8) & 0xFF) / 255.0;
    CGFloat blu = (color_argb & 0xFF) / 255.0;
    NSColor *col = [NSColor colorWithSRGBRed:red green:grn blue:blu alpha:a];

    NSDictionary *attrs = @{
        (id)kCTFontAttributeName: (__bridge id)ctFont,
        (id)kCTForegroundColorAttributeName: (id)col.CGColor,
    };
    NSAttributedString *astr = [[NSAttributedString alloc] initWithString:str attributes:attrs];
    CTLineRef line = CTLineCreateWithAttributedString((__bridge CFAttributedStringRef)astr);

    CGContextSetTextMatrix(ctx, CGAffineTransformMakeScale(1.0, -1.0));
    CGContextSetTextPosition(ctx, x, y + fsize * 0.92f);
    CTLineDraw(line, ctx);
    if (text_deco == 1 || text_deco == 2) {
        float lineY = (text_deco == 1) ? (y + fsize * 0.92f + 1.5f) : (y + fsize * 0.55f);
        set_cg_color(ctx, color_argb, 0);
        CGContextFillRect(ctx, CGRectMake(x, lineY, w, 1.0));
    }
    CFRelease(line);
    CFRelease(ctFont);
}

// Draws a decoded RGBA image (or sprite sub-rect) using the cached CGImageRef.
static void cg_draw_image(void *ctx_ptr, uint32_t img_id, const uint8_t *rgba, uint32_t iw, uint32_t ih,
                          float x, float y, float w, float h,
                          float src_x, float src_y, float src_w, float src_h) {
    HokkaRenderer *r = (HokkaRenderer *)ctx_ptr;
    CGContextRef ctx = r->bitmap_ctx;
    CGImageRef cgImg = cached_cg_image(r, img_id, rgba, iw, ih);
    if (!cgImg) return;

    CGImageRef drawImg = cgImg;
    CGImageRef cell = NULL;
    if (src_w > 0.5f && src_h > 0.5f) {
        cell = CGImageCreateWithImageInRect(cgImg, CGRectMake(src_x, src_y, src_w, src_h));
        if (!cell) return;
        drawImg = cell;
    }

    CGContextSaveGState(ctx);
    CGContextTranslateCTM(ctx, x, y + h);
    CGContextScaleCTM(ctx, 1.0, -1.0);
    CGContextDrawImage(ctx, CGRectMake(0, 0, w, h), drawImg);
    CGContextRestoreGState(ctx);
    if (cell) CGImageRelease(cell);
}

// Begins an isolated CSS opacity group using a CoreGraphics transparency layer.
static void cg_begin_group(void *ctx_ptr, float opacity, float x, float y, float w, float h) {
    CGContextRef ctx = ((HokkaRenderer *)ctx_ptr)->bitmap_ctx;
    CGContextSaveGState(ctx);
    CGContextSetAlpha(ctx, (CGFloat)opacity);
    CGContextBeginTransparencyLayerWithRect(ctx, CGRectMake(x, y, w, h), NULL);
}

// Ends an isolated CSS opacity group.
static void cg_end_group(void *ctx_ptr) {
    CGContextRef ctx = ((HokkaRenderer *)ctx_ptr)->bitmap_ctx;
    CGContextEndTransparencyLayer(ctx);
    CGContextRestoreGState(ctx);
}

// Rasterizes visible Goose Scene IR records into `r->pixel_buf` via HokkaScenePainter.
static void rasterize_scene_to_buffer(HokkaRenderer *r, float scroll_x, float scroll_y, float scale) {
    if (!r->bitmap_ctx || !r->pixel_buf || r->width_px == 0 || r->height_px == 0) return;
    if (scale < 0.25f) scale = 0.25f;

    CGContextRef ctx = r->bitmap_ctx;
    CGContextSaveGState(ctx);
    @autoreleasepool {
        float vw = (float)r->width_px / scale;
        float vh = (float)r->height_px / scale;
        CGContextScaleCTM(ctx, scale, scale);
        CGContextTranslateCTM(ctx, 0.0, vh);
        CGContextScaleCTM(ctx, 1.0, -1.0);

        HokkaScenePainter painter = {
            .ctx = r,
            .clear_canvas = cg_clear_canvas,
            .push_clip = cg_push_clip,
            .pop_clip = cg_pop_clip,
            .draw_rect = cg_draw_rect,
            .draw_text = cg_draw_text,
            .draw_image = cg_draw_image,
            .begin_group = cg_begin_group,
            .end_group = cg_end_group,
        };
        if (r->use_ar_scc && scroll_x == 0.0f) {
            ArSccPlan plan;
            uint32_t flags = AR_SCC_FUSION | AR_SCC_SPATIAL_PRUNE | AR_SCC_IDENTITY_ELIM |
                             AR_SCC_EXACT_OCCLUSION | AR_SCC_LEGAL_FLATTEN | AR_SCC_CONST_FOLD |
                             AR_SCC_ADAPTIVE_PLANNER;
            if (ar_scc_compile_scene(&plan, vw, vh, scroll_y, flags, AR_SCC_FMT_RGBA8) &&
                !plan.has_unsupported) {
                cg_clear_canvas(r, plan.canvas_bg_argb, vw, vh);
                for (uint32_t i = 0; i < plan.op_count; i++) {
                    const ArSccOp *op = &plan.ops[i];
                    if (op->kind == AR_SCC_OP_GROUP_BEGIN) {
                        cg_begin_group(r, op->opacity, op->x, op->y, op->w, op->h);
                    } else if (op->kind == AR_SCC_OP_GROUP_END) {
                        cg_end_group(r);
                    } else if (op->kind == AR_SCC_OP_RECT) {
                        uint8_t a8 = (uint8_t)(fminf(fmaxf(op->a, 0.0f), 1.0f) * 255.0f + 0.5f);
                        float inva = (op->a > 1e-6f) ? (1.0f / op->a) : 0.0f;
                        uint8_t r8 = (uint8_t)(fminf(fmaxf(op->r * inva, 0.0f), 1.0f) * 255.0f + 0.5f);
                        uint8_t g8 = (uint8_t)(fminf(fmaxf(op->g * inva, 0.0f), 1.0f) * 255.0f + 0.5f);
                        uint8_t b8 = (uint8_t)(fminf(fmaxf(op->b * inva, 0.0f), 1.0f) * 255.0f + 0.5f);
                        uint32_t argb = ((uint32_t)a8 << 24) | ((uint32_t)r8 << 16) | ((uint32_t)g8 << 8) | (uint32_t)b8;
                        if (op->flags & 1u) cg_push_clip(r, op->clip_x, op->clip_y, op->clip_w, op->clip_h);
                        cg_draw_rect(r, op->x, op->y, op->w, op->h, op->radius, argb, 0.0f, 0);
                        if (op->flags & 1u) cg_pop_clip(r);
                    }
                }
            } else {
                hokka_paint_visible_scene_offset(&painter, vw, vh, scroll_x, scroll_y);
            }
        } else {
            hokka_paint_visible_scene_offset(&painter, vw, vh, scroll_x, scroll_y);
        }
    }
    CGContextRestoreGState(ctx);
}

// A painter context with no GPU side for chrome painting: the callbacks
// read only bitmap_ctx, color_space and the image cache.
static HokkaRenderer chrome_renderer;

// The CoreGraphics scene painter over chrome_renderer, drawing into `cg`.
static HokkaScenePainter chrome_painter(CGContextRef cg) {
    if (!chrome_renderer.color_space) chrome_renderer.color_space = CGColorSpaceCreateDeviceRGB();
    chrome_renderer.bitmap_ctx = cg;
    HokkaScenePainter painter = {
        .ctx = &chrome_renderer,
        .clear_canvas = cg_clear_canvas,
        .push_clip = cg_push_clip,
        .pop_clip = cg_pop_clip,
        .draw_rect = cg_draw_rect,
        .draw_text = cg_draw_text,
        .draw_image = cg_draw_image,
        .begin_group = cg_begin_group,
        .end_group = cg_end_group,
    };
    return painter;
}

void hokka_renderer_paint_chrome_range_cg(CGContextRef cg, float width, float height,
                                          uint32_t first, uint32_t end, uint32_t clear_argb) {
    if (!cg || width <= 0.0f || height <= 0.0f) return;
    HokkaScenePainter painter = chrome_painter(cg);
    CGContextSaveGState(cg);
    if (clear_argb >> 24) cg_clear_canvas(&chrome_renderer, clear_argb, width, height);
    uint32_t previous_document = hokka_doc_select(1);
    hokka_paint_scene_range(&painter, width, height, first, end);
    hokka_doc_select(previous_document);
    CGContextRestoreGState(cg);
    chrome_renderer.bitmap_ctx = NULL;
}

// Rasterizes only the damaged physical rectangles into `r->pixel_buf` in canonical
// paint order after optional in-place integer scroll shift.
static void rasterize_damaged_scene_to_buffer(HokkaRenderer *r, float scroll_x, float scroll_y,
                                              float scale, const HokkaDamagePlan *plan) {
    if (!r->bitmap_ctx || !r->pixel_buf || r->width_px == 0 || r->height_px == 0 || !plan) return;
    if (scale < 0.25f) scale = 0.25f;

    if (plan->can_reuse_scroll) {
        hokka_damage_scroll_shift_bgra(r->pixel_buf, r->width_px, r->height_px,
                                       hokka_backend_row_stride(r->backend),
                                       plan->scroll_delta_x_px, plan->scroll_delta_y_px);
    }

    CGContextRef ctx = r->bitmap_ctx;
    CGContextSaveGState(ctx);
    @autoreleasepool {
        float vw = (float)r->width_px / scale;
        float vh = (float)r->height_px / scale;
        CGContextScaleCTM(ctx, scale, scale);
        CGContextTranslateCTM(ctx, 0.0, vh);
        CGContextScaleCTM(ctx, 1.0, -1.0);

        HokkaScenePainter painter = {
            .ctx = r,
            .clear_canvas = cg_clear_canvas,
            .push_clip = cg_push_clip,
            .pop_clip = cg_pop_clip,
            .draw_rect = cg_draw_rect,
            .draw_text = cg_draw_text,
            .draw_image = cg_draw_image,
            .begin_group = cg_begin_group,
            .end_group = cg_end_group,
        };
        float inv_scale = 1.0f / scale;
        for (uint32_t index = 0; index < plan->region.count; index++) {
            HokkaDamageRect damage_rect = plan->region.rects[index];
            float logical_x = (float)damage_rect.x0 * inv_scale;
            float logical_y = (float)damage_rect.y0 * inv_scale;
            float logical_w = (float)(damage_rect.x1 - damage_rect.x0) * inv_scale;
            float logical_h = (float)(damage_rect.y1 - damage_rect.y0) * inv_scale;
            hokka_paint_scene_clipped(&painter, vw, vh, scroll_x, scroll_y,
                                      logical_x, logical_y, logical_w, logical_h, NULL);
        }
    }
    CGContextRestoreGState(ctx);
}

void hokka_renderer_poll(HokkaRenderer *r) {
    if (r) hokka_backend_poll(r->backend);
}

uint32_t hokka_renderer_in_flight(const HokkaRenderer *r) {
    return r ? hokka_backend_in_flight(r->backend) : 0;
}

int hokka_renderer_draw_at(HokkaRenderer *r, float scroll_x, float scroll_y, float scale) {
    if (!r || !r->backend || !r->pixel_buf) return 0;
    HokkaWgpuSurface *wgpu = hokka_backend_wgpu_surface(r->backend);
    if (scale < 0.25f) scale = 0.25f;

    double wall0 = renderer_wall_us();
    double cpu0  = renderer_cpu_us();

    // Live GPU AR-SCC vertical slice (Configs A/B/C/D).
    if (wgpu && r->render_mode >= HOKKA_RMODE_GPU_RAW) {
        float vw = (float)r->width_px / scale;
        float vh = (float)r->height_px / scale;
        uint32_t flags = AR_SCC_FUSION;
        if (r->render_mode == HOKKA_RMODE_GPU_SCC) {
            flags |= AR_SCC_SPATIAL_PRUNE | AR_SCC_LEGAL_FLATTEN;
        } else if (r->render_mode == HOKKA_RMODE_GPU_ARSCC) {
            flags |= AR_SCC_SPATIAL_PRUNE | AR_SCC_IDENTITY_ELIM |
                     AR_SCC_EXACT_OCCLUSION | AR_SCC_LEGAL_FLATTEN |
                     AR_SCC_CONST_FOLD | AR_SCC_ADAPTIVE_PLANNER;
        } else if (r->render_mode == HOKKA_RMODE_GPU_ARSCC_CACHE) {
            flags |= AR_SCC_SPATIAL_PRUNE | AR_SCC_IDENTITY_ELIM |
                     AR_SCC_EXACT_OCCLUSION | AR_SCC_LEGAL_FLATTEN |
                     AR_SCC_CONST_FOLD | AR_SCC_ADAPTIVE_PLANNER |
                     AR_SCC_RETAINED_CACHE;
        }

        ArSccPlan plan;
        int compiled = 0;
        if (r->render_mode == HOKKA_RMODE_GPU_ARSCC_CACHE) {
            compiled = ar_scc_compile_scene_cached(&r->band_cache, &plan, vw, vh, scroll_y, flags, AR_SCC_FMT_RGBA8);
        } else {
            compiled = ar_scc_compile_scene(&plan, vw, vh, scroll_y, flags, AR_SCC_FMT_RGBA8);
        }

        if (compiled && !plan.has_unsupported && scroll_x == 0.0f) {
            HokkaDamagePlan damage_plan;
            memset(&damage_plan, 0, sizeof(damage_plan));
            int use_gpu_damage = 0;
            if (r->enable_damage) {
                hokka_damage_analyze_scene(&r->damage_tracker, (int32_t)r->width_px, (int32_t)r->height_px,
                                           scale, scroll_x, scroll_y, 1, &damage_plan);
                if (damage_plan.is_no_op) {
                    r->damage_noop_frames++;
                    return 1;
                }
                if (!damage_plan.is_full_repaint && !damage_plan.can_reuse_scroll) {
                    use_gpu_damage = 1;
                }
            }
            HokkaWgpuFrameTiming frame_timing;
            memset(&frame_timing, 0, sizeof(frame_timing));
            int ok = 0;
            if (r->enable_damage) {
                HokkaDamageRect full_viewport_rect = {0, 0, (int32_t)r->width_px, (int32_t)r->height_px};
                ok = hokka_wgpu_present_ar_scc_damaged(
                    wgpu, &plan, scale,
                    use_gpu_damage ? damage_plan.region.rects : &full_viewport_rect,
                    use_gpu_damage ? damage_plan.region.count : 0u,
                    &frame_timing);
            } else {
                ok = hokka_wgpu_present_ar_scc(wgpu, &plan, scale, &frame_timing);
            }
            if (!ok && r->enable_damage) {
                hokka_damage_tracker_invalidate(&r->damage_tracker);
            }
            if (ok) {
                r->cpu_buf_stale = 1;
                r->gpu_ar_scc_frames++;
                if (r->enable_damage) {
                    if (use_gpu_damage) r->damage_partial_frames++;
                    else r->damage_full_frames++;
                    r->total_raster_px += (uint64_t)(use_gpu_damage ? damage_plan.damaged_pixels : (int64_t)r->width_px * r->height_px);
                }
                r->total_cache_hits += plan.cache_hits;
                r->total_cache_misses += plan.cache_misses;
                r->total_cache_evictions += plan.cache_evictions;
                if (r->trace_render) {
                    double wall_tot = renderer_wall_us() - wall0;
                    double cpu_tot  = renderer_cpu_us() - cpu0;
                    fprintf(stderr,
                            "[hokka-trace] frame=%llu mode=%s backend=wgpu_ar_scc fallback=0 reason=none "
                            "scroll_y=%.2f in_ops=%u out_ops=%u pruned=%u id=%u occ=%u flat=%u fold=%u "
                            "compile_wall_us=%.1f compile_cpu_us=%.1f idx_us=%.1f lk_us=%.1f "
                            "upload_us=%.1f acquire_us=%.1f encode_us=%.1f submit_us=%.1f present_us=%.1f gpu_exec_us=%.1f "
                            "wall_us=%.1f cpu_us=%.1f hit=%u miss=%u evict=%u recomp=%u new_px=%llu cache_b=%llu "
                            "dmg_en=%d dmg_part=%d dmg_us=%.1f dmg_q=%.4f dmg_rects=%u dmg_fb=%d\n",
                            (unsigned long long)hokka_backend_frame_count(r->backend),
                            render_mode_name(r->render_mode), scroll_y,
                            plan.input_items, plan.op_count, plan.pruned_count, plan.identity_elim_count,
                            plan.occluded_count, plan.flattened_count, plan.folded_count,
                            plan.compile_wall_us, plan.compile_cpu_us, plan.spatial_index_us, plan.cache_lookup_us,
                            frame_timing.upload_us, frame_timing.acquire_us, frame_timing.encode_us,
                            frame_timing.submit_us, frame_timing.present_us, frame_timing.last_gpu_exec_us,
                            wall_tot, cpu_tot, plan.cache_hits, plan.cache_misses, plan.cache_evictions,
                            plan.recomputed_regions, (unsigned long long)plan.newly_visible_px,
                            (unsigned long long)plan.cache_bytes,
                            r->enable_damage, use_gpu_damage, damage_plan.analysis_wall_us, damage_plan.coverage_ratio,
                            damage_plan.region.count, (int)damage_plan.fallback_reason);
                }
            }
            return ok;
        }

        // Fail closed to CoreGraphics for unsupported ops (text/image/limits/scroll_x).
        // Always invalidate damage_tracker so returning to GPU AR-SCC never diffs against a stale frame.
        uint32_t fb_code = (scroll_x != 0.0f) ? 5u : (plan.fallback_reason ? plan.fallback_reason : 2u);
        if (fb_code > 5u) fb_code = 2u;
        if (!hokka_backend_can_present(r->backend)) return 0;
        if (r->enable_damage) {
            hokka_damage_tracker_invalidate(&r->damage_tracker);
        }
        double cg0 = renderer_wall_us();
        rasterize_scene_to_buffer(r, scroll_x, scroll_y, scale);
        double cg1 = renderer_wall_us();
        int ok = hokka_backend_present_bgra(r->backend, r->pixel_buf,
                                           hokka_backend_row_stride(r->backend), 0);
        if (ok) {
            r->cpu_buf_stale = 0;
            r->cg_fallback_frames++;
            r->fb_reason_counts[fb_code]++;
            if (r->trace_render) {
                const char *rstr = (fb_code == 5u) ? "scroll_x"
                                 : (fb_code == 3u) ? "depth_limit"
                                 : (fb_code == 4u) ? "op_limit"
                                 : (plan.unsupported_text_count > 0 && plan.unsupported_image_count > 0) ? "text_and_image"
                                 : (plan.unsupported_text_count > 0) ? "unsupported_text"
                                 : (plan.unsupported_image_count > 0) ? "unsupported_image"
                                 : "unsupported";
                double wall_tot = renderer_wall_us() - wall0;
                double cpu_tot  = renderer_cpu_us() - cpu0;
                fprintf(stderr,
                        "[hokka-trace] frame=%llu mode=%s backend=cg_fallback fallback=1 reason=%s "
                        "scroll_y=%.2f in_ops=%u out_ops=%u txt=%u img=%u compile_wall_us=%.1f "
                        "cg_raster_us=%.1f present_us=%.1f gpu_exec_us=%.1f wall_us=%.1f cpu_us=%.1f\n",
                        (unsigned long long)hokka_backend_frame_count(r->backend),
                        render_mode_name(r->render_mode), rstr, scroll_y,
                        plan.input_items, plan.op_count,
                        plan.unsupported_text_count, plan.unsupported_image_count,
                        plan.compile_wall_us, (cg1 - cg0), (wall0 + wall_tot - cg1),
                        (wgpu ? hokka_wgpu_last_gpu_exec_us(wgpu) : -1.0), wall_tot, cpu_tot);
            }
        }
        return ok;
    }

    if (!hokka_backend_can_present(r->backend)) return 0;

    HokkaDamagePlan damage_plan;
    memset(&damage_plan, 0, sizeof(damage_plan));
    int did_partial = 0;
    uint64_t upload_bytes = (uint64_t)hokka_backend_row_stride(r->backend) * (uint64_t)r->height_px;
    int64_t raster_px = (int64_t)r->width_px * (int64_t)r->height_px;
    int damage_active = (r->enable_damage && !r->use_ar_scc);

    if (damage_active) {
        if (r->cpu_buf_stale) {
            hokka_damage_tracker_invalidate(&r->damage_tracker);
            r->cpu_buf_stale = 0;
        }
        hokka_damage_analyze_scene(&r->damage_tracker, (int32_t)r->width_px, (int32_t)r->height_px,
                                   scale, scroll_x, scroll_y, 1, &damage_plan);
        if (damage_plan.is_no_op) {
            r->damage_noop_frames++;
            return 1;
        }
    }

    double t0 = renderer_wall_us();
    if (damage_active && !damage_plan.is_full_repaint) {
        rasterize_damaged_scene_to_buffer(r, scroll_x, scroll_y, scale, &damage_plan);
        did_partial = 1;
        raster_px = damage_plan.damaged_pixels;
    } else {
        rasterize_scene_to_buffer(r, scroll_x, scroll_y, scale);
    }
    double t1 = renderer_wall_us();

    int ok = 0;
    if (wgpu && damage_active && did_partial && !damage_plan.can_reuse_scroll) {
        ok = hokka_wgpu_present_pixels_damaged(wgpu, r->pixel_buf,
                                               hokka_backend_row_stride(r->backend),
                                               damage_plan.region.rects, damage_plan.region.count,
                                               &upload_bytes);
    } else if (wgpu) {
        ok = hokka_wgpu_present_pixels_damaged(wgpu, r->pixel_buf,
                                               hokka_backend_row_stride(r->backend),
                                               NULL, 0, &upload_bytes);
    } else {
        ok = hokka_backend_present_bgra(r->backend, r->pixel_buf,
                                        hokka_backend_row_stride(r->backend), 0);
    }
    if (!ok && damage_active) {
        hokka_damage_tracker_invalidate(&r->damage_tracker);
    }
    if (ok) {
        r->cg_fallback_frames++;
        r->fb_reason_counts[1]++;
        if (did_partial) r->damage_partial_frames++;
        else r->damage_full_frames++;
        r->total_upload_bytes += upload_bytes;
        r->total_raster_px += (uint64_t)raster_px;
        if (r->trace_render) {
            double wall_tot = renderer_wall_us() - wall0;
            double cpu_tot  = renderer_cpu_us() - cpu0;
            fprintf(stderr,
                    "[hokka-trace] frame=%llu mode=%s backend=cg_baseline fallback=0 reason=cg_mode "
                    "scroll_y=%.2f cg_raster_us=%.1f upload_present_us=%.1f gpu_exec_us=%.1f wall_us=%.1f cpu_us=%.1f "
                    "dmg_en=%d dmg_part=%d dmg_scroll=%d dmg_us=%.1f dmg_q=%.4f dmg_rects=%u dmg_fb=%d "
                    "raster_px=%lld upload_b=%llu\n",
                    (unsigned long long)hokka_backend_frame_count(r->backend),
                    render_mode_name(r->render_mode), scroll_y,
                    (t1 - t0), (wall0 + wall_tot - t1),
                    (wgpu ? hokka_wgpu_last_gpu_exec_us(wgpu) : -1.0), wall_tot, cpu_tot,
                    damage_active, did_partial, (int)damage_plan.can_reuse_scroll,
                    damage_plan.analysis_wall_us, damage_plan.coverage_ratio, damage_plan.region.count,
                    (int)damage_plan.fallback_reason, (long long)raster_px, (unsigned long long)upload_bytes);
        } else if (r->profile_render) {
            double t2 = renderer_wall_us();
            fprintf(stderr, "[hokka-render] frame=%llu %ux%u@%.1fx raster=%.2fms upload+present=%.2fms total=%.2fms\n",
                    (unsigned long long)hokka_backend_frame_count(r->backend), r->width_px, r->height_px, scale,
                    (t1 - t0) / 1000.0, (t2 - t1) / 1000.0, (t2 - t0) / 1000.0);
        }
    }
    return ok;
}

int hokka_renderer_draw(HokkaRenderer *r, float scroll_y, float scale) {
    return hokka_renderer_draw_at(r, 0.0f, scroll_y, scale);
}

uint64_t hokka_renderer_frame_count(const HokkaRenderer *r) {
    return r ? hokka_backend_frame_count(r->backend) : 0;
}

uint64_t hokka_renderer_gpu_ar_scc_frames(const HokkaRenderer *r) {
    return r ? r->gpu_ar_scc_frames : 0;
}

uint64_t hokka_renderer_fallback_frames(const HokkaRenderer *r) {
    return r ? r->cg_fallback_frames : 0;
}

void hokka_renderer_print_summary(const HokkaRenderer *r) {
    if (!r) return;
    fprintf(stderr,
            "[hokka-backend-summary] mode=%s total_frames=%llu gpu_ar_scc_frames=%llu cg_frames=%llu "
            "fb_disabled=%llu fb_unsupported=%llu fb_depth=%llu fb_ops=%llu fb_scroll_x=%llu "
            "cache_hits=%llu cache_misses=%llu cache_evictions=%llu cache_bytes=%llu "
            "dmg_en=%d dmg_partial=%llu dmg_full=%llu dmg_noop=%llu dmg_meta_b=%zu "
            "total_raster_px=%llu total_upload_b=%llu\n",
            render_mode_name(r->render_mode),
            (unsigned long long)hokka_renderer_frame_count(r),
            (unsigned long long)r->gpu_ar_scc_frames,
            (unsigned long long)r->cg_fallback_frames,
            (unsigned long long)r->fb_reason_counts[1],
            (unsigned long long)r->fb_reason_counts[2],
            (unsigned long long)r->fb_reason_counts[3],
            (unsigned long long)r->fb_reason_counts[4],
            (unsigned long long)r->fb_reason_counts[5],
            (unsigned long long)r->total_cache_hits,
            (unsigned long long)r->total_cache_misses,
            (unsigned long long)r->total_cache_evictions,
            (unsigned long long)r->band_cache.used_bytes,
            r->enable_damage,
            (unsigned long long)r->damage_partial_frames,
            (unsigned long long)r->damage_full_frames,
            (unsigned long long)r->damage_noop_frames,
            sizeof(HokkaDamageTracker),
            (unsigned long long)r->total_raster_px,
            (unsigned long long)r->total_upload_bytes);
    fflush(stderr);
}

void hokka_renderer_destroy(HokkaRenderer *r) {
    if (!r) return;
    hokka_renderer_clear_image_cache(r);
    ar_scc_cache_free(&r->band_cache);
    if (r->bitmap_ctx) CGContextRelease(r->bitmap_ctx);
    if (r->color_space) CGColorSpaceRelease(r->color_space);
    free(r->pixel_buf);
    hokka_backend_destroy(r->backend);
    free(r);
}
