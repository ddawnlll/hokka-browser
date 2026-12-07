// ============================================================================
// host/ar_scc.c — Algebraically Reduced Spatial Compositing Compiler (AR-SCC)
// ============================================================================
//
// WHY
//   Implements conservative, formally grounded algebraic reductions (R1–R9)
//   and an adaptive execution planner over Hokka's persistent Scene IR [M:Y5].
//
// WHAT
//   1. ar_scc_compile_scene(): lowers SceneItem_g into ArSccPlan with
//      independent ablation flags for R1–R8 and R6 adaptive selection.
//   2. ar_scc_tree_*(): balanced monoid reduction tree (R9) with O(log N)
//      leaf updates preserving exact paint order.
//
// WHERE
//   macos/wgpu_renderer.m / research/rendering-003/ ──calls──▶ host/ar_scc.c
//
// MONOGRAPH   [M:Y5] [M:Y8] [M:I3] [M:I6] [M:I8] [M:I9] [M:I10] [M:0.5.2§10b]
// ============================================================================

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "ar_scc.h"
#include "hokka_core.h"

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
    int      child_group_count;
} GroupFrame;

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

static int rects_overlap(float ax, float ay, float aw, float ah,
                         float bx, float by, float bw, float bh) {
    return (ax < bx + bw) && (ax + aw > bx) && (ay < by + bh) && (ay + ah > by);
}

// Conservative check: true iff `front` completely covers `back` with tau == 0 everywhere on `back`.
static int rect_fully_occludes(const ArSccOp *front, const ArSccOp *back) {
    if (front->kind != AR_SCC_OP_RECT || back->kind != AR_SCC_OP_RECT) return 0;
    if (front->a < 1.0f || front->radius > 0.0f) return 0; // tau must be exact 0
    // Effective covered rect of `front` is intersected with its clip if clipped.
    float fx0 = front->x, fy0 = front->y, fx1 = front->x + front->w, fy1 = front->y + front->h;
    if (front->flags & 1u) {
        if (front->clip_x > fx0) fx0 = front->clip_x;
        if (front->clip_y > fy0) fy0 = front->clip_y;
        if (front->clip_x + front->clip_w < fx1) fx1 = front->clip_x + front->clip_w;
        if (front->clip_y + front->clip_h < fy1) fy1 = front->clip_y + front->clip_h;
    }
    return fx0 <= back->x && fy0 <= back->y &&
           fx1 >= back->x + back->w && fy1 >= back->y + back->h;
}

// Conservative check: true iff two adjacent rects have identical geometry, radius==0, and clip.
static int rects_exact_same_geom(const ArSccOp *a, const ArSccOp *b) {
    if (a->kind != AR_SCC_OP_RECT || b->kind != AR_SCC_OP_RECT) return 0;
    if (a->radius > 0.0f || b->radius > 0.0f) return 0;
    if (a->flags != b->flags) return 0;
    if (a->x != b->x || a->y != b->y || a->w != b->w || a->h != b->h) return 0;
    if (a->flags & 1u) {
        if (a->clip_x != b->clip_x || a->clip_y != b->clip_y ||
            a->clip_w != b->clip_w || a->clip_h != b->clip_h) return 0;
    }
    return 1;
}

// Selects execution mode using conservative cost model (R6).
static ArSccExecMode select_exec_mode(const ArSccPlan *plan, float vw, float vh, uint32_t flags) {
    if (plan->group_count == 0 && !plan->has_unsupported) {
        return AR_SCC_EXEC_DIRECT;
    }
    if (plan->has_unsupported) {
        return AR_SCC_EXEC_MATERIALIZED;
    }
    if (!(flags & AR_SCC_ADAPTIVE_PLANNER)) {
        return (flags & AR_SCC_FUSION) ? AR_SCC_EXEC_FUSED : AR_SCC_EXEC_MATERIALIZED;
    }
    if ((flags & AR_SCC_PARAMETRIC) && plan->dynamic_param_count == 1) {
        return AR_SCC_EXEC_PARAMETRIC_KV;
    }
    float px = vw * vh;
    // Exp 002/003 finding: 8-bit SDR at <=1280x800 fits in Apple Silicon SLC,
    // where multipass beats float32 fused ALU by 2.4x–3.2x.
    if (plan->target_fmt == AR_SCC_FMT_RGBA8 && px <= 1280.0f * 800.0f && plan->group_count <= 8) {
        return AR_SCC_EXEC_MATERIALIZED;
    }
    // Shallow depth with moderate ops can use TBDR tile-local fragment pass.
    if (plan->max_depth <= 4 && plan->op_count <= 64 && plan->target_fmt != AR_SCC_FMT_RGBA32F) {
        return AR_SCC_EXEC_TILE_LOCAL;
    }
    return (flags & AR_SCC_FUSION) ? AR_SCC_EXEC_FUSED : AR_SCC_EXEC_MATERIALIZED;
}

