// ============================================================================
// src/render/compositing/damage.c — Backend-independent conservative incremental damage analysis
// ============================================================================
//
// WHY
//   Implements Experiment 008's Algebra of Damage over Hokka's authoritative
//   Scene IR [M:Y5] without duplicating the display list or allocating heap
//   memory [M:I1]. Version 2 removes three costs the 008 evaluation measured:
//   positional diffing (6–9x overestimate on mid-list insert/delete), hashing
//   every off-screen text run on every frame (122–173 µs p95), and full
//   repaints for documents past 1,800 items or for any selection change.
//
// WHAT
//   1. Tokenize: one walk over Scene IR. Items, opacity-group brackets and
//      overlays whose footprint touches the viewport become tokens
//      (content key + screen footprint). Off-screen items are never hashed.
//   2. Match: an order-preserving two-pointer match with a bounded resync
//      window pairs equal tokens of the previous and current frame. Unmatched
//      tokens are the damage. Scroll-only frames match in one linear pass.
//   3. Move (opt-in, tracker->allow_moves): unmatched tokens that reappear
//      with equal shape at one integer offset become a single pixel copy when
//      everything else over the copied area paints one constant colour.
//   4. Region: a 16-rect list that merges only when the merge wastes few
//      pixels; overflow merges the cheapest pair; area is the exact union.
//   5. In-place BGRA8 scroll shift and move copy (`memmove`) for CPU surfaces.
//
// WHERE
//   macos/wgpu_renderer.m / research/rendering-008/ ──calls──▶ host/damage.c
//
// INVARIANTS
//   - Leaf C only; never calls Goose from callbacks [M:Y8].
//   - Zero heap allocations; sizeof(HokkaDamageTracker) <= 64 KiB.
//   - Soundness: a pixel outside the damage sees, in paint order, exactly the
//     same tokens (equal keys, equal footprints) in both frames, so it is
//     unchanged. This needs (a) an order-preserving match, (b) a group-end
//     token whose footprint is the union of its bounds and its descendants'
//     footprints, and (c) children painted inside their group bounds plus
//     their own paint margins. Anything else fails closed to a full repaint.
//   - Scroll reuse and moves also need a translation-invariant painter: an
//     integer pixel shift of an item must shift its pixels exactly. All
//     analyzer edges are computed in double from the f32 inputs (f32 edge
//     sums lose a whole row at some offsets), and scroll reuse is refused
//     for a frame when any visible item's f32 painter-model pixel edges do
//     not translate by exactly the scroll delta (see check_reuse).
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

#include "render/compositing/damage.h"
#include "hokka_core.h"
#include "engine/images/decoder.h"
#include "render/rasterization/cpu/scene_painter.h"

_Static_assert(sizeof(HokkaDamageTracker) <= 65536,
               "HokkaDamageTracker metadata must stay within 64 KiB budget");

#define SCENE_RECT        1
#define SCENE_TEXT        2
#define SCENE_IMAGE       3
#define SCENE_GROUP_BEGIN 4
#define SCENE_GROUP_END   5
#define SCENE_RANGE_TRACK 6
#define SCENE_RANGE_THUMB 7

#define DAMAGE_COORD_CLAMP_LIMIT 1000000.0
// Deepest opacity-group nesting the tokenizer tracks before failing closed.
#define DAMAGE_GROUP_DEPTH_MAX   32
// Tokens searched ahead when the two frames disagree; shrinks after misses.
#define DAMAGE_RESYNC_WINDOW_MAX 32u
// Tokens added between exact-area checks for the early coverage exit.
#define DAMAGE_AREA_CHECK_EVERY  16u

// Key seeds keep token kinds apart even when their fields coincide.
#define KEY_SEED_ITEM        0x9E3779B97F4A7C15ull
#define KEY_SEED_GROUP_END   0xD6E8FEB86659FD93ull
#define KEY_SEED_SELECTION   0xA0761D6478BD642Full
#define KEY_SEED_HIGHLIGHT   0xE7037ED1A0B428DBull
#define KEY_SEED_SHAPE       0x8EBC6AF09C88C6E3ull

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

// ---- Rectangles ---------------------------------------------------------------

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

static inline HokkaDamageRect rect_intersection(HokkaDamageRect first, HokkaDamageRect second) {
    HokkaDamageRect overlap = {
        first.x0 > second.x0 ? first.x0 : second.x0,
        first.y0 > second.y0 ? first.y0 : second.y0,
        first.x1 < second.x1 ? first.x1 : second.x1,
        first.y1 < second.y1 ? first.y1 : second.y1,
    };
    return overlap;
}

static inline int rect_contains(HokkaDamageRect outer, HokkaDamageRect inner) {
    return outer.x0 <= inner.x0 && outer.y0 <= inner.y0 &&
           outer.x1 >= inner.x1 && outer.y1 >= inner.y1;
}

// Pixels a bounding-box merge of `first` and `second` would paint that neither covers.
static inline int64_t merge_waste_px(HokkaDamageRect first, HokkaDamageRect second) {
    int64_t covered = rect_area_px(first) + rect_area_px(second) -
                      rect_area_px(rect_intersection(first, second));
    return rect_area_px(rect_union(first, second)) - covered;
}

// Clamps a double coordinate into safe integer range to prevent UB on
// cast/subtraction. NaN expands to the near clamp on the floor side and the
// far clamp on the ceil side, so a non-finite edge widens the rectangle
// instead of casting NaN to int32 (undefined behaviour).
static inline int32_t clamp_double_to_int32_floor(double value) {
    if (isnan(value) || value <= -DAMAGE_COORD_CLAMP_LIMIT) return -(int32_t)DAMAGE_COORD_CLAMP_LIMIT;
    if (value >= DAMAGE_COORD_CLAMP_LIMIT) return (int32_t)DAMAGE_COORD_CLAMP_LIMIT;
    return (int32_t)floor(value);
}

static inline int32_t clamp_double_to_int32_ceil(double value) {
    if (isnan(value) || value >= DAMAGE_COORD_CLAMP_LIMIT) return (int32_t)DAMAGE_COORD_CLAMP_LIMIT;
    if (value <= -DAMAGE_COORD_CLAMP_LIMIT) return -(int32_t)DAMAGE_COORD_CLAMP_LIMIT;
    return (int32_t)ceil(value);
}

// ---- Region -------------------------------------------------------------------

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

// Merges are free below this many wasted pixels: one extra clipped pass costs
// about as much as rasterizing ~1% of the viewport (Phase 008.6, ~5.8 µs/rect).
static int64_t merge_slack_px(const HokkaDamageRegion *region) {
    int64_t viewport_px = (int64_t)region->viewport_width * (int64_t)region->viewport_height;
    int64_t slack = viewport_px / 96;
    return slack > 256 ? slack : 256;
}

static void region_remove_at(HokkaDamageRegion *region, uint32_t index) {
    region->rects[index] = region->rects[region->count - 1];
    region->count--;
}

// Adds a conservative integer rectangle to `region`.
//
// Cost        O(K) per merge round, O(K^2) on overflow, K = 16.
void hokka_damage_region_add(HokkaDamageRegion *region, HokkaDamageRect rect) {
    if (!region || region->is_full_viewport) return;
    rect = rect_clip_to_viewport(rect, region->viewport_width, region->viewport_height);
    if (rect_is_empty(rect)) return;
    int64_t slack = merge_slack_px(region);

    // 1. Absorb containment and merge while the cheapest merge wastes <= slack.
    //    A merged rect can absorb or merge further rects, so repeat to a fixpoint.
    for (;;) {
        for (uint32_t index = 0; index < region->count; index++) {
            if (rect_contains(region->rects[index], rect)) return;
        }
        for (uint32_t index = region->count; index-- > 0;) {
            if (rect_contains(rect, region->rects[index])) region_remove_at(region, index);
        }
        uint32_t best_index = UINT32_MAX;
        int64_t best_waste = INT64_MAX;
        for (uint32_t index = 0; index < region->count; index++) {
            int64_t waste = merge_waste_px(region->rects[index], rect);
            if (waste < best_waste) { best_waste = waste; best_index = index; }
        }
        if (best_index == UINT32_MAX || best_waste > slack) break;
        rect = rect_union(rect, region->rects[best_index]);
        region_remove_at(region, best_index);
        region->merge_count++;
    }

    // 2. Append when capacity allows.
    if (region->count < HOKKA_DAMAGE_MAX_RECTS) {
        region->rects[region->count++] = rect;
        return;
    }

    // 3. Overflow: merge the cheapest pair among the K rects and `rect`.
    HokkaDamageRect candidates[HOKKA_DAMAGE_MAX_RECTS + 1];
    memcpy(candidates, region->rects, sizeof(region->rects));
    candidates[HOKKA_DAMAGE_MAX_RECTS] = rect;
    uint32_t total = HOKKA_DAMAGE_MAX_RECTS + 1, best_first = 0, best_second = 1;
    int64_t best_waste = INT64_MAX;
    for (uint32_t first = 0; first < total; first++) {
        for (uint32_t second = first + 1; second < total; second++) {
            int64_t waste = merge_waste_px(candidates[first], candidates[second]);
            if (waste < best_waste) { best_waste = waste; best_first = first; best_second = second; }
        }
    }
    candidates[best_first] = rect_union(candidates[best_first], candidates[best_second]);
    candidates[best_second] = candidates[total - 1];
    memcpy(region->rects, candidates, sizeof(region->rects));
    region->count = HOKKA_DAMAGE_MAX_RECTS;
    region->merge_count++;
}

