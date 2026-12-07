// ============================================================================
// macos/wgpu_renderer.m — macOS CoreGraphics/CoreText rasterizer + wgpu_present
// ============================================================================
//
// WHY
//   Binds a macOS CAMetalLayer to Hokka's portable host bridge
//   (host/wgpu_present.c + host/scene_painter.c) and implements only the
//   7 CoreGraphics/CoreText leaf drawing callbacks [M:I9] [M:Y5] [M:0.5.2§10b].
//
// WHAT
//   1. Creates WGPUInstance + CAMetalLayer WGPUSurface and hands them to
//      hokka_wgpu_create().
//   2. Maintains the CPU BGRA8 CGBitmapContext and a bounded CGImageRef cache.
//   3. Calls hokka_paint_visible_scene() with CG/CT leaf callbacks, then
//      delegates upload, blit, bounded staging, and present to wgpu_present.
//
// WHERE
//   macos/main.m ──calls──▶ macos/wgpu_renderer.m (this file)
//                            ├──calls──▶ host/scene_painter.c (Scene IR walk)
//                            └──calls──▶ host/wgpu_present.c  (webgpu.h)
//
// INVARIANTS
//   - Strictly draw-on-demand: zero frames submitted when nothing changed.
//   - Never calls back into Goose from a WebGPU callback [M:Y8].
//
// MONOGRAPH   [M:I9] [M:Y5] [M:Y8] [M:0.5.2§10b] [M:M1c]
// ============================================================================

#import <Cocoa/Cocoa.h>
#import <CoreGraphics/CoreGraphics.h>
#import <CoreText/CoreText.h>
#import <QuartzCore/CAMetalLayer.h>

#include <stdio.h>
#include <stdlib.h>

#include "webgpu/webgpu.h"
#include "shaper.h"
#include "scene_painter.h"
#include "ar_scc.h"
#include "wgpu_present.h"
#include "wgpu_renderer.h"
#include "../core/image.h"

#define IMG_CACHE_CAP 128

typedef struct {
    uint32_t img_id;
    const uint8_t *rgba_ptr;
    uint32_t w;
    uint32_t h;
    CGImageRef cg_img;
} ImgCacheEntry;

struct HokkaRenderer {
    HokkaWgpuSurface *wgpu;
    uint32_t width_px;
    uint32_t height_px;
    uint8_t *pixel_buf;
    CGColorSpaceRef color_space;
    CGContextRef bitmap_ctx;
    ImgCacheEntry img_cache[IMG_CACHE_CAP];
    uint32_t img_cache_next;
    int profile_render;
    int use_ar_scc;
};

// Rebuilds the CPU CGBitmapContext matching `r->wgpu`'s aligned row stride.
static void rebuild_cpu_bitmap(HokkaRenderer *r, uint32_t w, uint32_t h) {
    if (w < 1) w = 1;
    if (h < 1) h = 1;
    r->width_px = w;
    r->height_px = h;

    if (r->bitmap_ctx) { CGContextRelease(r->bitmap_ctx); r->bitmap_ctx = NULL; }
    free(r->pixel_buf);
    r->pixel_buf = NULL;

    uint32_t bpr = hokka_wgpu_bytes_per_row(r->wgpu);
    size_t bytes = hokka_wgpu_frame_bytes(r->wgpu);
    if (bpr == 0 || bytes == 0) return;

    r->pixel_buf = (uint8_t *)calloc(bytes, 1);
    if (!r->color_space) r->color_space = CGColorSpaceCreateDeviceRGB();
    if (r->pixel_buf && r->color_space) {
        CGBitmapInfo bi = kCGBitmapByteOrder32Little | kCGImageAlphaPremultipliedFirst; // BGRA8
        r->bitmap_ctx = CGBitmapContextCreate(r->pixel_buf, w, h, 8, bpr, r->color_space, bi);
    }
}

