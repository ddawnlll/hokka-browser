// ============================================================================
// core/image.c — Platform image decoder (libpng+libjpeg on Linux, ImageIO on
//                macOS; Windows lives in windows/image_win.cpp)
// ============================================================================
//
// WHY
//   Provides native image decoding for M1c <img> elements without introducing
//   a heavy third-party graphics framework [M:Y4] [M:M1c].
//
// WHAT
//   Decodes image bytes into tightly packed RGBA8 buffers stored in a fixed
//   64-slot table with explicit release via hokka_image_clear_all(). One
//   ledger distinguishes retained bytes from transient decode buffers.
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
// Published mirrors are read by memory samplers on another thread; table
// mutation itself stays on the engine thread.
static _Atomic uint64_t g_image_resident_bytes = 0;
static _Atomic uint64_t g_image_resident_peak_bytes = 0;
static _Atomic uint32_t g_image_count_published = 0;
// Transient decode accounting. Kept atomic because macOS/Windows decode on
// worker threads while the engine thread adopts [M:Y8].
static _Atomic uint64_t g_image_inflight_bytes = 0;
static _Atomic uint64_t g_image_inflight_peak_bytes = 0;
static _Atomic uint64_t g_image_owned_peak_bytes = 0;
static _Atomic uint64_t g_image_total_decoded_bytes = 0;
static _Atomic uint64_t g_image_total_encoded_bytes = 0;
static _Atomic uint32_t g_image_decode_count = 0;
static _Atomic uint32_t g_image_decode_failures = 0;
static _Atomic uint32_t g_image_budget_rejections = 0;
// Decode workers record their own budget outcome; a global counter cannot
// distinguish one worker's refusal from another worker's real failure.
static _Thread_local bool tls_budget_rejected = false;
#ifdef __APPLE__
static _Atomic size_t g_image_reserved_bytes = 0;
#endif

size_t hokka_image_total_bytes(void) {
    return (size_t)atomic_load_explicit(&g_image_resident_bytes, memory_order_relaxed);
}

// Raises `*peak` to `value` without lowering it.
static void raise_peak(_Atomic uint64_t *peak, uint64_t value) {
    uint64_t cur = atomic_load_explicit(peak, memory_order_relaxed);
    while (value > cur &&
           !atomic_compare_exchange_weak_explicit(peak, &cur, value,
               memory_order_relaxed, memory_order_relaxed)) {
    }
}

// Records one decoded buffer entering the transient (not-yet-adopted) set.
static void stats_pending_add(size_t bytes) {
    uint64_t inflight = atomic_fetch_add_explicit(
        &g_image_inflight_bytes, bytes, memory_order_relaxed) + bytes;
    raise_peak(&g_image_inflight_peak_bytes, inflight);
    raise_peak(&g_image_owned_peak_bytes,
               atomic_load_explicit(&g_image_resident_bytes, memory_order_relaxed) + inflight);
}

// Removes one decoded buffer from the transient set (adopt, discard, or failure).
static void stats_pending_sub(size_t bytes) {
    atomic_fetch_sub_explicit(&g_image_inflight_bytes, bytes, memory_order_relaxed);
}

// Records a decoded RGBA buffer becoming resident in the image table.
static void stats_adopted(size_t bytes) {
    stats_pending_sub(bytes);
    g_image_total_bytes += bytes;
    uint64_t resident = atomic_fetch_add_explicit(
        &g_image_resident_bytes, bytes, memory_order_relaxed) + bytes;
    raise_peak(&g_image_resident_peak_bytes, resident);
    raise_peak(&g_image_owned_peak_bytes,
               resident +
               atomic_load_explicit(&g_image_inflight_bytes, memory_order_relaxed));
}

// Records a decoder attempt and its outcome.
static void stats_encoded(size_t bytes) {
    atomic_fetch_add_explicit(&g_image_total_encoded_bytes, bytes, memory_order_relaxed);
}
static void stats_decoded(size_t bytes) {
    atomic_fetch_add_explicit(&g_image_total_decoded_bytes, bytes, memory_order_relaxed);
    atomic_fetch_add_explicit(&g_image_decode_count, 1u, memory_order_relaxed);
}
static void stats_failed(void) {
    atomic_fetch_add_explicit(&g_image_decode_failures, 1u, memory_order_relaxed);
}
static void stats_budget_rejected(void) {
    atomic_fetch_add_explicit(&g_image_budget_rejections, 1u, memory_order_relaxed);
}

