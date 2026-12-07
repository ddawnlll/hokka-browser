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
//   Implements hokka_paint_visible_scene() directly over Goose Scene IR.
//   hokka_paint_visible_scene_ex() also counts the frame plan for DevTools.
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

#define SCENE_RECT        1
#define SCENE_TEXT        2
#define SCENE_IMAGE       3
#define SCENE_GROUP_BEGIN 4
#define SCENE_GROUP_END   5

void hokka_paint_visible_scene_offset(const HokkaScenePainter *p,
                                      float vw, float vh,
                                      float scroll_x, float scroll_y) {
    if (!p || !p->clear_canvas) return;

    uint32_t canvas_bg = hokka_canvas_bg_color();
    if ((canvas_bg >> 24) == 0) canvas_bg = 0xFFFFFFFFu;
    p->clear_canvas(p->ctx, canvas_bg, vw, vh);

    uint32_t count = hokka_scene_count();
    int skip_group_depth = 0;
    for (uint32_t i = 0; i < count; i++) {
        SceneItem_g it = hokka_scene_item(i);
        if (it.kind_g == SCENE_GROUP_BEGIN) {
            if (skip_group_depth > 0) { skip_group_depth++; continue; }
            float y = it.y_g - scroll_y;
            if (it.opacity_g <= 0.0f || y + it.h_g < -4.0f || y > vh + 4.0f) {
                skip_group_depth = 1;
                continue;
            }
            if (p->begin_group) p->begin_group(p->ctx, it.opacity_g, it.x_g - scroll_x, y, it.w_g, it.h_g);
            continue;
        }
        if (it.kind_g == SCENE_GROUP_END) {
            if (skip_group_depth > 0) { skip_group_depth--; continue; }
            if (p->end_group) p->end_group(p->ctx);
            continue;
        }
        if (skip_group_depth > 0) continue;
        // Dead-draw elimination for empty overflow:hidden clips [M:0.5.2§10b].
        if ((it.clip_w_g >= 0.0f && it.clip_w_g <= 0.0f) ||
            (it.clip_h_g >= 0.0f && it.clip_h_g <= 0.0f)) continue;
        float x = it.x_g - scroll_x;
        float y = it.y_g - scroll_y;
        // Viewport culling: skip off-screen items [M:0.5.2§10b].
        if (y + it.h_g < -4.0f || y > vh + 4.0f) continue;

        int has_clip = (it.clip_w_g >= 0.0f && it.clip_h_g >= 0.0f && p->push_clip && p->pop_clip);

        if (it.kind_g == SCENE_RECT && p->draw_rect) {
            if (x + it.w_g < -4.0f || x > vw + 4.0f) continue;
            if (has_clip) p->push_clip(p->ctx, it.clip_x_g - scroll_x, it.clip_y_g - scroll_y, it.clip_w_g, it.clip_h_g);
            p->draw_rect(p->ctx, x, y, it.w_g, it.h_g,
                         it.radius_g, it.color_g, it.border_width_g, it.border_color_g);
            if (has_clip) p->pop_clip(p->ctx);
        } else if (it.kind_g == SCENE_TEXT && p->draw_text) {
            if (x + it.w_g < -32.0f || x > vw + 32.0f) continue;
            int64_t tlen = 0;
            const uint8_t *txt = hokka_scene_text(i, &tlen);
            if (!txt || tlen <= 0) continue;
            int64_t fflen = 0;
            const uint8_t *ff = hokka_scene_font_family(i, &fflen);
            if (has_clip) p->push_clip(p->ctx, it.clip_x_g - scroll_x, it.clip_y_g - scroll_y, it.clip_w_g, it.clip_h_g);
            p->draw_text(p->ctx, x, y, it.w_g, it.h_g,
                         txt, tlen, ff, fflen,
                         it.font_size_g, it.font_weight_g,
                         it.is_italic_g, it.is_monospace_g,
                         it.color_g, it.text_deco_g);
            if (has_clip) p->pop_clip(p->ctx);
        } else if (it.kind_g == SCENE_IMAGE && it.img_id_g > 0 && p->draw_image) {
            if (x + it.w_g < -4.0f || x > vw + 4.0f) continue;
            uint32_t iw = 0, ih = 0;
            const uint8_t *rgba = hokka_image_pixels(it.img_id_g, &iw, &ih);
            if (!rgba || iw == 0 || ih == 0 || it.w_g <= 0.0f || it.h_g <= 0.0f) continue;
            if (has_clip) p->push_clip(p->ctx, it.clip_x_g - scroll_x, it.clip_y_g - scroll_y, it.clip_w_g, it.clip_h_g);
            p->draw_image(p->ctx, it.img_id_g, rgba, iw, ih,
                          x, y, it.w_g, it.h_g,
                          it.src_x_g, it.src_y_g, it.src_w_g, it.src_h_g);
            if (has_clip) p->pop_clip(p->ctx);
        }
    }

    // Selection highlight rectangles in document coordinates [M:0.5.2§9.2].
    if (p->draw_rect) {
        uint32_t sel_n = hokka_selection_rect_count();
        for (uint32_t s = 0; s < sel_n; s++) {
            SelRect_g sr = hokka_selection_rect(s);
            float sx = sr.x_g - scroll_x;
            float sy = sr.y_g - scroll_y;
            if (sy + sr.h_g < -4.0f || sy > vh + 4.0f) continue;
            if (sx + sr.w_g < -4.0f || sx > vw + 4.0f) continue;
            if (sr.w_g <= 0.0f || sr.h_g <= 0.0f) continue;
            p->draw_rect(p->ctx, sx, sy, sr.w_g, sr.h_g,
                         0.0f, 0x593373F2u, 0.0f, 0u);
        }
    }
}

