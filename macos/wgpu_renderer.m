// ============================================================================
// macos/wgpu_renderer.m — webgpu.h (wgpu-native) Scene IR renderer on Metal
// ============================================================================
//
// WHY
//   Implements Hokka's monograph-mandated webgpu.h rendering path over Metal
//   on macOS, presenting the persistent Goose Scene IR on demand with crisp
//   CoreText typography and zero idle frames [M:I9] [M:0.5.2§10b].
//
// WHAT
//   1. Initializes WGPUInstance, WGPUSurface (CAMetalLayer), WGPUAdapter,
//      WGPUDevice, WGPUQueue, and a WGSL fullscreen presentation pipeline.
//   2. On each dirty draw, rasterizes visible Goose SceneItem records (rects,
//      borders, rounded corners, CoreText glyph runs) into a viewport BGRA8
//      buffer, uploads via wgpuQueueWriteTexture, and presents via WebGPU.
//
// WHERE
//   macos/main.m ──calls──▶ macos/wgpu_renderer.m (this file)
//                            ├──calls──▶ hokka_scene_* (Goose core)
//                            └──calls──▶ webgpu.h (wgpu-native -> Metal)
//
// INVARIANTS
//   - Strictly draw-on-demand: zero frames submitted when nothing changed.
//   - Viewport-culled: SceneItems completely outside [scroll_y, scroll_y+vh]
//     are skipped before rasterization.
//   - Never calls back into Goose from a WebGPU callback [M:Y8].
//
// MONOGRAPH   [M:I9] [M:Y8] [M:0.5.2§10b] [M:M1c]
// ============================================================================

#import <Cocoa/Cocoa.h>
#import <CoreGraphics/CoreGraphics.h>
#import <CoreText/CoreText.h>
#import <QuartzCore/CAMetalLayer.h>

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "webgpu/webgpu.h"
#include "hokka_core.h"
#include "shaper.h"
#include "image.h"
#include "wgpu_renderer.h"

#define SCENE_RECT  1
#define SCENE_TEXT  2
#define SCENE_IMAGE 3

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

struct HokkaRenderer {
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
    uint32_t width_px;
    uint32_t height_px;
    uint8_t *pixel_buf;
    CGColorSpaceRef color_space;
    CGContextRef bitmap_ctx;
    int profile_render;
    uint64_t frames_presented;
};

static WGPUStringView wgpu_str(const char *s) {
    WGPUStringView v = { .data = s, .length = WGPU_STRLEN };
    return v;
}

typedef struct {
    WGPUAdapter adapter;
    int done;
} AdapterWait;

static void on_adapter(WGPURequestAdapterStatus status, WGPUAdapter adapter,
                       WGPUStringView message, void *ud1, void *ud2) {
    (void)message; (void)ud2;
    AdapterWait *w = (AdapterWait *)ud1;
    if (status == WGPURequestAdapterStatus_Success) {
        w->adapter = adapter;
    }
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
    if (status == WGPURequestDeviceStatus_Success) {
        w->device = device;
    }
    w->done = 1;
}

// Rebuilds the viewport-sized GPU texture, bind group, and CPU staging buffer.
static void rebuild_viewport_resources(HokkaRenderer *r, uint32_t w, uint32_t h) {
    if (w < 1) w = 1;
    if (h < 1) h = 1;
    r->width_px = w;
    r->height_px = h;

    if (r->bind_group) { wgpuBindGroupRelease(r->bind_group); r->bind_group = NULL; }
    if (r->page_view)  { wgpuTextureViewRelease(r->page_view); r->page_view = NULL; }
    if (r->page_tex)   { wgpuTextureRelease(r->page_tex); r->page_tex = NULL; }

    WGPUSurfaceConfiguration cfg = WGPU_SURFACE_CONFIGURATION_INIT;
    cfg.device = r->device;
    cfg.format = r->surface_fmt;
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
    td.size = (WGPUExtent3D){ .width = w, .height = h, .depthOrArrayLayers = 1 };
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

    if (r->bitmap_ctx) { CGContextRelease(r->bitmap_ctx); r->bitmap_ctx = NULL; }
    free(r->pixel_buf);
    r->pixel_buf = (uint8_t *)calloc((size_t)w * (size_t)h * 4, 1);
    if (!r->color_space) r->color_space = CGColorSpaceCreateDeviceRGB();
    if (r->pixel_buf && r->color_space) {
        CGBitmapInfo bi = kCGBitmapByteOrder32Little | kCGImageAlphaPremultipliedFirst; // BGRA8
        r->bitmap_ctx = CGBitmapContextCreate(r->pixel_buf, w, h, 8, w * 4, r->color_space, bi);
    }
}