// Copies the single image ledger snapshot; no second accounting structure exists.
// shortcut: libpng/libjpeg internal scratch is outside this ledger; host RSS
// samples bound it. Add allocator hooks only if exact scratch becomes required.
void hokka_image_stats(HokkaImageStats *out) {
    if (!out) return;
    out->table_count = atomic_load_explicit(&g_image_count_published, memory_order_relaxed);
    out->table_capacity = HOKKA_MAX_IMAGES;
    out->max_dimension = HOKKA_MAX_IMG_DIM;
    out->decode_count = atomic_load_explicit(&g_image_decode_count, memory_order_relaxed);
    out->decode_failures = atomic_load_explicit(&g_image_decode_failures, memory_order_relaxed);
    out->budget_rejections = atomic_load_explicit(&g_image_budget_rejections, memory_order_relaxed);
    out->resident_bytes =
        atomic_load_explicit(&g_image_resident_bytes, memory_order_relaxed);
    out->resident_peak_bytes =
        atomic_load_explicit(&g_image_resident_peak_bytes, memory_order_relaxed);
    out->inflight_bytes = atomic_load_explicit(&g_image_inflight_bytes, memory_order_relaxed);
    out->inflight_peak_bytes =
        atomic_load_explicit(&g_image_inflight_peak_bytes, memory_order_relaxed);
    out->owned_peak_bytes =
        atomic_load_explicit(&g_image_owned_peak_bytes, memory_order_relaxed);
    out->total_decoded_bytes =
        atomic_load_explicit(&g_image_total_decoded_bytes, memory_order_relaxed);
    out->total_encoded_bytes =
        atomic_load_explicit(&g_image_total_encoded_bytes, memory_order_relaxed);
#ifdef __APPLE__
    out->reserved_bytes =
        atomic_load_explicit(&g_image_reserved_bytes, memory_order_relaxed);
#else
    out->reserved_bytes = 0;
#endif
    out->budget_bytes = HOKKA_MAX_IMG_TOTAL_BYTES;
}

// Returns decoded dimensions and RGBA bytes for one adopted image.
bool hokka_image_entry(uint32_t img_id, uint32_t *out_w, uint32_t *out_h,
                       uint64_t *out_bytes) {
    if (img_id == 0 || img_id > g_image_count) return false;
    const DecodedImage *im = &g_images[img_id - 1];
    if (out_w) *out_w = im->w;
    if (out_h) *out_h = im->h;
    if (out_bytes) *out_bytes = (uint64_t)im->w * im->h * 4u;
    return true;
}

