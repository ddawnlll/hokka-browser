// ============================================================================
// windows/wgpu_renderer.cpp — webgpu.h (wgpu-native) DX12 renderer for Win32
// ============================================================================
//
// WHY
//   Implements Hokka's monograph-mandated webgpu.h rendering path over
//   Direct3D 12 on Windows, presenting the persistent Goose Scene IR on
//   demand with DirectWrite/Direct2D typography and zero idle frames
//   [M:I9] [M:0.5.2§10b].
//
// WHAT
//   1. Windowed (hwnd != NULL): initializes WGPUInstance, WGPUSurface
//      (WGPUSurfaceSourceWindowsHWND -> DX12), WGPUAdapter, WGPUDevice,
//      WGPUQueue, and a WGSL fullscreen presentation pipeline.
//   2. Headless (hwnd == NULL, --screenshot): WIC bitmap + Direct2D raster
//      target only, no WGPU objects at all, for PNG capture.
//   3. On each draw, rasterizes visible SceneItem records (rects, borders,
//      rounded corners, DirectWrite glyph runs, images) into an IWICBitmap
//      (32bppPBGRA), copies it to the upload buffer, uploads via
//      wgpuQueueWriteTexture, and presents via wgpuSurfacePresent.
//
// WHERE
//   windows main shell ──calls──▶ windows/wgpu_renderer.cpp (this file)
//                            ├──calls──▶ hokka_scene_* / hokka_canvas_bg_color
//                            │            (Goose core, build/hokka_core.h)
//                            ├──calls──▶ hokka_win_draw_text (core/shaper.c)
//                            ├──calls──▶ hokka_image_pixels  (core/image.c)
//                            └──calls──▶ webgpu.h (wgpu-native -> DX12)
//
// INVARIANTS
//   - Strictly draw-on-demand: zero frames submitted when nothing changed.
//   - Viewport-culled: SceneItems completely outside [scroll_y, scroll_y+vh]
//     are skipped before rasterization.
//   - All calls run on the main / goose_init thread [M:EXPORT_CONTRACT].
//   - No callback ever re-enters Goose [M:Y8]; the adapter/device callbacks
//     only flip a local wait flag.
//   - Direct2D y-axis already points down, matching Goose Scene IR's
//     top-left origin, so no coordinate flip is needed (unlike CoreGraphics).
//
// MONOGRAPH   [M:I9] [M:Y8] [M:0.5.2§10b] [M:M1c]
// ============================================================================

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <objbase.h>
#include <d2d1.h>
#include <d2d1helper.h>
#include <wincodec.h>

#include "webgpu/webgpu.h"
#include "hokka_core.h"
#include "shaper.h"
#include "image.h"
#include "scene_painter.h"
#include "wgpu_renderer.h"

static const char *kBlitWGSL =
    "struct VsOut {\n"
    "  @builtin(position) pos: vec4<f32>,\n"
    "  @location(0) uv: vec2<f32>,\n"
    "};\n"
    "@vertex fn vs_main(@builtin(vertex_index) vid: u32) -> VsOut {\n"
    "  var p = array<vec2<f32>, 3>(\n"
    "    vec2<f32>(-1.0, -3.0),\n"
    "    vec2<f32>(-1.0,  1.0),\n"
    "    vec2<f32>( 3.0,  1.0)\n"
    "  );\n"
    "  var uv = array<vec2<f32>, 3>(\n"
    "    vec2<f32>(0.0, 2.0),\n"
    "    vec2<f32>(0.0, 0.0),\n"
    "    vec2<f32>(2.0, 0.0)\n"
    "  );\n"
    "  var o: VsOut;\n"
    "  o.pos = vec4<f32>(p[vid], 0.0, 1.0);\n"
    "  o.uv = uv[vid];\n"
    "  return o;\n"
    "}\n"
    "@group(0) @binding(0) var page_tex: texture_2d<f32>;\n"
    "@group(0) @binding(1) var page_smp: sampler;\n"
    "@fragment fn fs_main(in: VsOut) -> @location(0) vec4<f32> {\n"
    "  return textureSample(page_tex, page_smp, in.uv);\n"
    "}\n";

