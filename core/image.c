// ============================================================================
// core/image.c — Platform image decoder (libpng on Linux, ImageIO on macOS;
//                Windows lives in windows/image_win.cpp)
// ============================================================================
//
// WHY
//   Provides native image decoding for M1c <img> elements without introducing
//   a heavy third-party graphics framework [M:Y4] [M:M1c].
//
// WHAT
//   Decodes image bytes into tightly packed RGBA8 buffers stored in a fixed
//   64-slot table with explicit release via hokka_image_clear_all().
//
// WHERE
//   host / CLI / macOS shell ──calls──▶ core/image.c (this file)
//
// INVARIANTS
//   - Caps decoded image dimensions at 4096x4096 to prevent OOM bombs.
//   - Pure leaf C; never calls back into Goose [M:Y8].
//
// MONOGRAPH   [M:I1] [M:Y4] [M:Y8] [M:M1c]
// ============================================================================

#ifndef _WIN32  // Windows implementation lives in windows/image_win.cpp (WIC).

#include "image.h"

#include <stdatomic.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#define HOKKA_MAX_IMAGES 64
#define HOKKA_MAX_IMG_DIM 4096
#define HOKKA_MAX_IMG_TOTAL_BYTES (64u * 1024u * 1024u)

typedef struct {
    uint8_t *rgba;
    uint32_t w;
    uint32_t h;
} DecodedImage;

static DecodedImage g_images[HOKKA_MAX_IMAGES];
static uint32_t g_image_count = 0;
static size_t g_image_total_bytes = 0;
#ifdef __APPLE__
static _Atomic size_t g_image_reserved_bytes = 0;
#endif

size_t hokka_image_total_bytes(void) { return g_image_total_bytes; }

#ifdef __APPLE__
bool hokka_image_reserve(size_t bytes) {
    if (bytes > HOKKA_MAX_IMG_TOTAL_BYTES) return false;
    size_t reserved = atomic_load_explicit(&g_image_reserved_bytes, memory_order_relaxed);
    while (reserved <= HOKKA_MAX_IMG_TOTAL_BYTES - bytes) {
        if (atomic_compare_exchange_weak_explicit(
                &g_image_reserved_bytes, &reserved, reserved + bytes,
                memory_order_relaxed, memory_order_relaxed)) {
            return true;
        }
    }
    return false;
}

void hokka_image_release_reservation(size_t bytes) {
    if (!bytes) return;
    size_t cur = atomic_load_explicit(&g_image_reserved_bytes, memory_order_relaxed);
    while (cur > 0) {
        size_t next = (cur > bytes) ? (cur - bytes) : 0;
        if (atomic_compare_exchange_weak_explicit(
                &g_image_reserved_bytes, &cur, next,
                memory_order_relaxed, memory_order_relaxed)) {
            break;
        }
    }
}
#endif

void hokka_image_clear_all(void) {
#ifdef __APPLE__
    // Only release adopted bytes here. In-flight workers from the previous page
    // still own their reservations and return them via release after clear_all.
    hokka_image_release_reservation(g_image_total_bytes);
#endif
    for (uint32_t i = 0; i < g_image_count; i++) {
        free(g_images[i].rgba);
        g_images[i].rgba = NULL;
        g_images[i].w = 0;
        g_images[i].h = 0;
    }
    g_image_count = 0;
    g_image_total_bytes = 0;
}

const uint8_t *hokka_image_pixels(uint32_t img_id, uint32_t *out_w, uint32_t *out_h) {
    if (img_id == 0 || img_id > g_image_count) return NULL;
    const DecodedImage *im = &g_images[img_id - 1];
    if (out_w) *out_w = im->w;
    if (out_h) *out_h = im->h;
    return im->rgba;
}

#ifdef __APPLE__
#include <CoreGraphics/CoreGraphics.h>
#include <ImageIO/ImageIO.h>
#import <Foundation/Foundation.h>
#import <AppKit/AppKit.h>

