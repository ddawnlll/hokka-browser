// ============================================================================
// src/render/compositing/ar_scc.c — Algebraically Reduced Spatial Compositing Compiler (AR-SCC)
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
#include <time.h>

#include "render/compositing/ar_scc.h"
#include "hokka_core.h"

static double now_wall_us(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1e6 + (double)ts.tv_nsec * 1e-3;
}

static double now_cpu_us(void) {
    struct timespec ts;
    clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ts);
    return (double)ts.tv_sec * 1e6 + (double)ts.tv_nsec * 1e-3;
}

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
    double t_wall0 = now_wall_us();
    double t_cpu0  = now_cpu_us();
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
            plan->eligible_group_count++;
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
                    if ((plan->ops[k].kind == AR_SCC_OP_GROUP_BEGIN ||
                         plan->ops[k].kind == AR_SCC_OP_GROUP_END) &&
                        plan->ops[k].match_idx > f.begin_op_idx) {
                        plan->ops[k].match_idx--;
                    }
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
                    if ((plan->ops[k].kind == AR_SCC_OP_GROUP_BEGIN ||
                         plan->ops[k].kind == AR_SCC_OP_GROUP_END) &&
                        plan->ops[k].match_idx > f.begin_op_idx) {
                        plan->ops[k].match_idx--;
                    }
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
            if (g.kind_g == SCENE_TEXT) plan->unsupported_text_count++;
            else if (g.kind_g == SCENE_IMAGE) plan->unsupported_image_count++;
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
    plan->compile_wall_us = now_wall_us() - t_wall0;
    plan->compile_cpu_us  = now_cpu_us() - t_cpu0;
    return 1;
}

// ============================================================================
// Bounded Retained Spatial Band Cache (Config D, I1/I3/I5/I9)
// ============================================================================

static uint64_t compute_scene_signature(uint32_t count) {
    uint64_t h = 14695981039346656037ULL;
    h ^= (uint64_t)count;
    h *= 1099511628211ULL;
    h ^= (uint64_t)hokka_canvas_bg_color();
    h *= 1099511628211ULL;
    for (uint32_t i = 0; i < count; i++) {
        SceneItem_g g = hokka_scene_item(i);
        uint32_t bits[12];
        bits[0] = g.kind_g;
        bits[1] = g.color_g;
        memcpy(&bits[2], &g.x_g, 4);
        memcpy(&bits[3], &g.y_g, 4);
        memcpy(&bits[4], &g.w_g, 4);
        memcpy(&bits[5], &g.h_g, 4);
        memcpy(&bits[6], &g.opacity_g, 4);
        memcpy(&bits[7], &g.radius_g, 4);
        memcpy(&bits[8], &g.clip_x_g, 4);
        memcpy(&bits[9], &g.clip_y_g, 4);
        memcpy(&bits[10], &g.clip_w_g, 4);
        memcpy(&bits[11], &g.clip_h_g, 4);
        for (int k = 0; k < 12; k++) {
            h ^= (uint64_t)bits[k];
            h *= 1099511628211ULL;
        }
    }
    return h;
}

void ar_scc_cache_init(ArSccBandCache *c, uint64_t budget_bytes) {
    if (!c) return;
    memset(c, 0, sizeof(*c));
    c->budget_bytes = budget_bytes;
}

void ar_scc_cache_clear(ArSccBandCache *c) {
    if (!c) return;
    for (uint32_t i = 0; i < c->entry_count; i++) {
        free(c->entries[i].ops);
        c->entries[i].ops = NULL;
    }
    c->entry_count = 0;
    c->used_bytes = 0;
    c->has_last_viewport = 0;
}

void ar_scc_cache_free(ArSccBandCache *c) {
    ar_scc_cache_clear(c);
}

static void evict_lru_band(ArSccBandCache *c, uint32_t *evictions) {
    if (c->entry_count == 0) return;
    uint32_t victim = 0;
    for (uint32_t i = 1; i < c->entry_count; i++) {
        if (c->entries[i].lru_tick < c->entries[victim].lru_tick) {
            victim = i;
        }
    }
    uint64_t sz = (uint64_t)c->entries[victim].op_count * sizeof(ArSccOp);
    free(c->entries[victim].ops);
    if (c->used_bytes >= sz) c->used_bytes -= sz;
    else c->used_bytes = 0;
    c->entries[victim] = c->entries[c->entry_count - 1];
    c->entry_count--;
    if (evictions) (*evictions)++;
}

