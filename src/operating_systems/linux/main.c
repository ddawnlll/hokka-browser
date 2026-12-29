// ============================================================================
// src/operating_systems/linux/main.c — Linux X11 + Cairo desktop shell, window drawn by Hokka UI
// ============================================================================
//
// WHY
//   Provides a lean native Linux desktop browser shell over X11 and Cairo
//   that renders Goose Scene IR via src/render/rasterization/cpu/scene_painter.c, executes JS via V8,
//   and embeds the full 9-panel HokkaDevTools UI without Electron or WebKit
//   [M:Y1] [M:Y2] [M:Y5].
//
// WHAT
//   - Scene IR -> Cairo rasterizer (rectangles, rounded borders, text, images).
//   - The window frame is Hokka UI (#148): src/browser/ui/ui_shell.c builds the
//     chrome document (titlebar, memory chip, sidebar, card, flyouts, page
//     menu, docked DevTools markup from host/devtools_html.c) and this file
//     paints it below and above the page, as windows/main.cpp does. Clicks
//     run its allowlisted data-hokka-command commands. The window manager keeps
//     its own caption buttons; the Cairo HokkaDevToolsPainter draws only the
//     detached (Pencere) DevTools window.
//   - NOT BUILT OR RUN on Linux since the Hokka UI frame landed: must be
//     tested on a real X11 machine (docs/DEBT.md).
//   - X11 window loop supporting Yan (docked), Pencere (separate X11 window),
//     and Tam ekran modes, F12 / Ctrl+Shift+I, wheel scroll, mouse & REPL input.
//   - Bottom command bar (#148 chrome `command` pill): click / Ctrl+L opens
//     the flyout, typing filters, Enter navigates or searches (the same
//     address/search + reload/home/devtools rows Windows builds).
//   - X11 XA_CLIPBOARD selection owner for copy; serving SelectionRequest
//     needs the event loop awake, so the loop polls the X fd with a timeout
//     whenever this process owns the clipboard (a blocking XNextEvent after
//     the last input event would never wake to answer a paste request).
//   - Headless --smoke-check and --capture-devtools <out.png> modes.
//
// WHERE
//   src/operating_systems/linux/main.c ──calls──▶ hokka_* (Goose core)
//                       ──calls──▶ host/net_broker.c, src/render/rasterization/cpu/scene_painter.c
//                       ──calls──▶ src/developer_tools/core.c, src/developer_tools/ui.c
//                       ──calls──▶ host/devtools_html.c, src/browser/ui/ui_shell.c
//                       ──calls──▶ host/hokka_js_abi.h (libhokka_v8.a; none with --no-js)
//
// INVARIANTS
//   - Strictly leaf C callbacks for ScenePainter, DevToolsPainter, and
//     HokkaNetObserverFn: never re-enter Goose [M:Y8].
//   - Single-threaded main event loop calls all Goose exports [M:EXPORT_CONTRACT].
//   - Window px are DIPs here (no display scaling); g_shell holds the frame
//     geometry every input path maps points with.
//
// MONOGRAPH   [M:Y1] [M:Y2] [M:Y5] [M:Y8] [M:I9] [M:M2] [M:M3] [M:0.5.2§10b]
// ============================================================================

#define _POSIX_C_SOURCE 200809L

#include <poll.h>
#include <X11/Xatom.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/cursorfont.h>
#include <X11/keysym.h>
#include <cairo/cairo-xlib.h>
#include <cairo/cairo.h>

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "developer_tools/core.h"
#include "developer_tools/host.h"
#include "browser/input/page_pointer.h"
#include "developer_tools/ui.h"
#include "developer_tools/html_view.h"
#include "browser/ui/ui_shell.h"
#include "browser/ui/page_menu.h"
#include "hokka_core.h"
#include "javascript/js_abi.h"
#include "engine/images/decoder.h"
#include "networking/broker.h"
#include "render/rasterization/cpu/scene_painter.h"
#include "base/localization/localization.h"
#include "base/localization/tables.h"
#include "base/localization/settings.h"
#include "operating_systems/posix/locale_detect.h"

// ----------------------------------------------------------------------------
// Helpers: time, RSS, colors, URL resolution
// ----------------------------------------------------------------------------

// Returns monotonic clock time in milliseconds.
static double lx_now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1e6;
}

// Reads resident set size (bytes) from /proc/self/statm on Linux.
static uint64_t lx_rss_bytes(void) {
    FILE *f = fopen("/proc/self/statm", "r");
    if (!f) return 0;
    unsigned long size_pages = 0, rss_pages = 0;
    if (fscanf(f, "%lu %lu", &size_pages, &rss_pages) != 2) rss_pages = 0;
    fclose(f);
    long ps = sysconf(_SC_PAGESIZE);
    return (ps > 0) ? (uint64_t)rss_pages * (uint64_t)ps : 0;
}

// Applies a 0xAARRGGBB color onto a Cairo context.
static void lx_cairo_set_argb(cairo_t *cr, uint32_t argb) {
    double a = ((argb >> 24) & 0xFFu) / 255.0;
    double r = ((argb >> 16) & 0xFFu) / 255.0;
    double g = ((argb >> 8) & 0xFFu) / 255.0;
    double b = (argb & 0xFFu) / 255.0;
    cairo_set_source_rgba(cr, r, g, b, a);
}

// Appends a rounded rectangle subpath with radius clamped to half box size.
static void lx_cairo_rounded_rect(cairo_t *cr, double x, double y, double w, double h, double r) {
    if (w <= 0.0 || h <= 0.0) return;
    double max_r = (w < h ? w : h) * 0.5;
    if (r > max_r) r = max_r;
    if (r <= 0.5) {
        cairo_rectangle(cr, x, y, w, h);
        return;
    }
    const double pi = 3.14159265358979323846;
    cairo_new_sub_path(cr);
    cairo_arc(cr, x + w - r, y + r, r, -pi * 0.5, 0.0);
    cairo_arc(cr, x + w - r, y + h - r, r, 0.0, pi * 0.5);
    cairo_arc(cr, x + r, y + h - r, r, pi * 0.5, pi);
    cairo_arc(cr, x + r, y + r, r, pi, pi * 1.5);
    cairo_close_path(cr);
}

// Maps CLI panel name to HokkaDevToolsPanel enum.
static HokkaDevToolsPanel lx_parse_panel(const char *name) {
    if (!name) return HOKKA_DT_PANEL_SAYFA;
    if (strcmp(name, "konsol") == 0) return HOKKA_DT_PANEL_KONSOL;
    if (strcmp(name, "kod") == 0) return HOKKA_DT_PANEL_KOD;
    if (strcmp(name, "ag") == 0 || strcmp(name, "a\xc4\x9f") == 0) return HOKKA_DT_PANEL_AG;
    if (strcmp(name, "zaman") == 0) return HOKKA_DT_PANEL_ZAMAN;
    if (strcmp(name, "bellek") == 0) return HOKKA_DT_PANEL_BELLEK;
    if (strcmp(name, "sahne") == 0) return HOKKA_DT_PANEL_SAHNE;
    if (strcmp(name, "denetim") == 0) return HOKKA_DT_PANEL_DENETIM;
    if (strcmp(name, "depo") == 0) return HOKKA_DT_PANEL_DEPO;
    return HOKKA_DT_PANEL_SAYFA;
}

// ----------------------------------------------------------------------------
// Cairo Scene IR painter callbacks (leaf C — never calls Goose [M:Y8])
// ----------------------------------------------------------------------------

typedef struct {
    cairo_t *cr;
} LxSceneCtx;

// Clears the page Cairo surface with the CSS canvas background color.
static void lx_scene_clear(void *ctx_ptr, uint32_t argb, float vw, float vh) {
    LxSceneCtx *c = (LxSceneCtx *)ctx_ptr;
    if (!c || !c->cr) return;
    cairo_save(c->cr);
    cairo_rectangle(c->cr, 0.0, 0.0, vw, vh);
    lx_cairo_set_argb(c->cr, argb);
    cairo_fill(c->cr);
    cairo_restore(c->cr);
}

// Pushes a clip rectangle onto the page Cairo context stack.
static void lx_scene_push_clip(void *ctx_ptr, float x, float y, float w, float h) {
    LxSceneCtx *c = (LxSceneCtx *)ctx_ptr;
    if (!c || !c->cr) return;
    cairo_save(c->cr);
    cairo_rectangle(c->cr, x, y, w > 0.0f ? w : 0.0f, h > 0.0f ? h : 0.0f);
    cairo_clip(c->cr);
}

// Pops the page Cairo clip state pushed by lx_scene_push_clip.
static void lx_scene_pop_clip(void *ctx_ptr) {
    LxSceneCtx *c = (LxSceneCtx *)ctx_ptr;
    if (!c || !c->cr) return;
    cairo_restore(c->cr);
}

// Draws a filled and/or bordered Scene IR rectangle via Cairo.
static void lx_scene_draw_rect(void *ctx_ptr, float x, float y, float w, float h,
                               float radius, uint32_t fill_argb,
                               float border_w, uint32_t border_argb) {
    LxSceneCtx *c = (LxSceneCtx *)ctx_ptr;
    if (!c || !c->cr || w <= 0.0f || h <= 0.0f) return;
    if (fill_argb != 0) {
        lx_cairo_rounded_rect(c->cr, x, y, w, h, radius);
        lx_cairo_set_argb(c->cr, fill_argb);
        cairo_fill(c->cr);
    }
    if (border_w > 0.0f && border_argb != 0) {
        lx_cairo_rounded_rect(c->cr, x, y, w, h, radius);
        lx_cairo_set_argb(c->cr, border_argb);
        cairo_set_line_width(c->cr, border_w);
        cairo_stroke(c->cr);
    }
}

// Draws a UTF-8 Scene IR text run via Cairo.
static void lx_scene_draw_text(void *ctx_ptr, float x, float y, float w, float h,
                               const uint8_t *utf8, int64_t len,
                               const uint8_t *font_family, int64_t ff_len,
                               float font_size, uint32_t font_weight,
                               uint8_t is_italic, uint8_t is_mono,
                               uint32_t color_argb, uint8_t text_deco) {
    (void)h;
    (void)font_family;
    (void)ff_len;
    LxSceneCtx *c = (LxSceneCtx *)ctx_ptr;
    if (!c || !c->cr || !utf8 || len <= 0) return;

    char stack_buf[512];
    char *txt = stack_buf;
    if ((size_t)len >= sizeof(stack_buf)) {
        txt = (char *)malloc((size_t)len + 1);
        if (!txt) return;
    }
    memcpy(txt, utf8, (size_t)len);
    txt[len] = '\0';

    float fsz = (font_size > 4.0f) ? font_size : 16.0f;
    cairo_font_slant_t slant = is_italic ? CAIRO_FONT_SLANT_ITALIC : CAIRO_FONT_SLANT_NORMAL;
    cairo_font_weight_t weight = (font_weight >= 600) ? CAIRO_FONT_WEIGHT_BOLD : CAIRO_FONT_WEIGHT_NORMAL;
    cairo_select_font_face(c->cr, is_mono ? "Monospace" : "Sans", slant, weight);
    cairo_set_font_size(c->cr, fsz);
    lx_cairo_set_argb(c->cr, color_argb);
    cairo_move_to(c->cr, x, y + fsz * 0.90);
    cairo_show_text(c->cr, txt);

    if (text_deco == 1 || text_deco == 2) {
        double ly = (text_deco == 1) ? (y + fsz * 0.95) : (y + fsz * 0.55);
        cairo_set_line_width(c->cr, 1.0);
        cairo_move_to(c->cr, x, ly);
        cairo_line_to(c->cr, x + w, ly);
        cairo_stroke(c->cr);
    }
    if (txt != stack_buf) free(txt);
}

// Draws a decoded RGBA8 image (or sprite cell) onto the page Cairo surface.
static void lx_scene_draw_image(void *ctx_ptr, uint32_t img_id, const uint8_t *rgba,
                                uint32_t iw, uint32_t ih,
                                float x, float y, float w, float h,
                                float src_x, float src_y, float src_w, float src_h) {
    (void)img_id;
    LxSceneCtx *c = (LxSceneCtx *)ctx_ptr;
    if (!c || !c->cr || !rgba || iw == 0 || ih == 0 || w <= 0.0f || h <= 0.0f) return;

    cairo_surface_t *img = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, (int)iw, (int)ih);
    if (cairo_surface_status(img) != CAIRO_STATUS_SUCCESS) {
        cairo_surface_destroy(img);
        return;
    }
    cairo_surface_flush(img);
    unsigned char *dst = cairo_image_surface_get_data(img);
    int stride = cairo_image_surface_get_stride(img);
    for (uint32_t row = 0; row < ih; row++) {
        uint32_t *drow = (uint32_t *)(dst + (size_t)row * (size_t)stride);
        const uint8_t *srow = rgba + (size_t)row * (size_t)iw * 4u;
        for (uint32_t col = 0; col < iw; col++) {
            uint8_t r = srow[col * 4u + 0u];
            uint8_t g = srow[col * 4u + 1u];
            uint8_t b = srow[col * 4u + 2u];
            uint8_t a = srow[col * 4u + 3u];
            if (a < 255u) {
                r = (uint8_t)((r * a + 127u) / 255u);
                g = (uint8_t)((g * a + 127u) / 255u);
                b = (uint8_t)((b * a + 127u) / 255u);
            }
            drow[col] = ((uint32_t)a << 24) | ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
        }
    }
    cairo_surface_mark_dirty(img);

    double sx = (src_w > 0.5f) ? src_x : 0.0;
    double sy = (src_h > 0.5f) ? src_y : 0.0;
    double sw = (src_w > 0.5f) ? src_w : (double)iw;
    double sh = (src_h > 0.5f) ? src_h : (double)ih;

    cairo_save(c->cr);
    cairo_rectangle(c->cr, x, y, w, h);
    cairo_clip(c->cr);
    cairo_translate(c->cr, x, y);
    cairo_scale(c->cr, (double)w / sw, (double)h / sh);
    cairo_set_source_surface(c->cr, img, -sx, -sy);
    cairo_paint(c->cr);
    cairo_restore(c->cr);
    cairo_surface_destroy(img);
}

// ----------------------------------------------------------------------------
// Cairo DevTools painter callbacks (leaf C — never calls Goose [M:Y8])
// ----------------------------------------------------------------------------

typedef struct {
    cairo_t         *cr;
    cairo_surface_t *measure_surf;
    cairo_t         *measure_cr;
} LxDtCairoCtx;

// Leaf DevTools painter callback: fills an axis-aligned rectangle.
static void lx_dt_fill_rect(void *ctx_ptr, float x, float y, float w, float h, uint32_t argb) {
    LxDtCairoCtx *c = (LxDtCairoCtx *)ctx_ptr;
    if (!c || !c->cr || w <= 0.0f || h <= 0.0f) return;
    cairo_rectangle(c->cr, x, y, w, h);
    lx_cairo_set_argb(c->cr, argb);
    cairo_fill(c->cr);
}

// Leaf DevTools painter callback: fills a rounded rectangle.
static void lx_dt_fill_rrect(void *ctx_ptr, float x, float y, float w, float h, float r, uint32_t argb) {
    LxDtCairoCtx *c = (LxDtCairoCtx *)ctx_ptr;
    if (!c || !c->cr || w <= 0.0f || h <= 0.0f) return;
    lx_cairo_rounded_rect(c->cr, x, y, w, h, r);
    lx_cairo_set_argb(c->cr, argb);
    cairo_fill(c->cr);
}

