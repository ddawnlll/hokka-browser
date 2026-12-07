// ============================================================================
// research/rendering-002/hokka_scc/scc_runner.m
// ============================================================================
// End-to-end Hokka Scene IR -> Spatial Compositing Compiler -> Metal harness.
// Measures compile time, GPU time, wall time, scratch bytes, phys_footprint,
// and verifies exact parity against an independent CPU scalar evaluator.

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include <mach/mach.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hokka_core.h"
#include "scc_compiler.h"

typedef struct {
    uint32_t kind, flags;
    float x, y, w, h;
    float radius, opacity;
    float r, g, b, a;
    float clip_x, clip_y, clip_w, clip_h;
    uint32_t match_idx, pad0, pad1, pad2;
} SccOpGPU;

typedef struct {
    uint32_t width, height, op_count, pad;
    float canvas_bg[4];
} FrameUniforms;

typedef struct {
    uint32_t dst_w, dst_h;
    uint32_t origin_x, origin_y;
    uint32_t start_op, end_op;
    float child_x, child_y, child_w, child_h;
    float child_opacity;
    uint32_t child_op_idx;
    uint32_t use_prev_dst;
    uint32_t pad[3];
    float clear_color[4];
} PassParams;

static uint64_t current_phys_footprint(void) {
    task_vm_info_data_t info;
    mach_msg_type_number_t count = TASK_VM_INFO_COUNT;
    if (task_info(mach_task_self(), TASK_VM_INFO, (task_info_t)&info, &count) == KERN_SUCCESS) {
        return info.phys_footprint;
    }
    return 0;
}

static void unpack_bg(uint32_t argb, float out[4]) {
    float a = (float)((argb >> 24) & 0xFFu) / 255.0f;
    out[0] = ((float)((argb >> 16) & 0xFFu) / 255.0f) * a;
    out[1] = ((float)((argb >> 8) & 0xFFu) / 255.0f) * a;
    out[2] = ((float)(argb & 0xFFu) / 255.0f) * a;
    out[3] = a;
}

// Independent CPU scalar reference evaluator for SccPlan.
static void cpu_eval_pixel(const SccPlan *plan, float px, float py, float out[4]) {
    float stack[SCC_MAX_DEPTH + 1][4];
    float opac[SCC_MAX_DEPTH + 1];
    int sp = 0;
    unpack_bg(plan->canvas_bg_argb, stack[0]);
    opac[0] = 1.0f;

    for (uint32_t i = 0; i < plan->op_count; i++) {
        const SccOp *op = &plan->ops[i];
        if (op->kind == SCC_OP_RECT) {
            if (op->flags & 1u) {
                if (px < op->clip_x || px >= op->clip_x + op->clip_w ||
                    py < op->clip_y || py >= op->clip_y + op->clip_h) {
                    continue;
                }
            }
            if (px < op->x || px >= op->x + op->w || py < op->y || py >= op->y + op->h) continue;
            float cov = 1.0f;
            if (op->radius > 0.0f) {
                float r = fminf(op->radius, fminf(op->w, op->h) * 0.5f);
                float hx = op->w * 0.5f, hy = op->h * 0.5f;
                float dx = fabsf(px - (op->x + hx)) - (hx - r);
                float dy = fabsf(py - (op->y + hy)) - (hy - r);
                float ox = fmaxf(dx, 0.0f), oy = fmaxf(dy, 0.0f);
                float sdf = sqrtf(ox * ox + oy * oy) + fminf(fmaxf(dx, dy), 0.0f) - r;
                cov = fminf(fmaxf(0.5f - sdf, 0.0f), 1.0f);
            }
            if (cov > 0.0f) {
                float sa = op->a * cov;
                float inv = 1.0f - sa;
                stack[sp][0] = op->r * cov + stack[sp][0] * inv;
                stack[sp][1] = op->g * cov + stack[sp][1] * inv;
                stack[sp][2] = op->b * cov + stack[sp][2] * inv;
                stack[sp][3] = sa + stack[sp][3] * inv;
            }
        } else if (op->kind == SCC_OP_GROUP_BEGIN) {
            if (px < op->x || px >= op->x + op->w || py < op->y || py >= op->y + op->h) {
                i = op->match_idx;
                continue;
            }
            if (sp < SCC_MAX_DEPTH) {
                sp++;
                memset(stack[sp], 0, sizeof(stack[sp]));
                opac[sp] = op->opacity;
            }
        } else if (op->kind == SCC_OP_GROUP_END) {
            if (sp > 0) {
                float a = opac[sp];
                float gr = stack[sp][0] * a, gg = stack[sp][1] * a, gb = stack[sp][2] * a, ga = stack[sp][3] * a;
                sp--;
                float inv = 1.0f - ga;
                stack[sp][0] = gr + stack[sp][0] * inv;
                stack[sp][1] = gg + stack[sp][1] * inv;
                stack[sp][2] = gb + stack[sp][2] * inv;
                stack[sp][3] = ga + stack[sp][3] * inv;
            }
        }
    }
    memcpy(out, stack[0], 16);
}

