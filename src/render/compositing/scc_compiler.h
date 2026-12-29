// ============================================================================
// src/render/compositing/scc_compiler.h — Transient Spatial Compositing Compiler over Scene IR
// ============================================================================
//
// WHY
//   Compiles Hokka's persistent Scene IR into a transient, bounded compositing
//   program (Direct / Fused / Materialized) without introducing a second
//   persistent display list [M:Y5] or violating one-way host flow [M:Y8].
//
// WHAT
//   1. Spatial Dependency Analysis: tight group bounds, overlap detection,
//      legal opacity flattening (single-leaf or disjoint children only),
//      opaque culling, and feature/cost fallback classification.
//   2. Transient Compositing Program: bounded array of SccOp instructions
//      executed either pixel-locally (Fused) or via tight-bounds multipass
//      with ping-pong scratch reuse (Materialized).
//
// WHERE
//   host/scc_metal.m (or tests) ──calls──▶ host/scc_compiler.c
//                                             └──reads──▶ hokka_core.h
//
// INVARIANTS
//   - Transient per-frame plan; never persisted across frames [M:Y5].
//   - Never flattens overlapping children inside an opacity group.
//   - Bounded stack depth (SCC_MAX_DEPTH=32) and op budget (SCC_MAX_OPS=512).
//
// MONOGRAPH   [M:Y5] [M:Y8] [M:0.5.2§10b]
// ============================================================================

#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SCC_MAX_DEPTH 32
#define SCC_MAX_OPS   512

typedef enum {
    SCC_OP_RECT        = 1,
    SCC_OP_GROUP_BEGIN = 2,
    SCC_OP_GROUP_END   = 3,
} SccOpKind;

typedef enum {
    SCC_EXEC_DIRECT       = 0,
    SCC_EXEC_FUSED        = 1,
    SCC_EXEC_MATERIALIZED = 2,
} SccExecMode;

typedef struct {
    uint32_t kind;      // SccOpKind
    uint32_t flags;     // bit 0: has_clip
    float    x, y, w, h;
    float    radius;
    float    opacity;   // group opacity (for GROUP_BEGIN) or premul/straight alpha scale
    float    r, g, b, a; // linear premultiplied RGBA for RECT
    float    clip_x, clip_y, clip_w, clip_h;
    uint32_t match_idx; // for GROUP_BEGIN -> index of GROUP_END; for GROUP_END -> GROUP_BEGIN
} SccOp;

typedef struct {
    SccOp       ops[SCC_MAX_OPS];
    uint32_t    op_count;
    uint32_t    group_count;
    uint32_t    flattened_count;
    uint32_t    culled_count;
    uint32_t    max_depth;
    uint32_t    has_unsupported; // 1 if text/image/overflow-budget encountered
    uint32_t    fallback_reason; // 0=none, 1=disabled, 2=unsupported_op, 3=depth_limit, 4=op_limit
    SccExecMode mode;
    uint32_t    canvas_bg_argb;
} SccPlan;

// Compiles visible Goose Scene IR in [0, vw] x [0, vh] at `scroll_y` into `plan`.
// Returns 1 on success, 0 on invalid args.
int scc_compile_scene(SccPlan *plan, float vw, float vh, float scroll_y, int enable_fusion);

// SoA variant for independent AoS-vs-SoA ablation (identical semantics).
typedef struct {
    uint32_t       count;
    const uint8_t *kind;
    const float   *x, *y, *w, *h;
    const float   *radius, *opacity;
    const uint32_t *color;
    const float   *clip_x, *clip_y, *clip_w, *clip_h;
    uint32_t       canvas_bg_argb;
} SccSoAScene;

int scc_compile_soa(SccPlan *plan, const SccSoAScene *soa, float vw, float vh, float scroll_y, int enable_fusion);

#ifdef __cplusplus
}
#endif
