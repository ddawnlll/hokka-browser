// ============================================================================
// host/scene_painter.c — Portable Scene IR -> platform rasterizer translator
// ============================================================================
//
// WHY
//   Centralizes Scene IR traversal, viewport culling, dead-draw clip
//   suppression, and scroll-Y translation so each OS shell only implements
//   the 7 leaf drawing primitives [M:Y5] [M:0.5.2§10b].
//
// WHAT
//   Implements hokka_paint_visible_scene_ex() and hokka_paint_visible_scene()
//   directly over Goose Scene IR with optional HokkaFramePlanStats collection.
//
// WHERE
//   macos/wgpu_renderer.m (or windows/ / linux/) ──calls──▶ host/scene_painter.c
//
// INVARIANTS
//   - Zero OS-specific headers; zero heap allocations per frame.
//   - Viewport-culled in Y [-4, vh+4] and X [-32, vw+32] for text.
//
// MONOGRAPH   [M:Y5] [M:0.5.2§10b]
// ============================================================================

#include <stddef.h>

#include "hokka_core.h"
#include "image.h"
#include "scene_painter.h"

#define SCENE_RECT  1
#define SCENE_TEXT  2
#define SCENE_IMAGE 3

// Walks visible Scene IR items, optionally invokes `painter`, and records frame-plan metrics [M:Y5].
void hokka_paint_visible_scene_ex(const HokkaScenePainter *p,
                                  float vw, float vh, float scroll_y,
                                  HokkaFramePlanStats *out_stats) {
    HokkaFramePlanStats stats = {0, 0, 0, 0, 0, 0, 0, 0};
    if (!p && !out_stats) return;
    if (p && !p->clear_canvas && !out_stats) return;

    if (p && p->clear_canvas) {
        uint32_t canvas_bg = hokka_canvas_bg_color();
        if ((canvas_bg >> 24) == 0) canvas_bg = 0xFFFFFFFFu;
        p->clear_canvas(p->ctx, canvas_bg, vw, vh);
    }

    uint32_t count = hokka_scene_count();
    stats.total_items = count;
    for (uint32_t i = 0; i < count; i++) {
        SceneItem_g it = hokka_scene_item(i);
        // Dead-draw elimination for empty overflow:hidden clips [M:0.5.2§10b].
        if ((it.clip_w_g >= 0.0f && it.clip_w_g <= 0.0f) ||
            (it.clip_h_g >= 0.0f && it.clip_h_g <= 0.0f)) {
            stats.culled_items++;
            continue;
        }
        float y = it.y_g - scroll_y;
        // Viewport culling: skip off-screen items [M:0.5.2§10b].
        if (y + it.h_g < -4.0f || y > vh + 4.0f) {
            stats.culled_items++;
            continue;
        }

        int clipped = (it.clip_w_g >= 0.0f && it.clip_h_g >= 0.0f);
        int has_clip = (clipped && p && p->push_clip && p->pop_clip);

        if (it.kind_g == SCENE_RECT) {
            if (p && p->draw_rect) {
                if (has_clip) p->push_clip(p->ctx, it.clip_x_g, it.clip_y_g - scroll_y, it.clip_w_g, it.clip_h_g);
                p->draw_rect(p->ctx, it.x_g, y, it.w_g, it.h_g,
                             it.radius_g, it.color_g, it.border_width_g, it.border_color_g);
                if (has_clip) p->pop_clip(p->ctx);
            }
            stats.drawn_items++;
            stats.rect_items++;
            if (it.border_width_g > 0.0f && it.border_color_g != 0) stats.border_items++;
            if (clipped) stats.clip_items++;
        } else if (it.kind_g == SCENE_TEXT) {
            if (it.x_g + it.w_g < -32.0f || it.x_g > vw + 32.0f) {
                stats.culled_items++;
                continue;
            }
            int64_t tlen = 0;
            const uint8_t *txt = hokka_scene_text(i, &tlen);
            if (!txt || tlen <= 0) {
                stats.culled_items++;
                continue;
            }
            if (p && p->draw_text) {
                int64_t fflen = 0;
                const uint8_t *ff = hokka_scene_font_family(i, &fflen);
                if (has_clip) p->push_clip(p->ctx, it.clip_x_g, it.clip_y_g - scroll_y, it.clip_w_g, it.clip_h_g);
                p->draw_text(p->ctx, it.x_g, y, it.w_g, it.h_g,
                             txt, tlen, ff, fflen,
                             it.font_size_g, it.font_weight_g,
                             it.is_italic_g, it.is_monospace_g,
                             it.color_g, it.text_deco_g);
                if (has_clip) p->pop_clip(p->ctx);
            }
            stats.drawn_items++;
            stats.text_items++;
            if (clipped) stats.clip_items++;
        } else if (it.kind_g == SCENE_IMAGE && it.img_id_g > 0) {
            uint32_t iw = 0, ih = 0;
            const uint8_t *rgba = hokka_image_pixels(it.img_id_g, &iw, &ih);
            if (!rgba || iw == 0 || ih == 0 || it.w_g <= 0.0f || it.h_g <= 0.0f) {
                stats.culled_items++;
                continue;
            }
            if (p && p->draw_image) {
                if (has_clip) p->push_clip(p->ctx, it.clip_x_g, it.clip_y_g - scroll_y, it.clip_w_g, it.clip_h_g);
                p->draw_image(p->ctx, it.img_id_g, rgba, iw, ih,
                              it.x_g, y, it.w_g, it.h_g,
                              it.src_x_g, it.src_y_g, it.src_w_g, it.src_h_g);
                if (has_clip) p->pop_clip(p->ctx);
            }
            stats.drawn_items++;
            stats.image_items++;
            if (clipped) stats.clip_items++;
        } else {
            stats.culled_items++;
        }
    }
    if (out_stats) *out_stats = stats;
}

// Walks visible Scene IR items and invokes `painter` without collecting metrics.
void hokka_paint_visible_scene(const HokkaScenePainter *p,
                               float vw, float vh, float scroll_y) {
    hokka_paint_visible_scene_ex(p, vw, vh, scroll_y, NULL);
}
