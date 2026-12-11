// ============================================================================
// host/damage.c — Backend-independent conservative incremental damage analysis
// ============================================================================
//
// WHY
//   Implements Experiment 008's formally verified Algebra of Damage over
//   Hokka's authoritative Scene IR [M:Y5] without duplicating the display list
//   or allocating per-frame heap memory [M:I1].
//
// WHAT
//   1. Fixed-capacity 16-rectangle HokkaDamageRegion with cascade overlap merge
//      and fast O(K) conservative bounding-box collapse on overflow (Phase 008.3).
//   2. Conservative Scene IR diffing with exact-integer physical scroll-delta
//      validation, monotonic image generation checking, DevTools highlight &
//      selection tracking, CoreText/CoreGraphics conservative glyph/border
//      padding, non-finite coordinate guards, unbounded group detection, and
//      fail-closed full-repaint fallback on any uncertainty.
//   3. In-place BGRA8 pixel buffer scroll shift (`memmove`) for retained CPU surfaces.
//
// WHERE
//   macos/wgpu_renderer.m / research/rendering-008/ ──calls──▶ host/damage.c
//
// INVARIANTS
//   - Leaf C only; never calls Goose from callbacks [M:Y8].
//   - Zero heap allocations; sizeof(HokkaDamageTracker) <= 64 KiB.
//   - Never underestimates damage: old_bounds U new_bounds on any mutation,
//     full repaint on invalid surface / resize / fractional scroll / overflow.
//
// MONOGRAPH   [M:Y5] [M:Y8] [M:I1] [M:I9] [M:0.5.2§10b]
// ============================================================================

#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <time.h>
#endif

#include "damage.h"
#include "hokka_core.h"
#include "image.h"
#include "scene_painter.h"

_Static_assert(sizeof(HokkaDamageTracker) <= 65536,
               "HokkaDamageTracker metadata must stay within 64 KiB budget");

#define SCENE_RECT        1
#define SCENE_TEXT        2
#define SCENE_IMAGE       3
#define SCENE_GROUP_BEGIN 4
#define SCENE_GROUP_END   5

#define DAMAGE_COORD_CLAMP_LIMIT 1000000.0f
#define DAMAGE_SENTINEL_UNBOUNDED INT32_MIN

static double damage_now_us(void) {
#ifdef _WIN32
    LARGE_INTEGER counter, frequency;
    QueryPerformanceCounter(&counter);
    QueryPerformanceFrequency(&frequency);
    return (double)counter.QuadPart * 1e6 / (double)frequency.QuadPart;
#else
    struct timespec timestamp;
    clock_gettime(CLOCK_MONOTONIC, &timestamp);
    return (double)timestamp.tv_sec * 1e6 + (double)timestamp.tv_nsec * 1e-3;
#endif
}

static inline int rect_is_empty(HokkaDamageRect rect) {
    return rect.x0 >= rect.x1 || rect.y0 >= rect.y1;
}

static inline int64_t rect_area_px(HokkaDamageRect rect) {
    if (rect_is_empty(rect)) return 0;
    return (int64_t)(rect.x1 - rect.x0) * (int64_t)(rect.y1 - rect.y0);
}

static inline HokkaDamageRect rect_clip_to_viewport(HokkaDamageRect rect,
                                                    int32_t width, int32_t height) {
    if (rect.x0 < 0) rect.x0 = 0;
    if (rect.y0 < 0) rect.y0 = 0;
    if (rect.x1 > width) rect.x1 = width;
    if (rect.y1 > height) rect.y1 = height;
    return rect;
}

static inline HokkaDamageRect rect_union(HokkaDamageRect first, HokkaDamageRect second) {
    if (rect_is_empty(first)) return second;
    if (rect_is_empty(second)) return first;
    HokkaDamageRect merged = {
        first.x0 < second.x0 ? first.x0 : second.x0,
        first.y0 < second.y0 ? first.y0 : second.y0,
        first.x1 > second.x1 ? first.x1 : second.x1,
        first.y1 > second.y1 ? first.y1 : second.y1,
    };
    return merged;
}

