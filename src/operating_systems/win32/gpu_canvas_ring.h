// ============================================================================
// src/operating_systems/win32/gpu_canvas_ring.h — Double-buffered seqlock canvas ring & CPU blend
// ============================================================================
//
// WHY
//   DXGI shared handles require opening a hardware D3D device in the main
//   process, which loads GPU drivers into the browser process. Instead, the
//   helper process renders into an offscreen wgpu texture, reads pixels back
//   into a double-buffered CreateFileMapping ring guarded by a seqlock, and
//   the parent blends dirty rects onto its CPU framebuffer with deterministic
//   integer math (zero GPU DLLs in parent) [M:HOKKA_BACKEND] [M:I1].
//
// WHAT
//   - HokkaCanvasRingHeader: seqlock + 2-slot BGRA8 premultiplied frame ring.
//   - hokka_canvas_blend_bgra_rect(): deterministic integer source-over blend.
//   - hokka_canvas_expected_pattern(): exact reference pixels for the test
//     clear + scissor pattern (Gate D2).
//   - HokkaGpuOffscreenCanvas: helper-side wgpu texture + readback staging
//     buffer + fullscreen-triangle scissor renderer (no shared handle).
//
// WHERE
//   helper (--gpu-process) ──writes──▶ shared memory ring ──reads──▶ parent
//
// INVARIANTS
//   - Parent never loads wgpu_native.dll, d3d12.dll, or any GPU driver ICD.
//   - Seqlock seq is odd while writing, even when a complete frame is visible.
//   - Integer blend formula:
//       inv_a = 255 - src_a
//       out_c = min(255, src_c + (dst_c * inv_a + 127) / 255)
//
// MONOGRAPH   [M:HOKKA_BACKEND] [M:I1] [M:Y8]
// ============================================================================

#pragma once

#include <stdint.h>
#include <windows.h>

#ifdef __cplusplus
extern "C" {
#endif

// Header at offset 0 of the double-buffered canvas shared memory mapping.
// Followed by slot 0 and slot 1, each `slot_bytes` (width * height * 4) bytes.
typedef struct {
    volatile LONG seq;         // odd = writer active, even = complete frame
    uint32_t width_px;
    uint32_t height_px;
    uint32_t stride_bytes;     // width_px * 4 (tightly packed premultiplied BGRA8)
    uint32_t slot_bytes;
    uint32_t slot_index;       // 0 or 1 of latest complete frame
    uint32_t frame_id;
    uint32_t dirty_x;
    uint32_t dirty_y;
    uint32_t dirty_w;
    uint32_t dirty_h;
} HokkaCanvasRingHeader;

// Total mapping byte size for a double-buffered canvas of `width_px x height_px`.
size_t hokka_canvas_ring_bytes(uint32_t width_px, uint32_t height_px);

// Returns a pointer to slot 0 or slot 1 inside a mapped ring.
uint8_t *hokka_canvas_ring_slot_ptr(void *mapping, uint32_t slot_index);

// Writes a complete premultiplied BGRA8 frame into the inactive ring slot
// under the seqlock protocol. Returns the written frame_id.
uint32_t hokka_canvas_ring_write(void *mapping, const uint8_t *src_bgra,
                                 uint32_t src_stride, uint32_t width_px, uint32_t height_px,
                                 uint32_t dirty_x, uint32_t dirty_y,
                                 uint32_t dirty_w, uint32_t dirty_h);

// Deterministic integer premultiplied BGRA8 source-over blend of `src` placed
// at (dst_x, dst_y) inside `dst_fb`, restricted to the dirty rectangle inside
// the canvas. No floating point is used.
void hokka_canvas_blend_bgra_rect(uint8_t *dst_fb, uint32_t dst_w, uint32_t dst_h,
                                  uint32_t dst_stride, int32_t dst_x, int32_t dst_y,
                                  const uint8_t *src_bgra, uint32_t src_w, uint32_t src_h,
                                  uint32_t src_stride,
                                  uint32_t dirty_x, uint32_t dirty_y,
                                  uint32_t dirty_w, uint32_t dirty_h);

// Reads the latest complete frame from the seqlock ring and blends its dirty
// rectangle into `dst_fb` without tearing. Returns 1 when a new frame was
// composited, 0 if none was newer than `*io_last_seq`.
int hokka_canvas_ring_composite(void *mapping, LONG *io_last_seq,
                                uint8_t *dst_fb, uint32_t dst_w, uint32_t dst_h,
                                uint32_t dst_stride, int32_t dst_x, int32_t dst_y);

// Writes the mathematically expected premultiplied BGRA8 test pattern
// (clear + 3 scissor rects) into `out_bgra` (stride = width_px * 4).
void hokka_canvas_expected_pattern(uint8_t *out_bgra, uint32_t width_px, uint32_t height_px);

// Helper-side offscreen wgpu canvas renderer (no swapchain, no shared handle).
// Draws the deterministic test pattern and reads back premultiplied BGRA8 into
// the ring. Returns 0 on success, nonzero on failure.
int hokka_gpu_canvas_run_readback_pattern(uint32_t width_px, uint32_t height_px,
                                          int high_power, void *ring_mapping,
                                          uint32_t iterations,
                                          double *out_open_ms,
                                          double *out_readback_ms_median,
                                          char *out_adapter, size_t adapter_cap,
                                          char *out_err, size_t err_cap);

#ifdef __cplusplus
}
#endif
