// ============================================================================
// src/render/gpu/wgpu_present.h — Portable webgpu.h bounded-staging surface presenter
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
// MONOGRAPH   [M:I9] [M:Y8] [M:0.5.2§10b] [M:HOKKA_BACKEND] [M:M1c]
// ============================================================================

#pragma once

#include <stddef.h>
#include <stdint.h>
#include "webgpu/webgpu.h"
#include "render/compositing/ar_scc.h"
#include "render/compositing/damage.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct HokkaWgpuSurface HokkaWgpuSurface;

typedef struct {
    double upload_us;
    double acquire_us;
    double encode_us;
    double submit_us;
    double present_us;
    double last_gpu_exec_us; // Measured submit->workDone completion time of previous retired frame
    uint32_t gpu_ops_uploaded;
} HokkaWgpuFrameTiming;

// Wall time of each hokka_wgpu_create() step, for the E20 probe breakdown.
typedef struct {
    double adapter_ms;    // wgpuInstanceRequestAdapter + wait
    double device_ms;     // wgpuAdapterRequestDevice + wait
    double caps_ms;       // surface capability query
    double pipeline_ms;   // blit shader + pipeline + sampler
    double resources_ms;  // swapchain configure, viewport texture, staging ring
    char device[48];      // adapter device name, truncated
} HokkaWgpuCreatePhases;

// Phases of the most recent hokka_wgpu_create() call (zeros before any call).
void hokka_wgpu_create_phases(HokkaWgpuCreatePhases *out);

// Opens an adapter of `power` preference without a surface, and its device
// (prewarm, any thread). Returns 1 with both handles set, 0 with none.
int hokka_wgpu_open_device(WGPUInstance instance, WGPUPowerPreference power,
                           WGPUAdapter *adapter, WGPUDevice *device);

// Creates a presenter taking ownership of `instance` and `surface`, asking for
// an adapter of `power` preference — or adopting a prewarmed `adapter` +
// `device` pair (both or NULL; owned from here, also on failure).
// Returns NULL on failure.
HokkaWgpuSurface *hokka_wgpu_create(WGPUInstance instance, WGPUSurface surface,
                                    uint32_t width_px, uint32_t height_px,
                                    WGPUPowerPreference power,
                                    WGPUAdapter adapter, WGPUDevice device);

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

// Uploads only `rects[0..rect_count-1]` (when `rect_count > 0` and retained `page_tex`
// is valid) into the persistent `page_tex`, then blits full `page_tex` to the freshly
// acquired swapchain image (never assuming swapchain preservation). Records exact
// uploaded bytes in `out_upload_bytes` when non-NULL.
int hokka_wgpu_present_pixels_damaged(HokkaWgpuSurface *surface, const void *bgra_pixels,
                                      uint32_t source_stride,
                                      const HokkaDamageRect *rects, uint32_t rect_count,
                                      uint64_t *out_upload_bytes);

// Blocks on the GPU (bounded) until a staging slot is free.
void hokka_wgpu_wait_slot(HokkaWgpuSurface *s);

// Executes `plan` directly on the GPU via the WGSL AR-SCC fragment pipeline and presents
// to the swapchain without CPU pixel rasterization or staging-bitmap upload.
// Returns 1 on success, 0 on skip/error.
int hokka_wgpu_present_ar_scc(HokkaWgpuSurface *s, const ArSccPlan *plan, float scale,
                              HokkaWgpuFrameTiming *timing_out);

// Executes `plan` into retained `page_tex` clipped to `rects[0..rect_count-1]` via
// hardware scissor rects (`WGPULoadOp_Load` when `page_tex` is valid), then blits
// `page_tex` to the freshly acquired swapchain image.
int hokka_wgpu_present_ar_scc_damaged(HokkaWgpuSurface *surface, const ArSccPlan *plan, float scale,
                                      const HokkaDamageRect *rects, uint32_t rect_count,
                                      HokkaWgpuFrameTiming *timing_out);

// Returns total frames presented via the native GPU AR-SCC shader path.
uint64_t hokka_wgpu_ar_scc_frame_count(const HokkaWgpuSurface *s);

// Returns measured GPU queue submit->workDone duration (us) of the most recently retired frame.
double hokka_wgpu_last_gpu_exec_us(const HokkaWgpuSurface *s);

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