static inline int rects_touch_or_overlap(HokkaDamageRect first, HokkaDamageRect second) {
    return first.x0 <= second.x1 && first.x1 >= second.x0 &&
           first.y0 <= second.y1 && first.y1 >= second.y0;
}

// Clamps a finite float coordinate into safe integer range to prevent UB on cast/subtraction.
static inline int32_t clamp_float_to_int32_floor(float value) {
    if (value < -DAMAGE_COORD_CLAMP_LIMIT) return -(int32_t)DAMAGE_COORD_CLAMP_LIMIT;
    if (value > DAMAGE_COORD_CLAMP_LIMIT) return (int32_t)DAMAGE_COORD_CLAMP_LIMIT;
    return (int32_t)floorf(value);
}

static inline int32_t clamp_float_to_int32_ceil(float value) {
    if (value < -DAMAGE_COORD_CLAMP_LIMIT) return -(int32_t)DAMAGE_COORD_CLAMP_LIMIT;
    if (value > DAMAGE_COORD_CLAMP_LIMIT) return (int32_t)DAMAGE_COORD_CLAMP_LIMIT;
    return (int32_t)ceilf(value);
}

// Initializes a damage region for `width` x `height` physical pixels.
void hokka_damage_region_reset(HokkaDamageRegion *region, int32_t width, int32_t height) {
    if (!region) return;
    region->viewport_width = width > 0 ? width : 0;
    region->viewport_height = height > 0 ? height : 0;
    region->count = 0;
    region->is_full_viewport = 0;
    region->merge_count = 0;
}

// Marks the full viewport damaged.
void hokka_damage_region_set_full(HokkaDamageRegion *region) {
    if (!region) return;
    region->is_full_viewport = 1;
    region->count = 1;
    region->rects[0] = (HokkaDamageRect){0, 0, region->viewport_width, region->viewport_height};
}

// Adds a conservative integer rectangle to `region`, merging touching/overlapping rects.
// When capacity (16) overflows, collapses to a single conservative bounding box in O(K).
void hokka_damage_region_add(HokkaDamageRegion *region, HokkaDamageRect rect) {
    if (!region || region->is_full_viewport) return;
    rect = rect_clip_to_viewport(rect, region->viewport_width, region->viewport_height);
    if (rect_is_empty(rect)) return;

    // 1. Merge into any overlapping or adjacent rectangle and cascade.
    for (uint32_t index = 0; index < region->count; index++) {
        if (rects_touch_or_overlap(region->rects[index], rect)) {
            region->rects[index] = rect_union(region->rects[index], rect);
            region->merge_count++;
            int merged = 1;
            while (merged) {
                merged = 0;
                for (uint32_t other = 0; other < region->count; other++) {
                    if (other == index) continue;
                    if (rects_touch_or_overlap(region->rects[index], region->rects[other])) {
                        region->rects[index] = rect_union(region->rects[index], region->rects[other]);
                        region->rects[other] = region->rects[region->count - 1];
                        region->count--;
                        if (index == region->count) index = other;
                        region->merge_count++;
                        merged = 1;
                        break;
                    }
                }
            }
            return;
        }
    }

    // 2. Append when capacity allows.
    if (region->count < HOKKA_DAMAGE_MAX_RECTS) {
        region->rects[region->count++] = rect;
        return;
    }

    // 3. Overflow: collapse all rectangles + `rect` into one conservative bounding box.
    HokkaDamageRect bounds = rect;
    for (uint32_t index = 0; index < region->count; index++) {
        bounds = rect_union(bounds, region->rects[index]);
    }
    region->rects[0] = bounds;
    region->count = 1;
    region->merge_count++;
}

