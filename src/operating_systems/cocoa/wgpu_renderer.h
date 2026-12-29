// ============================================================================
// src/operating_systems/cocoa/wgpu_renderer.h — webgpu.h (wgpu-native) draw-on-demand renderer API
// ============================================================================
//
// WHY
//   Encapsulates Hokka's webgpu.h GPU presentation over a macOS CAMetalLayer
//   so the AppKit shell stays thin and draw-on-demand [M:I9] [M:0.5.2§10b].
//
// WHAT
//   Declares HokkaRenderer lifecycle, resize, and on-demand Scene IR draw API.
//
// WHERE
//   macos/main.m (AppKit shell) ──calls──▶ macos/wgpu_renderer.m (webgpu.h)
//                                           │ reads Goose Scene IR via
//                                           │ hokka_scene_* exports
//
// INVARIANTS
//   - Never runs a continuous display link; draws only when explicitly invoked.
//   - All calls run on the main AppKit / goose_init thread [M:EXPORT_CONTRACT].
//
// MONOGRAPH   [M:I9] [M:Y8] [M:0.5.2§10b] [M:HOKKA_BACKEND] [M:M1c]
// ============================================================================

#pragma once

#import <QuartzCore/CAMetalLayer.h>
#include <stdint.h>

#include "render/gpu/backend.h"

typedef struct HokkaRenderer HokkaRenderer;

// Creates a renderer bound to `metalLayer`; the startup probe picks the
// presentation tier, `want` forces one (--backend) [M:HOKKA_BACKEND]. Logs the
// probe result to stderr. Returns NULL when no tier opens.
HokkaRenderer *hokka_renderer_create(CAMetalLayer *metalLayer, uint32_t width_px, uint32_t height_px,
                                     HokkaBackendTier want);

// Resizes the WebGPU swapchain surface and backing viewport texture.
void hokka_renderer_resize(HokkaRenderer *r, uint32_t width_px, uint32_t height_px);

// Renders the current Goose Scene IR at `(scroll_x, scroll_y)` (logical points) and
// `scale` (backingScaleFactor * zoom) in one WebGPU render pass.
int hokka_renderer_draw_at(HokkaRenderer *r, float scroll_x, float scroll_y, float scale);

// Renders the current Goose Scene IR at `scroll_y` (logical points) and `scale`
// (backingScaleFactor) in one WebGPU render pass. Returns 1 on success, 0 on skip/error.
int hokka_renderer_draw(HokkaRenderer *r, float scroll_y, float scale);

// Returns total WebGPU frames presented by this renderer (proves draw-on-demand).
uint64_t hokka_renderer_frame_count(const HokkaRenderer *r);

// Returns total frames rendered via the live GPU AR-SCC WGSL shader path.
uint64_t hokka_renderer_gpu_ar_scc_frames(const HokkaRenderer *r);

// Returns total frames that fell back to the CoreGraphics CPU rasterizer.
uint64_t hokka_renderer_fallback_frames(const HokkaRenderer *r);

// Prints a single-line summary of backend usage and fallback counts to stderr.
void hokka_renderer_print_summary(const HokkaRenderer *r);

// Polls WebGPU/Metal non-blockingly to retire completed GPU submissions and staging buffers.
void hokka_renderer_poll(HokkaRenderer *r);

// Returns the number of currently in-flight GPU frame submissions.
uint32_t hokka_renderer_in_flight(const HokkaRenderer *r);

// Clears cached CGImageRef wrappers (call when Goose image store is cleared on navigation).
void hokka_renderer_clear_image_cache(HokkaRenderer *r);

// Releases all WebGPU objects and buffers.
void hokka_renderer_destroy(HokkaRenderer *r);

// Paints chrome Scene IR items [first, end) of the chrome document
// (hokka_doc_select(1)) into `cg`, a y-down context such as a flipped NSView's,
// over `width` x `height` points with the page's CoreGraphics scene painter,
// first filling it with `clear_argb` when its alpha is not 0. The Hokka UI window frame paints its layer below the page
// and its layer above the page with it (#148).
void hokka_renderer_paint_chrome_range_cg(CGContextRef cg, float width, float height,
                                          uint32_t first, uint32_t end, uint32_t clear_argb);
