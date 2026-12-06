// ============================================================================
// core/image.h — Image decoder table for M1c <img> rendering
// ============================================================================
//
// WHY
//   Decodes PNG (Linux libpng), PNG/JPEG/GIF/WebP (macOS ImageIO), and
//   WIC formats (Windows) into contiguous RGBA8 buffers referenced by u32
//   img_id in Scene IR [M:I6] [M:M1c].
//
// WHAT
//   Declares hokka_image_decode_bytes(), hokka_image_pixels(),
//   hokka_image_clear_all(), and (macOS/Windows) the split decode_rgba/adopt pair.
//
// WHERE
//   CLI / macOS shell ──decodes fetched <img>──▶ core/image.c (windows/image_win.cpp on Windows)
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

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Decodes image bytes into an RGBA8 buffer and returns a 1-based img_id (0 on error).
uint32_t hokka_image_decode_bytes(const uint8_t *data, size_t len,
                                  uint32_t *out_w, uint32_t *out_h);

#if defined(__APPLE__) || defined(_WIN32)
// Stateless platform decode and allocation, safe on any thread. If a decoded buffer
// would exceed the shared 64 MiB image reservation budget, it frees it and returns NULL.
// Otherwise the caller owns it and must pass it to hokka_image_adopt() or free it.
uint8_t *hokka_image_decode_rgba(const uint8_t *data, size_t len,
                                 uint32_t *out_w, uint32_t *out_h);
// Atomically reserves a decoded-image allocation against the shared 64 MiB budget.
// Return false when the reservation would exceed the remaining budget.
bool hokka_image_reserve(size_t bytes);
// Returns a decoded buffer's reservation to the shared budget. NULL is a no-op.
void hokka_image_release_reservation(size_t bytes);
// Registers a decoded buffer on the engine thread; frees it and returns 0 if
// the fixed-size table is full or its actual allocation exceeds the budget.
uint32_t hokka_image_adopt(uint8_t *rgba, uint32_t w, uint32_t h);
#endif

// Returns a read-only pointer to RGBA8 pixels for `img_id`, or NULL if invalid.
const uint8_t *hokka_image_pixels(uint32_t img_id, uint32_t *out_w, uint32_t *out_h);

// Releases all decoded image pixel buffers [M:I1].
void hokka_image_clear_all(void);

// Returns total decoded RGBA8 bytes currently held in the image table.
size_t hokka_image_total_bytes(void);

#ifdef __cplusplus
}
#endif
