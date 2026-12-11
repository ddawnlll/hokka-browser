// ============================================================================
// host/damage.h — Backend-independent conservative incremental damage analysis
// ============================================================================
//
// WHY
//   Avoids repainting unchanged pixels across frames without duplicating Scene
//   IR or introducing a persistent tile-based renderer [M:Y5] [M:I1]. Computes
//   a formally sound conservative damage set D_hat >= D(S, S') in fixed,
//   bounded memory (< 64 KiB, zero per-frame heap allocations).
//
// WHAT
//   1. HokkaDamageRect & HokkaDamageRegion: fixed-capacity (16-rect) integer
//      damage region with overlap/touch merging and fast conservative fallback.
//   2. HokkaDamagePlan: per-frame incremental plan distinguishing raster
//      damage, integer scroll-reuse delta, and explicit fallback reasons.
//   3. HokkaDamageTracker: bounded snapshot diff over authoritative Goose
//      Scene IR + monotonic image generations.
//
// WHERE
//   macos/wgpu_renderer.m (or portable CPU/GPU harnesses)
//     ──calls──▶ host/damage.c ──reads──▶ hokka_core.h, core/image.h
//
// INVARIANTS
//   - Leaf C only; never calls back from GPU callbacks into Goose [M:Y8].
//   - Zero heap allocations; sizeof(HokkaDamageTracker) <= 64 KiB.
//   - Conservative fail-closed: any uncertain condition (invalid surface,
//     resize, DPR change, fractional scroll, canvas background change,
//     snapshot overflow, or high coverage q >= fallback_ratio) requests
//     full viewport repaint.
//
// MONOGRAPH   [M:Y5] [M:Y8] [M:I1] [M:I9] [M:0.5.2§10b]
// ============================================================================

#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define HOKKA_DAMAGE_MAX_RECTS   16u
#define HOKKA_DAMAGE_SNAP_CAP    1800u
// Empirically calibrated from Phase 008.6 break-even sweep (q* ~ 0.42 on 2880x1800@2x).
#define HOKKA_DAMAGE_DEFAULT_FALLBACK_RATIO 0.40f

// Half-open integer rectangle [x0, x1) x [y0, y1) in physical viewport pixels.
typedef struct {
    int32_t x0;
    int32_t y0;
    int32_t x1;
    int32_t y1;
} HokkaDamageRect;

typedef enum {
    HOKKA_DAMAGE_FALLBACK_NONE              = 0,
    HOKKA_DAMAGE_FALLBACK_INVALID_SURFACE   = 1,
    HOKKA_DAMAGE_FALLBACK_RESIZE_OR_DPR     = 2,
    HOKKA_DAMAGE_FALLBACK_CANVAS_BG         = 3,
    HOKKA_DAMAGE_FALLBACK_FRACTIONAL_SCROLL = 4,
    HOKKA_DAMAGE_FALLBACK_LARGE_SCROLL      = 5,
    HOKKA_DAMAGE_FALLBACK_SNAPSHOT_CAP      = 6,
    HOKKA_DAMAGE_FALLBACK_COVERAGE_THRESH   = 7,
    HOKKA_DAMAGE_FALLBACK_UNSUPPORTED_OP    = 8,
    HOKKA_DAMAGE_FALLBACK_SELECTION_OR_HIGHLIGHT = 9,
} HokkaDamageFallbackReason;

// Fixed-capacity bounded rectangle list selected by Experiment 008 Phase 008.3.
typedef struct {
    int32_t viewport_width;
    int32_t viewport_height;
    uint32_t count;
    uint8_t is_full_viewport;
    uint32_t merge_count;
    HokkaDamageRect rects[HOKKA_DAMAGE_MAX_RECTS];
} HokkaDamageRegion;

// Compact per-primitive snapshot (32 B aligned; 1800 * 32 = 57,600 B < 64 KiB).
typedef struct {
    uint64_t hash_primary;
    uint32_t hash_secondary;
    int32_t screen_x0;
    int32_t screen_y0;
    int32_t screen_x1;
    int32_t screen_y1;
} HokkaDamageItemSnapshot;

// Per-frame output of conservative damage analysis.
typedef struct {
    HokkaDamageRegion region;
    int32_t scroll_delta_x_px;
    int32_t scroll_delta_y_px;
    uint8_t can_reuse_scroll;
    uint8_t is_full_repaint;
    uint8_t is_no_op;
    HokkaDamageFallbackReason fallback_reason;
    int64_t damaged_pixels;
    int64_t viewport_pixels;
    float coverage_ratio;
    double analysis_wall_us;
} HokkaDamagePlan;

// Stateful tracker holding only the previous presented frame's compact summary.
typedef struct {
    uint8_t surface_valid;
    int32_t prev_width_px;
    int32_t prev_height_px;
    float prev_scale;
    float prev_scroll_x;
    float prev_scroll_y;
    uint32_t prev_canvas_bg;
    uint64_t prev_selection_hash;
    uint32_t prev_item_count;
    float fallback_ratio;
    HokkaDamageItemSnapshot prev_items[HOKKA_DAMAGE_SNAP_CAP];
} HokkaDamageTracker;

// Initializes a damage region for a viewport of `width` x `height` physical pixels.
void hokka_damage_region_reset(HokkaDamageRegion *region, int32_t width, int32_t height);

// Conservatively adds integer rectangle `rect` to `region`, clipping to viewport
// bounds and merging overlapping/touching rectangles. Collapses safely on overflow.
void hokka_damage_region_add(HokkaDamageRegion *region, HokkaDamageRect rect);

// Marks the entire viewport as damaged.
void hokka_damage_region_set_full(HokkaDamageRegion *region);

// Returns conservative pixel area covered by `region` (clamped to viewport area).
int64_t hokka_damage_region_area(const HokkaDamageRegion *region);

// Initializes a damage tracker with default fallback threshold.
void hokka_damage_tracker_init(HokkaDamageTracker *tracker);

// Invalidates retained surface validity (must be called on resize, surface loss,
// navigation, or failed present). Forces full repaint on the next analyzed frame.
void hokka_damage_tracker_invalidate(HokkaDamageTracker *tracker);

// Analyzes current authoritative Goose Scene IR against the previously committed
// frame snapshot, filling `out_plan` conservatively. If `commit_in_place` is non-zero,
// updates the snapshot in the same single pass (avoiding a second Scene IR walk).
void hokka_damage_analyze_scene(HokkaDamageTracker *tracker,
                                int32_t width_px, int32_t height_px,
                                float scale, float scroll_x, float scroll_y,
                                int commit_in_place,
                                HokkaDamagePlan *out_plan);

// Commits the current Goose Scene IR snapshot as the valid retained-surface state
// after rasterization succeeds.
void hokka_damage_tracker_commit(HokkaDamageTracker *tracker,
                                 int32_t width_px, int32_t height_px,
                                 float scale, float scroll_x, float scroll_y);

// Shifts an in-memory BGRA8 CPU pixel buffer in-place by (-scroll_dx, -scroll_dy)
// pixels for exact integer scroll reuse. Returns 1 if shifted, 0 if no shift needed.
int hokka_damage_scroll_shift_bgra(uint8_t *pixels, uint32_t width_px, uint32_t height_px,
                                   uint32_t row_stride, int32_t scroll_dx, int32_t scroll_dy);

#ifdef __cplusplus
}
#endif
