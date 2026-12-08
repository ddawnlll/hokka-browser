// R16 Isolated Rendering Backend Microbenchmark (Research Prototype — Not Production Code)
// Compares: (1) CPU CoreGraphics + Staging Upload + Blit, (2) Direct WGSL Instanced SDF Rects,
// and (3) Cached Texture Blit on identical Apple M3 Pro Metal/wgpu-native hardware at 2560x1600.

#import <CoreGraphics/CoreGraphics.h>
#import <Foundation/Foundation.h>
#include <mach/mach.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "webgpu/webgpu.h"
#include "webgpu/wgpu.h"

#define W_PX 2560u
#define H_PX 1600u
#define WARMUP 5
#define RUNS 30

typedef struct {
    float x, y, w, h;
    float r, g, b, a;
    float br, bg, bb, ba;
    float radius, border_w, vw, vh;
} RectInst;

static uint64_t now_ns(void) {
    return clock_gettime_nsec_np(CLOCK_UPTIME_RAW);
}

static double phys_footprint_mb(void) {
    task_vm_info_data_t info;
    mach_msg_type_number_t cnt = TASK_VM_INFO_COUNT;
    if (task_info(mach_task_self(), TASK_VM_INFO, (task_info_t)&info, &cnt) == KERN_SUCCESS) {
        return (double)info.phys_footprint / (1024.0 * 1024.0);
    }
    return 0.0;
}

static WGPUStringView wstr(const char *s) {
    return (WGPUStringView){ .data = s, .length = WGPU_STRLEN };
}

typedef struct { WGPUAdapter a; int done; } AdWait;
static void on_ad(WGPURequestAdapterStatus st, WGPUAdapter a, WGPUStringView m, void *u1, void *u2) {
    (void)m; (void)u2; AdWait *w = u1; if (st == WGPURequestAdapterStatus_Success) w->a = a; w->done = 1;
}
typedef struct { WGPUDevice d; int done; } DevWait;
static void on_dev(WGPURequestDeviceStatus st, WGPUDevice d, WGPUStringView m, void *u1, void *u2) {
    (void)m; (void)u2; DevWait *w = u1; if (st == WGPURequestDeviceStatus_Success) w->d = d; w->done = 1;
}

static const char *kBlitWGSL =
    "struct VsOut { @builtin(position) pos: vec4<f32>, @location(0) uv: vec2<f32> };\n"
    "@vertex fn vs_main(@builtin(vertex_index) vid: u32) -> VsOut {\n"
    "  var p = array<vec2<f32>,3>(vec2(-1.0,-3.0), vec2(-1.0,1.0), vec2(3.0,1.0));\n"
    "  var uv = array<vec2<f32>,3>(vec2(0.0,2.0), vec2(0.0,0.0), vec2(2.0,0.0));\n"
    "  var o: VsOut; o.pos = vec4<f32>(p[vid], 0.0, 1.0); o.uv = uv[vid]; return o;\n"
    "}\n"
    "@group(0) @binding(0) var tex: texture_2d<f32>;\n"
    "@group(0) @binding(1) var smp: sampler;\n"
    "@fragment fn fs_main(in: VsOut) -> @location(0) vec4<f32> {\n"
    "  return textureSample(tex, smp, in.uv);\n"
    "}\n";

static const char *kInstWGSL =
    "struct RectInst {\n"
    "  rect: vec4<f32>, fill: vec4<f32>, border: vec4<f32>, params: vec4<f32>,\n"
    "};\n"
    "@group(0) @binding(0) var<storage, read> insts: array<RectInst>;\n"
    "struct VsOut {\n"
    "  @builtin(position) pos: vec4<f32>,\n"
    "  @location(0) local: vec2<f32>,\n"
    "  @location(1) @interpolate(flat) idx: u32,\n"
    "};\n"
    "@vertex fn vs_main(@builtin(vertex_index) vid: u32, @builtin(instance_index) iid: u32) -> VsOut {\n"
    "  let r = insts[iid];\n"
    "  var corners = array<vec2<f32>,6>(vec2(0.0,0.0), vec2(1.0,0.0), vec2(1.0,1.0), vec2(0.0,0.0), vec2(1.0,1.0), vec2(0.0,1.0));\n"
    "  let c = corners[vid];\n"
    "  let px = r.rect.xy + c * r.rect.zw;\n"
    "  let ndc = vec2<f32>((px.x / r.params.z) * 2.0 - 1.0, 1.0 - (px.y / r.params.w) * 2.0);\n"
    "  var o: VsOut; o.pos = vec4<f32>(ndc, 0.0, 1.0); o.local = c * r.rect.zw; o.idx = iid; return o;\n"
    "}\n"
    "@fragment fn fs_main(in: VsOut) -> @location(0) vec4<f32> {\n"
    "  let r = insts[in.idx];\n"
    "  let half_sz = r.rect.zw * 0.5;\n"
    "  let p = in.local - half_sz;\n"
    "  let rad = min(r.params.x, min(half_sz.x, half_sz.y));\n"
    "  let q = abs(p) - half_sz + vec2<f32>(rad, rad);\n"
    "  let d = length(max(q, vec2<f32>(0.0, 0.0))) + min(max(q.x, q.y), 0.0) - rad;\n"
    "  if (d > 0.5) { discard; }\n"
    "  let bw = r.params.y;\n"
    "  if (bw > 0.0 && d > -bw) { return r.border; }\n"
    "  return r.fill;\n"
    "}\n";

