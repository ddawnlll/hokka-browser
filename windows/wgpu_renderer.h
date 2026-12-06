// ============================================================================
// windows/wgpu_renderer.h — webgpu.h (wgpu-native) DX12 renderer API for Win32
// ============================================================================
//
// WHY
//   Encapsulates Hokka's webgpu.h GPU presentation over a Win32 HWND so the
//   Win32 shell stays thin and draw-on-demand [M:I9] [M:0.5.2§10b].
//
// WHAT
//   Declares HokkaWinRenderer lifecycle, resize, on-demand Scene IR draw, and
//   headless PNG capture (hwnd == NULL, --screenshot mode).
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
// MONOGRAPH   [M:I9] [M:0.5.2§10b] [M:M1c]
// ============================================================================

#pragma once
#include <stdint.h>
#include <windows.h>

struct HokkaWinRenderer;

// Creates a renderer bound to `hwnd`, or headless when `hwnd` is NULL
// (--screenshot mode: WIC bitmap + Direct2D only, no WGPU surface).
// `width`/`height` are physical pixels; `dpi_scale` maps logical -> physical.
// Returns NULL on failure.
HokkaWinRenderer *hokka_win_renderer_create(HWND hwnd, uint32_t width, uint32_t height, float dpi_scale);

// Resizes the WIC raster target (and, when windowed, the WebGPU surface).
void hokka_win_renderer_resize(HokkaWinRenderer *r, uint32_t width, uint32_t height, float dpi_scale);

// Renders the current Goose Scene IR at `scroll_y` (logical px) in one pass
// and presents it (windowed only; no-op headless).
void hokka_win_renderer_draw(HokkaWinRenderer *r, float scroll_y);

// Returns total frames presented by this renderer (proves draw-on-demand).
uint64_t hokka_win_renderer_frame_count(HokkaWinRenderer *r);

// Rasterizes at `scroll_y` and encodes the WIC bitmap to PNG at `png_path`.
// Returns 0 on success, non-zero on failure. Works windowed and headless.
int hokka_win_renderer_save_png(HokkaWinRenderer *r, float scroll_y, const wchar_t *png_path);

// Releases all WebGPU, WIC, and Direct2D objects.
void hokka_win_renderer_destroy(HokkaWinRenderer *r);