// Sorts `values[0..count)` ascending (count <= 32, insertion sort).
static void sort_int32(int32_t *values, uint32_t count) {
    for (uint32_t index = 1; index < count; index++) {
        int32_t value = values[index];
        uint32_t slot = index;
        while (slot > 0 && values[slot - 1] > value) { values[slot] = values[slot - 1]; slot--; }
        values[slot] = value;
    }
}

// Returns the exact pixel area of the union of `region` (rects may overlap).
//
// Cost        O(K^2) over x-slabs, K = 16.
int64_t hokka_damage_region_area(const HokkaDamageRegion *region) {
    if (!region) return 0;
    int64_t viewport_px = (int64_t)region->viewport_width * (int64_t)region->viewport_height;
    if (region->is_full_viewport) return viewport_px;
    if (region->count <= 1) return region->count ? rect_area_px(region->rects[0]) : 0;

    // 1. Slab boundaries: every distinct x edge.
    int32_t edges[2 * HOKKA_DAMAGE_MAX_RECTS];
    uint32_t edge_count = 0;
    for (uint32_t index = 0; index < region->count; index++) {
        edges[edge_count++] = region->rects[index].x0;
        edges[edge_count++] = region->rects[index].x1;
    }
    sort_int32(edges, edge_count);

    // 2. Per slab, sum the merged y-intervals of rects spanning it.
    int64_t area = 0;
    for (uint32_t slab = 0; slab + 1 < edge_count; slab++) {
        int32_t slab_x0 = edges[slab], slab_x1 = edges[slab + 1];
        if (slab_x0 == slab_x1) continue;
        int32_t starts[HOKKA_DAMAGE_MAX_RECTS], ends[HOKKA_DAMAGE_MAX_RECTS];
        uint32_t interval_count = 0;
        for (uint32_t index = 0; index < region->count; index++) {
            HokkaDamageRect rect = region->rects[index];
            if (rect.x0 <= slab_x0 && rect.x1 >= slab_x1 && rect.y0 < rect.y1) {
                starts[interval_count] = rect.y0;
                ends[interval_count] = rect.y1;
                interval_count++;
            }
        }
        // Insertion-sort intervals by start, carrying ends along.
        for (uint32_t index = 1; index < interval_count; index++) {
            int32_t start = starts[index], end = ends[index];
            uint32_t slot = index;
            while (slot > 0 && starts[slot - 1] > start) {
                starts[slot] = starts[slot - 1]; ends[slot] = ends[slot - 1]; slot--;
            }
            starts[slot] = start; ends[slot] = end;
        }
        int64_t covered = 0;
        int32_t run_start = 0, run_end = INT32_MIN;
        for (uint32_t index = 0; index < interval_count; index++) {
            if (starts[index] > run_end) {
                if (run_end > run_start) covered += run_end - run_start;
                run_start = starts[index];
                run_end = ends[index];
            } else if (ends[index] > run_end) {
                run_end = ends[index];
            }
        }
        if (run_end > run_start) covered += run_end - run_start;
        area += covered * (int64_t)(slab_x1 - slab_x0);
    }
    return area > viewport_px ? viewport_px : area;
}

// ---- Content keys -------------------------------------------------------------

// One mixing step; a bijection of `key` for a fixed `word`, so two inputs that
// differ in a single word never collide.
static inline uint64_t key_mix(uint64_t key, uint64_t word) {
    key ^= word;
    key *= 0xFF51AFD7ED558CCDull;
    key ^= key >> 32;
    return key;
}

// Final avalanche (MurmurHash3 fmix64).
static inline uint64_t key_finish(uint64_t key) {
    key ^= key >> 33;
    key *= 0xFF51AFD7ED558CCDull;
    key ^= key >> 33;
    key *= 0xC4CEB9FE1A85EC53ull;
    key ^= key >> 33;
    return key;
}

static inline uint32_t float_bits(float value) {
    uint32_t bits = 0;
    if (value == 0.0f) value = 0.0f;   // -0 and +0 paint the same
    memcpy(&bits, &value, sizeof(bits));
    return bits;
}

static inline uint64_t float_pair(float first, float second) {
    return (uint64_t)float_bits(first) | ((uint64_t)float_bits(second) << 32);
}

// Mixes `length` bytes eight at a time (~8x fewer dependent steps than byte FNV).
static uint64_t key_mix_bytes(uint64_t key, const uint8_t *bytes, int64_t length) {
    if (!bytes || length <= 0) return key_mix(key, 0);
    key = key_mix(key, (uint64_t)length);
    while (length >= 8) {
        uint64_t word;
        memcpy(&word, bytes, sizeof(word));
        key = key_mix(key, word);
        bytes += 8;
        length -= 8;
    }
    if (length > 0) {
        uint64_t word = 0;
        memcpy(&word, bytes, (size_t)length);
        key = key_mix(key, word);
    }
    return key;
}

typedef struct {
    uint64_t content_key;   // scroll-independent: equal keys paint equal pixels
    uint64_t shape_key;     // position-free + sub-pixel phase: equal up to integer moves
} ItemKeys;

// Keys of Scene IR item `index`. Every field that changes its pixels is mixed
// once; the content key then adds the document position and absolute clip, the
// shape key adds the clip relative to the item and the physical sub-pixel phase.
static ItemKeys scene_item_keys(uint32_t index, const SceneItem_g *item,
                                float scroll_x, float scroll_y, float scale) {
    uint64_t state = KEY_SEED_ITEM;
    state = key_mix(state, (uint64_t)item->kind_g | ((uint64_t)item->is_monospace_g << 8) |
                           ((uint64_t)item->is_italic_g << 16) | ((uint64_t)item->text_deco_g << 24) |
                           ((uint64_t)item->font_weight_g << 32));
    state = key_mix(state, float_pair(item->w_g, item->h_g));
    state = key_mix(state, (uint64_t)item->color_g | ((uint64_t)item->border_color_g << 32));
    state = key_mix(state, float_pair(item->border_width_g, item->radius_g));
    state = key_mix(state, float_pair(item->opacity_g, item->font_size_g));
    state = key_mix(state, float_pair(item->clip_w_g, item->clip_h_g));
    if (item->kind_g == SCENE_TEXT) {
        int64_t text_length = 0;
        const uint8_t *text_bytes = hokka_scene_text(index, &text_length);
        state = key_mix_bytes(state, text_bytes, text_length);
        int64_t family_length = 0;
        const uint8_t *family_bytes = hokka_scene_font_family(index, &family_length);
        state = key_mix_bytes(state, family_bytes, family_length);
    } else if (item->kind_g == SCENE_IMAGE) {
        state = key_mix(state, (uint64_t)item->img_id_g);
        state = key_mix(state, hokka_image_generation(item->img_id_g));
        state = key_mix(state, float_pair(item->src_x_g, item->src_y_g));
        state = key_mix(state, float_pair(item->src_w_g, item->src_h_g));
    }

    ItemKeys keys;
    uint64_t content = key_mix(state, float_pair(item->x_g, item->y_g));
    keys.content_key = key_finish(key_mix(content, float_pair(item->clip_x_g, item->clip_y_g)));

    // 1. Clip relative to the item, so a clipped item that moves with its clip
    //    keeps its shape; an unclipped item hashes no clip origin at all.
    int is_clipped = item->clip_w_g >= 0.0f && item->clip_h_g >= 0.0f;
    uint64_t shape = key_mix(state, KEY_SEED_SHAPE);
    shape = key_mix(shape, is_clipped ? float_pair(item->clip_x_g - item->x_g, item->clip_y_g - item->y_g) : 0);
    // 2. Sub-pixel phase of the physical origin, computed in double from the
    //    f32 inputs (subtracting in f32 first would round the phase): a move
    //    reuses pixels only if it is an exact integer pixel translation.
    double origin_x = ((double)item->x_g - (double)scroll_x) * (double)scale;
    double origin_y = ((double)item->y_g - (double)scroll_y) * (double)scale;
    shape = key_mix(shape, float_pair((float)(origin_x - floor(origin_x)), (float)(origin_y - floor(origin_y))));
    keys.shape_key = key_finish(shape) | 1u;   // never 0: 0 marks unmovable tokens
    return keys;
}

// ---- Footprints ---------------------------------------------------------------

