// ============================================================================
// src/render/compositing/scc_compiler.c — Transient Spatial Compositing Compiler implementation
// ============================================================================
//
// WHY
//   Lowers Hokka's Scene IR into a bounded compositing program with spatial
//   dependency analysis (tight bounds, overlap test, legal opacity flattening,
//   opaque culling) and selects Direct / Fused / Materialized execution [M:Y5].
//
// WHAT
//   Implements scc_compile_scene() (AoS SceneItem_g) and scc_compile_soa()
//   (SoA ablation) sharing one uniform lowering core.
//
// WHERE
//   host/scc_metal.m / tests ──calls──▶ host/scc_compiler.c
//
// MONOGRAPH   [M:Y5] [M:Y8] [M:0.5.2§10b]
// ============================================================================

#include <math.h>
#include <string.h>

#include "hokka_core.h"
#include "render/compositing/scc_compiler.h"

#define SCENE_RECT        1
#define SCENE_TEXT        2
#define SCENE_IMAGE       3
#define SCENE_GROUP_BEGIN 4
#define SCENE_GROUP_END   5

typedef struct {
    uint32_t begin_op_idx;
    uint32_t first_child_op;
    float    opacity;
    int      has_overlap;
    int      has_nested_group;
    int      leaf_count;
} GroupFrame;

// Converts sRGB 0..1 channel to linear 0..1? Note: for exact parity with CSS/CG sRGB
// or linear float32, we unpack ARGB u32 into premultiplied float4.
static void unpack_argb_premul(uint32_t argb, float *r, float *g, float *b, float *a) {
    float fa = (float)((argb >> 24) & 0xFFu) / 255.0f;
    float fr = (float)((argb >> 16) & 0xFFu) / 255.0f;
    float fg = (float)((argb >> 8) & 0xFFu) / 255.0f;
    float fb = (float)(argb & 0xFFu) / 255.0f;
    *r = fr * fa;
    *g = fg * fa;
    *b = fb * fa;
    *a = fa;
}

// True if two axis-aligned rects overlap with positive area.
static int rects_overlap(float ax, float ay, float aw, float ah,
                         float bx, float by, float bw, float bh) {
    return (ax < bx + bw) && (ax + aw > bx) && (ay < by + bh) && (ay + ah > by);
}

typedef struct {
    uint8_t  kind;
    float    x, y, w, h;
    float    radius;
    float    opacity;
    uint32_t color;
    float    clip_x, clip_y, clip_w, clip_h;
} RawItem;

// Uniform lowering step shared by AoS and SoA frontends.
static void push_raw_item(SccPlan *plan, GroupFrame *stack, int *sp, int *skip_depth,
                          const RawItem *it, float vw, float vh, float scroll_y) {
    if (it->kind == SCENE_GROUP_BEGIN) {
        if (*skip_depth > 0) { (*skip_depth)++; return; }
        float y = it->y - scroll_y;
        if (it->opacity <= 0.0f || y + it->h < -4.0f || y > vh + 4.0f) {
            (*skip_depth) = 1;
            plan->culled_count++;
            return;
        }
        if (*sp >= SCC_MAX_DEPTH) {
            plan->has_unsupported = 1;
            plan->fallback_reason = 3;
            return;
        }
        if (plan->op_count + 2 > SCC_MAX_OPS) {
            plan->has_unsupported = 1;
            plan->fallback_reason = 4;
            return;
        }
        if (*sp > 0) stack[*sp - 1].has_nested_group = 1;
        uint32_t idx = plan->op_count++;
        SccOp *op = &plan->ops[idx];
        memset(op, 0, sizeof(*op));
        op->kind = SCC_OP_GROUP_BEGIN;
        op->x = it->x; op->y = y; op->w = it->w; op->h = it->h;
        op->opacity = it->opacity;
        stack[*sp].begin_op_idx = idx;
        stack[*sp].first_child_op = plan->op_count;
        stack[*sp].opacity = it->opacity;
        stack[*sp].has_overlap = 0;
        stack[*sp].has_nested_group = 0;
        stack[*sp].leaf_count = 0;
        (*sp)++;
        if ((uint32_t)(*sp) > plan->max_depth) plan->max_depth = (uint32_t)(*sp);
        return;
    }

    if (it->kind == SCENE_GROUP_END) {
        if (*skip_depth > 0) { (*skip_depth)--; return; }
        if (*sp <= 0) return;
        (*sp)--;
        GroupFrame f = stack[*sp];
        // Legal opacity flattening: only when no nested group AND (<=1 leaf OR disjoint leaves).
        if (!f.has_nested_group && (f.leaf_count <= 1 || !f.has_overlap)) {
            for (uint32_t k = f.first_child_op; k < plan->op_count; k++) {
                plan->ops[k].r *= f.opacity;
                plan->ops[k].g *= f.opacity;
                plan->ops[k].b *= f.opacity;
                plan->ops[k].a *= f.opacity;
            }
            // Remove GROUP_BEGIN by shifting children left by 1.
            for (uint32_t k = f.begin_op_idx; k + 1 < plan->op_count; k++) {
                plan->ops[k] = plan->ops[k + 1];
            }
            plan->op_count--;
            plan->flattened_count++;
            return;
        }
        if (plan->op_count >= SCC_MAX_OPS) {
            plan->has_unsupported = 1;
            plan->fallback_reason = 4;
            return;
        }
        uint32_t end_idx = plan->op_count++;
        SccOp *eop = &plan->ops[end_idx];
        memset(eop, 0, sizeof(*eop));
        eop->kind = SCC_OP_GROUP_END;
        eop->match_idx = f.begin_op_idx;
        plan->ops[f.begin_op_idx].match_idx = end_idx;
        plan->group_count++;
        return;
    }

    if (*skip_depth > 0) return;

    // Viewport and empty-clip culling
    if ((it->clip_w >= 0.0f && it->clip_w <= 0.0f) ||
        (it->clip_h >= 0.0f && it->clip_h <= 0.0f)) {
        plan->culled_count++;
        return;
    }
    float y = it->y - scroll_y;
    if (y + it->h < -4.0f || y > vh + 4.0f || it->x + it->w < -4.0f || it->x > vw + 4.0f) {
        plan->culled_count++;
        return;
    }

    if (it->kind != SCENE_RECT) {
        plan->has_unsupported = 1;
        if (plan->fallback_reason == 0) plan->fallback_reason = 2;
        return;
    }
    if (plan->op_count >= SCC_MAX_OPS) {
        plan->has_unsupported = 1;
        if (plan->fallback_reason == 0) plan->fallback_reason = 4;
        return;
    }

    // Check overlap against existing siblings in current group
    if (*sp > 0) {
        GroupFrame *top = &stack[*sp - 1];
        if (!top->has_overlap) {
            for (uint32_t k = top->first_child_op; k < plan->op_count; k++) {
                if (plan->ops[k].kind == SCC_OP_RECT &&
                    rects_overlap(it->x, y, it->w, it->h,
                                  plan->ops[k].x, plan->ops[k].y, plan->ops[k].w, plan->ops[k].h)) {
                    top->has_overlap = 1;
                    break;
                }
            }
        }
        top->leaf_count++;
    }

    SccOp *op = &plan->ops[plan->op_count++];
    memset(op, 0, sizeof(*op));
    op->kind = SCC_OP_RECT;
    op->x = it->x; op->y = y; op->w = it->w; op->h = it->h;
    op->radius = it->radius;
    op->opacity = 1.0f;
    unpack_argb_premul(it->color, &op->r, &op->g, &op->b, &op->a);
    if (it->clip_w >= 0.0f && it->clip_h >= 0.0f) {
        op->flags = 1;
        op->clip_x = it->clip_x;
        op->clip_y = it->clip_y - scroll_y;
        op->clip_w = it->clip_w;
        op->clip_h = it->clip_h;
    }
}

