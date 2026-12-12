// ============================================================================
// research/rendering-008/engine/damage_bench.c — Portable damage-analyzer A/B bench
// ============================================================================
//
// WHY
//   Experiment 008 measured host/damage.c only on macOS. This harness runs the
//   production analyzer against the real Goose core on any POSIX host, so a
//   change to the damage algorithm can be judged on the same Scene IR, with a
//   byte-exact soundness check on every frame [M:Y5] [M:I1].
//
// WHAT
//   1. A CPU reference painter (rects, pseudo-glyph text with overhang, images,
//      isolated opacity groups) behind host/scene_painter.c.
//   2. Workloads: the F01–F15 `__hokka_step` scripts re-expressed as DOM export
//      calls, integer/fractional scrolls, and structural edits the fixtures do
//      not cover (chat message append, editor line insert, selection drag,
//      a long article past the 1,800-item snapshot cap).
//   3. Per frame: incremental paint vs full paint `memcmp`, painted pixels,
//      rect count, fallback reason, analysis time (median of 5 dry runs).
//   4. One JSON summary line per workload on stdout.
//
// WHERE
//   damage_bench ──calls──▶ host/damage.c ──reads──▶ Goose Scene IR exports
//                └─calls──▶ host/scene_painter.c ──▶ CPU painter (this file)
//
// INVARIANTS
//   - Leaf C only; the harness calls Goose exports, never the reverse [M:Y8].
//   - A frame counts as a mismatch if any byte differs from the full paint.
//
// MONOGRAPH   [M:Y5] [M:Y8] [M:I1]
// ============================================================================

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "hokka_core.h"
#include "image.h"
#include "damage.h"
#include "scene_painter.h"

#define VIEW_WIDTH       1020
#define VIEW_HEIGHT      800
#define STEPS_PER_RUN    24
#define TIMING_REPEATS   5
#define MAX_LAYER_DEPTH  8

// ---- CPU reference painter -------------------------------------------------

typedef struct {
    uint8_t *bgra;
    int32_t width;
    int32_t height;
    int32_t clip_depth;
    HokkaDamageRect clip_stack[32];
    int32_t layer_depth;
    int32_t passthrough_groups;
    uint8_t *layer_parent[MAX_LAYER_DEPTH];
    uint8_t layer_opacity[MAX_LAYER_DEPTH];
    uint8_t *layer_pool[MAX_LAYER_DEPTH];
} CpuSurface;

// Pixel edges are computed in double with a 1e-4 px snap. Two float effects
// otherwise move an edge by a whole pixel between scroll offsets, which would
// break exact scroll reuse in this reference painter (not in the analyzer):
//   1. y + h summed in f32 rounds differently at different screen offsets
//      (seen on F06 at scroll 120 -> 160);
//   2. host/scene_painter.c passes `it.y_g - scroll_y` as f32, which is not
//      exact for items above the viewport (|screen y| > |document y|), e.g.
//      6.8 - 28 (seen in damage_fuzz seed 104).
// Anti-aliased rasterizers are insensitive to such 1e-6 px shifts; hard-edged
// painters need the snap.
#define PIXEL_EDGE_SNAP 1e-4
static inline int32_t pixel_floor(float value) { return (int32_t)floor((double)value + PIXEL_EDGE_SNAP); }
static inline int32_t pixel_ceil_sum(float origin, float extent) {
    return (int32_t)ceil((double)origin + (double)extent - PIXEL_EDGE_SNAP);
}

static inline uint8_t blend_channel(uint8_t source, uint8_t dest, uint8_t source_alpha) {
    uint32_t out = (uint32_t)source + ((uint32_t)dest * (255u - (uint32_t)source_alpha) + 127u) / 255u;
    return (uint8_t)(out > 255u ? 255u : out);
}

// Blends one straight-alpha ARGB colour into the current layer at (x, y), clipped.
static void blend_pixel(CpuSurface *surface, int32_t x, int32_t y, uint32_t argb) {
    HokkaDamageRect clip = surface->clip_stack[surface->clip_depth];
    if (x < clip.x0 || x >= clip.x1 || y < clip.y0 || y >= clip.y1) return;
    uint8_t alpha = (uint8_t)(argb >> 24);
    if (alpha == 0) return;
    uint8_t red = (uint8_t)((((argb >> 16) & 0xFFu) * alpha + 127u) / 255u);
    uint8_t green = (uint8_t)((((argb >> 8) & 0xFFu) * alpha + 127u) / 255u);
    uint8_t blue = (uint8_t)(((argb & 0xFFu) * alpha + 127u) / 255u);
    uint8_t *pixel = surface->bgra + ((size_t)y * (size_t)surface->width + (size_t)x) * 4u;
    pixel[0] = blend_channel(blue, pixel[0], alpha);
    pixel[1] = blend_channel(green, pixel[1], alpha);
    pixel[2] = blend_channel(red, pixel[2], alpha);
    pixel[3] = blend_channel(alpha, pixel[3], alpha);
}

