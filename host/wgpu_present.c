// ============================================================================
// host/wgpu_present.c — Portable webgpu.h bounded-staging surface presenter
// ============================================================================
//
// WHY
//   Implements Hokka's draw-on-demand WebGPU presentation with a bounded
//   2-slot persistent staging ring and non-blocking wgpuDevicePoll retirement,
//   shared across macOS (Metal) and Windows (DX12/Vulkan) native shells. It is
//   the Tier 1 implementation behind hokka_backend.h.
//
// WHAT
//   1. Requests WGPUAdapter/WGPUDevice and builds the fullscreen BGRA8 blit
//      pipeline from WGSL.
//   2. Maintains 2 MapWrite|CopySrc staging buffers sized to 256B-aligned rows.
//   3. Uploads via wgpuCommandEncoderCopyBufferToTexture, renders, and presents.
//
// WHERE
//   host/hokka_backend.c (Tier 1) ──calls──▶ host/wgpu_present.c
//
// INVARIANTS
//   - Zero OS-specific headers; only webgpu.h and wgpu.h.
//   - Bounded to STAGING_SLOTS (2) in-flight GPU submissions.
//   - Callbacks are pure C and never call into Goose [M:Y8].
//
// MONOGRAPH   [M:I9] [M:Y8] [M:0.5.2§10b] [M:0.7.0§4.2] [M:M1c]
// ============================================================================

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "webgpu/webgpu.h"
#include "webgpu/wgpu.h"
#include "wgpu_present.h"

#define STAGING_SLOTS 2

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

typedef struct {
    HokkaWgpuSurface *s;
    uint32_t slot;
} StagingMapCtx;

struct HokkaWgpuSurface {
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
    uint32_t bytes_per_row;
    WGPUBuffer staging_buf[STAGING_SLOTS];
    int staging_mapped[STAGING_SLOTS];
    StagingMapCtx staging_ctx[STAGING_SLOTS];
    size_t staging_bytes;
    uint32_t staging_idx;
    uint64_t frames_presented;
    uint64_t frames_submitted;
    uint64_t frames_completed;
};

// Wraps a C string in a WGPUStringView.
static WGPUStringView wgpu_str(const char *str) {
    WGPUStringView v = { .data = str, .length = WGPU_STRLEN };
    return v;
}

typedef struct {
    WGPUAdapter adapter;
    int done;
} AdapterWait;

// Receives async adapter request result.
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

// Receives async device request result.
static void on_device(WGPURequestDeviceStatus status, WGPUDevice device,
                      WGPUStringView message, void *ud1, void *ud2) {
    (void)message; (void)ud2;
    DeviceWait *w = (DeviceWait *)ud1;
    if (status == WGPURequestDeviceStatus_Success) w->device = device;
    w->done = 1;
}

// Records completion of a submitted GPU command buffer (pure C, never calls Goose [M:Y8]).
static void on_work_done(WGPUQueueWorkDoneStatus status, WGPUStringView message,
                         void *ud1, void *ud2) {
    (void)status; (void)message; (void)ud2;
    HokkaWgpuSurface *s = (HokkaWgpuSurface *)ud1;
    if (s) s->frames_completed += 1;
}

// Marks a persistent staging buffer slot ready for CPU copy once GPU copy finishes.
static void on_staging_mapped(WGPUMapAsyncStatus status, WGPUStringView message,
                              void *ud1, void *ud2) {
    (void)message; (void)ud2;
    StagingMapCtx *ctx = (StagingMapCtx *)ud1;
    if (ctx && ctx->s && status == WGPUMapAsyncStatus_Success) {
        ctx->s->staging_mapped[ctx->slot] = 1;
    }
}

// Pumps ProcessEvents until `done` flips or the poll budget is spent.
// Bounded: a stalled runtime returns 0 instead of blocking the fallback probe.
static int wait_done(WGPUInstance inst, int *done) {
    int pumps = 0;
    while (!*done && pumps < 50) { wgpuInstanceProcessEvents(inst); pumps++; }
    return *done ? 1 : 0;
}