// Conservative outward screen footprint of `item` in physical pixels.
// Matches host/scene_painter.c culling pads (32 logical px X for text, 4 +
// border_width otherwise) and CoreText descender overhang (0.40 * font_size).
// Edges are computed in double from the f32 inputs and expanded by one
// physical pixel: f32 edge sums (e.g. clip_x + clip_w at large document
// offsets) round across an integer boundary and would otherwise exclude a
// painted row, and the painter's own f32 origin can differ from the real
// edge by a fraction of a pixel. The one-pixel expansion is constant, so
// footprints still compare exactly under integer scroll translation.
static HokkaDamageRect scene_item_footprint(const SceneItem_g *item,
                                            float scroll_x, float scroll_y, float scale) {
    double font_size = (item->font_size_g > 4.0f && isfinite(item->font_size_g)) ? (double)item->font_size_g : 16.0;
    double border_pad = (item->border_width_g > 0.0f) ? (double)item->border_width_g : 0.0;
    double pad_x = (item->kind_g == SCENE_TEXT) ? 32.0 : (4.0 + border_pad);
    double pad_y = (item->kind_g == SCENE_TEXT) ? fmax(8.0, font_size * 0.40) : (4.0 + border_pad);
    double scale_d = (double)scale;

    double screen_x0 = ((double)item->x_g - (double)scroll_x - pad_x) * scale_d;
    double screen_y0 = ((double)item->y_g - (double)scroll_y - pad_y) * scale_d;
    double screen_x1 = ((double)item->x_g + (double)item->w_g - (double)scroll_x + pad_x) * scale_d;
    double screen_y1 = ((double)item->y_g + (double)item->h_g - (double)scroll_y + pad_y) * scale_d;

    if (item->clip_w_g >= 0.0f && item->clip_h_g >= 0.0f &&
        isfinite(item->clip_x_g) && isfinite(item->clip_y_g) &&
        isfinite(item->clip_w_g) && isfinite(item->clip_h_g)) {
        double clip_x0 = ((double)item->clip_x_g - (double)scroll_x) * scale_d;
        double clip_y0 = ((double)item->clip_y_g - (double)scroll_y) * scale_d;
        double clip_x1 = ((double)item->clip_x_g + (double)item->clip_w_g - (double)scroll_x) * scale_d;
        double clip_y1 = ((double)item->clip_y_g + (double)item->clip_h_g - (double)scroll_y) * scale_d;
        if (clip_x0 > screen_x0) screen_x0 = clip_x0;
        if (clip_y0 > screen_y0) screen_y0 = clip_y0;
        if (clip_x1 < screen_x1) screen_x1 = clip_x1;
        if (clip_y1 < screen_y1) screen_y1 = clip_y1;
    }

    HokkaDamageRect footprint = {
        clamp_double_to_int32_floor(screen_x0) - 1, clamp_double_to_int32_floor(screen_y0) - 1,
        clamp_double_to_int32_ceil(screen_x1) + 1, clamp_double_to_int32_ceil(screen_y1) + 1,
    };
    return footprint;
}

// Pixels where `item` (a rect or a group bracket) paints one constant colour:
// its box inset by border and corner radius, inside its clip, rounded inward.
// Empty for every other kind. Used only to validate pixel moves.
static HokkaDamageRect scene_item_uniform_area(const SceneItem_g *item,
                                               float scroll_x, float scroll_y, float scale) {
    HokkaDamageRect empty = {0, 0, 0, 0};
    if (item->kind_g != SCENE_RECT && item->kind_g != SCENE_GROUP_BEGIN) return empty;
    double inset = 0.0;
    if (item->kind_g == SCENE_RECT) {
        inset = (item->border_width_g > 0.0f ? (double)item->border_width_g : 0.0) +
                (item->radius_g > 0.0f ? (double)item->radius_g : 0.0);
    }
    double left = (double)item->x_g + inset, top = (double)item->y_g + inset;
    double right = (double)item->x_g + (double)item->w_g - inset;
    double bottom = (double)item->y_g + (double)item->h_g - inset;
    if (item->clip_w_g >= 0.0f && item->clip_h_g >= 0.0f) {
        left = fmax(left, (double)item->clip_x_g);
        top = fmax(top, (double)item->clip_y_g);
        right = fmin(right, (double)item->clip_x_g + (double)item->clip_w_g);
        bottom = fmin(bottom, (double)item->clip_y_g + (double)item->clip_h_g);
    }
    // Edges in double, then shrunk by one physical pixel: the uniform claim
    // must stay inside the area the painter actually fills with one colour,
    // and f32 rounding can move a painter edge by a fraction of a pixel.
    double scale_d = (double)scale;
    HokkaDamageRect area = {
        clamp_double_to_int32_ceil((left - (double)scroll_x) * scale_d) + 1,
        clamp_double_to_int32_ceil((top - (double)scroll_y) * scale_d) + 1,
        clamp_double_to_int32_floor((right - (double)scroll_x) * scale_d) - 1,
        clamp_double_to_int32_floor((bottom - (double)scroll_y) * scale_d) - 1,
    };
    return rect_is_empty(area) ? empty : area;
}

// Footprint of an overlay rect drawn in document coordinates with `pad` logical px.
// Edges in double and expanded by one physical pixel, like scene_item_footprint.
static HokkaDamageRect overlay_footprint(float x, float y, float width, float height, float pad,
                                         float scroll_x, float scroll_y, float scale) {
    double scale_d = (double)scale;
    HokkaDamageRect footprint = {
        clamp_double_to_int32_floor(((double)x - (double)scroll_x - (double)pad) * scale_d) - 1,
        clamp_double_to_int32_floor(((double)y - (double)scroll_y - (double)pad) * scale_d) - 1,
        clamp_double_to_int32_ceil(((double)x + (double)width - (double)scroll_x + (double)pad) * scale_d) + 1,
        clamp_double_to_int32_ceil(((double)y + (double)height - (double)scroll_y + (double)pad) * scale_d) + 1,
    };
    return footprint;
}

static inline int footprint_touches(HokkaDamageRect footprint, HokkaDamageRect area) {
    return footprint.x0 < area.x1 && footprint.x1 > area.x0 &&
           footprint.y0 < area.y1 && footprint.y1 > area.y0 &&
           footprint.x0 < footprint.x1 && footprint.y0 < footprint.y1;
}

// ---- Tokenizer ----------------------------------------------------------------

typedef struct {
    HokkaDamageToken *tokens;
    HokkaDamageRect *uniform_areas;   // optional, parallel to tokens (move validation)
    uint32_t capacity;
    uint32_t count;
    HokkaDamageFallbackReason failure;
    // Exact-shift gate state (set only when scroll reuse is possible): the
    // previous frame's scroll and the integer physical delta to this frame.
    float previous_scroll_x;
    float previous_scroll_y;
    int32_t shift_dx_px;
    int32_t shift_dy_px;
    uint8_t require_exact_shift;
    uint8_t shift_inexact;   // a visible item's painter edges do not translate exactly
} TokenSink;

static inline void emit_token(TokenSink *sink, uint64_t content_key, uint64_t shape_key,
                              HokkaDamageRect footprint, HokkaDamageRect uniform_area) {
    if (sink->failure != HOKKA_DAMAGE_FALLBACK_NONE) return;
    if (sink->count >= sink->capacity) {
        sink->failure = HOKKA_DAMAGE_FALLBACK_SNAPSHOT_CAP;
        return;
    }
    HokkaDamageToken token = {content_key, shape_key, footprint.x0, footprint.y0, footprint.x1, footprint.y1};
    if (sink->uniform_areas) sink->uniform_areas[sink->count] = uniform_area;
    sink->tokens[sink->count++] = token;
}

typedef struct {
    uint64_t key;
    HokkaDamageRect footprint;
    HokkaDamageRect uniform_area;
    uint8_t emitted;   // 0 when the whole group is off-screen (no tokens)
} OpenGroup;

// True if the painter-model pixel edges of one painted box translate by
// exactly (`shift_dx_px`, `shift_dy_px`) between the previous and current
// scroll. The painter model mirrors host/scene_painter.c: f32 origin
// (coordinate - scroll), f32 origin+size edges, scaled to physical pixels.
// Scroll reuse shifts the whole buffer, so one flipped edge row (f32 sums
// rounding across an integer boundary at some offsets) would leave a stale
// row that no token damage covers; the caller fails closed for the frame.
//
// Cost        O(1) per checked box.
static int painter_edges_translate_exactly(float x, float y, float width, float height,
                                           int has_clip, float clip_x, float clip_y,
                                           float clip_w, float clip_h,
                                           float scroll_x, float scroll_y,
                                           float previous_scroll_x, float previous_scroll_y,
                                           int32_t shift_dx_px, int32_t shift_dy_px,
                                           float scale) {
    if (!isfinite(scale)) return 0;
    double scale_d = (double)scale;
    float origin_x_new = x - scroll_x, origin_x_old = x - previous_scroll_x;
    float origin_y_new = y - scroll_y, origin_y_old = y - previous_scroll_y;
    float edge_x_new = origin_x_new + width, edge_x_old = origin_x_old + width;
    float edge_y_new = origin_y_new + height, edge_y_old = origin_y_old + height;
    if ((int64_t)clamp_double_to_int32_floor((double)origin_x_new * scale_d) !=
            (int64_t)clamp_double_to_int32_floor((double)origin_x_old * scale_d) - shift_dx_px ||
        (int64_t)clamp_double_to_int32_floor((double)origin_y_new * scale_d) !=
            (int64_t)clamp_double_to_int32_floor((double)origin_y_old * scale_d) - shift_dy_px ||
        (int64_t)clamp_double_to_int32_ceil((double)edge_x_new * scale_d) !=
            (int64_t)clamp_double_to_int32_ceil((double)edge_x_old * scale_d) - shift_dx_px ||
        (int64_t)clamp_double_to_int32_ceil((double)edge_y_new * scale_d) !=
            (int64_t)clamp_double_to_int32_ceil((double)edge_y_old * scale_d) - shift_dy_px) {
        return 0;
    }
    if (has_clip) {
        float clip_origin_x_new = clip_x - scroll_x, clip_origin_x_old = clip_x - previous_scroll_x;
        float clip_origin_y_new = clip_y - scroll_y, clip_origin_y_old = clip_y - previous_scroll_y;
        float clip_edge_x_new = clip_origin_x_new + clip_w, clip_edge_x_old = clip_origin_x_old + clip_w;
        float clip_edge_y_new = clip_origin_y_new + clip_h, clip_edge_y_old = clip_origin_y_old + clip_h;
        if ((int64_t)clamp_double_to_int32_floor((double)clip_origin_x_new * scale_d) !=
                (int64_t)clamp_double_to_int32_floor((double)clip_origin_x_old * scale_d) - shift_dx_px ||
            (int64_t)clamp_double_to_int32_floor((double)clip_origin_y_new * scale_d) !=
                (int64_t)clamp_double_to_int32_floor((double)clip_origin_y_old * scale_d) - shift_dy_px ||
            (int64_t)clamp_double_to_int32_ceil((double)clip_edge_x_new * scale_d) !=
                (int64_t)clamp_double_to_int32_ceil((double)clip_edge_x_old * scale_d) - shift_dx_px ||
            (int64_t)clamp_double_to_int32_ceil((double)clip_edge_y_new * scale_d) !=
                (int64_t)clamp_double_to_int32_ceil((double)clip_edge_y_old * scale_d) - shift_dy_px) {
            return 0;
        }
    }
    return 1;
}