// Leaf DevTools painter callback: strokes a rounded rectangle border.
static void lx_dt_stroke_rrect(void *ctx_ptr, float x, float y, float w, float h,
                               float r, float stroke_w, uint32_t argb) {
    LxDtCairoCtx *c = (LxDtCairoCtx *)ctx_ptr;
    if (!c || !c->cr || w <= 0.0f || h <= 0.0f) return;
    lx_cairo_rounded_rect(c->cr, x, y, w, h, r);
    lx_cairo_set_argb(c->cr, argb);
    cairo_set_line_width(c->cr, stroke_w > 0.0f ? stroke_w : 1.0f);
    cairo_stroke(c->cr);
}

// Leaf DevTools painter callback: draws a line segment.
static void lx_dt_draw_line(void *ctx_ptr, float x1, float y1, float x2, float y2,
                            float stroke_w, uint32_t argb) {
    LxDtCairoCtx *c = (LxDtCairoCtx *)ctx_ptr;
    if (!c || !c->cr) return;
    lx_cairo_set_argb(c->cr, argb);
    cairo_set_line_width(c->cr, stroke_w > 0.0f ? stroke_w : 1.0f);
    cairo_move_to(c->cr, x1, y1);
    cairo_line_to(c->cr, x2, y2);
    cairo_stroke(c->cr);
}

// Leaf DevTools painter callback: draws clipped, vertically centered UTF-8 text.
static void lx_dt_draw_text(void *ctx_ptr, float x, float y, float w, float h,
                            const char *utf8, size_t len, float size, int weight,
                            int mono, uint32_t argb) {
    LxDtCairoCtx *c = (LxDtCairoCtx *)ctx_ptr;
    if (!c || !c->cr || !utf8 || len == 0 || w <= 1.0f || h <= 1.0f) return;

    char stack_buf[512];
    char *txt = stack_buf;
    if (len >= sizeof(stack_buf)) {
        txt = (char *)malloc(len + 1);
        if (!txt) return;
    }
    memcpy(txt, utf8, len);
    txt[len] = '\0';

    cairo_font_weight_t cw = (weight >= 600) ? CAIRO_FONT_WEIGHT_BOLD : CAIRO_FONT_WEIGHT_NORMAL;
    double fsz = (size > 4.0f) ? (double)size : 12.0;

    cairo_save(c->cr);
    cairo_rectangle(c->cr, x, y, w, h);
    cairo_clip(c->cr);
    cairo_select_font_face(c->cr, mono ? "Monospace" : "Sans", CAIRO_FONT_SLANT_NORMAL, cw);
    cairo_set_font_size(c->cr, fsz);

    cairo_font_extents_t ext;
    cairo_font_extents(c->cr, &ext);
    double baseline = y + (h - (ext.ascent + ext.descent)) * 0.5 + ext.ascent;
    lx_cairo_set_argb(c->cr, argb);
    cairo_move_to(c->cr, x, baseline);
    cairo_show_text(c->cr, txt);
    cairo_restore(c->cr);

    if (txt != stack_buf) free(txt);
}

// Leaf DevTools painter callback: measures UTF-8 text advance width via Cairo.
static float lx_dt_measure_text(void *ctx_ptr, const char *utf8, size_t len,
                                float size, int weight, int mono) {
    LxDtCairoCtx *c = (LxDtCairoCtx *)ctx_ptr;
    if (!utf8 || len == 0) return 0.0f;
    cairo_t *mcr = c ? (c->cr ? c->cr : c->measure_cr) : NULL;
    if (!mcr) return (float)len * size * (mono ? 0.60f : 0.54f);

    char stack_buf[512];
    char *txt = stack_buf;
    if (len >= sizeof(stack_buf)) {
        txt = (char *)malloc(len + 1);
        if (!txt) return (float)len * size * 0.56f;
    }
    memcpy(txt, utf8, len);
    txt[len] = '\0';

    cairo_font_weight_t cw = (weight >= 600) ? CAIRO_FONT_WEIGHT_BOLD : CAIRO_FONT_WEIGHT_NORMAL;
    cairo_select_font_face(mcr, mono ? "Monospace" : "Sans", CAIRO_FONT_SLANT_NORMAL, cw);
    cairo_set_font_size(mcr, size > 4.0f ? (double)size : 12.0);
    cairo_text_extents_t te;
    cairo_text_extents(mcr, txt, &te);
    if (txt != stack_buf) free(txt);
    return (float)te.x_advance;
}

// Leaf DevTools painter callback: pushes a clip rectangle onto Cairo.
static void lx_dt_push_clip(void *ctx_ptr, float x, float y, float w, float h) {
    LxDtCairoCtx *c = (LxDtCairoCtx *)ctx_ptr;
    if (!c || !c->cr) return;
    cairo_save(c->cr);
    cairo_rectangle(c->cr, x, y, w > 0.0f ? w : 0.0f, h > 0.0f ? h : 0.0f);
    cairo_clip(c->cr);
}

// Leaf DevTools painter callback: pops the Cairo clip state.
static void lx_dt_pop_clip(void *ctx_ptr) {
    LxDtCairoCtx *c = (LxDtCairoCtx *)ctx_ptr;
    if (!c || !c->cr) return;
    cairo_restore(c->cr);
}

// Leaf DevTools painter callback: draws crisp 16x16 vector panel icons.
static void lx_dt_draw_icon(void *ctx_ptr, HokkaDevToolsPanel icon_id,
                            float x, float y, float size, uint32_t argb) {
    LxDtCairoCtx *c = (LxDtCairoCtx *)ctx_ptr;
    if (!c || !c->cr || size <= 0.0f) return;
    cairo_t *cr = c->cr;
    double u = size / 16.0;
    const double pi = 3.14159265358979323846;

    cairo_save(cr);
    cairo_translate(cr, x, y);
    lx_cairo_set_argb(cr, argb);
    cairo_set_line_width(cr, 1.3 * u);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);

    switch (icon_id) {
    case HOKKA_DT_PANEL_SAYFA:
        cairo_rectangle(cr, 2.5 * u, 3.5 * u, 11.0 * u, 9.0 * u);
        cairo_move_to(cr, 2.5 * u, 6.0 * u);
        cairo_line_to(cr, 13.5 * u, 6.0 * u);
        break;
    case HOKKA_DT_PANEL_KONSOL:
        cairo_move_to(cr, 3.0 * u, 4.5 * u);
        cairo_line_to(cr, 6.0 * u, 7.5 * u);
        cairo_line_to(cr, 3.0 * u, 10.5 * u);
        cairo_move_to(cr, 8.0 * u, 11.5 * u);
        cairo_line_to(cr, 13.0 * u, 11.5 * u);
        break;
    case HOKKA_DT_PANEL_AG:
        cairo_arc(cr, 8.0 * u, 8.0 * u, 5.5 * u, 0.0, 2.0 * pi);
        cairo_move_to(cr, 2.5 * u, 8.0 * u);
        cairo_line_to(cr, 13.5 * u, 8.0 * u);
        cairo_move_to(cr, 8.0 * u, 2.5 * u);
        cairo_curve_to(cr, 5.6 * u, 4.5 * u, 5.6 * u, 11.5 * u, 8.0 * u, 13.5 * u);
        cairo_move_to(cr, 8.0 * u, 2.5 * u);
        cairo_curve_to(cr, 10.4 * u, 4.5 * u, 10.4 * u, 11.5 * u, 8.0 * u, 13.5 * u);
        break;
    case HOKKA_DT_PANEL_KOD:
        cairo_move_to(cr, 6.0 * u, 4.0 * u);
        cairo_line_to(cr, 2.5 * u, 8.0 * u);
        cairo_line_to(cr, 6.0 * u, 12.0 * u);
        cairo_move_to(cr, 10.0 * u, 4.0 * u);
        cairo_line_to(cr, 13.5 * u, 8.0 * u);
        cairo_line_to(cr, 10.0 * u, 12.0 * u);
        break;
    case HOKKA_DT_PANEL_ZAMAN:
        cairo_arc(cr, 8.0 * u, 8.0 * u, 5.5 * u, 0.0, 2.0 * pi);
        cairo_move_to(cr, 8.0 * u, 5.0 * u);
        cairo_line_to(cr, 8.0 * u, 8.0 * u);
        cairo_line_to(cr, 10.2 * u, 9.6 * u);
        break;
    case HOKKA_DT_PANEL_BELLEK:
        cairo_rectangle(cr, 3.5 * u, 5.0 * u, 9.0 * u, 6.0 * u);
        cairo_move_to(cr, 5.5 * u, 3.0 * u); cairo_line_to(cr, 5.5 * u, 5.0 * u);
        cairo_move_to(cr, 8.0 * u, 3.0 * u); cairo_line_to(cr, 8.0 * u, 5.0 * u);
        cairo_move_to(cr, 10.5 * u, 3.0 * u); cairo_line_to(cr, 10.5 * u, 5.0 * u);
        cairo_move_to(cr, 5.5 * u, 11.0 * u); cairo_line_to(cr, 5.5 * u, 13.0 * u);
        cairo_move_to(cr, 8.0 * u, 11.0 * u); cairo_line_to(cr, 8.0 * u, 13.0 * u);
        cairo_move_to(cr, 10.5 * u, 11.0 * u); cairo_line_to(cr, 10.5 * u, 13.0 * u);
        break;
    case HOKKA_DT_PANEL_SAHNE:
        cairo_move_to(cr, 2.5 * u, 5.2 * u);
        cairo_line_to(cr, 8.0 * u, 2.6 * u);
        cairo_line_to(cr, 13.5 * u, 5.2 * u);
        cairo_line_to(cr, 8.0 * u, 7.8 * u);
        cairo_close_path(cr);
        cairo_move_to(cr, 2.5 * u, 8.2 * u);
        cairo_line_to(cr, 8.0 * u, 10.8 * u);
        cairo_line_to(cr, 13.5 * u, 8.2 * u);
        cairo_move_to(cr, 2.5 * u, 11.2 * u);
        cairo_line_to(cr, 8.0 * u, 13.8 * u);
        cairo_line_to(cr, 13.5 * u, 11.2 * u);
        break;
    case HOKKA_DT_PANEL_DENETIM:
        cairo_move_to(cr, 8.0 * u, 2.5 * u);
        cairo_line_to(cr, 13.0 * u, 4.5 * u);
        cairo_line_to(cr, 13.0 * u, 7.9 * u);
        cairo_curve_to(cr, 13.0 * u, 10.9 * u, 10.8 * u, 12.9 * u, 8.0 * u, 13.9 * u);
        cairo_curve_to(cr, 5.2 * u, 12.9 * u, 3.0 * u, 10.9 * u, 3.0 * u, 7.9 * u);
        cairo_line_to(cr, 3.0 * u, 4.5 * u);
        cairo_close_path(cr);
        cairo_move_to(cr, 5.8 * u, 8.0 * u);
        cairo_line_to(cr, 7.4 * u, 9.6 * u);
        cairo_line_to(cr, 10.4 * u, 6.4 * u);
        break;
    default: // HOKKA_DT_PANEL_DEPO
        cairo_move_to(cr, 3.0 * u, 4.6 * u);
        cairo_curve_to(cr, 3.0 * u, 3.6 * u, 5.2 * u, 2.8 * u, 8.0 * u, 2.8 * u);
        cairo_curve_to(cr, 10.8 * u, 2.8 * u, 13.0 * u, 3.6 * u, 13.0 * u, 4.6 * u);
        cairo_curve_to(cr, 13.0 * u, 5.6 * u, 10.8 * u, 6.4 * u, 8.0 * u, 6.4 * u);
        cairo_curve_to(cr, 5.2 * u, 6.4 * u, 3.0 * u, 5.6 * u, 3.0 * u, 4.6 * u);
        cairo_move_to(cr, 3.0 * u, 4.6 * u);
        cairo_line_to(cr, 3.0 * u, 11.4 * u);
        cairo_curve_to(cr, 3.0 * u, 12.4 * u, 5.2 * u, 13.2 * u, 8.0 * u, 13.2 * u);
        cairo_curve_to(cr, 10.8 * u, 13.2 * u, 13.0 * u, 12.4 * u, 13.0 * u, 11.4 * u);
        cairo_line_to(cr, 13.0 * u, 4.6 * u);
        cairo_move_to(cr, 3.0 * u, 8.0 * u);
        cairo_curve_to(cr, 3.0 * u, 9.0 * u, 5.2 * u, 9.8 * u, 8.0 * u, 9.8 * u);
        cairo_curve_to(cr, 10.8 * u, 9.8 * u, 13.0 * u, 9.0 * u, 13.0 * u, 8.0 * u);
        break;
    }
    cairo_stroke(cr);
    cairo_restore(cr);
}

// ----------------------------------------------------------------------------
// Application state & V8 / NetBroker glue
// ----------------------------------------------------------------------------

typedef struct {
    Display        *dpy;
    int             screen;
    Window          main_win;
    Window          dt_win;
    Atom            atom_wm_delete;
    Atom            atom_clipboard;
    Atom            atom_primary;
    Atom            atom_targets;
    Atom            atom_utf8;
    int             win_w;
    int             win_h;
    int             dt_win_w;
    int             dt_win_h;
    float           scroll_y;
    int             js_enabled;
    int             devtools_open;
    int             dt_dragging;     // button 1 went down in the DevTools code
    int             dt_clicks;       // quick presses at one spot (word / line select)
    Time            dt_click_time;
    int             dt_click_x, dt_click_y;
    int             running;
    HokkaPagePointer page_pt;        // page hover, cursor and text selection
    Cursor          cursors[3];      // indexed by HOKKA_CURSOR_*
    Cursor          dt_cursors[4];   // indexed by HOKKA_DT_CURSOR_*
    Cursor          pick_cursor;
    char            current_url[4096];
    char           *clipboard_utf8;
    HokkaDevTools  *dt;
    HokkaDevToolsUI dt_ui;
    LxDtCairoCtx    dt_ctx;
    HokkaPageMenuItem menu[HOKKA_PAGE_MENU_MAX];  // page right-click menu
    int             menu_count;      // 0 = closed
    float           menu_x, menu_y;  // window corner
    float           menu_doc_x, menu_doc_y;
    char            menu_link[4096];
    char            menu_image[4096];
    int             overlay;         // HOKKA_SHELL_OVERLAY_*: open flyout or page menu
    char            command_text[768];  // typed into the open command bar
    int             command_selected;   // the flyout row Enter runs
    int             clipboard_owned;    // we own XA_CLIPBOARD: stay responsive to SelectionRequest
    int             theme_choice;    // -1 system, 0 light, 1 dark (settings pills)
    int             sidebar_visible;
} LxApp;

// Repaints the main (and open detached DevTools) window; defined below.
static void lx_redraw_all(LxApp *app);