// Returns conservative area in pixels covered by `region`.
int64_t hokka_damage_region_area(const HokkaDamageRegion *region) {
    if (!region) return 0;
    int64_t viewport_px = (int64_t)region->viewport_width * (int64_t)region->viewport_height;
    if (region->is_full_viewport) return viewport_px;
    int64_t area = 0;
    for (uint32_t index = 0; index < region->count; index++) {
        area += rect_area_px(region->rects[index]);
    }
    return area > viewport_px ? viewport_px : area;
}

// FNV-1a 64-bit mix helper + secondary 32-bit FNV-1a mixer (96-bit collision resistance).
static inline void hash_mix_u32(uint64_t *primary, uint32_t *secondary, uint32_t value) {
    *primary ^= (uint64_t)value;
    *primary *= 1099511628211ULL;
    *secondary ^= value;
    *secondary *= 16777619u;
}

static inline void hash_mix_f32(uint64_t *primary, uint32_t *secondary, float value) {
    uint32_t bits = 0;
    if (value == 0.0f) value = 0.0f;
    memcpy(&bits, &value, sizeof(bits));
    hash_mix_u32(primary, secondary, bits);
}

static inline void hash_mix_bytes(uint64_t *primary, uint32_t *secondary,
                                  const uint8_t *bytes, int64_t length) {
    if (!bytes || length <= 0) return;
    uint64_t hash_primary = *primary;
    uint32_t hash_secondary = *secondary;
    for (int64_t index = 0; index < length; index++) {
        hash_primary ^= (uint64_t)bytes[index];
        hash_primary *= 1099511628211ULL;
        hash_secondary ^= (uint32_t)bytes[index];
        hash_secondary *= 16777619u;
    }
    *primary = hash_primary;
    *secondary = hash_secondary;
}