HokkaRenderer *hokka_renderer_create(CAMetalLayer *metalLayer, uint32_t width_px, uint32_t height_px) {
    HokkaRenderer *r = (HokkaRenderer *)calloc(1, sizeof(HokkaRenderer));
    if (!r) return NULL;

    WGPUInstanceDescriptor idesc = WGPU_INSTANCE_DESCRIPTOR_INIT;
    r->instance = wgpuCreateInstance(&idesc);
    if (!r->instance) { free(r); return NULL; }

    WGPUSurfaceSourceMetalLayer metalSrc = WGPU_SURFACE_SOURCE_METAL_LAYER_INIT;
    metalSrc.layer = (__bridge void *)metalLayer;
    WGPUSurfaceDescriptor sdesc = WGPU_SURFACE_DESCRIPTOR_INIT;
    sdesc.nextInChain = &metalSrc.chain;
    r->surface = wgpuInstanceCreateSurface(r->instance, &sdesc);
    if (!r->surface) { hokka_renderer_destroy(r); return NULL; }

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
    if (!r->adapter) { hokka_renderer_destroy(r); return NULL; }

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
    if (!r->device) { hokka_renderer_destroy(r); return NULL; }

    r->queue = wgpuDeviceGetQueue(r->device);
    r->surface_fmt = WGPUTextureFormat_BGRA8Unorm;

    // Create WGSL shader module and fullscreen blit pipeline.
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

    r->profile_render = (getenv("HOKKA_PROFILE_RENDER") != NULL) ? 1 : 0;
    rebuild_viewport_resources(r, width_px, height_px);
    return r;
}

void hokka_renderer_resize(HokkaRenderer *r, uint32_t width_px, uint32_t height_px) {
    if (!r) return;
    if (width_px == r->width_px && height_px == r->height_px) return;
    rebuild_viewport_resources(r, width_px, height_px);
}

// Converts Hokka 0xAARRGGBB color to CGColor components.
static void set_cg_color(CGContextRef ctx, uint32_t argb, int stroke) {
    CGFloat a = ((argb >> 24) & 0xFF) / 255.0;
    CGFloat red = ((argb >> 16) & 0xFF) / 255.0;
    CGFloat grn = ((argb >> 8) & 0xFF) / 255.0;
    CGFloat blu = (argb & 0xFF) / 255.0;
    if (stroke) {
        CGContextSetRGBStrokeColor(ctx, red, grn, blu, a);
    } else {
        CGContextSetRGBFillColor(ctx, red, grn, blu, a);
    }
}

