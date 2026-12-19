// ============================================================================
// src/operating_systems/win32/gpu_canvas_ring.cpp — Double-buffered seqlock ring & wgpu readback
// ============================================================================
//
// WHY
//   Implements Step D: helper-side offscreen wgpu canvas rendering + readback
//   into a double-buffered CreateFileMapping ring with seqlock tearing guard,
//   plus deterministic integer premultiplied BGRA8 blending on the parent CPU
//   framebuffer (zero GPU driver DLLs in parent) [M:HOKKA_BACKEND] [M:I1].
//
// WHAT
//   - Seqlock ring writer and tear-free reader/compositor.
//   - Integer premultiplied BGRA8 source-over blend formula.
//   - Deterministic clear + 3 scissor rectangles test pattern (exact 8-bit).
//   - Helper-side wgpu DX12 offscreen render + CopyTextureToBuffer readback
//     using MemoryUsage hints (#264).
//
// WHERE
//   helper (--gpu-process) ──writes──▶ ring mapping ──reads──▶ parent CPU fb
//
// INVARIANTS
//   - Parent translation units only call ring/blend functions (no wgpu calls).
//   - Integer blend matches reference byte-for-byte on all platforms.
//
// MONOGRAPH   [M:HOKKA_BACKEND] [M:I1] [M:Y8]
// ============================================================================

#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif

#include "gpu_canvas_ring.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#ifndef HOKKA_CANVAS_RING_CPU_ONLY
#include "webgpu/webgpu.h"
#include "webgpu/wgpu.h"
#endif

// Deterministic clear + 3 scissor rectangles (premultiplied BGRA8 bytes).
static constexpr uint8_t kClearColor[4] = { 0x40, 0x20, 0x10, 0xFF }; // dark navy
static constexpr uint8_t kRect1Color[4] = { 0x88, 0xAA, 0x22, 0xFF }; // opaque teal
static constexpr uint8_t kRect2Color[4] = { 0x00, 0x00, 0x80, 0x80 }; // 50% red (premult)
static constexpr uint8_t kRect3Color[4] = { 0xFF, 0xFF, 0xFF, 0xFF }; // opaque white

size_t hokka_canvas_ring_bytes(uint32_t width_px, uint32_t height_px) {
    size_t slot = static_cast<size_t>(width_px) * static_cast<size_t>(height_px) * 4u;
    size_t hdr = (sizeof(HokkaCanvasRingHeader) + 63u) & ~size_t(63u);
    return hdr + slot * 2u;
}

uint8_t *hokka_canvas_ring_slot_ptr(void *mapping, uint32_t slot_index) {
    if (!mapping) return nullptr;
    auto *hdr = static_cast<HokkaCanvasRingHeader *>(mapping);
    size_t hdr_aligned = (sizeof(HokkaCanvasRingHeader) + 63u) & ~size_t(63u);
    return static_cast<uint8_t *>(mapping) + hdr_aligned +
           static_cast<size_t>(slot_index & 1u) * static_cast<size_t>(hdr->slot_bytes);
}

uint32_t hokka_canvas_ring_write(void *mapping, const uint8_t *src_bgra,
                                 uint32_t src_stride, uint32_t width_px, uint32_t height_px,
                                 uint32_t dirty_x, uint32_t dirty_y,
                                 uint32_t dirty_w, uint32_t dirty_h) {
    if (!mapping || !src_bgra) return 0;
    auto *hdr = static_cast<HokkaCanvasRingHeader *>(mapping);
    uint32_t row_bytes = width_px * 4u;
    uint32_t slot_bytes = row_bytes * height_px;
    uint32_t next_slot = (hdr->slot_index + 1u) & 1u;

    // 1. Mark sequence odd before modifying header or pixels.
    InterlockedIncrement(&hdr->seq);
    MemoryBarrier();

    hdr->width_px = width_px;
    hdr->height_px = height_px;
    hdr->stride_bytes = row_bytes;
    hdr->slot_bytes = slot_bytes;
    hdr->slot_index = next_slot;
    hdr->frame_id += 1u;
    hdr->dirty_x = dirty_x;
    hdr->dirty_y = dirty_y;
    hdr->dirty_w = dirty_w ? dirty_w : width_px;
    hdr->dirty_h = dirty_h ? dirty_h : height_px;

    uint8_t *dst = hokka_canvas_ring_slot_ptr(mapping, next_slot);
    for (uint32_t row = 0; row < height_px; row++) {
        std::memcpy(dst + static_cast<size_t>(row) * row_bytes,
                    src_bgra + static_cast<size_t>(row) * src_stride,
                    row_bytes);
    }

    // 2. Publish completed frame by advancing sequence to even.
    MemoryBarrier();
    uint32_t frame_id = hdr->frame_id;
    InterlockedIncrement(&hdr->seq);
    return frame_id;
}