// Computes conservative integer physical pixel screen bounds and content hash
// for Scene IR item `index` at `(scroll_x, scroll_y, scale)`.
// Sets `screen_x0 = DAMAGE_SENTINEL_UNBOUNDED` if any coordinate is non-finite or
// an unbounded SCENE_GROUP_BEGIN is encountered so callers fail closed to full repaint.
static HokkaDamageItemSnapshot snapshot_scene_item(uint32_t index,
                                                   float scroll_x, float scroll_y,
                                                   float scale) {
    SceneItem_g item = hokka_scene_item(index);
    uint64_t primary = 14695981039346656037ULL;
    uint32_t secondary = 2166136261u;

    hash_mix_u32(&primary, &secondary, (uint32_t)item.kind_g);
    hash_mix_f32(&primary, &secondary, item.x_g);
    hash_mix_f32(&primary, &secondary, item.y_g);
    hash_mix_f32(&primary, &secondary, item.w_g);
    hash_mix_f32(&primary, &secondary, item.h_g);
    hash_mix_u32(&primary, &secondary, item.color_g);
    hash_mix_u32(&primary, &secondary, item.border_color_g);
    hash_mix_f32(&primary, &secondary, item.border_width_g);
    hash_mix_f32(&primary, &secondary, item.radius_g);
    hash_mix_f32(&primary, &secondary, item.opacity_g);
    hash_mix_f32(&primary, &secondary, item.clip_x_g);
    hash_mix_f32(&primary, &secondary, item.clip_y_g);
    hash_mix_f32(&primary, &secondary, item.clip_w_g);
    hash_mix_f32(&primary, &secondary, item.clip_h_g);

    if (item.kind_g == SCENE_TEXT) {
        hash_mix_f32(&primary, &secondary, item.font_size_g);
        hash_mix_u32(&primary, &secondary, item.font_weight_g);
        hash_mix_u32(&primary, &secondary,
                     ((uint32_t)item.is_italic_g << 16) |
                     ((uint32_t)item.is_monospace_g << 8) |
                     (uint32_t)item.text_deco_g);
        int64_t text_len = 0;
        const uint8_t *text_bytes = hokka_scene_text(index, &text_len);
        hash_mix_u32(&primary, &secondary, (uint32_t)text_len);
        hash_mix_bytes(&primary, &secondary, text_bytes, text_len);
        int64_t family_len = 0;
        const uint8_t *family_bytes = hokka_scene_font_family(index, &family_len);
        hash_mix_u32(&primary, &secondary, (uint32_t)family_len);
        hash_mix_bytes(&primary, &secondary, family_bytes, family_len);
    } else if (item.kind_g == SCENE_IMAGE) {
        uint64_t img_gen = hokka_image_generation(item.img_id_g);
        hash_mix_u32(&primary, &secondary, item.img_id_g);
        hash_mix_u32(&primary, &secondary, (uint32_t)(img_gen & 0xFFFFFFFFu));
        hash_mix_u32(&primary, &secondary, (uint32_t)(img_gen >> 32));
        hash_mix_f32(&primary, &secondary, item.src_x_g);
        hash_mix_f32(&primary, &secondary, item.src_y_g);
        hash_mix_f32(&primary, &secondary, item.src_w_g);
        hash_mix_f32(&primary, &secondary, item.src_h_g);
    }

    HokkaDamageItemSnapshot snap;
    snap.hash_primary = primary;
    snap.hash_secondary = secondary;

    // Fail closed on non-finite coordinates or unbounded opacity group headers.
    int is_unbounded =
        !isfinite(item.x_g) || !isfinite(item.y_g) ||
        !isfinite(item.w_g) || !isfinite(item.h_g) ||
        !isfinite(item.border_width_g) ||
        (item.kind_g == SCENE_GROUP_BEGIN && (item.w_g <= 0.0f || item.h_g <= 0.0f));
    if (is_unbounded) {
        snap.screen_x0 = DAMAGE_SENTINEL_UNBOUNDED;
        snap.screen_y0 = 0;
        snap.screen_x1 = 0;
        snap.screen_y1 = 0;
        return snap;
    }

    // Conservative outward screen-space bounds in physical pixels.
    // Matches host/scene_painter.c (32 logical px X for text, 4 + border_width for rects)
    // and accounts for CoreText baseline/descender overhang (0.40 * font_size).
    float font_size = (item.font_size_g > 4.0f && isfinite(item.font_size_g)) ? item.font_size_g : 16.0f;
    float border_pad = (item.border_width_g > 0.0f) ? item.border_width_g : 0.0f;
    float pad_x = (item.kind_g == SCENE_TEXT) ? 32.0f : (4.0f + border_pad);
    float pad_y = (item.kind_g == SCENE_TEXT) ? fmaxf(8.0f, font_size * 0.40f) : (4.0f + border_pad);

    float screen_x0_f = (item.x_g - scroll_x - pad_x) * scale;
    float screen_y0_f = (item.y_g - scroll_y - pad_y) * scale;
    float screen_x1_f = (item.x_g + item.w_g - scroll_x + pad_x) * scale;
    float screen_y1_f = (item.y_g + item.h_g - scroll_y + pad_y) * scale;

    if (item.clip_w_g >= 0.0f && item.clip_h_g >= 0.0f &&
        isfinite(item.clip_x_g) && isfinite(item.clip_y_g) &&
        isfinite(item.clip_w_g) && isfinite(item.clip_h_g)) {
        float clip_x0_f = (item.clip_x_g - scroll_x) * scale;
        float clip_y0_f = (item.clip_y_g - scroll_y) * scale;
        float clip_x1_f = (item.clip_x_g + item.clip_w_g - scroll_x) * scale;
        float clip_y1_f = (item.clip_y_g + item.clip_h_g - scroll_y) * scale;
        if (clip_x0_f > screen_x0_f) screen_x0_f = clip_x0_f;
        if (clip_y0_f > screen_y0_f) screen_y0_f = clip_y0_f;
        if (clip_x1_f < screen_x1_f) screen_x1_f = clip_x1_f;
        if (clip_y1_f < screen_y1_f) screen_y1_f = clip_y1_f;
    }

    snap.screen_x0 = clamp_float_to_int32_floor(screen_x0_f);
    snap.screen_y0 = clamp_float_to_int32_floor(screen_y0_f);
    snap.screen_x1 = clamp_float_to_int32_ceil(screen_x1_f);
    snap.screen_y1 = clamp_float_to_int32_ceil(screen_y1_f);
    return snap;
}

