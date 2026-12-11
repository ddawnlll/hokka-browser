// ============================================================================
// windows/wgpu_renderer.h — Direct2D Scene IR renderer API for Win32
// ============================================================================
//
// WHY
//   Encapsulates Scene IR rasterisation and presentation over a Win32 HWND so
//   the Win32 shell stays thin and draw-on-demand [M:I9] [M:0.5.2§10b]. The
//   presentation tier comes from hokka_backend.h [M:HOKKA_BACKEND].
//
// WHAT
//   Declares HokkaWinRenderer lifecycle, resize, on-demand Scene IR draw,
//   the startup probe result, and headless PNG capture (hwnd == NULL).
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

#include "hokka_backend.h"
#include "devtools_ui.h"   // HokkaDevToolsUI / HokkaDevTools for the docked pane (#201)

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

// Resizes the WIC raster target (and, when windowed, the WebGPU surface).
void hokka_win_renderer_resize(HokkaWinRenderer *r, uint32_t width, uint32_t height, float dpi_scale);

// Reserves `band_px` logical px at the top of each frame for the Hokka UI
// chrome document (#197); 0 turns it off. The page is drawn below it.
void hokka_win_renderer_set_chrome_band(HokkaWinRenderer *r, float band_px);

// Makes the chrome document the whole window (#148): it paints below and,
// from chrome item `over_first` on, above the page, which fills (x, y, w, h)
// in logical px. `on` false returns to the page-only (or band) frame.
void hokka_win_renderer_set_shell(HokkaWinRenderer *r, bool on, float x, float y, float w, float h,
                                  uint32_t over_first);

// Docks the shared DevTools UI into the shell frame at (x, y, w, h) logical px
// (#201), with a 1 DIP divider at `divider_x` (< 0: none). `ui` NULL removes it.
// Both pointers must outlive the renderer's next frame.
void hokka_win_renderer_set_devtools(HokkaWinRenderer *r, HokkaDevToolsUI *ui,
                                     const HokkaDevTools *dt, float x, float y, float w, float h,
                                     float divider_x, uint32_t line_argb, int dark);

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