static void fill_clip(CpuSurface *surface, uint32_t bgra_word) {
    HokkaDamageRect clip = surface->clip_stack[surface->clip_depth];
    for (int32_t y = clip.y0; y < clip.y1; y++) {
        uint32_t *row = (uint32_t *)(surface->bgra + (size_t)y * (size_t)surface->width * 4u);
        for (int32_t x = clip.x0; x < clip.x1; x++) row[x] = bgra_word;
    }
}

static void painter_clear_canvas(void *context, uint32_t argb, float view_width, float view_height) {
    (void)view_width; (void)view_height;
    // Little-endian word 0xAARRGGBB is the byte sequence B,G,R,A (canvas is opaque).
    fill_clip((CpuSurface *)context, argb);
}

static void painter_push_clip(void *context, float x, float y, float width, float height) {
    CpuSurface *surface = (CpuSurface *)context;
    if (surface->clip_depth + 1 >= 32) return;
    HokkaDamageRect current = surface->clip_stack[surface->clip_depth];
    HokkaDamageRect next = {pixel_floor(x), pixel_floor(y), pixel_ceil_sum(x, width), pixel_ceil_sum(y, height)};
    if (next.x0 < current.x0) next.x0 = current.x0;
    if (next.y0 < current.y0) next.y0 = current.y0;
    if (next.x1 > current.x1) next.x1 = current.x1;
    if (next.y1 > current.y1) next.y1 = current.y1;
    surface->clip_stack[++surface->clip_depth] = next;
}

static void painter_pop_clip(void *context) {
    CpuSurface *surface = (CpuSurface *)context;
    if (surface->clip_depth > 0) surface->clip_depth--;
}

static void painter_draw_rect(void *context, float x, float y, float width, float height,
                              float radius, uint32_t fill_argb, float border_width, uint32_t border_argb) {
    (void)radius;
    CpuSurface *surface = (CpuSurface *)context;
    int32_t x0 = pixel_floor(x), y0 = pixel_floor(y);
    int32_t x1 = pixel_ceil_sum(x, width), y1 = pixel_ceil_sum(y, height);
    HokkaDamageRect clip = surface->clip_stack[surface->clip_depth];
    int32_t cx0 = x0 < clip.x0 ? clip.x0 : x0, cy0 = y0 < clip.y0 ? clip.y0 : y0;
    int32_t cx1 = x1 > clip.x1 ? clip.x1 : x1, cy1 = y1 > clip.y1 ? clip.y1 : y1;
    int32_t border_px = border_width > 0.0f ? (int32_t)ceilf(border_width) : 0;
    for (int32_t py = cy0; py < cy1; py++) {
        for (int32_t px = cx0; px < cx1; px++) {
            if (fill_argb != 0) blend_pixel(surface, px, py, fill_argb);
            if (border_px > 0 && border_argb != 0 &&
                (px < x0 + border_px || px >= x1 - border_px || py < y0 + border_px || py >= y1 - border_px)) {
                blend_pixel(surface, px, py, border_argb);
            }
        }
    }
}

// Pseudo-glyph text: a content-dependent dot pattern that overhangs its box by
// 3 px horizontally and 4 px vertically, standing in for real glyph overhang.
static void painter_draw_text(void *context, float x, float y, float width, float height,
                              const uint8_t *utf8, int64_t length,
                              const uint8_t *font_family, int64_t font_family_length,
                              float font_size, uint32_t font_weight,
                              uint8_t is_italic, uint8_t is_monospace,
                              uint32_t color_argb, uint8_t text_decoration) {
    (void)font_family; (void)font_family_length; (void)font_size;
    (void)is_italic; (void)is_monospace;
    CpuSurface *surface = (CpuSurface *)context;
    uint32_t content_hash = 2166136261u ^ font_weight ^ ((uint32_t)text_decoration << 20);
    for (int64_t index = 0; index < length; index++) content_hash = (content_hash ^ utf8[index]) * 16777619u;
    int32_t origin_x = pixel_floor(x), origin_y = pixel_floor(y);
    int32_t x0 = origin_x - 3, y0 = origin_y - 4;
    int32_t x1 = pixel_ceil_sum(x, width) + 3, y1 = pixel_ceil_sum(y, height) + 4;
    HokkaDamageRect clip = surface->clip_stack[surface->clip_depth];
    if (x0 < clip.x0) x0 = clip.x0;
    if (y0 < clip.y0) y0 = clip.y0;
    if (x1 > clip.x1) x1 = clip.x1;
    if (y1 > clip.y1) y1 = clip.y1;
    for (int32_t py = y0; py < y1; py++) {
        for (int32_t px = x0; px < x1; px++) {
            // Relative to the item origin, so the pattern translates with the item.
            uint32_t dot = (uint32_t)(px - origin_x) * 7u + (uint32_t)(py - origin_y) * 13u + content_hash;
            if ((dot & 3u) == 0u) blend_pixel(surface, px, py, color_argb);
        }
    }
}