// Hashes both active text-selection rectangles and DevTools element highlight state
// in screen coordinates so changes never return a false no-op.
static uint64_t hash_overlays(float scroll_x, float scroll_y) {
    uint64_t primary = 14695981039346656037ULL;
    uint32_t secondary = 2166136261u;
    uint32_t selection_count = hokka_selection_rect_count();
    hash_mix_u32(&primary, &secondary, selection_count);
    for (uint32_t index = 0; index < selection_count; index++) {
        SelRect_g selection_rect = hokka_selection_rect(index);
        hash_mix_f32(&primary, &secondary, selection_rect.x_g - scroll_x);
        hash_mix_f32(&primary, &secondary, selection_rect.y_g - scroll_y);
        hash_mix_f32(&primary, &secondary, selection_rect.w_g);
        hash_mix_f32(&primary, &secondary, selection_rect.h_g);
    }
    float highlight_x = 0.0f, highlight_y = 0.0f, highlight_w = 0.0f, highlight_h = 0.0f;
    int has_highlight = hokka_paint_get_highlight(&highlight_x, &highlight_y, &highlight_w, &highlight_h);
    hash_mix_u32(&primary, &secondary, (uint32_t)has_highlight);
    if (has_highlight) {
        hash_mix_f32(&primary, &secondary, highlight_x - scroll_x);
        hash_mix_f32(&primary, &secondary, highlight_y - scroll_y);
        hash_mix_f32(&primary, &secondary, highlight_w);
        hash_mix_f32(&primary, &secondary, highlight_h);
    }
    return primary ^ ((uint64_t)secondary << 32);
}

void hokka_damage_tracker_init(HokkaDamageTracker *tracker) {
    if (!tracker) return;
    memset(tracker, 0, sizeof(*tracker));
    tracker->fallback_ratio = HOKKA_DAMAGE_DEFAULT_FALLBACK_RATIO;
}

void hokka_damage_tracker_invalidate(HokkaDamageTracker *tracker) {
    if (!tracker) return;
    tracker->surface_valid = 0;
}

static void finalize_full_fallback(HokkaDamagePlan *plan,
                                   HokkaDamageFallbackReason reason,
                                   double start_us) {
    hokka_damage_region_set_full(&plan->region);
    plan->scroll_delta_x_px = 0;
    plan->scroll_delta_y_px = 0;
    plan->can_reuse_scroll = 0;
    plan->is_full_repaint = 1;
    plan->is_no_op = 0;
    plan->fallback_reason = reason;
    plan->damaged_pixels = plan->viewport_pixels;
    plan->coverage_ratio = (plan->viewport_pixels > 0) ? 1.0f : 0.0f;
    plan->analysis_wall_us = damage_now_us() - start_us;
}

