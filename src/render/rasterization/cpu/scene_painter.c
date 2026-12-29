// ============================================================================
// src/render/rasterization/cpu/scene_painter.c — Portable Scene IR -> platform rasterizer translator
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

#include <math.h>
#include <stddef.h>
#include <stdint.h>

#include "hokka_core.h"
#include "engine/images/decoder.h"
#include "render/rasterization/cpu/scene_painter.h"

#define SCENE_RECT        1
#define SCENE_TEXT        2
#define SCENE_IMAGE       3
#define SCENE_GROUP_BEGIN 4
#define SCENE_GROUP_END   5
#define SCENE_RANGE_TRACK 6
#define SCENE_RANGE_THUMB 7

static float g_hl_x, g_hl_y, g_hl_w, g_hl_h;

void hokka_paint_set_highlight(float x, float y, float w, float h) {
    g_hl_x = x; g_hl_y = y; g_hl_w = w; g_hl_h = h;
}

int hokka_paint_get_highlight(float *out_x, float *out_y, float *out_w, float *out_h) {
    if (out_x) *out_x = g_hl_x;
    if (out_y) *out_y = g_hl_y;
    if (out_w) *out_w = g_hl_w;
    if (out_h) *out_h = g_hl_h;
    return (g_hl_w > 0.0f && g_hl_h > 0.0f) ? 1 : 0;
}

// Largest descendant paint margins of the opacity group beginning at
// `begin_index`: text needs 32 logical px in X and max(8, 0.40 * font_size)
// in Y (descender overhang, mirroring host/damage.c footprints), other
// leaves need 4 + border_width. The group cull uses these instead of a flat
// 4 px, so a group whose bounds sit above a damage rect is not skipped when
// a child's ink descends into the rect. Cost O(group size) per group begin.
//
// Called by paint_scene_region at SCENE_GROUP_BEGIN.
static void group_descendant_margins(uint32_t begin_index, uint32_t item_count,
                                     float *out_pad_x, float *out_pad_y) {
    float pad_x = 4.0f, pad_y = 4.0f;
    uint32_t depth = 1;
    for (uint32_t index = begin_index + 1; index < item_count && depth > 0; index++) {
        SceneItem_g child = hokka_scene_item(index);
        if (child.kind_g == SCENE_GROUP_BEGIN) { depth++; continue; }
        if (child.kind_g == SCENE_GROUP_END) { depth--; continue; }
        if (child.kind_g == SCENE_TEXT) {
            float font_size = (child.font_size_g > 4.0f && isfinite(child.font_size_g)) ? child.font_size_g : 16.0f;
            float child_pad_y = fmaxf(8.0f, font_size * 0.40f);
            if (32.0f > pad_x) pad_x = 32.0f;
            if (child_pad_y > pad_y) pad_y = child_pad_y;
        } else if (child.kind_g == SCENE_RECT || child.kind_g == SCENE_IMAGE || child.kind_g == SCENE_RANGE_TRACK || child.kind_g == SCENE_RANGE_THUMB) {
            float margin = 4.0f + child.border_width_g;
            if (margin > pad_x) pad_x = margin;
            if (margin > pad_y) pad_y = margin;
        }
    }
    *out_pad_x = pad_x;
    *out_pad_y = pad_y;
}

