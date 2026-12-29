// ============================================================================
// src/engine/images/decoder.h — Image decoder table for M1c <img> rendering
// ============================================================================
//
// WHY
//   Decodes PNG/JPEG (Linux libpng + libjpeg), PNG/JPEG/GIF/WebP (macOS ImageIO), and
//   WIC formats (Windows) into contiguous RGBA8 buffers referenced by u32
//   img_id in Scene IR [M:I6] [M:M1c].
//
// WHAT
//   Declares header probing, display-sized decode, hokka_image_pixels(),
//   hokka_image_clear_all(), the snapshot/discard ledger API, and
//   (macOS/Windows) the split decode_rgba/adopt pair.
//
// WHERE
//   CLI / macOS shell ──decodes fetched <img>──▶ core/image.c (windows/image_win.cpp on Windows)
//   Renderer (PPM / webgpu.h) ──reads pixels──▶ core/image.c
//
// INVARIANTS
//   - Never calls back into Goose [M:Y8].
//   - Bounded image table (max 128 decoded images per document) and explicit
//     hokka_image_clear_all() on navigation/discard [M:I1].
//
// MONOGRAPH   [M:I1] [M:I6] [M:Y8] [M:M1c]
// ============================================================================

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Reads intrinsic, orientation-adjusted dimensions from the image header without
// allocating RGBA. Returns false for corrupt or unsupported input.
bool hokka_image_probe(const uint8_t *data, size_t len,
                       uint32_t *out_w, uint32_t *out_h);

// Decodes no larger than the display target when possible, preserving aspect.
// A zero target means intrinsic size. Never upscales beyond the source.
// The returned buffer is owned by the caller and must be adopted or discarded.
uint8_t *hokka_image_decode_rgba_sized(const uint8_t *data, size_t len,
                                       uint32_t target_w, uint32_t target_h,
                                       uint32_t *out_w, uint32_t *out_h);

// Decodes image bytes into an RGBA8 buffer and returns a 1-based img_id (0 on error).
uint32_t hokka_image_decode_bytes(const uint8_t *data, size_t len,
                                  uint32_t *out_w, uint32_t *out_h);

// Sized variant of hokka_image_decode_bytes(); zero target means intrinsic.
uint32_t hokka_image_decode_bytes_sized(const uint8_t *data, size_t len,
                                        uint32_t target_w, uint32_t target_h,
                                        uint32_t *out_w, uint32_t *out_h);

// Atomically reserves a decoded-image allocation against the shared 64 MiB budget.
// Returns false when the reservation would exceed the remaining budget.
bool hokka_image_reserve(size_t bytes);
// Returns a decoded buffer's reservation to the shared budget. 0 is a no-op.
void hokka_image_release_reservation(size_t bytes);

// Tracks transient encoded buffer, decoder scratch, and GPU staging bytes.
void hokka_image_track_encoded(int64_t delta);
void hokka_image_track_scratch(int64_t delta);
void hokka_image_track_staging(int64_t delta);

// Byte-limited decode queue admission (replaces unbounded job-count concurrency).
// Returns false if `*cancel` becomes true while waiting.
bool hokka_image_queue_acquire(size_t est_bytes, const volatile int *cancel);
void hokka_image_queue_release(size_t est_bytes);

#if defined(__APPLE__) || defined(_WIN32)
// Stateless platform decode and allocation, safe on any thread. If a decoded buffer
// would exceed the shared 64 MiB image reservation budget, it frees it and returns NULL.
// Otherwise the caller owns it and must pass it to hokka_image_adopt() or free it.
uint8_t *hokka_image_decode_rgba(const uint8_t *data, size_t len,
                                 uint32_t *out_w, uint32_t *out_h);
// Registers a decoded buffer on the engine thread; frees it and returns 0 if
// the fixed-size table is full or its actual allocation exceeds the budget.
uint32_t hokka_image_adopt(uint8_t *rgba, uint32_t w, uint32_t h);
#endif

// Returns a read-only pointer to RGBA8 pixels for `img_id`, or NULL if invalid.
const uint8_t *hokka_image_pixels(uint32_t img_id, uint32_t *out_w, uint32_t *out_h);

// Returns the monotonic generation counter for `img_id` (0 if invalid/empty).
// Bumped on adopt, replace, evict, and clear_all to prevent pointer-aliasing reuse.
uint64_t hokka_image_generation(uint32_t img_id);

// Returns the global monotonic image-table generation counter.
uint64_t hokka_image_table_generation(void);