// Bridges V8 fetch() / ES modules to host/net_broker.c [M:M2] [M:M3].
static void lx_v8_fetch(const char *method, const char *url,
                        const char *req_headers, const uint8_t *body, size_t body_len,
                        int32_t redirect_mode, HokkaJsFetchResp *out) {
    memset(out, 0, sizeof(*out));
    HokkaFetchRequest req;
    memset(&req, 0, sizeof(req));
    req.url = url;
    req.method = (method && method[0]) ? method : "GET";
    req.req_headers = req_headers;
    req.body = body;
    req.body_len = body_len;
    req.policy = HOKKA_NET_PUBLIC;
    req.redirect = (redirect_mode == 1) ? HOKKA_REDIR_MANUAL
                 : (redirect_mode == 2) ? HOKKA_REDIR_ERROR
                 : HOKKA_REDIR_FOLLOW;
    HokkaFetchResult r = hokka_net_fetch_ex(&req);
    out->ok = r.ok ? 1 : 0;
    out->status_code = (int32_t)r.status_code;
    out->body = r.data;
    out->body_len = r.len;
    out->final_url = r.final_url;
    out->content_type = r.content_type;
    out->resp_headers = r.resp_headers;
    memcpy(out->error, r.error, sizeof(out->error));
}

// Releases buffers allocated by lx_v8_fetch().
static void lx_v8_fetch_free(HokkaJsFetchResp *resp) {
    if (!resp) return;
    free(resp->body);
    free(resp->final_url);
    free(resp->content_type);
    free(resp->resp_headers);
    memset(resp, 0, sizeof(*resp));
}

// Resolves `rel` against `base` using Goose core URL resolution.
static int lx_resolve_url(const char *base, const char *rel, char *out, size_t cap) {
    if (!rel || !rel[0] || !out || cap == 0) return 0;
    if (strncmp(rel, "http://", 7) == 0 || strncmp(rel, "https://", 8) == 0 ||
        strncmp(rel, "file://", 7) == 0) {
        snprintf(out, cap, "%s", rel);
        return 1;
    }
    sl_u8 b_sl = { (uint8_t *)(base ? base : ""), (int64_t)(base ? strlen(base) : 0) };
    sl_u8 r_sl = { (uint8_t *)rel, (int64_t)strlen(rel) };
    int64_t rlen = 0;
    const uint8_t *res = hokka_url_resolve(b_sl, r_sl, &rlen);
    if (!res || rlen <= 0 || (size_t)rlen >= cap) return 0;
    memcpy(out, res, (size_t)rlen);
    out[rlen] = '\0';
    return 1;
}

// Synchronizes V8 console/heap/storage snapshots and Goose core state into HokkaDevTools.
static void lx_sync_devtools(LxApp *app) {
    if (!app || !app->dt) return;
#ifdef HOKKA_JS_HAS_DEVTOOLS
    char *v8buf = (char *)malloc(65536);
    if (v8buf) {
        size_t cn = hokka_js_console_json(v8buf, 65536);
        if (cn > 0) hokka_devtools_ingest_v8_console_json(app->dt, v8buf, cn);
        HokkaJsHeapStats hs;
        if (hokka_js_heap_stats(&hs) == 0) {
            hokka_devtools_ingest_v8_heap_stats(app->dt,
                hs.total_heap_bytes, hs.used_heap_bytes, hs.heap_limit_bytes,
                hs.external_memory_bytes, hs.malloced_bytes, hs.peak_malloced_bytes);
        }
        size_t sn = hokka_js_storage_json(v8buf, 65536);
        if (sn > 0) hokka_devtools_ingest_v8_storage_json(app->dt, v8buf, sn);
        free(v8buf);
    }
#endif
    hokka_devtools_refresh_from_core(app->dt, app->current_url, 1, lx_rss_bytes());
}

// The window frame as Hokka UI draws it (#148); ~70 KB, kept off the stack.
static HokkaShellView g_shell;

// Places the frame for the window size, sidebar, overlay and DevTools mode in
// g_shell: geometry only, lx_fill_shell adds the content.
static void lx_layout_shell(const LxApp *app) {
    memset(&g_shell, 0, sizeof(g_shell));
    g_shell.width = (float)(app->win_w > 1 ? app->win_w : 1);
    g_shell.height = (float)(app->win_h > 1 ? app->win_h : 1);
    g_shell.sidebar_visible = app->sidebar_visible ? 1 : 0;
    g_shell.overlay = (uint8_t)app->overlay;
    int devtools = HOKKA_SHELL_DEVTOOLS_CLOSED;
    if (app->devtools_open && app->dt_ui.window_mode == HOKKA_DT_WIN_SIDE) devtools = HOKKA_SHELL_DEVTOOLS_SIDE;
    if (app->devtools_open && app->dt_ui.window_mode == HOKKA_DT_WIN_MAX) devtools = HOKKA_SHELL_DEVTOOLS_MAX;
    // The shared UI owns the side width (it follows the user's drag of the edge).
    float available = g_shell.width - (app->sidebar_visible ? 272.0f : 0.0f);
    float side_width = hokka_devtools_ui_side_width((HokkaDevToolsUI *)&app->dt_ui, available);
    hokka_ui_shell_place(&g_shell, devtools, side_width);
}

// Returns the page viewport width: the card interior of the frame.
static float lx_page_viewport_w(const LxApp *app) {
    lx_layout_shell(app);
    return g_shell.page_w;
}

// Returns the page viewport height: the card interior of the frame.
static float lx_page_viewport_h(const LxApp *app) {
    lx_layout_shell(app);
    return g_shell.page_h;
}

// True when window point (x, y) is inside the page card.
static int lx_on_page(float x, float y) {
    return x >= g_shell.page_x && x < g_shell.page_x + g_shell.page_w &&
           y >= g_shell.page_y && y < g_shell.page_y + g_shell.page_h;
}

// True when window point (x, y) is on the closed bottom command pill's own
// geometry (#255). The pill floats over the page card, so page dispatch must
// win everywhere else: only the pill rect itself routes to chrome.
// Rect mirrors src/browser/ui/ui_shell.c command_bar_rect (CMD_BAR_* constants).
static int lx_on_command_pill(float x, float y) {
    float page_x = g_shell.sidebar_visible ? 272.0f : 0.0f;
    float page_r = g_shell.page_x + g_shell.page_w;
    float page_w = page_r - page_x;
    float max_avail = page_w - 24.0f;
    if (max_avail < 80.0f) max_avail = page_w > 0.0f ? page_w : 80.0f;
    float bar_w = page_w - 40.0f;
    if (bar_w > 580.0f) bar_w = 580.0f;
    if (bar_w < 240.0f) bar_w = 240.0f;
    if (bar_w > max_avail) bar_w = max_avail;
    float bx = page_x + (page_w - bar_w) * 0.5f;
    if (bx < page_x + 12.0f) bx = page_x + 12.0f;
    if (bx + bar_w > page_r - 12.0f) bx = page_r - 12.0f - bar_w;
    if (bx < page_x) bx = page_x;
    float by = g_shell.height - 20.0f - 40.0f;
    return x >= bx && x < bx + bar_w && y >= by && y < by + 40.0f;
}

// True when window point (x, y) is on the docked DevTools pane.
static int lx_on_devtools(const LxApp *app, float x, float y) {
    return app->devtools_open && app->dt_ui.window_mode != HOKKA_DT_WIN_WINDOW && g_shell.devtools_w > 0.0f &&
           x >= g_shell.devtools_x && y >= g_shell.devtools_y;
}

// True when a flyout or the page menu is open (the InfoBar is not one).
static int lx_flyout_open(const LxApp *app) {
    return app->overlay != HOKKA_SHELL_OVERLAY_NONE && app->overlay != HOKKA_SHELL_OVERLAY_PRESSURE;
}

// Closes the open flyout or page menu and forgets its transient state.
static void lx_close_overlay(LxApp *app) {
    app->overlay = HOKKA_SHELL_OVERLAY_NONE;
    app->menu_count = 0;
    app->command_text[0] = '\0';
    app->command_selected = 0;
}

// Opens the bottom command bar with an empty query (click / Ctrl+L).
static void lx_open_command_bar(LxApp *app) {
    app->menu_count = 0;
    app->overlay = HOKKA_SHELL_OVERLAY_COMMAND;
    app->command_text[0] = '\0';
    app->command_selected = 0;
    lx_redraw_all(app);
}

// Opens flyout `overlay`, or closes it when it is the open one.
static void lx_toggle_overlay(LxApp *app, int overlay) {
    int was_open = app->overlay == overlay;
    lx_close_overlay(app);
    if (!was_open) app->overlay = overlay;
}

// Splits `url` into its host and the rest (path, query) for the tab row.
static void lx_split_url(const char *url, char *host, size_t host_cap, char *path, size_t path_cap) {
    const char *rest = strstr(url, "://");
    rest = rest ? rest + 3 : url;
    size_t host_length = strcspn(rest, "/?#");
    snprintf(host, host_cap, "%.*s", (int)host_length, rest);
    snprintf(path, path_cap, "%s", rest + host_length);
}

// Fills g_shell with everything the frame shows: theme, the one tab, memory,
// the page menu and the docked DevTools markup. The page document must be
// the selected one (the tab title is read from it).
static void lx_fill_shell(LxApp *app) {
    lx_layout_shell(app);
    // 1. Flags and theme. SKIP: no system dark-mode lookup on X11 yet, so
    //    "system" is light — DEBT.md.
    g_shell.js_enabled = app->js_enabled ? 1 : 0;
    g_shell.theme_choice = (int8_t)app->theme_choice;
    g_shell.dark = app->dt_ui.dark ? 1 : 0;
    hokka_ui_shell_theme(g_shell.dark, &g_shell.colors);

    // 2. The one tab, cut at a whole UTF-8 character, and the memory chip.
    uint64_t resident_bytes = lx_rss_bytes();
    HokkaShellTab *tab = &g_shell.tabs[0];
    int64_t title_length = 0;
    const uint8_t *title = hokka_doc_title(&title_length);
    size_t copied = (title && title_length > 0) ? (size_t)title_length : 0;
    if (copied > sizeof(tab->title) - 1) {
        copied = sizeof(tab->title) - 1;
        while (copied > 0 && (title[copied] & 0xC0) == 0x80) copied--;
    }
    if (copied) memcpy(tab->title, title, copied);
    tab->title[copied] = '\0';
    lx_split_url(app->current_url, tab->host, sizeof(tab->host), tab->path, sizeof(tab->path));
    tab->mb = (uint32_t)(resident_bytes >> 20);
    tab->state = HOKKA_SHELL_TAB_AWAKE;
    g_shell.tab_count = 1;
    g_shell.active_tab = 0;
    g_shell.used_bytes = resident_bytes;

    // 3. The page menu, anchored where the right click was.
    if (app->menu_count > 0) {
        g_shell.menu_x = app->menu_x;
        g_shell.menu_y = app->menu_y;
        g_shell.menu_selected = -1;
        g_shell.menu_count = app->menu_count < HOKKA_SHELL_MAX_MENU ? app->menu_count : HOKKA_SHELL_MAX_MENU;
        for (int i = 0; i < g_shell.menu_count; i++) {
            const HokkaPageMenuItem *item = &app->menu[i];
            HokkaShellMenuItem *entry = &g_shell.menu[i];
            entry->cmd = item->cmd == HOKKA_PM_SEPARATOR ? -1 : item->cmd;
            entry->enabled = item->enabled ? 1 : 0;
            snprintf(entry->label, sizeof(entry->label), "%s", item->label);
            snprintf(entry->kbd, sizeof(entry->kbd), "%s", item->shortcut);
        }
    }

    // 4. The command bar flyout rows while it is open (address/search from
    //    the typed query, then the same static commands Windows offers).
    if (app->overlay == HOKKA_SHELL_OVERLAY_COMMAND) {
        int row = 0;
        const char *query = app->command_text;
        if (query[0]) {
            HokkaShellRow *navigate_row = &g_shell.rows[row++];
            snprintf(navigate_row->title, sizeof(navigate_row->title), "%s", query);
            snprintf(navigate_row->sub, sizeof(navigate_row->sub), "%s",
                     hokka_l10n_text(HOKKA_L10N_ID_CHROME_ADDRESS_AND_COMMANDS));
            navigate_row->icon = HOKKA_SHELL_ICON_LINK;
            char search_title[544];
            snprintf(search_title, sizeof(search_title), "\"%s\"", query);
            HokkaShellRow *search_row = &g_shell.rows[row++];
            snprintf(search_row->title, sizeof(search_row->title), "%s", search_title);
            snprintf(search_row->sub, sizeof(search_row->sub), "DuckDuckGo");
            search_row->icon = HOKKA_SHELL_ICON_SEARCH;
        } else {
            HokkaShellRow *header_row = &g_shell.rows[row++];
            header_row->header = 1;
            snprintf(header_row->title, sizeof(header_row->title), "%s",
                     hokka_l10n_text(HOKKA_L10N_ID_CHROME_SUGGESTIONS));
        }
        struct { int id; uint8_t icon; const char *kbd; } command_rows[] = {
            { HOKKA_L10N_ID_CHROME_RELOAD, HOKKA_SHELL_ICON_NONE, "Ctrl+R" },
            { HOKKA_L10N_ID_CHROME_HOME, HOKKA_SHELL_ICON_NONE, "" },
            { HOKKA_L10N_ID_CHROME_DEVELOPER_TOOLS, HOKKA_SHELL_ICON_CODE, "F12" },
            { HOKKA_L10N_ID_MENU_COPY_PAGE_ADDRESS, HOKKA_SHELL_ICON_COPY, "" },
        };
        for (size_t i = 0; i < sizeof(command_rows) / sizeof(command_rows[0]); i++) {
            HokkaShellRow *command_row = &g_shell.rows[row++];
            snprintf(command_row->title, sizeof(command_row->title), "%s",
                     hokka_l10n_text(command_rows[i].id));
            command_row->icon = command_rows[i].icon;
            snprintf(command_row->kbd, sizeof(command_row->kbd), "%s", command_rows[i].kbd);
        }
        g_shell.row_count = row;
        int selected = app->command_selected;
        if (selected < 0 || selected >= row) selected = 0;
        g_shell.row_selected = selected;
        snprintf(g_shell.command_text, sizeof(g_shell.command_text), "%s", app->command_text);
    }

    // 5. The docked DevTools pane as Hokka UI markup (#201).
    if (g_shell.devtools_w > 0.0f) {
        g_shell.devtools_html = hokka_devtools_html(&app->dt_ui, app->dt, g_shell.devtools_w, g_shell.devtools_h,
                                                    g_shell.dark, &g_shell.devtools_len);
    }
}