int ar_scc_compile_scene_cached(ArSccBandCache *c, ArSccPlan *plan,
                                float vw, float vh, float scroll_y,
                                uint32_t flags, ArSccPixelFormat target_fmt) {
    if (!plan) return 0;
    if (!c || c->budget_bytes == 0 || !(flags & AR_SCC_RETAINED_CACHE)) {
        return ar_scc_compile_scene(plan, vw, vh, scroll_y, flags, target_fmt);
    }

    double t_wall0 = now_wall_us();
    double t_cpu0  = now_cpu_us();
    memset(plan, 0, sizeof(*plan));
    plan->target_fmt = target_fmt;
    plan->enable_safe_early_exit = (flags & AR_SCC_SAFE_EARLY_EXIT) ? 1u : 0u;
    uint32_t bg = hokka_canvas_bg_color();
    plan->canvas_bg_argb = ((bg >> 24) == 0) ? 0xFFFFFFFFu : bg;

    uint32_t count = hokka_scene_count();
    plan->input_items = count;

    // 1. Dependency validation: invalidate entire band cache if scene, flags, or width changed.
    double t_idx0 = now_wall_us();
    uint64_t sig = compute_scene_signature(count);
    if (sig != c->dep_scene_sig || count != c->dep_scene_count ||
        flags != c->dep_flags || vw != c->dep_vw) {
        ar_scc_cache_clear(c);
        c->dep_scene_sig = sig;
        c->dep_scene_count = count;
        c->dep_flags = flags;
        c->dep_vw = vw;
    }
    double t_idx1 = now_wall_us();
    plan->spatial_index_us = t_idx1 - t_idx0;

    int32_t first_band = (int32_t)floorf(fmaxf(0.0f, scroll_y) / AR_SCC_BAND_HEIGHT);
    int32_t last_band  = (int32_t)floorf(fmaxf(0.0f, scroll_y + vh) / AR_SCC_BAND_HEIGHT);

    // Track newly exposed pixels compared to previous viewport band range.
    if (c->has_last_viewport) {
        int32_t new_bands = 0;
        for (int32_t b = first_band; b <= last_band; b++) {
            if (b < c->last_first_band || b > c->last_last_band) new_bands++;
        }
        plan->newly_visible_px = (uint64_t)((double)new_bands * AR_SCC_BAND_HEIGHT * (double)vw);
    } else {
        plan->newly_visible_px = (uint64_t)((double)vw * (double)vh);
    }
    c->last_first_band = first_band;
    c->last_last_band = last_band;
    c->has_last_viewport = 1;

    ArSccPlan band_plan;
    double lookup_us_acc = 0.0;

    for (int32_t b = first_band; b <= last_band; b++) {
        float band_y0 = (float)b * AR_SCC_BAND_HEIGHT;
        float band_h  = AR_SCC_BAND_HEIGHT;

        double t_lk0 = now_wall_us();
        int found = -1;
        for (uint32_t i = 0; i < c->entry_count; i++) {
            if (c->entries[i].band_id == b) {
                found = (int)i;
                c->entries[i].lru_tick = ++c->lru_clock;
                break;
            }
        }
        lookup_us_acc += (now_wall_us() - t_lk0);

        const ArSccBandEntry *be = NULL;
        ArSccBandEntry temp_entry;
        memset(&temp_entry, 0, sizeof(temp_entry));

        if (found >= 0) {
            plan->cache_hits++;
            be = &c->entries[found];
        } else {
            plan->cache_misses++;
            plan->recomputed_regions++;
            // Compile band in band-local coordinates (scroll_y = band_y0, vh = band_h).
            ar_scc_compile_scene(&band_plan, vw, band_h, band_y0, flags, target_fmt);

            // Convert ops to document-space and intersect clip with [band_y0, band_y0 + band_h]
            // so adjacent bands never double-blend crossing semi-transparent ops.
            for (uint32_t k = 0; k < band_plan.op_count; k++) {
                ArSccOp *op = &band_plan.ops[k];
                op->y += band_y0;
                if (op->kind == AR_SCC_OP_RECT) {
                    float cy0 = band_y0;
                    float cy1 = band_y0 + band_h;
                    float cx0 = 0.0f;
                    float cx1 = vw;
                    if (op->flags & 1u) {
                        op->clip_y += band_y0;
                        if (op->clip_x > cx0) cx0 = op->clip_x;
                        if (op->clip_y > cy0) cy0 = op->clip_y;
                        if (op->clip_x + op->clip_w < cx1) cx1 = op->clip_x + op->clip_w;
                        if (op->clip_y + op->clip_h < cy1) cy1 = op->clip_y + op->clip_h;
                    }
                    op->flags |= 1u;
                    op->clip_x = cx0;
                    op->clip_y = cy0;
                    op->clip_w = fmaxf(0.0f, cx1 - cx0);
                    op->clip_h = fmaxf(0.0f, cy1 - cy0);
                } else if (op->kind == AR_SCC_OP_GROUP_BEGIN) {
                    float gy0 = fmaxf(op->y, band_y0);
                    float gy1 = fminf(op->y + op->h, band_y0 + band_h);
                    op->y = gy0;
                    op->h = fmaxf(0.0f, gy1 - gy0);
                }
            }

            uint64_t need_bytes = (uint64_t)band_plan.op_count * sizeof(ArSccOp);
            if (need_bytes <= c->budget_bytes && !band_plan.has_unsupported) {
                while ((c->used_bytes + need_bytes > c->budget_bytes ||
                        c->entry_count >= AR_SCC_CACHE_MAX_BANDS) &&
                       c->entry_count > 0) {
                    evict_lru_band(c, &plan->cache_evictions);
                }
                ArSccBandEntry *slot = &c->entries[c->entry_count];
                memset(slot, 0, sizeof(*slot));
                slot->band_id = b;
                slot->lru_tick = ++c->lru_clock;
                slot->op_count = band_plan.op_count;
                slot->group_count = band_plan.group_count;
                slot->max_depth = band_plan.max_depth;
                slot->pruned_count = band_plan.pruned_count;
                slot->identity_elim_count = band_plan.identity_elim_count;
                slot->occluded_count = band_plan.occluded_count;
                slot->flattened_count = band_plan.flattened_count;
                slot->folded_count = band_plan.folded_count;
                slot->has_unsupported = band_plan.has_unsupported;
                slot->fallback_reason = band_plan.fallback_reason;
                slot->unsupported_text_count = band_plan.unsupported_text_count;
                slot->unsupported_image_count = band_plan.unsupported_image_count;
                slot->eligible_group_count = band_plan.eligible_group_count;
                if (band_plan.op_count > 0) {
                    slot->ops = (ArSccOp *)malloc(need_bytes);
                    if (slot->ops) {
                        memcpy(slot->ops, band_plan.ops, need_bytes);
                        c->used_bytes += need_bytes;
                    } else {
                        slot->op_count = 0;
                    }
                }
                c->entry_count++;
                be = slot;
            } else {
                temp_entry.band_id = b;
                temp_entry.op_count = band_plan.op_count;
                temp_entry.group_count = band_plan.group_count;
                temp_entry.max_depth = band_plan.max_depth;
                temp_entry.pruned_count = band_plan.pruned_count;
                temp_entry.identity_elim_count = band_plan.identity_elim_count;
                temp_entry.occluded_count = band_plan.occluded_count;
                temp_entry.flattened_count = band_plan.flattened_count;
                temp_entry.folded_count = band_plan.folded_count;
                temp_entry.has_unsupported = band_plan.has_unsupported;
                temp_entry.fallback_reason = band_plan.fallback_reason;
                temp_entry.unsupported_text_count = band_plan.unsupported_text_count;
                temp_entry.unsupported_image_count = band_plan.unsupported_image_count;
                temp_entry.eligible_group_count = band_plan.eligible_group_count;
                temp_entry.ops = band_plan.ops;
                be = &temp_entry;
            }
        }

        if (be->has_unsupported) {
            plan->has_unsupported = 1;
            if (plan->fallback_reason == 0) plan->fallback_reason = be->fallback_reason;
        }
        plan->unsupported_text_count += be->unsupported_text_count;
        plan->unsupported_image_count += be->unsupported_image_count;
        plan->eligible_group_count += be->eligible_group_count;
        plan->group_count += be->group_count;
        if (be->max_depth > plan->max_depth) plan->max_depth = be->max_depth;
        plan->pruned_count += be->pruned_count;
        plan->identity_elim_count += be->identity_elim_count;
        plan->occluded_count += be->occluded_count;
        plan->flattened_count += be->flattened_count;
        plan->folded_count += be->folded_count;

        if (plan->op_count + be->op_count > AR_SCC_MAX_OPS) {
            plan->has_unsupported = 1;
            if (plan->fallback_reason == 0) plan->fallback_reason = 4;
            continue;
        }
        uint32_t base = plan->op_count;
        for (uint32_t k = 0; k < be->op_count; k++) {
            ArSccOp op = be->ops[k];
            op.y -= scroll_y;
            if (op.flags & 1u) op.clip_y -= scroll_y;
            if (op.kind == AR_SCC_OP_GROUP_BEGIN || op.kind == AR_SCC_OP_GROUP_END) {
                op.match_idx += base;
            }
            plan->ops[base + k] = op;
        }
        plan->op_count += be->op_count;
    }

    plan->cache_lookup_us = lookup_us_acc;
    plan->cache_bytes = c->used_bytes;
    plan->mode = select_exec_mode(plan, vw, vh, flags);
    plan->compile_wall_us = now_wall_us() - t_wall0;
    plan->compile_cpu_us  = now_cpu_us() - t_cpu0;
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