void hokka_paint_visible_scene(const HokkaScenePainter *p,
                               float vw, float vh, float scroll_y) {
    hokka_paint_visible_scene_offset(p, vw, vh, 0.0f, scroll_y);
}

// Counts what hokka_paint_visible_scene_offset() draws at (0, scroll_y) for
// the DevTools Zaman/Sahne frame plan, then paints through `p` if given.
// A separate pass keeps the paint loop free of bookkeeping.
void hokka_paint_visible_scene_ex(const HokkaScenePainter *p,
                                  float vw, float vh, float scroll_y,
                                  HokkaFramePlanStats *out_stats) {
    if (out_stats) {
        HokkaFramePlanStats st = {0, 0, 0, 0, 0, 0, 0, 0};
        uint32_t count = hokka_scene_count();
        int skip = 0;
        for (uint32_t i = 0; i < count; i++) {
            SceneItem_g it = hokka_scene_item(i);
            float y = it.y_g - scroll_y;
            if (it.kind_g == SCENE_GROUP_BEGIN) {   // groups mirror the paint loop's skipping
                if (skip > 0 || it.opacity_g <= 0.0f || y + it.h_g < -4.0f || y > vh + 4.0f) skip++;
                continue;
            }
            if (it.kind_g == SCENE_GROUP_END) { if (skip > 0) skip--; continue; }
            st.total_items++;
            int clipped = (it.clip_w_g >= 0.0f && it.clip_h_g >= 0.0f);
            float pad = it.kind_g == SCENE_TEXT ? 32.0f : 4.0f;
            if (skip > 0 || (clipped && (it.clip_w_g <= 0.0f || it.clip_h_g <= 0.0f)) ||
                y + it.h_g < -4.0f || y > vh + 4.0f || it.x_g + it.w_g < -pad || it.x_g > vw + pad ||
                (it.kind_g != SCENE_RECT && it.kind_g != SCENE_TEXT && it.kind_g != SCENE_IMAGE)) {
                st.culled_items++;
                continue;
            }
            st.drawn_items++;
            if (clipped) st.clip_items++;
            if (it.kind_g == SCENE_RECT) {
                st.rect_items++;
                if (it.border_width_g > 0.0f && it.border_color_g != 0) st.border_items++;
            } else if (it.kind_g == SCENE_TEXT) {
                st.text_items++;
            } else {
                st.image_items++;
            }
        }
        *out_stats = st;
    }
    if (p) hokka_paint_visible_scene_offset(p, vw, vh, 0.0f, scroll_y);
}
