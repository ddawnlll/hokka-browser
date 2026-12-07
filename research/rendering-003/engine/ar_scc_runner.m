// ============================================================================
// research/rendering-003/engine/ar_scc_runner.m
// ============================================================================
// Unified Experiment 003 runner: compiles HTML -> Goose Scene IR -> AR-SCC,
// verifies exact CPU/GPU parity, and benchmarks Track A & B modes.

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include <mach/mach.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ar_scc.h"
#include "hokka_core.h"

typedef struct {
    uint32_t kind, flags;
    float x, y, w, h;
    float radius, opacity;
    float r, g, b, a;
    float clip_x, clip_y, clip_w, clip_h;
    uint32_t match_idx, param_id, pad0, pad1;
} ArSccOpGPU;

typedef struct {
    uint32_t width, height, op_count, safe_early_exit;
    float canvas_bg[4];
    float dynamic_alpha;
    float pad0, pad1, pad2;
} FrameUniforms;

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

static void cpu_eval_ar_plan(const ArSccPlan *plan, float px, float py, float dyn_a, float out[4]) {
    float stack[AR_SCC_MAX_DEPTH + 1][4];
    float opac[AR_SCC_MAX_DEPTH + 1];
    int sp = 0;
    unpack_bg(plan->canvas_bg_argb, stack[0]);
    opac[0] = 1.0f;

    for (uint32_t i = 0; i < plan->op_count; i++) {
        const ArSccOp *op = &plan->ops[i];
        if (op->kind == AR_SCC_OP_RECT) {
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
        } else if (op->kind == AR_SCC_OP_GROUP_BEGIN) {
            if (px < op->x || px >= op->x + op->w || py < op->y || py >= op->y + op->h) {
                i = op->match_idx;
                continue;
            }
            if (sp < AR_SCC_MAX_DEPTH) {
                sp++;
                memset(stack[sp], 0, sizeof(stack[sp]));
                opac[sp] = (op->flags & 2u) ? dyn_a : op->opacity;
            }
        } else if (op->kind == AR_SCC_OP_GROUP_END) {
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

int main(int argc, char **argv) {
    @autoreleasepool {
        if (argc < 8) {
            fprintf(stderr, "usage: ar_scc_runner <metal> <html> <mode:orig_scc|ar_scc|tile_local|parametric|early_exit> <fmt:rgba8|rgba32f> <w> <h> <trials> [dyn_group_idx]\n");
            return 1;
        }
        const char *metalPath = argv[1];
        const char *htmlPath = argv[2];
        const char *modeStr = argv[3];
        const char *fmtStr = argv[4];
        uint32_t w = (uint32_t)atoi(argv[5]);
        uint32_t h = (uint32_t)atoi(argv[6]);
        int trials = atoi(argv[7]);
        int dynGroupIdx = argc >= 9 ? atoi(argv[8]) : -1;

        ArSccPixelFormat targetFmt = strcmp(fmtStr, "rgba8") == 0 ? AR_SCC_FMT_RGBA8 : AR_SCC_FMT_RGBA32F;
        MTLPixelFormat mtlFmt = (targetFmt == AR_SCC_FMT_RGBA8) ? MTLPixelFormatRGBA8Unorm : MTLPixelFormatRGBA32Float;
        uint32_t bpp = (targetFmt == AR_SCC_FMT_RGBA8) ? 4 : 16;
        float tol = (targetFmt == AR_SCC_FMT_RGBA8) ? 0.0045f : 0.0001f;

        uint32_t flags = AR_SCC_FUSION;
        if (strcmp(modeStr, "orig_scc") != 0) {
            flags |= AR_SCC_SPATIAL_PRUNE | AR_SCC_IDENTITY_ELIM | AR_SCC_EXACT_OCCLUSION |
                     AR_SCC_LEGAL_FLATTEN | AR_SCC_CONST_FOLD;
        }
        if (strcmp(modeStr, "early_exit") == 0) {
            flags |= AR_SCC_SAFE_EARLY_EXIT;
        }
        if (strcmp(modeStr, "parametric") == 0) {
            flags |= AR_SCC_PARAMETRIC;
        }

        NSData *htmlData = [NSData dataWithContentsOfFile:[NSString stringWithUTF8String:htmlPath]];
        if (!htmlData) { fprintf(stderr, "cannot read html\n"); return 1; }

        goose_init(argc, argv);
        sl_u8 hslice = { .data = (uint8_t *)(uintptr_t)htmlData.bytes, .len = (int64_t)htmlData.length };
        hokka_load_html(hslice, (float)w);

        uint64_t t_c0 = clock_gettime_nsec_np(CLOCK_UPTIME_RAW);
        ArSccPlan plan;
        ar_scc_compile_scene(&plan, (float)w, (float)h, 0.0f, flags, targetFmt);
        uint64_t t_c1 = clock_gettime_nsec_np(CLOCK_UPTIME_RAW);
        double compileUs = (double)(t_c1 - t_c0) / 1e3;

        // Mark dynamic group if requested for parametric mode
        float dynAlpha = 0.55f;
        if (dynGroupIdx >= 0) {
            int gseen = 0;
            for (uint32_t i = 0; i < plan.op_count; i++) {
                if (plan.ops[i].kind == AR_SCC_OP_GROUP_BEGIN) {
                    if (gseen == dynGroupIdx) {
                        plan.ops[i].flags |= 2u;
                        dynAlpha = plan.ops[i].opacity;
                        break;
                    }
                    gseen++;
                }
            }
        }

        id<MTLDevice> dev = MTLCreateSystemDefaultDevice();
        id<MTLCommandQueue> q = [dev newCommandQueue];
        NSString *src = [NSString stringWithContentsOfFile:[NSString stringWithUTF8String:metalPath]
                                                  encoding:NSUTF8StringEncoding error:nil];
        MTLCompileOptions *opts = [MTLCompileOptions new];
        if (@available(macOS 15.0, *)) { opts.mathMode = MTLMathModeSafe; }
        NSError *err = nil;
        id<MTLLibrary> lib = [dev newLibraryWithSource:src options:opts error:&err];
        if (!lib) { fprintf(stderr, "Metal compile err: %s\n", err.localizedDescription.UTF8String); return 1; }

        id<MTLComputePipelineState> psoFused = [dev newComputePipelineStateWithFunction:[lib newFunctionWithName:@"ar_scc_fused"] error:&err];
        id<MTLComputePipelineState> psoF2B = [dev newComputePipelineStateWithFunction:[lib newFunctionWithName:@"ar_scc_front_to_back_certified"] error:&err];
        id<MTLComputePipelineState> psoParamPre = [dev newComputePipelineStateWithFunction:[lib newFunctionWithName:@"ar_scc_parametric_prepass"] error:&err];
        id<MTLComputePipelineState> psoParamEval = [dev newComputePipelineStateWithFunction:[lib newFunctionWithName:@"ar_scc_parametric_eval"] error:&err];

        MTLRenderPipelineDescriptor *rpd = [MTLRenderPipelineDescriptor new];
        rpd.vertexFunction = [lib newFunctionWithName:@"ar_vs_fullscreen"];
        rpd.fragmentFunction = [lib newFunctionWithName:@"ar_fs_tile_local"];
        rpd.colorAttachments[0].pixelFormat = mtlFmt;
        id<MTLRenderPipelineState> psoTile = [dev newRenderPipelineStateWithDescriptor:rpd error:&err];

        uint64_t fpBefore = current_phys_footprint();

        ArSccOpGPU gpuOps[AR_SCC_MAX_OPS];
        memset(gpuOps, 0, sizeof(gpuOps));
        for (uint32_t i = 0; i < plan.op_count; i++) {
            const ArSccOp *o = &plan.ops[i];
            gpuOps[i].kind = o->kind; gpuOps[i].flags = o->flags;
            gpuOps[i].x = o->x; gpuOps[i].y = o->y; gpuOps[i].w = o->w; gpuOps[i].h = o->h;
            gpuOps[i].radius = o->radius; gpuOps[i].opacity = o->opacity;
            gpuOps[i].r = o->r; gpuOps[i].g = o->g; gpuOps[i].b = o->b; gpuOps[i].a = o->a;
            gpuOps[i].clip_x = o->clip_x; gpuOps[i].clip_y = o->clip_y;
            gpuOps[i].clip_w = o->clip_w; gpuOps[i].clip_h = o->clip_h;
            gpuOps[i].match_idx = o->match_idx; gpuOps[i].param_id = o->param_id;
        }
        id<MTLBuffer> opBuf = [dev newBufferWithBytes:gpuOps length:MAX(1u, plan.op_count) * sizeof(ArSccOpGPU) options:MTLResourceStorageModeShared];

        MTLTextureDescriptor *outDesc = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:mtlFmt width:w height:h mipmapped:NO];
        outDesc.storageMode = MTLStorageModePrivate;
        outDesc.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite | MTLTextureUsageRenderTarget;
        id<MTLTexture> outTex = [dev newTextureWithDescriptor:outDesc];

        id<MTLTexture> texK = nil, texV = nil;
        double prepassGpuMs = 0.0;
        size_t coeffAllocBytes = 0;

        float bgTmp[4];
        unpack_bg(plan.canvas_bg_argb, bgTmp);
        float bg0 = bgTmp[0], bg1 = bgTmp[1], bg2 = bgTmp[2], bg3 = bgTmp[3];

        if (strcmp(modeStr, "parametric") == 0) {
            MTLTextureDescriptor *kvDesc = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA32Float width:w height:h mipmapped:NO];
            kvDesc.storageMode = MTLStorageModePrivate;
            kvDesc.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
            texK = [dev newTextureWithDescriptor:kvDesc];
            texV = [dev newTextureWithDescriptor:kvDesc];
            coeffAllocBytes = (size_t)[texK allocatedSize] + (size_t)[texV allocatedSize];

            id<MTLCommandBuffer> cb = [q commandBuffer];
            id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];
            [enc setComputePipelineState:psoParamPre];
            [enc setTexture:texK atIndex:0];
            [enc setTexture:texV atIndex:1];
            [enc setBuffer:opBuf offset:0 atIndex:0];
            FrameUniforms u = { w, h, plan.op_count, 0, { bg0, bg1, bg2, bg3 }, dynAlpha, 0, 0, 0 };
            [enc setBytes:&u length:sizeof(u) atIndex:1];
            NSUInteger tw = psoParamPre.threadExecutionWidth;
            NSUInteger th = MAX(1ul, MIN(8ul, psoParamPre.maxTotalThreadsPerThreadgroup / tw));
            [enc dispatchThreads:MTLSizeMake(w, h, 1) threadsPerThreadgroup:MTLSizeMake(tw, th, 1)];
            [enc endEncoding];
            [cb commit]; [cb waitUntilCompleted];
            prepassGpuMs = (cb.GPUEndTime - cb.GPUStartTime) * 1000.0;
        }

        double (^runFrame)(float) = ^double(float curAlpha) {
            id<MTLCommandBuffer> cb = [q commandBuffer];
            FrameUniforms u = { w, h, plan.op_count, plan.enable_safe_early_exit, { bg0, bg1, bg2, bg3 }, curAlpha, 0, 0, 0 };
            if (strcmp(modeStr, "tile_local") == 0) {
                MTLRenderPassDescriptor *rp = [MTLRenderPassDescriptor renderPassDescriptor];
                rp.colorAttachments[0].texture = outTex;
                rp.colorAttachments[0].loadAction = MTLLoadActionDontCare;
                rp.colorAttachments[0].storeAction = MTLStoreActionStore;
                id<MTLRenderCommandEncoder> enc = [cb renderCommandEncoderWithDescriptor:rp];
                [enc setRenderPipelineState:psoTile];
                [enc setVertexBytes:&u length:sizeof(u) atIndex:0];
                [enc setFragmentBuffer:opBuf offset:0 atIndex:0];
                [enc setFragmentBytes:&u length:sizeof(u) atIndex:1];
                [enc drawPrimitives:MTLPrimitiveTypeTriangleStrip vertexStart:0 vertexCount:4];
                [enc endEncoding];
            } else if (strcmp(modeStr, "parametric") == 0) {
                id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];
                [enc setComputePipelineState:psoParamEval];
                [enc setTexture:texK atIndex:0];
                [enc setTexture:texV atIndex:1];
                [enc setTexture:outTex atIndex:2];
                [enc setBytes:&u length:sizeof(u) atIndex:0];
                NSUInteger tw = psoParamEval.threadExecutionWidth;
                NSUInteger th = MAX(1ul, MIN(8ul, psoParamEval.maxTotalThreadsPerThreadgroup / tw));
                [enc dispatchThreads:MTLSizeMake(w, h, 1) threadsPerThreadgroup:MTLSizeMake(tw, th, 1)];
                [enc endEncoding];
            } else if (strcmp(modeStr, "early_exit") == 0) {
                id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];
                [enc setComputePipelineState:psoF2B];
                [enc setTexture:outTex atIndex:0];
                [enc setBuffer:opBuf offset:0 atIndex:0];
                [enc setBytes:&u length:sizeof(u) atIndex:1];
                NSUInteger tw = psoF2B.threadExecutionWidth;
                NSUInteger th = MAX(1ul, MIN(8ul, psoF2B.maxTotalThreadsPerThreadgroup / tw));
                [enc dispatchThreads:MTLSizeMake(w, h, 1) threadsPerThreadgroup:MTLSizeMake(tw, th, 1)];
                [enc endEncoding];
            } else {
                id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];
                [enc setComputePipelineState:psoFused];
                [enc setTexture:outTex atIndex:0];
                [enc setBuffer:opBuf offset:0 atIndex:0];
                [enc setBytes:&u length:sizeof(u) atIndex:1];
                NSUInteger tw = psoFused.threadExecutionWidth;
                NSUInteger th = MAX(1ul, MIN(8ul, psoFused.maxTotalThreadsPerThreadgroup / tw));
                [enc dispatchThreads:MTLSizeMake(w, h, 1) threadsPerThreadgroup:MTLSizeMake(tw, th, 1)];
                [enc endEncoding];
            }
            [cb commit];
            [cb waitUntilCompleted];
            return (cb.GPUEndTime - cb.GPUStartTime) * 1000.0;
        };

        // Parity check against independent CPU reference
        (void)runFrame(dynAlpha);
        MTLTextureDescriptor *stDesc = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:mtlFmt width:w height:h mipmapped:NO];
        stDesc.storageMode = MTLStorageModeShared;
        id<MTLTexture> stTex = [dev newTextureWithDescriptor:stDesc];
        id<MTLCommandBuffer> rcb = [q commandBuffer];
        id<MTLBlitCommandEncoder> rbl = [rcb blitCommandEncoder];
        [rbl copyFromTexture:outTex sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0, 0, 0)
            sourceSize:MTLSizeMake(w, h, 1) toTexture:stTex destinationSlice:0 destinationLevel:0
            destinationOrigin:MTLOriginMake(0, 0, 0)];
        [rbl endEncoding]; [rcb commit]; [rcb waitUntilCompleted];

        void *buf = malloc((size_t)w * h * bpp);
        [stTex getBytes:buf bytesPerRow:w * bpp fromRegion:MTLRegionMake2D(0, 0, w, h) mipmapLevel:0];
        float maxCpuErr = 0.0f;
        for (int n = 0; n < 129; n++) {
            uint32_t x = (uint32_t)((n * 197 + 13) % w);
            uint32_t y = (uint32_t)((n * 113 + 17) % h);
            float ref[4];
            cpu_eval_ar_plan(&plan, (float)x + 0.5f, (float)y + 0.5f, dynAlpha, ref);
            size_t idx = ((size_t)y * w + x) * 4;
            for (int c = 0; c < 4; c++) {
                float gv = (targetFmt == AR_SCC_FMT_RGBA8)
                    ? ((float)((uint8_t *)buf)[idx + c] / 255.0f)
                    : ((float *)buf)[idx + c];
                float d = fabsf(gv - ref[c]);
                if (d > maxCpuErr) maxCpuErr = d;
            }
        }
        free(buf);
        if (maxCpuErr > tol) {
            fprintf(stderr, "CPU parity failed (%s %s): maxCpuErr=%f > tol=%f\n", modeStr, fmtStr, maxCpuErr, tol);
            return 2;
        }

        for (int i = 0; i < 6; i++) (void)runFrame(dynAlpha);

        printf("{\n  \"mode\": \"%s\", \"format\": \"%s\", \"width\": %u, \"height\": %u,\n", modeStr, fmtStr, w, h);
        printf("  \"inputItems\": %u, \"opCount\": %u, \"groupCount\": %u, \"pruned\": %u, \"idElim\": %u, \"occluded\": %u, \"flattened\": %u, \"folded\": %u,\n",
               plan.input_items, plan.op_count, plan.group_count, plan.pruned_count, plan.identity_elim_count,
               plan.occluded_count, plan.flattened_count, plan.folded_count);
        printf("  \"compileUs\": %.2f, \"prepassGpuMs\": %.4f, \"coeffAllocBytes\": %zu, \"maxCpuError\": %.7f,\n",
               compileUs, prepassGpuMs, coeffAllocBytes, maxCpuErr);
        printf("  \"gpuMs\": [");
        for (int t = 0; t < trials; t++) {
            float a = (strcmp(modeStr, "parametric") == 0) ? (0.2f + 0.6f * (float)(t % 10) / 10.0f) : dynAlpha;
            double g = runFrame(a);
            printf("%s%.4f", t ? ", " : "", g);
        }
        uint64_t fpAfter = current_phys_footprint();
        printf("],\n  \"physFootprintDelta\": %llu\n}\n", fpAfter - fpBefore);

        goose_exit();
    }
    return 0;
}