// Frees a decoded buffer that will never be adopted (navigation cancellation).
void hokka_image_discard(uint8_t *rgba, uint32_t w, uint32_t h) {
    if (!rgba) return;
    stats_pending_sub((size_t)w * h * 4);
    free(rgba);
}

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
    atomic_store_explicit(&g_image_count_published, 0, memory_order_relaxed);
    atomic_store_explicit(&g_image_resident_bytes, 0, memory_order_relaxed);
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
                if (w > 0 && h > 0 && w <= HOKKA_MAX_IMG_DIM && h <= HOKKA_MAX_IMG_DIM) {
                    if (byte_sz > HOKKA_MAX_IMG_TOTAL_BYTES || !hokka_image_reserve(byte_sz)) {
                        stats_budget_rejected();
                        tls_budget_rejected = true;
                    } else {
                        reserved = YES;
                        NSRect proposed = NSMakeRect(0, 0, css.width, css.height);
                        // NSImage owns this CGImage; the caller must not release it.
                        CGImageRef cg = [nsimg CGImageForProposedRect:&proposed context:nil hints:nil];
                        rgba = cg ? (uint8_t *)calloc(byte_sz, 1) : NULL;
                        if (rgba) {
                            stats_pending_add(byte_sz);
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
    }
    if (!ok) {
        if (rgba) stats_pending_sub(byte_sz);
        free(rgba);
        if (reserved) hokka_image_release_reservation(byte_sz);
        rgba = NULL;
    }
    [nsimg release];
    [pool drain];
    return rgba;
#pragma clang diagnostic pop
}

// Decodes to a fresh premultiplied RGBA buffer via ImageIO, falling back to SVG.
// Touches no engine/table state, so any thread may call it.
static uint8_t *decode_imageio_or_svg(const uint8_t *data, size_t len,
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
    if (!hokka_image_reserve(byte_sz)) {
        stats_budget_rejected();
        tls_budget_rejected = true;
        CGImageRelease(img);
        return NULL;
    }

    uint8_t *rgba = (uint8_t *)calloc(byte_sz, 1);
    if (!rgba) { hokka_image_release_reservation(byte_sz); CGImageRelease(img); return NULL; }
    stats_pending_add(byte_sz);
    CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
    CGContextRef ctx = CGBitmapContextCreate(
        rgba, w, h, 8, w * 4, cs,
        kCGImageAlphaPremultipliedLast | kCGBitmapByteOrder32Big);
    CGColorSpaceRelease(cs);
    if (!ctx) { // never adopt a blank buffer
        stats_pending_sub(byte_sz);
        free(rgba);
        hokka_image_release_reservation(byte_sz);
        CGImageRelease(img);
        return NULL;
    }
    CGContextDrawImage(ctx, CGRectMake(0, 0, (CGFloat)w, (CGFloat)h), img);
    CGContextRelease(ctx);
    CGImageRelease(img);
    *out_w = (uint32_t)w;
    *out_h = (uint32_t)h;
    return rgba;
}

// Public decode entry: records one encoded submission and its outcome.
uint8_t *hokka_image_decode_rgba(const uint8_t *data, size_t len,
                                 uint32_t *out_w, uint32_t *out_h) {
    if (!data || len == 0) { stats_failed(); return NULL; }
    stats_encoded(len);
    tls_budget_rejected = false;
    uint8_t *rgba = decode_imageio_or_svg(data, len, out_w, out_h);
    if (!rgba) {
        // A reservation refusal is a budget outcome, not a decoder failure.
        if (!tls_budget_rejected) stats_failed();
        return NULL;
    }
    stats_decoded((size_t)(*out_w) * (*out_h) * 4);
    return rgba;
}

// Takes ownership of `rgba` on the owner thread, enforcing count and byte budgets. Frees it on refusal.
uint32_t hokka_image_adopt(uint8_t *rgba, uint32_t w, uint32_t h) {
    size_t byte_sz = (size_t)w * h * 4;
    if (!rgba || g_image_count >= HOKKA_MAX_IMAGES ||
        g_image_total_bytes + byte_sz > HOKKA_MAX_IMG_TOTAL_BYTES) {
        if (rgba) {
            stats_budget_rejected();
            stats_pending_sub(byte_sz);
            hokka_image_release_reservation(byte_sz);
            free(rgba);
        }
        return 0;
    }
    g_images[g_image_count].rgba = rgba;
    g_images[g_image_count].w = w;
    g_images[g_image_count].h = h;
    g_image_count += 1;
    atomic_fetch_add_explicit(&g_image_count_published, 1u, memory_order_relaxed);
    stats_adopted(byte_sz);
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

#else  // Linux/BSD: libpng + optional libjpeg-turbo.

#if defined(HOKKA_USE_LIBPNG)
#include <png.h>
#endif
#if defined(HOKKA_USE_LIBJPEG)
#include <jpeglib.h>
#include <setjmp.h>
#endif

// Decoder outcome: failure means no pixels; budget means pixels were possible
// but would exceed the shared reservation, so nothing was allocated.
typedef enum {
    DECODE_OK = 0,
    DECODE_FAILED = 1,
    DECODE_BUDGET = 2,
} DecodeStatus;

#if defined(HOKKA_USE_LIBPNG)
// True for the 8-byte PNG signature.
static bool image_is_png(const uint8_t *data, size_t len) {
    static const uint8_t sig[8] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
    return len >= 8 && memcmp(data, sig, 8) == 0;
}

// Decodes a PNG into a fresh RGBA8 buffer. No engine/table state is touched.
static DecodeStatus decode_png_rgba(const uint8_t *data, size_t len,
                                    uint8_t **out_rgba, uint32_t *out_w, uint32_t *out_h) {
    png_image pi;
    memset(&pi, 0, sizeof(pi));
    pi.version = PNG_IMAGE_VERSION;
    if (!png_image_begin_read_from_memory(&pi, data, len)) return DECODE_FAILED;
    if (pi.width == 0 || pi.height == 0 ||
        pi.width > HOKKA_MAX_IMG_DIM || pi.height > HOKKA_MAX_IMG_DIM) {
        png_image_free(&pi);
        return DECODE_FAILED;
    }
    pi.format = PNG_FORMAT_RGBA;
    size_t sz = PNG_IMAGE_SIZE(pi);
    if (sz == 0) { png_image_free(&pi); return DECODE_FAILED; }
    if (g_image_total_bytes + sz > HOKKA_MAX_IMG_TOTAL_BYTES) {
        png_image_free(&pi);
        return DECODE_BUDGET;
    }
    uint8_t *rgba = (uint8_t *)malloc(sz);
    if (!rgba) { png_image_free(&pi); return DECODE_FAILED; }
    stats_pending_add(sz);
    if (!png_image_finish_read(&pi, NULL, rgba, 0, NULL)) {
        stats_pending_sub(sz);
        free(rgba);
        png_image_free(&pi);
        return DECODE_FAILED;
    }
    uint32_t w = pi.width, h = pi.height;
    png_image_free(&pi);
    *out_rgba = rgba;
    *out_w = w;
    *out_h = h;
    return DECODE_OK;
}
#endif

#if defined(HOKKA_USE_LIBJPEG)
// True for a JPEG SOI marker.
static bool image_is_jpeg(const uint8_t *data, size_t len) {
    return len >= 3 && data[0] == 0xFF && data[1] == 0xD8 && data[2] == 0xFF;
}

// libjpeg reports errors through longjmp; keep that jump inside this leaf decoder.
typedef struct {
    struct jpeg_error_mgr pub;
    jmp_buf jump;
} HokkaJpegError;

// Aborts the current libjpeg call without unwinding into Goose [M:Y8].
static void jpeg_error_longjmp(j_common_ptr cinfo) {
    HokkaJpegError *err = (HokkaJpegError *)cinfo->err;
    longjmp(err->jump, 1);
}

// Decodes a JPEG into tightly packed RGBA8 at the source dimensions.
static DecodeStatus decode_jpeg_rgba(const uint8_t *data, size_t len,
                                     uint8_t **out_rgba, uint32_t *out_w, uint32_t *out_h) {
    struct jpeg_decompress_struct cinfo;
    HokkaJpegError jerr;
    uint8_t *volatile rgba = NULL;
    volatile size_t rgba_bytes = 0;

    memset(&cinfo, 0, sizeof(cinfo));
    cinfo.err = jpeg_std_error(&jerr.pub);
    jerr.pub.error_exit = jpeg_error_longjmp;
    if (setjmp(jerr.jump)) {
        if (rgba) { stats_pending_sub(rgba_bytes); free(rgba); }
        jpeg_destroy_decompress(&cinfo);
        return DECODE_FAILED;
    }

    jpeg_create_decompress(&cinfo);
    jpeg_mem_src(&cinfo, (unsigned char *)data, (unsigned long)len);
    if (jpeg_read_header(&cinfo, TRUE) != JPEG_HEADER_OK) {
        jpeg_destroy_decompress(&cinfo);
        return DECODE_FAILED;
    }
    cinfo.out_color_space = JCS_RGB;
    size_t w = cinfo.image_width;
    size_t h = cinfo.image_height;
    if (w == 0 || h == 0 || w > HOKKA_MAX_IMG_DIM || h > HOKKA_MAX_IMG_DIM) {
        jpeg_destroy_decompress(&cinfo);
        return DECODE_FAILED;
    }
    rgba_bytes = w * h * 4;
    if (g_image_total_bytes + rgba_bytes > HOKKA_MAX_IMG_TOTAL_BYTES) {
        jpeg_destroy_decompress(&cinfo);
        return DECODE_BUDGET;
    }
    if (!jpeg_start_decompress(&cinfo)) {
        jpeg_destroy_decompress(&cinfo);
        return DECODE_FAILED;
    }
    rgba = (uint8_t *)malloc(rgba_bytes);
    if (!rgba) {
        jpeg_destroy_decompress(&cinfo);
        return DECODE_FAILED;
    }
    stats_pending_add(rgba_bytes);

    size_t row_stride = (size_t)cinfo.output_width * cinfo.output_components;
    JSAMPARRAY row = (*cinfo.mem->alloc_sarray)(
        (j_common_ptr)&cinfo, JPOOL_IMAGE, (JDIMENSION)row_stride, 1);
    if (!row) {
        stats_pending_sub(rgba_bytes);
        free(rgba);
        jpeg_destroy_decompress(&cinfo);
        return DECODE_FAILED;
    }
    while (cinfo.output_scanline < cinfo.output_height) {
        if (jpeg_read_scanlines(&cinfo, row, 1) != 1) {
            stats_pending_sub(rgba_bytes);
            free(rgba);
            jpeg_destroy_decompress(&cinfo);
            return DECODE_FAILED;
        }
        const uint8_t *src = row[0];
        // jpeg_read_scanlines advanced output_scanline; write the row just read.
        uint8_t *dst = rgba + ((size_t)cinfo.output_scanline - 1) *
                              (size_t)cinfo.output_width * 4;
        for (size_t x = 0; x < cinfo.output_width; x++) {
            dst[x * 4 + 0] = src[x * 3 + 0];
            dst[x * 4 + 1] = src[x * 3 + 1];
            dst[x * 4 + 2] = src[x * 3 + 2];
            dst[x * 4 + 3] = 255;
        }
    }
    jpeg_finish_decompress(&cinfo);
    jpeg_destroy_decompress(&cinfo);
    *out_rgba = rgba;
    *out_w = (uint32_t)w;
    *out_h = (uint32_t)h;
    return DECODE_OK;
}
#endif

// Decodes PNG/JPEG bytes and adopts the result into the bounded table.
uint32_t hokka_image_decode_bytes(const uint8_t *data, size_t len,
                                  uint32_t *out_w, uint32_t *out_h) {
    if (!data || len < 8) { stats_failed(); return 0; }
    stats_encoded(len);
    if (g_image_count >= HOKKA_MAX_IMAGES) { stats_budget_rejected(); return 0; }

    uint8_t *rgba = NULL;
    uint32_t w = 0, h = 0;
    DecodeStatus status = DECODE_FAILED;
#if defined(HOKKA_USE_LIBPNG)
    if (image_is_png(data, len)) {
        status = decode_png_rgba(data, len, &rgba, &w, &h);
    }
#endif
#if defined(HOKKA_USE_LIBJPEG)
    if (status == DECODE_FAILED && image_is_jpeg(data, len)) {
        status = decode_jpeg_rgba(data, len, &rgba, &w, &h);
    }
#endif
    if (status == DECODE_BUDGET) { stats_budget_rejected(); return 0; }
    if (status != DECODE_OK || !rgba) { stats_failed(); return 0; }

    size_t sz = (size_t)w * h * 4;
    if (g_image_total_bytes + sz > HOKKA_MAX_IMG_TOTAL_BYTES) {
        stats_budget_rejected();
        stats_pending_sub(sz);
        free(rgba);
        return 0;
    }
    stats_decoded(sz);
    g_images[g_image_count].rgba = rgba;
    g_images[g_image_count].w = w;
    g_images[g_image_count].h = h;
    g_image_count += 1;
    atomic_fetch_add_explicit(&g_image_count_published, 1u, memory_order_relaxed);
    stats_adopted(sz);
    if (out_w) *out_w = w;
    if (out_h) *out_h = h;
    return g_image_count;
}

#endif

#endif  // !_WIN32