static int cmp_dbl(const void *a, const void *b) {
    double da = *(const double *)a, db = *(const double *)b;
    return (da > db) - (da < db);
}

static void print_stats(const char *backend, uint32_t n, double *ms, size_t cnt, double fp_mb) {
    qsort(ms, cnt, sizeof(double), cmp_dbl);
    double p50 = ms[cnt / 2];
    double p95 = ms[(size_t)((cnt - 1) * 0.95)];
    double sum = 0; for (size_t i = 0; i < cnt; i++) sum += ms[i];
    printf("{\"backend\":\"%s\",\"n\":%u,\"p50_ms\":%.3f,\"p95_ms\":%.3f,\"mean_ms\":%.3f,\"phys_footprint_mb\":%.2f}\n",
           backend, n, p50, p95, sum / (double)cnt, fp_mb);
}

static void fill_rects(RectInst *out, uint32_t n) {
    uint32_t cols = 64;
    for (uint32_t i = 0; i < n; i++) {
        uint32_t col = i % cols, row = i / cols;
        out[i] = (RectInst){
            .x = 16.0f + col * 38.0f, .y = 16.0f + (row % 40) * 38.0f, .w = 32.0f, .h = 32.0f,
            .r = 0.29f, .g = 0.49f, .b = 0.78f, .a = 1.0f,
            .br = 0.17f, .bg = 0.30f, .bb = 0.49f, .ba = 1.0f,
            .radius = 6.0f, .border_w = 2.0f, .vw = (float)W_PX, .vh = (float)H_PX
        };
    }
}