static void painter_draw_image(void *context, uint32_t image_id, const uint8_t *rgba,
                               uint32_t image_width, uint32_t image_height,
                               float x, float y, float width, float height,
                               float src_x, float src_y, float src_w, float src_h) {
    (void)image_id; (void)src_x; (void)src_y; (void)src_w; (void)src_h;
    CpuSurface *surface = (CpuSurface *)context;
    int32_t x0 = pixel_floor(x), y0 = pixel_floor(y);
    int32_t x1 = pixel_ceil_sum(x, width), y1 = pixel_ceil_sum(y, height);
    for (int32_t py = y0; py < y1; py++) {
        uint32_t sy = (uint32_t)((int64_t)(py - y0) * image_height / (y1 > y0 ? (y1 - y0) : 1));
        if (sy >= image_height) sy = image_height - 1;
        for (int32_t px = x0; px < x1; px++) {
            uint32_t sx = (uint32_t)((int64_t)(px - x0) * image_width / (x1 > x0 ? (x1 - x0) : 1));
            if (sx >= image_width) sx = image_width - 1;
            const uint8_t *texel = rgba + ((size_t)sy * image_width + sx) * 4u;
            blend_pixel(surface, px, py, ((uint32_t)texel[3] << 24) | ((uint32_t)texel[0] << 16) |
                                         ((uint32_t)texel[1] << 8) | (uint32_t)texel[2]);
        }
    }
}

// Opens an isolated transparency layer: children draw into a cleared buffer.
static void painter_begin_group(void *context, float opacity, float x, float y, float width, float height) {
    (void)x; (void)y; (void)width; (void)height;
    CpuSurface *surface = (CpuSurface *)context;
    if (surface->layer_depth >= MAX_LAYER_DEPTH || surface->passthrough_groups > 0) {
        surface->passthrough_groups++;   // SKIP: groups deeper than 8 draw unisolated.
        return;
    }
    int32_t depth = surface->layer_depth++;
    surface->layer_parent[depth] = surface->bgra;
    float clamped = opacity < 0.0f ? 0.0f : (opacity > 1.0f ? 1.0f : opacity);
    surface->layer_opacity[depth] = (uint8_t)lroundf(clamped * 255.0f);
    surface->bgra = surface->layer_pool[depth];
    fill_clip(surface, 0u);
}

// Composites the top layer, scaled by its opacity, over its parent inside the clip.
static void painter_end_group(void *context) {
    CpuSurface *surface = (CpuSurface *)context;
    if (surface->passthrough_groups > 0) { surface->passthrough_groups--; return; }
    if (surface->layer_depth == 0) return;
    int32_t depth = --surface->layer_depth;
    uint8_t *layer = surface->bgra;
    uint8_t opacity = surface->layer_opacity[depth];
    surface->bgra = surface->layer_parent[depth];
    HokkaDamageRect clip = surface->clip_stack[surface->clip_depth];
    for (int32_t y = clip.y0; y < clip.y1; y++) {
        for (int32_t x = clip.x0; x < clip.x1; x++) {
            size_t offset = ((size_t)y * (size_t)surface->width + (size_t)x) * 4u;
            uint8_t source[4];
            for (int channel = 0; channel < 4; channel++) {
                source[channel] = (uint8_t)(((uint32_t)layer[offset + channel] * opacity + 127u) / 255u);
            }
            if (source[3] == 0 && source[0] == 0 && source[1] == 0 && source[2] == 0) continue;
            uint8_t *dest = surface->bgra + offset;
            for (int channel = 0; channel < 4; channel++) {
                dest[channel] = blend_channel(source[channel], dest[channel], source[3]);
            }
        }
    }
}

static HokkaScenePainter make_painter(CpuSurface *surface) {
    HokkaScenePainter painter = {
        .ctx = surface,
        .clear_canvas = painter_clear_canvas,
        .push_clip = painter_push_clip,
        .pop_clip = painter_pop_clip,
        .draw_rect = painter_draw_rect,
        .draw_text = painter_draw_text,
        .draw_image = painter_draw_image,
        .begin_group = painter_begin_group,
        .end_group = painter_end_group,
    };
    return painter;
}

static void reset_surface_state(CpuSurface *surface) {
    surface->clip_depth = 0;
    surface->clip_stack[0] = (HokkaDamageRect){0, 0, surface->width, surface->height};
    surface->layer_depth = 0;
    surface->passthrough_groups = 0;
}

static void paint_full(CpuSurface *surface, float scroll_x, float scroll_y) {
    reset_surface_state(surface);
    HokkaScenePainter painter = make_painter(surface);
    hokka_paint_visible_scene_offset(&painter, (float)surface->width, (float)surface->height, scroll_x, scroll_y);
}

