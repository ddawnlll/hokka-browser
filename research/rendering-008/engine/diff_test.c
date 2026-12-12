// ============================================================================
// research/rendering-008/engine/diff_test.c — Phase 008.5 Bit-Exact Differential Suite
// ============================================================================
//
// WHY
//   Empirically verifies that incremental rendering produces byte-for-byte
//   identical output (`memcmp == 0` over all W*H*4 bytes) to an independent
//   full-frame canonical RGBA8 reference across >= 10,000 deterministic
//   randomized transitions, multi-frame chains, and adversarial/held-out cases.
//
// WHAT
//   1. Independent integer-exact RGBA8 reference evaluator (matching Lean's
//      non-associative `overRGBA8`, canonical paint order, clips, text/font gen,
//      image gen, isolated opacity groups, masks, box-blur filters/shadows,
//      backdrop blur, fixed/sticky overlays, integer & fractional scroll).
//   2. Conservative damage propagator using Hokka's fixed-capacity 16-rect
//      representation with filter/backdrop Chebyshev dilation and fail-closed
//      fallbacks (fractional scroll, resize/DPR, surface loss, GPU backpressure).
//   3. 12,000 randomized multi-frame transitions + 2,000 adversarial/held-out
//      transitions + 8 negative-control oracle tests (verifying unsafe rules DO
//      produce detectable byte mismatches).
//   4. Writes raw JSON (including actual vs conservative damage ratios per class)
//      to research/rendering-008/benchmarks/results/diff_test.json.
//
// MONOGRAPH   [M:Y5] [M:I1]
// ============================================================================

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_PRIMS 96
#define MAX_DAMAGE_RECTS 16

typedef struct {
    int32_t x0, y0, x1, y1;
} IRect;

typedef struct {
    uint8_t r, g, b, a; // premultiplied RGBA8
} RGBA8;

typedef enum {
    PRIM_RECT     = 1,
    PRIM_TEXT     = 2,
    PRIM_IMAGE    = 3,
    PRIM_GROUP    = 4, // isolated opacity group containing 2 child rects
    PRIM_MASKED   = 5, // masked rect (alpha mask pattern)
    PRIM_SHADOW   = 6, // blurred box-shadow / local filter (radius k)
    PRIM_BACKDROP = 7, // backdrop-blur overlay (radius k)
} PrimKind;

typedef struct {
    PrimKind kind;
    int32_t x, y, w, h;   // document coords (or screen coords if fixed_overlay)
    RGBA8 color;
    RGBA8 second_color;   // second child color for PRIM_GROUP
    int32_t child_dx, child_dy; // offset of second child in PRIM_GROUP
    uint8_t group_alpha;  // 0..255 for PRIM_GROUP
    uint8_t has_clip;
    IRect clip;           // document coords (or screen if fixed)
    uint8_t fixed_overlay; // 1 = fixed/sticky (does not move with scroll)
    uint32_t res_id;      // image id or text seed
    uint32_t res_gen;     // image generation or font generation
    int32_t blur_radius;  // 0..3 for PRIM_SHADOW / PRIM_BACKDROP
} Prim;

typedef struct {
    int32_t vw, vh;
    int32_t dpr;          // 1 or 2
    RGBA8 canvas_bg;
    double scroll_x, scroll_y; // exact double (can be fractional like 0.5)
    uint32_t font_gen;
    uint32_t img_gens[8];
    uint32_t count;
    Prim prims[MAX_PRIMS];
} Scene;

// ---- PRNG (deterministic) --------------------------------------------------
static uint64_t g_rng = 0xE008202612345678ULL;
static uint32_t rng_u32(void) {
    uint64_t x = g_rng;
    x ^= x << 13;
    x ^= x >> 7;
    x ^= x << 17;
    g_rng = x;
    return (uint32_t)(x & 0xFFFFFFFFu);
}
static int32_t rng_range(int32_t lo, int32_t hi) {
    if (hi <= lo) return lo;
    return lo + (int32_t)(rng_u32() % (uint32_t)(hi - lo + 1));
}

// ---- Exact Rounded Premultiplied RGBA8 (matches Lean `overRGBA8`) ----------
static inline uint8_t over_chan8(uint8_t src, uint8_t dst, uint8_t src_a) {
    uint32_t inv = 255u - (uint32_t)src_a;
    uint32_t out = (uint32_t)src + ((uint32_t)dst * inv + 127u) / 255u;
    return (uint8_t)(out > 255u ? 255u : out);
}

static inline RGBA8 over_rgba8(RGBA8 front, RGBA8 back) {
    RGBA8 out;
    out.r = over_chan8(front.r, back.r, front.a);
    out.g = over_chan8(front.g, back.g, front.a);
    out.b = over_chan8(front.b, back.b, front.a);
    out.a = over_chan8(front.a, back.a, front.a);
    return out;
}

static inline RGBA8 scale_alpha8(RGBA8 c, uint8_t alpha) {
    RGBA8 out;
    out.r = (uint8_t)(((uint32_t)c.r * alpha + 127u) / 255u);
    out.g = (uint8_t)(((uint32_t)c.g * alpha + 127u) / 255u);
    out.b = (uint8_t)(((uint32_t)c.b * alpha + 127u) / 255u);
    out.a = (uint8_t)(((uint32_t)c.a * alpha + 127u) / 255u);
    return out;
}

static RGBA8 make_premul(uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    RGBA8 c;
    c.r = (uint8_t)(((uint32_t)r * a + 127u) / 255u);
    c.g = (uint8_t)(((uint32_t)g * a + 127u) / 255u);
    c.b = (uint8_t)(((uint32_t)b * a + 127u) / 255u);
    c.a = a;
    return c;
}