// Blends one premultiplied BGRA8 pixel over `dst` using exact integer math:
//   inv_a = 255 - src_a
//   out_c = min(255, src_c + (dst_c * inv_a + 127) / 255)
static inline void blend_pixel_bgra(uint8_t *dst, const uint8_t *src) {
    uint32_t sa = src[3];
    if (sa == 0) return;
    if (sa == 255) {
        dst[0] = src[0];
        dst[1] = src[1];
        dst[2] = src[2];
        dst[3] = 255;
        return;
    }
    uint32_t inv_a = 255u - sa;
    uint32_t b = src[0] + (static_cast<uint32_t>(dst[0]) * inv_a + 127u) / 255u;
    uint32_t g = src[1] + (static_cast<uint32_t>(dst[1]) * inv_a + 127u) / 255u;
    uint32_t r = src[2] + (static_cast<uint32_t>(dst[2]) * inv_a + 127u) / 255u;
    uint32_t a = sa     + (static_cast<uint32_t>(dst[3]) * inv_a + 127u) / 255u;
    dst[0] = static_cast<uint8_t>(b > 255u ? 255u : b);
    dst[1] = static_cast<uint8_t>(g > 255u ? 255u : g);
    dst[2] = static_cast<uint8_t>(r > 255u ? 255u : r);
    dst[3] = static_cast<uint8_t>(a > 255u ? 255u : a);
}

void hokka_canvas_blend_bgra_rect(uint8_t *dst_fb, uint32_t dst_w, uint32_t dst_h,
                                  uint32_t dst_stride, int32_t dst_x, int32_t dst_y,
                                  const uint8_t *src_bgra, uint32_t src_w, uint32_t src_h,
                                  uint32_t src_stride,
                                  uint32_t dirty_x, uint32_t dirty_y,
                                  uint32_t dirty_w, uint32_t dirty_h) {
    if (!dst_fb || !src_bgra || src_w == 0 || src_h == 0) return;
    if (dirty_x >= src_w || dirty_y >= src_h) return;
    uint32_t sx0 = dirty_x;
    uint32_t sy0 = dirty_y;
    uint32_t sx1 = (std::min)(src_w, dirty_x + (dirty_w ? dirty_w : src_w));
    uint32_t sy1 = (std::min)(src_h, dirty_y + (dirty_h ? dirty_h : src_h));

    for (uint32_t sy = sy0; sy < sy1; sy++) {
        int32_t dy = dst_y + static_cast<int32_t>(sy);
        if (dy < 0 || dy >= static_cast<int32_t>(dst_h)) continue;
        uint8_t *drow = dst_fb + static_cast<size_t>(dy) * dst_stride;
        const uint8_t *srow = src_bgra + static_cast<size_t>(sy) * src_stride;
        for (uint32_t sx = sx0; sx < sx1; sx++) {
            int32_t dx = dst_x + static_cast<int32_t>(sx);
            if (dx < 0 || dx >= static_cast<int32_t>(dst_w)) continue;
            blend_pixel_bgra(drow + static_cast<size_t>(dx) * 4u,
                             srow + static_cast<size_t>(sx) * 4u);
        }
    }
}