void hokka_damage_analyze_scene(HokkaDamageTracker *tracker,
                                int32_t width_px, int32_t height_px,
                                float scale, float scroll_x, float scroll_y,
                                int commit_in_place,
                                HokkaDamagePlan *out_plan) {
    if (!tracker || !out_plan) return;
    double start_us = damage_now_us();
    memset(out_plan, 0, sizeof(*out_plan));
    if (scale < 0.25f) scale = 0.25f;
    if (width_px < 1) width_px = 1;
    if (height_px < 1) height_px = 1;

    hokka_damage_region_reset(&out_plan->region, width_px, height_px);
    out_plan->viewport_pixels = (int64_t)width_px * (int64_t)height_px;

    uint32_t canvas_bg = hokka_canvas_bg_color();
    if ((canvas_bg >> 24) == 0) canvas_bg = 0xFFFFFFFFu;
    uint32_t cur_count = hokka_scene_count();
    uint64_t overlay_hash = hash_overlays(scroll_x, scroll_y);

    HokkaDamageFallbackReason early_reason = HOKKA_DAMAGE_FALLBACK_NONE;
    if (!tracker->surface_valid) {
        early_reason = HOKKA_DAMAGE_FALLBACK_INVALID_SURFACE;
    } else if (width_px != tracker->prev_width_px || height_px != tracker->prev_height_px ||
               scale != tracker->prev_scale) {
        early_reason = HOKKA_DAMAGE_FALLBACK_RESIZE_OR_DPR;
    } else if (canvas_bg != tracker->prev_canvas_bg) {
        early_reason = HOKKA_DAMAGE_FALLBACK_CANVAS_BG;
    } else if (overlay_hash != tracker->prev_selection_hash) {
        early_reason = HOKKA_DAMAGE_FALLBACK_SELECTION_OR_HIGHLIGHT;
    } else if (cur_count > HOKKA_DAMAGE_SNAP_CAP || tracker->prev_item_count > HOKKA_DAMAGE_SNAP_CAP) {
        early_reason = HOKKA_DAMAGE_FALLBACK_SNAPSHOT_CAP;
    }

    int32_t scroll_dx = 0;
    int32_t scroll_dy = 0;
    if (early_reason == HOKKA_DAMAGE_FALLBACK_NONE) {
        // Require exact integer physical scroll coordinates/deltas so subpixel drift
        // can never accumulate across repeated tiny scroll steps.
        if (!isfinite(scroll_x) || !isfinite(scroll_y)) {
            early_reason = HOKKA_DAMAGE_FALLBACK_FRACTIONAL_SCROLL;
        } else if (scroll_x != tracker->prev_scroll_x || scroll_y != tracker->prev_scroll_y) {
            float cur_px_x = scroll_x * scale;
            float cur_px_y = scroll_y * scale;
            float prev_px_x = tracker->prev_scroll_x * scale;
            float prev_px_y = tracker->prev_scroll_y * scale;
            if (cur_px_x != floorf(cur_px_x) || cur_px_y != floorf(cur_px_y) ||
                prev_px_x != floorf(prev_px_x) || prev_px_y != floorf(prev_px_y)) {
                early_reason = HOKKA_DAMAGE_FALLBACK_FRACTIONAL_SCROLL;
            } else {
                float delta_x_f = cur_px_x - prev_px_x;
                float delta_y_f = cur_px_y - prev_px_y;
                if (fabsf(delta_x_f) >= (float)width_px || fabsf(delta_y_f) >= (float)height_px) {
                    early_reason = HOKKA_DAMAGE_FALLBACK_LARGE_SCROLL;
                } else {
                    scroll_dx = (int32_t)delta_x_f;
                    scroll_dy = (int32_t)delta_y_f;
                }
            }
        }
    }

    if (early_reason != HOKKA_DAMAGE_FALLBACK_NONE) {
        if (commit_in_place) {
            hokka_damage_tracker_commit(tracker, width_px, height_px, scale, scroll_x, scroll_y);
        }
        finalize_full_fallback(out_plan, early_reason, start_us);
        return;
    }

    out_plan->scroll_delta_x_px = scroll_dx;
    out_plan->scroll_delta_y_px = scroll_dy;
    out_plan->can_reuse_scroll = (scroll_dx != 0 || scroll_dy != 0) ? 1 : 0;

    // Newly exposed strips from exact integer scroll translation.
    if (scroll_dy > 0) {
        hokka_damage_region_add(&out_plan->region,
                                (HokkaDamageRect){0, height_px - scroll_dy, width_px, height_px});
    } else if (scroll_dy < 0) {
        hokka_damage_region_add(&out_plan->region,
                                (HokkaDamageRect){0, 0, width_px, -scroll_dy});
    }
    if (scroll_dx > 0) {
        hokka_damage_region_add(&out_plan->region,
                                (HokkaDamageRect){width_px - scroll_dx, 0, width_px, height_px});
    } else if (scroll_dx < 0) {
        hokka_damage_region_add(&out_plan->region,
                                (HokkaDamageRect){0, 0, -scroll_dx, height_px});
    }

    // Single-pass diff in canonical paint order (updating snapshot in-place if requested).
    uint32_t prev_count = tracker->prev_item_count;
    uint32_t common = cur_count < prev_count ? cur_count : prev_count;
    int force_full_unsupported = 0;

    for (uint32_t index = 0; index < common; index++) {
        HokkaDamageItemSnapshot prev = tracker->prev_items[index];
        HokkaDamageItemSnapshot cur = snapshot_scene_item(index, scroll_x, scroll_y, scale);
        if (commit_in_place) tracker->prev_items[index] = cur;

        if (prev.screen_x0 == DAMAGE_SENTINEL_UNBOUNDED ||
            cur.screen_x0 == DAMAGE_SENTINEL_UNBOUNDED) {
            force_full_unsupported = 1;
            continue;
        }

        int unchanged =
            (prev.hash_primary == cur.hash_primary &&
             prev.hash_secondary == cur.hash_secondary &&
             (prev.screen_x0 - scroll_dx) == cur.screen_x0 &&
             (prev.screen_y0 - scroll_dy) == cur.screen_y0 &&
             (prev.screen_x1 - scroll_dx) == cur.screen_x1 &&
             (prev.screen_y1 - scroll_dy) == cur.screen_y1);
        if (unchanged) continue;

        HokkaDamageRect old_shifted = {
            prev.screen_x0 - scroll_dx,
            prev.screen_y0 - scroll_dy,
            prev.screen_x1 - scroll_dx,
            prev.screen_y1 - scroll_dy,
        };
        HokkaDamageRect new_bounds = {
            cur.screen_x0, cur.screen_y0, cur.screen_x1, cur.screen_y1
        };
        hokka_damage_region_add(&out_plan->region, old_shifted);
        hokka_damage_region_add(&out_plan->region, new_bounds);
    }

    for (uint32_t index = common; index < prev_count; index++) {
        HokkaDamageItemSnapshot prev = tracker->prev_items[index];
        if (prev.screen_x0 == DAMAGE_SENTINEL_UNBOUNDED) {
            force_full_unsupported = 1;
            continue;
        }
        HokkaDamageRect old_shifted = {
            prev.screen_x0 - scroll_dx,
            prev.screen_y0 - scroll_dy,
            prev.screen_x1 - scroll_dx,
            prev.screen_y1 - scroll_dy,
        };
        hokka_damage_region_add(&out_plan->region, old_shifted);
    }

    for (uint32_t index = common; index < cur_count; index++) {
        HokkaDamageItemSnapshot cur = snapshot_scene_item(index, scroll_x, scroll_y, scale);
        if (commit_in_place) tracker->prev_items[index] = cur;
        if (cur.screen_x0 == DAMAGE_SENTINEL_UNBOUNDED) {
            force_full_unsupported = 1;
            continue;
        }
        HokkaDamageRect new_bounds = {
            cur.screen_x0, cur.screen_y0, cur.screen_x1, cur.screen_y1
        };
        hokka_damage_region_add(&out_plan->region, new_bounds);
    }

    if (commit_in_place) {
        tracker->prev_item_count = cur_count;
        tracker->prev_width_px = width_px;
        tracker->prev_height_px = height_px;
        tracker->prev_scale = scale;
        tracker->prev_scroll_x = scroll_x;
        tracker->prev_scroll_y = scroll_y;
        tracker->prev_canvas_bg = canvas_bg;
        tracker->prev_selection_hash = overlay_hash;
        tracker->surface_valid = 1;
    }

    if (force_full_unsupported) {
        finalize_full_fallback(out_plan, HOKKA_DAMAGE_FALLBACK_UNSUPPORTED_OP, start_us);
        return;
    }

    out_plan->damaged_pixels = hokka_damage_region_area(&out_plan->region);
    out_plan->coverage_ratio = (out_plan->viewport_pixels > 0)
        ? (float)((double)out_plan->damaged_pixels / (double)out_plan->viewport_pixels)
        : 0.0f;

    float threshold = (tracker->fallback_ratio > 0.0f && tracker->fallback_ratio <= 1.0f)
        ? tracker->fallback_ratio
        : HOKKA_DAMAGE_DEFAULT_FALLBACK_RATIO;

    if (out_plan->region.is_full_viewport || out_plan->coverage_ratio >= threshold) {
        finalize_full_fallback(out_plan, HOKKA_DAMAGE_FALLBACK_COVERAGE_THRESH, start_us);
        return;
    }

    out_plan->is_full_repaint = 0;
    out_plan->is_no_op = (out_plan->region.count == 0 && !out_plan->can_reuse_scroll) ? 1 : 0;
    out_plan->fallback_reason = HOKKA_DAMAGE_FALLBACK_NONE;
    out_plan->analysis_wall_us = damage_now_us() - start_us;
}