// Marks the sink shift-inexact when this box's painter edges do not translate
// exactly under the frame's scroll delta (no-op unless the gate is armed).
static void sink_check_exact_shift(TokenSink *sink, float x, float y, float width, float height,
                                   int has_clip, float clip_x, float clip_y, float clip_w, float clip_h,
                                   float scroll_x, float scroll_y, float scale) {
    if (!sink->require_exact_shift || sink->shift_inexact) return;
    if (!painter_edges_translate_exactly(x, y, width, height, has_clip, clip_x, clip_y, clip_w, clip_h,
                                         scroll_x, scroll_y,
                                         sink->previous_scroll_x, sink->previous_scroll_y,
                                         sink->shift_dx_px, sink->shift_dy_px, scale)) {
        sink->shift_inexact = 1;
    }
}

// Union of the footprints of the leaf descendants of the group beginning at
// `begin_index`, in screen coordinates. Group bounds alone undercover child
// paint margins (text descenders, border strokes), so group tokens use this
// union merged with the bounds footprint.
//
// Cost        O(group size); called once per visible group begin.
static HokkaDamageRect group_descendant_union(uint32_t begin_index, uint32_t item_count,
                                              float scroll_x, float scroll_y, float scale) {
    HokkaDamageRect united = {0, 0, 0, 0};
    uint32_t depth = 1;
    for (uint32_t index = begin_index + 1; index < item_count && depth > 0; index++) {
        SceneItem_g child = hokka_scene_item(index);
        if (child.kind_g == SCENE_GROUP_BEGIN) { depth++; continue; }
        if (child.kind_g == SCENE_GROUP_END) { depth--; continue; }
        if (child.kind_g != SCENE_RECT && child.kind_g != SCENE_TEXT && child.kind_g != SCENE_IMAGE && child.kind_g != SCENE_RANGE_TRACK && child.kind_g != SCENE_RANGE_THUMB) continue;
        if (!isfinite(child.x_g) || !isfinite(child.y_g) || !isfinite(child.w_g) ||
            !isfinite(child.h_g) || !isfinite(child.border_width_g)) continue;  // the main walk fails closed
        united = rect_union(united, scene_item_footprint(&child, scroll_x, scroll_y, scale));
    }
    return united;
}

// Walks Scene IR once in paint order and emits a token for every paint step
// whose footprint touches `viewport`: leaf items, both brackets of each visible
// opacity group, then selection and DevTools highlight overlays.
//
// Fails       sink->failure = UNSUPPORTED_OP on non-finite geometry, unbounded or
//             unbalanced groups, or nesting deeper than DAMAGE_GROUP_DEPTH_MAX;
//             SNAPSHOT_CAP when more than `capacity` tokens are visible.
// Cost        O(items) footprint math; O(visible bytes) hashing.
static void tokenize_scene(TokenSink *sink, HokkaDamageRect viewport,
                           float scroll_x, float scroll_y, float scale) {
    static const HokkaDamageRect no_uniform_area = {0, 0, 0, 0};
    OpenGroup groups[DAMAGE_GROUP_DEPTH_MAX];
    uint32_t group_depth = 0;
    uint32_t hidden_depth = 0;   // >0 while inside an off-screen or transparent group
    uint32_t item_count = hokka_scene_count();

    for (uint32_t index = 0; index < item_count && sink->failure == HOKKA_DAMAGE_FALLBACK_NONE; index++) {
        SceneItem_g item = hokka_scene_item(index);
        if (!isfinite(item.x_g) || !isfinite(item.y_g) || !isfinite(item.w_g) ||
            !isfinite(item.h_g) || !isfinite(item.border_width_g)) {
            sink->failure = HOKKA_DAMAGE_FALLBACK_UNSUPPORTED_OP;
            break;
        }

        if (item.kind_g == SCENE_GROUP_BEGIN) {
            // skip: the painter culls a group by its bounds, so an unbounded
            // group's children could appear anywhere [M:0.5.2§10b].
            if (item.w_g <= 0.0f || item.h_g <= 0.0f || group_depth >= DAMAGE_GROUP_DEPTH_MAX) {
                sink->failure = HOKKA_DAMAGE_FALLBACK_UNSUPPORTED_OP;
                break;
            }
            HokkaDamageRect group_footprint = scene_item_footprint(&item, scroll_x, scroll_y, scale);
            if (hidden_depth == 0) {
                group_footprint = rect_union(group_footprint,
                                             group_descendant_union(index, item_count, scroll_x, scroll_y, scale));
            }
            OpenGroup group = {0, group_footprint, no_uniform_area, 0};
            if (hidden_depth == 0 && footprint_touches(group.footprint, viewport)) {
                sink_check_exact_shift(sink, item.x_g, item.y_g, item.w_g, item.h_g,
                                       item.clip_w_g >= 0.0f && item.clip_h_g >= 0.0f,
                                       item.clip_x_g, item.clip_y_g, item.clip_w_g, item.clip_h_g,
                                       scroll_x, scroll_y, scale);
                group.key = scene_item_keys(index, &item, scroll_x, scroll_y, scale).content_key;
                group.uniform_area = scene_item_uniform_area(&item, scroll_x, scroll_y, scale);
                group.emitted = 1;
                emit_token(sink, group.key, 0, group.footprint, group.uniform_area);
                // A transparent group paints nothing; its key carries the opacity.
                if (item.opacity_g <= 0.0f) hidden_depth = 1;
            } else if (hidden_depth > 0) {
                hidden_depth++;
            } else {
                hidden_depth = 1;
            }
            groups[group_depth++] = group;
            continue;
        }

        if (item.kind_g == SCENE_GROUP_END) {
            if (group_depth == 0) {
                sink->failure = HOKKA_DAMAGE_FALLBACK_UNSUPPORTED_OP;
                break;
            }
            OpenGroup group = groups[--group_depth];
            if (hidden_depth > 0 && !group.emitted) hidden_depth--;
            else if (hidden_depth > 0) hidden_depth = 0;   // closes the transparent group itself
            // The end bracket covers the whole group: if it is unmatched, every
            // child whose compositing changed is inside this footprint.
            if (group.emitted) {
                emit_token(sink, key_finish(key_mix(KEY_SEED_GROUP_END, group.key)), 0,
                           group.footprint, group.uniform_area);
            }
            continue;
        }

        if (hidden_depth > 0) continue;
        if (item.kind_g != SCENE_RECT && item.kind_g != SCENE_TEXT && item.kind_g != SCENE_IMAGE && item.kind_g != SCENE_RANGE_TRACK && item.kind_g != SCENE_RANGE_THUMB) continue;
        HokkaDamageRect footprint = scene_item_footprint(&item, scroll_x, scroll_y, scale);
        if (!footprint_touches(footprint, viewport)) continue;
        sink_check_exact_shift(sink, item.x_g, item.y_g, item.w_g, item.h_g,
                               item.clip_w_g >= 0.0f && item.clip_h_g >= 0.0f,
                               item.clip_x_g, item.clip_y_g, item.clip_w_g, item.clip_h_g,
                               scroll_x, scroll_y, scale);
        ItemKeys keys = scene_item_keys(index, &item, scroll_x, scroll_y, scale);
        HokkaDamageRect uniform_area = sink->uniform_areas
            ? scene_item_uniform_area(&item, scroll_x, scroll_y, scale) : no_uniform_area;
        emit_token(sink, keys.content_key, keys.shape_key, footprint, uniform_area);
    }
    if (sink->failure == HOKKA_DAMAGE_FALLBACK_NONE && group_depth != 0) {
        sink->failure = HOKKA_DAMAGE_FALLBACK_UNSUPPORTED_OP;
    }
    if (sink->failure != HOKKA_DAMAGE_FALLBACK_NONE) return;

    // Overlays paint last, over everything [M:0.5.2§9.2].
    uint32_t selection_count = hokka_selection_rect_count();
    for (uint32_t index = 0; index < selection_count; index++) {
        SelRect_g selection = hokka_selection_rect(index);
        if (!(selection.w_g > 0.0f && selection.h_g > 0.0f) ||
            !isfinite(selection.x_g) || !isfinite(selection.y_g)) continue;
        HokkaDamageRect footprint = overlay_footprint(selection.x_g, selection.y_g, selection.w_g,
                                                      selection.h_g, 4.0f, scroll_x, scroll_y, scale);
        if (!footprint_touches(footprint, viewport)) continue;
        sink_check_exact_shift(sink, selection.x_g, selection.y_g, selection.w_g, selection.h_g,
                               0, 0.0f, 0.0f, 0.0f, 0.0f, scroll_x, scroll_y, scale);
        uint64_t key = key_mix(KEY_SEED_SELECTION, float_pair(selection.x_g, selection.y_g));
        emit_token(sink, key_finish(key_mix(key, float_pair(selection.w_g, selection.h_g))), 0,
                   footprint, no_uniform_area);
    }
    float highlight_x = 0.0f, highlight_y = 0.0f, highlight_w = 0.0f, highlight_h = 0.0f;
    if (hokka_paint_get_highlight(&highlight_x, &highlight_y, &highlight_w, &highlight_h) &&
        isfinite(highlight_x) && isfinite(highlight_y)) {
        HokkaDamageRect footprint = overlay_footprint(highlight_x, highlight_y, highlight_w, highlight_h,
                                                      6.0f, scroll_x, scroll_y, scale);
        if (footprint_touches(footprint, viewport)) {
            sink_check_exact_shift(sink, highlight_x, highlight_y, highlight_w, highlight_h,
                                   0, 0.0f, 0.0f, 0.0f, 0.0f, scroll_x, scroll_y, scale);
            uint64_t key = key_mix(KEY_SEED_HIGHLIGHT, float_pair(highlight_x, highlight_y));
            emit_token(sink, key_finish(key_mix(key, float_pair(highlight_w, highlight_h))), 0,
                       footprint, no_uniform_area);
        }
    }
}

