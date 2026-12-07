#include <metal_stdlib>
using namespace metal;

struct Params {
    uint width;
    uint height;
    uint depth;
    uint level;
    uint boundsX;
    uint boundsY;
    uint boundsW;
    uint boundsH;
};

// Premultiplied RGBA source-over.
inline float4 over(float4 s, float4 d) {
    return s + d * (1.0f - s.a);
}

inline void rect_bounds(uint w, uint h, uint l, bool top,
                        thread uint &left, thread uint &upper,
                        thread uint &right, thread uint &lower) {
    uint k = l * 17u + (top ? 31u : 0u);
    left = (k % 13u) * w / 40u;
    upper = ((k * 3u) % 11u) * h / 40u;
    right = min(w, left + w * (top ? 5u : 7u) / 8u);
    lower = min(h, upper + h * (top ? 6u : 7u) / 8u);
}

inline float4 rect_color(uint2 p, uint w, uint h, uint l, bool top) {
    uint left, upper, right, lower;
    rect_bounds(w, h, l, top, left, upper, right, lower);
    if (p.x < left || p.x >= right || p.y < upper || p.y >= lower) return float4(0);
    uint k = l * 17u + (top ? 31u : 0u);
    float a = top ? 0.75f : 0.625f;
    float3 rgb = float3(float((k + 1u) % 7u) / 6.0f,
                        float((k + 3u) % 11u) / 10.0f,
                        float((k + 5u) % 13u) / 12.0f);
    return float4(rgb * a, a);
}

inline float4 group_eval(uint2 p, constant Params &q, uint l, float4 child) {
    float4 bottom = rect_color(p, q.width, q.height, l, false);
    float4 top = rect_color(p, q.width, q.height, l, true);
    float4 value = over(top, over(child, bottom)) * (0.55f + 0.1f * float(l % 4u));
    return l == 0u ? over(value, float4(1, 1, 1, 1)) : value;
}

// 1. Compute multipass (bounds-tight: only dispatches over group bounds).
kernel void compute_multipass_tight(texture2d<float, access::read> child [[texture(0)]],
                                    texture2d<float, access::write> dst [[texture(1)]],
                                    constant Params &q [[buffer(0)]],
                                    uint2 gid [[thread_position_in_grid]]) {
    if (gid.x >= q.boundsW || gid.y >= q.boundsH) return;
    uint2 p = uint2(q.boundsX + gid.x, q.boundsY + gid.y);
    float4 c = (q.level + 1u == q.depth) ? float4(0) : child.read(p);
    dst.write(group_eval(p, q, q.level, c), p);
}

// 2. Compute fused (pixel-local).
kernel void compute_fused(texture2d<float, access::write> dst [[texture(0)]],
                          constant Params &q [[buffer(0)]],
                          uint2 p [[thread_position_in_grid]]) {
    if (p.x >= q.width || p.y >= q.height) return;
    float4 c = float4(0);
    for (uint i = q.depth; i > 0u; --i) {
        c = group_eval(p, q, i - 1u, c);
    }
    dst.write(c, p);
}

// 3. Render-pass multipass (fixed-function hardware blending + bounds-tight quad).
struct QuadOut {
    float4 pos [[position]];
    float2 uv;
};

struct RectUniforms {
    float x, y, w, h;
    float4 color;
};

vertex QuadOut vs_quad(uint vid [[vertex_id]],
                       constant RectUniforms &u [[buffer(0)]],
                       constant Params &q [[buffer(1)]]) {
    float2 corners[4] = { float2(0, 0), float2(1, 0), float2(0, 1), float2(1, 1) };
    float2 c = corners[vid];
    float2 px = float2(u.x + c.x * u.w, u.y + c.y * u.h);
    float2 ndc = float2((px.x / float(q.boundsW)) * 2.0f - 1.0f,
                        1.0f - (px.y / float(q.boundsH)) * 2.0f);
    QuadOut out;
    out.pos = float4(ndc, 0.0f, 1.0f);
    out.uv = c;
    return out;
}

fragment float4 fs_solid(QuadOut in [[stage_in]],
                         constant RectUniforms &u [[buffer(0)]]) {
    return u.color;
}

fragment float4 fs_blit_opacity(QuadOut in [[stage_in]],
                                texture2d<float, access::sample> child [[texture(0)]],
                                constant RectUniforms &u [[buffer(0)]]) {
    constexpr sampler s(coord::normalized, filter::nearest);
    float4 c = child.sample(s, in.uv);
    return c * u.color.a;
}

vertex QuadOut vs_fullscreen(uint vid [[vertex_id]], constant Params &q [[buffer(0)]]) {
    float2 corners[4] = { float2(0, 0), float2(1, 0), float2(0, 1), float2(1, 1) };
    float2 c = corners[vid];
    float2 ndc = float2(c.x * 2.0f - 1.0f, 1.0f - c.y * 2.0f);
    QuadOut out;
    out.pos = float4(ndc, 0.0f, 1.0f);
    out.uv = c * float2(float(q.width), float(q.height));
    return out;
}

fragment float4 fs_tile_local_eval(QuadOut in [[stage_in]],
                                   constant Params &q [[buffer(0)]]) {
    uint2 p = uint2(in.uv);
    float4 c = float4(0);
    for (uint i = q.depth; i > 0u; --i) {
        c = group_eval(p, q, i - 1u, c);
    }
    return c;
}