struct HokkaWinRenderer {
    // WebGPU (windowed only; all NULL when headless).
    WGPUInstance instance;
    WGPUSurface surface;
    WGPUAdapter adapter;
    WGPUDevice device;
    WGPUQueue queue;
    WGPURenderPipeline pipeline;
    WGPUBindGroupLayout bgl;
    WGPUSampler sampler;
    WGPUTexture page_tex;
    WGPUTextureView page_view;
    WGPUBindGroup bind_group;
    WGPUTextureFormat surface_fmt;
    uint8_t *upload_buf;   // BGRA8 staging, width_px * 4 pitch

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
    uint64_t frames_presented;
};

static WGPUStringView wgpu_str(const char *s) {
    WGPUStringView v = WGPU_STRING_VIEW_INIT;
    v.data = s;
    v.length = WGPU_STRLEN;
    return v;
}

// Adapter/device request wait state: callbacks only flip `done` [M:Y8].
typedef struct {
    WGPUAdapter adapter;
    int done;
} AdapterWait;

static void on_adapter(WGPURequestAdapterStatus status, WGPUAdapter adapter,
                       WGPUStringView message, void *ud1, void *ud2) {
    (void)message; (void)ud2;
    AdapterWait *w = (AdapterWait *)ud1;
    if (status == WGPURequestAdapterStatus_Success) w->adapter = adapter;
    w->done = 1;
}

typedef struct {
    WGPUDevice device;
    int done;
} DeviceWait;

static void on_device(WGPURequestDeviceStatus status, WGPUDevice device,
                      WGPUStringView message, void *ud1, void *ud2) {
    (void)message; (void)ud2;
    DeviceWait *w = (DeviceWait *)ud1;
    if (status == WGPURequestDeviceStatus_Success) w->device = device;
    w->done = 1;
}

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

// (Re)builds the viewport-sized GPU texture, bind group, surface config, and
// CPU staging buffer. Windowed only [M:0.5.2§10b].
static void rebuild_gpu_resources(HokkaWinRenderer *r) {
    if (!r->surface || !r->device) return;
    uint32_t w = r->width_px, h = r->height_px;

    if (r->bind_group) { wgpuBindGroupRelease(r->bind_group); r->bind_group = NULL; }
    if (r->page_view)  { wgpuTextureViewRelease(r->page_view); r->page_view = NULL; }
    if (r->page_tex)   { wgpuTextureRelease(r->page_tex); r->page_tex = NULL; }

    WGPUSurfaceConfiguration cfg = WGPU_SURFACE_CONFIGURATION_INIT;
    cfg.device = r->device;
    cfg.format = r->surface_fmt;   // DX12 swapchain: BGRA8Unorm
    cfg.usage = WGPUTextureUsage_RenderAttachment;
    cfg.width = w;
    cfg.height = h;
    cfg.presentMode = WGPUPresentMode_Fifo;
    cfg.alphaMode = WGPUCompositeAlphaMode_Auto;
    wgpuSurfaceConfigure(r->surface, &cfg);

    WGPUTextureDescriptor td = WGPU_TEXTURE_DESCRIPTOR_INIT;
    td.label = wgpu_str("hokka_viewport_tex");
    td.usage = WGPUTextureUsage_TextureBinding | WGPUTextureUsage_CopyDst;
    td.dimension = WGPUTextureDimension_2D;
    td.size.width = w;
    td.size.height = h;
    td.size.depthOrArrayLayers = 1;
    td.format = WGPUTextureFormat_BGRA8Unorm;
    td.mipLevelCount = 1;
    td.sampleCount = 1;
    r->page_tex = wgpuDeviceCreateTexture(r->device, &td);
    r->page_view = wgpuTextureCreateView(r->page_tex, NULL);

    WGPUBindGroupEntry entries[2] = { WGPU_BIND_GROUP_ENTRY_INIT, WGPU_BIND_GROUP_ENTRY_INIT };
    entries[0].binding = 0;
    entries[0].textureView = r->page_view;
    entries[1].binding = 1;
    entries[1].sampler = r->sampler;

    WGPUBindGroupDescriptor bgd = WGPU_BIND_GROUP_DESCRIPTOR_INIT;
    bgd.layout = r->bgl;
    bgd.entryCount = 2;
    bgd.entries = entries;
    r->bind_group = wgpuDeviceCreateBindGroup(r->device, &bgd);

    free(r->upload_buf);
    r->upload_buf = (uint8_t *)calloc((size_t)w * (size_t)h * 4, 1);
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
    // Same DirectWrite shaper as layout: no measurement drift.
    hokka_win_draw_text((void *)r->rt, x, y, w, h, color_argb, utf8, len, fsize,
                        font_weight, is_mono, is_italic, font_family, ff_len);
    if (text_deco == 1 || text_deco == 2) {
        // underline sits just past the baseline, strikeout mid-x.
        float lineY = (text_deco == 1) ? (y + fsize * 0.92f + 1.5f)
                                       : (y + fsize * 0.55f);
        r->brush->SetColor(argb_to_colorf(color_argb));
        r->rt->FillRectangle(D2D1::RectF(x, lineY, x + w, lineY + 1.0f), r->brush);
    }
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
    hokka_paint_visible_scene_ex(&painter, vw, vh, scroll_y, out_stats);

    // Text selection highlight from the core, in document pixels; drawn on top
    //    of the page so it works for any text colour [M:0.5.2§9.2].
    uint32_t sel_n = hokka_selection_rect_count();
    if (sel_n > 0) {
        r->brush->SetColor(D2D1::ColorF(0.20f, 0.45f, 0.95f, 0.35f));
        for (uint32_t s = 0; s < sel_n; s++) {
            SelRect_g sr = hokka_selection_rect(s);
            rt->FillRectangle(D2D1::RectF(sr.x_g, sr.y_g - scroll_y,
                                          sr.x_g + sr.w_g, sr.y_g - scroll_y + sr.h_g), r->brush);
        }
    }

    rt->SetTransform(D2D1::Matrix3x2F::Identity());
    rt->EndDraw();
}