// ---- Token match --------------------------------------------------------------

#define TOKEN_IRRELEVANT (-2)   // outside the reused area: never matched, never damaged
#define TOKEN_UNMATCHED  (-1)

typedef struct {
    const HokkaDamageToken *previous;
    uint32_t previous_count;
    const HokkaDamageToken *current;
    uint32_t current_count;
    int32_t scroll_dx;
    int32_t scroll_dy;
    HokkaDamageRect reused;          // current-frame pixels copied from the previous frame
    int16_t previous_partner[HOKKA_DAMAGE_SNAP_CAP];   // matched current index, or TOKEN_*
    int16_t current_partner[HOKKA_DAMAGE_SNAP_CAP];    // matched previous index, or TOKEN_*
} TokenMatch;

static inline HokkaDamageRect token_footprint(const HokkaDamageToken *token) {
    HokkaDamageRect footprint = {token->screen_x0, token->screen_y0, token->screen_x1, token->screen_y1};
    return footprint;
}

static inline HokkaDamageRect rect_offset(HokkaDamageRect rect, int32_t dx, int32_t dy) {
    HokkaDamageRect moved = {rect.x0 + dx, rect.y0 + dy, rect.x1 + dx, rect.y1 + dy};
    return moved;
}

// Footprint of a previous-frame token in current-frame coordinates.
static inline HokkaDamageRect previous_footprint(const TokenMatch *match, uint32_t index) {
    return rect_offset(token_footprint(&match->previous[index]), -match->scroll_dx, -match->scroll_dy);
}

// True if previous token `previous_index` and current token `current_index` paint identically.
static inline int tokens_equal(const TokenMatch *match, uint32_t previous_index, uint32_t current_index) {
    const HokkaDamageToken *previous = &match->previous[previous_index];
    const HokkaDamageToken *current = &match->current[current_index];
    return previous->content_key == current->content_key &&
           previous->screen_x0 - match->scroll_dx == current->screen_x0 &&
           previous->screen_y0 - match->scroll_dy == current->screen_y0 &&
           previous->screen_x1 - match->scroll_dx == current->screen_x1 &&
           previous->screen_y1 - match->scroll_dy == current->screen_y1;
}

// Finds the first relevant previous token equal to current token `current_index`
// in (start, start + window]; returns UINT32_MAX if none.
static uint32_t find_previous(const TokenMatch *match, uint32_t start, uint32_t current_index, uint32_t window) {
    uint32_t seen = 0;
    for (uint32_t index = start + 1; index < match->previous_count && seen < window; index++) {
        if (match->previous_partner[index] == TOKEN_IRRELEVANT) continue;
        seen++;
        if (tokens_equal(match, index, current_index)) return index;
    }
    return UINT32_MAX;
}

// Finds the first relevant current token equal to previous token `previous_index`
// in (start, start + window]; returns UINT32_MAX if none.
static uint32_t find_current(const TokenMatch *match, uint32_t start, uint32_t previous_index, uint32_t window) {
    uint32_t seen = 0;
    for (uint32_t index = start + 1; index < match->current_count && seen < window; index++) {
        if (match->current_partner[index] == TOKEN_IRRELEVANT) continue;
        seen++;
        if (tokens_equal(match, previous_index, index)) return index;
    }
    return UINT32_MAX;
}

// Order-preserving greedy match of the two token sequences; fills the partner
// arrays. Every pair it matches is equal and pairs never cross, which is what
// soundness needs; the window only decides how much it re-finds after an
// insert or delete. Tokens outside the reused area cannot affect it (the
// exposed strip is repainted anyway), so they are skipped; scroll-only frames
// then align in one pass.
//
// Cost        O(n + m) when frames agree; O((n + m) * window) worst case, with
//             the window halving after each miss.
static void match_tokens(TokenMatch *match) {
    for (uint32_t index = 0; index < match->previous_count; index++) {
        int relevant = footprint_touches(previous_footprint(match, index), match->reused);
        match->previous_partner[index] = relevant ? TOKEN_UNMATCHED : TOKEN_IRRELEVANT;
    }
    for (uint32_t index = 0; index < match->current_count; index++) {
        int relevant = footprint_touches(token_footprint(&match->current[index]), match->reused);
        match->current_partner[index] = relevant ? TOKEN_UNMATCHED : TOKEN_IRRELEVANT;
    }

    uint32_t previous_index = 0, current_index = 0;
    uint32_t window = DAMAGE_RESYNC_WINDOW_MAX;
    for (;;) {
        while (previous_index < match->previous_count &&
               match->previous_partner[previous_index] == TOKEN_IRRELEVANT) previous_index++;
        while (current_index < match->current_count &&
               match->current_partner[current_index] == TOKEN_IRRELEVANT) current_index++;
        if (previous_index >= match->previous_count || current_index >= match->current_count) break;

        // 1. Same token in both frames: nothing to repaint.
        if (tokens_equal(match, previous_index, current_index)) {
            match->previous_partner[previous_index] = (int16_t)current_index;
            match->current_partner[current_index] = (int16_t)previous_index;
            previous_index++;
            current_index++;
            window = DAMAGE_RESYNC_WINDOW_MAX;
            continue;
        }

        // 2. Resync: was something inserted before the previous token, or was
        //    the current token preceded by deletions? Skip the shorter run.
        uint32_t inserted_until = find_current(match, current_index, previous_index, window);
        uint32_t deleted_until = find_previous(match, previous_index, current_index, window);
        if (inserted_until != UINT32_MAX &&
            (deleted_until == UINT32_MAX || inserted_until - current_index <= deleted_until - previous_index)) {
            current_index = inserted_until;
            continue;
        }
        if (deleted_until != UINT32_MAX) {
            previous_index = deleted_until;
            continue;
        }

        // 3. No resync nearby: the token changed in place.
        previous_index++;
        current_index++;
        if (window > 2) window /= 2;
    }
}

// ---- Pixel moves --------------------------------------------------------------

typedef struct {
    uint8_t found;
    int32_t dx;
    int32_t dy;
    HokkaDamageRect source;          // moved tokens' old footprints, current coordinates
    HokkaDamageRect dest;            // source + (dx, dy)
    HokkaDamageRect copy_dest;       // dest ∩ viewport ∩ (reused + d): pixels actually copied
    uint8_t previous_moved[(HOKKA_DAMAGE_SNAP_CAP + 7) / 8];
    uint8_t current_moved[(HOKKA_DAMAGE_SNAP_CAP + 7) / 8];
} PixelMove;

static inline void bit_set(uint8_t *bits, uint32_t index) { bits[index >> 3] |= (uint8_t)(1u << (index & 7u)); }
static inline int bit_get(const uint8_t *bits, uint32_t index) { return (bits[index >> 3] >> (index & 7u)) & 1u; }

#define MOVE_CANDIDATES_MAX 8