// Loads a file path or URL via net_broker, Goose HTML/CSS/image, and optional V8.
static int lx_load_target(LxApp *app, const char *target, float viewport_w) {
    char url_buf[4096];
    const char *fetch_url = target;
    if (strncmp(target, "http://", 7) != 0 &&
        strncmp(target, "https://", 8) != 0 &&
        strncmp(target, "file://", 7) != 0) {
        char *abs = realpath(target, NULL);
        if (abs) {
            snprintf(url_buf, sizeof(url_buf), "file://%.4000s", abs);
            free(abs);
        } else {
            snprintf(url_buf, sizeof(url_buf), "file://%.4000s", target);
        }
        fetch_url = url_buf;
    }

    double t0 = lx_now_ms();
    HokkaFetchResult doc = hokka_net_fetch(fetch_url, HOKKA_NET_PUBLIC, NULL);
    if (!doc.ok) {
        fprintf(stderr, "error: fetch failed for %s: %s\n", target, doc.error);
        hokka_net_free(&doc);
        return 1;
    }

    if (doc.final_url && strncmp(doc.final_url, "http", 4) == 0) {
        snprintf(app->current_url, sizeof(app->current_url), "%s", doc.final_url);
    } else if (doc.final_url && doc.final_url[0] == '/') {
        snprintf(app->current_url, sizeof(app->current_url), "file://%s", doc.final_url);
    } else {
        snprintf(app->current_url, sizeof(app->current_url), "%s", fetch_url);
    }

    hokka_js_bump_doc_epoch();
    hokka_devtools_reset_document(app->dt, app->current_url, 1);
    hokka_image_clear_all();
    if (doc.content_type && doc.content_type[0]) {
        sl_u8 ct = { (uint8_t *)doc.content_type, (int64_t)strlen(doc.content_type) };
        hokka_set_doc_charset(ct);
    }
    sl_u8 src = { doc.data, (int64_t)doc.len };
    hokka_load_html(src, viewport_w);
    hokka_devtools_set_document_source(app->dt, NULL, app->current_url,
                                       (const char *)doc.data, (size_t)doc.len);
    hokka_net_free(&doc);
    app->scroll_y = 0.0f;

    // Fetch external stylesheets.
    uint32_t css_n = hokka_ext_css_count();
    for (uint32_t i = 0; i < css_n; i++) {
        int64_t hlen = 0;
        const uint8_t *href = hokka_ext_css_href(i, &hlen);
        if (!href || hlen <= 0) continue;
        char rel[2048], cu[4096];
        size_t copy_n = (size_t)hlen < sizeof(rel) - 1 ? (size_t)hlen : sizeof(rel) - 1;
        memcpy(rel, href, copy_n);
        rel[copy_n] = '\0';
        if (!lx_resolve_url(app->current_url, rel, cu, sizeof(cu))) continue;
        HokkaFetchResult css = hokka_net_fetch(cu, HOKKA_NET_PUBLIC, NULL);
        if (css.ok && css.len > 0) {
            sl_u8 csl = { css.data, (int64_t)css.len };
            hokka_append_css(csl, viewport_w);
            if (app->devtools_open)
                hokka_devtools_host_note_resource(app->dt, app->current_url, 1, cu, css.data, css.len,
                                                  lx_resolve_url);
        }
        hokka_net_free(&css);
    }

    // Fetch and decode <img> assets.
    uint32_t img_n = hokka_image_count();
    int any_img = 0;
    for (uint32_t i = 0; i < img_n; i++) {
        int64_t ilen = 0;
        const uint8_t *isrc = hokka_image_src(i, &ilen);
        if (!isrc || ilen <= 0) { hokka_image_set_meta(i, 0, 0, 0, 1); continue; }
        char rel[2048], iu[4096];
        size_t copy_n = (size_t)ilen < sizeof(rel) - 1 ? (size_t)ilen : sizeof(rel) - 1;
        memcpy(rel, isrc, copy_n);
        rel[copy_n] = '\0';
        if (!lx_resolve_url(app->current_url, rel, iu, sizeof(iu))) {
            hokka_image_set_meta(i, 0, 0, 0, 1);
            continue;
        }
        HokkaFetchResult im = hokka_net_fetch(iu, HOKKA_NET_PUBLIC, NULL);
        if (im.ok && im.len > 0) {
            uint32_t nw = 0, nh = 0;
            uint32_t iid = hokka_image_decode_bytes(im.data, im.len, &nw, &nh);
            if (iid > 0) { hokka_image_set_meta(i, iid, nw, nh, 0); any_img = 1; }
            else { hokka_image_set_meta(i, 0, 0, 0, 1); }
        } else {
            hokka_image_set_meta(i, 0, 0, 0, 1);
        }
        hokka_net_free(&im);
    }
    if (any_img) hokka_layout(viewport_w);

    // Fetch and run scripts if enabled.
    if (app->js_enabled) {
        uint32_t sc_n = hokka_script_count();
        for (uint32_t i = 0; i < sc_n; i++) {
            int64_t slen = 0;
            const uint8_t *ssrc = hokka_script_src(i, &slen);
            if (!ssrc || slen <= 0) continue;
            char rel[2048], ju[4096];
            size_t copy_n = (size_t)slen < sizeof(rel) - 1 ? (size_t)slen : sizeof(rel) - 1;
            memcpy(rel, ssrc, copy_n);
            rel[copy_n] = '\0';
            if (!lx_resolve_url(app->current_url, rel, ju, sizeof(ju))) continue;
            HokkaFetchResult js = hokka_net_fetch(ju, HOKKA_NET_PUBLIC, NULL);
            if (js.ok && js.len > 0) {
                sl_u8 jsl = { js.data, (int64_t)js.len };
                hokka_script_set_code(i, jsl);
                if (app->devtools_open)
                    hokka_devtools_host_note_resource(app->dt, app->current_url, 0, ju, js.data, js.len,
                                                      lx_resolve_url);
            }
            hokka_net_free(&js);
        }
        if (sc_n > 0) {
            hokka_js_set_fetch_callback(lx_v8_fetch, lx_v8_fetch_free);
            hokka_js_set_document_url(app->current_url, strlen(app->current_url));
            char jerr[256] = {0};
            if (hokka_js_run_document_scripts(viewport_w, 500, jerr, sizeof(jerr)) != 0 && jerr[0]) {
                hokka_devtools_add_log(app->dt, HOKKA_DT_LOG_ERROR, jerr, app->current_url, 0, NULL);
            }
        }
    }

    StageTimings_g st = hokka_stage_timings();
    HokkaDtFrameSample fs;
    memset(&fs, 0, sizeof(fs));
    fs.frame_id = app->dt->total_frames_recorded + 1;
    fs.layout_ms = (float)(st.layout_us_g / 1000.0);
    fs.scene_ms = (float)(st.css_compute_us_g / 1000.0);
    hokka_paint_visible_scene_ex(NULL, viewport_w, lx_page_viewport_h(app), app->scroll_y, &fs.plan_stats);
    fs.total_ms = (float)(lx_now_ms() - t0);
    hokka_devtools_record_frame(app->dt, &fs);

    lx_sync_devtools(app);
    return 0;
}

// ----------------------------------------------------------------------------
// Rendering helpers (Cairo image buffer -> X11 window or PNG)
// ----------------------------------------------------------------------------

// Renders page Scene IR + DevTools onto a Cairo surface of size [W x H].
// The DevTools painter over `app->dt_ctx`; also draws the page menu.
static HokkaDevToolsPainter lx_painter(LxApp *app) {
    HokkaDevToolsPainter dp = {
        .ctx = &app->dt_ctx,
        .fill_rect = lx_dt_fill_rect,
        .fill_rounded_rect = lx_dt_fill_rrect,
        .stroke_rounded_rect = lx_dt_stroke_rrect,
        .draw_line = lx_dt_draw_line,
        .draw_text = lx_dt_draw_text,
        .measure_text = lx_dt_measure_text,
        .push_clip = lx_dt_push_clip,
        .pop_clip = lx_dt_pop_clip,
        .draw_icon = lx_dt_draw_icon,
    };
    return dp;
}

// Draws DevTools at the origin of `cr`, `width` x `height` px, with the Cairo
// DevTools painter: the detached (Pencere) window only. The docked pane is
// markup in the shell document, which a second chrome document would replace.
static void lx_paint_devtools(LxApp *app, cairo_t *cr, float width, float height) {
    app->dt_ctx.cr = cr;
    HokkaDevToolsPainter painter = lx_painter(app);
    hokka_devtools_ui_render(&app->dt_ui, app->dt, &painter, width, height, app->dt_ui.dark);
    app->dt_ctx.cr = NULL;
}

// Renders a `W` x `H` px window into `surf`: the detached DevTools window when
// `render_dt_only`, else the main window as Hokka UI does it (#148) — chrome
// below the page, the page in its card, then the floating layer (docked
// DevTools, flyouts, page menu) above it.
static void lx_render_into_surface(LxApp *app, cairo_surface_t *surf, int W, int H, int render_dt_only) {
    cairo_t *cr = cairo_create(surf);
    if (render_dt_only) {
        if (app->devtools_open) lx_paint_devtools(app, cr, (float)W, (float)H);
        cairo_destroy(cr);
        return;
    }
    LxSceneCtx scene_context = { cr };
    HokkaScenePainter scene_painter = {
        .ctx = &scene_context,
        .clear_canvas = lx_scene_clear,
        .push_clip = lx_scene_push_clip,
        .pop_clip = lx_scene_pop_clip,
        .draw_rect = lx_scene_draw_rect,
        .draw_text = lx_scene_draw_text,
        .draw_image = lx_scene_draw_image,
    };

    // 1. The frame below the page: titlebar, sidebar, card.
    lx_fill_shell(app);
    hokka_ui_shell_show(&g_shell);
    uint32_t over_first = hokka_ui_shell_over_first();
    uint32_t previous_document = hokka_doc_select(1);
    uint32_t mica = hokka_canvas_bg_color();
    lx_scene_clear(&scene_context, (mica >> 24) ? mica : 0xFFFFFFFFu, (float)W, (float)H);
    hokka_paint_scene_range(&scene_painter, (float)W, (float)H, 0u, over_first);
    hokka_doc_select(previous_document);

    // 2. The page in its card, timed for the DevTools frame chart.
    double t0 = lx_now_ms();
    cairo_save(cr);
    cairo_translate(cr, g_shell.page_x, g_shell.page_y);
    cairo_rectangle(cr, 0.0, 0.0, g_shell.page_w, g_shell.page_h);
    cairo_clip(cr);
    HokkaFramePlanStats stats = {0};
    hokka_paint_visible_scene_ex(&scene_painter, g_shell.page_w, g_shell.page_h, app->scroll_y, &stats);
    cairo_restore(cr);
    double elapsed = lx_now_ms() - t0;
    StageTimings_g st = hokka_stage_timings();
    HokkaDtFrameSample fs;
    memset(&fs, 0, sizeof(fs));
    fs.frame_id = app->dt->total_frames_recorded + 1;
    fs.total_ms = (float)elapsed;
    fs.layout_ms = (float)(st.layout_us_g / 1000.0);
    fs.scene_ms = (float)(st.css_compute_us_g / 1000.0);
    fs.raster_ms = (float)elapsed;
    fs.plan_stats = stats;
    hokka_devtools_record_frame(app->dt, &fs);

    // 3. The floating layer above the page.
    previous_document = hokka_doc_select(1);
    hokka_paint_scene_range(&scene_painter, (float)W, (float)H, over_first, UINT32_MAX);
    hokka_doc_select(previous_document);
    cairo_destroy(cr);
}

// Blits a Cairo surface onto an X11 Window using cairo-xlib.
static void lx_redraw_window(LxApp *app, Window win, int W, int H, int dt_only) {
    if (!app->dpy || !win || W <= 0 || H <= 0) return;
    cairo_surface_t *back = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, W, H);
    if (cairo_surface_status(back) != CAIRO_STATUS_SUCCESS) {
        cairo_surface_destroy(back);
        return;
    }
    lx_render_into_surface(app, back, W, H, dt_only);

    Visual *vis = DefaultVisual(app->dpy, app->screen);
    cairo_surface_t *xs = cairo_xlib_surface_create(app->dpy, win, vis, W, H);
    cairo_t *xcr = cairo_create(xs);
    cairo_set_source_surface(xcr, back, 0.0, 0.0);
    cairo_paint(xcr);
    cairo_destroy(xcr);
    cairo_surface_destroy(xs);
    cairo_surface_destroy(back);
    XFlush(app->dpy);
}

// Redraws the main window and, if open in Pencere mode, the detached DevTools window.
static void lx_redraw_all(LxApp *app) {
    lx_redraw_window(app, app->main_win, app->win_w, app->win_h, 0);
    if (app->devtools_open && app->dt_ui.window_mode == HOKKA_DT_WIN_WINDOW && app->dt_win) {
        lx_redraw_window(app, app->dt_win, app->dt_win_w, app->dt_win_h, 1);
    }
}

// ----------------------------------------------------------------------------
// X11 detached DevTools window & clipboard helpers
// ----------------------------------------------------------------------------

// Creates/maps or unmaps the detached X11 DevTools window for Pencere mode.
static void lx_sync_detached_window(LxApp *app) {
    if (!app->dpy) return;
    int want = (app->devtools_open && app->dt_ui.window_mode == HOKKA_DT_WIN_WINDOW);
    if (want) {
        if (!app->dt_win) {
            app->dt_win_w = 1120;
            app->dt_win_h = 700;
            app->dt_win = XCreateSimpleWindow(
                app->dpy, RootWindow(app->dpy, app->screen),
                120, 120, (unsigned int)app->dt_win_w, (unsigned int)app->dt_win_h, 1,
                BlackPixel(app->dpy, app->screen), WhitePixel(app->dpy, app->screen));
            XStoreName(app->dpy, app->dt_win, hokka_l10n_text(HOKKA_L10N_ID_CHROME_DEVELOPER_TOOLS));
            XSelectInput(app->dpy, app->dt_win,
                         ExposureMask | StructureNotifyMask | KeyPressMask |
                         ButtonPressMask | PointerMotionMask);
            XSetWMProtocols(app->dpy, app->dt_win, &app->atom_wm_delete, 1);
        }
        XMapRaised(app->dpy, app->dt_win);
    } else if (app->dt_win) {
        XUnmapWindow(app->dpy, app->dt_win);
    }
    XFlush(app->dpy);
}

// Copies UTF-8 text as the XA_CLIPBOARD owner. This process must then keep
// answering SelectionRequest events (see the poll wake-up in main loop):
// a blocking XNextEvent after the last input event never wakes for a paste.
// The xclip fork is deliberately not used: it steals ownership back (its
// process owns the selection until it exits) and dies with its pipe, so the
// clipboard would vanish or flap between two owners.
static void lx_copy_to_clipboard(LxApp *app, const char *utf8) {
    if (!utf8 || !utf8[0]) return;
    free(app->clipboard_utf8);
    app->clipboard_utf8 = strdup(utf8);
    if (!app->clipboard_utf8) return;
    if (app->dpy && app->main_win && app->atom_clipboard != None) {
        XSetSelectionOwner(app->dpy, app->atom_clipboard, app->main_win, CurrentTime);
        XFlush(app->dpy);
        app->clipboard_owned = XGetSelectionOwner(app->dpy, app->atom_clipboard) == app->main_win;
    }
}

// Responds to X11 SelectionRequest events for XA_CLIPBOARD.
static void lx_handle_selection_request(LxApp *app, const XSelectionRequestEvent *req) {
    XSelectionEvent resp;
    memset(&resp, 0, sizeof(resp));
    resp.type = SelectionNotify;
    resp.requestor = req->requestor;
    resp.selection = req->selection;
    resp.target = req->target;
    resp.property = None;
    resp.time = req->time;

    if ((req->selection == app->atom_clipboard || req->selection == app->atom_primary) && app->clipboard_utf8) {
        if (req->target == app->atom_targets) {
            Atom supported[2] = { app->atom_utf8, XA_STRING };
            XChangeProperty(app->dpy, req->requestor, req->property, XA_ATOM, 32,
                            PropModeReplace, (const unsigned char *)supported, 2);
            resp.property = req->property;
        } else if (req->target == app->atom_utf8 || req->target == XA_STRING) {
            XChangeProperty(app->dpy, req->requestor, req->property, req->target, 8,
                            PropModeReplace, (const unsigned char *)app->clipboard_utf8,
                            (int)strlen(app->clipboard_utf8));
            resp.property = req->property;
        }
    }
    XSendEvent(app->dpy, req->requestor, False, 0, (XEvent *)&resp);
    XFlush(app->dpy);
}