int ar_scc_compile_scene(ArSccPlan *plan, float vw, float vh, float scroll_y,
                         uint32_t flags, ArSccPixelFormat target_fmt) {
    if (!plan) return 0;
    memset(plan, 0, sizeof(*plan));
    plan->target_fmt = target_fmt;
    plan->enable_safe_early_exit = (flags & AR_SCC_SAFE_EARLY_EXIT) ? 1u : 0u;
    uint32_t bg = hokka_canvas_bg_color();
    plan->canvas_bg_argb = ((bg >> 24) == 0) ? 0xFFFFFFFFu : bg;

    GroupFrame stack[AR_SCC_MAX_DEPTH];
    int sp = 0;
    int skip_depth = 0;
    uint32_t count = hokka_scene_count();
    plan->input_items = count;

    for (uint32_t i = 0; i < count; i++) {
        SceneItem_g g = hokka_scene_item(i);

        if (g.kind_g == SCENE_GROUP_BEGIN) {
            if (skip_depth > 0) { skip_depth++; continue; }
            float y = g.y_g - scroll_y;

            // R1: offscreen group pruning
            if ((flags & AR_SCC_SPATIAL_PRUNE) && (y + g.h_g < -4.0f || y > vh + 4.0f)) {
                skip_depth = 1;
                plan->pruned_count++;
                continue;
            }
            // R2: G_0(X) = I
            if ((flags & AR_SCC_IDENTITY_ELIM) && g.opacity_g <= 0.0f) {
                skip_depth = 1;
                plan->identity_elim_count++;
                continue;
            }
            if (sp >= AR_SCC_MAX_DEPTH) {
                plan->has_unsupported = 1;
                plan->fallback_reason = 3;
                continue;
            }
            if (plan->op_count + 2 > AR_SCC_MAX_OPS) {
                plan->has_unsupported = 1;
                plan->fallback_reason = 4;
                continue;
            }
            if (sp > 0) {
                stack[sp - 1].has_nested_group = 1;
                stack[sp - 1].child_group_count++;
            }
            uint32_t idx = plan->op_count++;
            ArSccOp *op = &plan->ops[idx];
            memset(op, 0, sizeof(*op));
            op->kind = AR_SCC_OP_GROUP_BEGIN;
            op->x = g.x_g; op->y = y; op->w = g.w_g; op->h = g.h_g;
            op->opacity = g.opacity_g;

            stack[sp].begin_op_idx = idx;
            stack[sp].first_child_op = plan->op_count;
            stack[sp].opacity = g.opacity_g;
            stack[sp].has_overlap = 0;
            stack[sp].has_nested_group = 0;
            stack[sp].leaf_count = 0;
            stack[sp].child_group_count = 0;
            sp++;
            if ((uint32_t)sp > plan->max_depth) plan->max_depth = (uint32_t)sp;
            continue;
        }

        if (g.kind_g == SCENE_GROUP_END) {
            if (skip_depth > 0) { skip_depth--; continue; }
            if (sp <= 0) continue;
            sp--;
            GroupFrame f = stack[sp];

            // R2: G_1(X) = X
            if ((flags & AR_SCC_IDENTITY_ELIM) && f.opacity >= 1.0f) {
                for (uint32_t k = f.begin_op_idx; k + 1 < plan->op_count; k++) {
                    plan->ops[k] = plan->ops[k + 1];
                }
                plan->op_count--;
                plan->identity_elim_count++;
                continue;
            }

            // R4a: Nested single-child group opacity reduction G_a(G_b(X)) = G_{a*b}(X)
            if ((flags & AR_SCC_LEGAL_FLATTEN) && f.leaf_count == 0 && f.child_group_count == 1 &&
                f.begin_op_idx + 1 < plan->op_count &&
                plan->ops[f.begin_op_idx + 1].kind == AR_SCC_OP_GROUP_BEGIN &&
                plan->ops[f.begin_op_idx + 1].match_idx == plan->op_count - 1) {
                plan->ops[f.begin_op_idx + 1].opacity *= f.opacity;
                for (uint32_t k = f.begin_op_idx; k + 1 < plan->op_count; k++) {
                    plan->ops[k] = plan->ops[k + 1];
                }
                plan->op_count--;
                // Fix match_idx of inner group
                uint32_t inner_begin = f.begin_op_idx;
                uint32_t inner_end = plan->op_count - 1;
                plan->ops[inner_begin].match_idx = inner_end;
                plan->ops[inner_end].match_idx = inner_begin;
                plan->flattened_count++;
                continue;
            }

            // R4b: Disjoint / single-leaf legal opacity flattening
            if ((flags & AR_SCC_LEGAL_FLATTEN) && !f.has_nested_group &&
                (f.leaf_count <= 1 || !f.has_overlap)) {
                for (uint32_t k = f.first_child_op; k < plan->op_count; k++) {
                    plan->ops[k].r *= f.opacity;
                    plan->ops[k].g *= f.opacity;
                    plan->ops[k].b *= f.opacity;
                    plan->ops[k].a *= f.opacity;
                }
                for (uint32_t k = f.begin_op_idx; k + 1 < plan->op_count; k++) {
                    plan->ops[k] = plan->ops[k + 1];
                }
                plan->op_count--;
                plan->flattened_count++;
                continue;
            }

            if (plan->op_count >= AR_SCC_MAX_OPS) {
                plan->has_unsupported = 1;
                plan->fallback_reason = 4;
                continue;
            }
            uint32_t end_idx = plan->op_count++;
            ArSccOp *eop = &plan->ops[end_idx];
            memset(eop, 0, sizeof(*eop));
            eop->kind = AR_SCC_OP_GROUP_END;
            eop->match_idx = f.begin_op_idx;
            plan->ops[f.begin_op_idx].match_idx = end_idx;
            plan->group_count++;
            continue;
        }

        if (skip_depth > 0) continue;

        float y = g.y_g - scroll_y;
        // R1: Spatial pruning (empty clip, zero size, offscreen)
        if (flags & AR_SCC_SPATIAL_PRUNE) {
            if ((g.clip_w_g >= 0.0f && g.clip_w_g <= 0.0f) ||
                (g.clip_h_g >= 0.0f && g.clip_h_g <= 0.0f) ||
                g.w_g <= 0.0f || g.h_g <= 0.0f ||
                y + g.h_g < -4.0f || y > vh + 4.0f || g.x_g + g.w_g < -4.0f || g.x_g > vw + 4.0f) {
                plan->pruned_count++;
                continue;
            }
        }

        if (g.kind_g != SCENE_RECT) {
            plan->has_unsupported = 1;
            if (plan->fallback_reason == 0) plan->fallback_reason = 2;
            continue;
        }

        ArSccOp cur;
        memset(&cur, 0, sizeof(cur));
        cur.kind = AR_SCC_OP_RECT;
        cur.x = g.x_g; cur.y = y; cur.w = g.w_g; cur.h = g.h_g;
        cur.radius = g.radius_g;
        cur.opacity = 1.0f;
        unpack_argb_premul(g.color_g, &cur.r, &cur.g, &cur.b, &cur.a);
        if (g.clip_w_g >= 0.0f && g.clip_h_g >= 0.0f) {
            cur.flags = 1;
            cur.clip_x = g.clip_x_g;
            cur.clip_y = g.clip_y_g - scroll_y;
            cur.clip_w = g.clip_w_g;
            cur.clip_h = g.clip_h_g;
        }

        // R2: Identity elimination (transparent rect)
        if ((flags & AR_SCC_IDENTITY_ELIM) && cur.a <= 0.0f) {
            plan->identity_elim_count++;
            continue;
        }

        // Scope start for intra-group occlusion & folding (do not cross GROUP_BEGIN/END)
        uint32_t scope_start = (sp > 0) ? stack[sp - 1].first_child_op : 0u;
        // Find last GROUP_END in current scope so we don't fold/occlude across a group boundary
        uint32_t safe_start = scope_start;
        for (uint32_t k = plan->op_count; k > scope_start; k--) {
            if (plan->ops[k - 1].kind != AR_SCC_OP_RECT) {
                safe_start = k;
                break;
            }
        }

        // R5: Constant folding of adjacent identical-geometry rects (front = cur over back = prev)
        if ((flags & AR_SCC_CONST_FOLD) && plan->op_count > safe_start) {
            ArSccOp *prev = &plan->ops[plan->op_count - 1];
            if (rects_exact_same_geom(&cur, prev)) {
                float inv = 1.0f - cur.a;
                prev->r = cur.r + inv * prev->r;
                prev->g = cur.g + inv * prev->g;
                prev->b = cur.b + inv * prev->b;
                prev->a = cur.a + inv * prev->a;
                plan->folded_count++;
                continue;
            }
        }

        // R3: Exact occlusion culling of earlier rects in [safe_start..op_count)
        if (flags & AR_SCC_EXACT_OCCLUSION) {
            uint32_t widx = safe_start;
            for (uint32_t k = safe_start; k < plan->op_count; k++) {
                if (rect_fully_occludes(&cur, &plan->ops[k])) {
                    plan->occluded_count++;
                    continue;
                }
                if (widx != k) plan->ops[widx] = plan->ops[k];
                widx++;
            }
            plan->op_count = widx;
        }

        if (plan->op_count >= AR_SCC_MAX_OPS) {
            plan->has_unsupported = 1;
            if (plan->fallback_reason == 0) plan->fallback_reason = 4;
            continue;
        }

        if (sp > 0) {
            GroupFrame *top = &stack[sp - 1];
            if (!top->has_overlap) {
                for (uint32_t k = top->first_child_op; k < plan->op_count; k++) {
                    if (plan->ops[k].kind == AR_SCC_OP_RECT &&
                        rects_overlap(cur.x, cur.y, cur.w, cur.h,
                                      plan->ops[k].x, plan->ops[k].y, plan->ops[k].w, plan->ops[k].h)) {
                        top->has_overlap = 1;
                        plan->has_overlap = 1;
                        break;
                    }
                }
            }
            top->leaf_count++;
        }

        plan->ops[plan->op_count++] = cur;
    }

    plan->mode = select_exec_mode(plan, vw, vh, flags);
    if (plan->mode == AR_SCC_EXEC_MATERIALIZED && !(flags & AR_SCC_FUSION) && plan->fallback_reason == 0) {
        plan->fallback_reason = 1;
    }
    return 1;
}