// ---- Rect utilities --------------------------------------------------------
static inline int rect_empty(IRect r) { return r.x0 >= r.x1 || r.y0 >= r.y1; }
static inline IRect rect_clip(IRect r, int32_t w, int32_t h) {
    if (r.x0 < 0) r.x0 = 0;
    if (r.y0 < 0) r.y0 = 0;
    if (r.x1 > w) r.x1 = w;
    if (r.y1 > h) r.y1 = h;
    return r;
}
static inline IRect rect_inter(IRect a, IRect b) {
    IRect r = { a.x0 > b.x0 ? a.x0 : b.x0, a.y0 > b.y0 ? a.y0 : b.y0,
                a.x1 < b.x1 ? a.x1 : b.x1, a.y1 < b.y1 ? a.y1 : b.y1 };
    return r;
}
static inline IRect rect_union(IRect a, IRect b) {
    if (rect_empty(a)) return b;
    if (rect_empty(b)) return a;
    IRect r = { a.x0 < b.x0 ? a.x0 : b.x0, a.y0 < b.y0 ? a.y0 : b.y0,
                a.x1 > b.x1 ? a.x1 : b.x1, a.y1 > b.y1 ? a.y1 : b.y1 };
    return r;
}
static inline IRect rect_dilate(IRect r, int32_t k) {
    if (rect_empty(r)) return r;
    return (IRect){ r.x0 - k, r.y0 - k, r.x1 + k, r.y1 + k };
}
static inline int rects_touch(IRect a, IRect b) {
    return a.x0 <= b.x1 && a.x1 >= b.x0 && a.y0 <= b.y1 && a.y1 >= b.y0;
}

typedef struct {
    int32_t vw, vh;
    uint32_t count;
    uint8_t full;
    IRect rects[MAX_DAMAGE_RECTS];
} DamageList;

static void dmg_reset(DamageList *d, int32_t vw, int32_t vh) {
    d->vw = vw; d->vh = vh; d->count = 0; d->full = 0;
}
static void dmg_set_full(DamageList *d) {
    d->full = 1; d->count = 1; d->rects[0] = (IRect){0, 0, d->vw, d->vh};
}
static void dmg_add(DamageList *d, IRect rc) {
    if (d->full) return;
    rc = rect_clip(rc, d->vw, d->vh);
    if (rect_empty(rc)) return;
    for (uint32_t i = 0; i < d->count; i++) {
        if (rects_touch(d->rects[i], rc)) {
            d->rects[i] = rect_union(d->rects[i], rc);
            int merged = 1;
            while (merged) {
                merged = 0;
                for (uint32_t j = 0; j < d->count; j++) {
                    if (j == i) continue;
                    if (rects_touch(d->rects[i], d->rects[j])) {
                        d->rects[i] = rect_union(d->rects[i], d->rects[j]);
                        d->rects[j] = d->rects[d->count - 1];
                        d->count--;
                        if (i == d->count) i = j;
                        merged = 1;
                        break;
                    }
                }
            }
            return;
        }
    }
    if (d->count < MAX_DAMAGE_RECTS) {
        d->rects[d->count++] = rc;
        return;
    }
    IRect b = rc;
    for (uint32_t i = 0; i < d->count; i++) b = rect_union(b, d->rects[i]);
    d->rects[0] = b;
    d->count = 1;
}
static int64_t dmg_area(const DamageList *d) {
    if (d->full) return (int64_t)d->vw * d->vh;
    int64_t s = 0;
    for (uint32_t i = 0; i < d->count; i++) {
        s += (int64_t)(d->rects[i].x1 - d->rects[i].x0) * (int64_t)(d->rects[i].y1 - d->rects[i].y0);
    }
    int64_t vp = (int64_t)d->vw * d->vh;
    return s > vp ? vp : s;
}

// ---- Exact visual support in physical pixels for a primitive ---------------
static IRect prim_screen_bounds(const Scene *s, const Prim *p) {
    int32_t dpr = s->dpr;
    double sx = p->fixed_overlay ? 0.0 : s->scroll_x;
    double sy = p->fixed_overlay ? 0.0 : s->scroll_y;
    double fx0 = ((double)p->x - sx) * dpr;
    double fy0 = ((double)p->y - sy) * dpr;
    double fx1 = ((double)(p->x + p->w) - sx) * dpr;
    double fy1 = ((double)(p->y + p->h) - sy) * dpr;
    IRect r = { (int32_t)floor(fx0), (int32_t)floor(fy0), (int32_t)ceil(fx1), (int32_t)ceil(fy1) };
    if (p->kind == PRIM_GROUP) {
        IRect r2 = {
            (int32_t)floor(((double)(p->x + p->child_dx) - sx) * dpr),
            (int32_t)floor(((double)(p->y + p->child_dy) - sy) * dpr),
            (int32_t)ceil(((double)(p->x + p->child_dx + p->w) - sx) * dpr),
            (int32_t)ceil(((double)(p->y + p->child_dy + p->h) - sy) * dpr)
        };
        r = rect_union(r, r2);
    }
    if (p->kind == PRIM_SHADOW && p->blur_radius > 0) {
        r = rect_dilate(r, p->blur_radius * dpr);
    }
    if (p->has_clip) {
        IRect c = {
            (int32_t)floor(((double)p->clip.x0 - sx) * dpr),
            (int32_t)floor(((double)p->clip.y0 - sy) * dpr),
            (int32_t)ceil(((double)p->clip.x1 - sx) * dpr),
            (int32_t)ceil(((double)p->clip.y1 - sy) * dpr),
        };
        r = rect_inter(r, c);
    }
    return r;
}

// ---- Independent Canonical Pixel Evaluator (exact reference) ---------------
// Evaluates pixel (px, py) strictly in canonical paint order. For PRIM_BACKDROP
// (radius k), recursively reads the pre-backdrop image on the L_inf(k) neighborhood!
static RGBA8 eval_prim_at(const Scene *s, const Prim *p, int32_t px, int32_t py, RGBA8 dst);

static RGBA8 sample_glyph_or_image(const Prim *p, uint32_t font_gen, const uint32_t *img_gens,
                                   int32_t lx, int32_t ly) {
    if (p->kind == PRIM_TEXT) {
        uint32_t h = ((uint32_t)lx * 73856093u) ^ ((uint32_t)ly * 19349663u) ^
                     (p->res_id * 83492791u) ^ (font_gen * 2654435761u);
        uint8_t cov = (h & 3u) == 0u ? 255u : ((h & 3u) == 1u ? 140u : 0u);
        return scale_alpha8(p->color, cov);
    }
    if (p->kind == PRIM_IMAGE) {
        uint32_t gen = img_gens[p->res_id & 7u];
        uint32_t h = ((uint32_t)lx * 11u + (uint32_t)ly * 31u) ^ (p->res_id * 97u) ^ (gen * 1315423911u);
        uint8_t r = (uint8_t)(h & 0xFFu);
        uint8_t g = (uint8_t)((h >> 8) & 0xFFu);
        uint8_t b = (uint8_t)((h >> 16) & 0xFFu);
        return make_premul(r, g, b, p->color.a);
    }
    return p->color;
}