// Largest sub-rectangle of copy destination `dest` whose pixels and source
// pixels (dest - d) both avoid `blocker`, or both lie inside `uniform` (where the
// blocker paints one constant colour). Returns an empty rect if none is left.
static HokkaDamageRect trim_copy_against(HokkaDamageRect dest, int32_t dx, int32_t dy,
                                         HokkaDamageRect blocker, HokkaDamageRect uniform) {
    HokkaDamageRect candidates[5] = {dest, dest, dest, dest, {0, 0, 0, 0}};
    int32_t low_x = blocker.x0 < blocker.x0 + dx ? blocker.x0 : blocker.x0 + dx;
    int32_t high_x = blocker.x1 > blocker.x1 + dx ? blocker.x1 : blocker.x1 + dx;
    int32_t low_y = blocker.y0 < blocker.y0 + dy ? blocker.y0 : blocker.y0 + dy;
    int32_t high_y = blocker.y1 > blocker.y1 + dy ? blocker.y1 : blocker.y1 + dy;
    if (candidates[0].y0 < high_y) candidates[0].y0 = high_y;   // keep the part below
    if (candidates[1].y1 > low_y) candidates[1].y1 = low_y;     // keep the part above
    if (candidates[2].x0 < high_x) candidates[2].x0 = high_x;   // keep the part right
    if (candidates[3].x1 > low_x) candidates[3].x1 = low_x;     // keep the part left
    if (!rect_is_empty(uniform)) {
        candidates[4] = rect_intersection(rect_intersection(dest, uniform), rect_offset(uniform, dx, dy));
    }
    HokkaDamageRect best = {0, 0, 0, 0};
    for (uint32_t index = 0; index < 5; index++) {
        if (rect_area_px(candidates[index]) > rect_area_px(best)) best = candidates[index];
    }
    return best;
}

// Looks for content that slid by one integer offset between the frames and can
// be copied instead of repainted.
//
// A move is accepted only if every pixel q of the copy destination either gets
// repainted anyway or sees, in the same paint order, the same tokens at q
// (current) and q - d (previous): moved tokens (equal shape keys, exact
// translation), and static tokens that paint one constant colour over both
// points. Deleted tokens under the copy source are damaged at their
// destination by the caller.
//
// Cost        O(n + m) plus O(unmatched * 32) pairing; one pass of checks.
static void find_pixel_move(const TokenMatch *match, const HokkaDamageRect *uniform_areas,
                            HokkaDamageRect viewport, PixelMove *move) {
    memset(move, 0, sizeof(*move));

    // 1. Pair unmatched current tokens with unmatched previous tokens of equal
    //    shape and size, in order, and tally each pair's offset by area.
    struct { int32_t dx, dy; int64_t area; } candidates[MOVE_CANDIDATES_MAX];
    uint32_t candidate_count = 0;
    uint32_t search_from = 0;
    for (uint32_t current_index = 0; current_index < match->current_count; current_index++) {
        const HokkaDamageToken *current = &match->current[current_index];
        if (match->current_partner[current_index] != TOKEN_UNMATCHED || current->shape_key == 0) continue;
        uint32_t looked = 0;
        for (uint32_t previous_index = search_from; previous_index < match->previous_count && looked < 32; previous_index++) {
            if (match->previous_partner[previous_index] != TOKEN_UNMATCHED) continue;
            looked++;
            const HokkaDamageToken *previous = &match->previous[previous_index];
            if (previous->shape_key != current->shape_key ||
                previous->screen_x1 - previous->screen_x0 != current->screen_x1 - current->screen_x0 ||
                previous->screen_y1 - previous->screen_y0 != current->screen_y1 - current->screen_y0) continue;
            HokkaDamageRect old_footprint = previous_footprint(match, previous_index);
            int32_t dx = current->screen_x0 - old_footprint.x0, dy = current->screen_y0 - old_footprint.y0;
            uint32_t slot = 0;
            while (slot < candidate_count && (candidates[slot].dx != dx || candidates[slot].dy != dy)) slot++;
            if (slot == candidate_count && candidate_count < MOVE_CANDIDATES_MAX) {
                candidates[candidate_count].dx = dx;
                candidates[candidate_count].dy = dy;
                candidates[candidate_count].area = 0;
                candidate_count++;
            }
            if (slot < candidate_count) candidates[slot].area += rect_area_px(old_footprint);
            search_from = previous_index + 1;
            break;
        }
    }
    if (candidate_count == 0) return;
    uint32_t best = 0;
    for (uint32_t slot = 1; slot < candidate_count; slot++) {
        if (candidates[slot].area > candidates[best].area) best = slot;
    }
    move->dx = candidates[best].dx;
    move->dy = candidates[best].dy;

    // 2. Re-pair with the winning offset only; the moved set and its source box.
    search_from = 0;
    HokkaDamageRect source = {0, 0, 0, 0};
    for (uint32_t current_index = 0; current_index < match->current_count; current_index++) {
        const HokkaDamageToken *current = &match->current[current_index];
        if (match->current_partner[current_index] != TOKEN_UNMATCHED || current->shape_key == 0) continue;
        uint32_t looked = 0;
        for (uint32_t previous_index = search_from; previous_index < match->previous_count && looked < 32; previous_index++) {
            if (match->previous_partner[previous_index] != TOKEN_UNMATCHED) continue;
            looked++;
            HokkaDamageRect old_footprint = previous_footprint(match, previous_index);
            if (match->previous[previous_index].shape_key != current->shape_key ||
                !rect_contains(rect_offset(old_footprint, move->dx, move->dy), token_footprint(current)) ||
                !rect_contains(token_footprint(current), rect_offset(old_footprint, move->dx, move->dy))) continue;
            bit_set(move->previous_moved, previous_index);
            bit_set(move->current_moved, current_index);
            source = rect_union(source, old_footprint);
            search_from = previous_index + 1;
            break;
        }
    }
    move->source = source;
    move->dest = rect_offset(source, move->dx, move->dy);
    HokkaDamageRect valid_source = rect_intersection(viewport, match->reused);
    move->copy_dest = rect_intersection(rect_intersection(move->dest, viewport),
                                        rect_offset(valid_source, move->dx, move->dy));
    if (rect_is_empty(move->copy_dest)) return;

    // 3. Paint order: a moved pair must not cross any static pair, or a moved
    //    token could change places with (and hide behind) a static one. Pairs
    //    were formed in increasing order on both sides, so the k-th moved
    //    previous token pairs with the k-th moved current token.
    int16_t next_static_partner[HOKKA_DAMAGE_SNAP_CAP];
    int16_t next_partner = INT16_MAX;
    for (uint32_t previous_index = match->previous_count; previous_index-- > 0;) {
        next_static_partner[previous_index] = next_partner;
        if (match->previous_partner[previous_index] >= 0) next_partner = match->previous_partner[previous_index];
    }
    uint32_t current_cursor = 0;
    int32_t static_before = -1;
    for (uint32_t previous_index = 0; previous_index < match->previous_count; previous_index++) {
        if (match->previous_partner[previous_index] >= 0) {
            static_before = match->previous_partner[previous_index];
            continue;
        }
        if (!bit_get(move->previous_moved, previous_index)) continue;
        while (current_cursor < match->current_count && !bit_get(move->current_moved, current_cursor)) current_cursor++;
        if (current_cursor >= match->current_count) return;
        if ((int32_t)current_cursor < static_before ||
            (int32_t)current_cursor > next_static_partner[previous_index]) return;
        current_cursor++;
    }

    // 4. Static tokens over the copied pixels must paint one constant colour at
    //    both ends of the copy. A token that does not is a blocker: shrink the
    //    copy until it avoids the blocker (or lies inside its uniform part);
    //    shrinking never invalidates an earlier check, so one pass suffices.
    for (uint32_t current_index = 0; current_index < match->current_count; current_index++) {
        if (match->current_partner[current_index] < 0) continue;   // moved, inserted, changed or irrelevant
        HokkaDamageRect blocker = token_footprint(&match->current[current_index]);
        HokkaDamageRect checked = rect_union(move->copy_dest, rect_offset(move->copy_dest, -move->dx, -move->dy));
        if (!footprint_touches(blocker, checked)) continue;
        if (rect_contains(uniform_areas[current_index], checked)) continue;
        move->copy_dest = trim_copy_against(move->copy_dest, move->dx, move->dy, blocker,
                                            uniform_areas[current_index]);
        if (rect_is_empty(move->copy_dest)) return;
    }
    move->found = 1;
}

// ---- Damage assembly ----------------------------------------------------------

typedef struct {
    HokkaDamageRegion *region;
    int64_t give_up_px;              // stop once damage reaches this area
    uint32_t adds_since_area_check;
    uint32_t changed_tokens;
    uint8_t gave_up;
} DamageSink;

// Adds one footprint to the damage; checks the early-exit area periodically.
static void damage_add(DamageSink *sink, HokkaDamageRect footprint) {
    if (sink->gave_up) return;
    hokka_damage_region_add(sink->region, footprint);
    if (++sink->adds_since_area_check >= DAMAGE_AREA_CHECK_EVERY) {
        sink->adds_since_area_check = 0;
        if (hokka_damage_region_area(sink->region) >= sink->give_up_px) sink->gave_up = 1;
    }
}