// Picks the surface format from what the adapter/surface pair supports.
// Returns 0 (and leaves *fmt untouched) when no compatible format exists.
static int probe_surface_format(WGPUSurface surface, WGPUAdapter adapter,
                                WGPUTextureFormat *fmt) {
    WGPUSurfaceCapabilities caps = WGPU_SURFACE_CAPABILITIES_INIT;
    if (wgpuSurfaceGetCapabilities(surface, adapter, &caps) != WGPUStatus_Success ||
        caps.formatCount == 0 || !caps.formats) {
        if (caps.formats) wgpuSurfaceCapabilitiesFreeMembers(caps);
        return 0;
    }
    WGPUTextureFormat pick = WGPUTextureFormat_Undefined;
    for (size_t i = 0; i < caps.formatCount; i++) {
        if (caps.formats[i] == WGPUTextureFormat_BGRA8Unorm ||
            caps.formats[i] == WGPUTextureFormat_RGBA8Unorm) { pick = caps.formats[i]; break; }
    }
    wgpuSurfaceCapabilitiesFreeMembers(caps);
    if (pick == WGPUTextureFormat_Undefined) return 0;
    *fmt = pick;
    return 1;
}

// Rebuilds swapchain configuration, viewport texture, bind group, and 2-slot staging buffers.
static void rebuild_resources(HokkaWgpuSurface *s, uint32_t w, uint32_t h) {
    if (w < 1) w = 1;
    if (h < 1) h = 1;
    s->width_px = w;
    s->height_px = h;

    if (s->device) {
        wgpuDevicePoll(s->device, true, NULL);
        if (s->instance) wgpuInstanceProcessEvents(s->instance);
    }
    for (uint32_t i = 0; i < STAGING_SLOTS; i++) {
        if (s->staging_buf[i]) {
            wgpuBufferRelease(s->staging_buf[i]);
            s->staging_buf[i] = NULL;
        }
        s->staging_mapped[i] = 0;
    }
    s->staging_idx = 0;

    if (s->bind_group) { wgpuBindGroupRelease(s->bind_group); s->bind_group = NULL; }
    if (s->page_view)  { wgpuTextureViewRelease(s->page_view); s->page_view = NULL; }
    if (s->page_tex)   { wgpuTextureRelease(s->page_tex); s->page_tex = NULL; }

    WGPUSurfaceConfiguration cfg = WGPU_SURFACE_CONFIGURATION_INIT;
    cfg.device = s->device;
    cfg.format = s->surface_fmt;
    cfg.usage = WGPUTextureUsage_RenderAttachment;
    cfg.width = w;
    cfg.height = h;
    cfg.presentMode = WGPUPresentMode_Fifo;
    cfg.alphaMode = WGPUCompositeAlphaMode_Auto;
    wgpuSurfaceConfigure(s->surface, &cfg);

    WGPUTextureDescriptor td = WGPU_TEXTURE_DESCRIPTOR_INIT;
    td.label = wgpu_str("hokka_viewport_tex");
    td.usage = WGPUTextureUsage_TextureBinding | WGPUTextureUsage_CopyDst;
    td.dimension = WGPUTextureDimension_2D;
    td.size = (WGPUExtent3D){ .width = w, .height = h, .depthOrArrayLayers = 1 };
    td.format = WGPUTextureFormat_BGRA8Unorm;
    td.mipLevelCount = 1;
    td.sampleCount = 1;
    s->page_tex = wgpuDeviceCreateTexture(s->device, &td);
    s->page_view = wgpuTextureCreateView(s->page_tex, NULL);

    WGPUBindGroupEntry entries[2] = { WGPU_BIND_GROUP_ENTRY_INIT, WGPU_BIND_GROUP_ENTRY_INIT };
    entries[0].binding = 0;
    entries[0].textureView = s->page_view;
    entries[1].binding = 1;
    entries[1].sampler = s->sampler;

    WGPUBindGroupDescriptor bgd = WGPU_BIND_GROUP_DESCRIPTOR_INIT;
    bgd.layout = s->bgl;
    bgd.entryCount = 2;
    bgd.entries = entries;
    s->bind_group = wgpuDeviceCreateBindGroup(s->device, &bgd);

    s->bytes_per_row = ((w * 4u) + 255u) & ~255u;
    s->staging_bytes = (size_t)s->bytes_per_row * (size_t)h;
    for (uint32_t i = 0; i < STAGING_SLOTS; i++) {
        s->staging_ctx[i].s = s;
        s->staging_ctx[i].slot = i;
        WGPUBufferDescriptor bd = WGPU_BUFFER_DESCRIPTOR_INIT;
        bd.label = wgpu_str("hokka_staging_buf");
        bd.usage = WGPUBufferUsage_MapWrite | WGPUBufferUsage_CopySrc;
        bd.size = (uint64_t)s->staging_bytes;
        bd.mappedAtCreation = true;
        s->staging_buf[i] = wgpuDeviceCreateBuffer(s->device, &bd);
        s->staging_mapped[i] = (s->staging_buf[i] != NULL) ? 1 : 0;
    }
}