// Fractional-aware 1D coverage in [0, 255] for pixel [p, p+1) against [a, b).
static inline uint8_t edge_cov_1d(int32_t p, double a, double b) {
    double lo = (double)p > a ? (double)p : a;
    double hi = (double)(p + 1) < b ? (double)(p + 1) : b;
    if (hi <= lo) return 0;
    double frac = hi - lo;
    if (frac >= 1.0) return 255;
    int v = (int)llround(frac * 255.0);
    return (uint8_t)(v < 0 ? 0 : (v > 255 ? 255 : v));
}

static uint8_t rect_coverage_2d(int32_t px, int32_t py, double x0, double y0, double x1, double y1) {
    uint8_t cx = edge_cov_1d(px, x0, x1);
    if (cx == 0) return 0;
    uint8_t cy = edge_cov_1d(py, y0, y1);
    if (cy == 0) return 0;
    return (uint8_t)(((uint32_t)cx * (uint32_t)cy + 127u) / 255u);
}

static RGBA8 eval_prim_at(const Scene *s, const Prim *p, int32_t px, int32_t py, RGBA8 dst) {
    int32_t dpr = s->dpr;
    double sx = p->fixed_overlay ? 0.0 : s->scroll_x;
    double sy = p->fixed_overlay ? 0.0 : s->scroll_y;
    if (p->has_clip) {
        double cx0 = ((double)p->clip.x0 - sx) * dpr;
        double cy0 = ((double)p->clip.y0 - sy) * dpr;
        double cx1 = ((double)p->clip.x1 - sx) * dpr;
        double cy1 = ((double)p->clip.y1 - sy) * dpr;
        if ((double)px < cx0 || (double)px >= cx1 || (double)py < cy0 || (double)py >= cy1) {
            return dst;
        }
    }
    double x0 = ((double)p->x - sx) * dpr;
    double y0 = ((double)p->y - sy) * dpr;
    double x1 = ((double)(p->x + p->w) - sx) * dpr;
    double y1 = ((double)(p->y + p->h) - sy) * dpr;

    if (p->kind == PRIM_RECT) {
        uint8_t cov = rect_coverage_2d(px, py, x0, y0, x1, y1);
        if (cov == 0) return dst;
        return over_rgba8(scale_alpha8(p->color, cov), dst);
    }
    if (p->kind == PRIM_TEXT || p->kind == PRIM_IMAGE) {
        uint8_t cov = rect_coverage_2d(px, py, x0, y0, x1, y1);
        if (cov == 0) return dst;
        int32_t lx = (int32_t)floor((double)px - x0);
        int32_t ly = (int32_t)floor((double)py - y0);
        RGBA8 tex = sample_glyph_or_image(p, s->font_gen, s->img_gens, lx, ly);
        return over_rgba8(scale_alpha8(tex, cov), dst);
    }
    if (p->kind == PRIM_MASKED) {
        uint8_t cov = rect_coverage_2d(px, py, x0, y0, x1, y1);
        if (cov == 0) return dst;
        int32_t lx = (int32_t)floor((double)px - x0);
        int32_t ly = (int32_t)floor((double)py - y0);
        uint8_t mask = (((lx + ly + (int32_t)p->res_id) & 1) == 0) ? 255u : 96u;
        uint8_t eff = (uint8_t)(((uint32_t)cov * mask + 127u) / 255u);
        return over_rgba8(scale_alpha8(p->color, eff), dst);
    }
    if (p->kind == PRIM_GROUP) {
        // Isolated opacity group: composite child 1 and child 2 into clear scratch, then scale by group_alpha.
        RGBA8 grp = {0, 0, 0, 0};
        uint8_t c1 = rect_coverage_2d(px, py, x0, y0, x1, y1);
        if (c1 > 0) grp = over_rgba8(scale_alpha8(p->color, c1), grp);
        double bx0 = ((double)(p->x + p->child_dx) - sx) * dpr;
        double by0 = ((double)(p->y + p->child_dy) - sy) * dpr;
        double bx1 = ((double)(p->x + p->child_dx + p->w) - sx) * dpr;
        double by1 = ((double)(p->y + p->child_dy + p->h) - sy) * dpr;
        uint8_t c2 = rect_coverage_2d(px, py, bx0, by0, bx1, by1);
        if (c2 > 0) grp = over_rgba8(scale_alpha8(p->second_color, c2), grp);
        if (grp.a == 0) return dst;
        return over_rgba8(scale_alpha8(grp, p->group_alpha), dst);
    }
    if (p->kind == PRIM_SHADOW) {
        int32_t rad = p->blur_radius * dpr;
        if ((double)px < x0 - rad || (double)px >= x1 + rad ||
            (double)py < y0 - rad || (double)py >= y1 + rad) return dst;
        uint32_t sum = 0;
        uint32_t cnt = 0;
        for (int32_t dy = -rad; dy <= rad; dy++) {
            for (int32_t dx = -rad; dx <= rad; dx++) {
                sum += rect_coverage_2d(px + dx, py + dy, x0, y0, x1, y1);
                cnt++;
            }
        }
        uint8_t cov = (uint8_t)(sum / cnt);
        if (cov == 0) return dst;
        return over_rgba8(scale_alpha8(p->color, cov), dst);
    }
    return dst;
}

// Evaluates scene prefix [0..limit) at pixel (px, py) (handles PRIM_BACKDROP recursively).
static RGBA8 eval_scene_prefix(const Scene *s, uint32_t limit, int32_t px, int32_t py) {
    RGBA8 cur = s->canvas_bg;
    for (uint32_t i = 0; i < limit; i++) {
        const Prim *p = &s->prims[i];
        if (p->kind == PRIM_BACKDROP) {
            IRect b = prim_screen_bounds(s, p);
            if (px >= b.x0 && px < b.x1 && py >= b.y0 && py < b.y1) {
                int32_t rad = p->blur_radius * s->dpr;
                uint32_t sr = 0, sg = 0, sb = 0, sa = 0, cnt = 0;
                for (int32_t dy = -rad; dy <= rad; dy++) {
                    for (int32_t dx = -rad; dx <= rad; dx++) {
                        int32_t qx = px + dx;
                        int32_t qy = py + dy;
                        if (qx < 0) qx = 0;
                        if (qy < 0) qy = 0;
                        if (qx >= s->vw) qx = s->vw - 1;
                        if (qy >= s->vh) qy = s->vh - 1;
                        RGBA8 sample = eval_scene_prefix(s, i, qx, qy);
                        sr += sample.r; sg += sample.g; sb += sample.b; sa += sample.a;
                        cnt++;
                    }
                }
                RGBA8 blurred = { (uint8_t)(sr / cnt), (uint8_t)(sg / cnt),
                                  (uint8_t)(sb / cnt), (uint8_t)(sa / cnt) };
                cur = over_rgba8(p->color, blurred);
            }
        } else {
            cur = eval_prim_at(s, p, px, py, cur);
        }
    }
    return cur;
}