int main(void) {
    WGPUInstanceDescriptor idesc = WGPU_INSTANCE_DESCRIPTOR_INIT;
    WGPUInstance inst = wgpuCreateInstance(&idesc);
    AdWait aw = {0};
    WGPURequestAdapterOptions aopts = WGPU_REQUEST_ADAPTER_OPTIONS_INIT;
    wgpuInstanceRequestAdapter(inst, &aopts,
                               (WGPURequestAdapterCallbackInfo){ .mode = WGPUCallbackMode_AllowProcessEvents, .callback = on_ad, .userdata1 = &aw });
    while (!aw.done) wgpuInstanceProcessEvents(inst);
    DevWait dw = {0};
    WGPUDeviceDescriptor ddesc = WGPU_DEVICE_DESCRIPTOR_INIT;
    wgpuAdapterRequestDevice(aw.a, &ddesc,
                             (WGPURequestDeviceCallbackInfo){ .mode = WGPUCallbackMode_AllowProcessEvents, .callback = on_dev, .userdata1 = &dw });
    while (!dw.done) wgpuInstanceProcessEvents(inst);
    WGPUDevice dev = dw.d;
    WGPUQueue queue = wgpuDeviceGetQueue(dev);

    // Offscreen 2560x1600 render target
    WGPUTextureDescriptor rtd = WGPU_TEXTURE_DESCRIPTOR_INIT;
    rtd.usage = WGPUTextureUsage_RenderAttachment;
    rtd.dimension = WGPUTextureDimension_2D;
    rtd.size = (WGPUExtent3D){ W_PX, H_PX, 1 };
    rtd.format = WGPUTextureFormat_BGRA8Unorm;
    rtd.mipLevelCount = 1; rtd.sampleCount = 1;
    WGPUTexture rt = wgpuDeviceCreateTexture(dev, &rtd);
    WGPUTextureView rtView = wgpuTextureCreateView(rt, NULL);

    // Upload texture for CPU & Cached backends
    WGPUTextureDescriptor utd = rtd;
    utd.usage = WGPUTextureUsage_TextureBinding | WGPUTextureUsage_CopyDst;
    WGPUTexture pageTex = wgpuDeviceCreateTexture(dev, &utd);
    WGPUTextureView pageView = wgpuTextureCreateView(pageTex, NULL);
    WGPUSampler smp = wgpuDeviceCreateSampler(dev, &(WGPUSamplerDescriptor){
        .magFilter = WGPUFilterMode_Linear, .minFilter = WGPUFilterMode_Linear, .maxAnisotropy = 1
    });

    // Blit pipeline
    WGPUShaderSourceWGSL bwgsl = { .chain = { .sType = WGPUSType_ShaderSourceWGSL }, .code = wstr(kBlitWGSL) };
    WGPUShaderModule bsm = wgpuDeviceCreateShaderModule(dev, &(WGPUShaderModuleDescriptor){ .nextInChain = &bwgsl.chain });
    WGPUBindGroupLayoutEntry bglE[2] = {
        { .binding = 0, .visibility = WGPUShaderStage_Fragment, .texture = { .sampleType = WGPUTextureSampleType_Float, .viewDimension = WGPUTextureViewDimension_2D } },
        { .binding = 1, .visibility = WGPUShaderStage_Fragment, .sampler = { .type = WGPUSamplerBindingType_Filtering } },
    };
    WGPUBindGroupLayout bbgl = wgpuDeviceCreateBindGroupLayout(dev, &(WGPUBindGroupLayoutDescriptor){ .entryCount = 2, .entries = bglE });
    WGPUPipelineLayout bpl = wgpuDeviceCreatePipelineLayout(dev, &(WGPUPipelineLayoutDescriptor){ .bindGroupLayoutCount = 1, .bindGroupLayouts = &bbgl });
    WGPUColorTargetState cts = { .format = WGPUTextureFormat_BGRA8Unorm, .writeMask = WGPUColorWriteMask_All };
    WGPURenderPipeline blitPipe = wgpuDeviceCreateRenderPipeline(dev, &(WGPURenderPipelineDescriptor){
        .layout = bpl,
        .vertex = { .module = bsm, .entryPoint = wstr("vs_main") },
        .primitive = { .topology = WGPUPrimitiveTopology_TriangleList },
        .multisample = { .count = 1, .mask = ~0u },
        .fragment = &(WGPUFragmentState){ .module = bsm, .entryPoint = wstr("fs_main"), .targetCount = 1, .targets = &cts },
    });
    WGPUBindGroupEntry bgE[2] = { { .binding = 0, .textureView = pageView }, { .binding = 1, .sampler = smp } };
    WGPUBindGroup blitBG = wgpuDeviceCreateBindGroup(dev, &(WGPUBindGroupDescriptor){ .layout = bbgl, .entryCount = 2, .entries = bgE });

    // Instanced SDF pipeline
    WGPUShaderSourceWGSL iwgsl = { .chain = { .sType = WGPUSType_ShaderSourceWGSL }, .code = wstr(kInstWGSL) };
    WGPUShaderModule ism = wgpuDeviceCreateShaderModule(dev, &(WGPUShaderModuleDescriptor){ .nextInChain = &iwgsl.chain });
    WGPUBindGroupLayoutEntry ibglE = { .binding = 0, .visibility = WGPUShaderStage_Vertex | WGPUShaderStage_Fragment, .buffer = { .type = WGPUBufferBindingType_ReadOnlyStorage } };
    WGPUBindGroupLayout ibgl = wgpuDeviceCreateBindGroupLayout(dev, &(WGPUBindGroupLayoutDescriptor){ .entryCount = 1, .entries = &ibglE });
    WGPUPipelineLayout ipl = wgpuDeviceCreatePipelineLayout(dev, &(WGPUPipelineLayoutDescriptor){ .bindGroupLayoutCount = 1, .bindGroupLayouts = &ibgl });
    WGPURenderPipeline instPipe = wgpuDeviceCreateRenderPipeline(dev, &(WGPURenderPipelineDescriptor){
        .layout = ipl,
        .vertex = { .module = ism, .entryPoint = wstr("vs_main") },
        .primitive = { .topology = WGPUPrimitiveTopology_TriangleList },
        .multisample = { .count = 1, .mask = ~0u },
        .fragment = &(WGPUFragmentState){ .module = ism, .entryPoint = wstr("fs_main"), .targetCount = 1, .targets = &cts },
    });

    uint32_t bpr = W_PX * 4u;
    size_t pxBytes = (size_t)bpr * H_PX;
    uint8_t *pixelBuf = calloc(pxBytes, 1);
    CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
    CGContextRef cg = CGBitmapContextCreate(pixelBuf, W_PX, H_PX, 8, bpr, cs, kCGBitmapByteOrder32Little | kCGImageAlphaPremultipliedFirst);

    WGPUBuffer staging = wgpuDeviceCreateBuffer(dev, &(WGPUBufferDescriptor){
        .usage = WGPUBufferUsage_CopySrc | WGPUBufferUsage_MapWrite, .size = pxBytes, .mappedAtCreation = false
    });
    // Use queueWriteTexture equivalent or persistent staging buffer: here we test wgpuQueueWriteBuffer + CopyBufferToTexture or WriteTexture
    wgpuBufferRelease(staging);

    uint32_t counts[3] = { 100, 1000, 10000 };
    for (int ci = 0; ci < 3; ci++) {
        uint32_t N = counts[ci];
        RectInst *rects = calloc(N, sizeof(RectInst));
        fill_rects(rects, N);

        // 1. CPU CoreGraphics + wgpuQueueWriteTexture + Blit
        double times[RUNS];
        for (int r = 0; r < WARMUP + RUNS; r++) {
            uint64_t t0 = now_ns();
            @autoreleasepool {
                CGContextSetRGBFillColor(cg, 0.96, 0.96, 0.96, 1.0);
                CGContextFillRect(cg, CGRectMake(0, 0, W_PX, H_PX));
                for (uint32_t i = 0; i < N; i++) {
                    CGRect rc = CGRectMake(rects[i].x, rects[i].y, rects[i].w, rects[i].h);
                    CGPathRef p = CGPathCreateWithRoundedRect(rc, 6.0, 6.0, NULL);
                    CGContextSetRGBFillColor(cg, 0.29, 0.49, 0.78, 1.0);
                    CGContextAddPath(cg, p); CGContextFillPath(cg);
                    CGContextSetRGBStrokeColor(cg, 0.17, 0.30, 0.49, 1.0);
                    CGContextSetLineWidth(cg, 2.0);
                    CGContextAddPath(cg, p); CGContextStrokePath(cg);
                    CGPathRelease(p);
                }
            }
            WGPUTexelCopyTextureInfo dst = { .texture = pageTex };
            WGPUTexelCopyBufferLayout lay = { .bytesPerRow = bpr, .rowsPerImage = H_PX };
            WGPUExtent3D ext = { W_PX, H_PX, 1 };
            wgpuQueueWriteTexture(queue, &dst, pixelBuf, pxBytes, &lay, &ext);
            WGPUCommandEncoder enc = wgpuDeviceCreateCommandEncoder(dev, NULL);
            WGPURenderPassColorAttachment att = WGPU_RENDER_PASS_COLOR_ATTACHMENT_INIT;
            att.view = rtView; att.loadOp = WGPULoadOp_Clear; att.storeOp = WGPUStoreOp_Store;
            WGPURenderPassDescriptor rp = WGPU_RENDER_PASS_DESCRIPTOR_INIT;
            rp.colorAttachmentCount = 1; rp.colorAttachments = &att;
            WGPURenderPassEncoder pass = wgpuCommandEncoderBeginRenderPass(enc, &rp);
            wgpuRenderPassEncoderSetPipeline(pass, blitPipe);
            wgpuRenderPassEncoderSetBindGroup(pass, 0, blitBG, 0, NULL);
            wgpuRenderPassEncoderDraw(pass, 3, 1, 0, 0);
            wgpuRenderPassEncoderEnd(pass); wgpuRenderPassEncoderRelease(pass);
            WGPUCommandBuffer cmd = wgpuCommandEncoderFinish(enc, NULL);
            wgpuQueueSubmit(queue, 1, &cmd);
            wgpuDevicePoll(dev, true, NULL);
            wgpuCommandBufferRelease(cmd); wgpuCommandEncoderRelease(enc);
            uint64_t t1 = now_ns();
            if (r >= WARMUP) times[r - WARMUP] = (double)(t1 - t0) / 1e6;
        }
        print_stats("cpu_cg_wgpu_upload", N, times, RUNS, phys_footprint_mb());

        // 2. Direct WGSL Instanced SDF Rects (zero CPU pixel buffer, zero texture upload)
        WGPUBuffer ibuf = wgpuDeviceCreateBuffer(dev, &(WGPUBufferDescriptor){
            .usage = WGPUBufferUsage_Storage | WGPUBufferUsage_CopyDst, .size = (uint64_t)N * sizeof(RectInst)
        });
        wgpuQueueWriteBuffer(queue, ibuf, 0, rects, (size_t)N * sizeof(RectInst));
        WGPUBindGroupEntry ibgE = { .binding = 0, .buffer = ibuf, .offset = 0, .size = (uint64_t)N * sizeof(RectInst) };
        WGPUBindGroup ibg = wgpuDeviceCreateBindGroup(dev, &(WGPUBindGroupDescriptor){ .layout = ibgl, .entryCount = 1, .entries = &ibgE });
        for (int r = 0; r < WARMUP + RUNS; r++) {
            uint64_t t0 = now_ns();
            WGPUCommandEncoder enc = wgpuDeviceCreateCommandEncoder(dev, NULL);
            WGPURenderPassColorAttachment att = WGPU_RENDER_PASS_COLOR_ATTACHMENT_INIT;
            att.view = rtView; att.loadOp = WGPULoadOp_Clear; att.storeOp = WGPUStoreOp_Store;
            att.clearValue = (WGPUColor){0.96,0.96,0.96,1.0};
            WGPURenderPassDescriptor rp = WGPU_RENDER_PASS_DESCRIPTOR_INIT;
            rp.colorAttachmentCount = 1; rp.colorAttachments = &att;
            WGPURenderPassEncoder pass = wgpuCommandEncoderBeginRenderPass(enc, &rp);
            wgpuRenderPassEncoderSetPipeline(pass, instPipe);
            wgpuRenderPassEncoderSetBindGroup(pass, 0, ibg, 0, NULL);
            wgpuRenderPassEncoderDraw(pass, 6, N, 0, 0);
            wgpuRenderPassEncoderEnd(pass); wgpuRenderPassEncoderRelease(pass);
            WGPUCommandBuffer cmd = wgpuCommandEncoderFinish(enc, NULL);
            wgpuQueueSubmit(queue, 1, &cmd);
            wgpuDevicePoll(dev, true, NULL);
            wgpuCommandBufferRelease(cmd); wgpuCommandEncoderRelease(enc);
            uint64_t t1 = now_ns();
            if (r >= WARMUP) times[r - WARMUP] = (double)(t1 - t0) / 1e6;
        }
        print_stats("direct_wgsl_instanced", N, times, RUNS, phys_footprint_mb());
        wgpuBindGroupRelease(ibg); wgpuBufferRelease(ibuf);

        // 3. Cached Texture Blit (simulates picture/tile cache hit: 0 CPU raster, 0 upload)
        for (int r = 0; r < WARMUP + RUNS; r++) {
            uint64_t t0 = now_ns();
            WGPUCommandEncoder enc = wgpuDeviceCreateCommandEncoder(dev, NULL);
            WGPURenderPassColorAttachment att = WGPU_RENDER_PASS_COLOR_ATTACHMENT_INIT;
            att.view = rtView; att.loadOp = WGPULoadOp_Clear; att.storeOp = WGPUStoreOp_Store;
            WGPURenderPassDescriptor rp = WGPU_RENDER_PASS_DESCRIPTOR_INIT;
            rp.colorAttachmentCount = 1; rp.colorAttachments = &att;
            WGPURenderPassEncoder pass = wgpuCommandEncoderBeginRenderPass(enc, &rp);
            wgpuRenderPassEncoderSetPipeline(pass, blitPipe);
            wgpuRenderPassEncoderSetBindGroup(pass, 0, blitBG, 0, NULL);
            wgpuRenderPassEncoderDraw(pass, 3, 1, 0, 0);
            wgpuRenderPassEncoderEnd(pass); wgpuRenderPassEncoderRelease(pass);
            WGPUCommandBuffer cmd = wgpuCommandEncoderFinish(enc, NULL);
            wgpuQueueSubmit(queue, 1, &cmd);
            wgpuDevicePoll(dev, true, NULL);
            wgpuCommandBufferRelease(cmd); wgpuCommandEncoderRelease(enc);
            uint64_t t1 = now_ns();
            if (r >= WARMUP) times[r - WARMUP] = (double)(t1 - t0) / 1e6;
        }
        print_stats("cached_texture_blit", N, times, RUNS, phys_footprint_mb());
        free(rects);
    }

    CGContextRelease(cg); CGColorSpaceRelease(cs); free(pixelBuf);
    return 0;
}