int hokka_canvas_ring_composite(void *mapping, LONG *io_last_seq,
                                uint8_t *dst_fb, uint32_t dst_w, uint32_t dst_h,
                                uint32_t dst_stride, int32_t dst_x, int32_t dst_y) {
    if (!mapping || !io_last_seq || !dst_fb) return 0;
    auto *hdr = static_cast<HokkaCanvasRingHeader *>(mapping);
    for (int attempt = 0; attempt < 3; attempt++) {
        LONG seq1 = InterlockedCompareExchange(&hdr->seq, 0, 0);
        if ((seq1 & 1) != 0 || seq1 == *io_last_seq) return 0;
        MemoryBarrier();

        uint32_t w = hdr->width_px;
        uint32_t h = hdr->height_px;
        uint32_t stride = hdr->stride_bytes;
        uint32_t slot = hdr->slot_index;
        uint32_t dx = hdr->dirty_x, dy = hdr->dirty_y, dw = hdr->dirty_w, dh = hdr->dirty_h;
        const uint8_t *src = hokka_canvas_ring_slot_ptr(mapping, slot);
        hokka_canvas_blend_bgra_rect(dst_fb, dst_w, dst_h, dst_stride, dst_x, dst_y,
                                     src, w, h, stride, dx, dy, dw, dh);

        MemoryBarrier();
        LONG seq2 = InterlockedCompareExchange(&hdr->seq, 0, 0);
        if (seq1 == seq2) {
            *io_last_seq = seq2;
            return 1;
        }
    }
    return 0;
}

void hokka_canvas_expected_pattern(uint8_t *out_bgra, uint32_t width_px, uint32_t height_px) {
    if (!out_bgra) return;
    auto fill_rect = [&](uint32_t rx, uint32_t ry, uint32_t rw, uint32_t rh, const uint8_t c[4]) {
        uint32_t x1 = (std::min)(width_px, rx + rw);
        uint32_t y1 = (std::min)(height_px, ry + rh);
        for (uint32_t y = ry; y < y1; y++) {
            uint8_t *row = out_bgra + static_cast<size_t>(y) * width_px * 4u;
            for (uint32_t x = rx; x < x1; x++) {
                std::memcpy(row + static_cast<size_t>(x) * 4u, c, 4);
            }
        }
    };
    fill_rect(0, 0, width_px, height_px, kClearColor);
    fill_rect(0, 0, width_px / 2u, height_px / 2u, kRect1Color);
    // Scissor rect 2 draws premultiplied 50% red via standard hardware source-over
    // onto the existing texture content (exact match for integer blend).
    uint32_t rx = width_px / 4u, ry = height_px / 4u, rw = width_px / 2u, rh = height_px / 2u;
    uint32_t x1 = (std::min)(width_px, rx + rw);
    uint32_t y1 = (std::min)(height_px, ry + rh);
    for (uint32_t y = ry; y < y1; y++) {
        uint8_t *row = out_bgra + static_cast<size_t>(y) * width_px * 4u;
        for (uint32_t x = rx; x < x1; x++) {
            blend_pixel_bgra(row + static_cast<size_t>(x) * 4u, kRect2Color);
        }
    }
    fill_rect(width_px / 2u, height_px / 2u, width_px / 4u, height_px / 4u, kRect3Color);
}

#ifndef HOKKA_CANVAS_RING_CPU_ONLY
namespace {

double qpc_now_ms(void) {
    LARGE_INTEGER f = {}, c = {};
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&c);
    return static_cast<double>(c.QuadPart) * 1000.0 / static_cast<double>(f.QuadPart);
}

WGPUStringView make_sv(const char *s) {
    WGPUStringView sv = { s, s ? std::strlen(s) : 0 };
    return sv;
}

struct AdapterResult { volatile int done; WGPUAdapter adapter; };
struct DeviceResult  { volatile int done; WGPUDevice device; };
struct MapResult     { volatile int done; WGPUMapAsyncStatus status; };

void on_adapter(WGPURequestAdapterStatus st, WGPUAdapter ad, WGPUStringView, void *u1, void *) {
    auto *r = static_cast<AdapterResult *>(u1);
    if (st == WGPURequestAdapterStatus_Success) r->adapter = ad;
    r->done = 1;
}

void on_device(WGPURequestDeviceStatus st, WGPUDevice dv, WGPUStringView, void *u1, void *) {
    auto *r = static_cast<DeviceResult *>(u1);
    if (st == WGPURequestDeviceStatus_Success) r->device = dv;
    r->done = 1;
}

