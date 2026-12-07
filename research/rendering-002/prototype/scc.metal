#include <metal_stdlib>
using namespace metal;
struct Params { uint width, height, depth, level; };
// Premultiplied RGBA. All arithmetic in linear float32; no color-space conversion.
inline float4 over(float4 s, float4 d) { return s + d * (1.0f - s.a); }
inline float4 rect(uint2 p, uint w, uint h, uint l, bool top) {
    uint k = l * 17u + (top ? 31u : 0u);
    uint left = (k % 13u) * w / 40u;
    uint upper = ((k * 3u) % 11u) * h / 40u;
    uint right = min(w, left + w * (top ? 5u : 7u) / 8u);
    uint lower = min(h, upper + h * (top ? 6u : 7u) / 8u);
    if (p.x < left || p.x >= right || p.y < upper || p.y >= lower) return float4(0);
    float a = top ? 0.75f : 0.625f;
    float3 rgb = float3(float((k+1u)%7u)/6.0f, float((k+3u)%11u)/10.0f, float((k+5u)%13u)/12.0f);
    return float4(rgb*a,a);
}
inline float4 group(uint2 p, constant Params &q, uint l, float4 child) {
    float4 bottom = rect(p,q.width,q.height,l,false);
    float4 top = rect(p,q.width,q.height,l,true);
    // A group has an isolated transparent backdrop; child is between two siblings.
    float4 value = over(top,over(child,bottom)) * (0.55f + 0.1f * float(l%4u));
    return l == 0u ? over(value,float4(1,1,1,1)) : value;
}
kernel void multipass(texture2d<float,access::read> child [[texture(0)]],
                      texture2d<float,access::write> dst [[texture(1)]],
                      constant Params &q [[buffer(0)]], uint2 p [[thread_position_in_grid]]) {
    if (p.x >= q.width || p.y >= q.height) return;
    float4 c = q.level+1u == q.depth ? float4(0) : child.read(p);
    dst.write(group(p,q,q.level,c),p);
}
kernel void fused(texture2d<float,access::write> dst [[texture(0)]],
                  constant Params &q [[buffer(0)]], uint2 p [[thread_position_in_grid]]) {
    if (p.x >= q.width || p.y >= q.height) return;
    float4 c = float4(0);
    for (uint i=q.depth; i>0u; --i) c=group(p,q,i-1u,c);
    dst.write(c,p);
}