// ----------------------------------------------------------------------------
// DevTools action dispatcher & event handling
// ----------------------------------------------------------------------------

// Kod Ctrl+S: the shared host code saves or overrides, then the page reloads.
static void lx_apply_dt_edits(LxApp *app) {
    char url[4096];
    snprintf(url, sizeof(url), "%s", app->current_url);
    if (hokka_devtools_host_apply(app->dt, url)) lx_load_target(app, url, lx_page_viewport_w(app));
}

// An explorer command; shared host code does the files, then the page reloads.
// SKIP: no native open dialog on X11 — the shared UI asks for a typed path.
static void lx_run_dt_file(LxApp *app, int cmd, const char *text) {
    char url[4096];
    snprintf(url, sizeof(url), "%s", app->current_url);
    if (hokka_devtools_host_file(app->dt, url, cmd, app->dt_ui.file_kind, app->dt_ui.file_idx, text, lx_resolve_url))
        lx_load_target(app, url, lx_page_viewport_w(app));
}

// Asks the clipboard owner for UTF-8 text; the answer arrives as SelectionNotify.
static void lx_request_paste(LxApp *app) {
    Atom utf8 = XInternAtom(app->dpy, "UTF8_STRING", False);
    Atom prop = XInternAtom(app->dpy, "HOKKA_PASTE", False);
    XConvertSelection(app->dpy, app->atom_clipboard, utf8, prop, app->main_win, CurrentTime);
}

// Inserts the clipboard text that lx_request_paste asked for.
static void lx_handle_selection_notify(LxApp *app, const XSelectionEvent *sel) {
    if (sel->property == None) return;                          // empty clipboard or not text
    Atom type = None;
    int format = 0;
    unsigned long items = 0, left = 0;
    unsigned char *data = NULL;
    // SKIP: INCR (chunked) transfers; a paste over ~4 MB is ignored.
    if (XGetWindowProperty(app->dpy, sel->requestor, sel->property, 0, 1 << 20, True, AnyPropertyType,
                           &type, &format, &items, &left, &data) == Success &&
        data && format == 8 && items > 0) {
        hokka_devtools_ui_on_paste(&app->dt_ui, app->dt, (const char *)data, (size_t)items);
        lx_redraw_all(app);
    }
    if (data) XFree(data);
}

// Executes a HokkaDevToolsAction emitted by devtools_ui on the main X11 thread.
static void lx_handle_dt_action(LxApp *app, HokkaDevToolsAction act) {
    switch (act.kind) {
    case HOKKA_DT_ACT_COPY_AGENT:
    case HOKKA_DT_ACT_COPY_TEXT: {
        char *buf = (char *)malloc(65536);
        if (buf) {
            size_t n = (act.kind == HOKKA_DT_ACT_COPY_AGENT)
                ? hokka_devtools_format_agent_bundle(app->dt, app->dt_ui.panel, buf, 65536)
                : hokka_devtools_format_panel_text(app->dt, app->dt_ui.panel, buf, 65536);
            if (n > 0) lx_copy_to_clipboard(app, buf);
            else if (act.text[0]) lx_copy_to_clipboard(app, act.text);
            free(buf);
        } else if (act.text[0]) {
            lx_copy_to_clipboard(app, act.text);
        }
        break;
    }
    case HOKKA_DT_ACT_EVAL_CONSOLE: {
        char res[8192] = {0};
        int is_err = 0;
#ifdef HOKKA_JS_HAS_DEVTOOLS
        hokka_js_set_fetch_callback(lx_v8_fetch, lx_v8_fetch_free);
        if (app->current_url[0]) {
            hokka_js_set_document_url(app->current_url, strlen(app->current_url));
        }
        int rc = hokka_js_eval_console(act.text, strlen(act.text), res, sizeof(res), &is_err);
        if (rc != 0 && res[0] == '\0') {
            snprintf(res, sizeof(res), "V8 eval failed (%d)", rc);
            is_err = 1;
        }
#else
        snprintf(res, sizeof(res), "V8 DevTools unavailable");
        is_err = 1;
#endif
        hokka_devtools_add_repl(app->dt, act.text, res, is_err);
        lx_sync_devtools(app);
        break;
    }
    case HOKKA_DT_ACT_RECLAIM_MEMORY:
        hokka_compact();
        hokka_trim();
#ifdef HOKKA_JS_HAS_DEVTOOLS
        hokka_js_low_memory_notification();
#endif
        lx_sync_devtools(app);
        break;
    case HOKKA_DT_ACT_CLEAR_CONSOLE:
#ifdef HOKKA_JS_HAS_DEVTOOLS
        hokka_js_console_clear();
#endif
        hokka_devtools_clear_console(app->dt);
        break;
    case HOKKA_DT_ACT_CLEAR_STORAGE:
        app->dt->storage_count = 0;
        lx_sync_devtools(app);
        break;
    case HOKKA_DT_ACT_SET_WINDOW_MODE:
        app->dt_ui.window_mode = (HokkaDevToolsWindowMode)act.int_arg;
        hokka_recompute_and_layout(lx_page_viewport_w(app));
        lx_sync_detached_window(app);
        break;
    case HOKKA_DT_ACT_TOGGLE_DARK: {
        int dark = (app->dt->ortam.color_scheme == HOKKA_DT_SCHEME_DARK) ? 1 : 0;
        app->dt_ui.dark = dark;
        hokka_set_preferred_dark((uint8_t)dark);
        hokka_recompute_and_layout(lx_page_viewport_w(app));
        break;
    }
    case HOKKA_DT_ACT_APPLY_ORTAM:
        hokka_net_set_block_pattern(app->dt->net_block_pattern[0] ? app->dt->net_block_pattern : NULL);
        hokka_net_set_throttle_ms(app->dt->ortam.added_latency_ms, app->dt->ortam.offline);
        app->dt_ui.dark = (app->dt->ortam.color_scheme == HOKKA_DT_SCHEME_DARK) ? 1 : 0;
        hokka_set_preferred_dark((uint8_t)app->dt_ui.dark);
        hokka_recompute_and_layout(lx_page_viewport_w(app));
        break;
    case HOKKA_DT_ACT_BLOCK_NET_REQ:
        snprintf(app->dt->net_block_pattern, sizeof(app->dt->net_block_pattern), "%s", act.text);
        hokka_net_set_block_pattern(app->dt->net_block_pattern[0] ? app->dt->net_block_pattern : NULL);
        break;
    case HOKKA_DT_ACT_REPLAY_NET_REQ:
        if (act.int_arg >= 0 && (uint32_t)act.int_arg < app->dt->net_count) {
            HokkaFetchResult r = hokka_net_fetch(app->dt->net_reqs[act.int_arg].url, HOKKA_NET_PUBLIC, NULL);
            hokka_net_free(&r);
            lx_sync_devtools(app);
        }
        break;
    case HOKKA_DT_ACT_RUN_SCROLL_BENCH: {
        float max_s = hokka_content_height() - lx_page_viewport_h(app);
        if (max_s < 0.0f) max_s = 0.0f;
        app->dt->scroll_bench_running = 1;
        for (int step = 0; step < 24; step++) {
            app->scroll_y = (max_s > 0.0f) ? fmodf((float)step * 40.0f, max_s) : 0.0f;
            lx_redraw_all(app);
        }
        app->scroll_y = 0.0f;
        app->dt->scroll_bench_running = 0;
        break;
    }
    case HOKKA_DT_ACT_CLOSE:
        app->devtools_open = 0;
        hokka_recompute_and_layout(lx_page_viewport_w(app));
        lx_sync_detached_window(app);
        break;
    case HOKKA_DT_ACT_APPLY_EDITS:
        lx_apply_dt_edits(app);
        break;
    case HOKKA_DT_ACT_FILE:                       // no native picker here: paths are typed (PICK_FILE never comes)
        lx_run_dt_file(app, act.int_arg, act.text);
        break;
    case HOKKA_DT_ACT_SCROLL_PAGE: {
        if (app->dt_ui.window_mode == HOKKA_DT_WIN_MAX) {          // the page is hidden
            app->dt_ui.window_mode = HOKKA_DT_WIN_SIDE;
            hokka_recompute_and_layout(lx_page_viewport_w(app));
            lx_sync_detached_window(app);
        }
        float max_s = hokka_content_height() - lx_page_viewport_h(app);
        app->scroll_y = (float)act.int_arg;
        if (app->scroll_y > max_s) app->scroll_y = max_s;
        if (app->scroll_y < 0.0f) app->scroll_y = 0.0f;
        break;
    }
    case HOKKA_DT_ACT_COPY_SELECTION: {
        size_t n = 0;
        const char *sel = hokka_devtools_edit_selection(app->dt, &n);
        char *z = (sel && n) ? (char *)malloc(n + 1) : NULL;
        if (z) {
            memcpy(z, sel, n);
            z[n] = '\0';
            lx_copy_to_clipboard(app, z);
            free(z);
            if (act.int_arg == 1) hokka_devtools_ui_on_paste(&app->dt_ui, app->dt, "", 0);   // cut
        }
        break;
    }
    case HOKKA_DT_ACT_PASTE:
        lx_request_paste(app);
        break;
    case HOKKA_DT_ACT_CLEAR_OVERRIDES: {
        char url[4096];
        snprintf(url, sizeof(url), "%s", app->current_url);
        hokka_devtools_host_clear_overrides(app->dt);
        lx_load_target(app, url, lx_page_viewport_w(app));
        break;
    }
    default:
        break;
    }
}

// Toggles DevTools visibility on F12 or Ctrl+Shift+I.
static void lx_toggle_devtools(LxApp *app) {
    app->devtools_open = !app->devtools_open;
    if (app->devtools_open) lx_sync_devtools(app);
    hokka_recompute_and_layout(lx_page_viewport_w(app));
    lx_sync_detached_window(app);
    lx_redraw_all(app);
}

// The X11 cursor for what the DevTools pointer is on.
static Cursor lx_dt_cursor(const LxApp *app) {
    return app->dt_cursors[hokka_devtools_ui_cursor(&app->dt_ui) & 3];
}

// Shows the pointer shape core asks for and repaints when hover or selection moved.
static void lx_apply_pointer(LxApp *app, HokkaPointerResult r) {
    if (r.cursor < 3) XDefineCursor(app->dpy, app->main_win, app->cursors[r.cursor]);
    if (r.needs_layout) hokka_recompute_and_layout(lx_page_viewport_w(app));
    if (r.needs_redraw) lx_redraw_all(app);
}

// Follows the link under page point (x, y), if there is one.
static void lx_follow_link(LxApp *app, float x, float y) {
    int64_t hlen = 0;
    const uint8_t *href = hokka_hit_test_href(x, y + app->scroll_y, &hlen);
    if (!href || hlen <= 0) return;
    char rel[2048], next_u[4096];
    size_t cn = (size_t)hlen < sizeof(rel) - 1 ? (size_t)hlen : sizeof(rel) - 1;
    memcpy(rel, href, cn);
    rel[cn] = '\0';
    if (!lx_resolve_url(app->current_url, rel, next_u, sizeof(next_u))) return;
    hokka_page_pointer_reset(&app->page_pt);
    lx_load_target(app, next_u, lx_page_viewport_w(app));
    lx_redraw_all(app);
}

// Resolves `n` bytes found on the page against its URL, or empties `out`.
static void lx_resolve_slice(LxApp *app, const uint8_t *p, int64_t n, char *out, size_t cap) {
    char rel[2048];
    out[0] = '\0';
    if (!p || n <= 0 || (size_t)n >= sizeof(rel)) return;
    memcpy(rel, p, (size_t)n);
    rel[n] = '\0';
    if (!lx_resolve_url(app->current_url, rel, out, cap)) out[0] = '\0';
}

// Copies the page selection to the clipboard; returns 0 when there is none.
static int lx_copy_selection(LxApp *app) {
    int64_t n = 0;
    const uint8_t *sel = hokka_selection_text(&n);
    char *z = (sel && n > 0) ? (char *)malloc((size_t)n + 1) : NULL;
    if (!z) return 0;
    memcpy(z, sel, (size_t)n);
    z[n] = '\0';
    lx_copy_to_clipboard(app, z);
    free(z);
    return 1;
}

// "Save as": into ~/Downloads under a name that is still free.
// SKIP: no save dialog on X11, and the fetch blocks the window.
static void lx_save_url(LxApp *app, const char *url, int is_page) {
    const char *home = getenv("HOME");
    if (!home || !url[0]) return;
    char name[160], dest[4096];
    hokka_page_save_name(url, is_page, name, sizeof(name));
    for (int i = 0; i < 100; i++) {
        if (i == 0) snprintf(dest, sizeof(dest), "%s/Downloads/%s", home, name);
        else snprintf(dest, sizeof(dest), "%s/Downloads/%d-%s", home, i, name);
        FILE *f = fopen(dest, "rb");
        if (!f) {
            if (!hokka_page_save(app->current_url, url, dest)) fprintf(stderr, "hokka: save failed: %s\n", dest);
            else fprintf(stderr, "hokka: saved: %s\n", dest);
            return;
        }
        fclose(f);
    }
}

// Loads a link or search result in this window (the X11 shell has one tab).
static void lx_open_url(LxApp *app, const char *url) {
    char next[4096];
    snprintf(next, sizeof(next), "%s", url);
    hokka_page_pointer_reset(&app->page_pt);
    lx_load_target(app, next, lx_page_viewport_w(app));
    app->scroll_y = 0.0f;
}

// Navigates `typed` as an address, or searches it when it is not one.
// A scheme, a `localhost` / dotted host, or a path with a dot in its first
// segment navigates; anything else is a DuckDuckGo query (Windows parity).
static void lx_navigate_or_search(LxApp *app, const char *typed) {
    while (*typed == ' ' || *typed == '\t') typed++;
    if (!typed[0]) return;
    int has_space = strchr(typed, ' ') != NULL;
    const char *scheme_end = strstr(typed, "://");
    int has_scheme = scheme_end != NULL && scheme_end < typed + 32 &&
                     (size_t)(scheme_end - typed) == strcspn(typed, "/?# \t");
    const char *path_start = strchr(typed, '/');
    size_t host_length = path_start ? (size_t)(path_start - typed) : strlen(typed);
    int host_has_dot = memchr(typed, '.', host_length) != NULL;
    int is_localhost = (host_length == 9 && memcmp(typed, "localhost", 9) == 0) ||
                       (host_length == 4 && memcmp(typed, "127.", 4) == 0);
    if (!has_space && (has_scheme || is_localhost || host_has_dot ||
                       typed[0] == '/' || typed[0] == '~')) {
        char url[4096];
        if (has_scheme || typed[0] == '/') snprintf(url, sizeof(url), "%s", typed);
        else if (typed[0] == '~') {
            const char *home = getenv("HOME");
            snprintf(url, sizeof(url), "file://%s%s", home ? home : "", typed + 1);
        } else snprintf(url, sizeof(url), "https://%s", typed);
        lx_open_url(app, url);
        return;
    }
    char url[4096];
    size_t at = (size_t)snprintf(url, sizeof(url), "https://duckduckgo.com/html/?q=");
    for (const unsigned char *p = (const unsigned char *)typed; *p && at + 4 < sizeof(url); p++) {
        if ((*p >= 'A' && *p <= 'Z') || (*p >= 'a' && *p <= 'z') || (*p >= '0' && *p <= '9') ||
            *p == '-' || *p == '.' || *p == '_' || *p == '~') url[at++] = (char)*p;
        else at += (size_t)snprintf(url + at, sizeof(url) - at, "%%%02X", *p);
    }
    url[at] = '\0';
    lx_open_url(app, url);
}

