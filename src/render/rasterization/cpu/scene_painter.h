// ============================================================================
// src/render/rasterization/cpu/scene_painter.h — Portable Scene IR -> platform rasterizer translator
// ============================================================================
//
// WHY
//   Avoids duplicating Scene IR iteration, viewport culling, dead-draw clip
//   elimination, and scroll-offset translation across macOS, Windows, and
//   Linux native shells without introducing a second display-list [M:Y5].
//
// WHAT
//   Declares HokkaScenePainter (7 leaf draw callbacks), HokkaFramePlanStats,
//   hokka_paint_visible_scene(), and hokka_paint_visible_scene_ex(), which
//   walks visible Goose SceneItems directly.
//
// WHERE
//   macos/wgpu_renderer.m (or windows/ / linux/) ──calls──▶ host/scene_painter.c
//                                                             └──reads──▶ hokka_core.h
//
// INVARIANTS
//   - Zero OS-specific headers; pure C over hokka_core.h + image.h.
//   - Zero heap allocations and zero duplicate IR storage [M:Y5].
//
// MONOGRAPH   [M:Y5] [M:0.5.2§10b]
// ============================================================================

#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    void *ctx;
    void (*clear_canvas)(void *ctx, uint32_t argb, float vw, float vh);
    void (*push_clip)(void *ctx, float x, float y, float w, float h);
    void (*pop_clip)(void *ctx);
    void (*draw_rect)(void *ctx, float x, float y, float w, float h,
                      float radius, uint32_t fill_argb, float border_w, uint32_t border_argb);
    void (*draw_text)(void *ctx, float x, float y, float w, float h,
                      const uint8_t *utf8, int64_t len,
                      const uint8_t *font_family, int64_t ff_len,
                      float font_size, uint32_t font_weight,
                      uint8_t is_italic, uint8_t is_mono,
                      uint32_t color_argb, uint8_t text_deco);
    void (*draw_image)(void *ctx, uint32_t img_id, const uint8_t *rgba, uint32_t iw, uint32_t ih,
                       float x, float y, float w, float h,
                       float src_x, float src_y, float src_w, float src_h);
    void (*begin_group)(void *ctx, float opacity, float x, float y, float w, float h);
    void (*end_group)(void *ctx);
} HokkaScenePainter;

// Per-frame Scene IR culling and primitive statistics emitted by
// hokka_paint_visible_scene_ex() for DevTools Zaman & Sahne panels [M:Y5].
typedef struct {
    uint32_t total_items;
    uint32_t drawn_items;
    uint32_t culled_items;
    uint32_t text_items;
    uint32_t rect_items;
    uint32_t border_items;
    uint32_t image_items;
    uint32_t clip_items;
} HokkaFramePlanStats;

// Walks visible Scene IR items in [0, vw] x [0, vh] at `scroll_y`, invokes `painter`
// (when non-NULL), and optionally writes frame-plan metrics to `out_stats`.
void hokka_paint_visible_scene_ex(const HokkaScenePainter *painter,
                                  float vw, float vh, float scroll_y,
                                  HokkaFramePlanStats *out_stats);
// Walks visible Scene IR items in [0, vw] x [0, vh] at `(scroll_x, scroll_y)` and invokes `painter`.
void hokka_paint_visible_scene_offset(const HokkaScenePainter *painter,
                                      float vw, float vh,
                                      float scroll_x, float scroll_y);

// Paints Scene IR items [first, end) of the selected document, unscrolled,
// without clearing the canvas and without selection or DevTools highlight.
// The Hokka UI shell uses it to paint chrome below and above the page (#148).
void hokka_paint_scene_range(const HokkaScenePainter *painter, float vw, float vh,
                             uint32_t first, uint32_t end);

// Walks visible Scene IR items in [0, vw] x [0, vh] at `scroll_y` and invokes `painter`.
void hokka_paint_visible_scene(const HokkaScenePainter *painter,
                               float vw, float vh, float scroll_y);

// Paints only the logical clip rectangle `[clip_x, clip_x+clip_w] x [clip_y, clip_y+clip_h]`
// in canonical paint order, clearing and redrawing all intersecting primitives.
void hokka_paint_scene_clipped(const HokkaScenePainter *painter,
                               float vw, float vh,
                               float scroll_x, float scroll_y,
                               float clip_x, float clip_y,
                               float clip_w, float clip_h,
                               HokkaFramePlanStats *out_stats);

// DevTools element highlight in document coordinates, drawn over the page by
// every paint until replaced; w <= 0 removes it.
void hokka_paint_set_highlight(float x, float y, float w, float h);

// Reads the current DevTools element highlight rectangle in document coordinates.
// Returns 1 if an active highlight exists (w > 0 && h > 0), 0 otherwise.
int hokka_paint_get_highlight(float *out_x, float *out_y, float *out_w, float *out_h);

#ifdef __cplusplus
}
#endif
