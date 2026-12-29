// ============================================================================
// src/render/gpu/wgpu_present.c — Portable webgpu.h bounded-staging surface presenter
// ============================================================================
//
// WHY
//   Implements Hokka's draw-on-demand WebGPU presentation with a bounded
//   2-slot persistent staging ring and non-blocking wgpuDevicePoll retirement,
//   shared across macOS (Metal) and Windows (DX12/Vulkan) native shells. It is
//   the Tier 1 implementation behind hokka_backend.h.
//
// WHAT
//   1. Requests WGPUAdapter/WGPUDevice (or adopts a prewarmed pair from
//      hokka_wgpu_open_device) and builds the fullscreen BGRA8 blit pipeline
//      from WGSL; the experimental AR-SCC pipeline is built on first use.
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
// MONOGRAPH   [M:I9] [M:Y8] [M:0.5.2§10b] [M:HOKKA_BACKEND] [M:M1c]
// ============================================================================

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef _WIN32
#include <windows.h>
#endif

#include "webgpu/webgpu.h"
#include "webgpu/wgpu.h"
#include "render/gpu/wgpu_present.h"

#define STAGING_SLOTS 2

// Returns monotonic microseconds for presenter timings on each host.
static double wgpu_now_us(void) {
#ifdef _WIN32
    LARGE_INTEGER counter, frequency;
    QueryPerformanceCounter(&counter);
    QueryPerformanceFrequency(&frequency);
    return (double)counter.QuadPart * 1e6 / (double)frequency.QuadPart;
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1e6 + (double)ts.tv_nsec * 1e-3;
#endif
}

typedef struct {
    uint32_t kind, flags;
    float    x, y, w, h;
    float    radius, opacity;
    float    r, g, b, a;
    float    clip_x, clip_y, clip_w, clip_h;
    uint32_t match_idx, param_id, pad0, pad1;
} ArSccOpGPU;

typedef struct {
    uint32_t width, height, op_count, safe_early_exit;
    float    bg_r, bg_g, bg_b, bg_a;
    float    scale, pad0, pad1, pad2;
} ArSccUniformsGPU;

static const char *kArSccWGSL =
    "struct ArSccOp {\n"
    "  kind: u32, flags: u32,\n"
    "  x: f32, y: f32, w: f32, h: f32,\n"
    "  radius: f32, opacity: f32,\n"
    "  r: f32, g: f32, b: f32, a: f32,\n"
    "  clip_x: f32, clip_y: f32, clip_w: f32, clip_h: f32,\n"
    "  match_idx: u32, param_id: u32, pad0: u32, pad1: u32,\n"
    "};\n"
    "struct ArSccUniforms {\n"
    "  width: u32, height: u32, op_count: u32, safe_early_exit: u32,\n"
    "  canvas_bg: vec4<f32>,\n"
    "  scale: f32, pad0: f32, pad1: f32, pad2: f32,\n"
    "};\n"
    "@group(0) @binding(0) var<storage, read> ops: array<ArSccOp>;\n"
    "@group(0) @binding(1) var<uniform> u: ArSccUniforms;\n"
    "struct VsOut { @builtin(position) pos: vec4<f32>, };\n"
    "@vertex fn vs_ar_scc(@builtin(vertex_index) vid: u32) -> VsOut {\n"
    "  var p = array<vec2<f32>, 3>(\n"
    "    vec2<f32>(-1.0, -3.0),\n"
    "    vec2<f32>(-1.0,  1.0),\n"
    "    vec2<f32>( 3.0,  1.0)\n"
    "  );\n"
    "  var o: VsOut;\n"
    "  o.pos = vec4<f32>(p[vid], 0.0, 1.0);\n"
    "  return o;\n"
    "}\n"
    "fn over_op(s: vec4<f32>, d: vec4<f32>) -> vec4<f32> {\n"
    "  return s + d * (1.0 - s.a);\n"
    "}\n"
    "fn eval_rect_cov(p: vec2<f32>, op: ArSccOp) -> f32 {\n"
    "  if ((op.flags & 1u) != 0u) {\n"
    "    if (p.x < op.clip_x || p.x >= op.clip_x + op.clip_w ||\n"
    "        p.y < op.clip_y || p.y >= op.clip_y + op.clip_h) { return 0.0; }\n"
    "  }\n"
    "  if (p.x < op.x || p.x >= op.x + op.w || p.y < op.y || p.y >= op.y + op.h) { return 0.0; }\n"
    "  if (op.radius <= 0.0) { return 1.0; }\n"
    "  let rad = min(op.radius, min(op.w, op.h) * 0.5);\n"
    "  let half_size = vec2<f32>(op.w, op.h) * 0.5;\n"
    "  let center = vec2<f32>(op.x, op.y) + half_size;\n"
    "  let d = abs(p - center) - (half_size - vec2<f32>(rad));\n"
    "  let sdf = length(max(d, vec2<f32>(0.0))) + min(max(d.x, d.y), 0.0) - rad;\n"
    "  return clamp(0.5 - sdf, 0.0, 1.0);\n"
    "}\n"
    "@fragment fn fs_ar_scc(in: VsOut) -> @location(0) vec4<f32> {\n"
    "  let p = in.pos.xy / u.scale;\n"
    "  var stack: array<vec4<f32>, 65>;\n"
    "  var opac: array<f32, 65>;\n"
    "  var sp: u32 = 0u;\n"
    "  stack[0] = u.canvas_bg;\n"
    "  opac[0] = 1.0;\n"
    "  var i: u32 = 0u;\n"
    "  while (i < u.op_count) {\n"
    "    let op = ops[i];\n"
    "    if (op.kind == 1u) {\n"
    "      let cov = eval_rect_cov(p, op);\n"
    "      if (cov > 0.0) {\n"
    "        let c = vec4<f32>(op.r, op.g, op.b, op.a) * cov;\n"
    "        stack[sp] = over_op(c, stack[sp]);\n"
    "      }\n"
    "    } else if (op.kind == 2u) {\n"
    "      if (p.x < op.x || p.x >= op.x + op.w || p.y < op.y || p.y >= op.y + op.h) {\n"
    "        i = op.match_idx + 1u;\n"
    "        continue;\n"
    "      }\n"
    "      if (sp < 64u) {\n"
    "        sp = sp + 1u;\n"
    "        stack[sp] = vec4<f32>(0.0);\n"
    "        opac[sp] = op.opacity;\n"
    "      }\n"
    "    } else if (op.kind == 3u) {\n"
    "      if (sp > 0u) {\n"
    "        let grp = stack[sp] * opac[sp];\n"
    "        sp = sp - 1u;\n"
    "        stack[sp] = over_op(grp, stack[sp]);\n"
    "      }\n"
    "    }\n"
    "    i = i + 1u;\n"
    "  }\n"
    "  return stack[0];\n"
    "}\n";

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