// ============================================================================
// R9: Incremental Monoid Reduction Tree
// ============================================================================

static ArSccTransfer compose_transfer(ArSccTransfer front, ArSccTransfer back) {
    ArSccTransfer out;
    out.r = front.r + front.tau * back.r;
    out.g = front.g + front.tau * back.g;
    out.b = front.b + front.tau * back.b;
    out.tau = front.tau * back.tau;
    return out;
}

int ar_scc_tree_init(ArSccMonoidTree *tree, const ArSccTransfer *leaves, uint32_t n) {
    if (!tree || n == 0) return 0;
    uint32_t cap = 1;
    while (cap < n) cap <<= 1;
    tree->nodes = (ArSccTransfer *)calloc(2u * cap, sizeof(ArSccTransfer));
    if (!tree->nodes) return 0;
    tree->n = n;
    tree->cap = cap;
    tree->last_recombinations = 0;

    ArSccTransfer id = { 0.0f, 0.0f, 0.0f, 1.0f };
    for (uint32_t i = 0; i < cap; i++) {
        tree->nodes[cap + i] = (i < n && leaves) ? leaves[i] : id;
    }
    for (uint32_t i = cap - 1; i >= 1; i--) {
        tree->nodes[i] = compose_transfer(tree->nodes[2u * i], tree->nodes[2u * i + 1u]);
    }
    return 1;
}

void ar_scc_tree_free(ArSccMonoidTree *tree) {
    if (!tree) return;
    free(tree->nodes);
    tree->nodes = NULL;
    tree->n = 0;
    tree->cap = 0;
}

void ar_scc_tree_update(ArSccMonoidTree *tree, uint32_t idx, ArSccTransfer val) {
    if (!tree || !tree->nodes || idx >= tree->n) return;
    uint32_t pos = tree->cap + idx;
    tree->nodes[pos] = val;
    uint32_t steps = 0;
    while (pos > 1) {
        pos >>= 1;
        tree->nodes[pos] = compose_transfer(tree->nodes[2u * pos], tree->nodes[2u * pos + 1u]);
        steps++;
    }
    tree->last_recombinations = steps;
}

ArSccTransfer ar_scc_tree_root(const ArSccMonoidTree *tree) {
    ArSccTransfer id = { 0.0f, 0.0f, 0.0f, 1.0f };
    if (!tree || !tree->nodes) return id;
    return tree->nodes[1];
}