// Runs command-flyout row `row` for `query` (snapshotted by the caller,
// because closing the overlay clears the typed text first). The row order
// mirrors lx_fill_shell: query rows first (navigate, search), then the
// static reload / home / devtools / copy-page-address commands.
static void lx_run_command_row(LxApp *app, int row, const char *query) {
    if (row < 0 || !query) return;
    if (query[0]) {
        if (row == 0) { lx_navigate_or_search(app, query); return; }
        if (row == 1) {
            char url[4096];
            size_t at = (size_t)snprintf(url, sizeof(url), "https://duckduckgo.com/html/?q=");
            for (const unsigned char *p = (const unsigned char *)query; *p && at + 4 < sizeof(url); p++)
                at += (size_t)snprintf(url + at, sizeof(url) - at, "%%%02X", *p);
            url[at] = '\0';
            lx_open_url(app, url);
            return;
        }
        row -= 2;
    } else row -= 1;   // the Suggestions header is not selectable
    if (row == 0) lx_open_url(app, app->current_url);
    else if (row == 1) lx_open_url(app, "tests/fixtures/welcome.html");
    else if (row == 2) lx_toggle_devtools(app);
    else if (row == 3) lx_copy_to_clipboard(app, app->current_url);
}

// Right click on the page at window point (x, y): builds the menu for what is
// under the pointer; the shell document draws it (put_context_menu).
static void lx_open_page_menu(LxApp *app, float x, float y) {
    int64_t n = 0;
    app->menu_doc_x = x - g_shell.page_x;
    app->menu_doc_y = y - g_shell.page_y + app->scroll_y;
    const uint8_t *p = hokka_hit_test_href(app->menu_doc_x, app->menu_doc_y, &n);
    lx_resolve_slice(app, p, n, app->menu_link, sizeof(app->menu_link));
    p = hokka_hit_test_image(app->menu_doc_x, app->menu_doc_y, &n);
    lx_resolve_slice(app, p, n, app->menu_image, sizeof(app->menu_image));
    int64_t sel = 0;
    const uint8_t *sel_text = hokka_selection_text(&sel);
    static char sel_preview[64];
    sel_preview[0] = '\0';
    if (sel_text && sel > 0) {
        size_t take = (size_t)sel < sizeof(sel_preview) - 1 ? (size_t)sel : sizeof(sel_preview) - 1;
        while (take > 0 && ((unsigned char)sel_text[take - 1] & 0xC0) == 0x80) take--;
        memcpy(sel_preview, sel_text, take);
        sel_preview[take] = '\0';
    }
    HokkaPageContext ctx = { app->menu_link[0] != 0, app->menu_image[0] != 0, sel > 0, 0, 0,
                             sel_preview[0] ? sel_preview : NULL };
    app->menu_count = hokka_page_menu_build(&ctx, app->menu, HOKKA_PAGE_MENU_MAX);
    // SKIP: one window, one tab and no history here, so those entries stay grey.
    for (int i = 0; i < app->menu_count; i++) {
        int cmd = app->menu[i].cmd;
        if (cmd == HOKKA_PM_LINK_SLEEPING_TAB || cmd == HOKKA_PM_LINK_AGENT || cmd == HOKKA_PM_SHOW_IR)
            app->menu[i].enabled = 0;
        if (cmd == HOKKA_PM_LINK_NEW_TAB) app->menu[i].label = hokka_l10n_text(HOKKA_L10N_ID_SAVE_LINK_OPEN_SHORT);
        if (cmd == HOKKA_PM_IMAGE_NEW_TAB) app->menu[i].label = hokka_l10n_text(HOKKA_L10N_ID_SAVE_IMAGE_OPEN_SHORT);
    }
    app->menu_x = x;                             // the shell keeps the menu inside the window
    app->menu_y = y;
    app->overlay = app->menu_count > 0 ? HOKKA_SHELL_OVERLAY_CONTEXT : HOKKA_SHELL_OVERLAY_NONE;
    lx_redraw_all(app);
}

// Runs a page menu command; Ctrl+S, Ctrl+A and Ctrl+U land here too.
static void lx_run_page_menu(LxApp *app, int cmd) {
    switch (cmd) {
        case HOKKA_PM_RELOAD:         lx_open_url(app, app->current_url); break;
        case HOKKA_PM_SAVE_PAGE:      lx_save_url(app, app->current_url, 1); break;
        case HOKKA_PM_SELECT_ALL:     hokka_selection_all(); break;
        case HOKKA_PM_VIEW_SOURCE:
            if (!app->devtools_open) lx_toggle_devtools(app);
            else lx_sync_devtools(app);
            hokka_devtools_ui_view_source(&app->dt_ui, app->dt);
            break;
        case HOKKA_PM_COPY_PAGE_URL:  lx_copy_to_clipboard(app, app->current_url); break;
        case HOKKA_PM_COPY:           (void)lx_copy_selection(app); break;
        case HOKKA_PM_SEARCH: {
            int64_t n = 0;
            const uint8_t *sel = hokka_selection_text(&n);
            char url[4096] = "https://duckduckgo.com/html/?q=";
            size_t at = strlen(url);
            for (int64_t i = 0; sel && i < n && at + 4 < sizeof(url); i++)
                at += (size_t)snprintf(url + at, sizeof(url) - at, "%%%02X", sel[i]);
            lx_open_url(app, url);
            break;
        }
        case HOKKA_PM_LINK_NEW_TAB:   lx_open_url(app, app->menu_link); break;
        case HOKKA_PM_LINK_SAVE:      lx_save_url(app, app->menu_link, 1); break;
        case HOKKA_PM_LINK_COPY:      lx_copy_to_clipboard(app, app->menu_link); break;
        case HOKKA_PM_IMAGE_NEW_TAB:  lx_open_url(app, app->menu_image); break;
        case HOKKA_PM_IMAGE_SAVE:     lx_save_url(app, app->menu_image, 0); break;
        case HOKKA_PM_IMAGE_COPY_URL: lx_copy_to_clipboard(app, app->menu_image); break;
        case HOKKA_PM_INSPECT:
            if (!app->devtools_open) lx_toggle_devtools(app);
            else lx_sync_devtools(app);
            hokka_devtools_ui_inspect(&app->dt_ui, app->dt, app->menu_doc_x, app->menu_doc_y);
            break;
        default: break;
    }
    lx_redraw_all(app);
}

// Runs an allowlisted command of the Hokka UI frame (#148). The X11 shell has
// one tab, no history and the window manager's caption buttons.
// SKIP: back/forward, new tab, the IR view, the JS switch
//       and the caption commands do nothing here yet — DEBT.md.
static void lx_run_chrome_command(LxApp *app, HokkaBrowserUiCmd command, int32_t arg) {
    switch (command) {
    case HOKKA_BROWSER_UI_CMD_COMMAND:
        if (app->overlay == HOKKA_SHELL_OVERLAY_COMMAND) lx_close_overlay(app);
        else lx_open_command_bar(app);
        return;
    case HOKKA_BROWSER_UI_CMD_COMMAND_ROW: {
        if (app->overlay != HOKKA_SHELL_OVERLAY_COMMAND) return;
        char query[768];
        snprintf(query, sizeof(query), "%s", app->command_text);
        lx_close_overlay(app);
        lx_run_command_row(app, arg, query);
        lx_redraw_all(app);
        return;
    }
    case HOKKA_BROWSER_UI_CMD_RELOAD:
        lx_close_overlay(app);
        lx_open_url(app, app->current_url);
        break;
    case HOKKA_BROWSER_UI_CMD_HOME:
        lx_close_overlay(app);
        lx_open_url(app, "tests/fixtures/welcome.html");
        break;
    case HOKKA_BROWSER_UI_CMD_MEMORY:   lx_toggle_overlay(app, HOKKA_SHELL_OVERLAY_MEMORY); break;
    case HOKKA_BROWSER_UI_CMD_SETTINGS: lx_toggle_overlay(app, HOKKA_SHELL_OVERLAY_SETTINGS); break;
    case HOKKA_BROWSER_UI_CMD_LANGUAGE: {
        // Runtime switch (#238): cycle en -> tr -> de, persist, rebuild
        // the chrome document from the new catalog. The page document,
        // URL, scroll and JS state are untouched.
        int next_locale = (hokka_l10n_current_locale() + 1) % HOKKA_L10N_LOCALE_COUNT;
        hokka_ui_locale_set((sl_u8){ (uint8_t *)hokka_l10n_tag_for_locale(next_locale),
                                     (int64_t)strlen(hokka_l10n_tag_for_locale(next_locale)) });
        hokka_l10n_settings_save(NULL);
        hokka_ui_shell_reset();
        break;
    }
    case HOKKA_BROWSER_UI_CMD_THEME:
        app->theme_choice = arg < 0 ? -1 : (arg > 0 ? 1 : 0);
        app->dt_ui.dark = app->theme_choice == 1;
        break;
    case HOKKA_BROWSER_UI_CMD_DEVTOOLS:
        lx_close_overlay(app);
        lx_toggle_devtools(app);
        return;
    case HOKKA_BROWSER_UI_CMD_MENU:
        lx_close_overlay(app);
        lx_run_page_menu(app, arg);
        return;
    case HOKKA_BROWSER_UI_CMD_TAB:
    case HOKKA_BROWSER_UI_CMD_SLEEP_BACKGROUND:    // no background tabs to put to sleep
    case HOKKA_BROWSER_UI_CMD_INFO_CLOSE:
        lx_close_overlay(app);
        break;
    default:
        return;
    }
    hokka_recompute_and_layout(lx_page_viewport_w(app));   // the InfoBar moves the card
    lx_redraw_all(app);
}