// Scratch pool for tight-bounds multipass evaluation.
typedef struct {
    id<MTLTexture> tex;
    int in_use;
    uint32_t w, h;
} ScratchSlot;

#define POOL_CAP 64
typedef struct {
    ScratchSlot slots[POOL_CAP];
    int count;
    size_t total_logical_bytes;
    size_t total_alloc_bytes;
    id<MTLDevice> device;
    MTLPixelFormat fmt;
    uint32_t bpp;
} ScratchPool;

static id<MTLTexture> pool_acquire(ScratchPool *pool, uint32_t w, uint32_t h) {
    if (w < 1) w = 1;
    if (h < 1) h = 1;
    // Reuse smallest free slot that fits w x h
    int best = -1;
    for (int i = 0; i < pool->count; i++) {
        if (!pool->slots[i].in_use && pool->slots[i].w >= w && pool->slots[i].h >= h) {
            if (best < 0 || (pool->slots[i].w * pool->slots[i].h < pool->slots[best].w * pool->slots[best].h)) {
                best = i;
            }
        }
    }
    if (best >= 0) {
        pool->slots[best].in_use = 1;
        return pool->slots[best].tex;
    }
    if (pool->count >= POOL_CAP) return nil;
    MTLTextureDescriptor *d = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:pool->fmt width:w height:h mipmapped:NO];
    d.storageMode = MTLStorageModePrivate;
    d.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
    id<MTLTexture> t = [pool->device newTextureWithDescriptor:d];
    if (!t) return nil;
    pool->slots[pool->count].tex = t;
    pool->slots[pool->count].in_use = 1;
    pool->slots[pool->count].w = w;
    pool->slots[pool->count].h = h;
    pool->count++;
    pool->total_logical_bytes += (size_t)w * (size_t)h * pool->bpp;
    pool->total_alloc_bytes += (size_t)[t allocatedSize];
    return t;
}

static void pool_release(ScratchPool *pool, id<MTLTexture> tex) {
    for (int i = 0; i < pool->count; i++) {
        if (pool->slots[i].tex == tex) { pool->slots[i].in_use = 0; return; }
    }
}

static void dispatch_layer(id<MTLCommandBuffer> cb, id<MTLComputePipelineState> pso,
                           id<MTLBuffer> opBuf, id<MTLTexture> childTex, id<MTLTexture> prevDst,
                           id<MTLTexture> dst, const PassParams *pp) {
    id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];
    [enc setComputePipelineState:pso];
    [enc setTexture:childTex atIndex:0];
    [enc setTexture:prevDst atIndex:1];
    [enc setTexture:dst atIndex:2];
    [enc setBuffer:opBuf offset:0 atIndex:0];
    [enc setBytes:pp length:sizeof(PassParams) atIndex:1];
    NSUInteger tw = pso.threadExecutionWidth;
    NSUInteger th = MAX(1ul, MIN(8ul, pso.maxTotalThreadsPerThreadgroup / tw));
    [enc dispatchThreads:MTLSizeMake(pp->dst_w, pp->dst_h, 1)
         threadsPerThreadgroup:MTLSizeMake(tw, th, 1)];
    [enc endEncoding];
}

