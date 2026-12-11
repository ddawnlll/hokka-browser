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
//   hokka_paint_scene_range() paints a slice of items, so the Hokka UI shell
//   can paint chrome below the page and its floating layer above it (#148).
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
#include <stdint.h>

#include "hokka_core.h"
#include "image.h"
#include "scene_painter.h"

#define SCENE_RECT        1
#define SCENE_TEXT        2
#define SCENE_IMAGE       3
#define SCENE_GROUP_BEGIN 4
#define SCENE_GROUP_END   5

static float g_hl_x, g_hl_y, g_hl_w, g_hl_h;

void hokka_paint_set_highlight(float x, float y, float w, float h) {
    g_hl_x = x; g_hl_y = y; g_hl_w = w; g_hl_h = h;
}

// One walk over Scene IR items [first, end): culls, optionally counts into
// `st`, and draws through `p` when given. Counting and drawing share the
// visibility rules. `whole` is a full-document paint: it clears the canvas and
// draws the selection and DevTools highlight; a slice draws items only.
static void paint_items(const HokkaScenePainter *p, float vw, float vh,
                        float scroll_x, float scroll_y, HokkaFramePlanStats *st,
                        uint32_t first, uint32_t end, int whole) {
    if (p && !p->clear_canvas) p = NULL;
    if (p && whole) {
        uint32_t canvas_bg = hokka_canvas_bg_color();
        if ((canvas_bg >> 24) == 0) canvas_bg = 0xFFFFFFFFu;
        p->clear_canvas(p->ctx, canvas_bg, vw, vh);
    }

    uint32_t count = hokka_scene_count();
    if (end > count) end = count;
    int skip_group_depth = 0;
    for (uint32_t i = first; i < end; i++) {
        SceneItem_g it = hokka_scene_item(i);
        float x = it.x_g - scroll_x;
        float y = it.y_g - scroll_y;
        if (it.kind_g == SCENE_GROUP_BEGIN) {
            if (skip_group_depth > 0) { skip_group_depth++; continue; }
            if (it.opacity_g <= 0.0f || y + it.h_g < -4.0f || y > vh + 4.0f) {
                skip_group_depth = 1;
                continue;
            }
            if (p && p->begin_group) p->begin_group(p->ctx, it.opacity_g, x, y, it.w_g, it.h_g);
            continue;
        }
        if (it.kind_g == SCENE_GROUP_END) {
            if (skip_group_depth > 0) { skip_group_depth--; continue; }
            if (p && p->end_group) p->end_group(p->ctx);
            continue;
        }
        if (st) st->total_items++;
        // Dead-draw elimination for empty overflow:hidden clips, then viewport
        // culling (text keeps a wider margin for glyph overhang) [M:0.5.2§10b].
        int clipped = (it.clip_w_g >= 0.0f && it.clip_h_g >= 0.0f);
        float pad = it.kind_g == SCENE_TEXT ? 32.0f : 4.0f;
        if (skip_group_depth > 0 ||
            (it.clip_w_g >= 0.0f && it.clip_w_g <= 0.0f) || (it.clip_h_g >= 0.0f && it.clip_h_g <= 0.0f) ||
            y + it.h_g < -4.0f || y > vh + 4.0f || x + it.w_g < -pad || x > vw + pad ||
            (it.kind_g != SCENE_RECT && it.kind_g != SCENE_TEXT && it.kind_g != SCENE_IMAGE)) {
            if (st) st->culled_items++;
            continue;
        }
        if (st) {
            st->drawn_items++;
            if (clipped) st->clip_items++;
            if (it.kind_g == SCENE_RECT) {
                st->rect_items++;
                if (it.border_width_g > 0.0f && it.border_color_g != 0) st->border_items++;
            } else if (it.kind_g == SCENE_TEXT) {
                st->text_items++;
            } else {
                st->image_items++;
            }
        }
        if (!p) continue;

        int has_clip = (clipped && p->push_clip && p->pop_clip);
        if (it.kind_g == SCENE_RECT && p->draw_rect) {
            if (has_clip) p->push_clip(p->ctx, it.clip_x_g - scroll_x, it.clip_y_g - scroll_y, it.clip_w_g, it.clip_h_g);
            p->draw_rect(p->ctx, x, y, it.w_g, it.h_g,
                         it.radius_g, it.color_g, it.border_width_g, it.border_color_g);
            if (has_clip) p->pop_clip(p->ctx);
        } else if (it.kind_g == SCENE_TEXT && p->draw_text) {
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

    if (!whole) return;
    // Selection highlight rectangles in document coordinates [M:0.5.2§9.2].
    if (p && p->draw_rect) {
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
    // The DevTools highlight belongs to the page document, never the chrome (#197).
    if (p && p->draw_rect && g_hl_w > 0.0f && g_hl_h > 0.0f && hokka_doc_current() == 0)
        p->draw_rect(p->ctx, g_hl_x - scroll_x, g_hl_y - scroll_y, g_hl_w, g_hl_h,
                     0.0f, 0x4D5C8DF6u, 1.5f, 0xFF3D74E8u);
}

// Full-document walk: every item, canvas clear, selection and highlight.
static void paint_scene(const HokkaScenePainter *p, float vw, float vh,
                        float scroll_x, float scroll_y, HokkaFramePlanStats *st) {
    paint_items(p, vw, vh, scroll_x, scroll_y, st, 0u, UINT32_MAX, 1);
}

// Paints Scene IR items [first, end) through `p` with no canvas clear, no
// selection and no highlight (see scene_painter.h).
void hokka_paint_scene_range(const HokkaScenePainter *p, float vw, float vh,
                             uint32_t first, uint32_t end) {
    paint_items(p, vw, vh, 0.0f, 0.0f, NULL, first, end, 0);
}

void hokka_paint_visible_scene_offset(const HokkaScenePainter *p,
                                      float vw, float vh,
                                      float scroll_x, float scroll_y) {
    paint_scene(p, vw, vh, scroll_x, scroll_y, NULL);
}

void hokka_paint_visible_scene(const HokkaScenePainter *p,
                               float vw, float vh, float scroll_y) {
    paint_scene(p, vw, vh, 0.0f, scroll_y, NULL);
}

// Paints through `p` if given and fills `out_stats` (the DevTools Zaman/Sahne
// frame plan) in the same walk.
void hokka_paint_visible_scene_ex(const HokkaScenePainter *p,
                                  float vw, float vh, float scroll_y,
                                  HokkaFramePlanStats *out_stats) {
    HokkaFramePlanStats st = {0, 0, 0, 0, 0, 0, 0, 0};
    paint_scene(p, vw, vh, 0.0f, scroll_y, out_stats ? &st : NULL);
    if (out_stats) *out_stats = st;
}