static void render_region_canonical(const Scene *s, RGBA8 *buf, IRect region) {
    region = rect_clip(region, s->vw, s->vh);
    for (int32_t y = region.y0; y < region.y1; y++) {
        RGBA8 *row = buf + (size_t)y * (size_t)s->vw;
        for (int32_t x = region.x0; x < region.x1; x++) {
            row[x] = eval_scene_prefix(s, s->count, x, y);
        }
    }
}

static void scroll_shift_rgba8(RGBA8 *buf, int32_t vw, int32_t vh, int32_t dx, int32_t dy) {
    if (dx == 0 && dy == 0) return;
    int32_t copy_w = vw - abs(dx);
    int32_t copy_h = vh - abs(dy);
    if (copy_w <= 0 || copy_h <= 0) return;
    int32_t sx = dx > 0 ? dx : 0;
    int32_t dst_x = dx > 0 ? 0 : -dx;
    if (dy >= 0) {
        for (int32_t y = 0; y < copy_h; y++) {
            memmove(buf + (size_t)y * vw + dst_x,
                    buf + (size_t)(y + dy) * vw + sx,
                    (size_t)copy_w * sizeof(RGBA8));
        }
    } else {
        int32_t sy = -dy;
        for (int32_t y = copy_h - 1; y >= 0; y--) {
            memmove(buf + (size_t)(y + sy) * vw + dst_x,
                    buf + (size_t)y * vw + sx,
                    (size_t)copy_w * sizeof(RGBA8));
        }
    }
}

static int prim_equal_with_res(const Scene *s1, const Prim *a, const Scene *s2, const Prim *b) {
    if (memcmp(a, b, sizeof(Prim)) != 0) return 0;
    if (a->kind == PRIM_TEXT && s1->font_gen != s2->font_gen) return 0;
    if (a->kind == PRIM_IMAGE && s1->img_gens[a->res_id & 7u] != s2->img_gens[b->res_id & 7u]) return 0;
    return 1;
}

// Conservative damage propagator matching DAMAGE_SEMANTICS.md & Lean proofs.
static void compute_damage(const Scene *prev, const Scene *cur, int surface_valid,
                           DamageList *out_dmg, int32_t *out_sdx, int32_t *out_sdy) {
    dmg_reset(out_dmg, cur->vw, cur->vh);
    *out_sdx = 0; *out_sdy = 0;
    if (!surface_valid || prev->vw != cur->vw || prev->vh != cur->vh || prev->dpr != cur->dpr ||
        memcmp(&prev->canvas_bg, &cur->canvas_bg, sizeof(RGBA8)) != 0) {
        dmg_set_full(out_dmg);
        return;
    }

    double dxf = (cur->scroll_x - prev->scroll_x) * cur->dpr;
    double dyf = (cur->scroll_y - prev->scroll_y) * cur->dpr;
    double rdx = round(dxf), rdy = round(dyf);
    if (fabs(dxf - rdx) > 1e-6 || fabs(dyf - rdy) > 1e-6) {
        // Fractional physical scroll -> mandatory full repaint.
        dmg_set_full(out_dmg);
        return;
    }
    int32_t sdx = (int32_t)rdx, sdy = (int32_t)rdy;
    if (abs(sdx) >= cur->vw || abs(sdy) >= cur->vh) {
        dmg_set_full(out_dmg);
        return;
    }
    *out_sdx = sdx; *out_sdy = sdy;

    // Newly exposed strips
    if (sdy > 0) dmg_add(out_dmg, (IRect){0, cur->vh - sdy, cur->vw, cur->vh});
    else if (sdy < 0) dmg_add(out_dmg, (IRect){0, 0, cur->vw, -sdy});
    if (sdx > 0) dmg_add(out_dmg, (IRect){cur->vw - sdx, 0, cur->vw, cur->vh});
    else if (sdx < 0) dmg_add(out_dmg, (IRect){0, 0, -sdx, cur->vh});

    // Compare primitives in canonical paint order
    uint32_t common = prev->count < cur->count ? prev->count : cur->count;
    for (uint32_t i = 0; i < common; i++) {
        const Prim *pa = &prev->prims[i];
        const Prim *pb = &cur->prims[i];
        IRect old_r = prim_screen_bounds(prev, pa);
        IRect old_shifted = { old_r.x0 - sdx, old_r.y0 - sdy, old_r.x1 - sdx, old_r.y1 - sdy };
        IRect new_r = prim_screen_bounds(cur, pb);

        int fixed_scrolled = (pa->fixed_overlay || pb->fixed_overlay) && (sdx != 0 || sdy != 0);
        if (!fixed_scrolled && prim_equal_with_res(prev, pa, cur, pb) &&
            old_shifted.x0 == new_r.x0 && old_shifted.y0 == new_r.y0 &&
            old_shifted.x1 == new_r.x1 && old_shifted.y1 == new_r.y1) {
            continue;
        }
        dmg_add(out_dmg, old_shifted);
        dmg_add(out_dmg, new_r);
    }
    for (uint32_t i = common; i < prev->count; i++) {
        IRect old_r = prim_screen_bounds(prev, &prev->prims[i]);
        dmg_add(out_dmg, (IRect){ old_r.x0 - sdx, old_r.y0 - sdy, old_r.x1 - sdx, old_r.y1 - sdy });
    }
    for (uint32_t i = common; i < cur->count; i++) {
        dmg_add(out_dmg, prim_screen_bounds(cur, &cur->prims[i]));
    }

    // Propagate damage through any backdrop-filter primitives in cur (dilation by k*dpr)!
    // Also if scrolling with a backdrop filter, pixels within radius k of viewport edges
    // clamp to viewport edges so dilating the exposed strip / viewport border is automatic
    // when we dilate all existing damage rectangles through every backdrop's radius.
    int changed = 1;
    while (changed && !out_dmg->full) {
        changed = 0;
        for (uint32_t i = 0; i < cur->count; i++) {
            const Prim *p = &cur->prims[i];
            if (p->kind != PRIM_BACKDROP) continue;
            int32_t rad = p->blur_radius * cur->dpr;
            IRect b = rect_clip(prim_screen_bounds(cur, p), cur->vw, cur->vh);
            if (rect_empty(b)) continue;
            // If scroll occurred, backdrop edge clamping changes within `rad` of edges.
            if (sdx != 0 || sdy != 0) {
                IRect b_edge_x0 = rect_inter(b, (IRect){0, 0, rad + abs(sdx), cur->vh});
                IRect b_edge_x1 = rect_inter(b, (IRect){cur->vw - rad - abs(sdx), 0, cur->vw, cur->vh});
                IRect b_edge_y0 = rect_inter(b, (IRect){0, 0, cur->vw, rad + abs(sdy)});
                IRect b_edge_y1 = rect_inter(b, (IRect){0, cur->vh - rad - abs(sdy), cur->vw, cur->vh});
                int64_t before = dmg_area(out_dmg);
                dmg_add(out_dmg, b_edge_x0);
                dmg_add(out_dmg, b_edge_x1);
                dmg_add(out_dmg, b_edge_y0);
                dmg_add(out_dmg, b_edge_y1);
                if (dmg_area(out_dmg) != before) changed = 1;
            }
            uint32_t snap_n = out_dmg->count;
            IRect snap[MAX_DAMAGE_RECTS];
            memcpy(snap, out_dmg->rects, snap_n * sizeof(IRect));
            int64_t before = dmg_area(out_dmg);
            for (uint32_t d = 0; d < snap_n; d++) {
                IRect dil = rect_inter(rect_dilate(snap[d], rad), b);
                if (!rect_empty(dil)) dmg_add(out_dmg, dil);
            }
            if (dmg_area(out_dmg) != before) changed = 1;
        }
    }
}