// Replays one damage plan onto a retained surface, exactly as the macOS CG path does.
static void paint_incremental(CpuSurface *surface, const HokkaDamagePlan *plan,
                              float scroll_x, float scroll_y) {
    if (plan->is_no_op) return;
    if (plan->is_full_repaint) { paint_full(surface, scroll_x, scroll_y); return; }
    if (plan->can_reuse_scroll) {
        hokka_damage_scroll_shift_bgra(surface->bgra, (uint32_t)surface->width, (uint32_t)surface->height,
                                       (uint32_t)surface->width * 4u,
                                       plan->scroll_delta_x_px, plan->scroll_delta_y_px);
    }
#ifndef DAMAGE_BENCH_V1
    if (plan->has_move) {
        hokka_damage_move_bgra(surface->bgra, (uint32_t)surface->width, (uint32_t)surface->height,
                               (uint32_t)surface->width * 4u, plan->move_dest, plan->move_dx, plan->move_dy);
    }
#endif
    HokkaScenePainter painter = make_painter(surface);
    for (uint32_t index = 0; index < plan->region.count; index++) {
        HokkaDamageRect rect = plan->region.rects[index];
        reset_surface_state(surface);
        hokka_paint_scene_clipped(&painter, (float)surface->width, (float)surface->height,
                                  scroll_x, scroll_y, (float)rect.x0, (float)rect.y0,
                                  (float)(rect.x1 - rect.x0), (float)(rect.y1 - rect.y0), NULL);
    }
}

static CpuSurface make_surface(void) {
    CpuSurface surface;
    memset(&surface, 0, sizeof(surface));
    surface.width = VIEW_WIDTH;
    surface.height = VIEW_HEIGHT;
    size_t bytes = (size_t)VIEW_WIDTH * VIEW_HEIGHT * 4u;
    surface.bgra = (uint8_t *)calloc(bytes, 1);
    for (int depth = 0; depth < MAX_LAYER_DEPTH; depth++) surface.layer_pool[depth] = (uint8_t *)calloc(bytes, 1);
    reset_surface_state(&surface);
    return surface;
}

// ---- DOM helpers standing in for the fixtures' JavaScript ------------------

static double now_us(void) {
    struct timespec timestamp;
    clock_gettime(CLOCK_MONOTONIC, &timestamp);
    return (double)timestamp.tv_sec * 1e6 + (double)timestamp.tv_nsec * 1e-3;
}

static sl_u8 make_slice(const char *text) {
    sl_u8 slice = {(uint8_t *)text, (int64_t)strlen(text)};
    return slice;
}

static uint64_t element_by_id(const char *id) { return hokka_dom_get_by_id(make_slice(id)); }

// Remembers each element's original inline style so `el.style.prop = v` can be
// emulated as "original;prop:v" without the string growing every step.
typedef struct { uint64_t element; char original[1024]; } SavedStyle;
static SavedStyle g_saved_styles[96];
static int g_saved_style_count;

static void set_style_property(uint64_t element, const char *declaration) {
    if (!element) return;
    SavedStyle *saved = NULL;
    for (int index = 0; index < g_saved_style_count; index++) {
        if (g_saved_styles[index].element == element) { saved = &g_saved_styles[index]; break; }
    }
    if (!saved && g_saved_style_count < 96) {
        saved = &g_saved_styles[g_saved_style_count++];
        saved->element = element;
        int64_t length = 0;
        const uint8_t *style = hokka_dom_get_attr(element, make_slice("style"), &length);
        if (length > 1000) length = 1000;
        memcpy(saved->original, style ? (const char *)style : "", (size_t)(style ? length : 0));
        saved->original[style ? length : 0] = '\0';
    }
    if (!saved) return;
    char combined[1200];
    snprintf(combined, sizeof(combined), "%s;%s", saved->original, declaration);
    hokka_dom_set_attr(element, make_slice("style"), make_slice(combined));
}

static void set_text(uint64_t element, const char *text) {
    if (element) hokka_dom_set_text(element, make_slice(text));
}

// Creates <div style=...>text</div>; returns its handle.
static uint64_t make_div(const char *style, const char *text) {
    uint64_t element = hokka_dom_create_by_name(make_slice("div"));
    if (!element) return 0;
    hokka_dom_set_attr(element, make_slice("style"), make_slice(style));
    set_text(element, text);
    return element;
}

// ---- Workload steps (mirrors of each fixture's window.__hokka_step) --------

static void step_github(int tick) {
    uint64_t badge = element_by_id("ci");
    set_style_property(badge, (tick % 2 == 0) ? "background:#1f883d" : "background:#0969da");
    char text[64];
    snprintf(text, sizeof(text), "Checks: %d/29 PASS", 28 + (tick % 2));
    set_text(badge, text);
}

