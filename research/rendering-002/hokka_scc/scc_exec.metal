#include <metal_stdlib>
using namespace metal;

#define SCC_OP_RECT        1u
#define SCC_OP_GROUP_BEGIN 2u
#define SCC_OP_GROUP_END   3u
#define SCC_MAX_DEPTH      32u

struct SccOpGPU {
    uint kind;
    uint flags;
    float x, y, w, h;
    float radius;
    float opacity;
    float r, g, b, a;
    float clip_x, clip_y, clip_w, clip_h;
    uint match_idx;
    uint pad0, pad1, pad2;
};

struct FrameUniforms {
    uint width;
    uint height;
    uint op_count;
    uint pad;
    float4 canvas_bg;
};

inline float4 over(float4 s, float4 d) {
    return s + d * (1.0f - s.a);
}

inline float eval_rect_cov(float2 p, SccOpGPU op) {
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

kernel void scc_fused(texture2d<float, access::write> dst [[texture(0)]],
                      constant SccOpGPU *ops [[buffer(0)]],
                      constant FrameUniforms &u [[buffer(1)]],
                      uint2 gid [[thread_position_in_grid]]) {
    if (gid.x >= u.width || gid.y >= u.height) return;
    float2 p = float2(float(gid.x) + 0.5f, float(gid.y) + 0.5f);

    float4 stack[SCC_MAX_DEPTH + 1u];
    float opac[SCC_MAX_DEPTH + 1u];
    uint sp = 0u;
    stack[0] = u.canvas_bg;
    opac[0] = 1.0f;

    for (uint i = 0u; i < u.op_count; ++i) {
        SccOpGPU op = ops[i];
        if (op.kind == SCC_OP_RECT) {
            float cov = eval_rect_cov(p, op);
            if (cov > 0.0f) {
                float4 c = float4(op.r, op.g, op.b, op.a) * cov;
                stack[sp] = over(c, stack[sp]);
            }
        } else if (op.kind == SCC_OP_GROUP_BEGIN) {
            if (p.x < op.x || p.x >= op.x + op.w || p.y < op.y || p.y >= op.y + op.h) {
                i = op.match_idx; // skip entire group outside tight bounds
                continue;
            }
            if (sp < SCC_MAX_DEPTH) {
                sp++;
                stack[sp] = float4(0.0f);
                opac[sp] = op.opacity;
            }
        } else if (op.kind == SCC_OP_GROUP_END) {
            if (sp > 0u) {
                float4 grp = stack[sp] * opac[sp];
                sp--;
                stack[sp] = over(grp, stack[sp]);
            }
        }
    }
    dst.write(stack[0], gid);
}

// Materialized multipass pass: clears target to bg, draws ops[start..end) with child blit.
struct PassParams {
    uint dst_w, dst_h;
    uint origin_x, origin_y;
    uint start_op, end_op;
    float child_x, child_y, child_w, child_h;
    float child_opacity;
    uint child_op_idx; // index of child GROUP_BEGIN in ops, or 0xFFFFFFFF
    uint use_prev_dst; // 0 = clear_color, 1 = read prev_dst
    float4 clear_color;
};

kernel void scc_multipass_layer(texture2d<float, access::read> child_tex [[texture(0)]],
                                texture2d<float, access::read> prev_dst [[texture(1)]],
                                texture2d<float, access::write> dst [[texture(2)]],
                                constant SccOpGPU *ops [[buffer(0)]],
                                constant PassParams &pp [[buffer(1)]],
                                uint2 gid [[thread_position_in_grid]]) {
    if (gid.x >= pp.dst_w || gid.y >= pp.dst_h) return;
    float2 p = float2(float(pp.origin_x + gid.x) + 0.5f, float(pp.origin_y + gid.y) + 0.5f);
    float4 acc = pp.use_prev_dst ? prev_dst.read(gid) : pp.clear_color;

    for (uint i = pp.start_op; i < pp.end_op; ++i) {
        if (i == pp.child_op_idx) {
            if (p.x >= pp.child_x && p.x < pp.child_x + pp.child_w &&
                p.y >= pp.child_y && p.y < pp.child_y + pp.child_h) {
                uint2 cp = uint2(uint(p.x - pp.child_x), uint(p.y - pp.child_y));
                float4 c = child_tex.read(cp) * pp.child_opacity;
                acc = over(c, acc);
            }
            i = ops[i].match_idx;
            continue;
        }
        SccOpGPU op = ops[i];
        if (op.kind == SCC_OP_RECT) {
            float cov = eval_rect_cov(p, op);
            if (cov > 0.0f) {
                acc = over(float4(op.r, op.g, op.b, op.a) * cov, acc);
            }
        }
    }
    dst.write(acc, gid);
}
