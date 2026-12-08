// ============================================================================
// host/wgpu_present.h — Portable webgpu.h bounded-staging surface presenter
// ============================================================================
//
// WHY
//   Shares the bounded 2-slot staging ring, non-blocking GPU poll, and
//   fullscreen blit pipeline across native shells (macOS Metal, Windows
//   DX12/Vulkan) so neither platform duplicates wgpu boilerplate or suffers
//   unbounded wgpuQueueWriteTexture staging spikes.
//
// WHAT
//   Manages WGPUDevice, WGPUQueue, swapchain surface, viewport BGRA8 texture,
//   2-slot MapWrite|CopySrc staging buffers, and on-demand presentation.
//
// WHERE
//   host/hokka_backend.c (Tier 1) ──calls──▶ host/wgpu_present.c
//
// INVARIANTS
//   - Zero OS-specific headers (pure C + webgpu.h / wgpu.h).
//   - Strictly draw-on-demand: zero idle GPU frames.
//   - Bounded to at most 2 in-flight GPU frames; blocks only when a caller
//     asks via hokka_wgpu_wait_slot().
//   - Never calls back into Goose from WebGPU callbacks [M:Y8].
//
// MONOGRAPH   [M:I9] [M:Y8] [M:0.5.2§10b] [M:0.7.0§4.2] [M:M1c]
// ============================================================================

#pragma once

#include <stddef.h>
#include <stdint.h>
#include "webgpu/webgpu.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct HokkaWgpuSurface HokkaWgpuSurface;

// Creates a presenter taking ownership of `instance` and `surface`. Returns NULL on failure.
HokkaWgpuSurface *hokka_wgpu_create(WGPUInstance instance, WGPUSurface surface,
                                    uint32_t width_px, uint32_t height_px);

// Resizes the swapchain surface, viewport texture, and 2-slot staging buffers.
void hokka_wgpu_resize(HokkaWgpuSurface *s, uint32_t width_px, uint32_t height_px);

// Returns the 256-byte-aligned row stride in bytes for the CPU BGRA8 pixel buffer.
uint32_t hokka_wgpu_bytes_per_row(const HokkaWgpuSurface *s);

// Returns total byte size (bytes_per_row * height_px) expected by hokka_wgpu_present_pixels.
size_t hokka_wgpu_frame_bytes(const HokkaWgpuSurface *s);

// Returns 1 if a staging slot is free and in-flight frames < 2; 0 otherwise.
int hokka_wgpu_can_present(HokkaWgpuSurface *s);

// Copies `bgra_pixels` (`src_stride` bytes per row) into the next mapped
// staging slot, blits, and presents. Returns 1 on success, 0 if skipped
// (queue full / surface unavailable).
int hokka_wgpu_present_pixels(HokkaWgpuSurface *s, const void *bgra_pixels, uint32_t src_stride);

// Blocks on the GPU (bounded) until a staging slot is free.
void hokka_wgpu_wait_slot(HokkaWgpuSurface *s);

// Polls WebGPU non-blockingly to retire completed GPU submissions and staging maps.
void hokka_wgpu_poll(HokkaWgpuSurface *s);

// Returns the number of currently in-flight GPU frame submissions.
uint32_t hokka_wgpu_in_flight(const HokkaWgpuSurface *s);

// Returns total WebGPU frames presented by this surface.
uint64_t hokka_wgpu_frame_count(const HokkaWgpuSurface *s);

// Drains in-flight GPU work and releases all WebGPU objects.
void hokka_wgpu_destroy(HokkaWgpuSurface *s);

#ifdef __cplusplus
}
#endif