static void step_chat_typing(int frame) {
    char text[96];
    const char *dots[] = {".", "..", "..."};
    snprintf(text, sizeof(text), "User%d is typing%s (frame %d)", (frame % 4) + 1, dots[frame % 3], frame);
    set_text(element_by_id("typing"), text);
}

static void step_editor(int k) {
    uint64_t line = element_by_id("ln12");
    set_style_property(line, (k % 2 == 0) ? "background:#264f78" : "background:#2d3b4d");
    char text[96];
    snprintf(text, sizeof(text), " 13 | theorem incremental_exact (k = %d) := rfl%s", k, (k % 2 == 0) ? "|" : " ");
    set_text(line, text);
}

static int g_hover_previous;
static void step_hover_grid(int step) {
    int next = step % 72;
    char id[16];
    snprintf(id, sizeof(id), "c%d", g_hover_previous);
    set_style_property(element_by_id(id), "background:#ffffff");
    snprintf(id, sizeof(id), "c%d", next);
    set_style_property(element_by_id(id), "background:#dbeafe");
    g_hover_previous = next;
}

static void step_opacity(int frame) {
    char declaration[48];
    snprintf(declaration, sizeof(declaration), "opacity:%.2f", 0.35 + 0.55 * ((frame % 20) / 20.0));
    set_style_property(element_by_id("anim_grp"), declaration);
}

static void step_shadow(int step) {
    set_style_property(element_by_id("sh0"), (step % 2 == 0) ? "background:rgba(220,38,38,0.35)"
                                                              : "background:rgba(30,64,175,0.22)");
}

static void step_layout_mutation(int tick) {
    char declaration[48];
    snprintf(declaration, sizeof(declaration), "height:%dpx", 36 + (tick % 5) * 12);
    set_style_property(element_by_id("expander"), declaration);
}

static void step_fullscreen(int index) {
    const char *colours[] = {"#223344", "#283c52", "#314761", "#264054", "#1d2f40"};
    char declaration[48];
    snprintf(declaration, sizeof(declaration), "background:%s", colours[index % 5]);
    set_style_property(element_by_id("bg"), declaration);
}

static void step_adversarial(int frame) {
    const char *declaration = (frame % 2 == 0) ? "background:#ef4444" : "background:#3b82f6";
    for (int index = 0; index < 64; index++) {
        char id[16];
        snprintf(id, sizeof(id), "d%d", index);
        set_style_property(element_by_id(id), declaration);
    }
}

static void step_arscc(int frame) {
    char declaration[48];
    snprintf(declaration, sizeof(declaration), "opacity:%.2f", 0.35 + 0.55 * ((frame % 20) / 20.0));
    for (int index = 0; index < 36; index++) {
        char id[16];
        snprintf(id, sizeof(id), "fg%d", index);
        set_style_property(element_by_id(id), declaration);
    }
}

// Structural edits the fixtures do not script.

static void step_chat_new_message(int frame) {
    char text[128];
    snprintf(text, sizeof(text), "User%d: new message %d arriving at the end of the feed.", (frame % 4) + 1, frame);
    uint64_t message = make_div("margin:6px 16px;padding:8px 12px;border-radius:8px;background:#eef2ff;"
                                "max-width:640px;font-size:13px", text);
    uint64_t feed = element_by_id("feed");
    if (feed && message) hokka_dom_append_child(feed, message);
}

// Inserts a line above ln12; `line_style` decides whether the line box is a
// whole number of pixels (lines below then move by an integer offset).
static void insert_editor_line(int frame, const char *line_style) {
    char text[128];
    snprintf(text, sizeof(text), " ++ | lemma inserted_%02d : True := trivial", frame);
    uint64_t line = make_div(line_style, text);
    uint64_t code = element_by_id("code");
    uint64_t reference = element_by_id("ln12");
    if (code && line && reference) hokka_dom_tree_op(0, code, line, reference);
}

// F07 lines are 20.8 px tall: the lines below move by a fractional offset.
static void step_editor_insert_line(int frame) {
    insert_editor_line(frame, "padding:2px 16px;font-family:monospace;font-size:14px;color:#d4d4d4");
}

static void step_editor_insert_line_px(int frame) {
    insert_editor_line(frame, "padding:2px 16px;font-family:monospace;font-size:14px;line-height:16px;color:#d4d4d4");
}

// Drags a text selection downward: starts on the first visible text run and
// moves the focus one text run further every frame.
static void step_selection_drag(int frame) {
    uint32_t count = hokka_scene_count(), seen = 0;
    for (uint32_t index = 0; index < count; index++) {
        SceneItem_g item = hokka_scene_item(index);
        if (item.kind_g != 2 || item.y_g < 80.0f || item.y_g > (float)VIEW_HEIGHT - 40.0f) continue;
        float x = item.x_g + item.w_g * 0.6f, y = item.y_g + item.h_g * 0.5f;
        if (frame == 1 && seen == 0) { hokka_pointer_begin_select(item.x_g + 2.0f, y); }
        if ((int)seen == frame) { hokka_pointer_extend_select(x, y); return; }
        seen++;
    }
}