HokkaWgpuSurface *hokka_wgpu_create(WGPUInstance instance, WGPUSurface surface,
                                    uint32_t width_px, uint32_t height_px) {
    if (!instance || !surface) return NULL;
    HokkaWgpuSurface *s = (HokkaWgpuSurface *)calloc(1, sizeof(HokkaWgpuSurface));
    if (!s) return NULL;
    s->instance = instance;
    s->surface = surface;

    AdapterWait aw = { NULL, 0 };
    WGPURequestAdapterOptions aopts = WGPU_REQUEST_ADAPTER_OPTIONS_INIT;
    aopts.compatibleSurface = s->surface;
    WGPURequestAdapterCallbackInfo acb = WGPU_REQUEST_ADAPTER_CALLBACK_INFO_INIT;
    acb.mode = WGPUCallbackMode_AllowProcessEvents;
    acb.callback = on_adapter;
    acb.userdata1 = &aw;
    wgpuInstanceRequestAdapter(s->instance, &aopts, acb);
    // Bounded pump: a stalled runtime must not block tier fallback forever.
    if (!wait_done(s->instance, &aw.done)) { hokka_wgpu_destroy(s); return NULL; }
    s->adapter = aw.adapter;
    if (!s->adapter) { hokka_wgpu_destroy(s); return NULL; }

    DeviceWait dw = { NULL, 0 };
    WGPUDeviceDescriptor ddesc = WGPU_DEVICE_DESCRIPTOR_INIT;
    ddesc.label = wgpu_str("hokka_device");
    WGPURequestDeviceCallbackInfo dcb = WGPU_REQUEST_DEVICE_CALLBACK_INFO_INIT;
    dcb.mode = WGPUCallbackMode_AllowProcessEvents;
    dcb.callback = on_device;
    dcb.userdata1 = &dw;
    wgpuAdapterRequestDevice(s->adapter, &ddesc, dcb);
    // Bounded pump: device request must not stall the probe either.
    if (!wait_done(s->instance, &dw.done)) { hokka_wgpu_destroy(s); return NULL; }
    s->device = dw.device;
    if (!s->device) { hokka_wgpu_destroy(s); return NULL; }

    s->queue = wgpuDeviceGetQueue(s->device);
    // Surface capability probe: a surface we can't configure is not a working
    // tier, no matter that an adapter answered [M:0.7.0§4.2].
    if (!probe_surface_format(s->surface, s->adapter, &s->surface_fmt)) {
        hokka_wgpu_destroy(s); return NULL;
    }

    WGPUShaderSourceWGSL wgsl = WGPU_SHADER_SOURCE_WGSL_INIT;
    wgsl.code = wgpu_str(kBlitWGSL);
    WGPUShaderModuleDescriptor smd = WGPU_SHADER_MODULE_DESCRIPTOR_INIT;
    smd.nextInChain = &wgsl.chain;
    WGPUShaderModule sm = wgpuDeviceCreateShaderModule(s->device, &smd);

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
    s->bgl = wgpuDeviceCreateBindGroupLayout(s->device, &bgld);

    WGPUPipelineLayoutDescriptor pld = WGPU_PIPELINE_LAYOUT_DESCRIPTOR_INIT;
    pld.bindGroupLayoutCount = 1;
    pld.bindGroupLayouts = &s->bgl;
    WGPUPipelineLayout pl = wgpuDeviceCreatePipelineLayout(s->device, &pld);

    WGPUColorTargetState colorTarget = WGPU_COLOR_TARGET_STATE_INIT;
    colorTarget.format = s->surface_fmt;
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
    s->pipeline = wgpuDeviceCreateRenderPipeline(s->device, &rpd);

    wgpuPipelineLayoutRelease(pl);
    wgpuShaderModuleRelease(sm);

    WGPUSamplerDescriptor smp = WGPU_SAMPLER_DESCRIPTOR_INIT;
    smp.magFilter = WGPUFilterMode_Linear;
    smp.minFilter = WGPUFilterMode_Linear;
    smp.maxAnisotropy = 1;
    s->sampler = wgpuDeviceCreateSampler(s->device, &smp);

    rebuild_resources(s, width_px, height_px);
    return s;
}

void hokka_wgpu_resize(HokkaWgpuSurface *s, uint32_t width_px, uint32_t height_px) {
    if (!s) return;
    if (width_px == s->width_px && height_px == s->height_px) return;
    rebuild_resources(s, width_px, height_px);
}