// One walk over Scene IR items [first, end): culls against
// `[rx0, rx1] x [ry0, ry1]`, optionally counts into `st`, and draws through `p`
// when given. Counting and drawing share identical visibility and canonical
// paint-order rules. `whole` is a full-document paint: it clears the canvas
// and draws the selection and DevTools highlight; a slice draws items only.
static void paint_scene_region(const HokkaScenePainter *p, float vw, float vh,
                               float scroll_x, float scroll_y,
                               float rx0, float ry0, float rx1, float ry1,
                               int apply_outer_clip,
                               HokkaFramePlanStats *st,
                               uint32_t first, uint32_t end, int whole) {
    if (p && !p->clear_canvas) p = NULL;
    int pushed_outer = (apply_outer_clip && p && p->push_clip && p->pop_clip);
    if (pushed_outer) {
        p->push_clip(p->ctx, rx0, ry0, rx1 - rx0, ry1 - ry0);
    }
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
            float group_pad_x = 4.0f, group_pad_y = 4.0f;
            if (it.opacity_g > 0.0f) group_descendant_margins(i, end, &group_pad_x, &group_pad_y);
            if (it.opacity_g <= 0.0f ||
                y + it.h_g < ry0 - group_pad_y || y > ry1 + group_pad_y ||
                x + it.w_g < rx0 - group_pad_x || x > rx1 + group_pad_x) {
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
        // Dead-draw elimination for empty overflow:hidden clips, then region/viewport
        // culling (text keeps a wider margin for glyph overhang) [M:0.5.2§10b].
        int clipped = (it.clip_w_g >= 0.0f && it.clip_h_g >= 0.0f);
        float pad_x = it.kind_g == SCENE_TEXT ? 32.0f : (4.0f + it.border_width_g);
        // Text ink descends below the box (CoreText descender overhang):
        // mirror the damage analyzer's pad so an unchanged run whose ink
        // enters a damage rect is repainted instead of culled and erased.
        float pad_y = 4.0f + it.border_width_g;
        if (it.kind_g == SCENE_TEXT) {
            float font_size = (it.font_size_g > 4.0f && isfinite(it.font_size_g)) ? it.font_size_g : 16.0f;
            pad_y = fmaxf(8.0f, font_size * 0.40f) + it.border_width_g;
        }
        if (skip_group_depth > 0 ||
            (it.clip_w_g >= 0.0f && it.clip_w_g <= 0.0f) || (it.clip_h_g >= 0.0f && it.clip_h_g <= 0.0f) ||
            y + it.h_g < ry0 - pad_y || y > ry1 + pad_y ||
            x + it.w_g < rx0 - pad_x || x > rx1 + pad_x ||
            (it.kind_g != SCENE_RECT && it.kind_g != SCENE_TEXT && it.kind_g != SCENE_IMAGE && it.kind_g != SCENE_RANGE_TRACK && it.kind_g != SCENE_RANGE_THUMB)) {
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
        if (it.kind_g == SCENE_RANGE_TRACK && p->draw_rect) {
            // Track: horizontal line centred on (y, h/2 thickness) in item units.
            float track_h = it.h_g * 0.25f; if (track_h < 2.0f) track_h = 2.0f; if (track_h > it.h_g) track_h = it.h_g;
            if (has_clip) p->push_clip(p->ctx, it.clip_x_g - scroll_x, it.clip_y_g - scroll_y, it.clip_w_g, it.clip_h_g);
            p->draw_rect(p->ctx, x, y - track_h * 0.5f, it.w_g, track_h,
                         track_h * 0.5f, it.color_g, 0.0f, 0u);
            if (has_clip) p->pop_clip(p->ctx);
        } else if (it.kind_g == SCENE_RANGE_THUMB && p->draw_rect) {
            if (has_clip) p->push_clip(p->ctx, it.clip_x_g - scroll_x, it.clip_y_g - scroll_y, it.clip_w_g, it.clip_h_g);
            p->draw_rect(p->ctx, x, y, it.w_g, it.h_g,
                         it.radius_g, it.color_g, 0.0f, 0u);
            if (has_clip) p->pop_clip(p->ctx);
        } else if (it.kind_g == SCENE_RECT && p->draw_rect) {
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

    // Selection highlight rectangles in document coordinates [M:0.5.2§9.2].
    if (p && p->draw_rect && whole) {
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
    if (p && p->draw_rect && whole && g_hl_w > 0.0f && g_hl_h > 0.0f && hokka_doc_current() == 0)
        p->draw_rect(p->ctx, g_hl_x - scroll_x, g_hl_y - scroll_y, g_hl_w, g_hl_h,
                     0.0f, 0x4D5C8DF6u, 1.5f, 0xFF3D74E8u);
    if (pushed_outer) {
        p->pop_clip(p->ctx);
    }
}

void hokka_paint_visible_scene_offset(const HokkaScenePainter *p,
                                      float vw, float vh,
                                      float scroll_x, float scroll_y) {
    paint_scene_region(p, vw, vh, scroll_x, scroll_y, 0.0f, 0.0f, vw, vh, 0, NULL, 0u, UINT32_MAX, 1);
}

void hokka_paint_visible_scene(const HokkaScenePainter *p,
                               float vw, float vh, float scroll_y) {
    paint_scene_region(p, vw, vh, 0.0f, scroll_y, 0.0f, 0.0f, vw, vh, 0, NULL, 0u, UINT32_MAX, 1);
}

// Paints through `p` if given and fills `out_stats` (the DevTools Zaman/Sahne
// frame plan) in the same walk.
void hokka_paint_visible_scene_ex(const HokkaScenePainter *p,
                                  float vw, float vh, float scroll_y,
                                  HokkaFramePlanStats *out_stats) {
    HokkaFramePlanStats st = {0, 0, 0, 0, 0, 0, 0, 0};
    paint_scene_region(p, vw, vh, 0.0f, scroll_y, 0.0f, 0.0f, vw, vh, 0, out_stats ? &st : NULL,
                       0u, UINT32_MAX, 1);
    if (out_stats) *out_stats = st;
}

void hokka_paint_scene_clipped(const HokkaScenePainter *p,
                               float vw, float vh,
                               float scroll_x, float scroll_y,
                               float clip_x, float clip_y,
                               float clip_w, float clip_h,
                               HokkaFramePlanStats *out_stats) {
    if (clip_w <= 0.0f || clip_h <= 0.0f) return;
    HokkaFramePlanStats st = {0, 0, 0, 0, 0, 0, 0, 0};
    paint_scene_region(p, vw, vh, scroll_x, scroll_y,
                       clip_x, clip_y, clip_x + clip_w, clip_y + clip_h,
                       1, out_stats ? &st : NULL, 0u, UINT32_MAX, 1);
    if (out_stats) *out_stats = st;
}

// Paints Scene IR items [first, end) through `p` with no canvas clear, no
// selection and no highlight (see scene_painter.h).
void hokka_paint_scene_range(const HokkaScenePainter *p, float vw, float vh,
                             uint32_t first, uint32_t end) {
    paint_scene_region(p, vw, vh, 0.0f, 0.0f, 0.0f, 0.0f, vw, vh, 0, NULL, first, end, 0);
}