void on_map(WGPUMapAsyncStatus st, WGPUStringView, void *u1, void *) {
    auto *r = static_cast<MapResult *>(u1);
    r->status = st;
    r->done = 1;
}

void spin_until(WGPUInstance inst, WGPUDevice dev, volatile int *flag) {
    double deadline = qpc_now_ms() + 10000.0;
    while (!*flag && qpc_now_ms() < deadline) {
        if (dev) wgpuDevicePoll(dev, false, nullptr);
        if (inst) wgpuInstanceProcessEvents(inst);
        Sleep(0);
    }
}

static const char kSolidShaderWgsl[] =
    "@group(0) @binding(0) var<uniform> color: vec4<f32>;\n"
    "@vertex fn vs_main(@builtin(vertex_index) idx: u32) -> @builtin(position) vec4<f32> {\n"
    "  var p = array<vec2<f32>, 3>(vec2(-1.0, -1.0), vec2(3.0, -1.0), vec2(-1.0, 3.0));\n"
    "  return vec4<f32>(p[idx], 0.0, 1.0);\n"
    "}\n"
    "@fragment fn fs_main() -> @location(0) vec4<f32> {\n"
    "  return color;\n"
    "}\n";

}  // namespace

int hokka_gpu_canvas_run_readback_pattern(uint32_t width_px, uint32_t height_px,
                                          int high_power, void *ring_mapping,
                                          uint32_t iterations,
                                          double *out_open_ms,
                                          double *out_readback_ms_median,
                                          char *out_adapter, size_t adapter_cap,
                                          char *out_err, size_t err_cap) {
    if (out_adapter && adapter_cap) out_adapter[0] = '\0';
    if (out_err && err_cap) out_err[0] = '\0';
    if (!ring_mapping || width_px == 0 || height_px == 0 || iterations == 0) return 1;

    double t_start = qpc_now_ms();
    WGPUInstanceExtras ix = {};
    ix.chain.sType = static_cast<WGPUSType>(WGPUSType_InstanceExtras);
    ix.backends = WGPUInstanceBackend_DX12;
    WGPUInstanceDescriptor idesc = WGPU_INSTANCE_DESCRIPTOR_INIT;
    idesc.nextInChain = &ix.chain;
    WGPUInstance inst = wgpuCreateInstance(&idesc);
    if (!inst) { if (out_err) std::snprintf(out_err, err_cap, "no instance"); return 1; }

    AdapterResult ar = {};
    WGPURequestAdapterOptions aopts = WGPU_REQUEST_ADAPTER_OPTIONS_INIT;
    aopts.powerPreference = high_power ? WGPUPowerPreference_HighPerformance : WGPUPowerPreference_LowPower;
    WGPURequestAdapterCallbackInfo acb = WGPU_REQUEST_ADAPTER_CALLBACK_INFO_INIT;
    acb.mode = WGPUCallbackMode_AllowProcessEvents;
    acb.callback = on_adapter;
    acb.userdata1 = &ar;
    wgpuInstanceRequestAdapter(inst, &aopts, acb);
    spin_until(inst, nullptr, &ar.done);
    if (!ar.adapter) { wgpuInstanceRelease(inst); if (out_err) std::snprintf(out_err, err_cap, "no adapter"); return 1; }

    if (out_adapter && adapter_cap) {
        WGPUAdapterInfo info = WGPU_ADAPTER_INFO_INIT;
        if (wgpuAdapterGetInfo(ar.adapter, &info) == WGPUStatus_Success) {
            size_t len = info.device.data ? (info.device.length == WGPU_STRLEN ? std::strlen(info.device.data) : info.device.length) : 0;
            if (len >= adapter_cap) len = adapter_cap - 1;
            if (len) std::memcpy(out_adapter, info.device.data, len);
            out_adapter[len] = '\0';
            wgpuAdapterInfoFreeMembers(info);
        }
    }

    WGPUDeviceExtras dex = {};
    dex.chain.sType = static_cast<WGPUSType>(WGPUSType_DeviceExtras);
    dex.memoryHints = WGPUMemoryHints_MemoryUsage;
    WGPUDeviceDescriptor ddesc = WGPU_DEVICE_DESCRIPTOR_INIT;
    ddesc.nextInChain = &dex.chain;
    DeviceResult dr = {};
    WGPURequestDeviceCallbackInfo dcb = WGPU_REQUEST_DEVICE_CALLBACK_INFO_INIT;
    dcb.mode = WGPUCallbackMode_AllowProcessEvents;
    dcb.callback = on_device;
    dcb.userdata1 = &dr;
    wgpuAdapterRequestDevice(ar.adapter, &ddesc, dcb);
    spin_until(inst, nullptr, &dr.done);
    if (!dr.device) {
        wgpuAdapterRelease(ar.adapter);
        wgpuInstanceRelease(inst);
        if (out_err) std::snprintf(out_err, err_cap, "no device");
        return 1;
    }
    WGPUQueue queue = wgpuDeviceGetQueue(dr.device);

    WGPUTextureDescriptor td = WGPU_TEXTURE_DESCRIPTOR_INIT;
    td.usage = WGPUTextureUsage_RenderAttachment | WGPUTextureUsage_CopySrc;
    td.dimension = WGPUTextureDimension_2D;
    td.size = { width_px, height_px, 1 };
    td.format = WGPUTextureFormat_BGRA8Unorm;
    td.mipLevelCount = 1;
    td.sampleCount = 1;
    WGPUTexture tex = wgpuDeviceCreateTexture(dr.device, &td);
    WGPUTextureView view = wgpuTextureCreateView(tex, nullptr);

    uint32_t aligned_stride = ((width_px * 4u) + 255u) & ~255u;
    size_t readback_bytes = static_cast<size_t>(aligned_stride) * static_cast<size_t>(height_px);
    WGPUBufferDescriptor rbd = WGPU_BUFFER_DESCRIPTOR_INIT;
    rbd.usage = WGPUBufferUsage_CopyDst | WGPUBufferUsage_MapRead;
    rbd.size = readback_bytes;
    WGPUBuffer readback_buf = wgpuDeviceCreateBuffer(dr.device, &rbd);

    WGPUShaderSourceWGSL wgsl = WGPU_SHADER_SOURCE_WGSL_INIT;
    wgsl.code = make_sv(kSolidShaderWgsl);
    WGPUShaderModuleDescriptor shader_module_desc = WGPU_SHADER_MODULE_DESCRIPTOR_INIT;
    shader_module_desc.nextInChain = &wgsl.chain;
    WGPUShaderModule shader = wgpuDeviceCreateShaderModule(dr.device, &shader_module_desc);

    // 3 uniform buffers for the 3 scissor draws (opaque teal, 50% red, opaque white).
    const uint8_t *rect_colors[3] = { kRect1Color, kRect2Color, kRect3Color };
    WGPUBuffer uniform_buffers[3] = {};
    WGPUBindGroupLayoutEntry layout_entry = WGPU_BIND_GROUP_LAYOUT_ENTRY_INIT;
    layout_entry.binding = 0;
    layout_entry.visibility = WGPUShaderStage_Fragment;
    layout_entry.buffer.type = WGPUBufferBindingType_Uniform;
    WGPUBindGroupLayoutDescriptor bind_group_layout_desc = WGPU_BIND_GROUP_LAYOUT_DESCRIPTOR_INIT;
    bind_group_layout_desc.entryCount = 1;
    bind_group_layout_desc.entries = &layout_entry;
    WGPUBindGroupLayout bind_group_layout = wgpuDeviceCreateBindGroupLayout(dr.device, &bind_group_layout_desc);

    WGPUPipelineLayoutDescriptor pipeline_layout_desc = WGPU_PIPELINE_LAYOUT_DESCRIPTOR_INIT;
    pipeline_layout_desc.bindGroupLayoutCount = 1;
    pipeline_layout_desc.bindGroupLayouts = &bind_group_layout;
    WGPUPipelineLayout pipeline_layout = wgpuDeviceCreatePipelineLayout(dr.device, &pipeline_layout_desc);

    WGPUBlendState blend = {};
    blend.color.operation = WGPUBlendOperation_Add;
    blend.color.srcFactor = WGPUBlendFactor_One;
    blend.color.dstFactor = WGPUBlendFactor_OneMinusSrcAlpha;
    blend.alpha.operation = WGPUBlendOperation_Add;
    blend.alpha.srcFactor = WGPUBlendFactor_One;
    blend.alpha.dstFactor = WGPUBlendFactor_OneMinusSrcAlpha;

    WGPUColorTargetState color_target = WGPU_COLOR_TARGET_STATE_INIT;
    color_target.format = WGPUTextureFormat_BGRA8Unorm;
    color_target.blend = &blend;
    color_target.writeMask = WGPUColorWriteMask_All;

    WGPUFragmentState fragment_state = WGPU_FRAGMENT_STATE_INIT;
    fragment_state.module = shader;
    fragment_state.entryPoint = make_sv("fs_main");
    fragment_state.targetCount = 1;
    fragment_state.targets = &color_target;

    WGPURenderPipelineDescriptor render_pipeline_desc = WGPU_RENDER_PIPELINE_DESCRIPTOR_INIT;
    render_pipeline_desc.layout = pipeline_layout;
    render_pipeline_desc.vertex.module = shader;
    render_pipeline_desc.vertex.entryPoint = make_sv("vs_main");
    render_pipeline_desc.primitive.topology = WGPUPrimitiveTopology_TriangleList;
    render_pipeline_desc.multisample.count = 1;
    render_pipeline_desc.multisample.mask = 0xFFFFFFFFu;
    render_pipeline_desc.fragment = &fragment_state;
    WGPURenderPipeline pipeline = wgpuDeviceCreateRenderPipeline(dr.device, &render_pipeline_desc);

    WGPUBindGroup bind_groups[3] = {};
    for (int index = 0; index < 3; index++) {
        float rgba[4] = {
            static_cast<float>(rect_colors[index][2]) / 255.0f,
            static_cast<float>(rect_colors[index][1]) / 255.0f,
            static_cast<float>(rect_colors[index][0]) / 255.0f,
            static_cast<float>(rect_colors[index][3]) / 255.0f,
        };
        WGPUBufferDescriptor uniform_buf_desc = WGPU_BUFFER_DESCRIPTOR_INIT;
        uniform_buf_desc.usage = WGPUBufferUsage_Uniform | WGPUBufferUsage_CopyDst;
        uniform_buf_desc.size = 16;
        uniform_buffers[index] = wgpuDeviceCreateBuffer(dr.device, &uniform_buf_desc);
        wgpuQueueWriteBuffer(queue, uniform_buffers[index], 0, rgba, sizeof(rgba));

        WGPUBindGroupEntry bind_group_entry = WGPU_BIND_GROUP_ENTRY_INIT;
        bind_group_entry.binding = 0;
        bind_group_entry.buffer = uniform_buffers[index];
        bind_group_entry.size = 16;
        WGPUBindGroupDescriptor bind_group_desc = WGPU_BIND_GROUP_DESCRIPTOR_INIT;
        bind_group_desc.layout = bind_group_layout;
        bind_group_desc.entryCount = 1;
        bind_group_desc.entries = &bind_group_entry;
        bind_groups[index] = wgpuDeviceCreateBindGroup(dr.device, &bind_group_desc);
    }

    if (out_open_ms) *out_open_ms = qpc_now_ms() - t_start;

    std::vector<double> readback_times;
    readback_times.reserve(iterations);

    const uint32_t rects[3][4] = {
        { 0u, 0u, width_px / 2u, height_px / 2u },
        { width_px / 4u, height_px / 4u, width_px / 2u, height_px / 2u },
        { width_px / 2u, height_px / 2u, width_px / 4u, height_px / 4u },
    };

    for (uint32_t it = 0; it < iterations; it++) {
        double tf0 = qpc_now_ms();
        WGPUCommandEncoder enc = wgpuDeviceCreateCommandEncoder(dr.device, nullptr);
        WGPURenderPassColorAttachment ca = WGPU_RENDER_PASS_COLOR_ATTACHMENT_INIT;
        ca.view = view;
        ca.loadOp = WGPULoadOp_Clear;
        ca.storeOp = WGPUStoreOp_Store;
        ca.clearValue = {
            static_cast<double>(kClearColor[2]) / 255.0,
            static_cast<double>(kClearColor[1]) / 255.0,
            static_cast<double>(kClearColor[0]) / 255.0,
            static_cast<double>(kClearColor[3]) / 255.0,
        };
        WGPURenderPassDescriptor rp = WGPU_RENDER_PASS_DESCRIPTOR_INIT;
        rp.colorAttachmentCount = 1;
        rp.colorAttachments = &ca;
        WGPURenderPassEncoder pass = wgpuCommandEncoderBeginRenderPass(enc, &rp);
        wgpuRenderPassEncoderSetPipeline(pass, pipeline);
        for (int rect_idx = 0; rect_idx < 3; rect_idx++) {
            wgpuRenderPassEncoderSetScissorRect(pass, rects[rect_idx][0], rects[rect_idx][1],
                                                rects[rect_idx][2], rects[rect_idx][3]);
            wgpuRenderPassEncoderSetBindGroup(pass, 0, bind_groups[rect_idx], 0, nullptr);
            wgpuRenderPassEncoderDraw(pass, 3, 1, 0, 0);
        }
        wgpuRenderPassEncoderEnd(pass);
        wgpuRenderPassEncoderRelease(pass);

        WGPUTexelCopyTextureInfo src_tex = { tex, 0, { 0, 0, 0 }, WGPUTextureAspect_All };
        WGPUTexelCopyBufferInfo dst_buf = {
            { 0, aligned_stride, height_px }, readback_buf
        };
        WGPUExtent3D copy_sz = { width_px, height_px, 1 };
        wgpuCommandEncoderCopyTextureToBuffer(enc, &src_tex, &dst_buf, &copy_sz);
        WGPUCommandBuffer cb = wgpuCommandEncoderFinish(enc, nullptr);
        wgpuQueueSubmit(queue, 1, &cb);
        wgpuCommandBufferRelease(cb);
        wgpuCommandEncoderRelease(enc);

        MapResult mr = {};
        WGPUBufferMapCallbackInfo mcb = WGPU_BUFFER_MAP_CALLBACK_INFO_INIT;
        mcb.mode = WGPUCallbackMode_AllowProcessEvents;
        mcb.callback = on_map;
        mcb.userdata1 = &mr;
        wgpuBufferMapAsync(readback_buf, WGPUMapMode_Read, 0, readback_bytes, mcb);
        spin_until(inst, dr.device, &mr.done);
        if (mr.status == WGPUMapAsyncStatus_Success) {
            const uint8_t *mapped = static_cast<const uint8_t *>(
                wgpuBufferGetConstMappedRange(readback_buf, 0, readback_bytes));
            if (mapped) {
                hokka_canvas_ring_write(ring_mapping, mapped, aligned_stride,
                                        width_px, height_px, 0, 0, width_px, height_px);
            }
            wgpuBufferUnmap(readback_buf);
        }
        readback_times.push_back(qpc_now_ms() - tf0);
    }

    if (out_readback_ms_median && !readback_times.empty()) {
        std::sort(readback_times.begin(), readback_times.end());
        size_t mid = readback_times.size() / 2;
        *out_readback_ms_median = readback_times[mid];
    }

    for (int index = 0; index < 3; index++) {
        if (bind_groups[index]) wgpuBindGroupRelease(bind_groups[index]);
        if (uniform_buffers[index]) wgpuBufferRelease(uniform_buffers[index]);
    }
    wgpuRenderPipelineRelease(pipeline);
    wgpuPipelineLayoutRelease(pipeline_layout);
    wgpuBindGroupLayoutRelease(bind_group_layout);
    wgpuShaderModuleRelease(shader);
    wgpuBufferRelease(readback_buf);
    wgpuTextureViewRelease(view);
    wgpuTextureRelease(tex);
    wgpuQueueRelease(queue);
    wgpuDeviceRelease(dr.device);
    wgpuAdapterRelease(ar.adapter);
    wgpuInstanceRelease(inst);
    return 0;
}
#endif