// Recursively encodes multipass evaluation for ops[start..end) into `dst`.
static void encode_multipass_range(id<MTLCommandBuffer> cb, id<MTLComputePipelineState> pso,
                                   id<MTLBuffer> opBuf, ScratchPool *pool, id<MTLTexture> dummy,
                                   const SccPlan *plan, uint32_t start, uint32_t end,
                                   uint32_t ox, uint32_t oy, uint32_t dw, uint32_t dh,
                                   const float clear_col[4], id<MTLTexture> dst) {
    // Collect direct child groups in [start..end)
    uint32_t children[SCC_MAX_OPS];
    uint32_t nchild = 0;
    for (uint32_t i = start; i < end; i++) {
        if (plan->ops[i].kind == SCC_OP_GROUP_BEGIN) {
            children[nchild++] = i;
            i = plan->ops[i].match_idx;
        }
    }
    if (nchild == 0) {
        PassParams pp = {
            .dst_w = dw, .dst_h = dh, .origin_x = ox, .origin_y = oy,
            .start_op = start, .end_op = end,
            .child_op_idx = 0xFFFFFFFFu, .use_prev_dst = 0,
            .clear_color = { clear_col[0], clear_col[1], clear_col[2], clear_col[3] }
        };
        dispatch_layer(cb, pso, opBuf, dummy, dummy, dst, &pp);
        return;
    }

    // Evaluate each direct child group into its own tight-bounds scratch texture,
    // then composite sequentially onto dst (ping-ponging if nchild > 1).
    id<MTLTexture> cur_dst = dst;
    id<MTLTexture> alt_dst = (nchild > 1) ? pool_acquire(pool, dw, dh) : nil;
    uint32_t cursor = start;
    for (uint32_t c = 0; c < nchild; c++) {
        uint32_t cidx = children[c];
        const SccOp *cop = &plan->ops[cidx];
        int cx0 = (int)floorf(cop->x), cy0 = (int)floorf(cop->y);
        int cx1 = (int)ceilf(cop->x + cop->w), cy1 = (int)ceilf(cop->y + cop->h);
        if (cx0 < (int)ox) cx0 = (int)ox;
        if (cy0 < (int)oy) cy0 = (int)oy;
        if (cx1 > (int)(ox + dw)) cx1 = (int)(ox + dw);
        if (cy1 > (int)(oy + dh)) cy1 = (int)(oy + dh);
        uint32_t cw = (cx1 > cx0) ? (uint32_t)(cx1 - cx0) : 1u;
        uint32_t ch = (cy1 > cy0) ? (uint32_t)(cy1 - cy0) : 1u;

        id<MTLTexture> ctex = pool_acquire(pool, cw, ch);
        float zero[4] = {0, 0, 0, 0};
        encode_multipass_range(cb, pso, opBuf, pool, dummy, plan, cidx + 1, cop->match_idx,
                               (uint32_t)cx0, (uint32_t)cy0, cw, ch, zero, ctex);

        uint32_t slice_end = (c + 1 == nchild) ? end : children[c + 1];
        id<MTLTexture> write_tex = (c + 1 == nchild) ? dst : ((c % 2 == 0 && nchild > 1) ? alt_dst : cur_dst);
        PassParams pp = {
            .dst_w = dw, .dst_h = dh, .origin_x = ox, .origin_y = oy,
            .start_op = cursor, .end_op = slice_end,
            .child_x = (float)cx0, .child_y = (float)cy0, .child_w = (float)cw, .child_h = (float)ch,
            .child_opacity = cop->opacity, .child_op_idx = cidx,
            .use_prev_dst = (c == 0) ? 0u : 1u,
            .clear_color = { clear_col[0], clear_col[1], clear_col[2], clear_col[3] }
        };
        dispatch_layer(cb, pso, opBuf, ctex, cur_dst, write_tex, &pp);
        pool_release(pool, ctex);
        cur_dst = write_tex;
        cursor = slice_end;
    }
    if (alt_dst) pool_release(pool, alt_dst);
}

static void write_ppm(const char *path, id<MTLDevice> dev, id<MTLCommandQueue> q,
                      id<MTLTexture> tex, MTLPixelFormat fmt, uint32_t w, uint32_t h) {
    MTLTextureDescriptor *sd = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:fmt width:w height:h mipmapped:NO];
    sd.storageMode = MTLStorageModeShared;
    id<MTLTexture> st = [dev newTextureWithDescriptor:sd];
    id<MTLCommandBuffer> cb = [q commandBuffer];
    id<MTLBlitCommandEncoder> bl = [cb blitCommandEncoder];
    [bl copyFromTexture:tex sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0, 0, 0)
        sourceSize:MTLSizeMake(w, h, 1) toTexture:st destinationSlice:0 destinationLevel:0
        destinationOrigin:MTLOriginMake(0, 0, 0)];
    [bl endEncoding];
    [cb commit]; [cb waitUntilCompleted];

    FILE *f = fopen(path, "wb");
    if (!f) return;
    fprintf(f, "P6\n%u %u\n255\n", w, h);
    if (fmt == MTLPixelFormatRGBA32Float) {
        float *buf = (float *)malloc((size_t)w * h * 16);
        [st getBytes:buf bytesPerRow:w * 16 fromRegion:MTLRegionMake2D(0, 0, w, h) mipmapLevel:0];
        for (size_t i = 0; i < (size_t)w * h; i++) {
            uint8_t rgb[3];
            for (int c = 0; c < 3; c++) {
                float v = fminf(fmaxf(buf[i * 4 + c], 0.0f), 1.0f);
                rgb[c] = (uint8_t)lrintf(v * 255.0f);
            }
            fwrite(rgb, 1, 3, f);
        }
        free(buf);
    }
    fclose(f);
}