typedef struct {
    HokkaWgpuSurface *s;
    double submit_us;
} WorkDoneCtx;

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
    int      page_tex_valid;   // retained page_tex holds a presented frame (damage reuse)
    WGPUBindGroup bind_group;
    // Live GPU AR-SCC pipeline and persistent bounded buffers.
    WGPURenderPipeline ar_pipeline;
    WGPUBindGroupLayout ar_bgl;
    WGPUBuffer ar_ops_buf;
    WGPUBuffer ar_uni_buf;
    WGPUBindGroup ar_bind_group;
    ArSccOpGPU *ar_ops_scratch;
    WGPUTextureFormat surface_fmt;
    uint32_t width_px;
    uint32_t height_px;
    uint32_t bytes_per_row;
    WGPUBuffer staging_buf[STAGING_SLOTS];
    int staging_mapped[STAGING_SLOTS];
    StagingMapCtx staging_ctx[STAGING_SLOTS];
    WorkDoneCtx work_ctx[STAGING_SLOTS];
    uint32_t work_ctx_idx;
    size_t staging_bytes;
    uint32_t staging_idx;
    uint64_t frames_presented;
    uint64_t frames_ar_scc;
    uint64_t frames_submitted;
    uint64_t frames_completed;
    double   last_gpu_exec_us;
};

// Wraps a C string in a WGPUStringView.
static WGPUStringView wgpu_str(const char *str) {
    WGPUStringView v = { .data = str, .length = WGPU_STRLEN };
    return v;
}

typedef struct {
    WGPUAdapter adapter;
    int done;
    int abandoned;
} AdapterWait;

// Receives async adapter request result.
static void on_adapter(WGPURequestAdapterStatus status, WGPUAdapter adapter,
                       WGPUStringView message, void *ud1, void *ud2) {
    (void)message; (void)ud2;
    AdapterWait *w = (AdapterWait *)ud1;
    if (w->abandoned) {
        if (adapter) wgpuAdapterRelease(adapter);
        free(w);
        return;
    }
    if (status == WGPURequestAdapterStatus_Success) w->adapter = adapter;
    w->done = 1;
}

typedef struct {
    WGPUDevice device;
    int done;
    int abandoned;
} DeviceWait;

// Receives async device request result.
static void on_device(WGPURequestDeviceStatus status, WGPUDevice device,
                      WGPUStringView message, void *ud1, void *ud2) {
    (void)message; (void)ud2;
    DeviceWait *w = (DeviceWait *)ud1;
    if (w->abandoned) {
        if (device) wgpuDeviceRelease(device);
        free(w);
        return;
    }
    if (status == WGPURequestDeviceStatus_Success) w->device = device;
    w->done = 1;
}

