// ============================================================================
// src/operating_systems/win32/devtools_win.h — Native Direct2D + DirectWrite DevTools painter API
// ============================================================================
//
// WHY
//   Bridges Hokka's portable C11 DevTools UI engine (host/devtools_ui.h) to
//   Windows Direct2D and DirectWrite without duplicating layout, panels, or
//   color palettes [M:Y5] [M:0.5.2§10b].
//
// WHAT
//   - HokkaDevToolsWin: owns cached DirectWrite text formats (Segoe UI Variable
//     / Segoe UI, Cascadia Mono / Consolas) and the 9 SVG vector panel icons
//     from devtools.py.
//   - hokka_devtools_win_render(): renders HokkaDevToolsUI onto any caller-owned
//     ID2D1RenderTarget (live HWND target or WIC bitmap target), with High
//     Contrast system-color fallback.
//   - hokka_devtools_win_save_png(): standalone WIC PNG export helper.
//
// WHERE
//   windows/hokka_ui.cpp, windows/main.cpp ──calls──▶ windows/devtools_win.cpp
//                                                        ├──uses──▶ host/devtools_ui.h
//                                                        └──uses──▶ windows/hokka_theme.h
//
// INVARIANTS
//   - Strictly leaf C++: no callback ever re-enters Goose [M:Y8].
//   - Caller owns ID2D1RenderTarget BeginDraw/EndDraw in render(); save_png()
//     creates and commits its own WIC target.
//   - All coordinates are logical DIPs; render target DPI handles scaling.
//
// MONOGRAPH   [M:Y5] [M:Y8] [M:0.5.2§10b] [M:M1c]
// ============================================================================

#pragma once

#include <stdint.h>
#include <windows.h>
#include <d2d1.h>
#include <dwrite.h>
#include <wincodec.h>

#include "developer_tools/core.h"
#include "developer_tools/ui.h"

struct HokkaDevToolsWin;

// Creates the Direct2D/DirectWrite DevTools painter resources (icons, stroke,
// font family detection). Does not own `d2d` or `dw`. Returns NULL on failure.
HokkaDevToolsWin *hokka_devtools_win_create(ID2D1Factory *d2d, IDWriteFactory *dw);

// Releases all cached DirectWrite formats, icon geometries, and stroke styles.
void hokka_devtools_win_destroy(HokkaDevToolsWin *w);

// Renders `ui` + `dt` into [origin_x, origin_y, origin_x+width, origin_y+height]
// (logical DIPs) inside an active BeginDraw()/EndDraw() block on `rt`.
void hokka_devtools_win_render(HokkaDevToolsWin *w, HokkaDevToolsUI *ui,
                               const HokkaDevTools *dt, ID2D1RenderTarget *rt,
                               float origin_x, float origin_y,
                               float width, float height, int dark);

// Renders `ui` + `dt` onto a fresh WIC bitmap (width_px x height_px at dpi_scale)
// and encodes a PNG file at `png_path`. Returns 0 on success.
int hokka_devtools_win_save_png(HokkaDevToolsWin *w, HokkaDevToolsUI *ui,
                                const HokkaDevTools *dt, IWICImagingFactory *wic,
                                ID2D1Factory *d2d, uint32_t width_px, uint32_t height_px,
                                float dpi_scale, int dark, const wchar_t *png_path);