// True if `data` begins (after whitespace/BOM) with an XML/SVG declaration.
static bool looks_like_svg(const uint8_t *data, size_t len) {
    size_t i = 0;
    if (len >= 3 && data[0] == 0xEF && data[1] == 0xBB && data[2] == 0xBF) i = 3; // UTF-8 BOM
    while (i < len && (data[i] == ' ' || data[i] == '\t' || data[i] == '\n' || data[i] == '\r')) i += 1;
    if (i + 5 > len) return false;
    // Skip an optional <?xml ... ?> prolog.
    if (data[i] == '<' && i + 5 <= len &&
        (data[i+1] == '?' || data[i+1] == '!' || data[i+1] == 's' || data[i+1] == 'S')) {
        // Find end of prolog or the root tag.
        size_t j = i;
        while (j + 5 <= len) {
            if (data[j] == '<' && (data[j+1] == 's' || data[j+1] == 'S') && j + 4 <= len) return true;
            j += 1;
        }
        return false;
    }
    return data[i] == '<' && (data[i+1] == 's' || data[i+1] == 'S');
}

// Rasterizes SVG bytes into a fresh RGBA buffer at the SVG's CSS-px size
// (which becomes the reported size, so layout geometry stays exact).
// NSImage is tracked off the main thread via CGImageForProposedRect (no
// lockFocus), preserving the decode-off-main ownership model [M:Y8].
static uint8_t *decode_svg_rgba(const uint8_t *data, size_t len,
                                 uint32_t *out_w, uint32_t *out_h) {
    if (!looks_like_svg(data, len)) return NULL;
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
    // GCD workers have no autorelease pool; keep NSData/NSImage lifetime explicit.
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
    uint8_t *rgba = NULL;
    size_t byte_sz = 0;
    NSImage *nsimg = NULL;
    BOOL ok = NO;
    BOOL reserved = NO;
    // NSImage retains the data via NSData wrapper for the call duration.
    NSData *nsdata = [NSData dataWithBytes:data length:len];
    if (nsdata) {
        nsimg = [[NSImage alloc] initWithData:nsdata];
        if (nsimg) {
            NSSize css = nsimg.size;
            if (css.width > 0 && css.height > 0) {
                size_t w = (size_t)(css.width + 0.5);
                size_t h = (size_t)(css.height + 0.5);
                byte_sz = w * h * 4;
                if (w > 0 && h > 0 && w <= HOKKA_MAX_IMG_DIM && h <= HOKKA_MAX_IMG_DIM &&
                    byte_sz <= HOKKA_MAX_IMG_TOTAL_BYTES && hokka_image_reserve(byte_sz)) {
                    reserved = YES;
                    NSRect proposed = NSMakeRect(0, 0, css.width, css.height);
                    // NSImage owns this CGImage; the caller must not release it.
                    CGImageRef cg = [nsimg CGImageForProposedRect:&proposed context:nil hints:nil];
                    rgba = cg ? (uint8_t *)calloc(byte_sz, 1) : NULL;
                    if (rgba) {
                        CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
                        CGContextRef ctx = cs ? CGBitmapContextCreate(
                            rgba, w, h, 8, w * 4, cs,
                            kCGImageAlphaPremultipliedLast | kCGBitmapByteOrder32Big) : NULL;
                        if (cs) CGColorSpaceRelease(cs);
                        if (ctx) {
                            CGContextDrawImage(ctx, CGRectMake(0, 0, (CGFloat)w, (CGFloat)h), cg);
                            CGContextRelease(ctx);
                            *out_w = (uint32_t)w;
                            *out_h = (uint32_t)h;
                            ok = YES;
                        }
                    }
                }
            }
        }
    }
    if (!ok) {
        free(rgba);
        if (reserved) hokka_image_release_reservation(byte_sz);
        rgba = NULL;
    }
    [nsimg release];
    [pool drain];
    return rgba;
#pragma clang diagnostic pop
}