// Handles X11 KeyPress on either main window or detached DevTools window.
static void lx_handle_keypress(LxApp *app, XKeyEvent *kev, int in_dt_win) {
    char buf[32] = {0};
    KeySym ks = NoSymbol;
    int len = XLookupString(kev, buf, sizeof(buf) - 1, &ks, NULL);

    int ctrl = (kev->state & ControlMask) != 0;
    int shift = (kev->state & ShiftMask) != 0;
    if (ks == XK_F12 || (ctrl && shift && (ks == XK_I || ks == XK_i))) {
        lx_toggle_devtools(app);
        return;
    }
    // Ctrl+L toggles the bottom command bar, as the pill advertises.
    if (ctrl && !shift && !in_dt_win && (ks == XK_l || ks == XK_L)) {
        if (app->overlay == HOKKA_SHELL_OVERLAY_COMMAND) lx_close_overlay(app);
        else lx_open_command_bar(app);
        lx_redraw_all(app);
        return;
    }
    // While the command bar is open it owns the keys: typing filters the
    // flyout, Up/Down move, Enter runs the row, Esc closes.
    if (!in_dt_win && app->overlay == HOKKA_SHELL_OVERLAY_COMMAND) {
        if (ks == XK_Escape) {
            lx_close_overlay(app);
            lx_redraw_all(app);
            return;
        }
        if (ctrl || (kev->state & Mod1Mask)) return;   // leave shortcuts alone
        int selectable = app->command_text[0] ? 6 : 4;
        if (ks == XK_BackSpace) {
            size_t text_length = strlen(app->command_text);
            if (text_length > 0) {
                text_length--;
                while (text_length > 0 && ((unsigned char)app->command_text[text_length] & 0xC0) == 0x80) text_length--;
                app->command_text[text_length] = '\0';
            }
            app->command_selected = 0;
        } else if (ks == XK_Down) {
            app->command_selected = (app->command_selected + 1) % selectable;
        } else if (ks == XK_Up) {
            app->command_selected = (app->command_selected + selectable - 1) % selectable;
        } else if (ks == XK_Return || ks == XK_KP_Enter) {
            int row = app->command_selected + (app->command_text[0] ? 0 : 1);
            char query[768];
            snprintf(query, sizeof(query), "%s", app->command_text);
            lx_close_overlay(app);
            lx_run_command_row(app, row, query);
        } else if (len > 0 && (unsigned char)buf[0] >= 32u && (unsigned char)buf[0] != 127u) {
            size_t text_length = strlen(app->command_text);
            if (text_length + 1 < sizeof(app->command_text)) {
                app->command_text[text_length] = buf[0];
                app->command_text[text_length + 1] = '\0';
            }
            app->command_selected = 0;
        } else return;
        lx_redraw_all(app);
        return;
    }
    if (app->menu_count > 0 || (lx_flyout_open(app) && ks == XK_Escape)) {   // keys close the page menu / flyout
        lx_close_overlay(app);
        lx_redraw_all(app);
        if (ks == XK_Escape) return;
    }
    if (ctrl && !shift && !in_dt_win && !app->dt_ui.code_focused && !app->dt_ui.repl_focused &&
        !app->dt_ui.query_focused) {
        if ((ks == XK_c || ks == XK_C) && lx_copy_selection(app)) return;
        int cmd = (ks == XK_s) ? HOKKA_PM_SAVE_PAGE : (ks == XK_a) ? HOKKA_PM_SELECT_ALL
                : (ks == XK_u) ? HOKKA_PM_VIEW_SOURCE : 0;
        if (cmd) {
            lx_run_page_menu(app, cmd);
            return;
        }
    }

    int route_dt = in_dt_win || (app->devtools_open && app->dt_ui.window_mode != HOKKA_DT_WIN_WINDOW &&
                                 (app->dt_ui.query_focused || app->dt_ui.repl_focused || app->dt_ui.code_focused ||
                                  app->dt_ui.prompt_op || app->dt_ui.menu_target ||
                                  app->dt_ui.window_mode == HOKKA_DT_WIN_MAX));
    if (route_dt && app->devtools_open) {
        int mods = 0;
        if (shift) mods |= HOKKA_DT_MOD_SHIFT;
        if (ctrl)  mods |= HOKKA_DT_MOD_CTRL;
        if (kev->state & Mod1Mask) mods |= HOKKA_DT_MOD_ALT;
        if (kev->state & Mod4Mask) mods |= HOKKA_DT_MOD_META;

        int kc = 0;
        if (ks == XK_Escape) kc = HOKKA_DT_KEY_ESCAPE;
        else if (ks == XK_Return || ks == XK_KP_Enter) kc = HOKKA_DT_KEY_RETURN;
        else if (ks == XK_BackSpace) kc = HOKKA_DT_KEY_BACKSPACE;
        else if (ks == XK_Tab || ks == XK_ISO_Left_Tab) kc = HOKKA_DT_KEY_TAB;
        else if (ks == XK_Up) kc = HOKKA_DT_KEY_UP;
        else if (ks == XK_Down) kc = HOKKA_DT_KEY_DOWN;
        else if (ks == XK_Left) kc = HOKKA_DT_KEY_LEFT;
        else if (ks == XK_Right) kc = HOKKA_DT_KEY_RIGHT;
        else if (ks == XK_Home) kc = HOKKA_DT_KEY_HOME;
        else if (ks == XK_End) kc = HOKKA_DT_KEY_END;
        else if (ks == XK_Prior) kc = HOKKA_DT_KEY_PGUP;
        else if (ks == XK_Next) kc = HOKKA_DT_KEY_PGDN;
        else if (ks == XK_Delete) kc = HOKKA_DT_KEY_DELETE;
        else if (ks >= XK_a && ks <= XK_z) kc = (int)('a' + (ks - XK_a));
        else if (ks >= XK_A && ks <= XK_Z) kc = (int)('A' + (ks - XK_A));
        else if (ks >= XK_0 && ks <= XK_9) kc = (int)('0' + (ks - XK_0));

        if (kc != 0) {
            HokkaDevToolsAction act = hokka_devtools_ui_on_key(&app->dt_ui, app->dt, kc, mods);
            if (act.kind != HOKKA_DT_ACT_NONE) {
                lx_handle_dt_action(app, act);
                lx_redraw_all(app);
                return;
            }
        }
        if (!ctrl && len > 0 && (unsigned char)buf[0] >= 32u && (unsigned char)buf[0] != 127u) {
            HokkaDevToolsAction act = hokka_devtools_ui_on_char(&app->dt_ui, app->dt, (uint8_t)buf[0]);
            if (act.kind != HOKKA_DT_ACT_NONE) {
                lx_handle_dt_action(app, act);
                lx_redraw_all(app);
                return;
            }
        }
    }

    if (!in_dt_win && !route_dt) {
        // Page focus owns keys before scrolling shortcuts [M:M2] (#255/#256):
        // Tab/Shift+Tab traversal, Space/Enter activates the focused button,
        // text/range editing forwards to core/form.goose via page_pointer.
        if (!ctrl && !(kev->state & Mod1Mask)) {
            if (ks == XK_Tab || ks == XK_ISO_Left_Tab) {
                int forward = ks == XK_Tab;
                if (hokka_page_focus_tab(forward, lx_page_viewport_w(app))) {
                    hokka_recompute_and_layout(lx_page_viewport_w(app));
                }
                lx_redraw_all(app);
                return;
            }
            if ((ks == XK_space) && hokka_page_any_focused() && !hokka_input_focused()) {
                if (hokka_page_focus_activate(lx_page_viewport_w(app))) {
                    hokka_recompute_and_layout(lx_page_viewport_w(app));
                }
                lx_redraw_all(app);
                return;
            }
            const uint8_t *submit_url = NULL;
            int64_t submit_len = 0;
            uint32_t code = 0, uni = 0;
            if (ks == XK_BackSpace) code = HOKKA_FORM_KEY_BACKSPACE;
            else if (ks == XK_Delete) code = HOKKA_FORM_KEY_DELETE;
            else if (ks == XK_Return || ks == XK_KP_Enter) code = HOKKA_FORM_KEY_ENTER;
            else if (ks == XK_Left) code = HOKKA_FORM_KEY_LEFT;
            else if (ks == XK_Right) code = HOKKA_FORM_KEY_RIGHT;
            else if (ks == XK_Up) code = HOKKA_FORM_KEY_UP;
            else if (ks == XK_Down) code = HOKKA_FORM_KEY_DOWN;
            else if (ks == XK_Home) code = HOKKA_FORM_KEY_HOME;
            else if (ks == XK_End) code = HOKKA_FORM_KEY_END;
            else if (len > 0 && (unsigned char)buf[0] >= 32u && (unsigned char)buf[0] != 127u) uni = (unsigned char)buf[0];
            if ((code || uni) && hokka_page_form_key(code, uni, &submit_url, &submit_len)) {
                if (submit_url && submit_len > 0) {
                    char next_u[4096];
                    char rel[2048];
                    size_t cn = (size_t)submit_len < sizeof(rel) - 1 ? (size_t)submit_len : sizeof(rel) - 1;
                    memcpy(rel, submit_url, cn);
                    rel[cn] = '\0';
                    if (lx_resolve_url(app->current_url, rel, next_u, sizeof(next_u)))
                        lx_load_target(app, next_u, lx_page_viewport_w(app));
                }
                hokka_recompute_and_layout(lx_page_viewport_w(app));
                lx_redraw_all(app);
                return;
            }
            // Enter on a focused button/link activates it (text fields
            // already submitted above; buttons fall through here).
            if ((ks == XK_Return || ks == XK_KP_Enter) && hokka_page_any_focused() && !hokka_input_focused()) {
                if (hokka_page_focus_activate(lx_page_viewport_w(app))) {
                    hokka_recompute_and_layout(lx_page_viewport_w(app));
                }
                lx_redraw_all(app);
                return;
            }
        }
    }
    if (!in_dt_win) {
        float page_height = lx_page_viewport_h(app);
        float max_s = hokka_content_height() - page_height;
        if (max_s < 0.0f) max_s = 0.0f;
        if (ks == XK_Down) app->scroll_y += 48.0f;
        else if (ks == XK_Up) app->scroll_y -= 48.0f;
        else if (ks == XK_Page_Down || ks == XK_space) app->scroll_y += page_height * 0.85f;
        else if (ks == XK_Page_Up) app->scroll_y -= page_height * 0.85f;
        else if (ks == XK_Home) app->scroll_y = 0.0f;
        else if (ks == XK_End) app->scroll_y = max_s;
        else return;
        if (app->scroll_y < 0.0f) app->scroll_y = 0.0f;
        if (app->scroll_y > max_s) app->scroll_y = max_s;
        lx_redraw_all(app);
    }
}

// ----------------------------------------------------------------------------
// Smoke-check & headless PNG capture
// ----------------------------------------------------------------------------

// Runs headless smoke check matching src/operating_systems/cocoa/main.m and windows/main.cpp.
// With `no_js`, the V8 step is replaced by a check that no JS engine exists
// [M:JS_ABI].
static int lx_run_smoke_check(const char *html_path, int no_js) {
    char url[4096];
    char *abs = realpath(html_path, NULL);
    snprintf(url, sizeof(url), "file://%.3900s", abs ? abs : html_path);
    free(abs);

    HokkaDevTools *dt = hokka_devtools_create();
    if (!dt) return 1;
    hokka_net_set_observer(hokka_devtools_record_net_event, dt);

    HokkaFetchResult doc = hokka_net_fetch(url, HOKKA_NET_LOCAL_ONLY, NULL);
    if (!doc.ok) {
        fprintf(stderr, "smoke-check: %s\n", doc.error);
        hokka_net_free(&doc);
        hokka_net_set_observer(NULL, NULL);
        hokka_devtools_destroy(dt);
        return 1;
    }
    sl_u8 src = { doc.data, (int64_t)doc.len };
    uint32_t scene_n = hokka_load_html(src, 900.0f);
    uint32_t sem_n = hokka_semantic_count();
    uint32_t nodes = hokka_dom_node_count();
    hokka_net_free(&doc);
    if (nodes == 0 || scene_n == 0 || sem_n == 0) {
        fprintf(stderr, "smoke-check failed: nodes=%u scene=%u sem=%u\n", nodes, scene_n, sem_n);
        hokka_net_set_observer(NULL, NULL);
        hokka_devtools_destroy(dt);
        return 1;
    }
    printf("hokka-linux smoke-check PASS: nodes=%u scene=%u semantic=%u\n", nodes, scene_n, sem_n);

    if (no_js) {
        hokka_net_set_observer(NULL, NULL);
        hokka_devtools_destroy(dt);
        if (hokka_js_ready()) {
            fprintf(stderr, "hokka-linux --no-js smoke-check FAILED: JS engine initialised\n");
            return 1;
        }
        printf("hokka-linux --no-js smoke-check PASS: js_engine=%s rss_kib=%llu\n",
               hokka_js_engine_name(), (unsigned long long)(lx_rss_bytes() / 1024));
        return 0;
    }

    const char *js_doc = "<!doctype html><html><body><p id='t'>Before</p>"
                         "<script>document.getElementById('t').textContent='V8InHokkaLinux';</script></body></html>";
    sl_u8 jsrc = { (uint8_t *)js_doc, (int64_t)strlen(js_doc) };
    hokka_load_html(jsrc, 800.0f);
    char jerr[256] = {0};
    if (hokka_js_run_document_scripts(800.0f, 500, jerr, sizeof(jerr)) != 0) {
        fprintf(stderr, "hokka-linux V8 smoke-check FAILED: %s\n", jerr);
        hokka_net_set_observer(NULL, NULL);
        hokka_devtools_destroy(dt);
        return 1;
    }
    int64_t slen = 0;
    const uint8_t *sjson = hokka_semantic_json(&slen);
    if (!sjson || !strstr((const char *)sjson, "V8InHokkaLinux")) {
        fprintf(stderr, "hokka-linux V8 DOM mutation missing from Semantic IR\n");
        hokka_net_set_observer(NULL, NULL);
        hokka_devtools_destroy(dt);
        return 1;
    }

    hokka_devtools_refresh_from_core(dt, url, 1, lx_rss_bytes());
    char dt_buf[4096];
    size_t dt_n = hokka_devtools_format_panel_text(dt, HOKKA_DT_PANEL_SAYFA, dt_buf, sizeof(dt_buf));
    hokka_net_set_observer(NULL, NULL);
    hokka_devtools_destroy(dt);
    if (dt_n == 0) {
        fprintf(stderr, "hokka-linux DevTools smoke-check FAILED\n");
        return 1;
    }
    printf("hokka-linux V8 + DevTools smoke-check PASS (%zu bytes)\n", dt_n);
    return 0;
}

// ----------------------------------------------------------------------------
// Entry point
// ----------------------------------------------------------------------------