static void step_long_article_edit(int frame) {
    char id[16], text[160];
    snprintf(id, sizeof(id), "p%d", 6 + (frame % 4));
    snprintf(text, sizeof(text), "Edited paragraph %d at frame %d: the analyzer must find this change "
             "among thousands of unchanged Scene IR items.", 6 + (frame % 4), frame);
    set_text(element_by_id(id), text);
}

// ---- Workload table ---------------------------------------------------------

typedef void (*StepFunction)(int step);

typedef enum { SCROLL_NONE = 0, SCROLL_DOWN = 1 } ScrollMode;

typedef struct {
    const char *name;
    const char *path;          // NULL = generated long article
    StepFunction step;
    ScrollMode scroll;
} Workload;

static const Workload g_workloads[] = {
    {"F01_wikipedia_tr_scroll", "research/rendering-008/fixtures/F01_wikipedia_tr.html", NULL, SCROLL_DOWN},
    {"F02_docs_scroll", "research/rendering-008/fixtures/F02_docs_page.html", NULL, SCROLL_DOWN},
    {"F03_github_ui", "research/rendering-008/fixtures/F03_github_ui.html", step_github, SCROLL_NONE},
    {"F04_news_scroll", "research/rendering-008/fixtures/F04_news_images.html", NULL, SCROLL_DOWN},
    {"F05_chat_typing", "research/rendering-008/fixtures/F05_chat_app.html", step_chat_typing, SCROLL_NONE},
    {"F06_long_doc_scroll", "research/rendering-008/fixtures/F06_long_scroll_doc.html", NULL, SCROLL_DOWN},
    {"F07_text_editor", "research/rendering-008/fixtures/F07_text_editor.html", step_editor, SCROLL_NONE},
    {"F08_hover_grid", "research/rendering-008/fixtures/F08_hover_grid.html", step_hover_grid, SCROLL_NONE},
    {"F09_sticky_scroll", "research/rendering-008/fixtures/F09_sticky_nav.html", NULL, SCROLL_DOWN},
    {"F10_animated_opacity", "research/rendering-008/fixtures/F10_animated_opacity.html", step_opacity, SCROLL_NONE},
    {"F11_shadows", "research/rendering-008/fixtures/F11_shadows_filters.html", step_shadow, SCROLL_NONE},
    {"F12_rapid_layout_mut", "research/rendering-008/fixtures/F12_rapid_layout_mut.html", step_layout_mutation, SCROLL_NONE},
    {"F13_fullscreen_anim", "research/rendering-008/fixtures/F13_fullscreen_anim.html", step_fullscreen, SCROLL_NONE},
    {"F14_adversarial_frag", "research/rendering-008/fixtures/F14_adversarial_frag.html", step_adversarial, SCROLL_NONE},
    {"F15_arscc_full_anim", "research/rendering-008/fixtures/F15_arscc_full_anim.html", step_arscc, SCROLL_NONE},
    {"X01_chat_new_message", "research/rendering-008/fixtures/F05_chat_app.html", step_chat_new_message, SCROLL_NONE},
    {"X02_editor_insert_line", "research/rendering-008/fixtures/F07_text_editor.html", step_editor_insert_line, SCROLL_NONE},
    {"X03_selection_drag", "research/rendering-008/fixtures/F02_docs_page.html", step_selection_drag, SCROLL_NONE},
    {"X04_long_article_scroll", NULL, NULL, SCROLL_DOWN},
    {"X05_long_article_edit", NULL, step_long_article_edit, SCROLL_NONE},
    {"X06_editor_insert_line_px", "generated:editor_px", step_editor_insert_line_px, SCROLL_NONE},
};

static char *read_file(const char *path, size_t *out_length) {
    FILE *file = fopen(path, "rb");
    if (!file) return NULL;
    fseek(file, 0, SEEK_END);
    long size = ftell(file);
    fseek(file, 0, SEEK_SET);
    char *buffer = (char *)malloc((size_t)size + 1);
    size_t got = fread(buffer, 1, (size_t)size, file);
    buffer[got] = '\0';
    fclose(file);
    *out_length = got;
    return buffer;
}

// A code editor whose line boxes are whole pixels (line-height:16px + 2px
// padding), so inserting a line moves the lines below by exactly 20 px.
static char *make_pixel_editor(size_t *out_length) {
    size_t capacity = 64 * 1024, length = 0;
    char *html = (char *)malloc(capacity);
    length += (size_t)snprintf(html + length, capacity - length,
        "<html><body style=\"margin:0;background:#1e1e1e;color:#d4d4d4;padding:12px 0\"><div id=\"code\">");
    for (int index = 0; index < 60; index++) {
        length += (size_t)snprintf(html + length, capacity - length,
            "<div id=\"ln%d\" style=\"padding:2px 16px;font-family:monospace;font-size:14px;line-height:16px;"
            "color:#d4d4d4\">%3d | theorem damage_sound_%02d : SoundDamage R S S_prime Dhat := by exact h</div>",
            index, index + 1, index);
    }
    length += (size_t)snprintf(html + length, capacity - length, "</div></body></html>");
    *out_length = length;
    return html;
}

