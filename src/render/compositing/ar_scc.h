// ============================================================================
// src/render/compositing/ar_scc.h — Algebraically Reduced Spatial Compositing Compiler (AR-SCC)
// ============================================================================
//
// WHY
//   Extends Experiment 002's SCC with formally grounded algebraic reductions
//   (R1–R9), parametric K+aV partial evaluation, incremental monoid trees,
//   certified interval early termination, and an adaptive execution planner,
//   without introducing a second persistent display list [M:Y5] or breaking
//   Goose one-way boundaries [M:Y8].
//
// WHAT
//   Defines independent ablation flags, transient ArSccPlan bytecode,
//   ArSccMonoidTree for O(log N) leaf updates, and ar_scc_compile_scene().
//
// WHERE
//   macos/wgpu_renderer.m / research/rendering-003/ ──calls──▶ host/ar_scc.c
//
// INVARIANTS
//   - Transient per-frame plan; never persisted as a second Scene IR [M:Y5].
//   - Every conditional rewrite checks its conservative precondition first.
//   - Fails closed to AR_SCC_EXEC_MATERIALIZED on unsupported ops or limits.
//
// MONOGRAPH   [M:Y5] [M:Y8] [M:I3] [M:I6] [M:I8] [M:I9] [M:I10] [M:0.5.2§10b]
// ============================================================================

#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define AR_SCC_MAX_DEPTH 64
#define AR_SCC_MAX_OPS   4096

// Independent ablation flags (each optimization is separately toggleable).
enum {
    AR_SCC_FUSION           = 1u << 0, // Pixel-local fused execution
    AR_SCC_SPATIAL_PRUNE    = 1u << 1, // R1: empty/offscreen/identity pruning
    AR_SCC_IDENTITY_ELIM    = 1u << 2, // R2: I o X = X, G_0(X)=I, G_1(X)=X
    AR_SCC_EXACT_OCCLUSION  = 1u << 3, // R3: opaque foreground (tau=0) occlusion culling
    AR_SCC_LEGAL_FLATTEN    = 1u << 4, // R4: G_a(G_b(X))=G_{a*b}(X) + disjoint flatten
    AR_SCC_CONST_FOLD       = 1u << 5, // R5: adjacent full-cover constant folding
    AR_SCC_SAFE_EARLY_EXIT  = 1u << 6, // R7: certified Q(c) == Q(c + T) interval exit
    AR_SCC_PARAMETRIC       = 1u << 7, // R8: F(a) = K + aV partial evaluation
    AR_SCC_MONOID_TREE      = 1u << 8, // R9: balanced incremental monoid reduction tree
    AR_SCC_ADAPTIVE_PLANNER = 1u << 9, // R6: cost-model execution mode selection
    AR_SCC_RETAINED_CACHE   = 1u << 10, // Bounded retained spatial band program cache (I1/I3/I5/I9)
};

typedef enum {
    AR_SCC_OP_RECT        = 1,
    AR_SCC_OP_GROUP_BEGIN = 2,
    AR_SCC_OP_GROUP_END   = 3,
} ArSccOpKind;

typedef enum {
    AR_SCC_EXEC_DIRECT        = 0, // No isolated groups remain (hardware/direct)
    AR_SCC_EXEC_FUSED         = 1, // Pixel-local fused compute/shader
    AR_SCC_EXEC_TILE_LOCAL    = 2, // Apple Silicon TBDR tile-local fragment pass
    AR_SCC_EXEC_MATERIALIZED  = 3, // Tight-bounds multipass with scratch reuse
    AR_SCC_EXEC_PARAMETRIC_KV = 4, // Precomputed K + a*V single-pass evaluation
} ArSccExecMode;

typedef enum {
    AR_SCC_FMT_RGBA8    = 0,
    AR_SCC_FMT_RGBA16F  = 1,
    AR_SCC_FMT_RGBA32F  = 2,
} ArSccPixelFormat;

typedef struct {
    uint32_t kind;      // ArSccOpKind
    uint32_t flags;     // bit 0: has_clip, bit 1: is_dynamic_param
    float    x, y, w, h;
    float    radius;
    float    opacity;
    float    r, g, b, a; // linear premultiplied RGBA
    float    clip_x, clip_y, clip_w, clip_h;
    uint32_t match_idx;
    uint32_t param_id;
} ArSccOp;