uint32_t hokka_wgpu_bytes_per_row(const HokkaWgpuSurface *s) {
    return s ? s->bytes_per_row : 0;
}

size_t hokka_wgpu_frame_bytes(const HokkaWgpuSurface *s) {
    return s ? s->staging_bytes : 0;
}

void hokka_wgpu_poll(HokkaWgpuSurface *s) {
    if (!s || !s->device) return;
    wgpuDevicePoll(s->device, false, NULL);
    if (s->instance) wgpuInstanceProcessEvents(s->instance);
}

uint32_t hokka_wgpu_in_flight(const HokkaWgpuSurface *s) {
    if (!s || s->frames_submitted <= s->frames_completed) return 0;
    return (uint32_t)(s->frames_submitted - s->frames_completed);
}

int hokka_wgpu_can_present(HokkaWgpuSurface *s) {
    if (!s || !s->surface || !s->device || !s->page_tex) return 0;
    hokka_wgpu_poll(s);
    if (hokka_wgpu_in_flight(s) >= STAGING_SLOTS) return 0;
    uint32_t slot = s->staging_idx;
    return (s->staging_buf[slot] && s->staging_mapped[slot]) ? 1 : 0;
}

// Blocks on the GPU (bounded) until a staging slot is free; used by shells
// that must not drop a frame, e.g. Win32 WM_PAINT.
void hokka_wgpu_wait_slot(HokkaWgpuSurface *s) {
    for (int i = 0; i < 4 && s && s->device && !hokka_wgpu_can_present(s); i++) {
        wgpuDevicePoll(s->device, true, NULL);
        if (s->instance) wgpuInstanceProcessEvents(s->instance);
    }
}

