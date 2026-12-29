// ============================================================================
// src/operating_systems/win32/wgpu_renderer.cpp — Direct2D Scene IR raster + hokka_backend present
// ============================================================================
//
// WHY
//   Rasterises the persistent Goose Scene IR with DirectWrite/Direct2D and
//   hands the frame to the presentation tier the startup probe chose
//   [M:HOKKA_BACKEND], on demand with zero idle frames [M:I9]. This file no
//   longer owns any GPU objects: Tier 1 (webgpu.h -> DX12) lives in
//   host/hokka_backend.c + host/wgpu_present.c, shared with macOS.
//
// WHAT
//   1. Windowed (hwnd != NULL): opens a HokkaBackend over the HWND and keeps
//      the probe result (tier, cost, reason) for the shell to report. Supports
//      on-demand CPU <-> GPU switching and idle GPU teardown so CPU-only pages
//      never load wgpu_native.dll or keep a GPU device resident.
//   2. Headless (hwnd == NULL, --screenshot): WIC bitmap + Direct2D raster
//      target only, no backend at all, for PNG capture.
//   3. On each draw, rasterizes visible SceneItem records (rects, borders,
//      rounded corners, DirectWrite glyph runs, images) into an IWICBitmap
//      (32bppPBGRA) and presents it from the locked WIC memory.
//   4. hokka_win_renderer_copy_frame() hands the last frame to the TIER3
//      pixel judge (--tier-bench) as its reference [M:TIER3].
//   5. With the shell set (#148), the chrome document is the whole window:
//      its lower layer, then the page in the page rect, the docked DevTools
//      pane (#201), then its floating layer (command bar, flyouts), all in
//      one frame. Without it (offscreen bench and judge renders) the page
//      fills the frame.
//
// WHERE
//   windows main shell ──calls──▶ windows/wgpu_renderer.cpp (this file)
//                            ├──calls──▶ hokka_scene_* / hokka_canvas_bg_color
//                            │            (Goose core, build/hokka_core.h)
//                            ├──calls──▶ hokka_win_draw_text (core/shaper.c)
//                            ├──calls──▶ hokka_image_pixels  (src/engine/images/decoder.c)
//                            └──calls──▶ hokka_backend_*     (host/hokka_backend.c)
//
// INVARIANTS
//   - Strictly draw-on-demand: zero frames submitted when nothing changed.
//   - Viewport-culled: SceneItems completely outside [scroll_y, scroll_y+vh]
//     are skipped before rasterization.
//   - All calls run on the main / goose_init thread [M:EXPORT_CONTRACT].
//   - No callback ever re-enters Goose [M:Y8].
//   - Direct2D y-axis already points down, matching Goose Scene IR's
//     top-left origin, so no coordinate flip is needed (unlike CoreGraphics).
//
// MONOGRAPH   [M:I9] [M:Y8] [M:0.5.2§10b] [M:HOKKA_BACKEND] [M:M1c]
// ============================================================================

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <objbase.h>
#include <d2d1.h>
#include <d2d1helper.h>
#include <wincodec.h>

#include "hokka_core.h"
#include "engine/text/shaper.h"
#include "engine/images/decoder.h"
#include "render/rasterization/cpu/scene_painter.h"
#include "render/gpu/backend.h"
#include "wgpu_renderer.h"

struct HokkaWinRenderer {
    // Presentation backend chosen by the startup probe (NULL when headless
    // or when no tier could open) [M:HOKKA_BACKEND].
    HokkaBackend *backend;
    HokkaBackendProbe probe;
    uint64_t retired_frame_count;   // frames presented on prior backends
    uint64_t gpu_last_active_ms;    // GetTickCount64() of last GPU demand/draw
    bool gpu_demanded;              // true while current page requires GPU

    // Raster side (always present; also the headless PNG source).
    IWICImagingFactory *wic_factory;
    IWICBitmap *wic_bitmap;
    ID2D1Factory *d2d_factory;
    ID2D1RenderTarget *rt;
    ID2D1SolidColorBrush *brush;