typedef struct {
    ArSccOp          ops[AR_SCC_MAX_OPS];
    uint32_t         op_count;
    uint32_t         input_items;
    uint32_t         group_count;
    uint32_t         pruned_count;       // R1
    uint32_t         identity_elim_count;// R2
    uint32_t         occluded_count;     // R3
    uint32_t         flattened_count;    // R4
    uint32_t         folded_count;       // R5
    uint32_t         max_depth;
    uint32_t         has_overlap;
    uint32_t         has_unsupported;
    uint32_t         fallback_reason;    // 0=none, 1=disabled, 2=unsupported, 3=depth, 4=ops
    uint32_t         unsupported_text_count;
    uint32_t         unsupported_image_count;
    uint32_t         eligible_group_count;
    uint32_t         dynamic_param_count;
    uint32_t         enable_safe_early_exit;
    ArSccExecMode    mode;
    ArSccPixelFormat target_fmt;
    uint32_t         canvas_bg_argb;
    // Per-frame critical-path instrumentation (wall vs thread CPU kept separate).
    double           compile_wall_us;
    double           compile_cpu_us;
    double           spatial_index_us;
    double           cache_lookup_us;
    uint32_t         cache_hits;
    uint32_t         cache_misses;
    uint32_t         cache_evictions;
    uint32_t         recomputed_regions;
    uint64_t         newly_visible_px;
    uint64_t         cache_bytes;
} ArSccPlan;

// Compiles visible Goose Scene IR in [0, vw] x [0, vh] at `scroll_y`.
int ar_scc_compile_scene(ArSccPlan *plan, float vw, float vh, float scroll_y,
                         uint32_t flags, ArSccPixelFormat target_fmt);

// Bounded retained spatial band program cache (I1/I3/I5/I9: strictly byte-budgeted,
// invalidated on dependency change, evicts LRU bands under budget pressure).
#define AR_SCC_BAND_HEIGHT 256.0f
#define AR_SCC_CACHE_MAX_BANDS 64

typedef struct {
    int32_t  band_id;
    uint64_t lru_tick;
    uint32_t op_count;
    uint32_t group_count;
    uint32_t max_depth;
    uint32_t pruned_count;
    uint32_t identity_elim_count;
    uint32_t occluded_count;
    uint32_t flattened_count;
    uint32_t folded_count;
    uint32_t has_unsupported;
    uint32_t fallback_reason;
    uint32_t unsupported_text_count;
    uint32_t unsupported_image_count;
    uint32_t eligible_group_count;
    ArSccOp *ops; // heap-allocated exact-fit array (op_count * sizeof(ArSccOp))
} ArSccBandEntry;

typedef struct {
    ArSccBandEntry entries[AR_SCC_CACHE_MAX_BANDS];
    uint32_t       entry_count;
    uint64_t       budget_bytes;
    uint64_t       used_bytes;
    uint64_t       lru_clock;
    // Dependency signature for invalidation (theta_scene).
    uint64_t       dep_scene_sig;
    uint32_t       dep_scene_count;
    uint32_t       dep_flags;
    float          dep_vw;
    int32_t        last_first_band;
    int32_t        last_last_band;
    int            has_last_viewport;
} ArSccBandCache;

void ar_scc_cache_init(ArSccBandCache *c, uint64_t budget_bytes);
void ar_scc_cache_clear(ArSccBandCache *c);
void ar_scc_cache_free(ArSccBandCache *c);
int  ar_scc_compile_scene_cached(ArSccBandCache *c, ArSccPlan *plan,
                                 float vw, float vh, float scroll_y,
                                 uint32_t flags, ArSccPixelFormat target_fmt);

// Incremental Monoid Tree (R9): balanced binary reduction tree over Transfer (c, tau)
// for 1D/pointwise or per-region operator stacks.
typedef struct {
    float r, g, b, tau; // affine transfer L = (c, tau)
} ArSccTransfer;

typedef struct {
    ArSccTransfer *nodes; // size 2 * cap (1-indexed segment tree)
    uint32_t       n;     // active leaf count
    uint32_t       cap;   // next power of 2 >= n
    uint32_t       last_recombinations;
} ArSccMonoidTree;

int  ar_scc_tree_init(ArSccMonoidTree *tree, const ArSccTransfer *leaves, uint32_t n);
void ar_scc_tree_free(ArSccMonoidTree *tree);
// Updates leaf `idx` in O(log N) recombinations; preserves exact paint order (front=0).
void ar_scc_tree_update(ArSccMonoidTree *tree, uint32_t idx, ArSccTransfer val);
ArSccTransfer ar_scc_tree_root(const ArSccMonoidTree *tree);

#ifdef __cplusplus
}
#endif