// Decodes to a fresh premultiplied RGBA buffer. Touches no engine/table state, so any thread may call it.
uint8_t *hokka_image_decode_rgba(const uint8_t *data, size_t len,
                                 uint32_t *out_w, uint32_t *out_h) {
    if (!data || len == 0) return NULL;
    CFDataRef cfdata = CFDataCreateWithBytesNoCopy(kCFAllocatorDefault, data, (CFIndex)len, kCFAllocatorNull);
    if (!cfdata) return NULL;
    CGImageSourceRef src = CGImageSourceCreateWithData(cfdata, NULL);
    CFRelease(cfdata);
    if (!src) return decode_svg_rgba(data, len, out_w, out_h);
    CGImageRef img = CGImageSourceCreateImageAtIndex(src, 0, NULL);
    CFRelease(src);
    if (!img) return decode_svg_rgba(data, len, out_w, out_h);

    size_t w = CGImageGetWidth(img);
    size_t h = CGImageGetHeight(img);
    size_t byte_sz = w * h * 4;
    if (w == 0 || h == 0 || w > HOKKA_MAX_IMG_DIM || h > HOKKA_MAX_IMG_DIM ||
        byte_sz > HOKKA_MAX_IMG_TOTAL_BYTES) {
        CGImageRelease(img);
        return NULL;
    }
    // Reserve before allocation so concurrent workers cannot each spend the whole budget.
    if (!hokka_image_reserve(byte_sz)) { CGImageRelease(img); return NULL; }

    uint8_t *rgba = (uint8_t *)calloc(byte_sz, 1);
    if (!rgba) { hokka_image_release_reservation(byte_sz); CGImageRelease(img); return NULL; }
    CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
    CGContextRef ctx = CGBitmapContextCreate(
        rgba, w, h, 8, w * 4, cs,
        kCGImageAlphaPremultipliedLast | kCGBitmapByteOrder32Big);
    CGColorSpaceRelease(cs);
    if (!ctx) { free(rgba); hokka_image_release_reservation(byte_sz); CGImageRelease(img); return NULL; } // never adopt a blank buffer
    CGContextDrawImage(ctx, CGRectMake(0, 0, (CGFloat)w, (CGFloat)h), img);
    CGContextRelease(ctx);
    CGImageRelease(img);
    *out_w = (uint32_t)w;
    *out_h = (uint32_t)h;
    return rgba;
}

// Takes ownership of `rgba` on the owner thread, enforcing count and byte budgets. Frees it on refusal.
uint32_t hokka_image_adopt(uint8_t *rgba, uint32_t w, uint32_t h) {
    size_t byte_sz = (size_t)w * h * 4;
    if (!rgba || g_image_count >= HOKKA_MAX_IMAGES ||
        g_image_total_bytes + byte_sz > HOKKA_MAX_IMG_TOTAL_BYTES) {
        if (rgba) hokka_image_release_reservation(byte_sz);
        free(rgba);
        return 0;
    }
    g_images[g_image_count].rgba = rgba;
    g_images[g_image_count].w = w;
    g_images[g_image_count].h = h;
    g_image_count += 1;
    g_image_total_bytes += byte_sz;
    return g_image_count;
}

uint32_t hokka_image_decode_bytes(const uint8_t *data, size_t len,
                                  uint32_t *out_w, uint32_t *out_h) {
    uint32_t w = 0, h = 0;
    uint8_t *rgba = hokka_image_decode_rgba(data, len, &w, &h);
    uint32_t id = rgba ? hokka_image_adopt(rgba, w, h) : 0;
    if (id && out_w) *out_w = w;
    if (id && out_h) *out_h = h;
    return id;
}

#elif defined(HOKKA_USE_LIBPNG)
#include <png.h>

uint32_t hokka_image_decode_bytes(const uint8_t *data, size_t len,
                                  uint32_t *out_w, uint32_t *out_h) {
    if (!data || len < 8 || g_image_count >= HOKKA_MAX_IMAGES) return 0;
    png_image pi;
    memset(&pi, 0, sizeof(pi));
    pi.version = PNG_IMAGE_VERSION;
    if (!png_image_begin_read_from_memory(&pi, data, len)) return 0;
    if (pi.width == 0 || pi.height == 0 || pi.width > HOKKA_MAX_IMG_DIM || pi.height > HOKKA_MAX_IMG_DIM) {
        png_image_free(&pi);
        return 0;
    }
    pi.format = PNG_FORMAT_RGBA;
    size_t sz = PNG_IMAGE_SIZE(pi);
    if (sz == 0 || g_image_total_bytes + sz > HOKKA_MAX_IMG_TOTAL_BYTES) {
        png_image_free(&pi);
        return 0;
    }
    uint8_t *rgba = (uint8_t *)malloc(sz);
    if (!rgba) { png_image_free(&pi); return 0; }
    if (!png_image_finish_read(&pi, NULL, rgba, 0, NULL)) {
        free(rgba);
        return 0;
    }
    g_images[g_image_count].rgba = rgba;
    g_images[g_image_count].w = pi.width;
    g_images[g_image_count].h = pi.height;
    g_image_count += 1;
    g_image_total_bytes += sz;
    if (out_w) *out_w = pi.width;
    if (out_h) *out_h = pi.height;
    return g_image_count;
}

#else

uint32_t hokka_image_decode_bytes(const uint8_t *data, size_t len,
                                  uint32_t *out_w, uint32_t *out_h) {
    (void)data; (void)len; (void)out_w; (void)out_h;
    return 0;
}

#endif

#endif  // !_WIN32