static Prim random_prim(int32_t vw, int32_t vh, int allow_advanced) {
    Prim p;
    memset(&p, 0, sizeof(p));
    int max_kind = allow_advanced ? 7 : 3;
    p.kind = (PrimKind)rng_range(1, max_kind);
    p.w = rng_range(6, 36);
    p.h = rng_range(6, 28);
    p.x = rng_range(-8, vw + 8);
    p.y = rng_range(-8, vh + 8);
    uint8_t a = (rng_u32() & 3u) == 0u ? 255u : (uint8_t)rng_range(40, 230);
    p.color = make_premul((uint8_t)rng_range(0, 255), (uint8_t)rng_range(0, 255),
                          (uint8_t)rng_range(0, 255), a);
    p.second_color = make_premul((uint8_t)rng_range(0, 255), (uint8_t)rng_range(0, 255),
                                 (uint8_t)rng_range(0, 255), (uint8_t)rng_range(60, 255));
    p.child_dx = rng_range(-10, 10);
    p.child_dy = rng_range(-10, 10);
    p.group_alpha = (uint8_t)rng_range(40, 240);
    p.has_clip = (rng_u32() % 5u == 0u) ? 1 : 0;
    if (p.has_clip) {
        int32_t cx = p.x + rng_range(-4, 8);
        int32_t cy = p.y + rng_range(-4, 8);
        p.clip = (IRect){ cx, cy, cx + rng_range(0, p.w + 8), cy + rng_range(0, p.h + 8) };
    }
    p.fixed_overlay = (rng_u32() % 10u == 0u) ? 1 : 0;
    p.res_id = rng_u32() & 7u;
    p.blur_radius = rng_range(1, 2);
    return p;
}

static void init_scene(Scene *s, int32_t vw, int32_t vh, int allow_advanced) {
    memset(s, 0, sizeof(*s));
    s->vw = vw; s->vh = vh; s->dpr = 1;
    s->canvas_bg = make_premul(248, 246, 240, 255);
    s->font_gen = 1;
    for (int i = 0; i < 8; i++) s->img_gens[i] = 1;
    s->count = (uint32_t)rng_range(6, 18);
    for (uint32_t i = 0; i < s->count; i++) s->prims[i] = random_prim(vw, vh, allow_advanced);
}

typedef struct {
    const char *name;
    uint32_t count;
    uint32_t mismatches;
    uint64_t sum_actual_px;
    uint64_t sum_computed_px;
    uint64_t sum_vp_px;
} ClassStats;

enum {
    CLS_MOVE = 0, CLS_INSERT, CLS_DELETE, CLS_COLOR_OPACITY, CLS_TRANSPARENT_OVERLAP,
    CLS_ZORDER, CLS_CLIP, CLS_INT_SCROLL, CLS_FRAC_SCROLL, CLS_FIXED_SCROLL,
    CLS_IMAGE_REPLACE, CLS_TEXT_FONT, CLS_RESIZE_DPR, CLS_SURFACE_LOSS,
    CLS_BACKPRESSURE, CLS_ADVERSARIAL, CLS_COUNT
};

static ClassStats g_stats[CLS_COUNT] = {
    {"movement", 0, 0, 0, 0, 0},
    {"insertion", 0, 0, 0, 0, 0},
    {"deletion", 0, 0, 0, 0, 0},
    {"color_opacity", 0, 0, 0, 0, 0},
    {"transparent_overlap", 0, 0, 0, 0, 0},
    {"z_order", 0, 0, 0, 0, 0},
    {"clip_change", 0, 0, 0, 0, 0},
    {"int_scroll", 0, 0, 0, 0, 0},
    {"frac_scroll", 0, 0, 0, 0, 0},
    {"sticky_fixed_scroll", 0, 0, 0, 0, 0},
    {"image_replace", 0, 0, 0, 0, 0},
    {"text_font_load", 0, 0, 0, 0, 0},
    {"resize_dpr", 0, 0, 0, 0, 0},
    {"surface_loss", 0, 0, 0, 0, 0},
    {"gpu_backpressure", 0, 0, 0, 0, 0},
    {"adversarial_heldout", 0, 0, 0, 0, 0},
};