// Adds `outer` minus `hole` (up to four rects) to the damage.
static void damage_add_difference(DamageSink *sink, HokkaDamageRect outer, HokkaDamageRect hole) {
    HokkaDamageRect overlap = rect_intersection(outer, hole);
    if (rect_is_empty(overlap)) { damage_add(sink, outer); return; }
    damage_add(sink, (HokkaDamageRect){outer.x0, outer.y0, outer.x1, overlap.y0});
    damage_add(sink, (HokkaDamageRect){outer.x0, overlap.y1, outer.x1, outer.y1});
    damage_add(sink, (HokkaDamageRect){outer.x0, overlap.y0, overlap.x0, overlap.y1});
    damage_add(sink, (HokkaDamageRect){overlap.x1, overlap.y0, outer.x1, overlap.y1});
}

// Turns the match (and an optional pixel move) into damage rectangles.
static void assemble_damage(const TokenMatch *match, const PixelMove *move, DamageSink *sink) {
    for (uint32_t index = 0; index < match->previous_count && !sink->gave_up; index++) {
        if (match->previous_partner[index] != TOKEN_UNMATCHED) continue;
        if (move && bit_get(move->previous_moved, index)) continue;
        sink->changed_tokens++;
        HokkaDamageRect old_footprint = previous_footprint(match, index);
        damage_add(sink, old_footprint);
        // A deleted token under the copy source would be copied along: repaint
        // where its pixels land.
        if (move) damage_add(sink, rect_intersection(rect_offset(old_footprint, move->dx, move->dy), move->copy_dest));
    }
    for (uint32_t index = 0; index < match->current_count && !sink->gave_up; index++) {
        if (match->current_partner[index] != TOKEN_UNMATCHED) continue;
        if (move && bit_get(move->current_moved, index)) continue;
        sink->changed_tokens++;
        damage_add(sink, token_footprint(&match->current[index]));
    }
    if (move) {
        // Old positions not overwritten by the copy, and new positions whose
        // source pixels were not valid, are repainted.
        damage_add_difference(sink, move->source, move->copy_dest);
        damage_add_difference(sink, move->dest, move->copy_dest);
    }
}

// ---- Tracker ------------------------------------------------------------------

void hokka_damage_tracker_init(HokkaDamageTracker *tracker) {
    if (!tracker) return;
    memset(tracker, 0, sizeof(*tracker));
    tracker->fallback_ratio = HOKKA_DAMAGE_DEFAULT_FALLBACK_RATIO;
}

void hokka_damage_tracker_invalidate(HokkaDamageTracker *tracker) {
    if (!tracker) return;
    tracker->surface_valid = 0;
}

static uint32_t current_canvas_bg(void) {
    uint32_t canvas_bg = hokka_canvas_bg_color();
    return ((canvas_bg >> 24) == 0) ? 0xFFFFFFFFu : canvas_bg;
}

// Tokenizes the current frame into the scratch buffer (never the committed one).
// `require_exact_shift` arms the painter-edge gate against the previous
// frame's scroll; it is set only when scroll reuse is otherwise possible.
static TokenSink tokenize_into_scratch(HokkaDamageTracker *tracker, HokkaDamageRect *uniform_areas,
                                       int32_t width_px, int32_t height_px,
                                       float scale, float scroll_x, float scroll_y,
                                       float previous_scroll_x, float previous_scroll_y,
                                       int32_t shift_dx_px, int32_t shift_dy_px,
                                       int require_exact_shift) {
    TokenSink sink = {tracker->tokens[tracker->committed_buffer ^ 1u], uniform_areas,
                      HOKKA_DAMAGE_SNAP_CAP, 0, HOKKA_DAMAGE_FALLBACK_NONE,
                      0.0f, 0.0f, 0, 0, 0, 0};
    sink.previous_scroll_x = previous_scroll_x;
    sink.previous_scroll_y = previous_scroll_y;
    sink.shift_dx_px = shift_dx_px;
    sink.shift_dy_px = shift_dy_px;
    sink.require_exact_shift = require_exact_shift ? 1u : 0u;
    HokkaDamageRect viewport = {0, 0, width_px, height_px};
    tokenize_scene(&sink, viewport, scroll_x, scroll_y, scale);
    return sink;
}

// Makes the scratch buffer the committed frame.
static void commit_scratch(HokkaDamageTracker *tracker, const TokenSink *sink,
                           int32_t width_px, int32_t height_px,
                           float scale, float scroll_x, float scroll_y, uint32_t canvas_bg) {
    tracker->committed_buffer ^= 1u;
    tracker->prev_token_count = sink->count;
    tracker->snapshot_valid = (sink->failure == HOKKA_DAMAGE_FALLBACK_NONE);
    tracker->snapshot_failure = sink->failure;
    tracker->prev_width_px = width_px;
    tracker->prev_height_px = height_px;
    tracker->prev_scale = scale;
    tracker->prev_scroll_x = scroll_x;
    tracker->prev_scroll_y = scroll_y;
    tracker->prev_canvas_bg = canvas_bg;
    tracker->surface_valid = 1;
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
    plan->has_move = 0;
    plan->moved_pixels = 0;
    plan->fallback_reason = reason;
    plan->damaged_pixels = plan->viewport_pixels;
    plan->coverage_ratio = (plan->viewport_pixels > 0) ? 1.0f : 0.0f;
    plan->analysis_wall_us = damage_now_us() - start_us;
}

// Decides whether the previous frame can be reused at all and, if so, the
// exact integer physical scroll delta. Returns NONE when reuse is possible.
static HokkaDamageFallbackReason check_reuse(const HokkaDamageTracker *tracker,
                                             int32_t width_px, int32_t height_px, float scale,
                                             float scroll_x, float scroll_y, uint32_t canvas_bg,
                                             int32_t *out_dx, int32_t *out_dy) {
    *out_dx = 0;
    *out_dy = 0;
    if (!tracker->surface_valid) return HOKKA_DAMAGE_FALLBACK_INVALID_SURFACE;
    if (width_px != tracker->prev_width_px || height_px != tracker->prev_height_px ||
        scale != tracker->prev_scale) return HOKKA_DAMAGE_FALLBACK_RESIZE_OR_DPR;
    if (canvas_bg != tracker->prev_canvas_bg) return HOKKA_DAMAGE_FALLBACK_CANVAS_BG;
    if (!tracker->snapshot_valid) return tracker->snapshot_failure;
    if (!isfinite(scroll_x) || !isfinite(scroll_y)) return HOKKA_DAMAGE_FALLBACK_FRACTIONAL_SCROLL;
    if (scroll_x == tracker->prev_scroll_x && scroll_y == tracker->prev_scroll_y) return HOKKA_DAMAGE_FALLBACK_NONE;

    // Require exact integer physical scroll coordinates/deltas so subpixel drift
    // can never accumulate across repeated tiny scroll steps. Products and
    // the delta are computed in double: in f32, scroll * scale rounds across
    // an integer boundary at large offsets and would both accept fractional
    // scrolls and misreport the delta.
    double current_px_x = (double)scroll_x * (double)scale;
    double current_px_y = (double)scroll_y * (double)scale;
    double previous_px_x = (double)tracker->prev_scroll_x * (double)scale;
    double previous_px_y = (double)tracker->prev_scroll_y * (double)scale;
    if (current_px_x != floor(current_px_x) || current_px_y != floor(current_px_y) ||
        previous_px_x != floor(previous_px_x) || previous_px_y != floor(previous_px_y)) {
        return HOKKA_DAMAGE_FALLBACK_FRACTIONAL_SCROLL;
    }
    double delta_x = current_px_x - previous_px_x, delta_y = current_px_y - previous_px_y;
    if (fabs(delta_x) >= (double)width_px || fabs(delta_y) >= (double)height_px) {
        return HOKKA_DAMAGE_FALLBACK_LARGE_SCROLL;
    }
    *out_dx = (int32_t)delta_x;
    *out_dy = (int32_t)delta_y;
    return HOKKA_DAMAGE_FALLBACK_NONE;
}