// Initializes Goose, runs smoke-check/capture or launches the interactive X11 shell.
int main(int argc, char **argv) {
    goose_init(argc, argv);
    // UI language (#238): persisted choice wins, then the system tag,
    // then English. --lang below overrides for this run only.
    if (!hokka_l10n_settings_load(NULL)) hokka_l10n_init_from_system();

    if (argc >= 3 && strcmp(argv[1], "--smoke-check") == 0) {
        // `--smoke-check <file> --no-js` runs without any JS engine.
        int no_js = argc >= 4 && strcmp(argv[3], "--no-js") == 0;
        if (!no_js) hokka_js_init();
        int rc = lx_run_smoke_check(argv[2], no_js);
        goose_exit();
        return rc;
    }

    const char *target = "tests/fixtures/welcome.html";
    const char *capture_png = NULL;
    HokkaDevToolsPanel init_panel = HOKKA_DT_PANEL_SAYFA;
    int init_dt = 0;
    int init_text = 0;
    int init_dark = 0;
    int enable_js = 1;
    int win_w = 1280;
    int win_h = 800;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--devtools") == 0) {
            init_dt = 1;
        } else if (strcmp(argv[i], "--devtools-panel") == 0 && i + 1 < argc) {
            init_dt = 1;
            init_panel = lx_parse_panel(argv[++i]);
        } else if (strcmp(argv[i], "--devtools-text") == 0) {
            init_dt = 1;
            init_text = 1;
        } else if (strcmp(argv[i], "--devtools-dark") == 0) {
            init_dt = 1;
            init_dark = 1;
        } else if (strcmp(argv[i], "--capture-devtools") == 0 && i + 1 < argc) {
            init_dt = 1;
            capture_png = argv[++i];
        } else if (strcmp(argv[i], "--lang") == 0 && i + 1 < argc) {
            const char *lang_tag = argv[++i];
            hokka_ui_locale_set((sl_u8){ (uint8_t *)lang_tag, (int64_t)strlen(lang_tag) });
        } else if (strcmp(argv[i], "--url") == 0 && i + 1 < argc) {
            target = argv[++i];
        } else if (strcmp(argv[i], "--no-js") == 0) {
            enable_js = 0;
        } else if (strcmp(argv[i], "--js") == 0) {
            enable_js = 1;
        } else if (strcmp(argv[i], "--width") == 0 && i + 1 < argc) {
            win_w = atoi(argv[++i]);
            if (win_w < 320) win_w = 320;
        } else if (argv[i][0] != '-') {
            target = argv[i];
        }
    }

    LxApp app;
    memset(&app, 0, sizeof(app));
    app.win_w = win_w;
    app.win_h = win_h;
    app.js_enabled = enable_js;
    // --no-js: never start the JS engine; HTML/CSS/layout/IR still run [M:JS_ABI].
    if (enable_js) hokka_js_init();
    app.devtools_open = init_dt;
    app.sidebar_visible = 1;
    app.theme_choice = init_dark ? 1 : -1;
    app.running = 1;
    app.dt = hokka_devtools_create();
    if (!app.dt) {
        goose_exit();
        return 1;
    }
    hokka_devtools_ui_init(&app.dt_ui);
    app.dt_ui.panel = init_panel;
    app.dt_ui.text_mode = init_text;
    app.dt_ui.dark = init_dark;
    if (init_dark) {
        app.dt->ortam.color_scheme = HOKKA_DT_SCHEME_DARK;
        hokka_devtools_apply_ortam(app.dt, &app.dt->ortam);
        hokka_set_preferred_dark(1);
    }
    app.dt_ctx.measure_surf = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 1, 1);
    app.dt_ctx.measure_cr = cairo_create(app.dt_ctx.measure_surf);

    hokka_net_set_observer(hokka_devtools_record_net_event, app.dt);
    if (lx_load_target(&app, target, lx_page_viewport_w(&app)) != 0) {
        hokka_net_set_observer(NULL, NULL);
        hokka_devtools_destroy(app.dt);
        cairo_destroy(app.dt_ctx.measure_cr);
        cairo_surface_destroy(app.dt_ctx.measure_surf);
        goose_exit();
        return 1;
    }

    // Headless PNG capture works with no X display server required.
    if (capture_png) {
        cairo_surface_t *surf = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, app.win_w, app.win_h);
        lx_render_into_surface(&app, surf, app.win_w, app.win_h, 0);
        cairo_status_t st = cairo_surface_write_to_png(surf, capture_png);
        cairo_surface_destroy(surf);
        hokka_net_set_observer(NULL, NULL);
        hokka_devtools_destroy(app.dt);
        cairo_destroy(app.dt_ctx.measure_cr);
        cairo_surface_destroy(app.dt_ctx.measure_surf);
        goose_exit();
        return (st == CAIRO_STATUS_SUCCESS) ? 0 : 1;
    }

    app.dpy = XOpenDisplay(NULL);
    if (!app.dpy) {
        fprintf(stderr, "error: cannot open X11 display (set DISPLAY or use --capture-devtools)\n");
        hokka_net_set_observer(NULL, NULL);
        hokka_devtools_destroy(app.dt);
        cairo_destroy(app.dt_ctx.measure_cr);
        cairo_surface_destroy(app.dt_ctx.measure_surf);
        goose_exit();
        return 1;
    }

    app.screen = DefaultScreen(app.dpy);
    app.atom_wm_delete = XInternAtom(app.dpy, "WM_DELETE_WINDOW", False);
    app.atom_clipboard = XInternAtom(app.dpy, "CLIPBOARD", False);
    app.atom_primary   = XA_PRIMARY;
    app.atom_targets   = XInternAtom(app.dpy, "TARGETS", False);
    app.atom_utf8      = XInternAtom(app.dpy, "UTF8_STRING", False);

    app.main_win = XCreateSimpleWindow(
        app.dpy, RootWindow(app.dpy, app.screen),
        40, 40, (unsigned int)app.win_w, (unsigned int)app.win_h, 1,
        BlackPixel(app.dpy, app.screen), WhitePixel(app.dpy, app.screen));
    XStoreName(app.dpy, app.main_win, "Hokka");
    XSelectInput(app.dpy, app.main_win,
                 ExposureMask | StructureNotifyMask | KeyPressMask |
                 ButtonPressMask | ButtonReleaseMask | PointerMotionMask);
    app.cursors[HOKKA_CURSOR_ARROW] = XCreateFontCursor(app.dpy, XC_left_ptr);
    app.cursors[HOKKA_CURSOR_POINTER] = XCreateFontCursor(app.dpy, XC_hand2);
    app.cursors[HOKKA_CURSOR_TEXT] = XCreateFontCursor(app.dpy, XC_xterm);
    app.dt_cursors[HOKKA_DT_CURSOR_ARROW] = app.cursors[HOKKA_CURSOR_ARROW];
    app.dt_cursors[HOKKA_DT_CURSOR_COL] = XCreateFontCursor(app.dpy, XC_sb_h_double_arrow);
    app.dt_cursors[HOKKA_DT_CURSOR_ROW] = XCreateFontCursor(app.dpy, XC_sb_v_double_arrow);
    app.dt_cursors[HOKKA_DT_CURSOR_TEXT] = app.cursors[HOKKA_CURSOR_TEXT];
    app.pick_cursor = XCreateFontCursor(app.dpy, XC_crosshair);
    XSetWMProtocols(app.dpy, app.main_win, &app.atom_wm_delete, 1);
    XMapWindow(app.dpy, app.main_win);
    lx_sync_detached_window(&app);

    while (app.running) {
        XEvent ev;
        // Wake periodically while the DevTools caret blinks, and whenever we
        // own the clipboard: our own SelectionRequest replies can only be
        // sent once the loop runs, and a blocking XNextEvent would sleep
        // through an incoming paste request until unrelated input arrived.
        int wake_ms = (app.devtools_open && app.dt_ui.code_focused) ? 530 : (app.clipboard_owned ? 250 : -1);
        if (wake_ms >= 0 && !XPending(app.dpy)) {
            struct pollfd pfd = { ConnectionNumber(app.dpy), POLLIN, 0 };
            if (poll(&pfd, 1, wake_ms) == 0) {
                if (app.devtools_open && app.dt_ui.code_focused && hokka_devtools_ui_on_blink(&app.dt_ui))
                    lx_redraw_all(&app);
                if (!XPending(app.dpy)) continue;
            }
        }
        XNextEvent(app.dpy, &ev);
        // Coalesce pointer motion: while events are queued, keep only the
        // newest MotionNotify so one drag step costs one repaint, not one
        // per queued tick (selection drags felt laggy without this).
        if (ev.type == MotionNotify) {
            XEvent peek;
            while (XPending(app.dpy) > 0 && XPeekEvent(app.dpy, &peek) == 0 && peek.type == MotionNotify) {
                XNextEvent(app.dpy, &ev);
            }
        }
        int is_dt_win = (app.dt_win && ev.xany.window == app.dt_win);

        switch (ev.type) {
        case Expose:
            if (ev.xexpose.count == 0) {
                if (is_dt_win) lx_redraw_window(&app, app.dt_win, app.dt_win_w, app.dt_win_h, 1);
                else lx_redraw_window(&app, app.main_win, app.win_w, app.win_h, 0);
            }
            break;
        case ConfigureNotify:
            if (is_dt_win) {
                app.dt_win_w = ev.xconfigure.width;
                app.dt_win_h = ev.xconfigure.height;
            } else if (ev.xconfigure.width != app.win_w || ev.xconfigure.height != app.win_h) {
                app.win_w = ev.xconfigure.width;
                app.win_h = ev.xconfigure.height;
                hokka_recompute_and_layout(lx_page_viewport_w(&app));
            }
            break;
        case MotionNotify: {
            float mx = (float)ev.xmotion.x;
            float my = (float)ev.xmotion.y;
            if (app.dt_dragging && (ev.xmotion.state & Button1Mask)) {
                float origin_x = is_dt_win ? 0.0f : g_shell.devtools_x;
                float origin_y = is_dt_win ? 0.0f : g_shell.devtools_y;
                int moved = hokka_devtools_ui_on_drag(&app.dt_ui, app.dt, mx - origin_x, my - origin_y);
                if (moved == 2) hokka_recompute_and_layout(lx_page_viewport_w(&app));
                if (moved) lx_redraw_all(&app);
                break;
            }
            if (is_dt_win) {
                if (hokka_devtools_ui_on_mouse_move(&app.dt_ui, mx, my)) {
                    lx_redraw_window(&app, app.dt_win, app.dt_win_w, app.dt_win_h, 1);
                }
                XDefineCursor(app.dpy, app.dt_win, lx_dt_cursor(&app));
                break;
            }
            // 1. The frame's :hover, then whatever is on top under the pointer.
            //    Mid page-drag the frame hover is irrelevant and costly.
            int page_dragging = app.page_pt.dragging && (ev.xmotion.state & Button1Mask);
            int repaint = page_dragging ? 0 : hokka_ui_shell_hover(mx, my);
            if (lx_flyout_open(&app) && hokka_ui_shell_over_hit(mx, my)) {
                XDefineCursor(app.dpy, app.main_win, app.cursors[HOKKA_CURSOR_ARROW]);
                if (repaint) lx_redraw_all(&app);
                break;
            }
            if (lx_on_devtools(&app, mx, my)) {
                if (hokka_devtools_ui_on_mouse_move(&app.dt_ui, mx - g_shell.devtools_x, my - g_shell.devtools_y))
                    repaint = 1;
                XDefineCursor(app.dpy, app.main_win, lx_dt_cursor(&app));
                if (repaint) lx_redraw_all(&app);
                break;
            }
            if (app.devtools_open && app.dt_ui.window_mode != HOKKA_DT_WIN_WINDOW &&
                hokka_devtools_ui_on_mouse_move(&app.dt_ui, -1.0f, -1.0f)) repaint = 1;
            // 2. Off the page (frame, or a flyout is open): an arrow, nothing else.
            if (lx_flyout_open(&app) || !lx_on_page(mx, my)) {
                XDefineCursor(app.dpy, app.main_win, app.cursors[HOKKA_CURSOR_ARROW]);
                if (repaint) lx_redraw_all(&app);
                break;
            }
            if (repaint) lx_redraw_all(&app);
            // 3. The page, in its own coordinates.
            float page_x = mx - g_shell.page_x;
            float page_y = my - g_shell.page_y;
            if (app.devtools_open && app.dt_ui.pick_mode) {
                XDefineCursor(app.dpy, app.main_win, app.pick_cursor);
                if (hokka_devtools_ui_pick_move(&app.dt_ui, app.dt, page_x, page_y + app.scroll_y)) lx_redraw_all(&app);
                break;
            }
            lx_apply_pointer(&app, hokka_page_pointer_move(&app.page_pt, page_x, page_y + app.scroll_y, page_x, page_y));
            break;
        }
        case ButtonPress: {
            float bx = (float)ev.xbutton.x;
            float by = (float)ev.xbutton.y;
            if (ev.xbutton.button == Button1) app.dt_dragging = 0;

            // 1. Page first (#255): a point on the page card belongs to the
            //    page unless it is the command pill's own rect when closed.
            //    Chrome frame commands outside the page, and an open flyout,
            //    keep their routing; the pill must not steal page clicks.
            if (!is_dt_win && ev.xbutton.button == Button1 && !lx_flyout_open(&app) &&
                lx_on_page(bx, by) && !lx_on_command_pill(bx, by)) {
                // fall through to page dispatch below
            } else if (!is_dt_win && ev.xbutton.button == Button1) {
                int32_t command_arg = -1;
                HokkaBrowserUiCmd command = hokka_ui_shell_command_at(bx, by, &command_arg);
                if (command != HOKKA_BROWSER_UI_CMD_NONE) {
                    lx_run_chrome_command(&app, command, command_arg);
                    break;
                }
            }
            if (!is_dt_win && lx_flyout_open(&app)) {
                if (!hokka_ui_shell_over_hit(bx, by)) {
                    lx_close_overlay(&app);
                    lx_redraw_all(&app);
                }
                break;
            }

            // 2. DevTools (docked pane or its own window) and page coordinates.
            int over_dt = is_dt_win || lx_on_devtools(&app, bx, by);
            int over_page = !is_dt_win && !over_dt && lx_on_page(bx, by);
            float local_x = is_dt_win ? bx : bx - g_shell.devtools_x;
            float local_y = is_dt_win ? by : by - g_shell.devtools_y;
            float page_x = bx - g_shell.page_x;
            float page_y = by - g_shell.page_y;

            int side = ev.xbutton.button == 6 || ev.xbutton.button == 7;
            if (over_dt && (side || ((ev.xbutton.state & ShiftMask) &&
                                     (ev.xbutton.button == Button4 || ev.xbutton.button == Button5)))) {
                float dx = (ev.xbutton.button == 6 || ev.xbutton.button == Button4) ? -48.0f : 48.0f;
                if (hokka_devtools_ui_on_hwheel(&app.dt_ui, local_x, local_y, dx)) lx_redraw_all(&app);
            } else if (ev.xbutton.button == Button4 || ev.xbutton.button == Button5) {
                float delta = (ev.xbutton.button == Button4) ? 48.0f : -48.0f;
                if (over_dt) {
                    if (hokka_devtools_ui_on_wheel(&app.dt_ui, local_x, local_y, delta)) lx_redraw_all(&app);
                } else if (over_page) {
                    float max_s = hokka_content_height() - g_shell.page_h;
                    if (max_s < 0.0f) max_s = 0.0f;
                    app.scroll_y -= delta;
                    if (app.scroll_y < 0.0f) app.scroll_y = 0.0f;
                    if (app.scroll_y > max_s) app.scroll_y = max_s;
                    lx_redraw_all(&app);
                }
            } else if (ev.xbutton.button == Button3 && over_dt) {
                lx_handle_dt_action(&app, hokka_devtools_ui_on_context(&app.dt_ui, app.dt, local_x, local_y));
                lx_redraw_all(&app);
            } else if (ev.xbutton.button == Button3 && over_page) {
                lx_open_page_menu(&app, bx, by);
            } else if (ev.xbutton.button == Button1) {
                if (over_dt) {
                    int again = ev.xbutton.time - app.dt_click_time <= 400 &&
                                abs(ev.xbutton.x - app.dt_click_x) <= 4 && abs(ev.xbutton.y - app.dt_click_y) <= 4;
                    app.dt_clicks = again ? app.dt_clicks + 1 : 1;
                    app.dt_click_time = ev.xbutton.time;
                    app.dt_click_x = ev.xbutton.x;
                    app.dt_click_y = ev.xbutton.y;
                    int mods = (ev.xbutton.state & ShiftMask) ? HOKKA_DT_MOD_SHIFT : 0;
                    if (hokka_devtools_ui_on_press(&app.dt_ui, app.dt, local_x, local_y, mods, app.dt_clicks)) {
                        app.dt_dragging = 1;
                        lx_redraw_all(&app);
                        break;
                    }
                    HokkaDevToolsAction act = hokka_devtools_ui_on_click(&app.dt_ui, app.dt, local_x, local_y);
                    if (act.kind != HOKKA_DT_ACT_NONE) {
                        lx_handle_dt_action(&app, act);
                        lx_redraw_all(&app);
                    }
                } else if (over_page && !(app.devtools_open && app.dt_ui.pick_mode)) {   // picking acts on release
                    int again = ev.xbutton.time - app.dt_click_time <= 400 &&
                                abs(ev.xbutton.x - app.dt_click_x) <= 4 && abs(ev.xbutton.y - app.dt_click_y) <= 4;
                    app.dt_clicks = again ? app.dt_clicks + 1 : 1;
                    app.dt_click_time = ev.xbutton.time;
                    app.dt_click_x = ev.xbutton.x;
                    app.dt_click_y = ev.xbutton.y;
                    app.dt_ui.code_focused = 0;          // keys belong to the page again
                    // Press always starts selection tracking; the trusted JS
                    // click fires on release (browser order), so a drag can
                    // select text instead of being consumed by the click.
                    lx_apply_pointer(&app, hokka_page_pointer_down_click(&app.page_pt, page_x, page_y + app.scroll_y,
                                                                         page_x, page_y, (uint32_t)app.dt_clicks));
                }
            }
            break;
        }
        case ButtonRelease:
            if (ev.xbutton.button == Button1 && !is_dt_win && !app.dt_dragging) {
                float rx = (float)ev.xbutton.x;
                float ry = (float)ev.xbutton.y;
                int over_page = !lx_on_devtools(&app, rx, ry) && lx_on_page(rx, ry);
                float page_x = rx - g_shell.page_x;
                float page_y = ry - g_shell.page_y;
                if (app.devtools_open && app.dt_ui.pick_mode && over_page) {
                    lx_handle_dt_action(&app, hokka_devtools_ui_pick_click(&app.dt_ui, app.dt, page_x,
                                                                           page_y + app.scroll_y));
                    lx_redraw_all(&app);
                } else if (!hokka_page_pointer_up(&app.page_pt) && over_page) {
                    // Not a drag: trusted JS click first (its handler owns
                    // activation such as submit), then link following.
                    float doc_x = page_x, doc_y = page_y + app.scroll_y;
                    if (hokka_js_ready() && hokka_page_click_js(doc_x, doc_y, lx_page_viewport_w(&app))) {
                        lx_redraw_all(&app);
                    } else {
                        lx_follow_link(&app, page_x, page_y);
                    }
                }
            }
            break;
        case KeyPress:
            lx_handle_keypress(&app, &ev.xkey, is_dt_win);
            break;
        case SelectionRequest:
            lx_handle_selection_request(&app, &ev.xselectionrequest);
            break;
        case SelectionClear:
            app.clipboard_owned = 0;   // another client owns the clipboard now
            break;
        case SelectionNotify:
            lx_handle_selection_notify(&app, &ev.xselection);
            break;
        case ClientMessage:
            if ((Atom)ev.xclient.data.l[0] == app.atom_wm_delete) {
                if (is_dt_win) {
                    app.devtools_open = 0;
                    lx_sync_detached_window(&app);
                    lx_redraw_all(&app);
                } else {
                    app.running = 0;
                }
            }
            break;
        default:
            break;
        }
        // One place keeps the page highlight in step with the event just handled.
        if (hokka_devtools_ui_sync_highlight(&app.dt_ui, app.dt, app.devtools_open)) lx_redraw_all(&app);
    }

    if (app.dt_win) XDestroyWindow(app.dpy, app.dt_win);
    XDestroyWindow(app.dpy, app.main_win);
    XCloseDisplay(app.dpy);
    free(app.clipboard_utf8);
    hokka_net_set_observer(NULL, NULL);
    hokka_devtools_destroy(app.dt);
    cairo_destroy(app.dt_ctx.measure_cr);
    cairo_surface_destroy(app.dt_ctx.measure_surf);
    goose_exit();
    return 0;
}