// Rasterizes visible Goose Scene IR records into `r->pixel_buf` using CoreGraphics/CoreText.
// Reuses the cached CGContextRef and CGColorSpaceRef from rebuild_viewport_resources (#18).
static void rasterize_scene_to_buffer(HokkaRenderer *r, float scroll_y, float scale) {
    if (!r->bitmap_ctx || !r->pixel_buf || r->width_px == 0 || r->height_px == 0) return;
    if (scale < 1.0f) scale = 1.0f;

    CGContextRef ctx = r->bitmap_ctx;
    CGContextSaveGState(ctx);
    @autoreleasepool {

    float vw = (float)r->width_px / scale;
    float vh = (float)r->height_px / scale;

    // Flip coordinate system so y=0 is top-left (matching Goose Scene IR).
    CGContextScaleCTM(ctx, scale, scale);
    CGContextTranslateCTM(ctx, 0.0, vh);
    CGContextScaleCTM(ctx, 1.0, -1.0);

    // Clear the full viewport to the CSS-propagated document canvas color
    // (CSS Backgrounds §2.11.2), independent of macOS shell light/dark mode.
    uint32_t canvas_bg = hokka_canvas_bg_color();
    if ((canvas_bg >> 24) == 0) canvas_bg = 0xFFFFFFFFu;
    set_cg_color(ctx, canvas_bg, 0);
    CGContextFillRect(ctx, CGRectMake(0, 0, vw, vh));

    uint32_t count = hokka_scene_count();
    for (uint32_t i = 0; i < count; i++) {
        SceneItem_g it = hokka_scene_item(i);
        // Dead-draw elimination for empty overflow:hidden clips [M:0.5.2§10b].
        if ((it.clip_w_g >= 0.0f && it.clip_w_g <= 0.0f) ||
            (it.clip_h_g >= 0.0f && it.clip_h_g <= 0.0f)) continue;
        float y = it.y_g - scroll_y;
        // Viewport culling: skip off-screen items [M:0.5.2§10b].
        if (y + it.h_g < -4.0f || y > vh + 4.0f) continue;

        if (it.kind_g == SCENE_RECT) {
            CGContextSaveGState(ctx);
            if (it.clip_w_g >= 0.0f && it.clip_h_g >= 0.0f) {
                CGContextClipToRect(ctx, CGRectMake(it.clip_x_g, it.clip_y_g - scroll_y, it.clip_w_g, it.clip_h_g));
            }
            CGRect rect = CGRectMake(it.x_g, y, it.w_g, it.h_g);
            CGFloat rad = (CGFloat)it.radius_g;
            if (rad > 0.5) {
                CGPathRef path = CGPathCreateWithRoundedRect(rect, rad, rad, NULL);
                if (it.color_g != 0) {
                    set_cg_color(ctx, it.color_g, 0);
                    CGContextAddPath(ctx, path);
                    CGContextFillPath(ctx);
                }
                if (it.border_width_g > 0.0f && it.border_color_g != 0) {
                    set_cg_color(ctx, it.border_color_g, 1);
                    CGContextSetLineWidth(ctx, it.border_width_g);
                    CGContextAddPath(ctx, path);
                    CGContextStrokePath(ctx);
                }
                CGPathRelease(path);
            } else {
                if (it.color_g != 0) {
                    set_cg_color(ctx, it.color_g, 0);
                    CGContextFillRect(ctx, rect);
                }
                if (it.border_width_g > 0.0f && it.border_color_g != 0) {
                    set_cg_color(ctx, it.border_color_g, 1);
                    CGContextSetLineWidth(ctx, it.border_width_g);
                    CGContextStrokeRect(ctx, rect);
                }
            }
            CGContextRestoreGState(ctx);
        } else if (it.kind_g == SCENE_TEXT) {
            if (it.x_g + it.w_g < -32.0f || it.x_g > vw + 32.0f) continue;
            int64_t tlen = 0;
            const uint8_t *txt = hokka_scene_text(i, &tlen);
            if (!txt || tlen <= 0) continue;

            NSString *str = [[NSString alloc] initWithBytes:txt
                                                     length:(NSUInteger)tlen
                                                   encoding:NSUTF8StringEncoding];
            if (!str) continue;

            CGFloat fsize = (CGFloat)(it.font_size_g > 4.0f ? it.font_size_g : 16.0f);
            int64_t fflen = 0;
            const uint8_t *ff = hokka_scene_font_family(i, &fflen);
            // Resolve through the same CoreText shaper used during layout so measurement and drawing never drift.
            CTFontRef ctFont = hokka_resolve_ctfont(ff, fflen, (float)fsize,
                                                    it.font_weight_g, it.is_italic_g, it.is_monospace_g);
            if (!ctFont) continue;

            CGFloat a = ((it.color_g >> 24) & 0xFF) / 255.0;
            CGFloat red = ((it.color_g >> 16) & 0xFF) / 255.0;
            CGFloat grn = ((it.color_g >> 8) & 0xFF) / 255.0;
            CGFloat blu = (it.color_g & 0xFF) / 255.0;
            NSColor *col = [NSColor colorWithSRGBRed:red green:grn blue:blu alpha:a];

            NSDictionary *attrs = @{
                (id)kCTFontAttributeName: (__bridge id)ctFont,
                (id)kCTForegroundColorAttributeName: (id)col.CGColor,
            };
            NSAttributedString *astr = [[NSAttributedString alloc] initWithString:str attributes:attrs];
            CTLineRef line = CTLineCreateWithAttributedString((__bridge CFAttributedStringRef)astr);

            CGContextSaveGState(ctx);
            if (it.clip_w_g >= 0.0f && it.clip_h_g >= 0.0f) {
                CGContextClipToRect(ctx, CGRectMake(it.clip_x_g, it.clip_y_g - scroll_y, it.clip_w_g, it.clip_h_g));
            }
            // CoreText draws upright in non-flipped coordinates; CTLineDraw applies per-glyph fallback automatically.
            CGContextSetTextMatrix(ctx, CGAffineTransformMakeScale(1.0, -1.0));
            CGContextSetTextPosition(ctx, it.x_g, y + fsize * 0.92f);
            CTLineDraw(line, ctx);
            if (it.text_deco_g == 1 || it.text_deco_g == 2) {
                float lineY = (it.text_deco_g == 1) ? (y + fsize * 0.92f + 1.5f) : (y + fsize * 0.55f);
                set_cg_color(ctx, it.color_g, 0);
                CGContextFillRect(ctx, CGRectMake(it.x_g, lineY, it.w_g, 1.0));
            }
            CGContextRestoreGState(ctx);
            CFRelease(line);
            CFRelease(ctFont);
        } else if (it.kind_g == SCENE_IMAGE && it.img_id_g > 0) {
            uint32_t iw = 0, ih = 0;
            const uint8_t *rgba = hokka_image_pixels(it.img_id_g, &iw, &ih);
            if (rgba && iw > 0 && ih > 0 && it.w_g > 0.0f && it.h_g > 0.0f) {
                CGDataProviderRef dp = CGDataProviderCreateWithData(NULL, rgba, (size_t)iw * ih * 4, NULL);
                CGImageRef cgImg = CGImageCreate(
                    iw, ih, 8, 32, (size_t)iw * 4, r->color_space,
                    kCGImageAlphaPremultipliedLast | kCGBitmapByteOrder32Big,
                    dp, NULL, true, kCGRenderingIntentDefault);
                CGDataProviderRelease(dp);
                if (cgImg) {
                    CGContextSaveGState(ctx);
                    if (it.clip_w_g >= 0.0f && it.clip_h_g >= 0.0f) {
                        CGContextClipToRect(ctx, CGRectMake(it.clip_x_g, it.clip_y_g - scroll_y, it.clip_w_g, it.clip_h_g));
                    }
                    if (it.src_w_g > 0.5f && it.src_h_g > 0.5f) {
                        // Sprite cell: draw only the sub-rect scaled into (x,y,w,h).
                        CGContextRestoreGState(ctx);
                        CGImageRef cell = CGImageCreateWithImageInRect(cgImg, CGRectMake(
                            it.src_x_g, it.src_y_g, it.src_w_g, it.src_h_g));
                        if (cell) {
                            CGContextSaveGState(ctx);
                            if (it.clip_w_g >= 0.0f && it.clip_h_g >= 0.0f) {
                                CGContextClipToRect(ctx, CGRectMake(it.clip_x_g, it.clip_y_g - scroll_y, it.clip_w_g, it.clip_h_g));
                            }
                            CGContextTranslateCTM(ctx, it.x_g, y + it.h_g);
                            CGContextScaleCTM(ctx, 1.0, -1.0);
                            CGContextDrawImage(ctx, CGRectMake(0, 0, it.w_g, it.h_g), cell);
                            CGContextRestoreGState(ctx);
                            CGImageRelease(cell);
                        }
                    } else {
                        // Unflip locally for CGContextDrawImage so image renders right-side up.
                        CGContextTranslateCTM(ctx, it.x_g, y + it.h_g);
                        CGContextScaleCTM(ctx, 1.0, -1.0);
                        CGContextDrawImage(ctx, CGRectMake(0, 0, it.w_g, it.h_g), cgImg);
                        CGContextRestoreGState(ctx);
                    }
                    CGImageRelease(cgImg);
                }
            }
        }
    }

    } // @autoreleasepool
    CGContextRestoreGState(ctx);
}