// Pins `img_id`'s CPU pixel buffer so it cannot be freed until `hokka_image_unpin_pixels`.
// Used by borrowed CGImageRef / GPU upload staging [M:I1].
const uint8_t *hokka_image_pin_pixels(uint32_t img_id, uint32_t *out_w, uint32_t *out_h,
                                      void **out_token);
void hokka_image_unpin_pixels(void *token);

// Releases unused CPU pixel backing after GPU upload completion when no CPU consumer remains.
bool hokka_image_release_cpu(uint32_t img_id);

// Frees one decoded buffer but keeps its table slot and metadata valid.
// The host must re-decode and hokka_image_replace_rgba() before painting it.
bool hokka_image_evict(uint32_t img_id);

// Replaces an evicted/empty slot with a freshly decoded buffer. The caller
// owns the buffer's reservation; on success the table owns both.
bool hokka_image_replace_rgba(uint32_t img_id, uint8_t *rgba, uint32_t w, uint32_t h);

// Releases all decoded image pixel buffers [M:I1].
void hokka_image_clear_all(void);

// Returns total decoded RGBA8 bytes currently held in the image table.
size_t hokka_image_total_bytes(void);

// Snapshot of the single image-memory ledger [M:I1] [M:M1c].
// Distinguishes retained (adopted) bytes from transient decode buffers and
// records peaks so hosts can attribute image residency without a second ledger.
typedef struct {
    uint32_t table_count;          // adopted images currently resident
    uint32_t table_capacity;       // HOKKA_MAX_IMAGES
    uint32_t max_dimension;        // HOKKA_MAX_IMG_DIM per axis
    uint32_t decode_count;         // successful decodes this process
    uint32_t decode_failures;      // decoder failures this process
    uint32_t budget_rejections;    // decodes refused by table/byte budget
    uint64_t resident_bytes;       // adopted RGBA bytes
    uint64_t resident_peak_bytes;  // peak adopted RGBA bytes
    uint64_t inflight_bytes;       // decoded RGBA not yet adopted/discarded
    uint64_t inflight_peak_bytes;  // peak concurrent decode buffers
    uint64_t owned_peak_bytes;     // peak (resident + inflight)
    uint64_t total_decoded_bytes;  // cumulative RGBA bytes produced
    uint64_t total_encoded_bytes;  // cumulative encoded bytes submitted
    uint64_t reserved_bytes;       // shared budget reservation (macOS/Windows)
    uint64_t budget_bytes;         // HOKKA_MAX_IMG_TOTAL_BYTES
    uint64_t encoded_inflight_bytes; // encoded bytes currently held by workers
    uint64_t encoded_peak_bytes;     // peak concurrent encoded bytes
    uint64_t scratch_inflight_bytes; // decoder scratch (e.g. ImageIO CGImage) in flight
    uint64_t scratch_peak_bytes;     // peak decoder scratch
    uint64_t staging_bytes;          // GPU upload staging / retired bytes
    uint64_t staging_peak_bytes;     // peak GPU staging bytes
    uint64_t freed_bytes;            // cumulative CPU RGBA bytes freed
    uint32_t queue_waits;            // times byte-limited decode queue throttled
    uint8_t uma_unified;             // 1 on Apple Silicon UMA (no CPU+GPU double-count)
} HokkaImageStats;

// Copies the current image-memory ledger snapshot into `out`. NULL is a no-op.
void hokka_image_stats(HokkaImageStats *out);

// Frees a decoded-but-not-adopted buffer and returns its bytes to the ledger.
// Hosts call this on navigation cancellation instead of free() so inflight
// attribution stays exact [M:I1]. The caller remains responsible for releasing
// any platform reservation before calling this.
void hokka_image_discard(uint8_t *rgba, uint32_t w, uint32_t h);

// Leaf SVG path rasterizer into bounded RGBA8 image table (#107).
void hokka_svg_begin(uint32_t w, uint32_t h);
void hokka_svg_path(const uint8_t *d, int64_t d_len, float ox, float oy, float sx, float sy,
                    uint32_t argb_color, uint8_t evenodd);
// Strokes path data `d` `width_px` wide; linecap 0 butt, 1 round, 2 square.
void hokka_svg_stroke(const uint8_t *d, int64_t d_len, float ox, float oy, float sx, float sy,
                      uint32_t argb_color, float width_px, uint8_t linecap);
uint32_t hokka_svg_finish(void);

#ifdef __cplusplus
}
#endif