    HWND hwnd;             // NULL in --screenshot (headless) mode
    uint32_t width_px;     // physical pixels
    uint32_t height_px;
    float dpi_scale;       // logical -> physical
    BOOL co_inited;        // we called CoInitializeEx and must balance it
    bool  shell_on;        // the chrome document covers the window (#148)
    float page_x, page_y, page_w, page_h;   // page viewport inside it, logical px
    uint32_t over_first;   // first chrome item painted above the page
};

// Converts a Hokka 0xAARRGGBB color to a D2D1_COLOR_F.
static D2D1_COLOR_F argb_to_colorf(uint32_t argb) {
    D2D1_COLOR_F c;
    c.a = (float)((argb >> 24) & 0xFF) / 255.0f;
    c.r = (float)((argb >> 16) & 0xFF) / 255.0f;
    c.g = (float)((argb >> 8) & 0xFF) / 255.0f;
    c.b = (float)(argb & 0xFF) / 255.0f;
    return c;
}

// (Re)creates the viewport-sized IWICBitmap + Direct2D WIC render target and
// the shared solid brush. Called by create() and resize().
static int recreate_raster_target(HokkaWinRenderer *r) {
    if (r->width_px < 1) r->width_px = 1;
    if (r->height_px < 1) r->height_px = 1;

    if (r->brush) { r->brush->Release(); r->brush = nullptr; }
    if (r->rt)    { r->rt->Release(); r->rt = nullptr; }
    if (r->wic_bitmap) { r->wic_bitmap->Release(); r->wic_bitmap = nullptr; }

    HRESULT hr = r->wic_factory->CreateBitmap(r->width_px, r->height_px,
                                              GUID_WICPixelFormat32bppPBGRA,
                                              WICBitmapCacheOnLoad, &r->wic_bitmap);
    if (FAILED(hr) || !r->wic_bitmap) return 0;

    // PBGRA matches the WIC bitmap and the BGRA8Unorm GPU upload exactly.
    D2D1_RENDER_TARGET_PROPERTIES props = D2D1::RenderTargetProperties(
        D2D1_RENDER_TARGET_TYPE_DEFAULT,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
    hr = r->d2d_factory->CreateWicBitmapRenderTarget(r->wic_bitmap, props, &r->rt);
    if (FAILED(hr) || !r->rt) return 0;

    hr = r->rt->CreateSolidColorBrush(D2D1::ColorF(0, 0, 0, 1), &r->brush);
    return SUCCEEDED(hr) && r->brush ? 1 : 0;
}

// Leaf HokkaScenePainter callbacks over Direct2D + DirectWrite [M:Y5] [M:Y8].
static void sp_clear_canvas(void *ctx, uint32_t argb, float vw, float vh) {
    HokkaWinRenderer *r = (HokkaWinRenderer *)ctx;
    r->brush->SetColor(argb_to_colorf(argb));
    r->rt->FillRectangle(D2D1::RectF(0.0f, 0.0f, vw, vh), r->brush);
}

static void sp_push_clip(void *ctx, float x, float y, float w, float h) {
    HokkaWinRenderer *r = (HokkaWinRenderer *)ctx;
    r->rt->PushAxisAlignedClip(D2D1::RectF(x, y, x + w, y + h),
                               D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
}

static void sp_pop_clip(void *ctx) {
    HokkaWinRenderer *r = (HokkaWinRenderer *)ctx;
    r->rt->PopAxisAlignedClip();
}

static void sp_draw_rect(void *ctx, float x, float y, float w, float h,
                         float radius, uint32_t fill_argb,
                         float border_w, uint32_t border_argb) {
    HokkaWinRenderer *r = (HokkaWinRenderer *)ctx;
    ID2D1RenderTarget *rt = r->rt;
    ID2D1SolidColorBrush *b = r->brush;
    D2D1_RECT_F rect = D2D1::RectF(x, y, x + w, y + h);
    if (radius > 0.5f) {
        D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(rect, radius, radius);
        if (fill_argb != 0) {
            b->SetColor(argb_to_colorf(fill_argb));
            rt->FillRoundedRectangle(&rr, b);
        }
        if (border_w > 0.0f && border_argb != 0) {
            b->SetColor(argb_to_colorf(border_argb));
            rt->DrawRoundedRectangle(&rr, b, border_w);
        }
    } else {
        if (fill_argb != 0) {
            b->SetColor(argb_to_colorf(fill_argb));
            rt->FillRectangle(rect, b);
        }
        if (border_w > 0.0f && border_argb != 0) {
            b->SetColor(argb_to_colorf(border_argb));
            rt->DrawRectangle(rect, b, border_w);
        }
    }
}

static void sp_draw_text(void *ctx, float x, float y, float w, float h,
                         const uint8_t *utf8, int64_t len,
                         const uint8_t *font_family, int64_t ff_len,
                         float font_size, uint32_t font_weight,
                         uint8_t is_italic, uint8_t is_mono,
                         uint32_t color_argb, uint8_t text_deco) {
    HokkaWinRenderer *r = (HokkaWinRenderer *)ctx;
    float fsize = (font_size > 4.0f) ? font_size : 16.0f;
    // Same DirectWrite shaper as layout: no measurement drift, font-native underline/strikeout.
    hokka_win_draw_text((void *)r->rt, x, y, w, h, color_argb, utf8, len, fsize,
                        font_weight, is_mono, is_italic, font_family, ff_len, text_deco);
}

static void sp_draw_image(void *ctx, uint32_t img_id, const uint8_t *rgba,
                          uint32_t iw, uint32_t ih,
                          float x, float y, float w, float h,
                          float src_x, float src_y, float src_w, float src_h) {
    (void)img_id;
    HokkaWinRenderer *r = (HokkaWinRenderer *)ctx;
    if (!rgba || iw == 0 || ih == 0 || w <= 0.0f || h <= 0.0f) return;
    // RGBA8 -> premultiplied BGRA8 (the target's PBGRA layout).
    size_t n = (size_t)iw * (size_t)ih;
    uint8_t *bgra = (uint8_t *)malloc(n * 4);
    if (!bgra) return;
    for (size_t p = 0; p < n; p++) {
        uint8_t red = rgba[p * 4 + 0], grn = rgba[p * 4 + 1];
        uint8_t blu = rgba[p * 4 + 2], alp = rgba[p * 4 + 3];
        bgra[p * 4 + 0] = (uint8_t)((uint32_t)blu * alp / 255u);
        bgra[p * 4 + 1] = (uint8_t)((uint32_t)grn * alp / 255u);
        bgra[p * 4 + 2] = (uint8_t)((uint32_t)red * alp / 255u);
        bgra[p * 4 + 3] = alp;
    }
    ID2D1Bitmap *bmp = nullptr;
    D2D1_BITMAP_PROPERTIES bp = D2D1::BitmapProperties(
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
    if (SUCCEEDED(r->rt->CreateBitmap(D2D1::SizeU(iw, ih), bgra,
                                      (UINT32)iw * 4, bp, &bmp))) {
        D2D1_RECT_F dest = D2D1::RectF(x, y, x + w, y + h);
        if (src_w > 0.5f && src_h > 0.5f) {
            D2D1_RECT_F src = D2D1::RectF(src_x, src_y, src_x + src_w, src_y + src_h);
            r->rt->DrawBitmap(bmp, dest, 1.0f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR, &src);
        } else {
            r->rt->DrawBitmap(bmp, dest, 1.0f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
        }
        bmp->Release();
    }
    free(bgra);
}

// Rasterizes visible Goose Scene IR records into the D2D WIC target at
// `scroll_y` (logical px) via hokka_paint_visible_scene_ex() [M:Y5].
static void rasterize_scene_to_target(HokkaWinRenderer *r, float scroll_y,
                                      HokkaFramePlanStats *out_stats) {
    if (!r->rt || !r->brush) return;
    ID2D1RenderTarget *rt = r->rt;
    float dpi = (r->dpi_scale > 0.0f) ? r->dpi_scale : 1.0f;

    rt->BeginDraw();

    // Scale logical -> physical; D2D y grows down like Scene IR (no flip).
    rt->SetTransform(D2D1::Matrix3x2F::Scale(dpi, dpi));

    float vw = (float)r->width_px / dpi;
    float vh = (float)r->height_px / dpi;

    HokkaScenePainter painter = {};
    painter.ctx          = r;
    painter.clear_canvas = sp_clear_canvas;
    painter.push_clip    = sp_push_clip;
    painter.pop_clip     = sp_pop_clip;
    painter.draw_rect    = sp_draw_rect;
    painter.draw_text    = sp_draw_text;
    painter.draw_image   = sp_draw_image;

    if (r->shell_on) {
        // Hokka UI shell (#148): chrome below, page in its rect, chrome above.
        uint32_t prev = hokka_doc_select(1);
        uint32_t mica = hokka_canvas_bg_color();
        sp_clear_canvas(r, (mica >> 24) ? mica : 0xFFFFFFFFu, vw, vh);
        hokka_paint_scene_range(&painter, vw, vh, 0u, r->over_first);
        hokka_doc_select(prev);

        float px = static_cast<float>(static_cast<int>(r->page_x * dpi + 0.5f)) / dpi;
        float py = static_cast<float>(static_cast<int>(r->page_y * dpi + 0.5f)) / dpi;
        rt->SetTransform(D2D1::Matrix3x2F::Translation(px, py) * D2D1::Matrix3x2F::Scale(dpi, dpi));
        rt->PushAxisAlignedClip(D2D1::RectF(0.0f, 0.0f, r->page_w, r->page_h), D2D1_ANTIALIAS_MODE_ALIASED);
        hokka_paint_visible_scene_ex(&painter, r->page_w, r->page_h, scroll_y, out_stats);
        rt->PopAxisAlignedClip();

        rt->SetTransform(D2D1::Matrix3x2F::Scale(dpi, dpi));
        prev = hokka_doc_select(1);
        hokka_paint_scene_range(&painter, vw, vh, r->over_first, UINT32_MAX);
        hokka_doc_select(prev);
        rt->SetTransform(D2D1::Matrix3x2F::Identity());
        rt->EndDraw();
        return;
    }

    // Page only: the scene painter also draws the core text-selection
    // highlight [M:0.5.2§9.2].
    rt->SetTransform(D2D1::Matrix3x2F::Scale(dpi, dpi));
    hokka_paint_visible_scene_ex(&painter, vw, vh, scroll_y, out_stats);

    rt->SetTransform(D2D1::Matrix3x2F::Identity());
    rt->EndDraw();
}

// Presents the WIC bitmap through the backend straight from its locked
// memory: the backend repacks rows into its own staging, so no extra
// full-frame CPU copy is kept here. Blocks for a free slot because a Win32
// WM_PAINT frame must not be dropped. Returns 1 when presented, 0 when the
// backend skipped it (queue full, surface unusable). A skipped frame leaves
// the raster dirty: the caller must retry on the next paint, not drop it.
static int present_wic(HokkaWinRenderer *r) {
    IWICBitmapLock *lock = nullptr;
    WICRect rc = { 0, 0, (INT)r->width_px, (INT)r->height_px };
    if (FAILED(r->wic_bitmap->Lock(&rc, WICBitmapLockRead, &lock)) || !lock) return 0;
    UINT stride = 0, size = 0;
    uint8_t *data = nullptr;
    lock->GetStride(&stride);
    lock->GetDataPointer(&size, &data);
    int ok = 0;
    if (data && stride >= (UINT)r->width_px * 4) {
        ok = hokka_backend_present_bgra(r->backend, data, stride, 1);
    }
    lock->Release();
    return ok;
}

// Creates the renderer bound to `hwnd`, or headless when `hwnd` is NULL
// (--screenshot mode: WIC bitmap + Direct2D only, no backend). `want` forces
// a tier for tests (--backend); HOKKA_TIER_AUTO lets the probe decide.
HokkaWinRenderer *hokka_win_renderer_create(HWND hwnd, uint32_t width, uint32_t height, float dpi_scale,
                                            HokkaBackendTier want) {
    HokkaWinRenderer *r = (HokkaWinRenderer *)calloc(1, sizeof(HokkaWinRenderer));
    if (!r) return nullptr;
    r->hwnd = hwnd;
    r->width_px = width ? width : 1;
    r->height_px = height ? height : 1;
    r->dpi_scale = (dpi_scale > 0.0f) ? dpi_scale : 1.0f;
    r->probe.tier = HOKKA_TIER_NONE;
    snprintf(r->probe.reason, sizeof(r->probe.reason), "headless");

    // 1. COM + WIC + Direct2D factories (needed for every mode).
    HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    r->co_inited = SUCCEEDED(hr);   // RPC_E_CHANGED_MODE: host owns uninit
    hr = CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                          IID_PPV_ARGS(&r->wic_factory));
    if (FAILED(hr) || !r->wic_factory) { hokka_win_renderer_destroy(r); return nullptr; }
    hr = D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &r->d2d_factory);
    if (FAILED(hr) || !r->d2d_factory) { hokka_win_renderer_destroy(r); return nullptr; }
    if (!recreate_raster_target(r)) { hokka_win_renderer_destroy(r); return nullptr; }

    // 2. Headless: WIC + D2D only, no presentation backend.
    if (!hwnd) return r;

    // 3. Windowed: the startup probe picks the presentation tier [M:HOKKA_BACKEND].
    //    A failed probe keeps the raster side alive (PNG capture still works)
    //    and records why, so the shell can report it instead of a blank page.
    HokkaBackendTarget target = { HOKKA_SURFACE_WIN32_HWND,
                                  (void *)GetModuleHandleW(nullptr), (void *)hwnd };
    r->backend = hokka_backend_open(&target, r->width_px, r->height_px, want, &r->probe);
    return r;
}

// Copies the startup probe result (tier, cost, reason) into `out`.
void hokka_win_renderer_probe(const HokkaWinRenderer *r, HokkaBackendProbe *out) {
    if (!out) return;
    if (r) { *out = r->probe; return; }
    memset(out, 0, sizeof(*out));
    out->tier = HOKKA_TIER_NONE;
}

// Replaces the active presentation backend with `target_tier`, destroying the
// previous backend first so GPU allocations never overlap across a switch.
static void switch_backend(HokkaWinRenderer *renderer, HokkaBackendTier target_tier) {
    if (!renderer || !renderer->hwnd) return;
    if (renderer->backend) {
        renderer->retired_frame_count += hokka_backend_frame_count(renderer->backend);
        hokka_backend_destroy(renderer->backend);
        renderer->backend = nullptr;
    }
    HokkaBackendTarget target = { HOKKA_SURFACE_WIN32_HWND,
                                  (void *)GetModuleHandleW(nullptr),
                                  (void *)renderer->hwnd };
    renderer->backend = hokka_backend_open(&target, renderer->width_px, renderer->height_px,
                                           target_tier, &renderer->probe);
    if (hokka_backend_tier(renderer->backend) < HOKKA_TIER_CPU) {
        renderer->gpu_last_active_ms = GetTickCount64();
    }
}

// Returns the currently active presentation backend tier (or HOKKA_TIER_NONE).
HokkaBackendTier hokka_win_renderer_tier(const HokkaWinRenderer *renderer) {
    return renderer ? hokka_backend_tier(renderer->backend) : HOKKA_TIER_NONE;
}

// Switches to GPU immediately when demanded; defers teardown until idle expiry.
int hokka_win_renderer_set_gpu_demand(HokkaWinRenderer *renderer, bool needed) {
    if (!renderer || !renderer->hwnd) return 0;
    renderer->gpu_demanded = needed;
    HokkaBackendTier current_tier = hokka_backend_tier(renderer->backend);
    if (needed) {
        renderer->gpu_last_active_ms = GetTickCount64();
        if (current_tier != HOKKA_TIER_GPU) {
            switch_backend(renderer, HOKKA_TIER_GPU);
            current_tier = hokka_backend_tier(renderer->backend);
        }
        return (current_tier < HOKKA_TIER_CPU) ? 1 : 0;
    }
    return 0;
}

// Tears down an idle GPU backend and restores the low-RAM CPU presenter.
bool hokka_win_renderer_reclaim_idle_gpu(HokkaWinRenderer *renderer, uint64_t idle_timeout_ms) {
    if (!renderer || !renderer->hwnd || renderer->gpu_demanded) return false;
    HokkaBackendTier current_tier = hokka_backend_tier(renderer->backend);
    if (current_tier >= HOKKA_TIER_CPU) return false;
    uint64_t now_ms = GetTickCount64();
    if (now_ms - renderer->gpu_last_active_ms < idle_timeout_ms) return false;
    switch_backend(renderer, HOKKA_TIER_CPU);
    return true;
}

// Resizes the WIC raster target and, when windowed, the backend surface.
// Makes the chrome document the whole window, with the page inside
// (x, y, w, h) logical px and chrome items from `over_first` on top (#148).
void hokka_win_renderer_set_shell(HokkaWinRenderer *r, bool on, float x, float y, float w, float h,
                                  uint32_t over_first) {
    if (!r) return;
    r->shell_on = on;
    r->page_x = x; r->page_y = y; r->page_w = w; r->page_h = h;
    r->over_first = over_first;
}

void hokka_win_renderer_resize(HokkaWinRenderer *r, uint32_t width, uint32_t height, float dpi_scale) {
    if (!r || width < 1 || height < 1) return;
    if (width == r->width_px && height == r->height_px &&
        dpi_scale == r->dpi_scale) return;
    r->width_px = width;
    r->height_px = height;
    if (dpi_scale > 0.0f) r->dpi_scale = dpi_scale;
    if (!recreate_raster_target(r)) return;
    hokka_backend_resize(r->backend, width, height);
}

// Renders the current Goose Scene IR at `scroll_y` (logical px) in one pass,
// presents it (windowed only; no-op headless), and optionally emits timings & stats.
bool hokka_win_renderer_draw_ex(HokkaWinRenderer *r, float scroll_y,
                                HokkaFramePlanStats *out_stats,
                                float *out_raster_ms, float *out_upload_ms,
                                float *out_gpu_ms, float *out_total_ms) {
    if (!r || !r->backend) return false;

    double t0 = hokka_monotonic_us();
    HokkaFramePlanStats stats = {};
    rasterize_scene_to_target(r, scroll_y, &stats);
    double t1 = hokka_monotonic_us();

    // Upload + present are one backend call now; the split is kept for the
    // devtools frame sample (upload ms carries the whole present).
    int presented = present_wic(r);
    if (presented && r->gpu_demanded && hokka_backend_tier(r->backend) < HOKKA_TIER_CPU) {
        r->gpu_last_active_ms = GetTickCount64();
    }
    double t2 = hokka_monotonic_us();

    if (out_stats)     *out_stats     = stats;
    if (out_raster_ms) *out_raster_ms = (float)((t1 - t0) / 1000.0);
    if (out_upload_ms) *out_upload_ms = (float)((t2 - t1) / 1000.0);
    // GPU present time is not measured inside the backend; 0 would read as
    // "GPU was free/instant". -1 signals unmeasured to the caller.
    if (out_gpu_ms)    *out_gpu_ms    = (-1.0f);
    if (out_total_ms)  *out_total_ms  = (float)((t2 - t0) / 1000.0);
    return presented != 0;
}

void hokka_win_renderer_draw(HokkaWinRenderer *r, float scroll_y) {
    hokka_win_renderer_draw_ex(r, scroll_y, nullptr, nullptr, nullptr, nullptr, nullptr);
}

// Returns total frames presented by this renderer (proves draw-on-demand).
uint64_t hokka_win_renderer_frame_count(HokkaWinRenderer *r) {
    return r ? (r->retired_frame_count + hokka_backend_frame_count(r->backend)) : 0;
}

// Rasterizes at `scroll_y` and encodes the WIC bitmap to PNG at `png_path`.
// Returns 0 on success, non-zero on failure. Works windowed and headless.
int hokka_win_renderer_save_png_ex(HokkaWinRenderer *r, float scroll_y, const wchar_t *png_path,
                                   HokkaFramePlanStats *out_stats, float *out_raster_ms) {
    if (!r || !png_path || !r->wic_bitmap) return 1;

    double t0 = hokka_monotonic_us();
    HokkaFramePlanStats stats = {};
    rasterize_scene_to_target(r, scroll_y, &stats);
    double t1 = hokka_monotonic_us();
    if (out_stats)     *out_stats     = stats;
    if (out_raster_ms) *out_raster_ms = (float)((t1 - t0) / 1000.0);

    IWICStream *stream = nullptr;
    IWICBitmapEncoder *encoder = nullptr;
    IWICBitmapFrameEncode *frame = nullptr;
    IPropertyBag2 *props = nullptr;
    int rc = 1;

    // 1. File stream + PNG encoder over the already-rasterized WIC bitmap.
    if (FAILED(r->wic_factory->CreateStream(&stream))) goto done;
    if (FAILED(stream->InitializeFromFilename(png_path, GENERIC_WRITE))) goto done;
    if (FAILED(r->wic_factory->CreateEncoder(GUID_ContainerFormatPng, nullptr, &encoder))) goto done;
    if (FAILED(encoder->Initialize(stream, WICBitmapEncoderNoCache))) goto done;
    if (FAILED(encoder->CreateNewFrame(&frame, &props))) goto done;
    if (FAILED(frame->Initialize(props))) goto done;

    // 2. Frame size then pixels, then commit frame and encoder.
    if (FAILED(frame->SetSize((UINT)r->width_px, (UINT)r->height_px))) goto done;
    if (SUCCEEDED(frame->WriteSource(r->wic_bitmap, nullptr)) &&
        SUCCEEDED(frame->Commit()) &&
        SUCCEEDED(encoder->Commit())) {
        rc = 0;
    }

done:
    if (frame)   frame->Release();
    if (props)   props->Release();
    if (encoder) encoder->Release();
    if (stream)  stream->Release();
    return rc;
}

int hokka_win_renderer_save_png(HokkaWinRenderer *r, float scroll_y, const wchar_t *png_path) {
    return hokka_win_renderer_save_png_ex(r, scroll_y, png_path, nullptr, nullptr);
}

// Copies the last rasterised BGRA8 frame row by row into `dst`.
int hokka_win_renderer_copy_frame(HokkaWinRenderer *r, void *dst, uint32_t dst_stride) {
    if (!r || !dst || !r->wic_bitmap || dst_stride < r->width_px * 4u) return 0;
    IWICBitmapLock *lock = nullptr;
    WICRect rc = { 0, 0, (INT)r->width_px, (INT)r->height_px };
    if (FAILED(r->wic_bitmap->Lock(&rc, WICBitmapLockRead, &lock)) || !lock) return 0;
    UINT stride = 0, size = 0;
    uint8_t *data = nullptr;
    lock->GetStride(&stride);
    lock->GetDataPointer(&size, &data);
    int ok = 0;
    if (data && stride >= r->width_px * 4u) {
        for (uint32_t y = 0; y < r->height_px; y++) {
            memcpy((uint8_t *)dst + (size_t)y * dst_stride, data + (size_t)y * stride, r->width_px * 4u);
        }
        ok = 1;
    }
    lock->Release();
    return ok;
}

// Size of the raster target in physical pixels.
void hokka_win_renderer_size(const HokkaWinRenderer *r, uint32_t *w, uint32_t *h) {
    if (w) *w = r ? r->width_px : 0;
    if (h) *h = r ? r->height_px : 0;
}

// Releases the backend and all WIC and Direct2D objects.
void hokka_win_renderer_destroy(HokkaWinRenderer *r) {
    if (!r) return;
    if (r->brush)      r->brush->Release();
    if (r->rt)         r->rt->Release();
    if (r->d2d_factory) r->d2d_factory->Release();
    if (r->wic_bitmap)  r->wic_bitmap->Release();
    if (r->wic_factory) r->wic_factory->Release();
    hokka_backend_destroy(r->backend);
    if (r->co_inited)  CoUninitialize();
    free(r);
}