// Copies the WIC bitmap into r->upload_buf (tight width*4 rows), because the
// WIC stride may be padded and wgpuQueueWriteTexture needs a tight layout.
static int blit_wic_to_upload(HokkaWinRenderer *r) {
    if (!r->wic_bitmap || !r->upload_buf) return 0;
    IWICBitmapLock *lock = nullptr;
    WICRect rc = { 0, 0, (INT)r->width_px, (INT)r->height_px };
    if (FAILED(r->wic_bitmap->Lock(&rc, WICBitmapLockRead, &lock)) || !lock) return 0;
    UINT stride = 0, size = 0;
    uint8_t *data = nullptr;
    lock->GetStride(&stride);
    lock->GetDataPointer(&size, &data);
    int ok = 0;
    if (data && stride >= (UINT)r->width_px * 4) {
        for (uint32_t row = 0; row < r->height_px; row++) {
            memcpy(r->upload_buf + (size_t)row * r->width_px * 4,
                   data + (size_t)row * stride,
                   (size_t)r->width_px * 4);
        }
        ok = 1;
    }
    lock->Release();
    return ok;
}

// Creates the renderer bound to `hwnd`, or headless when `hwnd` is NULL
// (--screenshot mode: WIC bitmap + Direct2D only, no WGPU surface).
HokkaWinRenderer *hokka_win_renderer_create(HWND hwnd, uint32_t width, uint32_t height, float dpi_scale) {
    HokkaWinRenderer *r = (HokkaWinRenderer *)calloc(1, sizeof(HokkaWinRenderer));
    if (!r) return nullptr;
    r->hwnd = hwnd;
    r->width_px = width ? width : 1;
    r->height_px = height ? height : 1;
    r->dpi_scale = (dpi_scale > 0.0f) ? dpi_scale : 1.0f;
    r->surface_fmt = WGPUTextureFormat_BGRA8Unorm;

    // 1. COM + WIC + Direct2D factories (needed for every mode).
    HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    r->co_inited = SUCCEEDED(hr);   // RPC_E_CHANGED_MODE: host owns uninit
    hr = CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                          IID_PPV_ARGS(&r->wic_factory));
    if (FAILED(hr) || !r->wic_factory) { hokka_win_renderer_destroy(r); return nullptr; }
    hr = D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &r->d2d_factory);
    if (FAILED(hr) || !r->d2d_factory) { hokka_win_renderer_destroy(r); return nullptr; }
    if (!recreate_raster_target(r)) { hokka_win_renderer_destroy(r); return nullptr; }

    // 2. Headless: WIC + D2D only, skip WGPU surface creation cleanly.
    if (!hwnd) return r;

    // 3. Windowed: webgpu.h instance + DX12 surface over the HWND.
    WGPUInstanceDescriptor idesc = WGPU_INSTANCE_DESCRIPTOR_INIT;
    r->instance = wgpuCreateInstance(&idesc);
    if (!r->instance) { hokka_win_renderer_destroy(r); return nullptr; }

    WGPUSurfaceSourceWindowsHWND hwndSrc = WGPU_SURFACE_SOURCE_WINDOWS_HWND_INIT;
    hwndSrc.hinstance = (void *)GetModuleHandleW(nullptr);
    hwndSrc.hwnd = (void *)hwnd;
    WGPUSurfaceDescriptor sdesc = WGPU_SURFACE_DESCRIPTOR_INIT;
    sdesc.nextInChain = &hwndSrc.chain;
    r->surface = wgpuInstanceCreateSurface(r->instance, &sdesc);
    if (!r->surface) { hokka_win_renderer_destroy(r); return nullptr; }

    // 4. Adapter + device, driven by wgpuInstanceProcessEvents [M:Y8]:
    //    the callbacks only flip wait flags, never call back into Goose.
    AdapterWait aw = { NULL, 0 };
    WGPURequestAdapterOptions aopts = WGPU_REQUEST_ADAPTER_OPTIONS_INIT;
    aopts.compatibleSurface = r->surface;
    WGPURequestAdapterCallbackInfo acb = WGPU_REQUEST_ADAPTER_CALLBACK_INFO_INIT;
    acb.mode = WGPUCallbackMode_AllowProcessEvents;
    acb.callback = on_adapter;
    acb.userdata1 = &aw;
    wgpuInstanceRequestAdapter(r->instance, &aopts, acb);
    while (!aw.done) { wgpuInstanceProcessEvents(r->instance); }
    r->adapter = aw.adapter;
    if (!r->adapter) { hokka_win_renderer_destroy(r); return nullptr; }

    DeviceWait dw = { NULL, 0 };
    WGPUDeviceDescriptor ddesc = WGPU_DEVICE_DESCRIPTOR_INIT;
    ddesc.label = wgpu_str("hokka_device");
    WGPURequestDeviceCallbackInfo dcb = WGPU_REQUEST_DEVICE_CALLBACK_INFO_INIT;
    dcb.mode = WGPUCallbackMode_AllowProcessEvents;
    dcb.callback = on_device;
    dcb.userdata1 = &dw;
    wgpuAdapterRequestDevice(r->adapter, &ddesc, dcb);
    while (!dw.done) { wgpuInstanceProcessEvents(r->instance); }
    r->device = dw.device;
    if (!r->device) { hokka_win_renderer_destroy(r); return nullptr; }
    r->queue = wgpuDeviceGetQueue(r->device);

    // 5. WGSL fullscreen blit pipeline over the page texture.
    WGPUShaderSourceWGSL wgsl = WGPU_SHADER_SOURCE_WGSL_INIT;
    wgsl.code = wgpu_str(kBlitWGSL);
    WGPUShaderModuleDescriptor smd = WGPU_SHADER_MODULE_DESCRIPTOR_INIT;
    smd.nextInChain = &wgsl.chain;
    WGPUShaderModule sm = wgpuDeviceCreateShaderModule(r->device, &smd);

    WGPUBindGroupLayoutEntry bglEntries[2] = {
        WGPU_BIND_GROUP_LAYOUT_ENTRY_INIT,
        WGPU_BIND_GROUP_LAYOUT_ENTRY_INIT
    };
    bglEntries[0].binding = 0;
    bglEntries[0].visibility = WGPUShaderStage_Fragment;
    bglEntries[0].texture.sampleType = WGPUTextureSampleType_Float;
    bglEntries[0].texture.viewDimension = WGPUTextureViewDimension_2D;
    bglEntries[1].binding = 1;
    bglEntries[1].visibility = WGPUShaderStage_Fragment;
    bglEntries[1].sampler.type = WGPUSamplerBindingType_Filtering;

    WGPUBindGroupLayoutDescriptor bgld = WGPU_BIND_GROUP_LAYOUT_DESCRIPTOR_INIT;
    bgld.entryCount = 2;
    bgld.entries = bglEntries;
    r->bgl = wgpuDeviceCreateBindGroupLayout(r->device, &bgld);

    WGPUPipelineLayoutDescriptor pld = WGPU_PIPELINE_LAYOUT_DESCRIPTOR_INIT;
    pld.bindGroupLayoutCount = 1;
    pld.bindGroupLayouts = &r->bgl;
    WGPUPipelineLayout pl = wgpuDeviceCreatePipelineLayout(r->device, &pld);

    WGPUColorTargetState colorTarget = WGPU_COLOR_TARGET_STATE_INIT;
    colorTarget.format = r->surface_fmt;
    colorTarget.writeMask = WGPUColorWriteMask_All;

    WGPUFragmentState frag = WGPU_FRAGMENT_STATE_INIT;
    frag.module = sm;
    frag.entryPoint = wgpu_str("fs_main");
    frag.targetCount = 1;
    frag.targets = &colorTarget;

    WGPURenderPipelineDescriptor rpd = WGPU_RENDER_PIPELINE_DESCRIPTOR_INIT;
    rpd.layout = pl;
    rpd.vertex.module = sm;
    rpd.vertex.entryPoint = wgpu_str("vs_main");
    rpd.primitive.topology = WGPUPrimitiveTopology_TriangleList;
    rpd.multisample.count = 1;
    rpd.multisample.mask = ~0u;
    rpd.fragment = &frag;
    r->pipeline = wgpuDeviceCreateRenderPipeline(r->device, &rpd);

    wgpuPipelineLayoutRelease(pl);
    wgpuShaderModuleRelease(sm);

    WGPUSamplerDescriptor smp = WGPU_SAMPLER_DESCRIPTOR_INIT;
    smp.magFilter = WGPUFilterMode_Linear;
    smp.minFilter = WGPUFilterMode_Linear;
    smp.maxAnisotropy = 1;
    r->sampler = wgpuDeviceCreateSampler(r->device, &smp);

    rebuild_gpu_resources(r);
    if (!r->upload_buf || !r->page_tex) { hokka_win_renderer_destroy(r); return nullptr; }
    return r;
}