HokkaRenderer *hokka_renderer_create(CAMetalLayer *metalLayer, uint32_t width_px, uint32_t height_px) {
    HokkaRenderer *r = (HokkaRenderer *)calloc(1, sizeof(HokkaRenderer));
    if (!r) return NULL;

    WGPUInstanceDescriptor idesc = WGPU_INSTANCE_DESCRIPTOR_INIT;
    WGPUInstance instance = wgpuCreateInstance(&idesc);
    if (!instance) { free(r); return NULL; }

    WGPUSurfaceSourceMetalLayer metalSrc = WGPU_SURFACE_SOURCE_METAL_LAYER_INIT;
    metalSrc.layer = (__bridge void *)metalLayer;
    WGPUSurfaceDescriptor sdesc = WGPU_SURFACE_DESCRIPTOR_INIT;
    sdesc.nextInChain = &metalSrc.chain;
    WGPUSurface surface = wgpuInstanceCreateSurface(instance, &sdesc);
    if (!surface) { wgpuInstanceRelease(instance); free(r); return NULL; }

    r->wgpu = hokka_wgpu_create(instance, surface, width_px, height_px);
    if (!r->wgpu) { free(r); return NULL; }

    r->profile_render = (getenv("HOKKA_PROFILE_RENDER") != NULL) ? 1 : 0;
    r->use_ar_scc = (getenv("HOKKA_AR_SCC") != NULL && getenv("HOKKA_AR_SCC")[0] == '1') ? 1 : 0;
    rebuild_cpu_bitmap(r, width_px, height_px);
    return r;
}

void hokka_renderer_resize(HokkaRenderer *r, uint32_t width_px, uint32_t height_px) {
    if (!r || !r->wgpu) return;
    if (width_px == r->width_px && height_px == r->height_px) return;
    hokka_wgpu_resize(r->wgpu, width_px, height_px);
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

// Returns a borrowed CGImageRef for `img_id` (cached on `r` until navigation).
static CGImageRef cached_cg_image(HokkaRenderer *r, uint32_t img_id,
                                  const uint8_t *rgba, uint32_t iw, uint32_t ih) {
    for (uint32_t i = 0; i < IMG_CACHE_CAP; i++) {
        ImgCacheEntry *e = &r->img_cache[i];
        if (e->cg_img && e->img_id == img_id && e->rgba_ptr == rgba && e->w == iw && e->h == ih) {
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
    slot->rgba_ptr = rgba;
    slot->w = iw;
    slot->h = ih;
    slot->cg_img = cgImg;
    return cgImg;
}

void hokka_renderer_clear_image_cache(HokkaRenderer *r) {
    if (!r) return;
    for (uint32_t i = 0; i < IMG_CACHE_CAP; i++) {
        if (r->img_cache[i].cg_img) {
            CGImageRelease(r->img_cache[i].cg_img);
            r->img_cache[i].cg_img = NULL;
        }
        r->img_cache[i].img_id = 0;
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

void hokka_renderer_poll(HokkaRenderer *r) {
    if (r && r->wgpu) hokka_wgpu_poll(r->wgpu);
}

uint32_t hokka_renderer_in_flight(const HokkaRenderer *r) {
    return (r && r->wgpu) ? hokka_wgpu_in_flight(r->wgpu) : 0;
}

int hokka_renderer_draw_at(HokkaRenderer *r, float scroll_x, float scroll_y, float scale) {
    if (!r || !r->wgpu || !r->pixel_buf) return 0;
    if (!hokka_wgpu_can_present(r->wgpu)) return 0;

    CFAbsoluteTime t0 = r->profile_render ? CFAbsoluteTimeGetCurrent() : 0.0;
    rasterize_scene_to_buffer(r, scroll_x, scroll_y, scale);
    CFAbsoluteTime t1 = r->profile_render ? CFAbsoluteTimeGetCurrent() : 0.0;

    int ok = hokka_wgpu_present_pixels(r->wgpu, r->pixel_buf);
    if (ok && r->profile_render) {
        CFAbsoluteTime t2 = CFAbsoluteTimeGetCurrent();
        fprintf(stderr, "[hokka-render] frame=%llu %ux%u@%.1fx raster=%.2fms upload+present=%.2fms total=%.2fms\n",
                (unsigned long long)hokka_wgpu_frame_count(r->wgpu), r->width_px, r->height_px, scale,
                (t1 - t0) * 1000.0, (t2 - t1) * 1000.0, (t2 - t0) * 1000.0);
    }
    return ok;
}

int hokka_renderer_draw(HokkaRenderer *r, float scroll_y, float scale) {
    return hokka_renderer_draw_at(r, 0.0f, scroll_y, scale);
}

uint64_t hokka_renderer_frame_count(const HokkaRenderer *r) {
    return (r && r->wgpu) ? hokka_wgpu_frame_count(r->wgpu) : 0;
}

void hokka_renderer_destroy(HokkaRenderer *r) {
    if (!r) return;
    hokka_renderer_clear_image_cache(r);
    if (r->bitmap_ctx) CGContextRelease(r->bitmap_ctx);
    if (r->color_space) CGColorSpaceRelease(r->color_space);
    free(r->pixel_buf);
    if (r->wgpu) hokka_wgpu_destroy(r->wgpu);
    free(r);
}