void hokka_damage_tracker_commit(HokkaDamageTracker *tracker,
                                 int32_t width_px, int32_t height_px,
                                 float scale, float scroll_x, float scroll_y) {
    if (!tracker) return;
    if (scale < 0.25f) scale = 0.25f;

    uint32_t count = hokka_scene_count();
    if (count > HOKKA_DAMAGE_SNAP_CAP) {
        tracker->surface_valid = 0;
        tracker->prev_item_count = count;
        return;
    }
    uint32_t canvas_bg = hokka_canvas_bg_color();
    if ((canvas_bg >> 24) == 0) canvas_bg = 0xFFFFFFFFu;

    for (uint32_t index = 0; index < count; index++) {
        tracker->prev_items[index] = snapshot_scene_item(index, scroll_x, scroll_y, scale);
    }
    tracker->prev_item_count = count;
    tracker->prev_width_px = width_px;
    tracker->prev_height_px = height_px;
    tracker->prev_scale = scale;
    tracker->prev_scroll_x = scroll_x;
    tracker->prev_scroll_y = scroll_y;
    tracker->prev_canvas_bg = canvas_bg;
    tracker->prev_selection_hash = hash_overlays(scroll_x, scroll_y);
    tracker->surface_valid = 1;
}

// Shifts BGRA8 pixel buffer in-place by (-scroll_dx, -scroll_dy) pixels.
// Copy order prevents overwriting source rows/columns before they are read.
int hokka_damage_scroll_shift_bgra(uint8_t *pixels, uint32_t width_px, uint32_t height_px,
                                   uint32_t row_stride, int32_t scroll_dx, int32_t scroll_dy) {
    if (!pixels || width_px == 0 || height_px == 0) return 0;
    if (scroll_dx == 0 && scroll_dy == 0) return 0;
    int32_t width = (int32_t)width_px;
    int32_t height = (int32_t)height_px;
    if (abs(scroll_dx) >= width || abs(scroll_dy) >= height) return 0;

    int32_t copy_width = width - abs(scroll_dx);
    int32_t copy_height = height - abs(scroll_dy);
    size_t copy_bytes = (size_t)copy_width * 4u;
    int32_t source_x = scroll_dx > 0 ? scroll_dx : 0;
    int32_t dest_x = scroll_dx > 0 ? 0 : -scroll_dx;

    if (scroll_dy >= 0) {
        for (int32_t row = 0; row < copy_height; row++) {
            uint8_t *dest = pixels + (size_t)row * row_stride + (size_t)dest_x * 4u;
            const uint8_t *source = pixels + (size_t)(row + scroll_dy) * row_stride + (size_t)source_x * 4u;
            memmove(dest, source, copy_bytes);
        }
    } else {
        int32_t shift_y = -scroll_dy;
        for (int32_t row = copy_height - 1; row >= 0; row--) {
            uint8_t *dest = pixels + (size_t)(row + shift_y) * row_stride + (size_t)dest_x * 4u;
            const uint8_t *source = pixels + (size_t)row * row_stride + (size_t)source_x * 4u;
            memmove(dest, source, copy_bytes);
        }
    }
    return 1;
}