static void finalize_plan(SccPlan *plan, int enable_fusion) {
    if (plan->group_count == 0 && !plan->has_unsupported) {
        plan->mode = SCC_EXEC_DIRECT;
    } else if (enable_fusion && !plan->has_unsupported) {
        plan->mode = SCC_EXEC_FUSED;
    } else {
        plan->mode = SCC_EXEC_MATERIALIZED;
        if (!enable_fusion && plan->fallback_reason == 0) plan->fallback_reason = 1;
    }
}

int scc_compile_scene(SccPlan *plan, float vw, float vh, float scroll_y, int enable_fusion) {
    if (!plan) return 0;
    memset(plan, 0, sizeof(*plan));
    uint32_t bg = hokka_canvas_bg_color();
    plan->canvas_bg_argb = ((bg >> 24) == 0) ? 0xFFFFFFFFu : bg;

    GroupFrame stack[SCC_MAX_DEPTH];
    int sp = 0;
    int skip_depth = 0;
    uint32_t count = hokka_scene_count();
    for (uint32_t i = 0; i < count; i++) {
        SceneItem_g g = hokka_scene_item(i);
        RawItem it = {
            .kind = g.kind_g,
            .x = g.x_g, .y = g.y_g, .w = g.w_g, .h = g.h_g,
            .radius = g.radius_g, .opacity = g.opacity_g,
            .color = g.color_g,
            .clip_x = g.clip_x_g, .clip_y = g.clip_y_g, .clip_w = g.clip_w_g, .clip_h = g.clip_h_g,
        };
        push_raw_item(plan, stack, &sp, &skip_depth, &it, vw, vh, scroll_y);
    }
    finalize_plan(plan, enable_fusion);
    return 1;
}

int scc_compile_soa(SccPlan *plan, const SccSoAScene *soa, float vw, float vh, float scroll_y, int enable_fusion) {
    if (!plan || !soa) return 0;
    memset(plan, 0, sizeof(*plan));
    plan->canvas_bg_argb = soa->canvas_bg_argb ? soa->canvas_bg_argb : 0xFFFFFFFFu;

    GroupFrame stack[SCC_MAX_DEPTH];
    int sp = 0;
    int skip_depth = 0;
    for (uint32_t i = 0; i < soa->count; i++) {
        RawItem it = {
            .kind = soa->kind[i],
            .x = soa->x[i], .y = soa->y[i], .w = soa->w[i], .h = soa->h[i],
            .radius = soa->radius[i], .opacity = soa->opacity[i],
            .color = soa->color[i],
            .clip_x = soa->clip_x[i], .clip_y = soa->clip_y[i],
            .clip_w = soa->clip_w[i], .clip_h = soa->clip_h[i],
        };
        push_raw_item(plan, stack, &sp, &skip_depth, &it, vw, vh, scroll_y);
    }
    finalize_plan(plan, enable_fusion);
    return 1;
}
