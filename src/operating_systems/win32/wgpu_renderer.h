// ============================================================================
// src/operating_systems/win32/wgpu_renderer.h — Direct2D Scene IR renderer API for Win32
// ============================================================================
//
// WHY
//   Encapsulates Scene IR rasterisation and presentation over a Win32 HWND so
//   the Win32 shell stays thin and draw-on-demand [M:I9] [M:0.5.2§10b]. The
//   presentation tier comes from hokka_backend.h [M:HOKKA_BACKEND].
//
// WHAT
//   Declares HokkaWinRenderer lifecycle, resize, on-demand Scene IR draw,
//   runtime CPU/GPU backend switching with idle GPU teardown, the startup
//   probe result, and headless PNG capture (hwnd == NULL).
//
// WHERE
//   windows main shell ──calls──▶ windows/wgpu_renderer.cpp (this API)
//                                  │ reads Goose Scene IR via
//                                  │ hokka_scene_* exports
//
// INVARIANTS
//   - Never runs a continuous frame loop; draws only when explicitly invoked.
//   - All calls run on the main / goose_init thread [M:EXPORT_CONTRACT].
//   - No callback ever re-enters Goose [M:Y8].
//
// MONOGRAPH   [M:I9] [M:0.5.2§10b] [M:HOKKA_BACKEND] [M:M1c]
// ============================================================================

#pragma once
#include <stdint.h>
#include <windows.h>

#include "render/gpu/backend.h"

struct HokkaWinRenderer;

// Creates a renderer bound to `hwnd`, or headless when `hwnd` is NULL
// (--screenshot mode: WIC bitmap + Direct2D only, no backend).
// `width`/`height` are physical pixels; `dpi_scale` maps logical -> physical.
// `want` forces a presentation tier (--backend); HOKKA_TIER_AUTO probes.
// Returns NULL only when the raster side fails; a failed probe still returns
// a renderer whose probe result says why nothing can be presented.
HokkaWinRenderer *hokka_win_renderer_create(HWND hwnd, uint32_t width, uint32_t height, float dpi_scale,
                                            HokkaBackendTier want);

// Copies the startup probe result (tier, cost, reason) into `out`.
void hokka_win_renderer_probe(const HokkaWinRenderer *r, HokkaBackendProbe *out);

// Returns the currently active presentation backend tier (or HOKKA_TIER_NONE).
HokkaBackendTier hokka_win_renderer_tier(const HokkaWinRenderer *renderer);

// Declares whether the active page currently requires GPU presentation (canvas,
// video, or heavy compositing). When `needed` is true and a window is bound,
// switches from CPU to GPU (falling back gracefully if unavailable). When false,
// keeps GPU alive until hokka_win_renderer_reclaim_idle_gpu() tears it down.
// Returns 1 if a GPU tier is active afterwards, 0 otherwise.
int hokka_win_renderer_set_gpu_demand(HokkaWinRenderer *renderer, bool needed);

// Releases an idle GPU backend (device, textures, staging buffers, instance)
// and switches back to the CPU framebuffer presenter when GPU has not been
// demanded for at least `idle_timeout_ms`. Returns true if a switch occurred.
bool hokka_win_renderer_reclaim_idle_gpu(HokkaWinRenderer *renderer, uint64_t idle_timeout_ms);

// Resizes the WIC raster target (and, when windowed, the WebGPU surface).
void hokka_win_renderer_resize(HokkaWinRenderer *r, uint32_t width, uint32_t height, float dpi_scale);

// Makes the chrome document the whole window (#148): it paints below and,
// from chrome item `over_first` on, above the page, which fills (x, y, w, h)
// in logical px. `on` false returns to the page-only frame.
void hokka_win_renderer_set_shell(HokkaWinRenderer *r, bool on, float x, float y, float w, float h,
                                  uint32_t over_first);

// Renders the current Goose Scene IR at `scroll_y` (logical px) in one pass
// and presents it (windowed only; no-op headless).
void hokka_win_renderer_draw(HokkaWinRenderer *r, float scroll_y);

// Returns total frames presented by this renderer (proves draw-on-demand).
uint64_t hokka_win_renderer_frame_count(HokkaWinRenderer *r);

// Rasterizes at `scroll_y` and encodes the WIC bitmap to PNG at `png_path`.
// Returns 0 on success, non-zero on failure. Works windowed and headless.
int hokka_win_renderer_save_png(HokkaWinRenderer *r, float scroll_y, const wchar_t *png_path);

// Copies the last rasterised BGRA8 frame into `dst` (`dst_stride` bytes per
// row, at least width*4, height rows). Returns 1 on success. Used by the
// Tier 1/Tier 3 pixel judge (#144) as the reference frame.
int hokka_win_renderer_copy_frame(HokkaWinRenderer *r, void *dst, uint32_t dst_stride);

// Size of the raster target in physical pixels.
void hokka_win_renderer_size(const HokkaWinRenderer *r, uint32_t *w, uint32_t *h);

// Releases the backend and all WIC and Direct2D objects.
void hokka_win_renderer_destroy(HokkaWinRenderer *r);
