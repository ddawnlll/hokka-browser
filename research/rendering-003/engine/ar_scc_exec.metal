#include <metal_stdlib>
using namespace metal;

#define AR_SCC_OP_RECT        1u
#define AR_SCC_OP_GROUP_BEGIN 2u
#define AR_SCC_OP_GROUP_END   3u
#define AR_SCC_MAX_DEPTH      64u

struct ArSccOpGPU {
    uint kind, flags;
    float x, y, w, h;
    float radius, opacity;
    float r, g, b, a;
    float clip_x, clip_y, clip_w, clip_h;
    uint match_idx, param_id, pad0, pad1;
};

struct FrameUniforms {
    uint width, height, op_count, safe_early_exit;
    float4 canvas_bg;
    float dynamic_alpha;
    float pad0, pad1, pad2;
};

inline float4 over(float4 s, float4 d) {
    return s + d * (1.0f - s.a);
}

inline float eval_rect_cov(float2 p, ArSccOpGPU op) {
    if ((op.flags & 1u) != 0u) {
        if (p.x < op.clip_x || p.x >= op.clip_x + op.clip_w ||
            p.y < op.clip_y || p.y >= op.clip_y + op.clip_h) {
            return 0.0f;
        }
    }
    if (p.x < op.x || p.x >= op.x + op.w || p.y < op.y || p.y >= op.y + op.h) {
        return 0.0f;
    }
    if (op.radius <= 0.0f) return 1.0f;
    float r = min(op.radius, min(op.w, op.h) * 0.5f);
    float2 half_size = float2(op.w, op.h) * 0.5f;
    float2 center = float2(op.x, op.y) + half_size;
    float2 d = abs(p - center) - (half_size - float2(r));
    float sdf = length(max(d, float2(0.0f))) + min(max(d.x, d.y), 0.0f) - r;
    return clamp(0.5f - sdf, 0.0f, 1.0f);
}

inline uint4 quantize_unorm8(float4 c) {
    float4 clamped = clamp(c, 0.0f, 1.0f);
    return uint4(rint(clamped * 255.0f));
}

// 1. AR-SCC Fused Compute Kernel (back-to-front paint order, group stack + tight bounds skip)
kernel void ar_scc_fused(texture2d<float, access::write> dst [[texture(0)]],
                         constant ArSccOpGPU *ops [[buffer(0)]],
                         constant FrameUniforms &u [[buffer(1)]],
                         uint2 gid [[thread_position_in_grid]]) {
    if (gid.x >= u.width || gid.y >= u.height) return;
    float2 p = float2(float(gid.x) + 0.5f, float(gid.y) + 0.5f);

    float4 stack[AR_SCC_MAX_DEPTH + 1u];
    float opac[AR_SCC_MAX_DEPTH + 1u];
    uint sp = 0u;
    stack[0] = u.canvas_bg;
    opac[0] = 1.0f;

    for (uint i = 0u; i < u.op_count; ++i) {
        ArSccOpGPU op = ops[i];
        if (op.kind == AR_SCC_OP_RECT) {
            float cov = eval_rect_cov(p, op);
            if (cov > 0.0f) {
                float4 c = float4(op.r, op.g, op.b, op.a) * cov;
                stack[sp] = over(c, stack[sp]);
            }
        } else if (op.kind == AR_SCC_OP_GROUP_BEGIN) {
            if (p.x < op.x || p.x >= op.x + op.w || p.y < op.y || p.y >= op.y + op.h) {
                i = op.match_idx;
                continue;
            }
            if (sp < AR_SCC_MAX_DEPTH) {
                sp++;
                stack[sp] = float4(0.0f);
                opac[sp] = (op.flags & 2u) ? u.dynamic_alpha : op.opacity;
            }
        } else if (op.kind == AR_SCC_OP_GROUP_END) {
            if (sp > 0u) {
                float4 grp = stack[sp] * opac[sp];
                sp--;
                stack[sp] = over(grp, stack[sp]);
            }
        }
    }
    dst.write(stack[0], gid);
}

// 2. R7 Certified Interval Early-Exit Front-to-Back Kernel (for flat/flattened stacks)
// Evaluates ops in reverse (front-to-back) and exits only when Q(c) == Q(c + T).
kernel void ar_scc_front_to_back_certified(texture2d<float, access::write> dst [[texture(0)]],
                                           constant ArSccOpGPU *ops [[buffer(0)]],
                                           constant FrameUniforms &u [[buffer(1)]],
                                           uint2 gid [[thread_position_in_grid]]) {
    if (gid.x >= u.width || gid.y >= u.height) return;
    float2 p = float2(float(gid.x) + 0.5f, float(gid.y) + 0.5f);

    float4 acc = float4(0.0f);
    float tau = 1.0f;
    bool exited = false;

    for (int i = int(u.op_count) - 1; i >= 0; --i) {
        ArSccOpGPU op = ops[i];
        if (op.kind == AR_SCC_OP_RECT) {
            float cov = eval_rect_cov(p, op);
            if (cov > 0.0f) {
                float4 c = float4(op.r, op.g, op.b, op.a) * cov;
                acc += tau * c;
                tau *= (1.0f - c.a);
                if (u.safe_early_exit != 0u) {
                    uint4 q_lo = quantize_unorm8(acc);
                    uint4 q_hi = quantize_unorm8(acc + float4(tau));
                    if (all(q_lo == q_hi)) {
                        exited = true;
                        break;
                    }
                }
            }
        }
    }
    if (!exited) {
        acc += tau * u.canvas_bg;
    }
    dst.write(acc, gid);
}