// A long article (1,200 paragraphs, ~2,400 Scene IR items) past the 1,800-item cap.
static char *make_long_article(size_t *out_length) {
    size_t capacity = 1200 * 400 + 1024, length = 0;
    char *html = (char *)malloc(capacity);
    length += (size_t)snprintf(html + length, capacity - length,
        "<html><body style=\"margin:0;background:#ffffff;font-family:sans-serif\">"
        "<h1 style=\"margin:16px 40px\">Türkiye — uzun makale</h1>");
    for (int index = 0; index < 1200; index++) {
        length += (size_t)snprintf(html + length, capacity - length,
            "<p id=\"p%d\" style=\"margin:6px 40px;line-height:1.4;color:#202122\">Paragraph %d of a long "
            "encyclopedic article: history, geography, economy and culture, written long enough to wrap "
            "onto two lines inside the content column.</p>", index, index);
    }
    length += (size_t)snprintf(html + length, capacity - length, "</body></html>");
    *out_length = length;
    return html;
}

// ---- Measurement ------------------------------------------------------------

static int compare_double(const void *first, const void *second) {
    double a = *(const double *)first, b = *(const double *)second;
    return (a > b) - (a < b);
}

// Median analysis time over TIMING_REPEATS dry runs on copies of the tracker.
static double median_analysis_us(const HokkaDamageTracker *tracker, float scroll_y) {
    static HokkaDamageTracker scratch;
    double samples[TIMING_REPEATS];
    for (int repeat = 0; repeat < TIMING_REPEATS; repeat++) {
        memcpy(&scratch, tracker, sizeof(scratch));
        HokkaDamagePlan plan;
        double start = now_us();
        hokka_damage_analyze_scene(&scratch, VIEW_WIDTH, VIEW_HEIGHT, 1.0f, 0.0f, scroll_y, 1, &plan);
        samples[repeat] = now_us() - start;
    }
    qsort(samples, TIMING_REPEATS, sizeof(double), compare_double);
    return samples[TIMING_REPEATS / 2];
}