int hokka_wgpu_present_pixels(HokkaWgpuSurface *s, const void *bgra_pixels, uint32_t src_stride) {
    if (!bgra_pixels || !hokka_wgpu_can_present(s)) return 0;
    uint32_t slot = s->staging_idx;

    void *mapped = wgpuBufferGetMappedRange(s->staging_buf[slot], 0, s->staging_bytes);
    if (!mapped) return 0;
    // 1. Copy into the 256-byte-aligned staging rows; repack only when strides differ.
    if (src_stride == s->bytes_per_row) {
        memcpy(mapped, bgra_pixels, s->staging_bytes);
    } else {
        size_t row = (size_t)s->width_px * 4u;
        if (src_stride < row) row = src_stride;
        for (uint32_t y = 0; y < s->height_px; y++) {
            memcpy((uint8_t *)mapped + (size_t)y * s->bytes_per_row,
                   (const uint8_t *)bgra_pixels + (size_t)y * src_stride, row);
        }
    }
    wgpuBufferUnmap(s->staging_buf[slot]);
    s->staging_mapped[slot] = 0;

    WGPUSurfaceTexture stex = WGPU_SURFACE_TEXTURE_INIT;
    wgpuSurfaceGetCurrentTexture(s->surface, &stex);
    if (stex.status == WGPUSurfaceGetCurrentTextureStatus_Outdated ||
        stex.status == WGPUSurfaceGetCurrentTextureStatus_Lost) {
        if (stex.texture) wgpuTextureRelease(stex.texture);
        rebuild_resources(s, s->width_px, s->height_px);
        // Slot is unmapped but the frame was consumed; keep staging_idx so the
        // next attempt reuses this slot (rebuild already reset idx).
        return 0;
    }
    if (stex.status != WGPUSurfaceGetCurrentTextureStatus_SuccessOptimal &&
        stex.status != WGPUSurfaceGetCurrentTextureStatus_SuccessSuboptimal) {
        // Transient acquire failure (Timeout/Error): don't burn the slot.
        // Re-map it so the next paint can retry; staging_idx stays put.
        if (stex.texture) wgpuTextureRelease(stex.texture);
        WGPUBufferMapCallbackInfo mcb = WGPU_BUFFER_MAP_CALLBACK_INFO_INIT;
        mcb.mode = WGPUCallbackMode_AllowProcessEvents;
        mcb.callback = on_staging_mapped;
        mcb.userdata1 = &s->staging_ctx[slot];
        wgpuBufferMapAsync(s->staging_buf[slot], WGPUMapMode_Write, 0, s->staging_bytes, mcb);
        return 0;
    }

    WGPUTextureView targetView = wgpuTextureCreateView(stex.texture, NULL);
    WGPUCommandEncoder enc = wgpuDeviceCreateCommandEncoder(s->device, NULL);

    WGPUTexelCopyBufferInfo srcBuf = WGPU_TEXEL_COPY_BUFFER_INFO_INIT;
    srcBuf.layout.bytesPerRow = s->bytes_per_row;
    srcBuf.layout.rowsPerImage = s->height_px;
    srcBuf.buffer = s->staging_buf[slot];
    WGPUTexelCopyTextureInfo dstTex = WGPU_TEXEL_COPY_TEXTURE_INFO_INIT;
    dstTex.texture = s->page_tex;
    WGPUExtent3D extent = { .width = s->width_px, .height = s->height_px, .depthOrArrayLayers = 1 };
    wgpuCommandEncoderCopyBufferToTexture(enc, &srcBuf, &dstTex, &extent);

    WGPURenderPassColorAttachment att = WGPU_RENDER_PASS_COLOR_ATTACHMENT_INIT;
    att.view = targetView;
    att.loadOp = WGPULoadOp_Clear;
    att.storeOp = WGPUStoreOp_Store;
    att.clearValue = (WGPUColor){ 0.98, 0.976, 0.96, 1.0 };

    WGPURenderPassDescriptor rp = WGPU_RENDER_PASS_DESCRIPTOR_INIT;
    rp.colorAttachmentCount = 1;
    rp.colorAttachments = &att;

    WGPURenderPassEncoder pass = wgpuCommandEncoderBeginRenderPass(enc, &rp);
    wgpuRenderPassEncoderSetPipeline(pass, s->pipeline);
    wgpuRenderPassEncoderSetBindGroup(pass, 0, s->bind_group, 0, NULL);
    wgpuRenderPassEncoderDraw(pass, 3, 1, 0, 0);
    wgpuRenderPassEncoderEnd(pass);
    wgpuRenderPassEncoderRelease(pass);

    WGPUCommandBuffer cmd = wgpuCommandEncoderFinish(enc, NULL);
    wgpuQueueSubmit(s->queue, 1, &cmd);
    s->frames_submitted += 1;

    WGPUQueueWorkDoneCallbackInfo wcb = WGPU_QUEUE_WORK_DONE_CALLBACK_INFO_INIT;
    wcb.mode = WGPUCallbackMode_AllowProcessEvents;
    wcb.callback = on_work_done;
    wcb.userdata1 = s;
    wgpuQueueOnSubmittedWorkDone(s->queue, wcb);

    WGPUBufferMapCallbackInfo mcb = WGPU_BUFFER_MAP_CALLBACK_INFO_INIT;
    mcb.mode = WGPUCallbackMode_AllowProcessEvents;
    mcb.callback = on_staging_mapped;
    mcb.userdata1 = &s->staging_ctx[slot];
    wgpuBufferMapAsync(s->staging_buf[slot], WGPUMapMode_Write, 0, s->staging_bytes, mcb);
    s->staging_idx = (slot + 1) % STAGING_SLOTS;

    wgpuSurfacePresent(s->surface);
    hokka_wgpu_poll(s);

    wgpuCommandBufferRelease(cmd);
    wgpuCommandEncoderRelease(enc);
    wgpuTextureViewRelease(targetView);
    wgpuTextureRelease(stex.texture);

    s->frames_presented += 1;
    return 1;
}

uint64_t hokka_wgpu_frame_count(const HokkaWgpuSurface *s) {
    return s ? s->frames_presented : 0;
}

void hokka_wgpu_destroy(HokkaWgpuSurface *s) {
    if (!s) return;
    if (s->device) {
        wgpuDevicePoll(s->device, true, NULL);
        if (s->instance) wgpuInstanceProcessEvents(s->instance);
    }
    for (uint32_t i = 0; i < STAGING_SLOTS; i++) {
        if (s->staging_buf[i]) wgpuBufferRelease(s->staging_buf[i]);
    }
    if (s->bind_group) wgpuBindGroupRelease(s->bind_group);
    if (s->page_view)  wgpuTextureViewRelease(s->page_view);
    if (s->page_tex)   wgpuTextureRelease(s->page_tex);
    if (s->sampler)    wgpuSamplerRelease(s->sampler);
    if (s->pipeline)   wgpuRenderPipelineRelease(s->pipeline);
    if (s->bgl)        wgpuBindGroupLayoutRelease(s->bgl);
    if (s->queue)      wgpuQueueRelease(s->queue);
    if (s->device)     wgpuDeviceRelease(s->device);
    if (s->adapter)    wgpuAdapterRelease(s->adapter);
    if (s->surface)    wgpuSurfaceRelease(s->surface);
    if (s->instance)   wgpuInstanceRelease(s->instance);
    free(s);
}