// Analyzes the current Scene IR against the committed frame and fills `out_plan`.
//
// Called by   host renderers once per frame, before rasterization.
// Fails       never; every uncertain case becomes a full repaint plan.
// Cost        one Scene IR walk + O(visible tokens) match in the common case.
// See         [M:Y5] [M:0.5.2§10b]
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

    // 1. Can the previous frame be reused, and by which scroll delta?
    uint32_t canvas_bg = current_canvas_bg();
    int32_t scroll_dx = 0, scroll_dy = 0;
    HokkaDamageFallbackReason reuse = check_reuse(tracker, width_px, height_px, scale,
                                                  scroll_x, scroll_y, canvas_bg, &scroll_dx, &scroll_dy);
    if (reuse != HOKKA_DAMAGE_FALLBACK_NONE && !commit_in_place) {
        finalize_full_fallback(out_plan, reuse, start_us);
        return;
    }

    // 2. Tokenize this frame (the next frame diffs against it).
    HokkaDamageRect uniform_areas_storage[HOKKA_DAMAGE_SNAP_CAP];   // 16 KiB stack, written only with moves
    HokkaDamageRect *uniform_areas = (tracker->allow_moves && reuse == HOKKA_DAMAGE_FALLBACK_NONE)
        ? uniform_areas_storage : NULL;
    int require_exact_shift = (reuse == HOKKA_DAMAGE_FALLBACK_NONE && (scroll_dx != 0 || scroll_dy != 0)) ? 1 : 0;
    TokenSink sink = tokenize_into_scratch(tracker, uniform_areas, width_px, height_px, scale, scroll_x, scroll_y,
                                           tracker->prev_scroll_x, tracker->prev_scroll_y,
                                           scroll_dx, scroll_dy, require_exact_shift);
    out_plan->visible_tokens = sink.count;
    if (reuse == HOKKA_DAMAGE_FALLBACK_NONE && sink.failure != HOKKA_DAMAGE_FALLBACK_NONE) {
        reuse = sink.failure;
    }
    if (reuse == HOKKA_DAMAGE_FALLBACK_NONE && sink.shift_inexact) {
        // Tokens are complete and committable, but the shifted buffer would
        // not match a repaint for some item: refuse reuse for this frame.
        reuse = HOKKA_DAMAGE_FALLBACK_FRACTIONAL_SCROLL;
    }
    if (reuse != HOKKA_DAMAGE_FALLBACK_NONE) {
        if (commit_in_place) commit_scratch(tracker, &sink, width_px, height_px, scale, scroll_x, scroll_y, canvas_bg);
        finalize_full_fallback(out_plan, reuse, start_us);
        return;
    }

    // 3. Exposed strips from exact integer scroll translation.
    out_plan->scroll_delta_x_px = scroll_dx;
    out_plan->scroll_delta_y_px = scroll_dy;
    out_plan->can_reuse_scroll = (scroll_dx != 0 || scroll_dy != 0) ? 1 : 0;
    HokkaDamageRect viewport = {0, 0, width_px, height_px};
    HokkaDamageRect reused = viewport;
    if (scroll_dy > 0) {
        hokka_damage_region_add(&out_plan->region, (HokkaDamageRect){0, height_px - scroll_dy, width_px, height_px});
        reused.y1 = height_px - scroll_dy;
    } else if (scroll_dy < 0) {
        hokka_damage_region_add(&out_plan->region, (HokkaDamageRect){0, 0, width_px, -scroll_dy});
        reused.y0 = -scroll_dy;
    }
    if (scroll_dx > 0) {
        hokka_damage_region_add(&out_plan->region, (HokkaDamageRect){width_px - scroll_dx, 0, width_px, height_px});
        reused.x1 = width_px - scroll_dx;
    } else if (scroll_dx < 0) {
        hokka_damage_region_add(&out_plan->region, (HokkaDamageRect){0, 0, -scroll_dx, height_px});
        reused.x0 = -scroll_dx;
    }

    // 4. Order-preserving token match, then an optional pixel move.
    TokenMatch match;   // 4 KiB of partner arrays on the stack
    match.previous = tracker->tokens[tracker->committed_buffer];
    match.previous_count = tracker->prev_token_count;
    match.current = sink.tokens;
    match.current_count = sink.count;
    match.scroll_dx = scroll_dx;
    match.scroll_dy = scroll_dy;
    match.reused = reused;
    match_tokens(&match);

    PixelMove move;
    const PixelMove *accepted_move = NULL;
    if (uniform_areas) {
        find_pixel_move(&match, uniform_areas, viewport, &move);
        if (move.found) accepted_move = &move;
    }

    // 5. Unmatched tokens (minus the move) become damage.
    float threshold = (tracker->fallback_ratio > 0.0f && tracker->fallback_ratio <= 1.0f)
        ? tracker->fallback_ratio
        : HOKKA_DAMAGE_DEFAULT_FALLBACK_RATIO;
    DamageSink damage = {&out_plan->region,
                         (int64_t)ceil((double)threshold * (double)out_plan->viewport_pixels), 0, 0, 0};
    assemble_damage(&match, accepted_move, &damage);
    out_plan->changed_tokens = damage.changed_tokens;
    if (commit_in_place) commit_scratch(tracker, &sink, width_px, height_px, scale, scroll_x, scroll_y, canvas_bg);

    // 6. Price the plan; above the calibrated break-even a full repaint is cheaper.
    out_plan->damaged_pixels = hokka_damage_region_area(&out_plan->region);
    out_plan->coverage_ratio = (float)((double)out_plan->damaged_pixels / (double)out_plan->viewport_pixels);
    if (damage.gave_up || out_plan->region.is_full_viewport || out_plan->coverage_ratio >= threshold) {
        finalize_full_fallback(out_plan, HOKKA_DAMAGE_FALLBACK_COVERAGE_THRESH, start_us);
        return;
    }
    if (accepted_move) {
        out_plan->has_move = 1;
        out_plan->move_dx = accepted_move->dx;
        out_plan->move_dy = accepted_move->dy;
        out_plan->move_dest = accepted_move->copy_dest;
        out_plan->moved_pixels = rect_area_px(accepted_move->copy_dest);
    }

    out_plan->is_full_repaint = 0;
    out_plan->is_no_op = (out_plan->region.count == 0 && !out_plan->can_reuse_scroll && !out_plan->has_move) ? 1 : 0;
    out_plan->fallback_reason = HOKKA_DAMAGE_FALLBACK_NONE;
    out_plan->analysis_wall_us = damage_now_us() - start_us;
}

// Commits the current Scene IR tokens without analysis (after a successful raster).
void hokka_damage_tracker_commit(HokkaDamageTracker *tracker,
                                 int32_t width_px, int32_t height_px,
                                 float scale, float scroll_x, float scroll_y) {
    if (!tracker) return;
    if (scale < 0.25f) scale = 0.25f;
    if (width_px < 1) width_px = 1;
    if (height_px < 1) height_px = 1;
    TokenSink sink = tokenize_into_scratch(tracker, NULL, width_px, height_px, scale, scroll_x, scroll_y,
                                           scroll_x, scroll_y, 0, 0, 0);
    commit_scratch(tracker, &sink, width_px, height_px, scale, scroll_x, scroll_y, current_canvas_bg());
}

// Shifts BGRA8 pixel buffer in-place by (-scroll_dx, -scroll_dy) pixels.
// Copy order prevents overwriting source rows/columns before they are read.
int hokka_damage_scroll_shift_bgra(uint8_t *pixels, uint32_t width_px, uint32_t height_px,
                                   uint32_t row_stride, int32_t scroll_dx, int32_t scroll_dy) {
    if (!pixels || width_px == 0 || height_px == 0) return 0;
    if (scroll_dx == 0 && scroll_dy == 0) return 0;
    int32_t width = (int32_t)width_px;
    int32_t height = (int32_t)height_px;
    int64_t abs_dx = scroll_dx < 0 ? -(int64_t)scroll_dx : (int64_t)scroll_dx;
    int64_t abs_dy = scroll_dy < 0 ? -(int64_t)scroll_dy : (int64_t)scroll_dy;
    if (abs_dx >= width || abs_dy >= height) return 0;

    int32_t copy_width = width - (int32_t)abs_dx;
    int32_t copy_height = height - (int32_t)abs_dy;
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

// Copies `dest` shifted by (-move_dx, -move_dy) into `dest` inside a BGRA8
// buffer. Rows are walked away from the overlap and each row uses memmove,
// so overlapping source and destination are safe.
int hokka_damage_move_bgra(uint8_t *pixels, uint32_t width_px, uint32_t height_px,
                           uint32_t row_stride, HokkaDamageRect dest,
                           int32_t move_dx, int32_t move_dy) {
    if (!pixels || (move_dx == 0 && move_dy == 0)) return 0;
    // Intersect with the bounds and the shifted bounds in int64, so extreme
    // caller offsets cannot overflow int32 rect arithmetic.
    int64_t clipped_x0 = dest.x0, clipped_y0 = dest.y0, clipped_x1 = dest.x1, clipped_y1 = dest.y1;
    if (clipped_x0 < 0) clipped_x0 = 0;
    if (clipped_y0 < 0) clipped_y0 = 0;
    if (clipped_x1 > (int64_t)width_px) clipped_x1 = (int64_t)width_px;
    if (clipped_y1 > (int64_t)height_px) clipped_y1 = (int64_t)height_px;
    if (clipped_x0 < (int64_t)move_dx) clipped_x0 = move_dx;
    if (clipped_y0 < (int64_t)move_dy) clipped_y0 = move_dy;
    if (clipped_x1 > (int64_t)width_px + move_dx) clipped_x1 = (int64_t)width_px + move_dx;
    if (clipped_y1 > (int64_t)height_px + move_dy) clipped_y1 = (int64_t)height_px + move_dy;
    dest = (HokkaDamageRect){(int32_t)clipped_x0, (int32_t)clipped_y0,
                              (int32_t)clipped_x1, (int32_t)clipped_y1};
    if (rect_is_empty(dest)) return 0;
    size_t row_bytes = (size_t)(dest.x1 - dest.x0) * 4u;
    int32_t rows = dest.y1 - dest.y0;
    for (int32_t step = 0; step < rows; step++) {
        int32_t row = move_dy > 0 ? dest.y1 - 1 - step : dest.y0 + step;
        uint8_t *target = pixels + (size_t)row * row_stride + (size_t)dest.x0 * 4u;
        const uint8_t *source = pixels + (size_t)(row - move_dy) * row_stride + (size_t)(dest.x0 - move_dx) * 4u;
        memmove(target, source, row_bytes);
    }
    return 1;
}