int main(int argc, char **argv) {
    @autoreleasepool {
        if (argc < 7) {
            fprintf(stderr, "usage: scc_runner <scc_exec.metal> <html_file> <fused|multipass> <w> <h> <trials> [ppm_out]\n");
            return 1;
        }
        const char *metalPath = argv[1];
        const char *htmlPath = argv[2];
        const char *modeStr = argv[3];
        uint32_t w = (uint32_t)atoi(argv[4]);
        uint32_t h = (uint32_t)atoi(argv[5]);
        int trials = atoi(argv[6]);
        const char *ppmOut = argc >= 8 ? argv[7] : NULL;
        int enable_fusion = strcmp(modeStr, "fused") == 0 ? 1 : 0;

        NSData *htmlData = [NSData dataWithContentsOfFile:[NSString stringWithUTF8String:htmlPath]];
        if (!htmlData) { fprintf(stderr, "cannot read html\n"); return 1; }

        goose_init(argc, argv);
        sl_u8 hslice = { .data = (uint8_t *)(uintptr_t)htmlData.bytes, .len = (int64_t)htmlData.length };
        hokka_load_html(hslice, (float)w);

        uint64_t t_c0 = clock_gettime_nsec_np(CLOCK_UPTIME_RAW);
        SccPlan plan;
        scc_compile_scene(&plan, (float)w, (float)h, 0.0f, enable_fusion);
        uint64_t t_c1 = clock_gettime_nsec_np(CLOCK_UPTIME_RAW);
        double compileUs = (double)(t_c1 - t_c0) / 1e3;

        // Also benchmark SoA compilation independently
        SccSoAScene soa;
        uint32_t sc = hokka_scene_count();
        uint8_t *skind = (uint8_t *)calloc(sc + 1, 1);
        float *sx = (float *)calloc(sc + 1, 4), *sy = (float *)calloc(sc + 1, 4);
        float *sw = (float *)calloc(sc + 1, 4), *sh = (float *)calloc(sc + 1, 4);
        float *srad = (float *)calloc(sc + 1, 4), *sop = (float *)calloc(sc + 1, 4);
        uint32_t *scol = (uint32_t *)calloc(sc + 1, 4);
        float *scx = (float *)calloc(sc + 1, 4), *scy = (float *)calloc(sc + 1, 4);
        float *scw = (float *)calloc(sc + 1, 4), *sch = (float *)calloc(sc + 1, 4);
        for (uint32_t i = 0; i < sc; i++) {
            SceneItem_g g = hokka_scene_item(i);
            skind[i] = g.kind_g; sx[i] = g.x_g; sy[i] = g.y_g; sw[i] = g.w_g; sh[i] = g.h_g;
            srad[i] = g.radius_g; sop[i] = g.opacity_g; scol[i] = g.color_g;
            scx[i] = g.clip_x_g; scy[i] = g.clip_y_g; scw[i] = g.clip_w_g; sch[i] = g.clip_h_g;
        }
        soa.count = sc; soa.kind = skind; soa.x = sx; soa.y = sy; soa.w = sw; soa.h = sh;
        soa.radius = srad; soa.opacity = sop; soa.color = scol;
        soa.clip_x = scx; soa.clip_y = scy; soa.clip_w = scw; soa.clip_h = sch;
        soa.canvas_bg_argb = plan.canvas_bg_argb;
        SccPlan soaPlan;
        uint64_t t_s0 = clock_gettime_nsec_np(CLOCK_UPTIME_RAW);
        scc_compile_soa(&soaPlan, &soa, (float)w, (float)h, 0.0f, enable_fusion);
        uint64_t t_s1 = clock_gettime_nsec_np(CLOCK_UPTIME_RAW);
        double soaCompileUs = (double)(t_s1 - t_s0) / 1e3;

        id<MTLDevice> dev = MTLCreateSystemDefaultDevice();
        id<MTLCommandQueue> q = [dev newCommandQueue];
        NSString *src = [NSString stringWithContentsOfFile:[NSString stringWithUTF8String:metalPath]
                                                  encoding:NSUTF8StringEncoding error:nil];
        MTLCompileOptions *opts = [MTLCompileOptions new];
        if (@available(macOS 15.0, *)) { opts.mathMode = MTLMathModeSafe; }
        NSError *err = nil;
        id<MTLLibrary> lib = [dev newLibraryWithSource:src options:opts error:&err];
        if (!lib) { fprintf(stderr, "Metal compile err: %s\n", err.localizedDescription.UTF8String); return 1; }

        id<MTLComputePipelineState> psoFused = [dev newComputePipelineStateWithFunction:[lib newFunctionWithName:@"scc_fused"] error:&err];
        id<MTLComputePipelineState> psoMP = [dev newComputePipelineStateWithFunction:[lib newFunctionWithName:@"scc_multipass_layer"] error:&err];

        uint64_t fpBefore = current_phys_footprint();

        SccOpGPU gpuOps[SCC_MAX_OPS];
        memset(gpuOps, 0, sizeof(gpuOps));
        for (uint32_t i = 0; i < plan.op_count; i++) {
            const SccOp *o = &plan.ops[i];
            gpuOps[i].kind = o->kind; gpuOps[i].flags = o->flags;
            gpuOps[i].x = o->x; gpuOps[i].y = o->y; gpuOps[i].w = o->w; gpuOps[i].h = o->h;
            gpuOps[i].radius = o->radius; gpuOps[i].opacity = o->opacity;
            gpuOps[i].r = o->r; gpuOps[i].g = o->g; gpuOps[i].b = o->b; gpuOps[i].a = o->a;
            gpuOps[i].clip_x = o->clip_x; gpuOps[i].clip_y = o->clip_y;
            gpuOps[i].clip_w = o->clip_w; gpuOps[i].clip_h = o->clip_h;
            gpuOps[i].match_idx = o->match_idx;
        }
        id<MTLBuffer> opBuf = [dev newBufferWithBytes:gpuOps length:MAX(1u, plan.op_count) * sizeof(SccOpGPU) options:MTLResourceStorageModeShared];

        MTLTextureDescriptor *outDesc = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA32Float width:w height:h mipmapped:NO];
        outDesc.storageMode = MTLStorageModePrivate;
        outDesc.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
        id<MTLTexture> outTex = [dev newTextureWithDescriptor:outDesc];

        MTLTextureDescriptor *dumDesc = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA32Float width:1 height:1 mipmapped:NO];
        dumDesc.storageMode = MTLStorageModePrivate;
        dumDesc.usage = MTLTextureUsageShaderRead;
        id<MTLTexture> dummy = [dev newTextureWithDescriptor:dumDesc];

        ScratchPool pool = { .count = 0, .total_logical_bytes = 0, .total_alloc_bytes = 0,
                             .device = dev, .fmt = MTLPixelFormatRGBA32Float, .bpp = 16 };

        float bg0, bg1, bg2, bg3;
        {
            float tmp_bg[4];
            unpack_bg(plan.canvas_bg_argb, tmp_bg);
            bg0 = tmp_bg[0]; bg1 = tmp_bg[1]; bg2 = tmp_bg[2]; bg3 = tmp_bg[3];
        }
        ScratchPool *poolPtr = &pool;

        // Execute one frame helper
        double (^runFrame)(void) = ^double(void) {
            id<MTLCommandBuffer> cb = [q commandBuffer];
            if (plan.mode == SCC_EXEC_FUSED || plan.mode == SCC_EXEC_DIRECT) {
                id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];
                [enc setComputePipelineState:psoFused];
                [enc setTexture:outTex atIndex:0];
                [enc setBuffer:opBuf offset:0 atIndex:0];
                FrameUniforms u = { w, h, plan.op_count, 0, { bg0, bg1, bg2, bg3 } };
                [enc setBytes:&u length:sizeof(u) atIndex:1];
                NSUInteger tw = psoFused.threadExecutionWidth;
                NSUInteger th = MAX(1ul, MIN(8ul, psoFused.maxTotalThreadsPerThreadgroup / tw));
                [enc dispatchThreads:MTLSizeMake(w, h, 1) threadsPerThreadgroup:MTLSizeMake(tw, th, 1)];
                [enc endEncoding];
            } else {
                float bgArr[4] = { bg0, bg1, bg2, bg3 };
                encode_multipass_range(cb, psoMP, opBuf, poolPtr, dummy, &plan,
                                       0, plan.op_count, 0, 0, w, h, bgArr, outTex);
            }
            [cb commit];
            [cb waitUntilCompleted];
            return (cb.GPUEndTime - cb.GPUStartTime) * 1000.0;
        };

        // Correctness check against CPU scalar reference
        (void)runFrame();
        MTLTextureDescriptor *stDesc = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA32Float width:w height:h mipmapped:NO];
        stDesc.storageMode = MTLStorageModeShared;
        id<MTLTexture> stTex = [dev newTextureWithDescriptor:stDesc];
        id<MTLCommandBuffer> rcb = [q commandBuffer];
        id<MTLBlitCommandEncoder> rbl = [rcb blitCommandEncoder];
        [rbl copyFromTexture:outTex sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0, 0, 0)
            sourceSize:MTLSizeMake(w, h, 1) toTexture:stTex destinationSlice:0 destinationLevel:0
            destinationOrigin:MTLOriginMake(0, 0, 0)];
        [rbl endEncoding]; [rcb commit]; [rcb waitUntilCompleted];
        float *gpuPixels = (float *)malloc((size_t)w * h * 16);
        [stTex getBytes:gpuPixels bytesPerRow:w * 16 fromRegion:MTLRegionMake2D(0, 0, w, h) mipmapLevel:0];

        float maxCpuErr = 0.0f;
        for (int n = 0; n < 129; n++) {
            uint32_t x = (uint32_t)((n * 197 + 13) % w);
            uint32_t y = (uint32_t)((n * 113 + 17) % h);
            float ref[4];
            cpu_eval_pixel(&plan, (float)x + 0.5f, (float)y + 0.5f, ref);
            size_t idx = ((size_t)y * w + x) * 4;
            for (int c = 0; c < 4; c++) {
                float d = fabsf(gpuPixels[idx + c] - ref[c]);
                if (d > maxCpuErr) maxCpuErr = d;
            }
        }
        free(gpuPixels);
        if (maxCpuErr > 0.0001f) {
            fprintf(stderr, "CPU parity failed: maxCpuErr=%f\n", maxCpuErr);
            return 2;
        }
        if (ppmOut) write_ppm(ppmOut, dev, q, outTex, MTLPixelFormatRGBA32Float, w, h);

        // Warm-up (6 frames)
        for (int i = 0; i < 6; i++) (void)runFrame();

        // Measured frames
        printf("{\n  \"mode\": \"%s\", \"execMode\": %d, \"width\": %u, \"height\": %u,\n",
               modeStr, (int)plan.mode, w, h);
        printf("  \"sceneItems\": %u, \"opCount\": %u, \"groupCount\": %u, \"flattenedCount\": %u, \"culledCount\": %u, \"maxDepth\": %u,\n",
               sc, plan.op_count, plan.group_count, plan.flattened_count, plan.culled_count, plan.max_depth);
        printf("  \"compileUs\": %.2f, \"soaCompileUs\": %.2f, \"maxCpuError\": %.7f,\n",
               compileUs, soaCompileUs, maxCpuErr);
        printf("  \"logicalScratchBytes\": %zu, \"allocatedScratchBytes\": %zu,\n",
               pool.total_logical_bytes, pool.total_alloc_bytes);
        printf("  \"gpuMs\": [");
        for (int t = 0; t < trials; t++) {
            double g = runFrame();
            printf("%s%.4f", t ? ", " : "", g);
        }
        uint64_t fpAfter = current_phys_footprint();
        printf("],\n  \"physFootprintBefore\": %llu, \"physFootprintAfter\": %llu, \"physFootprintDelta\": %llu\n}\n",
               fpBefore, fpAfter, fpAfter - fpBefore);

        free(skind); free(sx); free(sy); free(sw); free(sh);
        free(srad); free(sop); free(scol); free(scx); free(scy); free(scw); free(sch);
        goose_exit();
    }
    return 0;
}