int hokka_renderer_draw(HokkaRenderer *r, float scroll_y, float scale) {
    if (!r || !r->surface || !r->device || !r->page_tex) return 0;

    CFAbsoluteTime t0 = r->profile_render ? CFAbsoluteTimeGetCurrent() : 0.0;
    rasterize_scene_to_buffer(r, scroll_y, scale);
    CFAbsoluteTime t1 = r->profile_render ? CFAbsoluteTimeGetCurrent() : 0.0;

    // Upload updated viewport texture to the GPU via webgpu.h.
    WGPUTexelCopyTextureInfo dst = WGPU_TEXEL_COPY_TEXTURE_INFO_INIT;
    dst.texture = r->page_tex;
    WGPUTexelCopyBufferLayout layout = WGPU_TEXEL_COPY_BUFFER_LAYOUT_INIT;
    layout.bytesPerRow = r->width_px * 4;
    layout.rowsPerImage = r->height_px;
    WGPUExtent3D extent = { .width = r->width_px, .height = r->height_px, .depthOrArrayLayers = 1 };
    wgpuQueueWriteTexture(r->queue, &dst, r->pixel_buf,
                          (size_t)r->width_px * (size_t)r->height_px * 4,
                          &layout, &extent);

    WGPUSurfaceTexture stex = WGPU_SURFACE_TEXTURE_INIT;
    wgpuSurfaceGetCurrentTexture(r->surface, &stex);
    if (stex.status == WGPUSurfaceGetCurrentTextureStatus_Outdated ||
        stex.status == WGPUSurfaceGetCurrentTextureStatus_Lost) {
        if (stex.texture) wgpuTextureRelease(stex.texture);
        rebuild_viewport_resources(r, r->width_px, r->height_px);
        stex = (WGPUSurfaceTexture)WGPU_SURFACE_TEXTURE_INIT;
        wgpuSurfaceGetCurrentTexture(r->surface, &stex);
    }
    if (stex.status != WGPUSurfaceGetCurrentTextureStatus_SuccessOptimal &&
        stex.status != WGPUSurfaceGetCurrentTextureStatus_SuccessSuboptimal) {
        if (stex.texture) wgpuTextureRelease(stex.texture);
        return 0;
    }

    WGPUTextureView targetView = wgpuTextureCreateView(stex.texture, NULL);
    WGPUCommandEncoder enc = wgpuDeviceCreateCommandEncoder(r->device, NULL);

    WGPURenderPassColorAttachment att = WGPU_RENDER_PASS_COLOR_ATTACHMENT_INIT;
    att.view = targetView;
    att.loadOp = WGPULoadOp_Clear;
    att.storeOp = WGPUStoreOp_Store;
    att.clearValue = (WGPUColor){ 0.98, 0.976, 0.96, 1.0 };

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

    wgpuCommandBufferRelease(cmd);
    wgpuCommandEncoderRelease(enc);
    wgpuTextureViewRelease(targetView);
    wgpuTextureRelease(stex.texture);

    r->frames_presented += 1;
    if (r->profile_render) {
        CFAbsoluteTime t2 = CFAbsoluteTimeGetCurrent();
        fprintf(stderr, "[hokka-render] frame=%llu %ux%u@%.1fx raster=%.2fms upload+present=%.2fms total=%.2fms\n",
                (unsigned long long)r->frames_presented, r->width_px, r->height_px, scale,
                (t1 - t0) * 1000.0, (t2 - t1) * 1000.0, (t2 - t0) * 1000.0);
    }
    return 1;
}

uint64_t hokka_renderer_frame_count(const HokkaRenderer *r) {
    return r ? r->frames_presented : 0;
}

void hokka_renderer_destroy(HokkaRenderer *r) {
    if (!r) return;
    if (r->bitmap_ctx) CGContextRelease(r->bitmap_ctx);
    if (r->color_space) CGColorSpaceRelease(r->color_space);
    free(r->pixel_buf);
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
    free(r);
}