// 3. R8 Parametric K + a*V Prepass and Frame Evaluation
// Prepass evaluates static above, group, below transfers to produce K and V.
kernel void ar_scc_parametric_prepass(texture2d<float, access::write> texK [[texture(0)]],
                                      texture2d<float, access::write> texV [[texture(1)]],
                                      constant ArSccOpGPU *ops [[buffer(0)]],
                                      constant FrameUniforms &u [[buffer(1)]],
                                      uint2 gid [[thread_position_in_grid]]) {
    if (gid.x >= u.width || gid.y >= u.height) return;
    float2 p = float2(float(gid.x) + 0.5f, float(gid.y) + 0.5f);

    // Evaluate with alpha=0 -> K, and alpha=1 -> K + V, so V = F(1) - F(0).
    float4 results[2];
    for (uint pass = 0u; pass < 2u; ++pass) {
        float test_a = float(pass);
        float4 stack[AR_SCC_MAX_DEPTH + 1u];
        float opac[AR_SCC_MAX_DEPTH + 1u];
        uint sp = 0u;
        stack[0] = u.canvas_bg;
        opac[0] = 1.0f;
        for (uint i = 0u; i < u.op_count; ++i) {
            ArSccOpGPU op = ops[i];
            if (op.kind == AR_SCC_OP_RECT) {
                float cov = eval_rect_cov(p, op);
                if (cov > 0.0f) {
                    stack[sp] = over(float4(op.r, op.g, op.b, op.a) * cov, stack[sp]);
                }
            } else if (op.kind == AR_SCC_OP_GROUP_BEGIN) {
                if (p.x < op.x || p.x >= op.x + op.w || p.y < op.y || p.y >= op.y + op.h) {
                    i = op.match_idx;
                    continue;
                }
                if (sp < AR_SCC_MAX_DEPTH) {
                    sp++;
                    stack[sp] = float4(0.0f);
                    opac[sp] = (op.flags & 2u) ? test_a : op.opacity;
                }
            } else if (op.kind == AR_SCC_OP_GROUP_END) {
                if (sp > 0u) {
                    float4 grp = stack[sp] * opac[sp];
                    sp--;
                    stack[sp] = over(grp, stack[sp]);
                }
            }
        }
        results[pass] = stack[0];
    }
    texK.write(results[0], gid);
    texV.write(results[1] - results[0], gid);
}

kernel void ar_scc_parametric_eval(texture2d<float, access::read> texK [[texture(0)]],
                                   texture2d<float, access::read> texV [[texture(1)]],
                                   texture2d<float, access::write> dst [[texture(2)]],
                                   constant FrameUniforms &u [[buffer(0)]],
                                   uint2 gid [[thread_position_in_grid]]) {
    if (gid.x >= u.width || gid.y >= u.height) return;
    float4 k = texK.read(gid);
    float4 v = texV.read(gid);
    dst.write(k + u.dynamic_alpha * v, gid);
}

// 4. TBDR Tile-Local Fragment Pass
struct QuadOut {
    float4 pos [[position]];
    float2 px;
};

vertex QuadOut ar_vs_fullscreen(uint vid [[vertex_id]], constant FrameUniforms &u [[buffer(0)]]) {
    float2 corners[4] = { float2(0, 0), float2(1, 0), float2(0, 1), float2(1, 1) };
    float2 c = corners[vid];
    QuadOut out;
    out.pos = float4(c.x * 2.0f - 1.0f, 1.0f - c.y * 2.0f, 0.0f, 1.0f);
    out.px = c * float2(float(u.width), float(u.height));
    return out;
}

fragment float4 ar_fs_tile_local(QuadOut in [[stage_in]],
                                 constant ArSccOpGPU *ops [[buffer(0)]],
                                 constant FrameUniforms &u [[buffer(1)]]) {
    float2 p = in.px;
    float4 stack[AR_SCC_MAX_DEPTH + 1u];
    float opac[AR_SCC_MAX_DEPTH + 1u];
    uint sp = 0u;
    stack[0] = u.canvas_bg;
    opac[0] = 1.0f;

    for (uint i = 0u; i < u.op_count; ++i) {
        ArSccOpGPU op = ops[i];
        if (op.kind == AR_SCC_OP_RECT) {
            float cov = eval_rect_cov(p, op);
            if (cov > 0.0f) {
                stack[sp] = over(float4(op.r, op.g, op.b, op.a) * cov, stack[sp]);
            }
        } else if (op.kind == AR_SCC_OP_GROUP_BEGIN) {
            if (p.x < op.x || p.x >= op.x + op.w || p.y < op.y || p.y >= op.y + op.h) {
                i = op.match_idx;
                continue;
            }
            if (sp < AR_SCC_MAX_DEPTH) {
                sp++;
                stack[sp] = float4(0.0f);
                opac[sp] = (op.flags & 2u) ? u.dynamic_alpha : op.opacity;
            }
        } else if (op.kind == AR_SCC_OP_GROUP_END) {
            if (sp > 0u) {
                float4 grp = stack[sp] * opac[sp];
                sp--;
                stack[sp] = over(grp, stack[sp]);
            }
        }
    }
    return stack[0];
}