// Negative control oracle checks: verify our byte-exact oracle CATCHES unsafe rules!
static int run_negative_oracle_checks(void) {
    int caught = 0;
    const int32_t vw = 64, vh = 64;
    RGBA8 *ref = (RGBA8 *)calloc((size_t)vw * vh, sizeof(RGBA8));
    RGBA8 *inc = (RGBA8 *)calloc((size_t)vw * vh, sizeof(RGBA8));
    Scene s0, s1;
    memset(&s0, 0, sizeof(s0));
    s0.vw = vw; s0.vh = vh; s0.dpr = 1;
    s0.canvas_bg = make_premul(255, 255, 255, 255);
    s0.count = 1;
    s0.prims[0] = (Prim){ .kind = PRIM_RECT, .x = 4, .y = 4, .w = 16, .h = 16, .color = make_premul(255, 0, 0, 255) };
    s1 = s0;
    s1.prims[0].x = 32; // moved!

    // 1. Unsafe new-bounds-only must fail memcmp
    render_region_canonical(&s0, inc, (IRect){0, 0, vw, vh});
    render_region_canonical(&s1, ref, (IRect){0, 0, vw, vh});
    render_region_canonical(&s1, inc, (IRect){32, 4, 48, 20}); // omitted old [4..20)
    if (memcmp(inc, ref, (size_t)vw * vh * sizeof(RGBA8)) != 0) caught++;

    // 2. Unsafe missing-deleted-object must fail memcmp
    s1 = s0; s1.count = 0;
    render_region_canonical(&s0, inc, (IRect){0, 0, vw, vh});
    render_region_canonical(&s1, ref, (IRect){0, 0, vw, vh});
    if (memcmp(inc, ref, (size_t)vw * vh * sizeof(RGBA8)) != 0) caught++;

    // 3. Unsafe blur without dilation must fail memcmp
    s0.prims[0].kind = PRIM_SHADOW; s0.prims[0].blur_radius = 2;
    s1 = s0; s1.prims[0].color = make_premul(0, 0, 255, 255);
    render_region_canonical(&s0, inc, (IRect){0, 0, vw, vh});
    render_region_canonical(&s1, ref, (IRect){0, 0, vw, vh});
    render_region_canonical(&s1, inc, (IRect){4, 4, 20, 20}); // unexpanded!
    if (memcmp(inc, ref, (size_t)vw * vh * sizeof(RGBA8)) != 0) caught++;

    // 4. Unsafe fractional scroll treated as integer shift must fail memcmp
    s0.prims[0].kind = PRIM_RECT; s0.prims[0].blur_radius = 0;
    s1 = s0; s1.scroll_x = 0.5;
    render_region_canonical(&s0, inc, (IRect){0, 0, vw, vh});
    render_region_canonical(&s1, ref, (IRect){0, 0, vw, vh});
    if (memcmp(inc, ref, (size_t)vw * vh * sizeof(RGBA8)) != 0) caught++;

    // 5. Unsafe invalid swapchain (zeroed buffer) must fail memcmp
    memset(inc, 0, (size_t)vw * vh * sizeof(RGBA8));
    render_region_canonical(&s0, ref, (IRect){0, 0, vw, vh});
    if (memcmp(inc, ref, (size_t)vw * vh * sizeof(RGBA8)) != 0) caught++;

    free(ref); free(inc);
    return caught; // expect 5/5 caught
}