// Records completion of a submitted GPU command buffer (pure C, never calls Goose [M:Y8]).
static void on_work_done(WGPUQueueWorkDoneStatus status, WGPUStringView message,
                         void *ud1, void *ud2) {
    (void)status; (void)message; (void)ud2;
    WorkDoneCtx *wc = (WorkDoneCtx *)ud1;
    if (wc && wc->s) {
        wc->s->frames_completed += 1;
        double dt = wgpu_now_us() - wc->submit_us;
        if (dt >= 0.0) wc->s->last_gpu_exec_us = dt;
    }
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

// Waits for each probe step for at most two seconds, outside driver calls.
static int wait_done(WGPUInstance inst, int *done) {
    double deadline = wgpu_now_us() + 2000000.0;
    while (!*done && wgpu_now_us() < deadline) {
        wgpuInstanceProcessEvents(inst);
        if (*done) break;
#ifdef _WIN32
        Sleep(1);
#else
        const struct timespec pause = {0, 1000000};
        nanosleep(&pause, NULL);
#endif
    }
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

// Builds the experimental AR-SCC pipeline and its bounded buffers on first
// use. Lazy because most sessions never take this path and on D3D12 its FXC
// compile was ~half of the probe's pipeline step (E20).
// Returns 1 when the pipeline is ready.
static int ensure_ar_scc(HokkaWgpuSurface *s) {
    if (s->ar_pipeline && s->ar_ops_scratch) return 1;
    if (s->ar_pipeline) return 0;   // built before but the scratch alloc failed
    WGPUShaderSourceWGSL arWgsl = WGPU_SHADER_SOURCE_WGSL_INIT;
    arWgsl.code = wgpu_str(kArSccWGSL);
    WGPUShaderModuleDescriptor arSmd = WGPU_SHADER_MODULE_DESCRIPTOR_INIT;
    arSmd.nextInChain = &arWgsl.chain;
    WGPUShaderModule arSm = wgpuDeviceCreateShaderModule(s->device, &arSmd);

    WGPUBindGroupLayoutEntry arBglEntries[2] = {
        WGPU_BIND_GROUP_LAYOUT_ENTRY_INIT,
        WGPU_BIND_GROUP_LAYOUT_ENTRY_INIT
    };
    arBglEntries[0].binding = 0;
    arBglEntries[0].visibility = WGPUShaderStage_Fragment;
    arBglEntries[0].buffer.type = WGPUBufferBindingType_ReadOnlyStorage;
    arBglEntries[1].binding = 1;
    arBglEntries[1].visibility = WGPUShaderStage_Fragment;
    arBglEntries[1].buffer.type = WGPUBufferBindingType_Uniform;

    WGPUBindGroupLayoutDescriptor arBgld = WGPU_BIND_GROUP_LAYOUT_DESCRIPTOR_INIT;
    arBgld.entryCount = 2;
    arBgld.entries = arBglEntries;
    s->ar_bgl = wgpuDeviceCreateBindGroupLayout(s->device, &arBgld);

    WGPUPipelineLayoutDescriptor arPld = WGPU_PIPELINE_LAYOUT_DESCRIPTOR_INIT;
    arPld.bindGroupLayoutCount = 1;
    arPld.bindGroupLayouts = &s->ar_bgl;
    WGPUPipelineLayout arPl = wgpuDeviceCreatePipelineLayout(s->device, &arPld);

    WGPUColorTargetState arTarget = WGPU_COLOR_TARGET_STATE_INIT;
    arTarget.format = s->surface_fmt;
    arTarget.writeMask = WGPUColorWriteMask_All;

    WGPUFragmentState arFrag = WGPU_FRAGMENT_STATE_INIT;
    arFrag.module = arSm;
    arFrag.entryPoint = wgpu_str("fs_ar_scc");
    arFrag.targetCount = 1;
    arFrag.targets = &arTarget;

    WGPURenderPipelineDescriptor arRpd = WGPU_RENDER_PIPELINE_DESCRIPTOR_INIT;
    arRpd.layout = arPl;
    arRpd.vertex.module = arSm;
    arRpd.vertex.entryPoint = wgpu_str("vs_ar_scc");
    arRpd.primitive.topology = WGPUPrimitiveTopology_TriangleList;
    arRpd.multisample.count = 1;
    arRpd.multisample.mask = ~0u;
    arRpd.fragment = &arFrag;
    s->ar_pipeline = wgpuDeviceCreateRenderPipeline(s->device, &arRpd);

    wgpuPipelineLayoutRelease(arPl);
    wgpuShaderModuleRelease(arSm);

    WGPUBufferDescriptor opsBd = WGPU_BUFFER_DESCRIPTOR_INIT;
    opsBd.label = wgpu_str("hokka_ar_scc_ops");
    opsBd.usage = WGPUBufferUsage_Storage | WGPUBufferUsage_CopyDst;
    opsBd.size = (uint64_t)AR_SCC_MAX_OPS * sizeof(ArSccOpGPU);
    s->ar_ops_buf = wgpuDeviceCreateBuffer(s->device, &opsBd);

    WGPUBufferDescriptor uniBd = WGPU_BUFFER_DESCRIPTOR_INIT;
    uniBd.label = wgpu_str("hokka_ar_scc_uniforms");
    uniBd.usage = WGPUBufferUsage_Uniform | WGPUBufferUsage_CopyDst;
    uniBd.size = sizeof(ArSccUniformsGPU);
    s->ar_uni_buf = wgpuDeviceCreateBuffer(s->device, &uniBd);

    WGPUBindGroupEntry arEntries[2] = { WGPU_BIND_GROUP_ENTRY_INIT, WGPU_BIND_GROUP_ENTRY_INIT };
    arEntries[0].binding = 0;
    arEntries[0].buffer = s->ar_ops_buf;
    arEntries[0].offset = 0;
    arEntries[0].size = opsBd.size;
    arEntries[1].binding = 1;
    arEntries[1].buffer = s->ar_uni_buf;
    arEntries[1].offset = 0;
    arEntries[1].size = uniBd.size;

    WGPUBindGroupDescriptor arBgd = WGPU_BIND_GROUP_DESCRIPTOR_INIT;
    arBgd.layout = s->ar_bgl;
    arBgd.entryCount = 2;
    arBgd.entries = arEntries;
    s->ar_bind_group = wgpuDeviceCreateBindGroup(s->device, &arBgd);
    s->ar_ops_scratch = (ArSccOpGPU *)calloc(AR_SCC_MAX_OPS, sizeof(ArSccOpGPU));
    return s->ar_pipeline && s->ar_ops_scratch ? 1 : 0;
}

// Step times of the last hokka_wgpu_create(); one probe runs at a time.
static HokkaWgpuCreatePhases g_create_phases;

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
    td.usage = WGPUTextureUsage_TextureBinding | WGPUTextureUsage_CopyDst |
               WGPUTextureUsage_RenderAttachment;
    td.dimension = WGPUTextureDimension_2D;
    td.size = (WGPUExtent3D){ .width = w, .height = h, .depthOrArrayLayers = 1 };
    td.format = s->surface_fmt;
    td.mipLevelCount = 1;
    td.sampleCount = 1;
    s->page_tex = wgpuDeviceCreateTexture(s->device, &td);
    s->page_view = wgpuTextureCreateView(s->page_tex, NULL);
    s->page_tex_valid = 0;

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

// Copies the step times of the most recent hokka_wgpu_create() call.
void hokka_wgpu_create_phases(HokkaWgpuCreatePhases *out) {
    if (out) *out = g_create_phases;
}

// Requests an adapter of `power` preference, compatible with `surface` when
// one is given. Bounded wait; NULL when none answers.
static WGPUAdapter request_adapter(WGPUInstance inst, WGPUSurface surface,
                                   WGPUPowerPreference power) {
    AdapterWait *aw = calloc(1, sizeof(*aw));
    if (!aw) return NULL;
    WGPURequestAdapterOptions aopts = WGPU_REQUEST_ADAPTER_OPTIONS_INIT;
    aopts.compatibleSurface = surface;
    aopts.powerPreference = power;
    WGPURequestAdapterCallbackInfo acb = WGPU_REQUEST_ADAPTER_CALLBACK_INFO_INIT;
    acb.mode = WGPUCallbackMode_AllowProcessEvents;
    acb.callback = on_adapter;
    acb.userdata1 = aw;
    wgpuInstanceRequestAdapter(inst, &aopts, acb);
    // Bounded pump: a stalled runtime must not block tier fallback forever.
    if (!wait_done(inst, &aw->done)) {
        aw->abandoned = 1;   // the outstanding callback owns it through shutdown
        return NULL;
    }
    WGPUAdapter a = aw->adapter;
    free(aw);
    return a;
}

// Requests the device of `adapter`. Bounded wait; NULL on failure.
static WGPUDevice request_device(WGPUInstance inst, WGPUAdapter adapter) {
    DeviceWait *dw = calloc(1, sizeof(*dw));
    if (!dw) return NULL;
    WGPUDeviceExtras dex;
    memset(&dex, 0, sizeof(dex));
    dex.chain.sType = (WGPUSType)WGPUSType_DeviceExtras;
    dex.memoryHints = WGPUMemoryHints_MemoryUsage;
    WGPUDeviceDescriptor ddesc = WGPU_DEVICE_DESCRIPTOR_INIT;
    ddesc.label = wgpu_str("hokka_device");
    ddesc.nextInChain = &dex.chain;
    WGPURequestDeviceCallbackInfo dcb = WGPU_REQUEST_DEVICE_CALLBACK_INFO_INIT;
    dcb.mode = WGPUCallbackMode_AllowProcessEvents;
    dcb.callback = on_device;
    dcb.userdata1 = dw;
    wgpuAdapterRequestDevice(adapter, &ddesc, dcb);
    if (!wait_done(inst, &dw->done)) {
        dw->abandoned = 1;
        return NULL;
    }
    WGPUDevice d = dw->device;
    free(dw);
    return d;
}

// Copies the adapter's device name (truncated) into `out`, for the probe record.
static void adapter_name(WGPUAdapter adapter, char *out, size_t cap) {
    out[0] = 0;
    WGPUAdapterInfo info = WGPU_ADAPTER_INFO_INIT;
    if (wgpuAdapterGetInfo(adapter, &info) != WGPUStatus_Success) return;
    size_t n = !info.device.data ? 0
             : info.device.length == WGPU_STRLEN ? strlen(info.device.data) : info.device.length;
    if (n >= cap) n = cap - 1;
    if (n) memcpy(out, info.device.data, n);
    out[n] = 0;
    wgpuAdapterInfoFreeMembers(info);
}

// Opens an adapter of `power` preference without a surface, and its device,
// for a prewarm worker. Returns 1 with both handles set, 0 with none.
int hokka_wgpu_open_device(WGPUInstance instance, WGPUPowerPreference power,
                           WGPUAdapter *adapter, WGPUDevice *device) {
    *adapter = NULL;
    *device = NULL;
    if (!instance) return 0;
    WGPUAdapter a = request_adapter(instance, NULL, power);
    if (!a) return 0;
    WGPUDevice d = request_device(instance, a);
    if (!d) { wgpuAdapterRelease(a); return 0; }
    *adapter = a;
    *device = d;
    return 1;
}

// Opens adapter (of `power` preference), device, blit pipeline and swapchain
// for `surface`. A prewarmed `adapter` + `device` pair (both or neither) is
// adopted instead of requesting new ones; ownership passes in, also on failure.
// Each step's wall time goes into g_create_phases for the E20 breakdown.
HokkaWgpuSurface *hokka_wgpu_create(WGPUInstance instance, WGPUSurface surface,
                                    uint32_t width_px, uint32_t height_px,
                                    WGPUPowerPreference power,
                                    WGPUAdapter adapter, WGPUDevice device) {
    memset(&g_create_phases, 0, sizeof(g_create_phases));
    if (!instance || !surface) return NULL;
    double t = wgpu_now_us();
    HokkaWgpuSurface *s = (HokkaWgpuSurface *)calloc(1, sizeof(HokkaWgpuSurface));
    if (!s) {
        // Ownership passes in on failure: release everything handed to us.
        if (device) wgpuDeviceRelease(device);
        if (adapter) wgpuAdapterRelease(adapter);
        wgpuSurfaceRelease(surface);
        wgpuInstanceRelease(instance);
        return NULL;
    }
    s->instance = instance;
    s->surface = surface;

    // 1. Adapter and device: handed in (prewarmed without a surface), or
    //    requested now against this surface.
    if (adapter && device) {
        s->adapter = adapter;
        s->device = device;
    } else {
        s->adapter = request_adapter(s->instance, s->surface, power);
        g_create_phases.adapter_ms = (wgpu_now_us() - t) / 1000.0;
        t = wgpu_now_us();
        if (!s->adapter) { hokka_wgpu_destroy(s); return NULL; }
        s->device = request_device(s->instance, s->adapter);
        g_create_phases.device_ms = (wgpu_now_us() - t) / 1000.0;
        t = wgpu_now_us();
        if (!s->device) { hokka_wgpu_destroy(s); return NULL; }
    }
    adapter_name(s->adapter, g_create_phases.device, sizeof(g_create_phases.device));

    s->queue = wgpuDeviceGetQueue(s->device);
    // Surface capability probe: a surface we can't configure is not a working
    // tier, no matter that an adapter answered [M:HOKKA_BACKEND].
    if (!probe_surface_format(s->surface, s->adapter, &s->surface_fmt)) {
        hokka_wgpu_destroy(s); return NULL;
    }
    g_create_phases.caps_ms = (wgpu_now_us() - t) / 1000.0;
    t = wgpu_now_us();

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

    // The AR-SCC pipeline is built on first use (ensure_ar_scc).


    g_create_phases.pipeline_ms = (wgpu_now_us() - t) / 1000.0;
    t = wgpu_now_us();
    rebuild_resources(s, width_px, height_px);
    g_create_phases.resources_ms = (wgpu_now_us() - t) / 1000.0;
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
    return hokka_wgpu_present_pixels_damaged(s, bgra_pixels, src_stride, NULL, 0, NULL);
}

int hokka_wgpu_present_pixels_damaged(HokkaWgpuSurface *surface, const void *bgra_pixels,
                                      uint32_t source_stride,
                                      const HokkaDamageRect *rects, uint32_t rect_count,
                                      uint64_t *out_upload_bytes) {
    if (out_upload_bytes) *out_upload_bytes = 0;
    if (!bgra_pixels || !hokka_wgpu_can_present(surface)) return 0;
    uint32_t slot = surface->staging_idx;

    // Validate partial-upload eligibility: requires valid retained page_tex and
    // total aligned sub-rect staging bytes within staging buffer capacity.
    int use_partial = (rects && rect_count > 0 && rect_count <= HOKKA_DAMAGE_MAX_RECTS &&
                       surface->page_tex_valid);
    size_t rect_offsets[HOKKA_DAMAGE_MAX_RECTS];
    uint32_t rect_row_bytes[HOKKA_DAMAGE_MAX_RECTS];
    HokkaDamageRect clipped_rects[HOKKA_DAMAGE_MAX_RECTS];
    uint32_t valid_rect_count = 0;
    size_t total_partial_bytes = 0;

    if (use_partial) {
        size_t staging_cursor = 0;
        for (uint32_t index = 0; index < rect_count; index++) {
            HokkaDamageRect rect = rects[index];
            if (rect.x0 < 0) rect.x0 = 0;
            if (rect.y0 < 0) rect.y0 = 0;
            if (rect.x1 > (int32_t)surface->width_px) rect.x1 = (int32_t)surface->width_px;
            if (rect.y1 > (int32_t)surface->height_px) rect.y1 = (int32_t)surface->height_px;
            if (rect.x0 >= rect.x1 || rect.y0 >= rect.y1) continue;
            uint32_t rect_width = (uint32_t)(rect.x1 - rect.x0);
            uint32_t rect_height = (uint32_t)(rect.y1 - rect.y0);
            uint32_t aligned_row_bytes = ((rect_width * 4u) + 255u) & ~255u;
            staging_cursor = (staging_cursor + 255u) & ~(size_t)255u;
            size_t required_bytes = (size_t)aligned_row_bytes * (size_t)rect_height;
            if (staging_cursor + required_bytes > surface->staging_bytes) {
                use_partial = 0;
                break;
            }
            clipped_rects[valid_rect_count] = rect;
            rect_offsets[valid_rect_count] = staging_cursor;
            rect_row_bytes[valid_rect_count] = aligned_row_bytes;
            staging_cursor += required_bytes;
            total_partial_bytes += required_bytes;
            valid_rect_count++;
        }
        if (valid_rect_count == 0) use_partial = 0;
    }

    void *mapped_staging = wgpuBufferGetMappedRange(surface->staging_buf[slot], 0, surface->staging_bytes);
    if (!mapped_staging) return 0;

    uint64_t uploaded_bytes = 0;
    if (use_partial) {
        for (uint32_t index = 0; index < valid_rect_count; index++) {
            HokkaDamageRect rect = clipped_rects[index];
            uint32_t rect_width = (uint32_t)(rect.x1 - rect.x0);
            uint32_t rect_height = (uint32_t)(rect.y1 - rect.y0);
            size_t copy_row_bytes = (size_t)rect_width * 4u;
            uint8_t *dest_base = (uint8_t *)mapped_staging + rect_offsets[index];
            for (uint32_t row = 0; row < rect_height; row++) {
                const uint8_t *source_row = (const uint8_t *)bgra_pixels +
                    (size_t)(rect.y0 + (int32_t)row) * source_stride + (size_t)rect.x0 * 4u;
                memcpy(dest_base + (size_t)row * rect_row_bytes[index], source_row, copy_row_bytes);
            }
        }
        uploaded_bytes = (uint64_t)total_partial_bytes;
    } else {
        if (source_stride == surface->bytes_per_row) {
            memcpy(mapped_staging, bgra_pixels, surface->staging_bytes);
        } else {
            size_t copy_row_bytes = (size_t)surface->width_px * 4u;
            if (source_stride < copy_row_bytes) copy_row_bytes = source_stride;
            for (uint32_t row = 0; row < surface->height_px; row++) {
                memcpy((uint8_t *)mapped_staging + (size_t)row * surface->bytes_per_row,
                       (const uint8_t *)bgra_pixels + (size_t)row * source_stride, copy_row_bytes);
            }
        }
        uploaded_bytes = (uint64_t)surface->staging_bytes;
    }
    wgpuBufferUnmap(surface->staging_buf[slot]);
    surface->staging_mapped[slot] = 0;

    WGPUSurfaceTexture surface_texture = WGPU_SURFACE_TEXTURE_INIT;
    wgpuSurfaceGetCurrentTexture(surface->surface, &surface_texture);
    if (surface_texture.status == WGPUSurfaceGetCurrentTextureStatus_Outdated ||
        surface_texture.status == WGPUSurfaceGetCurrentTextureStatus_Lost) {
        if (surface_texture.texture) wgpuTextureRelease(surface_texture.texture);
        rebuild_resources(surface, surface->width_px, surface->height_px);
        return 0;
    }
    if (surface_texture.status != WGPUSurfaceGetCurrentTextureStatus_SuccessOptimal &&
        surface_texture.status != WGPUSurfaceGetCurrentTextureStatus_SuccessSuboptimal) {
        if (surface_texture.texture) wgpuTextureRelease(surface_texture.texture);
        WGPUBufferMapCallbackInfo map_callback = WGPU_BUFFER_MAP_CALLBACK_INFO_INIT;
        map_callback.mode = WGPUCallbackMode_AllowProcessEvents;
        map_callback.callback = on_staging_mapped;
        map_callback.userdata1 = &surface->staging_ctx[slot];
        wgpuBufferMapAsync(surface->staging_buf[slot], WGPUMapMode_Write, 0,
                           surface->staging_bytes, map_callback);
        return 0;
    }

    WGPUTextureView swapchain_view = wgpuTextureCreateView(surface_texture.texture, NULL);
    WGPUCommandEncoder encoder = wgpuDeviceCreateCommandEncoder(surface->device, NULL);

    if (use_partial) {
        for (uint32_t index = 0; index < valid_rect_count; index++) {
            HokkaDamageRect rect = clipped_rects[index];
            uint32_t rect_width = (uint32_t)(rect.x1 - rect.x0);
            uint32_t rect_height = (uint32_t)(rect.y1 - rect.y0);
            WGPUTexelCopyBufferInfo source_buffer = WGPU_TEXEL_COPY_BUFFER_INFO_INIT;
            source_buffer.layout.offset = (uint64_t)rect_offsets[index];
            source_buffer.layout.bytesPerRow = rect_row_bytes[index];
            source_buffer.layout.rowsPerImage = rect_height;
            source_buffer.buffer = surface->staging_buf[slot];
            WGPUTexelCopyTextureInfo dest_texture = WGPU_TEXEL_COPY_TEXTURE_INFO_INIT;
            dest_texture.texture = surface->page_tex;
            dest_texture.origin = (WGPUOrigin3D){ .x = (uint32_t)rect.x0, .y = (uint32_t)rect.y0, .z = 0 };
            WGPUExtent3D copy_extent = { .width = rect_width, .height = rect_height, .depthOrArrayLayers = 1 };
            wgpuCommandEncoderCopyBufferToTexture(encoder, &source_buffer, &dest_texture, &copy_extent);
        }
    } else {
        WGPUTexelCopyBufferInfo source_buffer = WGPU_TEXEL_COPY_BUFFER_INFO_INIT;
        source_buffer.layout.bytesPerRow = surface->bytes_per_row;
        source_buffer.layout.rowsPerImage = surface->height_px;
        source_buffer.buffer = surface->staging_buf[slot];
        WGPUTexelCopyTextureInfo dest_texture = WGPU_TEXEL_COPY_TEXTURE_INFO_INIT;
        dest_texture.texture = surface->page_tex;
        WGPUExtent3D copy_extent = { .width = surface->width_px, .height = surface->height_px, .depthOrArrayLayers = 1 };
        wgpuCommandEncoderCopyBufferToTexture(encoder, &source_buffer, &dest_texture, &copy_extent);
        surface->page_tex_valid = 1;
    }

    WGPURenderPassColorAttachment color_attachment = WGPU_RENDER_PASS_COLOR_ATTACHMENT_INIT;
    color_attachment.view = swapchain_view;
    color_attachment.loadOp = WGPULoadOp_Clear;
    color_attachment.storeOp = WGPUStoreOp_Store;
    color_attachment.clearValue = (WGPUColor){ 0.98, 0.976, 0.96, 1.0 };

    WGPURenderPassDescriptor render_pass_desc = WGPU_RENDER_PASS_DESCRIPTOR_INIT;
    render_pass_desc.colorAttachmentCount = 1;
    render_pass_desc.colorAttachments = &color_attachment;

    WGPURenderPassEncoder blit_pass = wgpuCommandEncoderBeginRenderPass(encoder, &render_pass_desc);
    wgpuRenderPassEncoderSetPipeline(blit_pass, surface->pipeline);
    wgpuRenderPassEncoderSetBindGroup(blit_pass, 0, surface->bind_group, 0, NULL);
    wgpuRenderPassEncoderDraw(blit_pass, 3, 1, 0, 0);
    wgpuRenderPassEncoderEnd(blit_pass);
    wgpuRenderPassEncoderRelease(blit_pass);

    WGPUCommandBuffer command_buffer = wgpuCommandEncoderFinish(encoder, NULL);
    wgpuQueueSubmit(surface->queue, 1, &command_buffer);
    surface->frames_submitted += 1;

    uint32_t work_slot = surface->work_ctx_idx % STAGING_SLOTS;
    surface->work_ctx_idx++;
    surface->work_ctx[work_slot].s = surface;
    surface->work_ctx[work_slot].submit_us = wgpu_now_us();

    WGPUQueueWorkDoneCallbackInfo work_done_callback = WGPU_QUEUE_WORK_DONE_CALLBACK_INFO_INIT;
    work_done_callback.mode = WGPUCallbackMode_AllowProcessEvents;
    work_done_callback.callback = on_work_done;
    work_done_callback.userdata1 = &surface->work_ctx[work_slot];
    wgpuQueueOnSubmittedWorkDone(surface->queue, work_done_callback);

    WGPUBufferMapCallbackInfo map_callback = WGPU_BUFFER_MAP_CALLBACK_INFO_INIT;
    map_callback.mode = WGPUCallbackMode_AllowProcessEvents;
    map_callback.callback = on_staging_mapped;
    map_callback.userdata1 = &surface->staging_ctx[slot];
    wgpuBufferMapAsync(surface->staging_buf[slot], WGPUMapMode_Write, 0,
                       surface->staging_bytes, map_callback);
    surface->staging_idx = (slot + 1) % STAGING_SLOTS;

    WGPUStatus present_status = wgpuSurfacePresent(surface->surface);
    hokka_wgpu_poll(surface);

    wgpuCommandBufferRelease(command_buffer);
    wgpuCommandEncoderRelease(encoder);
    wgpuTextureViewRelease(swapchain_view);
    wgpuTextureRelease(surface_texture.texture);

    if (out_upload_bytes) *out_upload_bytes = uploaded_bytes;
    if (present_status != WGPUStatus_Success) return 0;
    surface->frames_presented += 1;
    return 1;
}

int hokka_wgpu_present_ar_scc(HokkaWgpuSurface *s, const ArSccPlan *plan, float scale,
                              HokkaWgpuFrameTiming *timing_out) {
    return hokka_wgpu_present_ar_scc_damaged(s, plan, scale, NULL, 0, timing_out);
}

int hokka_wgpu_present_ar_scc_damaged(HokkaWgpuSurface *surface, const ArSccPlan *plan, float scale,
                                      const HokkaDamageRect *rects, uint32_t rect_count,
                                      HokkaWgpuFrameTiming *timing_out) {
    if (!surface || !plan || !surface->surface || !surface->device || !ensure_ar_scc(surface)) return 0;
    hokka_wgpu_poll(surface);
    if (hokka_wgpu_in_flight(surface) >= STAGING_SLOTS) return 0;
    if (scale < 0.25f) scale = 0.25f;

    double upload_start_us = wgpu_now_us();
    uint32_t op_count = plan->op_count;
    if (op_count > AR_SCC_MAX_OPS) op_count = AR_SCC_MAX_OPS;
    for (uint32_t index = 0; index < op_count; index++) {
        const ArSccOp *source_op = &plan->ops[index];
        ArSccOpGPU *dest_op = &surface->ar_ops_scratch[index];
        dest_op->kind = source_op->kind;
        dest_op->flags = source_op->flags;
        dest_op->x = source_op->x; dest_op->y = source_op->y;
        dest_op->w = source_op->w; dest_op->h = source_op->h;
        dest_op->radius = source_op->radius; dest_op->opacity = source_op->opacity;
        dest_op->r = source_op->r; dest_op->g = source_op->g;
        dest_op->b = source_op->b; dest_op->a = source_op->a;
        dest_op->clip_x = source_op->clip_x; dest_op->clip_y = source_op->clip_y;
        dest_op->clip_w = source_op->clip_w; dest_op->clip_h = source_op->clip_h;
        dest_op->match_idx = source_op->match_idx;
        dest_op->param_id = source_op->param_id;
        dest_op->pad0 = 0; dest_op->pad1 = 0;
    }
    if (op_count > 0) {
        wgpuQueueWriteBuffer(surface->queue, surface->ar_ops_buf, 0,
                             surface->ar_ops_scratch, (size_t)op_count * sizeof(ArSccOpGPU));
    }

    uint32_t canvas_bg = plan->canvas_bg_argb;
    float bg_alpha = (float)((canvas_bg >> 24) & 0xFFu) / 255.0f;
    float bg_red = ((float)((canvas_bg >> 16) & 0xFFu) / 255.0f) * bg_alpha;
    float bg_green = ((float)((canvas_bg >> 8) & 0xFFu) / 255.0f) * bg_alpha;
    float bg_blue = ((float)(canvas_bg & 0xFFu) / 255.0f) * bg_alpha;
    ArSccUniformsGPU uniforms = {
        .width = surface->width_px,
        .height = surface->height_px,
        .op_count = op_count,
        .safe_early_exit = plan->enable_safe_early_exit,
        .bg_r = bg_red, .bg_g = bg_green, .bg_b = bg_blue, .bg_a = bg_alpha,
        .scale = scale, .pad0 = 0.0f, .pad1 = 0.0f, .pad2 = 0.0f,
    };
    wgpuQueueWriteBuffer(surface->queue, surface->ar_uni_buf, 0, &uniforms, sizeof(uniforms));
    double upload_end_us = wgpu_now_us();

    WGPUSurfaceTexture surface_texture = WGPU_SURFACE_TEXTURE_INIT;
    wgpuSurfaceGetCurrentTexture(surface->surface, &surface_texture);
    if (surface_texture.status == WGPUSurfaceGetCurrentTextureStatus_Outdated ||
        surface_texture.status == WGPUSurfaceGetCurrentTextureStatus_Lost) {
        if (surface_texture.texture) wgpuTextureRelease(surface_texture.texture);
        rebuild_resources(surface, surface->width_px, surface->height_px);
        return 0;
    }
    if (surface_texture.status != WGPUSurfaceGetCurrentTextureStatus_SuccessOptimal &&
        surface_texture.status != WGPUSurfaceGetCurrentTextureStatus_SuccessSuboptimal) {
        if (surface_texture.texture) wgpuTextureRelease(surface_texture.texture);
        return 0;
    }

    WGPUTextureView swapchain_view = wgpuTextureCreateView(surface_texture.texture, NULL);
    double acquire_end_us = wgpu_now_us();
    WGPUCommandEncoder encoder = wgpuDeviceCreateCommandEncoder(surface->device, NULL);

    int use_scissored = (rects && rect_count > 0 && surface->page_view && surface->page_tex_valid);
    if (use_scissored || (rects != NULL && surface->page_view)) {
        // Render into retained page_tex (Load when partial+valid, Clear when full),
        // then blit page_tex to freshly acquired swapchain image.
        WGPURenderPassColorAttachment retained_attachment = WGPU_RENDER_PASS_COLOR_ATTACHMENT_INIT;
        retained_attachment.view = surface->page_view;
        retained_attachment.loadOp = use_scissored ? WGPULoadOp_Load : WGPULoadOp_Clear;
        retained_attachment.storeOp = WGPUStoreOp_Store;
        retained_attachment.clearValue = (WGPUColor){ bg_red, bg_green, bg_blue, bg_alpha };

        WGPURenderPassDescriptor retained_pass_desc = WGPU_RENDER_PASS_DESCRIPTOR_INIT;
        retained_pass_desc.colorAttachmentCount = 1;
        retained_pass_desc.colorAttachments = &retained_attachment;

        WGPURenderPassEncoder retained_pass = wgpuCommandEncoderBeginRenderPass(encoder, &retained_pass_desc);
        wgpuRenderPassEncoderSetPipeline(retained_pass, surface->ar_pipeline);
        wgpuRenderPassEncoderSetBindGroup(retained_pass, 0, surface->ar_bind_group, 0, NULL);
        if (use_scissored) {
            for (uint32_t index = 0; index < rect_count; index++) {
                HokkaDamageRect rect = rects[index];
                if (rect.x0 < 0) rect.x0 = 0;
                if (rect.y0 < 0) rect.y0 = 0;
                if (rect.x1 > (int32_t)surface->width_px) rect.x1 = (int32_t)surface->width_px;
                if (rect.y1 > (int32_t)surface->height_px) rect.y1 = (int32_t)surface->height_px;
                if (rect.x0 >= rect.x1 || rect.y0 >= rect.y1) continue;
                wgpuRenderPassEncoderSetScissorRect(retained_pass,
                    (uint32_t)rect.x0, (uint32_t)rect.y0,
                    (uint32_t)(rect.x1 - rect.x0), (uint32_t)(rect.y1 - rect.y0));
                wgpuRenderPassEncoderDraw(retained_pass, 3, 1, 0, 0);
            }
        } else {
            wgpuRenderPassEncoderDraw(retained_pass, 3, 1, 0, 0);
            surface->page_tex_valid = 1;
        }
        wgpuRenderPassEncoderEnd(retained_pass);
        wgpuRenderPassEncoderRelease(retained_pass);

        WGPURenderPassColorAttachment blit_attachment = WGPU_RENDER_PASS_COLOR_ATTACHMENT_INIT;
        blit_attachment.view = swapchain_view;
        blit_attachment.loadOp = WGPULoadOp_Clear;
        blit_attachment.storeOp = WGPUStoreOp_Store;
        blit_attachment.clearValue = (WGPUColor){ bg_red, bg_green, bg_blue, bg_alpha };

        WGPURenderPassDescriptor blit_pass_desc = WGPU_RENDER_PASS_DESCRIPTOR_INIT;
        blit_pass_desc.colorAttachmentCount = 1;
        blit_pass_desc.colorAttachments = &blit_attachment;

        WGPURenderPassEncoder blit_pass = wgpuCommandEncoderBeginRenderPass(encoder, &blit_pass_desc);
        wgpuRenderPassEncoderSetPipeline(blit_pass, surface->pipeline);
        wgpuRenderPassEncoderSetBindGroup(blit_pass, 0, surface->bind_group, 0, NULL);
        wgpuRenderPassEncoderDraw(blit_pass, 3, 1, 0, 0);
        wgpuRenderPassEncoderEnd(blit_pass);
        wgpuRenderPassEncoderRelease(blit_pass);
    } else {
        // Direct full-screen render to swapchain (baseline behavior).
        WGPURenderPassColorAttachment direct_attachment = WGPU_RENDER_PASS_COLOR_ATTACHMENT_INIT;
        direct_attachment.view = swapchain_view;
        direct_attachment.loadOp = WGPULoadOp_Clear;
        direct_attachment.storeOp = WGPUStoreOp_Store;
        direct_attachment.clearValue = (WGPUColor){ bg_red, bg_green, bg_blue, bg_alpha };

        WGPURenderPassDescriptor direct_pass_desc = WGPU_RENDER_PASS_DESCRIPTOR_INIT;
        direct_pass_desc.colorAttachmentCount = 1;
        direct_pass_desc.colorAttachments = &direct_attachment;

        WGPURenderPassEncoder direct_pass = wgpuCommandEncoderBeginRenderPass(encoder, &direct_pass_desc);
        wgpuRenderPassEncoderSetPipeline(direct_pass, surface->ar_pipeline);
        wgpuRenderPassEncoderSetBindGroup(direct_pass, 0, surface->ar_bind_group, 0, NULL);
        wgpuRenderPassEncoderDraw(direct_pass, 3, 1, 0, 0);
        wgpuRenderPassEncoderEnd(direct_pass);
        wgpuRenderPassEncoderRelease(direct_pass);
    }

    WGPUCommandBuffer command_buffer = wgpuCommandEncoderFinish(encoder, NULL);
    double encode_end_us = wgpu_now_us();

    wgpuQueueSubmit(surface->queue, 1, &command_buffer);
    surface->frames_submitted += 1;

    uint32_t work_slot = surface->work_ctx_idx % STAGING_SLOTS;
    surface->work_ctx_idx++;
    surface->work_ctx[work_slot].s = surface;
    surface->work_ctx[work_slot].submit_us = wgpu_now_us();

    WGPUQueueWorkDoneCallbackInfo work_done_callback = WGPU_QUEUE_WORK_DONE_CALLBACK_INFO_INIT;
    work_done_callback.mode = WGPUCallbackMode_AllowProcessEvents;
    work_done_callback.callback = on_work_done;
    work_done_callback.userdata1 = &surface->work_ctx[work_slot];
    wgpuQueueOnSubmittedWorkDone(surface->queue, work_done_callback);
    double submit_end_us = wgpu_now_us();

    WGPUStatus present_status = wgpuSurfacePresent(surface->surface);
    hokka_wgpu_poll(surface);
    double present_end_us = wgpu_now_us();

    wgpuCommandBufferRelease(command_buffer);
    wgpuCommandEncoderRelease(encoder);
    wgpuTextureViewRelease(swapchain_view);
    wgpuTextureRelease(surface_texture.texture);

    if (present_status != WGPUStatus_Success) return 0;
    surface->frames_presented += 1;
    surface->frames_ar_scc += 1;
    if (timing_out) {
        timing_out->upload_us = upload_end_us - upload_start_us;
        timing_out->acquire_us = acquire_end_us - upload_end_us;
        timing_out->encode_us = encode_end_us - acquire_end_us;
        timing_out->submit_us = submit_end_us - encode_end_us;
        timing_out->present_us = present_end_us - submit_end_us;
        timing_out->last_gpu_exec_us = surface->last_gpu_exec_us;
        timing_out->gpu_ops_uploaded = op_count;
    }
    return 1;
}

uint64_t hokka_wgpu_ar_scc_frame_count(const HokkaWgpuSurface *s) {
    return s ? s->frames_ar_scc : 0;
}

double hokka_wgpu_last_gpu_exec_us(const HokkaWgpuSurface *s) {
    return s ? s->last_gpu_exec_us : 0.0;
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
    free(s->ar_ops_scratch);
    if (s->ar_bind_group) wgpuBindGroupRelease(s->ar_bind_group);
    if (s->ar_uni_buf)    wgpuBufferRelease(s->ar_uni_buf);
    if (s->ar_ops_buf)    wgpuBufferRelease(s->ar_ops_buf);
    if (s->ar_pipeline)   wgpuRenderPipelineRelease(s->ar_pipeline);
    if (s->ar_bgl)        wgpuBindGroupLayoutRelease(s->ar_bgl);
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