// Resizes the WIC raster target (and, when windowed, the WebGPU surface).
void hokka_win_renderer_resize(HokkaWinRenderer *r, uint32_t width, uint32_t height, float dpi_scale) {
    if (!r || width < 1 || height < 1) return;
    if (width == r->width_px && height == r->height_px &&
        dpi_scale == r->dpi_scale) return;
    r->width_px = width;
    r->height_px = height;
    if (dpi_scale > 0.0f) r->dpi_scale = dpi_scale;
    if (!recreate_raster_target(r)) return;
    if (r->surface) rebuild_gpu_resources(r);
}

// Renders the current Goose Scene IR at `scroll_y` (logical px) in one pass,
// presents it (windowed only; no-op headless), and optionally emits timings & stats.
void hokka_win_renderer_draw_ex(HokkaWinRenderer *r, float scroll_y,
                                HokkaFramePlanStats *out_stats,
                                float *out_raster_ms, float *out_upload_ms,
                                float *out_gpu_ms, float *out_total_ms) {
    if (!r || !r->surface || !r->device || !r->page_tex || !r->upload_buf) return;

    double t0 = hokka_monotonic_us();
    HokkaFramePlanStats stats = {};
    rasterize_scene_to_target(r, scroll_y, &stats);
    double t1 = hokka_monotonic_us();

    if (!blit_wic_to_upload(r)) return;

    // 1. Upload the rasterized viewport to the GPU texture via webgpu.h.
    WGPUTexelCopyTextureInfo dst = WGPU_TEXEL_COPY_TEXTURE_INFO_INIT;
    dst.texture = r->page_tex;
    WGPUTexelCopyBufferLayout layout = WGPU_TEXEL_COPY_BUFFER_LAYOUT_INIT;
    layout.bytesPerRow = r->width_px * 4;
    layout.rowsPerImage = r->height_px;
    WGPUExtent3D extent = WGPU_EXTENT_3D_INIT;
    extent.width = r->width_px;
    extent.height = r->height_px;
    extent.depthOrArrayLayers = 1;
    wgpuQueueWriteTexture(r->queue, &dst, r->upload_buf,
                          (size_t)r->width_px * (size_t)r->height_px * 4,
                          &layout, &extent);
    double t2 = hokka_monotonic_us();

    // 2. Get the DX12 swapchain surface texture, recovering once on resize.
    WGPUSurfaceTexture stex = WGPU_SURFACE_TEXTURE_INIT;
    wgpuSurfaceGetCurrentTexture(r->surface, &stex);
    if (stex.status == WGPUSurfaceGetCurrentTextureStatus_Outdated ||
        stex.status == WGPUSurfaceGetCurrentTextureStatus_Lost) {
        if (stex.texture) wgpuTextureRelease(stex.texture);
        rebuild_gpu_resources(r);
        if (!r->page_tex) return;
        WGPUSurfaceTexture stex_reset = WGPU_SURFACE_TEXTURE_INIT;
        stex = stex_reset;
        wgpuSurfaceGetCurrentTexture(r->surface, &stex);
    }
    if (stex.status != WGPUSurfaceGetCurrentTextureStatus_SuccessOptimal &&
        stex.status != WGPUSurfaceGetCurrentTextureStatus_SuccessSuboptimal) {
        if (stex.texture) wgpuTextureRelease(stex.texture);
        return;
    }

    // 3. Fullscreen blit pass: page texture -> swapchain.
    WGPUTextureView targetView = wgpuTextureCreateView(stex.texture, NULL);
    WGPUCommandEncoder enc = wgpuDeviceCreateCommandEncoder(r->device, NULL);

    WGPURenderPassColorAttachment att = WGPU_RENDER_PASS_COLOR_ATTACHMENT_INIT;
    att.view = targetView;
    att.loadOp = WGPULoadOp_Clear;
    att.storeOp = WGPUStoreOp_Store;
    att.clearValue.r = 0.98;
    att.clearValue.g = 0.976;
    att.clearValue.b = 0.96;
    att.clearValue.a = 1.0;

    WGPURenderPassDescriptor rp = WGPU_RENDER_PASS_DESCRIPTOR_INIT;
    rp.colorAttachmentCount = 1;
    rp.colorAttachments = &att;

    WGPURenderPassEncoder pass = wgpuCommandEncoderBeginRenderPass(enc, &rp);
    wgpuRenderPassEncoderSetPipeline(pass, r->pipeline);
    wgpuRenderPassEncoderSetBindGroup(pass, 0, r->bind_group, 0, NULL);
    wgpuRenderPassEncoderDraw(pass, 3, 1, 0, 0);
    wgpuRenderPassEncoderEnd(pass);
    wgpuRenderPassEncoderRelease(pass);

    WGPUCommandBuffer cmd = wgpuCommandEncoderFinish(enc, NULL);
    wgpuQueueSubmit(r->queue, 1, &cmd);
    wgpuSurfacePresent(r->surface);
    double t3 = hokka_monotonic_us();

    wgpuCommandBufferRelease(cmd);
    wgpuCommandEncoderRelease(enc);
    wgpuTextureViewRelease(targetView);
    wgpuTextureRelease(stex.texture);

    r->frames_presented += 1;

    if (out_stats)     *out_stats     = stats;
    if (out_raster_ms) *out_raster_ms = (float)((t1 - t0) / 1000.0);
    if (out_upload_ms) *out_upload_ms = (float)((t2 - t1) / 1000.0);
    if (out_gpu_ms)    *out_gpu_ms    = (float)((t3 - t2) / 1000.0);
    if (out_total_ms)  *out_total_ms  = (float)((t3 - t0) / 1000.0);
}

