// ============================================================================
// src/engine/images/decoder.c — Platform image decoder (libpng+libjpeg on Linux, ImageIO on
//                macOS; Windows lives in windows/image_win.cpp)
// ============================================================================
//
// WHY
//   Provides native image decoding for M1c <img> elements without introducing
//   a heavy third-party graphics framework [M:Y4] [M:M1c].
//
// WHAT
//   Probes intrinsic dimensions from headers, then decodes PNG/JPEG into
//   tightly packed RGBA8 buffers at the requested display size. JPEG uses
//   libjpeg DCT scaling before a box resample; PNG falls back to a bounded
//   full decode because libpng has no arbitrary scaled-decode API. Buffers
//   live in a fixed 128-slot table with explicit release, and one ledger
//   distinguishes retained bytes from transient decode buffers.
//
// WHERE
//   host / CLI / macOS shell ──calls──▶ core/image.c (this file)
//
// INVARIANTS
//   - Caps decoded image dimensions at 4096x4096 to prevent OOM bombs.
//   - Never upscales beyond intrinsic dimensions.
//   - EXIF orientation is applied to JPEG output and probe dimensions.
//   - Pure leaf C; never calls back into Goose [M:Y8].
//
// MONOGRAPH   [M:I1] [M:Y4] [M:Y8] [M:M1c]
// ============================================================================

#ifndef _WIN32  // Windows implementation lives in windows/image_win.cpp (WIC).

#include "decoder.h"

#include <pthread.h>
#include <stdatomic.h>
#include <math.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#define HOKKA_MAX_IMAGES 128
#define HOKKA_MAX_IMG_DIM 4096
#define HOKKA_MAX_IMG_TOTAL_BYTES (64u * 1024u * 1024u)
#define HOKKA_IMG_QUEUE_BUDGET (16u * 1024u * 1024u)

#if defined(__APPLE__) && defined(__aarch64__)
#define HOKKA_UMA_UNIFIED 1
#else
#define HOKKA_UMA_UNIFIED 0
#endif

typedef struct {
    _Atomic uint32_t refs;
    uint8_t *rgba;
    size_t bytes;
} ImageBacking;

typedef struct {
    ImageBacking *backing;
    uint32_t w;
    uint32_t h;
    uint64_t generation;
} DecodedImage;

static DecodedImage g_images[HOKKA_MAX_IMAGES];
static uint32_t g_image_count = 0;
static uint64_t g_image_next_generation = 1;
static size_t g_image_total_bytes = 0;
// Published mirrors are read by memory samplers on another thread; table
// mutation itself stays on the engine thread.
static _Atomic uint64_t g_image_resident_bytes = 0;
static _Atomic uint64_t g_image_resident_peak_bytes = 0;
static _Atomic uint32_t g_image_resident_count = 0;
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
static _Atomic uint64_t g_image_encoded_inflight = 0;
static _Atomic uint64_t g_image_encoded_peak = 0;
static _Atomic uint64_t g_image_scratch_inflight = 0;
static _Atomic uint64_t g_image_scratch_peak = 0;
static _Atomic uint64_t g_image_staging_bytes = 0;
static _Atomic uint64_t g_image_staging_peak = 0;
static _Atomic uint64_t g_image_freed_bytes = 0;
static _Atomic uint32_t g_image_queue_waits = 0;
static _Atomic size_t g_image_reserved_bytes = 0;
#ifdef __APPLE__
// Decode workers record their own budget outcome; a global counter cannot
// distinguish one worker's refusal from another worker's real failure.
static _Thread_local bool tls_budget_rejected = false;
#endif

static pthread_mutex_t g_queue_mu = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t g_queue_cv = PTHREAD_COND_INITIALIZER;
static size_t g_queue_bytes = 0;
static uint32_t g_queue_active = 0;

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

// Updates `owned_peak_bytes` from current resident + transient + (non-UMA) staging.
static void update_owned_peak(void) {
    uint64_t resident = atomic_load_explicit(&g_image_resident_bytes, memory_order_relaxed);
    uint64_t inflight = atomic_load_explicit(&g_image_inflight_bytes, memory_order_relaxed);
    uint64_t scratch = atomic_load_explicit(&g_image_scratch_inflight, memory_order_relaxed);
    uint64_t staging = HOKKA_UMA_UNIFIED ? 0 :
        atomic_load_explicit(&g_image_staging_bytes, memory_order_relaxed);
    raise_peak(&g_image_owned_peak_bytes, resident + inflight + scratch + staging);
}