static void run_workload(const Workload *workload, CpuSurface *incremental, CpuSurface *reference,
                         HokkaDamageTracker *tracker, FILE *frames_csv) {
    size_t length = 0;
    char *html = !workload->path ? make_long_article(&length)
               : strcmp(workload->path, "generated:editor_px") == 0 ? make_pixel_editor(&length)
               : read_file(workload->path, &length);
    if (!html) { fprintf(stderr, "skip %s (missing)\n", workload->name); return; }
    g_saved_style_count = 0;
    g_hover_previous = 0;
    hokka_selection_clear();
    hokka_load_html(make_slice(html), (float)VIEW_WIDTH);
    hokka_recompute_and_layout((float)VIEW_WIDTH);
    hokka_damage_tracker_invalidate(tracker);

    const int64_t viewport_px = (int64_t)VIEW_WIDTH * VIEW_HEIGHT;
    int64_t painted_px = 0, full_px = 0;
    double analysis_samples[STEPS_PER_RUN];
    double incremental_total_us = 0.0, full_total_us = 0.0;
    int mismatches = 0, full_frames = 0, no_op_frames = 0, max_rects = 0, move_frames = 0;
    int64_t moved_px = 0;
    int fallback_histogram[16] = {0};
    uint32_t scene_items = 0;
    float content_height = hokka_content_height();

    for (int step = 0; step <= STEPS_PER_RUN; step++) {
        float scroll_y = 0.0f;
        if (workload->scroll == SCROLL_DOWN) {
            scroll_y = (float)(step * 40);
            float max_scroll = content_height - (float)VIEW_HEIGHT;
            if (max_scroll < 0.0f) max_scroll = 0.0f;
            if (scroll_y > max_scroll) scroll_y = max_scroll;
            if (step == STEPS_PER_RUN) scroll_y += 0.5f;   // one fractional frame
        } else if (step > 0 && workload->step) {
            workload->step(step);
            hokka_recompute_and_layout((float)VIEW_WIDTH);
        }
        scene_items = hokka_scene_count();

        double analysis_us = step > 0 ? median_analysis_us(tracker, scroll_y) : 0.0;
        HokkaDamagePlan plan;
        double start = now_us();
        hokka_damage_analyze_scene(tracker, VIEW_WIDTH, VIEW_HEIGHT, 1.0f, 0.0f, scroll_y, 1, &plan);
        double analysis_end = now_us();
        paint_incremental(incremental, &plan, 0.0f, scroll_y);
        double incremental_end = now_us();
        paint_full(reference, 0.0f, scroll_y);
        double full_end = now_us();

        int differs = memcmp(incremental->bgra, reference->bgra, (size_t)viewport_px * 4u) != 0;
        if (step == 0) continue;   // first frame primes the retained surface

        int64_t frame_painted = plan.is_no_op ? 0 : (plan.is_full_repaint ? viewport_px : plan.damaged_pixels);
        painted_px += frame_painted;
        full_px += viewport_px;
        analysis_samples[step - 1] = analysis_us;
        incremental_total_us += (analysis_end - start) + (incremental_end - analysis_end);
        full_total_us += full_end - incremental_end;
        if (differs) {
            mismatches++;
            fprintf(stderr, "MISMATCH %s step=%d scroll=%.1f fallback=%d rects=%u\n",
                    workload->name, step, scroll_y, (int)plan.fallback_reason, plan.region.count);
        }
        if (plan.is_full_repaint) full_frames++;
        if (plan.is_no_op) no_op_frames++;
#ifndef DAMAGE_BENCH_V1
        if (plan.has_move) { move_frames++; moved_px += plan.moved_pixels; }
#endif
        if ((int)plan.region.count > max_rects) max_rects = (int)plan.region.count;
        if ((unsigned)plan.fallback_reason < 16u) fallback_histogram[plan.fallback_reason]++;
        if (frames_csv) {
            fprintf(frames_csv, "%s,%d,%.1f,%u,%d,%d,%u,%lld,%.5f,%.2f,%.1f,%.1f,%d\n",
                    workload->name, step, scroll_y, scene_items, (int)plan.is_full_repaint,
                    (int)plan.fallback_reason, plan.region.count, (long long)frame_painted,
                    (double)frame_painted / (double)viewport_px, analysis_us,
                    incremental_end - analysis_end, full_end - incremental_end, differs);
        }
    }

    qsort(analysis_samples, STEPS_PER_RUN, sizeof(double), compare_double);
    printf("{\"workload\":\"%s\",\"scene_items\":%u,\"frames\":%d,\"mismatches\":%d,"
           "\"full_frames\":%d,\"no_op_frames\":%d,\"mean_q\":%.5f,\"pixel_reduction\":%.2f,"
           "\"analysis_us_p50\":%.2f,\"analysis_us_p95\":%.2f,\"max_rects\":%d,"
           "\"incremental_ms\":%.2f,\"full_ms\":%.2f,\"cpu_speedup\":%.2f,"
           "\"move_frames\":%d,\"moved_q\":%.5f,\"fallbacks\":[",
           workload->name, scene_items, STEPS_PER_RUN, mismatches, full_frames, no_op_frames,
           (double)painted_px / (double)full_px,
           painted_px > 0 ? (double)full_px / (double)painted_px : 0.0,
           analysis_samples[STEPS_PER_RUN / 2], analysis_samples[(STEPS_PER_RUN * 95) / 100],
           max_rects, incremental_total_us / 1000.0, full_total_us / 1000.0,
           incremental_total_us > 0.0 ? full_total_us / incremental_total_us : 0.0,
           move_frames, (double)moved_px / (double)full_px);
    for (int reason = 0; reason < 10; reason++) printf("%s%d", reason ? "," : "", fallback_histogram[reason]);
    printf("]}\n");
    fflush(stdout);
    free(html);
}

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *filter = argc > 1 ? argv[1] : NULL;
    const char *csv_path = getenv("DAMAGE_BENCH_FRAMES_CSV");
    FILE *frames_csv = csv_path ? fopen(csv_path, "w") : NULL;
    if (frames_csv) fprintf(frames_csv, "workload,step,scroll_y,scene_items,full,fallback,rects,"
                                        "painted_px,q,analysis_us,incremental_paint_us,full_paint_us,mismatch\n");
    CpuSurface incremental = make_surface();
    CpuSurface reference = make_surface();
    static HokkaDamageTracker tracker;
    hokka_damage_tracker_init(&tracker);
#ifndef DAMAGE_BENCH_V1
    const char *moves = getenv("DAMAGE_BENCH_ALLOW_MOVES");
    tracker.allow_moves = (moves && moves[0] == '1') ? 1 : 0;
#endif
    fprintf(stderr, "sizeof(HokkaDamageTracker) = %zu\n", sizeof(HokkaDamageTracker));

    int workload_count = (int)(sizeof(g_workloads) / sizeof(g_workloads[0]));
    for (int index = 0; index < workload_count; index++) {
        if (filter && !strstr(g_workloads[index].name, filter)) continue;
        run_workload(&g_workloads[index], &incremental, &reference, &tracker, frames_csv);
    }
    if (frames_csv) fclose(frames_csv);
    return 0;
}