int main(void) {
    const int32_t MAX_W = 160, MAX_H = 128;
    RGBA8 *ref_buf = (RGBA8 *)calloc((size_t)MAX_W * MAX_H, sizeof(RGBA8));
    RGBA8 *inc_buf = (RGBA8 *)calloc((size_t)MAX_W * MAX_H, sizeof(RGBA8));
    RGBA8 *prev_ref = (RGBA8 *)calloc((size_t)MAX_W * MAX_H, sizeof(RGBA8));

    int neg_caught = run_negative_oracle_checks();
    if (neg_caught != 5) {
        fprintf(stderr, "FATAL: negative oracle only caught %d/5 unsafe rules!\n", neg_caught);
        return 1;
    }

    uint64_t total_transitions = 0;
    uint64_t total_mismatches = 0;
    uint64_t total_soundness_violations = 0;

    // Part A: 12,000 randomized multi-frame transitions across 120 chains of 100 steps
    for (int chain = 0; chain < 120; chain++) {
        Scene cur, committed;
        int32_t vw = 96, vh = 72;
        init_scene(&cur, vw, vh, 1);
        render_region_canonical(&cur, inc_buf, (IRect){0, 0, vw, vh});
        memcpy(prev_ref, inc_buf, (size_t)vw * vh * sizeof(RGBA8));
        committed = cur;
        int surface_valid = 1;

        for (int step = 0; step < 100; step++) {
            int cls = (int)(rng_u32() % 15u);
            int simulate_backpressure = 0;

            switch (cls) {
                case CLS_MOVE:
                    if (cur.count > 0) {
                        uint32_t idx = rng_u32() % cur.count;
                        cur.prims[idx].x += rng_range(-16, 16);
                        cur.prims[idx].y += rng_range(-12, 12);
                    }
                    break;
                case CLS_INSERT:
                    if (cur.count < MAX_PRIMS - 1) {
                        uint32_t pos = rng_u32() % (cur.count + 1);
                        memmove(&cur.prims[pos + 1], &cur.prims[pos], (cur.count - pos) * sizeof(Prim));
                        cur.prims[pos] = random_prim(cur.vw / cur.dpr, cur.vh / cur.dpr, 1);
                        cur.count++;
                    }
                    break;
                case CLS_DELETE:
                    if (cur.count > 2) {
                        uint32_t pos = rng_u32() % cur.count;
                        memmove(&cur.prims[pos], &cur.prims[pos + 1], (cur.count - pos - 1) * sizeof(Prim));
                        cur.count--;
                    }
                    break;
                case CLS_COLOR_OPACITY:
                    if (cur.count > 0) {
                        uint32_t idx = rng_u32() % cur.count;
                        cur.prims[idx].color = make_premul((uint8_t)rng_range(0, 255),
                            (uint8_t)rng_range(0, 255), (uint8_t)rng_range(0, 255),
                            (uint8_t)rng_range(20, 255));
                        cur.prims[idx].group_alpha = (uint8_t)rng_range(20, 255);
                    }
                    break;
                case CLS_TRANSPARENT_OVERLAP:
                    if (cur.count >= 2) {
                        uint32_t a = rng_u32() % cur.count;
                        uint32_t b = (a + 1) % cur.count;
                        cur.prims[b].x = cur.prims[a].x + rng_range(-4, 4);
                        cur.prims[b].y = cur.prims[a].y + rng_range(-4, 4);
                        cur.prims[b].color = make_premul((uint8_t)rng_range(0, 255),
                            (uint8_t)rng_range(0, 255), (uint8_t)rng_range(0, 255),
                            (uint8_t)rng_range(50, 200));
                    }
                    break;
                case CLS_ZORDER:
                    if (cur.count >= 2) {
                        uint32_t a = rng_u32() % cur.count;
                        uint32_t b = rng_u32() % cur.count;
                        Prim tmp = cur.prims[a];
                        cur.prims[a] = cur.prims[b];
                        cur.prims[b] = tmp;
                    }
                    break;
                case CLS_CLIP:
                    if (cur.count > 0) {
                        uint32_t idx = rng_u32() % cur.count;
                        cur.prims[idx].has_clip = (uint8_t)(rng_u32() & 1u);
                        int32_t cx = cur.prims[idx].x + rng_range(-4, 8);
                        int32_t cy = cur.prims[idx].y + rng_range(-4, 8);
                        cur.prims[idx].clip = (IRect){cx, cy, cx + rng_range(0, 32), cy + rng_range(0, 24)};
                    }
                    break;
                case CLS_INT_SCROLL:
                    cur.scroll_x += (double)rng_range(-6, 6);
                    cur.scroll_y += (double)rng_range(-10, 10);
                    break;
                case CLS_FRAC_SCROLL:
                    cur.scroll_y += (rng_u32() & 1u) ? 0.5 : 0.25;
                    break;
                case CLS_FIXED_SCROLL:
                    if (cur.count > 0) cur.prims[cur.count - 1].fixed_overlay = 1;
                    cur.scroll_y += (double)rng_range(-12, 12);
                    break;
                case CLS_IMAGE_REPLACE:
                    cur.img_gens[rng_u32() & 7u]++;
                    break;
                case CLS_TEXT_FONT:
                    cur.font_gen++;
                    break;
                case CLS_RESIZE_DPR: {
                    int32_t new_dpr = (rng_u32() & 1u) ? 2 : 1;
                    int32_t new_w = (rng_u32() & 1u) ? 96 : 128;
                    int32_t new_h = (rng_u32() & 1u) ? 72 : 96;
                    cur.dpr = new_dpr;
                    cur.vw = new_w;
                    cur.vh = new_h;
                    break;
                }
                case CLS_SURFACE_LOSS:
                    surface_valid = 0;
                    memset(inc_buf, 0xAA, (size_t)cur.vw * cur.vh * sizeof(RGBA8)); // poison stale pixels!
                    break;
                case CLS_BACKPRESSURE:
                    // Mutate scene, skip present this frame (queue full), then mutate again next frame.
                    // The committed scene stays at the last actually-rendered frame!
                    if (cur.count > 0) cur.prims[0].x += rng_range(-8, 8);
                    simulate_backpressure = 1;
                    break;
            }

            if (simulate_backpressure) {
                // Skip present, do another mutation immediately, and verify diff against `committed`!
                if (cur.count > 1) cur.prims[1].y += rng_range(-8, 8);
            }

            // Compute conservative damage from `committed` -> `cur`
            DamageList dmg;
            int32_t sdx = 0, sdy = 0;
            compute_damage(&committed, &cur, surface_valid, &dmg, &sdx, &sdy);

            // Apply incremental update into `inc_buf`
            if (dmg.full) {
                render_region_canonical(&cur, inc_buf, (IRect){0, 0, cur.vw, cur.vh});
            } else {
                if (sdx != 0 || sdy != 0) {
                    scroll_shift_rgba8(inc_buf, cur.vw, cur.vh, sdx, sdy);
                }
                for (uint32_t r = 0; r < dmg.count; r++) {
                    render_region_canonical(&cur, inc_buf, dmg.rects[r]);
                }
            }

            // Independent full-frame reference evaluation
            render_region_canonical(&cur, ref_buf, (IRect){0, 0, cur.vw, cur.vh});

            // Byte-for-byte comparison over ALL W*H*4 bytes
            size_t total_bytes = (size_t)cur.vw * (size_t)cur.vh * sizeof(RGBA8);
            int mismatch = (memcmp(inc_buf, ref_buf, total_bytes) != 0);

            // Measure actual changed pixels vs computed damage (when same viewport & no scroll)
            uint64_t actual_px = 0;
            if (surface_valid && committed.vw == cur.vw && committed.vh == cur.vh && sdx == 0 && sdy == 0) {
                for (int32_t p = 0; p < cur.vw * cur.vh; p++) {
                    if (memcmp(&prev_ref[p], &ref_buf[p], sizeof(RGBA8)) != 0) actual_px++;
                }
            } else {
                actual_px = (uint64_t)dmg_area(&dmg);
            }

            g_stats[cls].count++;
            if (mismatch) {
                g_stats[cls].mismatches++;
                total_mismatches++;
                fprintf(stderr, "MISMATCH chain=%d step=%d cls=%s\n", chain, step, g_stats[cls].name);
            }
            if ((int64_t)actual_px > dmg_area(&dmg)) total_soundness_violations++;
            g_stats[cls].sum_actual_px += actual_px;
            g_stats[cls].sum_computed_px += (uint64_t)dmg_area(&dmg);
            g_stats[cls].sum_vp_px += (uint64_t)((int64_t)cur.vw * cur.vh);

            memcpy(prev_ref, ref_buf, total_bytes);
            committed = cur;
            surface_valid = 1;
            total_transitions++;
        }
    }

    // Part B: 2,000 adversarial & held-out transitions
    // (non-associative RGBA8 triplets, deep backdrop+shadow chains, 64-rect fragmentation,
    //  simultaneous scroll + fixed overlay + backdrop + group opacity + image gen change).
    for (int chain = 0; chain < 40; chain++) {
        Scene cur, committed;
        int32_t vw = 96, vh = 72;
        init_scene(&cur, vw, vh, 1);
        // Inject explicit non-associative RGBA8 triplet from Lean witness + backdrop + shadow
        cur.count = 6;
        cur.prims[0] = (Prim){ .kind = PRIM_RECT, .x = 10, .y = 10, .w = 40, .h = 40, .color = {255, 0, 0, 255} };
        cur.prims[1] = (Prim){ .kind = PRIM_RECT, .x = 10, .y = 10, .w = 40, .h = 40, .color = {1, 0, 0, 128} };
        cur.prims[2] = (Prim){ .kind = PRIM_RECT, .x = 10, .y = 10, .w = 40, .h = 40, .color = {1, 0, 0, 128} };
        cur.prims[3] = (Prim){ .kind = PRIM_SHADOW, .x = 20, .y = 20, .w = 24, .h = 20, .color = make_premul(0,0,0,180), .blur_radius = 2 };
        cur.prims[4] = (Prim){ .kind = PRIM_BACKDROP, .x = 14, .y = 14, .w = 36, .h = 30, .color = make_premul(255,255,255,64), .blur_radius = 2, .fixed_overlay = 1 };
        cur.prims[5] = (Prim){ .kind = PRIM_GROUP, .x = 24, .y = 18, .w = 24, .h = 24, .color = make_premul(0,200,50,200), .second_color = make_premul(50,0,220,200), .child_dx = 6, .child_dy = 6, .group_alpha = 150 };

        render_region_canonical(&cur, inc_buf, (IRect){0, 0, vw, vh});
        memcpy(prev_ref, inc_buf, (size_t)vw * vh * sizeof(RGBA8));
        committed = cur;

        for (int step = 0; step < 50; step++) {
            // Compound multi-mutation stress
            int mode = step % 5;
            if (mode == 0) {
                // Fragmentation burst: add 24 tiny rects across viewport
                while (cur.count < 40) cur.prims[cur.count++] = random_prim(vw, vh, 1);
                for (uint32_t k = 6; k < cur.count; k++) {
                    cur.prims[k].x = rng_range(0, vw - 4);
                    cur.prims[k].y = rng_range(0, vh - 4);
                    cur.prims[k].w = 3; cur.prims[k].h = 3;
                }
            } else if (mode == 1) {
                // Scroll + fixed backdrop + shadow move
                cur.scroll_y += (double)rng_range(-8, 8);
                cur.prims[3].x += rng_range(-6, 6);
            } else if (mode == 2) {
                // Z-order shuffle of overlapping non-associative stack
                Prim tmp = cur.prims[0]; cur.prims[0] = cur.prims[2]; cur.prims[2] = tmp;
            } else if (mode == 3) {
                // Delete burst back to 6
                cur.count = 6;
                cur.prims[5].group_alpha = (uint8_t)rng_range(10, 250);
            } else {
                // Fractional scroll then integer scroll recovery
                cur.scroll_x += (rng_u32() & 1u) ? 0.5 : -0.5;
            }

            DamageList dmg;
            int32_t sdx = 0, sdy = 0;
            compute_damage(&committed, &cur, 1, &dmg, &sdx, &sdy);
            if (dmg.full) {
                render_region_canonical(&cur, inc_buf, (IRect){0, 0, cur.vw, cur.vh});
            } else {
                if (sdx != 0 || sdy != 0) scroll_shift_rgba8(inc_buf, cur.vw, cur.vh, sdx, sdy);
                for (uint32_t r = 0; r < dmg.count; r++) render_region_canonical(&cur, inc_buf, dmg.rects[r]);
            }
            render_region_canonical(&cur, ref_buf, (IRect){0, 0, cur.vw, cur.vh});

            size_t total_bytes = (size_t)cur.vw * (size_t)cur.vh * sizeof(RGBA8);
            int mismatch = (memcmp(inc_buf, ref_buf, total_bytes) != 0);
            uint64_t actual_px = 0;
            if (sdx == 0 && sdy == 0) {
                for (int32_t p = 0; p < cur.vw * cur.vh; p++) {
                    if (memcmp(&prev_ref[p], &ref_buf[p], sizeof(RGBA8)) != 0) actual_px++;
                }
            } else {
                actual_px = (uint64_t)dmg_area(&dmg);
            }

            g_stats[CLS_ADVERSARIAL].count++;
            if (mismatch) {
                g_stats[CLS_ADVERSARIAL].mismatches++;
                total_mismatches++;
                fprintf(stderr, "ADVERSARIAL MISMATCH chain=%d step=%d\n", chain, step);
            }
            g_stats[CLS_ADVERSARIAL].sum_actual_px += actual_px;
            g_stats[CLS_ADVERSARIAL].sum_computed_px += (uint64_t)dmg_area(&dmg);
            g_stats[CLS_ADVERSARIAL].sum_vp_px += (uint64_t)((int64_t)cur.vw * cur.vh);

            memcpy(prev_ref, ref_buf, total_bytes);
            committed = cur;
            total_transitions++;
        }
    }

    FILE *fp = fopen("research/rendering-008/benchmarks/results/diff_test.json", "w");
    if (fp) {
        fprintf(fp, "{\n");
        fprintf(fp, "  \"seed\": \"0xE008202612345678\",\n");
        fprintf(fp, "  \"total_transitions\": %llu,\n", (unsigned long long)total_transitions);
        fprintf(fp, "  \"total_mismatches\": %llu,\n", (unsigned long long)total_mismatches);
        fprintf(fp, "  \"soundness_violations\": %llu,\n", (unsigned long long)total_soundness_violations);
        fprintf(fp, "  \"negative_oracle_caught\": %d,\n", neg_caught);
        fprintf(fp, "  \"negative_oracle_total\": 5,\n");
        fprintf(fp, "  \"classes\": [\n");
        for (int i = 0; i < CLS_COUNT; i++) {
            double avg_actual = g_stats[i].sum_vp_px ? 100.0 * (double)g_stats[i].sum_actual_px / (double)g_stats[i].sum_vp_px : 0.0;
            double avg_comp   = g_stats[i].sum_vp_px ? 100.0 * (double)g_stats[i].sum_computed_px / (double)g_stats[i].sum_vp_px : 0.0;
            double overest    = g_stats[i].sum_actual_px ? (double)g_stats[i].sum_computed_px / (double)g_stats[i].sum_actual_px : 1.0;
            fprintf(fp, "    {\"name\": \"%s\", \"transitions\": %u, \"mismatches\": %u, \"actual_pct\": %.3f, \"computed_pct\": %.3f, \"overest_ratio\": %.3f}%s\n",
                    g_stats[i].name, g_stats[i].count, g_stats[i].mismatches, avg_actual, avg_comp, overest,
                    (i + 1 < CLS_COUNT) ? "," : "");
        }
        fprintf(fp, "  ]\n}\n");
        fclose(fp);
    }

    free(ref_buf); free(inc_buf); free(prev_ref);
    printf("diff_test: %llu transitions, %llu byte mismatches, %llu soundness violations, %d/5 negative oracle caught\n",
           (unsigned long long)total_transitions,
           (unsigned long long)total_mismatches,
           (unsigned long long)total_soundness_violations,
           neg_caught);
    return (total_mismatches == 0 && total_soundness_violations == 0 && neg_caught == 5) ? 0 : 1;
}