// Records one decoded buffer entering the transient (not-yet-adopted) set.
static void stats_pending_add(size_t bytes) {
    uint64_t inflight = atomic_fetch_add_explicit(
        &g_image_inflight_bytes, bytes, memory_order_relaxed) + bytes;
    raise_peak(&g_image_inflight_peak_bytes, inflight);
    update_owned_peak();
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
    update_owned_peak();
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

static void track_atomic_delta(_Atomic uint64_t *cur, _Atomic uint64_t *peak, int64_t delta) {
    if (delta > 0) {
        uint64_t v = atomic_fetch_add_explicit(cur, (uint64_t)delta, memory_order_relaxed) +
                     (uint64_t)delta;
        if (peak) raise_peak(peak, v);
    } else if (delta < 0) {
        uint64_t sub = (uint64_t)(-delta);
        uint64_t old = atomic_load_explicit(cur, memory_order_relaxed);
        while (old > 0) {
            uint64_t next = (old > sub) ? (old - sub) : 0;
            if (atomic_compare_exchange_weak_explicit(
                    cur, &old, next, memory_order_relaxed, memory_order_relaxed)) {
                break;
            }
        }
    }
}

void hokka_image_track_encoded(int64_t delta) {
    track_atomic_delta(&g_image_encoded_inflight, &g_image_encoded_peak, delta);
}

void hokka_image_track_scratch(int64_t delta) {
    track_atomic_delta(&g_image_scratch_inflight, &g_image_scratch_peak, delta);
    if (delta > 0) update_owned_peak();
}

void hokka_image_track_staging(int64_t delta) {
    track_atomic_delta(&g_image_staging_bytes, &g_image_staging_peak, delta);
    if (delta > 0 && !HOKKA_UMA_UNIFIED) update_owned_peak();
}

bool hokka_image_queue_acquire(size_t est_bytes, const volatile int *cancel) {
    size_t cost = est_bytes ? est_bytes : (512u * 1024u);
    pthread_mutex_lock(&g_queue_mu);
    // Allow 1 active decode even if `cost > HOKKA_IMG_QUEUE_BUDGET` so large images never deadlock.
    while (g_queue_active > 0 && g_queue_bytes + cost > HOKKA_IMG_QUEUE_BUDGET) {
        if (cancel && *cancel) {
            pthread_mutex_unlock(&g_queue_mu);
            return false;
        }
        atomic_fetch_add_explicit(&g_image_queue_waits, 1u, memory_order_relaxed);
        pthread_cond_wait(&g_queue_cv, &g_queue_mu);
    }
    if (cancel && *cancel) {
        pthread_mutex_unlock(&g_queue_mu);
        return false;
    }
    g_queue_bytes += cost;
    g_queue_active += 1;
    pthread_mutex_unlock(&g_queue_mu);
    return true;
}

void hokka_image_queue_release(size_t est_bytes) {
    size_t cost = est_bytes ? est_bytes : (512u * 1024u);
    pthread_mutex_lock(&g_queue_mu);
    g_queue_bytes = (g_queue_bytes > cost) ? (g_queue_bytes - cost) : 0;
    if (g_queue_active > 0) g_queue_active -= 1;
    pthread_cond_broadcast(&g_queue_cv);
    pthread_mutex_unlock(&g_queue_mu);
}

// Copies the single image ledger snapshot; no second accounting structure exists.
void hokka_image_stats(HokkaImageStats *out) {
    if (!out) return;
    out->table_count = atomic_load_explicit(&g_image_resident_count, memory_order_relaxed);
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
    out->reserved_bytes =
        atomic_load_explicit(&g_image_reserved_bytes, memory_order_relaxed);
    out->budget_bytes = HOKKA_MAX_IMG_TOTAL_BYTES;
    out->encoded_inflight_bytes =
        atomic_load_explicit(&g_image_encoded_inflight, memory_order_relaxed);
    out->encoded_peak_bytes =
        atomic_load_explicit(&g_image_encoded_peak, memory_order_relaxed);
    out->scratch_inflight_bytes =
        atomic_load_explicit(&g_image_scratch_inflight, memory_order_relaxed);
    out->scratch_peak_bytes =
        atomic_load_explicit(&g_image_scratch_peak, memory_order_relaxed);
    out->staging_bytes =
        atomic_load_explicit(&g_image_staging_bytes, memory_order_relaxed);
    out->staging_peak_bytes =
        atomic_load_explicit(&g_image_staging_peak, memory_order_relaxed);
    out->freed_bytes =
        atomic_load_explicit(&g_image_freed_bytes, memory_order_relaxed);
    out->queue_waits =
        atomic_load_explicit(&g_image_queue_waits, memory_order_relaxed);
    out->uma_unified = HOKKA_UMA_UNIFIED;
}

static ImageBacking *backing_create(uint8_t *rgba, size_t bytes) {
    ImageBacking *b = (ImageBacking *)malloc(sizeof(ImageBacking));
    if (!b) return NULL;
    atomic_init(&b->refs, 1u);
    b->rgba = rgba;
    b->bytes = bytes;
    return b;
}

static void backing_release(ImageBacking *b) {
    if (!b) return;
    if (atomic_fetch_sub_explicit(&b->refs, 1u, memory_order_acq_rel) == 1u) {
        free(b->rgba);
        free(b);
    }
}

// Frees a decoded buffer that will never be adopted (navigation cancellation).
void hokka_image_discard(uint8_t *rgba, uint32_t w, uint32_t h) {
    if (!rgba) return;
    size_t bytes = (size_t)w * h * 4;
    stats_pending_sub(bytes);
    atomic_fetch_add_explicit(&g_image_freed_bytes, bytes, memory_order_relaxed);
    free(rgba);
}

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

void hokka_image_clear_all(void) {
    // Only release adopted bytes here. In-flight workers from the previous page
    // still own their reservations and return them via release after clear_all.
    hokka_image_release_reservation(g_image_total_bytes);
    if (g_image_total_bytes > 0) {
        atomic_fetch_add_explicit(&g_image_freed_bytes, g_image_total_bytes, memory_order_relaxed);
    }
    for (uint32_t i = 0; i < g_image_count; i++) {
        backing_release(g_images[i].backing);
        g_images[i].backing = NULL;
        g_images[i].w = 0;
        g_images[i].h = 0;
        g_images[i].generation = 0;
    }
    g_image_next_generation += 1;
    g_image_count = 0;
    g_image_total_bytes = 0;
    atomic_store_explicit(&g_image_count_published, 0, memory_order_relaxed);
    atomic_store_explicit(&g_image_resident_bytes, 0, memory_order_relaxed);
    atomic_store_explicit(&g_image_resident_count, 0, memory_order_relaxed);
}

const uint8_t *hokka_image_pixels(uint32_t img_id, uint32_t *out_w, uint32_t *out_h) {
    if (img_id == 0 || img_id > g_image_count) return NULL;
    const DecodedImage *im = &g_images[img_id - 1];
    if (out_w) *out_w = im->w;
    if (out_h) *out_h = im->h;
    return im->backing ? im->backing->rgba : NULL;
}

uint64_t hokka_image_generation(uint32_t img_id) {
    if (img_id == 0 || img_id > g_image_count) return 0;
    const DecodedImage *im = &g_images[img_id - 1];
    return im->backing ? im->generation : 0;
}

uint64_t hokka_image_table_generation(void) {
    return g_image_next_generation;
}

const uint8_t *hokka_image_pin_pixels(uint32_t img_id, uint32_t *out_w, uint32_t *out_h,
                                      void **out_token) {
    if (out_token) *out_token = NULL;
    if (img_id == 0 || img_id > g_image_count) return NULL;
    DecodedImage *im = &g_images[img_id - 1];
    if (!im->backing) return NULL;
    atomic_fetch_add_explicit(&im->backing->refs, 1u, memory_order_relaxed);
    if (out_w) *out_w = im->w;
    if (out_h) *out_h = im->h;
    if (out_token) *out_token = im->backing;
    return im->backing->rgba;
}

void hokka_image_unpin_pixels(void *token) {
    backing_release((ImageBacking *)token);
}

// Frees one decoded buffer but keeps the slot and its id valid for refill.
bool hokka_image_evict(uint32_t img_id) {
    if (img_id == 0 || img_id > g_image_count) return false;
    DecodedImage *im = &g_images[img_id - 1];
    if (!im->backing) return false;
    size_t bytes = (size_t)im->w * im->h * 4;
    backing_release(im->backing);
    im->backing = NULL;
    im->w = 0;
    im->h = 0;
    im->generation = ++g_image_next_generation;
    g_image_total_bytes -= bytes;
    atomic_fetch_sub_explicit(&g_image_resident_bytes, bytes, memory_order_relaxed);
    atomic_fetch_sub_explicit(&g_image_resident_count, 1u, memory_order_relaxed);
    atomic_fetch_add_explicit(&g_image_freed_bytes, bytes, memory_order_relaxed);
    hokka_image_release_reservation(bytes);
    return true;
}

bool hokka_image_release_cpu(uint32_t img_id) {
    return hokka_image_evict(img_id);
}

// Replaces an evicted/empty slot with a freshly decoded buffer. On success the
// table owns the new buffer and its platform reservation.
bool hokka_image_replace_rgba(uint32_t img_id, uint8_t *rgba, uint32_t w, uint32_t h) {
    if (img_id == 0 || img_id > g_image_count || !rgba) return false;
    DecodedImage *im = &g_images[img_id - 1];
    size_t old_bytes = (size_t)im->w * im->h * 4;
    size_t new_bytes = (size_t)w * h * 4;
    if (new_bytes == 0 ||
        g_image_total_bytes - old_bytes + new_bytes > HOKKA_MAX_IMG_TOTAL_BYTES) {
        return false;
    }
    ImageBacking *nb = backing_create(rgba, new_bytes);
    if (!nb) return false;
    if (old_bytes) {
        hokka_image_release_reservation(old_bytes);
        atomic_fetch_add_explicit(&g_image_freed_bytes, old_bytes, memory_order_relaxed);
    }
    backing_release(im->backing);
    im->backing = nb;
    im->w = w;
    im->h = h;
    im->generation = ++g_image_next_generation;
    g_image_total_bytes = g_image_total_bytes - old_bytes + new_bytes;
    if (old_bytes) {
        atomic_fetch_sub_explicit(&g_image_resident_bytes, old_bytes, memory_order_relaxed);
    } else {
        atomic_fetch_add_explicit(&g_image_resident_count, 1u, memory_order_relaxed);
    }
    uint64_t resident = atomic_fetch_add_explicit(
        &g_image_resident_bytes, new_bytes, memory_order_relaxed) + new_bytes;
    raise_peak(&g_image_resident_peak_bytes, resident);
    stats_pending_sub(new_bytes);
    update_owned_peak();
    return true;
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

// Returns a CFNumber as an integer, or 0 when absent.
static int64_t cf_number(CFDictionaryRef dict, CFStringRef key) {
    if (!dict) return 0;
    CFNumberRef n = (CFNumberRef)CFDictionaryGetValue(dict, key);
    if (!n || CFGetTypeID(n) != CFNumberGetTypeID()) return 0;
    int64_t v = 0;
    if (!CFNumberGetValue(n, kCFNumberSInt64Type, &v)) return 0;
    return v;
}

// Reads intrinsic, orientation-adjusted ImageIO dimensions without allocating RGBA.
static bool probe_imageio(const uint8_t *data, size_t len,
                          uint32_t *out_w, uint32_t *out_h, uint8_t *out_orientation) {
    CFDataRef cfdata = CFDataCreateWithBytesNoCopy(kCFAllocatorDefault, data, (CFIndex)len, kCFAllocatorNull);
    if (!cfdata) return false;
    CGImageSourceRef src = CGImageSourceCreateWithData(cfdata, NULL);
    CFRelease(cfdata);
    if (!src) return false;
    CFDictionaryRef props = CGImageSourceCopyPropertiesAtIndex(src, 0, NULL);
    int64_t w = cf_number(props, kCGImagePropertyPixelWidth);
    int64_t h = cf_number(props, kCGImagePropertyPixelHeight);
    int64_t orientation = cf_number(props, kCGImagePropertyOrientation);
    if (props) CFRelease(props);
    CFRelease(src);
    if (w <= 0 || h <= 0 || w > HOKKA_MAX_IMG_DIM || h > HOKKA_MAX_IMG_DIM) return false;
    uint8_t o = (orientation >= 1 && orientation <= 8) ? (uint8_t)orientation : 1;
    if (out_orientation) *out_orientation = o;
    if (o >= 5) { int64_t t = w; w = h; h = t; }
    *out_w = (uint32_t)w;
    *out_h = (uint32_t)h;
    return true;
}

// Decodes to a fresh premultiplied RGBA buffer via ImageIO, falling back to SVG.
// A non-zero target asks ImageIO for a thumbnail no larger than the display box;
// the thumbnail is then drawn into the exact target bitmap. Touches no engine
// state, so any worker thread may call it.
static uint8_t *decode_imageio_or_svg(const uint8_t *data, size_t len,
                                      uint32_t target_w, uint32_t target_h,
                                      uint32_t *out_w, uint32_t *out_h) {
    if (!data || len == 0) return NULL;
    CFDataRef cfdata = CFDataCreateWithBytesNoCopy(kCFAllocatorDefault, data, (CFIndex)len, kCFAllocatorNull);
    if (!cfdata) return NULL;
    CGImageSourceRef src = CGImageSourceCreateWithData(cfdata, NULL);
    CFRelease(cfdata);
    if (!src) return decode_svg_rgba(data, len, out_w, out_h);

    // 1. Establish display-oriented intrinsic dimensions for aspect and clamps.
    uint32_t iw = 0, ih = 0;
    uint8_t orientation = 1;
    if (!probe_imageio(data, len, &iw, &ih, &orientation)) {
        CFRelease(src);
        return decode_svg_rgba(data, len, out_w, out_h);
    }
    uint32_t tw = target_w ? target_w : iw;
    uint32_t th = target_h ? target_h : ih;
    if (target_w && !target_h) th = (uint32_t)((uint64_t)target_w * ih / iw);
    if (target_h && !target_w) tw = (uint32_t)((uint64_t)target_h * iw / ih);
    if (tw > iw) tw = iw;
    if (th > ih) th = ih;
    if (tw == 0 || th == 0) { CFRelease(src); return NULL; }

    // 2. Let ImageIO downsample during decode, preserving orientation and colour.
    // ShouldCache=@NO avoids retaining a second decoded copy in ImageIO's global cache.
    size_t max_pixel = tw > th ? tw : th;
    NSDictionary *opts = @{
        (id)kCGImageSourceCreateThumbnailFromImageAlways: @YES,
        (id)kCGImageSourceCreateThumbnailWithTransform: @YES,
        (id)kCGImageSourceShouldCache: @NO,
        (id)kCGImageSourceShouldCacheImmediately: @NO,
        (id)kCGImageSourceThumbnailMaxPixelSize: @(max_pixel),
    };
    CGImageRef img = CGImageSourceCreateThumbnailAtIndex(src, 0, (CFDictionaryRef)opts);
    if (!img) img = CGImageSourceCreateImageAtIndex(src, 0, NULL);
    CFRelease(src);
    if (!img) return decode_svg_rgba(data, len, out_w, out_h);

    // 3. Draw into the exact display target; full decode keeps source dimensions.
    size_t dw = tw;
    size_t dh = th;
    size_t byte_sz = dw * dh * 4;
    if (dw == 0 || dh == 0 || dw > HOKKA_MAX_IMG_DIM || dh > HOKKA_MAX_IMG_DIM ||
        byte_sz > HOKKA_MAX_IMG_TOTAL_BYTES) {
        CGImageRelease(img);
        return NULL;
    }
    size_t scratch_sz = CGImageGetBytesPerRow(img) * CGImageGetHeight(img);
    hokka_image_track_scratch((int64_t)scratch_sz);

    // Reserve before allocation so concurrent workers cannot each spend the whole budget.
    if (!hokka_image_reserve(byte_sz)) {
        stats_budget_rejected();
        tls_budget_rejected = true;
        hokka_image_track_scratch(-(int64_t)scratch_sz);
        CGImageRelease(img);
        return NULL;
    }

    uint8_t *rgba = (uint8_t *)calloc(byte_sz, 1);
    if (!rgba) {
        hokka_image_release_reservation(byte_sz);
        hokka_image_track_scratch(-(int64_t)scratch_sz);
        CGImageRelease(img);
        return NULL;
    }
    stats_pending_add(byte_sz);

    // Fast path: if ImageIO already produced exact-size premultiplied RGBA8, copy directly
    // without allocating a CGBitmapContext or running format conversion.
    bool copied = false;
    CGBitmapInfo bi = CGImageGetBitmapInfo(img);
    if (CGImageGetWidth(img) == dw && CGImageGetHeight(img) == dh &&
        CGImageGetBitsPerComponent(img) == 8 && CGImageGetBitsPerPixel(img) == 32 &&
        CGImageGetBytesPerRow(img) == dw * 4 &&
        (bi & kCGBitmapAlphaInfoMask) == kCGImageAlphaPremultipliedLast &&
        (bi & kCGBitmapByteOrderMask) == kCGBitmapByteOrder32Big) {
        CFDataRef raw = CGDataProviderCopyData(CGImageGetDataProvider(img));
        if (raw && (size_t)CFDataGetLength(raw) >= byte_sz) {
            memcpy(rgba, CFDataGetBytePtr(raw), byte_sz);
            copied = true;
        }
        if (raw) CFRelease(raw);
    }

    if (!copied) {
        CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
        CGContextRef ctx = CGBitmapContextCreate(
            rgba, dw, dh, 8, dw * 4, cs,
            kCGImageAlphaPremultipliedLast | kCGBitmapByteOrder32Big);
        CGColorSpaceRelease(cs);
        if (!ctx) { // never adopt a blank buffer
            stats_pending_sub(byte_sz);
            free(rgba);
            hokka_image_release_reservation(byte_sz);
            hokka_image_track_scratch(-(int64_t)scratch_sz);
            CGImageRelease(img);
            return NULL;
        }
        CGContextDrawImage(ctx, CGRectMake(0, 0, (CGFloat)dw, (CGFloat)dh), img);
        CGContextRelease(ctx);
    }
    hokka_image_track_scratch(-(int64_t)scratch_sz);
    CGImageRelease(img);
    *out_w = (uint32_t)dw;
    *out_h = (uint32_t)dh;
    (void)orientation;
    return rgba;
}

// Public sized decode: records one encoded submission and its outcome.
uint8_t *hokka_image_decode_rgba_sized(const uint8_t *data, size_t len,
                                       uint32_t target_w, uint32_t target_h,
                                       uint32_t *out_w, uint32_t *out_h) {
    if (!data || len == 0) { stats_failed(); return NULL; }
    stats_encoded(len);
    tls_budget_rejected = false;
    uint8_t *rgba = decode_imageio_or_svg(data, len, target_w, target_h, out_w, out_h);
    if (!rgba) {
        // A reservation refusal is a budget outcome, not a decoder failure.
        if (!tls_budget_rejected) stats_failed();
        return NULL;
    }
    stats_decoded((size_t)(*out_w) * (*out_h) * 4);
    return rgba;
}

// Decodes at intrinsic size.
uint8_t *hokka_image_decode_rgba(const uint8_t *data, size_t len,
                                 uint32_t *out_w, uint32_t *out_h) {
    return hokka_image_decode_rgba_sized(data, len, 0, 0, out_w, out_h);
}

// Reads intrinsic dimensions; SVG falls back to a one-shot raster probe.
bool hokka_image_probe(const uint8_t *data, size_t len,
                       uint32_t *out_w, uint32_t *out_h) {
    if (!data || len == 0) return false;
    uint32_t w = 0, h = 0;
    if (probe_imageio(data, len, &w, &h, NULL)) {
        if (out_w) *out_w = w;
        if (out_h) *out_h = h;
        return true;
    }
    if (!looks_like_svg(data, len)) return false;
    uint8_t *rgba = decode_svg_rgba(data, len, &w, &h);
    if (!rgba) return false;
    hokka_image_release_reservation((size_t)w * h * 4);
    hokka_image_discard(rgba, w, h);
    if (out_w) *out_w = w;
    if (out_h) *out_h = h;
    return true;
}

// Takes ownership of `rgba` on the owner thread, enforcing count and byte budgets. Frees it on refusal.
uint32_t hokka_image_adopt(uint8_t *rgba, uint32_t w, uint32_t h) {
    size_t byte_sz = (size_t)w * h * 4;
    ImageBacking *b = rgba ? backing_create(rgba, byte_sz) : NULL;
    if (!rgba || !b || g_image_count >= HOKKA_MAX_IMAGES ||
        g_image_total_bytes + byte_sz > HOKKA_MAX_IMG_TOTAL_BYTES) {
        if (b) free(b);
        if (rgba) {
            stats_budget_rejected();
            stats_pending_sub(byte_sz);
            hokka_image_release_reservation(byte_sz);
            atomic_fetch_add_explicit(&g_image_freed_bytes, byte_sz, memory_order_relaxed);
            free(rgba);
        }
        return 0;
    }
    g_images[g_image_count].backing = b;
    g_images[g_image_count].w = w;
    g_images[g_image_count].h = h;
    g_images[g_image_count].generation = ++g_image_next_generation;
    g_image_count += 1;
    atomic_fetch_add_explicit(&g_image_count_published, 1u, memory_order_relaxed);
    atomic_fetch_add_explicit(&g_image_resident_count, 1u, memory_order_relaxed);
    stats_adopted(byte_sz);
    return g_image_count;
}

uint32_t hokka_image_decode_bytes_sized(const uint8_t *data, size_t len,
                                        uint32_t target_w, uint32_t target_h,
                                        uint32_t *out_w, uint32_t *out_h) {
    uint32_t w = 0, h = 0;
    uint8_t *rgba = hokka_image_decode_rgba_sized(data, len, target_w, target_h, &w, &h);
    uint32_t id = rgba ? hokka_image_adopt(rgba, w, h) : 0;
    if (id && out_w) *out_w = w;
    if (id && out_h) *out_h = h;
    return id;
}

uint32_t hokka_image_decode_bytes(const uint8_t *data, size_t len,
                                  uint32_t *out_w, uint32_t *out_h) {
    return hokka_image_decode_bytes_sized(data, len, 0, 0, out_w, out_h);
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

// Reads a big-endian u16 at `p`; callers bounds-check before calling.
static uint16_t read_be16(const uint8_t *p) {
    return (uint16_t)(((uint16_t)p[0] << 8) | p[1]);
}

// Reads a big-endian u32 at `p`; callers bounds-check before calling.
static uint32_t read_be32(const uint8_t *p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8) | p[3];
}

// Reads a TIFF-endian u16.
static uint16_t read_tiff16(const uint8_t *p, bool little) {
    return little ? (uint16_t)(p[0] | ((uint16_t)p[1] << 8))
                  : (uint16_t)(((uint16_t)p[0] << 8) | p[1]);
}

// Reads a TIFF-endian u32.
static uint32_t read_tiff32(const uint8_t *p, bool little) {
    return little ? ((uint32_t)p[0] | ((uint32_t)p[1] << 8) |
                     ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24))
                  : ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
                    ((uint32_t)p[2] << 8) | p[3];
}

// Parses the EXIF orientation tag (TIFF IFD0 tag 0x0112). Returns 1 when absent.
static uint8_t exif_orientation(const uint8_t *tiff, size_t len) {
    if (len < 8) return 1;
    bool little;
    if (tiff[0] == 'I' && tiff[1] == 'I') little = true;
    else if (tiff[0] == 'M' && tiff[1] == 'M') little = false;
    else return 1;
    if (read_tiff16(tiff + 2, little) != 42) return 1;
    uint32_t ifd = read_tiff32(tiff + 4, little);
    if (ifd > len - 2) return 1;
    uint16_t count = read_tiff16(tiff + ifd, little);
    for (uint16_t i = 0; i < count; i++) {
        size_t entry = (size_t)ifd + 2 + (size_t)i * 12;
        if (entry + 12 > len) break;
        if (read_tiff16(tiff + entry, little) != 0x0112) continue;
        if (read_tiff16(tiff + entry + 2, little) != 3) return 1;  // SHORT
        if (read_tiff32(tiff + entry + 4, little) < 1) return 1;
        uint16_t value = read_tiff16(tiff + entry + 8, little);
        return (value >= 1 && value <= 8) ? (uint8_t)value : 1;
    }
    return 1;
}

// Returns true for a JPEG SOI marker and scans to its frame dimensions.
static bool jpeg_probe_ex(const uint8_t *data, size_t len,
                          uint32_t *out_w, uint32_t *out_h,
                          uint8_t *out_orientation) {
    if (len < 4 || data[0] != 0xFF || data[1] != 0xD8) return false;
    size_t p = 2;
    uint8_t orientation = 1;
    bool have_sof = false;
    uint32_t w = 0, h = 0;
    while (p + 4 <= len) {
        if (data[p] != 0xFF) { p++; continue; }
        while (p < len && data[p] == 0xFF) p++;
        if (p >= len) break;
        uint8_t marker = data[p++];
        if (marker == 0xD8 || marker == 0x01 || (marker >= 0xD0 && marker <= 0xD7)) continue;
        if (marker == 0xD9 || marker == 0xDA) break;
        if (p + 2 > len) break;
        uint16_t seglen = read_be16(data + p);
        if (seglen < 2 || p + seglen > len) break;
        const uint8_t *seg = data + p + 2;
        size_t payload = (size_t)seglen - 2;
        if (marker == 0xE1 && payload >= 6 && memcmp(seg, "Exif\0\0", 6) == 0) {
            orientation = exif_orientation(seg + 6, payload - 6);
        }
        // SOF0..SOF3, SOF5..SOF7, SOF9..SOF11, SOF13..SOF15 carry dimensions.
        bool sof = (marker >= 0xC0 && marker <= 0xC3) ||
                   (marker >= 0xC5 && marker <= 0xC7) ||
                   (marker >= 0xC9 && marker <= 0xCB) ||
                   (marker >= 0xCD && marker <= 0xCF);
        if (sof && payload >= 5) {
            h = read_be16(seg + 1);
            w = read_be16(seg + 3);
            have_sof = true;
            break;
        }
        p += seglen;
    }
    if (!have_sof || w == 0 || h == 0) return false;
    if (out_orientation) *out_orientation = orientation;
    if (orientation >= 5) { uint32_t t = w; w = h; h = t; }
    *out_w = w;
    *out_h = h;
    return true;
}

// Reads JPEG dimensions and discards the orientation value.
static bool jpeg_probe(const uint8_t *data, size_t len,
                       uint32_t *out_w, uint32_t *out_h) {
    return jpeg_probe_ex(data, len, out_w, out_h, NULL);
}

// Box-resamples RGBA into `dw` x `dh`, averaging in premultiplied space so
// transparent edges do not bleed colour. Caller owns and frees `src`.
static DecodeStatus resize_rgba_box(const uint8_t *src, uint32_t sw, uint32_t sh,
                                    uint32_t dw, uint32_t dh,
                                    uint8_t **out_rgba, uint32_t *out_w, uint32_t *out_h) {
    if (!src || dw == 0 || dh == 0) return DECODE_FAILED;
    size_t bytes = (size_t)dw * dh * 4;
    if (bytes > HOKKA_MAX_IMG_TOTAL_BYTES ||
        g_image_total_bytes + bytes > HOKKA_MAX_IMG_TOTAL_BYTES) {
        return DECODE_BUDGET;
    }
    uint8_t *dst = (uint8_t *)malloc(bytes);
    if (!dst) return DECODE_FAILED;
    for (uint32_t y = 0; y < dh; y++) {
        uint32_t sy0 = (uint32_t)((uint64_t)y * sh / dh);
        uint32_t sy1 = (uint32_t)(((uint64_t)y + 1) * sh / dh);
        if (sy1 <= sy0) sy1 = sy0 + 1;
        if (sy1 > sh) sy1 = sh;
        for (uint32_t x = 0; x < dw; x++) {
            uint32_t sx0 = (uint32_t)((uint64_t)x * sw / dw);
            uint32_t sx1 = (uint32_t)(((uint64_t)x + 1) * sw / dw);
            if (sx1 <= sx0) sx1 = sx0 + 1;
            if (sx1 > sw) sx1 = sw;
            uint64_t sum_a = 0, sum_r = 0, sum_g = 0, sum_b = 0;
            uint32_t n = (sx1 - sx0) * (sy1 - sy0);
            for (uint32_t sy = sy0; sy < sy1; sy++) {
                const uint8_t *row = src + ((size_t)sy * sw + sx0) * 4;
                for (uint32_t sx = sx0; sx < sx1; sx++, row += 4) {
                    uint32_t a = row[3];
                    sum_a += a;
                    sum_r += (uint64_t)row[0] * a;
                    sum_g += (uint64_t)row[1] * a;
                    sum_b += (uint64_t)row[2] * a;
                }
            }
            uint8_t *d = dst + ((size_t)y * dw + x) * 4;
            d[3] = (uint8_t)(sum_a / n);
            if (sum_a) {
                d[0] = (uint8_t)(sum_r / sum_a);
                d[1] = (uint8_t)(sum_g / sum_a);
                d[2] = (uint8_t)(sum_b / sum_a);
            } else {
                d[0] = d[1] = d[2] = 0;
            }
        }
    }
    stats_pending_add(bytes);
    *out_rgba = dst;
    *out_w = dw;
    *out_h = dh;
    return DECODE_OK;
}

// Applies an EXIF orientation (2..8), swapping dimensions for 5..8.
static DecodeStatus orient_rgba(const uint8_t *src, uint32_t w, uint32_t h,
                                uint8_t orientation, uint8_t **out_rgba,
                                uint32_t *out_w, uint32_t *out_h) {
    if (!src || orientation < 2 || orientation > 8) return DECODE_FAILED;
    bool swap = orientation >= 5;
    uint32_t dw = swap ? h : w;
    uint32_t dh = swap ? w : h;
    size_t bytes = (size_t)dw * dh * 4;
    if (bytes > HOKKA_MAX_IMG_TOTAL_BYTES ||
        g_image_total_bytes + bytes > HOKKA_MAX_IMG_TOTAL_BYTES) {
        return DECODE_BUDGET;
    }
    uint8_t *dst = (uint8_t *)malloc(bytes);
    if (!dst) return DECODE_FAILED;
    for (uint32_t y = 0; y < dh; y++) {
        for (uint32_t x = 0; x < dw; x++) {
            uint32_t sx, sy;
            switch (orientation) {
                case 2: sx = w - 1 - x; sy = y; break;
                case 3: sx = w - 1 - x; sy = h - 1 - y; break;
                case 4: sx = x; sy = h - 1 - y; break;
                case 5: sx = y; sy = x; break;
                case 6: sx = y; sy = h - 1 - x; break;
                case 7: sx = w - 1 - y; sy = h - 1 - x; break;
                default: sx = w - 1 - y; sy = x; break;  // 8
            }
            memcpy(dst + ((size_t)y * dw + x) * 4, src + ((size_t)sy * w + sx) * 4, 4);
        }
    }
    stats_pending_add(bytes);
    *out_rgba = dst;
    *out_w = dw;
    *out_h = dh;
    return DECODE_OK;
}

#if defined(HOKKA_USE_LIBPNG)
// True for the 8-byte PNG signature.
static bool image_is_png(const uint8_t *data, size_t len) {
    static const uint8_t sig[8] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
    return len >= 8 && memcmp(data, sig, 8) == 0;
}

// Reads dimensions from IHDR without decoding pixels.
static bool png_probe(const uint8_t *data, size_t len,
                      uint32_t *out_w, uint32_t *out_h) {
    if (!image_is_png(data, len) || len < 24) return false;
    if (memcmp(data + 12, "IHDR", 4) != 0) return false;
    uint32_t w = read_be32(data + 16);
    uint32_t h = read_be32(data + 20);
    if (w == 0 || h == 0) return false;
    *out_w = w;
    *out_h = h;
    return true;
}

// Decodes a PNG into a fresh RGBA8 buffer, optionally downscaled to `target`.
// shortcut: libpng has no arbitrary scaled-decode API, so this full-decodes
// once and box resamples. The transient is reported; no full-size buffer is
// retained. Add a streaming scaler only if PNG peaks become the driver.
static DecodeStatus decode_png_rgba(const uint8_t *data, size_t len,
                                    uint32_t target_w, uint32_t target_h,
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
    // Reserve before the pixels exist so concurrent decodes share one budget.
    if (!hokka_image_reserve(sz)) {
        stats_budget_rejected();
        free(rgba);
        png_image_free(&pi);
        return DECODE_BUDGET;
    }
    stats_pending_add(sz);
    if (!png_image_finish_read(&pi, NULL, rgba, 0, NULL)) {
        stats_pending_sub(sz);
        hokka_image_release_reservation(sz);
        free(rgba);
        png_image_free(&pi);
        return DECODE_FAILED;
    }
    uint32_t w = pi.width, h = pi.height;
    png_image_free(&pi);

    if (target_w && !target_h) target_h = (uint32_t)((uint64_t)target_w * h / w);
    if (target_h && !target_w) target_w = (uint32_t)((uint64_t)target_h * w / h);
    uint32_t tw = target_w ? target_w : w;
    uint32_t th = target_h ? target_h : h;
    if (tw > w) tw = w;
    if (th > h) th = h;
    if (tw != w || th != h) {
        uint8_t *small = NULL;
        uint32_t sw = 0, sh = 0;
        DecodeStatus st = resize_rgba_box(rgba, w, h, tw, th, &small, &sw, &sh);
        stats_pending_sub(sz);
        free(rgba);
        if (st != DECODE_OK) {
            hokka_image_release_reservation(sz);
            return st;
        }
        // Keep the reservation equal to the exact-size buffer.
        hokka_image_release_reservation(sz - (size_t)sw * sh * 4);
        rgba = small;
        w = sw;
        h = sh;
    }
    *out_rgba = rgba;
    *out_w = w;
    *out_h = h;
    return DECODE_OK;
}
#endif

#if defined(HOKKA_USE_LIBJPEG)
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

// Chooses the smallest libjpeg DCT scale whose output still covers the target.
static int jpeg_scale_denom(uint32_t w, uint32_t h,
                            uint32_t target_w, uint32_t target_h) {
    static const int denoms[] = {8, 4, 2, 1};
    // 1/8 DCT scaling visibly softens chroma on small thumbnails; 1/4 is the
    // next adequate size and still keeps the transient far below a full decode.
    if (target_w <= 512 && target_h <= 512) return 4;
    for (size_t i = 0; i < sizeof(denoms) / sizeof(denoms[0]); i++) {
        int d = denoms[i];
        // Keep 25% headroom so chroma upsampling and the final box filter do
        // not start from a barely-adequate DCT size.
        uint32_t need_w = target_w + target_w / 4;
        uint32_t need_h = target_h + target_h / 4;
        if ((w + (uint32_t)d - 1) / (uint32_t)d >= need_w &&
            (h + (uint32_t)d - 1) / (uint32_t)d >= need_h) {
            return d;
        }
    }
    return 1;
}

// Decodes a JPEG into tightly packed RGBA8, downscaled to the display target.
static DecodeStatus decode_jpeg_rgba(const uint8_t *data, size_t len,
                                     uint32_t target_w, uint32_t target_h,
                                     uint8_t **out_rgba, uint32_t *out_w, uint32_t *out_h) {
    struct jpeg_decompress_struct cinfo;
    HokkaJpegError jerr;
    uint8_t *volatile rgba = NULL;
    volatile size_t rgba_bytes = 0;
    volatile uint32_t want_w = target_w;
    volatile uint32_t want_h = target_h;
    uint8_t orientation = 1;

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
    // Read the orientation tag from the same bytes before libjpeg consumes them.
    {
        uint32_t iw = 0, ih = 0;
        if (!jpeg_probe_ex(data, len, &iw, &ih, &orientation)) orientation = 1;
    }
    // One-axis targets derive the other axis from display-oriented dimensions.
    uint32_t disp_w = (orientation >= 5) ? (uint32_t)h : (uint32_t)w;
    uint32_t disp_h = (orientation >= 5) ? (uint32_t)w : (uint32_t)h;
    if (want_w && !want_h) want_h = (uint32_t)((uint64_t)want_w * disp_h / disp_w);
    if (want_h && !want_w) want_w = (uint32_t)((uint64_t)want_h * disp_w / disp_h);
    uint32_t raw_tw = want_w ? want_w : (uint32_t)w;
    uint32_t raw_th = want_h ? want_h : (uint32_t)h;
    // A target is expressed in display orientation; swap only when one exists.
    if ((want_w || want_h) && orientation >= 5) {
        uint32_t t = raw_tw; raw_tw = raw_th; raw_th = t;
    }
    if (raw_tw > w) raw_tw = (uint32_t)w;
    if (raw_th > h) raw_th = (uint32_t)h;
    int denom = jpeg_scale_denom((uint32_t)w, (uint32_t)h, raw_tw, raw_th);
    cinfo.scale_num = 1;
    cinfo.scale_denom = (unsigned int)denom;

    if (!jpeg_start_decompress(&cinfo)) {
        jpeg_destroy_decompress(&cinfo);
        return DECODE_FAILED;
    }
    size_t ow = cinfo.output_width;
    size_t oh = cinfo.output_height;
    rgba_bytes = ow * oh * 4;
    if (g_image_total_bytes + rgba_bytes > HOKKA_MAX_IMG_TOTAL_BYTES) {
        jpeg_destroy_decompress(&cinfo);
        return DECODE_BUDGET;
    }
    rgba = (uint8_t *)malloc(rgba_bytes);
    if (!rgba) {
        jpeg_destroy_decompress(&cinfo);
        return DECODE_FAILED;
    }
    // Reserve before the pixels exist so concurrent decodes share one budget.
    if (!hokka_image_reserve(rgba_bytes)) {
        stats_budget_rejected();
        free(rgba);
        jpeg_destroy_decompress(&cinfo);
        return DECODE_BUDGET;
    }
    stats_pending_add(rgba_bytes);

    // No resample needed: orient while copying rows into the one buffer.
    bool stream_orient = orientation != 1 &&
                         (uint32_t)ow == raw_tw && (uint32_t)oh == raw_th;
    uint32_t dw = (stream_orient && orientation >= 5) ? (uint32_t)oh : (uint32_t)ow;
    uint32_t dh = (stream_orient && orientation >= 5) ? (uint32_t)ow : (uint32_t)oh;

    size_t row_stride = ow * cinfo.output_components;
    JSAMPARRAY row = (*cinfo.mem->alloc_sarray)(
        (j_common_ptr)&cinfo, JPOOL_IMAGE, (JDIMENSION)row_stride, 1);
    if (!row) {
        stats_pending_sub(rgba_bytes);
        hokka_image_release_reservation(rgba_bytes);
        free(rgba);
        jpeg_destroy_decompress(&cinfo);
        return DECODE_FAILED;
    }
    while (cinfo.output_scanline < cinfo.output_height) {
        if (jpeg_read_scanlines(&cinfo, row, 1) != 1) {
            stats_pending_sub(rgba_bytes);
            hokka_image_release_reservation(rgba_bytes);
            free(rgba);
            jpeg_destroy_decompress(&cinfo);
            return DECODE_FAILED;
        }
        const uint8_t *src = row[0];
        // jpeg_read_scanlines advanced output_scanline; use the row just read.
        size_t sy = cinfo.output_scanline - 1;
        if (!stream_orient) {
            uint8_t *dst = rgba + sy * ow * 4;
            for (size_t x = 0; x < ow; x++) {
                dst[x * 4 + 0] = src[x * 3 + 0];
                dst[x * 4 + 1] = src[x * 3 + 1];
                dst[x * 4 + 2] = src[x * 3 + 2];
                dst[x * 4 + 3] = 255;
            }
            continue;
        }
        // EXIF orientation written straight into the final slot: no second
        // full-size buffer, so the transient stays at one image (#129).
        for (size_t x = 0; x < ow; x++) {
            uint32_t dx = (uint32_t)x, dy = (uint32_t)sy;
            switch (orientation) {
                case 2: dx = (uint32_t)ow - 1 - (uint32_t)x; break;
                case 3: dx = (uint32_t)ow - 1 - (uint32_t)x; dy = (uint32_t)oh - 1 - dy; break;
                case 4: dy = (uint32_t)oh - 1 - dy; break;
                case 5: dx = (uint32_t)sy; dy = (uint32_t)x; break;
                case 6: dx = (uint32_t)oh - 1 - (uint32_t)sy; dy = (uint32_t)x; break;
                case 7: dx = (uint32_t)oh - 1 - (uint32_t)sy; dy = (uint32_t)ow - 1 - (uint32_t)x; break;
                case 8: dx = (uint32_t)sy; dy = (uint32_t)ow - 1 - (uint32_t)x; break;
            }
            uint8_t *d = rgba + ((size_t)dy * dw + dx) * 4;
            d[0] = src[x * 3 + 0];
            d[1] = src[x * 3 + 1];
            d[2] = src[x * 3 + 2];
            d[3] = 255;
        }
    }
    jpeg_finish_decompress(&cinfo);
    jpeg_destroy_decompress(&cinfo);

    // 1. Resample the codec-sized buffer to the exact display target.
    uint32_t sw = (uint32_t)ow, sh = (uint32_t)oh;
    if (!stream_orient && (raw_tw != sw || raw_th != sh)) {
        uint8_t *exact = NULL;
        uint32_t ew = 0, eh = 0;
        DecodeStatus st = resize_rgba_box(rgba, sw, sh, raw_tw, raw_th, &exact, &ew, &eh);
        stats_pending_sub(rgba_bytes);
        free(rgba);
        if (st != DECODE_OK) {
            hokka_image_release_reservation(rgba_bytes);
            return st;
        }
        // Keep the reservation equal to the exact-size buffer.
        hokka_image_release_reservation(rgba_bytes - (size_t)ew * eh * 4);
        rgba = exact;
        sw = ew;
        sh = eh;
    }
    // 2. Apply EXIF orientation last so the output matches probe dimensions.
    if (!stream_orient && orientation != 1) {
        uint8_t *oriented = NULL;
        uint32_t ow2 = 0, oh2 = 0;
        DecodeStatus st = orient_rgba(rgba, sw, sh, orientation, &oriented, &ow2, &oh2);
        stats_pending_sub((size_t)sw * sh * 4);
        free(rgba);
        if (st != DECODE_OK) {
            hokka_image_release_reservation((size_t)sw * sh * 4);
            return st;
        }
        rgba = oriented;
        sw = ow2;
        sh = oh2;
    }
    *out_rgba = rgba;
    *out_w = stream_orient ? dw : sw;
    *out_h = stream_orient ? dh : sh;
    return DECODE_OK;
}
#endif

// Adopts a decoded Linux buffer into the bounded table, freeing it on refusal.
// Mirrors hokka_image_adopt() on the shared ImageBacking ledger (#129).
static uint32_t adopt_decoded_rgba(uint8_t *rgba, uint32_t w, uint32_t h) {
    size_t byte_sz = (size_t)w * h * 4;
    ImageBacking *b = rgba ? backing_create(rgba, byte_sz) : NULL;
    if (!rgba || !b || g_image_count >= HOKKA_MAX_IMAGES ||
        g_image_total_bytes + byte_sz > HOKKA_MAX_IMG_TOTAL_BYTES) {
        if (b) free(b);
        if (rgba) {
            stats_budget_rejected();
            stats_pending_sub(byte_sz);
            hokka_image_release_reservation(byte_sz);
            atomic_fetch_add_explicit(&g_image_freed_bytes, byte_sz, memory_order_relaxed);
            free(rgba);
        }
        return 0;
    }
    g_images[g_image_count].backing = b;
    g_images[g_image_count].w = w;
    g_images[g_image_count].h = h;
    g_images[g_image_count].generation = ++g_image_next_generation;
    g_image_count += 1;
    atomic_fetch_add_explicit(&g_image_count_published, 1u, memory_order_relaxed);
    atomic_fetch_add_explicit(&g_image_resident_count, 1u, memory_order_relaxed);
    stats_adopted(byte_sz);
    return g_image_count;
}

// Decodes supported Linux formats at `target` dimensions or intrinsic size.
static DecodeStatus decode_image_rgba(const uint8_t *data, size_t len,
                                      uint32_t target_w, uint32_t target_h,
                                      uint8_t **out_rgba, uint32_t *out_w, uint32_t *out_h) {
    DecodeStatus status = DECODE_FAILED;
#if defined(HOKKA_USE_LIBPNG)
    if (image_is_png(data, len)) {
        status = decode_png_rgba(data, len, target_w, target_h, out_rgba, out_w, out_h);
    }
#endif
#if defined(HOKKA_USE_LIBJPEG)
    if (status == DECODE_FAILED && len >= 3 && data[0] == 0xFF && data[1] == 0xD8) {
        status = decode_jpeg_rgba(data, len, target_w, target_h, out_rgba, out_w, out_h);
    }
#endif
    return status;
}

// Reads intrinsic PNG/JPEG dimensions without allocating pixels.
bool hokka_image_probe(const uint8_t *data, size_t len,
                       uint32_t *out_w, uint32_t *out_h) {
    if (!data || len < 8) return false;
    uint32_t w = 0, h = 0;
#if defined(HOKKA_USE_LIBPNG)
    if (png_probe(data, len, &w, &h)) {
        if (out_w) *out_w = w;
        if (out_h) *out_h = h;
        return true;
    }
#endif
#if defined(HOKKA_USE_LIBJPEG)
    if (jpeg_probe(data, len, &w, &h)) {
        if (out_w) *out_w = w;
        if (out_h) *out_h = h;
        return true;
    }
#endif
    return false;
}

// Public sized decode: records one encoded submission and its outcome.
uint8_t *hokka_image_decode_rgba_sized(const uint8_t *data, size_t len,
                                       uint32_t target_w, uint32_t target_h,
                                       uint32_t *out_w, uint32_t *out_h) {
    if (!data || len < 8) { stats_failed(); return NULL; }
    stats_encoded(len);
    uint8_t *rgba = NULL;
    uint32_t w = 0, h = 0;
    DecodeStatus status = decode_image_rgba(data, len, target_w, target_h, &rgba, &w, &h);
    if (status == DECODE_BUDGET) { stats_budget_rejected(); return NULL; }
    if (status != DECODE_OK || !rgba) { stats_failed(); return NULL; }
    size_t sz = (size_t)w * h * 4;
    if (sz > HOKKA_MAX_IMG_TOTAL_BYTES ||
        g_image_total_bytes + sz > HOKKA_MAX_IMG_TOTAL_BYTES) {
        stats_budget_rejected();
        stats_pending_sub(sz);
        free(rgba);
        return NULL;
    }
    stats_decoded(sz);
    if (out_w) *out_w = w;
    if (out_h) *out_h = h;
    return rgba;
}

// Decodes at intrinsic size.
uint8_t *hokka_image_decode_rgba(const uint8_t *data, size_t len,
                                 uint32_t *out_w, uint32_t *out_h) {
    return hokka_image_decode_rgba_sized(data, len, 0, 0, out_w, out_h);
}

// Decodes at a display target and adopts the result into the bounded table.
uint32_t hokka_image_decode_bytes_sized(const uint8_t *data, size_t len,
                                        uint32_t target_w, uint32_t target_h,
                                        uint32_t *out_w, uint32_t *out_h) {
    uint32_t w = 0, h = 0;
    uint8_t *rgba = hokka_image_decode_rgba_sized(data, len, target_w, target_h, &w, &h);
    uint32_t id = rgba ? adopt_decoded_rgba(rgba, w, h) : 0;
    if (id && out_w) *out_w = w;
    if (id && out_h) *out_h = h;
    return id;
}

// Decodes at intrinsic size and adopts the result.
uint32_t hokka_image_decode_bytes(const uint8_t *data, size_t len,
                                  uint32_t *out_w, uint32_t *out_h) {
    return hokka_image_decode_bytes_sized(data, len, 0, 0, out_w, out_h);
}

#endif

#endif  // !_WIN32

#ifdef _WIN32
// The SVG rasterizer below is shared. On Windows the image table and its
// ledger live in windows/image_win.cpp (WIC) and are reached only through
// these leaf calls, so the SVG canvas is charged to the same budget (#107).
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "decoder.h"
#define HOKKA_MAX_IMG_TOTAL_BYTES (64u * 1024u * 1024u)
void hokka_image_win_track_pending(int64_t delta);   // windows/image_win.cpp
void hokka_image_win_track_decoded(size_t bytes);    // windows/image_win.cpp

// Records an SVG canvas entering the transient (not-yet-adopted) set.
static void stats_pending_add(size_t b) { hokka_image_win_track_pending((int64_t)b); }
// Removes an SVG canvas from the transient set.
static void stats_pending_sub(size_t b) { hokka_image_win_track_pending(-(int64_t)b); }
// Records one finished SVG raster.
static void stats_decoded(size_t b) { hokka_image_win_track_decoded(b); }
// Hands a finished canvas to the Windows image table (frees it on refusal).
static uint32_t adopt_decoded_rgba(uint8_t *rgba, uint32_t w, uint32_t h) {
    return hokka_image_adopt(rgba, w, h);
}
// Bytes resident in the Windows image table.
static size_t svg_table_bytes(void) { return hokka_image_total_bytes(); }
#else
// Bytes resident in the image table.
static size_t svg_table_bytes(void) { return g_image_total_bytes; }
#endif  // _WIN32

// --- Leaf SVG <path> rasterizer: fill and stroke, 4x4 supersampled scanline (#107) ---
static uint8_t *g_svg_buf = NULL;
static uint32_t g_svg_w = 0;
static uint32_t g_svg_h = 0;
static int      g_svg_drawn = 0;

typedef struct { float x0, y0, x1, y1; int8_t dir; } SvgEdge;

void hokka_svg_begin(uint32_t w, uint32_t h) {
    if (g_svg_buf) {
        hokka_image_release_reservation((size_t)g_svg_w * g_svg_h * 4);
        free(g_svg_buf);
        g_svg_buf = NULL;
    }
    g_svg_w = 0; g_svg_h = 0; g_svg_drawn = 0;
    if (w == 0 || h == 0 || w > 1024 || h > 1024) return;
    size_t sz = (size_t)w * h * 4;
    if (svg_table_bytes() + sz > HOKKA_MAX_IMG_TOTAL_BYTES) return;
    if (!hokka_image_reserve(sz)) return;
    g_svg_buf = (uint8_t *)calloc(1, sz);
    if (g_svg_buf) {
        g_svg_w = w; g_svg_h = h;
        stats_pending_add(sz);
    } else {
        hokka_image_release_reservation(sz);
    }
}

static int svg_is_num_start(const uint8_t *s, int64_t i, int64_t n) {
    if (i >= n) return 0;
    uint8_t c = s[i];
    return (c >= '0' && c <= '9') || c == '-' || c == '+' || c == '.';
}

static float svg_next_num(const uint8_t *s, int64_t *pi, int64_t n, int *ok) {
    int64_t i = *pi;
    while (i < n && (s[i] <= 32 || s[i] == ',')) i++;
    if (!svg_is_num_start(s, i, n)) { *pi = i; *ok = 0; return 0.0f; }
    char tmp[64];
    int k = 0;
    if (s[i] == '-' || s[i] == '+') { tmp[k++] = (char)s[i++]; }
    int seen_dot = 0;
    while (i < n && k < 60) {
        uint8_t c = s[i];
        if (c >= '0' && c <= '9') { tmp[k++] = (char)c; i++; }
        else if (c == '.' && !seen_dot) { seen_dot = 1; tmp[k++] = '.'; i++; }
        else if ((c == 'e' || c == 'E') && k > 0) {
            tmp[k++] = (char)c; i++;
            if (i < n && (s[i] == '-' || s[i] == '+') && k < 60) tmp[k++] = (char)s[i++];
        } else break;
    }
    tmp[k] = 0;
    *pi = i;
    *ok = 1;
    return strtof(tmp, NULL);
}

// A path flattened to device-space points, split into subpaths. Fill and
// stroke both start from it, so curves and arcs are flattened once.
enum { SVG_MAX_POINTS = 8192, SVG_MAX_SUBPATHS = 512 };
typedef struct {
    float x[SVG_MAX_POINTS], y[SVG_MAX_POINTS];
    int point_count;
    int sub_start[SVG_MAX_SUBPATHS];   // first point of each subpath
    uint8_t sub_closed[SVG_MAX_SUBPATHS];
    int sub_count;
} SvgPolyline;

// Starts a subpath at device point (x, y).
static void svg_move_to(SvgPolyline *poly, float x, float y) {
    if (poly->sub_count >= SVG_MAX_SUBPATHS || poly->point_count >= SVG_MAX_POINTS) return;
    poly->sub_start[poly->sub_count] = poly->point_count;
    poly->sub_closed[poly->sub_count] = 0;
    poly->sub_count++;
    poly->x[poly->point_count] = x;
    poly->y[poly->point_count] = y;
    poly->point_count++;
}

// Appends device point (x, y) to the current subpath (starts one if none).
static void svg_line_to(SvgPolyline *poly, float x, float y) {
    if (poly->sub_count == 0) { svg_move_to(poly, x, y); return; }
    if (poly->point_count >= SVG_MAX_POINTS) return;
    poly->x[poly->point_count] = x;
    poly->y[poly->point_count] = y;
    poly->point_count++;
}

// Points of subpath `s`: [*first, *first + *count).
static void svg_subpath(const SvgPolyline *poly, int s, int *first, int *count) {
    *first = poly->sub_start[s];
    int end = (s + 1 < poly->sub_count) ? poly->sub_start[s + 1] : poly->point_count;
    *count = end - *first;
}

// Flattens a cubic Bézier from device (x0, y0) into 8 segments.
static void svg_cubic_to(SvgPolyline *poly, float x0, float y0, float x1, float y1,
                         float x2, float y2, float x3, float y3) {
    const int N = 8;
    for (int k = 1; k <= N; k++) {
        float t = (float)k / (float)N, u = 1.0f - t;
        svg_line_to(poly, u*u*u*x0 + 3*u*u*t*x1 + 3*u*t*t*x2 + t*t*t*x3,
                          u*u*u*y0 + 3*u*u*t*y1 + 3*u*t*t*y2 + t*t*t*y3);
    }
}

// Flattens a quadratic Bézier from device (x0, y0) into 6 segments.
static void svg_quad_to(SvgPolyline *poly, float x0, float y0, float x1, float y1, float x2, float y2) {
    const int N = 6;
    for (int k = 1; k <= N; k++) {
        float t = (float)k / (float)N, u = 1.0f - t;
        svg_line_to(poly, u*u*x0 + 2*u*t*x1 + t*t*x2, u*u*y0 + 2*u*t*y1 + t*t*y2);
    }
}

// Flattens an SVG elliptical arc from user point (x0, y0) to (x1, y1), via
// the endpoint-to-center conversion of SVG 1.1 §F.6.5-F.6.6. Zero radii draw
// a line; too-small radii are scaled up as the spec says.
static void svg_arc_to(SvgPolyline *poly, float ox, float oy, float sx, float sy,
                       float x0, float y0, float rx, float ry, float rot_deg,
                       bool large_arc, bool sweep, float x1, float y1) {
    rx = fabsf(rx);
    ry = fabsf(ry);
    if (rx == 0.0f || ry == 0.0f || (x0 == x1 && y0 == y1)) {
        svg_line_to(poly, ox + x1 * sx, oy + y1 * sy);
        return;
    }
    const float pi = 3.14159265358979f;
    float phi = rot_deg * pi / 180.0f, cos_phi = cosf(phi), sin_phi = sinf(phi);
    // 1. (x1', y1'): the midpoint difference in the ellipse's own axes.
    float dx = (x0 - x1) * 0.5f, dy = (y0 - y1) * 0.5f;
    float x1p = cos_phi * dx + sin_phi * dy, y1p = -sin_phi * dx + cos_phi * dy;
    // 2. Scale radii up when no ellipse reaches both points (F.6.6).
    float lambda = (x1p * x1p) / (rx * rx) + (y1p * y1p) / (ry * ry);
    if (lambda > 1.0f) { float s = sqrtf(lambda); rx *= s; ry *= s; }
    // 3. Center in ellipse axes, then in user space.
    float num = rx * rx * ry * ry - rx * rx * y1p * y1p - ry * ry * x1p * x1p;
    float den = rx * rx * y1p * y1p + ry * ry * x1p * x1p;
    float coef = (den > 0.0f && num > 0.0f) ? sqrtf(num / den) : 0.0f;
    if (large_arc == sweep) coef = -coef;
    float cxp = coef * rx * y1p / ry, cyp = -coef * ry * x1p / rx;
    float ccx = cos_phi * cxp - sin_phi * cyp + (x0 + x1) * 0.5f;
    float ccy = sin_phi * cxp + cos_phi * cyp + (y0 + y1) * 0.5f;
    // 4. Start angle and signed sweep.
    float theta1 = atan2f((y1p - cyp) / ry, (x1p - cxp) / rx);
    float theta2 = atan2f((-y1p - cyp) / ry, (-x1p - cxp) / rx);
    float delta = theta2 - theta1;
    if (sweep && delta < 0.0f) delta += 2.0f * pi;
    if (!sweep && delta > 0.0f) delta -= 2.0f * pi;
    // 5. About one segment per 10 degrees, at least 4; the last lands exactly.
    int steps = (int)(fabsf(delta) / (pi / 18.0f)) + 1;
    if (steps < 4) steps = 4;
    for (int k = 1; k <= steps; k++) {
        float a = theta1 + delta * (float)k / (float)steps;
        float ex = rx * cosf(a), ey = ry * sinf(a);
        float nx = (k == steps) ? x1 : cos_phi * ex - sin_phi * ey + ccx;
        float ny = (k == steps) ? y1 : sin_phi * ex + cos_phi * ey + ccy;
        svg_line_to(poly, ox + nx * sx, oy + ny * sy);
    }
}

// Parses SVG path data `d` into `poly`, mapping user (x, y) to device
// (ox + x*sx, oy + y*sy). Stops at the first malformed command, as SVG
// renders the path up to the error.
static void svg_flatten(const uint8_t *d, int64_t d_len, float ox, float oy, float sx, float sy,
                        SvgPolyline *poly) {
    float cx = 0, cy = 0, sx0 = 0, sy0 = 0, px = 0, py = 0;
    uint8_t cmd = 0, prev_cmd = 0;
    int64_t i = 0;
    #define DEV_X(v) (ox + (v) * sx)
    #define DEV_Y(v) (oy + (v) * sy)
    while (i < d_len) {
        while (i < d_len && (d[i] <= 32 || d[i] == ',')) i++;
        if (i >= d_len) break;
        if ((d[i] >= 'A' && d[i] <= 'Z') || (d[i] >= 'a' && d[i] <= 'z')) {
            cmd = d[i++];
        } else if (cmd == 'M') cmd = 'L';
        else if (cmd == 'm') cmd = 'l';
        else if (cmd == 0) break;

        int ok = 1;
        int rel = (cmd >= 'a' && cmd <= 'z');
        uint8_t uc = rel ? (uint8_t)(cmd - 32) : cmd;
        if (uc == 'Z') {
            if (poly->sub_count > 0) poly->sub_closed[poly->sub_count - 1] = 1;
            cx = sx0; cy = sy0; prev_cmd = uc;
            continue;
        }
        // A command after Z without M starts a new subpath at the start point.
        if (uc != 'M' && prev_cmd == 'Z') svg_move_to(poly, DEV_X(cx), DEV_Y(cy));
        if (uc == 'M') {
            float x = svg_next_num(d, &i, d_len, &ok), y = svg_next_num(d, &i, d_len, &ok);
            if (!ok) break;
            cx = rel ? cx + x : x; cy = rel ? cy + y : y;
            sx0 = cx; sy0 = cy;
            svg_move_to(poly, DEV_X(cx), DEV_Y(cy));
        } else if (uc == 'L') {
            float x = svg_next_num(d, &i, d_len, &ok), y = svg_next_num(d, &i, d_len, &ok);
            if (!ok) break;
            cx = rel ? cx + x : x; cy = rel ? cy + y : y;
            svg_line_to(poly, DEV_X(cx), DEV_Y(cy));
        } else if (uc == 'H') {
            float x = svg_next_num(d, &i, d_len, &ok);
            if (!ok) break;
            cx = rel ? cx + x : x;
            svg_line_to(poly, DEV_X(cx), DEV_Y(cy));
        } else if (uc == 'V') {
            float y = svg_next_num(d, &i, d_len, &ok);
            if (!ok) break;
            cy = rel ? cy + y : y;
            svg_line_to(poly, DEV_X(cx), DEV_Y(cy));
        } else if (uc == 'C' || uc == 'S') {
            float x1 = 0, y1 = 0;
            if (uc == 'C') {
                x1 = svg_next_num(d, &i, d_len, &ok); y1 = svg_next_num(d, &i, d_len, &ok);
            }
            float x2 = svg_next_num(d, &i, d_len, &ok), y2 = svg_next_num(d, &i, d_len, &ok);
            float x  = svg_next_num(d, &i, d_len, &ok), y  = svg_next_num(d, &i, d_len, &ok);
            if (!ok) break;
            float ax1, ay1;
            if (uc == 'C') { ax1 = rel ? cx + x1 : x1; ay1 = rel ? cy + y1 : y1; }
            else {
                int smooth = (prev_cmd == 'C' || prev_cmd == 'S');
                ax1 = smooth ? 2*cx - px : cx; ay1 = smooth ? 2*cy - py : cy;
            }
            float ax2 = rel ? cx + x2 : x2, ay2 = rel ? cy + y2 : y2;
            float ax  = rel ? cx + x  : x,  ay  = rel ? cy + y  : y;
            svg_cubic_to(poly, DEV_X(cx), DEV_Y(cy), DEV_X(ax1), DEV_Y(ay1),
                         DEV_X(ax2), DEV_Y(ay2), DEV_X(ax), DEV_Y(ay));
            px = ax2; py = ay2; cx = ax; cy = ay;
        } else if (uc == 'Q' || uc == 'T') {
            float x1 = 0, y1 = 0;
            if (uc == 'Q') {
                x1 = svg_next_num(d, &i, d_len, &ok); y1 = svg_next_num(d, &i, d_len, &ok);
            }
            float x = svg_next_num(d, &i, d_len, &ok), y = svg_next_num(d, &i, d_len, &ok);
            if (!ok) break;
            float ax1, ay1;
            if (uc == 'Q') { ax1 = rel ? cx + x1 : x1; ay1 = rel ? cy + y1 : y1; }
            else {
                int smooth = (prev_cmd == 'Q' || prev_cmd == 'T');
                ax1 = smooth ? 2*cx - px : cx; ay1 = smooth ? 2*cy - py : cy;
            }
            float ax = rel ? cx + x : x, ay = rel ? cy + y : y;
            svg_quad_to(poly, DEV_X(cx), DEV_Y(cy), DEV_X(ax1), DEV_Y(ay1), DEV_X(ax), DEV_Y(ay));
            px = ax1; py = ay1; cx = ax; cy = ay;
        } else if (uc == 'A') {
            float rx = svg_next_num(d, &i, d_len, &ok), ry = svg_next_num(d, &i, d_len, &ok);
            float rot = svg_next_num(d, &i, d_len, &ok);
            float large = svg_next_num(d, &i, d_len, &ok), sweep = svg_next_num(d, &i, d_len, &ok);
            float x = svg_next_num(d, &i, d_len, &ok), y = svg_next_num(d, &i, d_len, &ok);
            if (!ok) break;
            float nx = rel ? cx + x : x, ny = rel ? cy + y : y;
            svg_arc_to(poly, ox, oy, sx, sy, cx, cy, rx, ry, rot, large != 0.0f, sweep != 0.0f, nx, ny);
            cx = nx; cy = ny;
        } else break;
        prev_cmd = uc;
    }
    #undef DEV_X
    #undef DEV_Y
}

// Growable edge list for the scan converter. The scan converter tests every
// edge on every sub-scanline, so one path may hold at most SVG_MAX_EDGES:
// twice the fill-only bound of one edge per point. A path that needs more
// (or runs out of memory) is marked overflowed and draws nothing, rather
// than an unclosed outline or a page-controlled stall.
enum { SVG_MAX_EDGES = 2 * SVG_MAX_POINTS };
typedef struct { SvgEdge *edges; int count, cap; int overflowed; } SvgEdgeList;

// Adds the edge (x0, y0) → (x1, y1); horizontal edges add nothing.
static void svg_push_edge(SvgEdgeList *list, float x0, float y0, float x1, float y1) {
    if (y0 == y1 || list->overflowed) return;
    if (list->count >= list->cap) {
        int cap = list->cap ? list->cap * 2 : 256;
        if (cap > SVG_MAX_EDGES) { list->overflowed = 1; return; }
        SvgEdge *grown = (SvgEdge *)realloc(list->edges, sizeof(SvgEdge) * (size_t)cap);
        if (!grown) { list->overflowed = 1; return; }
        list->edges = grown; list->cap = cap;
    }
    if (y0 < y1) list->edges[list->count++] = (SvgEdge){ x0, y0, x1, y1, 1 };
    else         list->edges[list->count++] = (SvgEdge){ x1, y1, x0, y0, -1 };
}

// Fills the region the edges enclose into the canvas in `argb` with 4x4
// supersampling; `evenodd` picks the fill rule, nonzero otherwise.
static void svg_fill_edges(const SvgEdgeList *list, uint32_t argb, uint8_t evenodd) {
    const SvgEdge *edges = list->edges;
    int ne = list->count;
    uint8_t sa = (uint8_t)((argb >> 24) & 0xFF);
    if (ne == 0 || sa == 0 || list->overflowed) return;
    uint8_t sr = (uint8_t)((argb >> 16) & 0xFF);
    uint8_t sg = (uint8_t)((argb >> 8) & 0xFF);
    uint8_t sb = (uint8_t)(argb & 0xFF);
    float miny = edges[0].y0, maxy = edges[0].y1;
    for (int e = 1; e < ne; e++) {
        if (edges[e].y0 < miny) miny = edges[e].y0;
        if (edges[e].y1 > maxy) maxy = edges[e].y1;
    }
    int iy0 = (int)miny; if (iy0 < 0) iy0 = 0;
    int iy1 = (int)maxy + 1; if (iy1 > (int)g_svg_h) iy1 = (int)g_svg_h;

    typedef struct { float x; int8_t dir; } SvgHit;
    SvgHit hits[512];
    uint8_t *cov = (uint8_t *)malloc(g_svg_w);
    if (!cov) return;

    for (int y = iy0; y < iy1; y++) {
        memset(cov, 0, g_svg_w);
        for (int sy_i = 0; sy_i < 4; sy_i++) {
            float scan_y = (float)y + ((float)sy_i + 0.5f) * 0.25f;
            int nh = 0;
            for (int e = 0; e < ne && nh < 512; e++) {
                if (edges[e].y0 <= scan_y && edges[e].y1 > scan_y) {
                    float t = (scan_y - edges[e].y0) / (edges[e].y1 - edges[e].y0);
                    hits[nh++] = (SvgHit){ edges[e].x0 + t * (edges[e].x1 - edges[e].x0), edges[e].dir };
                }
            }
            for (int a = 1; a < nh; a++) {
                SvgHit key = hits[a]; int b = a - 1;
                while (b >= 0 && hits[b].x > key.x) { hits[b + 1] = hits[b]; b--; }
                hits[b + 1] = key;
            }
            int wind = 0;
            for (int h = 0; h + 1 < nh; h++) {
                wind += hits[h].dir;
                int inside = evenodd ? ((h + 1) & 1) : (wind != 0);
                if (!inside) continue;
                int x0 = (int)(hits[h].x * 4.0f), x1 = (int)(hits[h + 1].x * 4.0f);
                if (x0 < 0) x0 = 0;
                if (x1 > (int)g_svg_w * 4) x1 = (int)g_svg_w * 4;
                for (int sx_i = x0; sx_i < x1; sx_i++) cov[sx_i >> 2]++;
            }
        }
        for (uint32_t x = 0; x < g_svg_w; x++) {
            if (cov[x] == 0) continue;
            uint32_t a = ((uint32_t)cov[x] * (uint32_t)sa) / 16U;
            if (a == 0) continue;
            uint8_t *dst = g_svg_buf + ((size_t)y * g_svg_w + x) * 4;
            uint32_t inv = 255U - a;
            dst[0] = (uint8_t)((sr * a + dst[0] * inv) / 255U);
            dst[1] = (uint8_t)((sg * a + dst[1] * inv) / 255U);
            dst[2] = (uint8_t)((sb * a + dst[2] * inv) / 255U);
            uint32_t da = a + (dst[3] * inv) / 255U;
            dst[3] = (uint8_t)(da > 255U ? 255U : da);
            g_svg_drawn = 1;
        }
    }
    free(cov);
}

void hokka_svg_path(const uint8_t *d, int64_t d_len, float ox, float oy, float sx, float sy,
                    uint32_t argb_color, uint8_t evenodd) {
    if (!g_svg_buf || !d || d_len <= 0 || (argb_color >> 24) == 0) return;
    SvgPolyline *poly = (SvgPolyline *)malloc(sizeof(SvgPolyline));
    if (!poly) return;
    poly->point_count = 0; poly->sub_count = 0;
    svg_flatten(d, d_len, ox, oy, sx, sy, poly);
    // Every subpath is filled as if closed (SVG 1.1 §11.3).
    SvgEdgeList list = { NULL, 0, 0, 0 };
    for (int s = 0; s < poly->sub_count; s++) {
        int first, count;
        svg_subpath(poly, s, &first, &count);
        for (int k = 0; k < count; k++) {
            int a = first + k, b = first + (k + 1) % count;
            svg_push_edge(&list, poly->x[a], poly->y[a], poly->x[b], poly->y[b]);
        }
    }
    svg_fill_edges(&list, argb_color, evenodd);
    free(list.edges);
    free(poly);
}

// Adds a disc of radius `r` at (cx, cy), wound the same way as stroke quads.
// A disc wholly off the canvas adds nothing.
static void svg_push_disc(SvgEdgeList *list, float cx, float cy, float r) {
    if (cx + r < 0.0f || cy + r < 0.0f || cx - r > (float)g_svg_w || cy - r > (float)g_svg_h) return;
    int sides = (int)(r * 2.0f);
    if (sides < 6) sides = 6;
    if (sides > 16) sides = 16;
    const float step = -6.28318530718f / (float)sides;   // clockwise, as the quads
    float px = cx + r, py = cy;
    for (int k = 1; k <= sides; k++) {
        float nx = cx + r * cosf(step * (float)k), ny = cy + r * sinf(step * (float)k);
        svg_push_edge(list, px, py, nx, ny);
        px = nx; py = ny;
    }
}

// Adds segment (x0, y0) → (x1, y1) widened by `half` on both sides; `ext0` /
// `ext1` lengthen it past its ends (square caps).
static void svg_push_segment(SvgEdgeList *list, float x0, float y0, float x1, float y1,
                             float half, float ext0, float ext1) {
    float dx = x1 - x0, dy = y1 - y0, len = sqrtf(dx * dx + dy * dy);
    if (len <= 0.0f) return;
    dx /= len; dy /= len;
    x0 -= dx * ext0; y0 -= dy * ext0;
    x1 += dx * ext1; y1 += dy * ext1;
    float nx = -dy * half, ny = dx * half;
    svg_push_edge(list, x0 + nx, y0 + ny, x1 + nx, y1 + ny);
    svg_push_edge(list, x1 + nx, y1 + ny, x1 - nx, y1 - ny);
    svg_push_edge(list, x1 - nx, y1 - ny, x0 - nx, y0 - ny);
    svg_push_edge(list, x0 - nx, y0 - ny, x0 + nx, y0 + ny);
}

void hokka_svg_stroke(const uint8_t *d, int64_t d_len, float ox, float oy, float sx, float sy,
                      uint32_t argb_color, float width_px, uint8_t linecap) {
    if (!g_svg_buf || !d || d_len <= 0 || (argb_color >> 24) == 0) return;
    if (!(width_px > 0.0f) || width_px > 4096.0f) return;
    SvgPolyline *poly = (SvgPolyline *)malloc(sizeof(SvgPolyline));
    if (!poly) return;
    poly->point_count = 0; poly->sub_count = 0;
    svg_flatten(d, d_len, ox, oy, sx, sy, poly);
    float half = width_px * 0.5f;
    // Every piece has the same winding, so nonzero fill paints their union.
    SvgEdgeList list = { NULL, 0, 0, 0 };
    for (int s = 0; s < poly->sub_count; s++) {
        int first, count;
        svg_subpath(poly, s, &first, &count);
        int closed = poly->sub_closed[s];
        int segments = closed ? count : count - 1;
        for (int k = 0; k < segments; k++) {
            int a = first + k, b = first + (k + 1) % count;
            int open_start = !closed && k == 0, open_end = !closed && k == segments - 1;
            float ext0 = (open_start && linecap == 2) ? half : 0.0f;
            float ext1 = (open_end && linecap == 2) ? half : 0.0f;
            svg_push_segment(&list, poly->x[a], poly->y[a], poly->x[b], poly->y[b], half, ext0, ext1);
        }
        // Joins are round, and so are round caps.
        // SKIP: miter and bevel joins draw round; icons use round joins.
        for (int k = 0; k < count; k++) {
            int end_point = !closed && (k == 0 || k == count - 1);
            if (end_point && linecap != 1) continue;
            if (count == 1 && linecap != 1) continue;
            svg_push_disc(&list, poly->x[first + k], poly->y[first + k], half);
        }
    }
    svg_fill_edges(&list, argb_color, 0);
    free(list.edges);
    free(poly);
}

// Ids of recently finished SVG rasters, so an unchanged <svg> laid out again
// (a relayout, a rebuilt chrome document) reuses its image instead of adding
// one per layout. Checked against the table's pixels, never trusted blindly.
enum { SVG_REUSE_SLOTS = 64 };   // covers every icon / colour pair of the chrome
static uint32_t g_svg_recent[SVG_REUSE_SLOTS];
static uint32_t g_svg_recent_next;

// The id of a resident image equal to `w` x `h` `rgba`, or 0.
static uint32_t svg_find_equal(const uint8_t *rgba, uint32_t w, uint32_t h) {
    for (uint32_t i = 0; i < SVG_REUSE_SLOTS; i++) {
        uint32_t id = g_svg_recent[i], iw = 0, ih = 0;
        if (id == 0) continue;
        const uint8_t *px = hokka_image_pixels(id, &iw, &ih);
        if (px && iw == w && ih == h && memcmp(px, rgba, (size_t)w * h * 4) == 0) return id;
    }
    return 0;
}

uint32_t hokka_svg_finish(void) {
    if (!g_svg_buf) return 0;
    uint8_t *buf = g_svg_buf;
    uint32_t w = g_svg_w, h = g_svg_h;
    g_svg_buf = NULL; g_svg_w = 0; g_svg_h = 0;
    size_t sz = (size_t)w * h * 4;
    uint32_t same = g_svg_drawn ? svg_find_equal(buf, w, h) : 0;
    if (!g_svg_drawn || same) {
        stats_pending_sub(sz);
        hokka_image_release_reservation(sz);
        free(buf);
        return same;
    }
    stats_decoded(sz);
#ifdef __APPLE__
    stats_pending_sub(sz);
    hokka_image_release_reservation(sz);
    free(buf);
    return 0;
#else
    uint32_t id = adopt_decoded_rgba(buf, w, h);
    if (id) {
        g_svg_recent[g_svg_recent_next] = id;
        g_svg_recent_next = (g_svg_recent_next + 1) % SVG_REUSE_SLOTS;
    }
    return id;
#endif
}