void hokka_win_renderer_draw(HokkaWinRenderer *r, float scroll_y) {
    hokka_win_renderer_draw_ex(r, scroll_y, nullptr, nullptr, nullptr, nullptr, nullptr);
}

// Returns total frames presented by this renderer (proves draw-on-demand).
uint64_t hokka_win_renderer_frame_count(HokkaWinRenderer *r) {
    return r ? r->frames_presented : 0;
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

// Releases all WebGPU, WIC, and Direct2D objects.
void hokka_win_renderer_destroy(HokkaWinRenderer *r) {
    if (!r) return;
    if (r->brush)      r->brush->Release();
    if (r->rt)         r->rt->Release();
    if (r->d2d_factory) r->d2d_factory->Release();
    if (r->wic_bitmap)  r->wic_bitmap->Release();
    if (r->wic_factory) r->wic_factory->Release();
    free(r->upload_buf);
    if (r->bind_group) wgpuBindGroupRelease(r->bind_group);
    if (r->page_view)  wgpuTextureViewRelease(r->page_view);
    if (r->page_tex)   wgpuTextureRelease(r->page_tex);
    if (r->sampler)    wgpuSamplerRelease(r->sampler);
    if (r->pipeline)   wgpuRenderPipelineRelease(r->pipeline);
    if (r->bgl)        wgpuBindGroupLayoutRelease(r->bgl);
    if (r->queue)      wgpuQueueRelease(r->queue);
    if (r->device)     wgpuDeviceRelease(r->device);
    if (r->adapter)    wgpuAdapterRelease(r->adapter);
    if (r->surface)    wgpuSurfaceRelease(r->surface);
    if (r->instance)   wgpuInstanceRelease(r->instance);
    if (r->co_inited)  CoUninitialize();
    free(r);
}
