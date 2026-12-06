// ============================================================================
// core/image.h — Image decoder table for M1c <img> rendering
// ============================================================================
//
// WHY
//   Decodes PNG (Linux libpng) and PNG/JPEG/GIF/WebP (macOS ImageIO) images
//   into contiguous RGBA8 buffers referenced by u32 img_id in Scene IR [M:I6] [M:M1c].
//
// WHAT
//   Declares hokka_image_decode_bytes(), hokka_image_pixels(),
//   hokka_image_clear_all(), and (macOS) the split decode_rgba/adopt pair.
//
// WHERE
//   CLI / macOS shell ──decodes fetched <img>──▶ core/image.c
//   Renderer (PPM / webgpu.h) ──reads pixels──▶ core/image.c
//
// INVARIANTS
//   - Never calls back into Goose [M:Y8].
//   - Bounded image table (max 64 decoded images per document) and explicit
//     hokka_image_clear_all() on navigation/discard [M:I1].
//
// MONOGRAPH   [M:I1] [M:I6] [M:Y8] [M:M1c]
// ============================================================================

#pragma once

#include <stddef.h>
#include <stdint.h>

// Decodes image bytes into an RGBA8 buffer and returns a 1-based img_id (0 on error).
uint32_t hokka_image_decode_bytes(const uint8_t *data, size_t len,
                                  uint32_t *out_w, uint32_t *out_h);

#ifdef __APPLE__
// Stateless decode, safe on any thread. Caller owns the result or passes it to adopt().
uint8_t *hokka_image_decode_rgba(const uint8_t *data, size_t len, size_t max_bytes,
                                 uint32_t *out_w, uint32_t *out_h);
// Bytes still available under the decoded-image budget. Owner thread only.
size_t hokka_image_budget_left(void);
// Registers a decoded buffer on the engine thread; frees it and returns 0 over budget.
uint32_t hokka_image_adopt(uint8_t *rgba, uint32_t w, uint32_t h);
#endif

// Returns a read-only pointer to RGBA8 pixels for `img_id`, or NULL if invalid.
const uint8_t *hokka_image_pixels(uint32_t img_id, uint32_t *out_w, uint32_t *out_h);

// Releases all decoded image pixel buffers [M:I1].
void hokka_image_clear_all(void);

// Returns total decoded RGBA8 bytes currently held in the image table.
size_t hokka_image_total_bytes(void);
