// ============================================================================
// host/devtools_html.c — DevTools drawn as Hokka UI markup
// ============================================================================
//
// WHY / WHAT / WHERE / INVARIANTS: see host/devtools_html.h.
//
// MAPPING
//   fill_rect / fill_rounded_rect   <div> with background (+ border-radius)
//   stroke_rounded_rect             <div> with a border, centred on the edge
//   draw_line                       axis-aligned: a thin <div>; diagonal: an
//                                   inline <svg> stroke on a snapped grid
//   draw_text                       flex-centred nowrap <span>, cut with "…"
//   push_clip / pop_clip            nested overflow:hidden <div>
//   draw_icon                       inline <svg> of the shared 16x16 icon
//                                   path (hokka_devtools_icon_path)
//
// Every <svg> becomes an image in the core's global table, freed only on
// navigation. So SVG boxes sit on whole pixels and their paths on a quarter-
// pixel grid: a pane rebuilt again yields identical rasters, which the core
// reuses instead of adding new ones.
//
// MONOGRAPH   [M:HOKKA_UI] [M:Y5] [M:Y8]
// ============================================================================
#include "devtools_html.h"

#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// The core's text measure (a platform leaf: DirectWrite, CoreText, HarfBuzz).
float hokka_measure_text_px(const uint8_t *utf8, int64_t len, float font_size, uint32_t font_weight,
                            uint8_t is_mono, uint8_t is_italic, const uint8_t *font_family, int64_t ff_len);

enum { MAX_CLIP_DEPTH = 32 };

// Fonts named in the markup and in every measure, so both agree.
static const char kUiFamily[]   = "Segoe UI Variable Text";
static const char kMonoFamily[] = "Cascadia Mono";

// The markup being built, plus the clip origin stack: children of a clip
// <div> are positioned relative to it.
typedef struct {
    char  *data;
    size_t len, cap;
    int    failed;                   // an allocation failed: nothing is shown
    int    depth;                    // open clip <div>s
    float  origin_x[MAX_CLIP_DEPTH + 1];
    float  origin_y[MAX_CLIP_DEPTH + 1];
} DtHtml;

static DtHtml g_out;

// Appends `n` bytes, growing the buffer; marks the markup failed when out of memory.
static void out_bytes(DtHtml *o, const char *s, size_t n) {
    if (o->failed) return;
    if (o->len + n + 1 > o->cap) {
        size_t cap = o->cap ? o->cap : 65536;
        while (o->len + n + 1 > cap) cap *= 2;
        char *grown = (char *)realloc(o->data, cap);
        if (!grown) { o->failed = 1; return; }
        o->data = grown;
        o->cap = cap;
    }
    memcpy(o->data + o->len, s, n);
    o->len += n;
    o->data[o->len] = 0;
}

// Appends formatted markup (numbers and fixed strings only, never page text).
static void out_fmt(DtHtml *o, const char *fmt, ...) {
    char tmp[512];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(tmp, sizeof(tmp), fmt, ap);
    va_end(ap);
    if (n < 0) { o->failed = 1; return; }
    out_bytes(o, tmp, (size_t)n < sizeof(tmp) ? (size_t)n : sizeof(tmp) - 1);
}

// Appends `n` bytes of page-controlled text escaped; control bytes become
// spaces. Text boxes are nowrap, which still collapses spaces, so a leading
// space or a space after a space becomes U+00A0 to keep it.
static void out_text(DtHtml *o, const char *s, size_t n) {
    size_t run = 0;   // start of the pending plain run
    int keep_space = 1;   // the next space would collapse: write U+00A0
    for (size_t i = 0; i < n; i++) {
        unsigned char ch = (unsigned char)s[i];
        const char *rep = NULL;
        if (ch < 0x20 || ch == 0x7F) { ch = ' '; rep = " "; }
        if (ch == ' ') {
            if (keep_space) rep = "\xC2\xA0";
            keep_space = 1;
        } else {
            keep_space = 0;
        }
        if (ch == '&') rep = "&amp;";
        else if (ch == '<') rep = "&lt;";
        else if (ch == '>') rep = "&gt;";
        if (!rep) continue;
        out_bytes(o, s + run, i - run);
        out_bytes(o, rep, strlen(rep));
        run = i + 1;
    }
    out_bytes(o, s + run, n - run);
}

// Appends "left:..;top:..;width:..;height:.." for a box at pane coordinates,
// made relative to the innermost open clip.
static void out_box(DtHtml *o, float x, float y, float w, float h) {
    out_fmt(o, "left:%.2fpx;top:%.2fpx;width:%.2fpx;height:%.2fpx;",
            x - o->origin_x[o->depth], y - o->origin_y[o->depth], w, h);
}

// Appends an ARGB color as CSS rgba().
static void out_color(DtHtml *o, uint32_t argb) {
    out_fmt(o, "rgba(%u,%u,%u,%.3f)", (argb >> 16) & 0xFFu, (argb >> 8) & 0xFFu, argb & 0xFFu,
            (double)((argb >> 24) & 0xFFu) / 255.0);
}

// Appends one filled box; `radius` 0 is square.
static void out_fill(DtHtml *o, float x, float y, float w, float h, float radius, uint32_t argb) {
    if ((argb >> 24) == 0 || w <= 0.0f || h <= 0.0f) return;
    out_bytes(o, "<div class=\"dt\" style=\"", 23);
    out_box(o, x, y, w, h);
    if (radius > 0.0f) out_fmt(o, "border-radius:%.2fpx;", radius);
    out_bytes(o, "background:", 11);
    out_color(o, argb);
    out_bytes(o, "\"></div>", 8);
}

// fill_rect callback.
static void html_fill_rect(void *ctx, float x, float y, float w, float h, uint32_t argb) {
    out_fill((DtHtml *)ctx, x, y, w, h, 0.0f, argb);
}

// fill_rounded_rect callback.
static void html_fill_rrect(void *ctx, float x, float y, float w, float h, float r, uint32_t argb) {
    out_fill((DtHtml *)ctx, x, y, w, h, r, argb);
}

// stroke_rounded_rect callback: a border box whose stroke straddles the edge,
// as a Direct2D stroke does.
static void html_stroke_rrect(void *ctx, float x, float y, float w, float h, float r, float sw, uint32_t argb) {
    DtHtml *o = (DtHtml *)ctx;
    if ((argb >> 24) == 0 || w <= 0.0f || h <= 0.0f || sw <= 0.0f) return;
    float inner_w = w - sw, inner_h = h - sw;
    if (inner_w < 0.0f) inner_w = 0.0f;
    if (inner_h < 0.0f) inner_h = 0.0f;
    out_bytes(o, "<div class=\"dt\" style=\"", 23);
    out_box(o, x - sw * 0.5f, y - sw * 0.5f, inner_w, inner_h);
    out_fmt(o, "border-radius:%.2fpx;border:%.2fpx solid ", r + sw * 0.5f, sw);
    out_color(o, argb);
    out_bytes(o, "\"></div>", 8);
}

// Rounds `v` to the quarter-pixel grid SVG paths are drawn on.
static float quarter_px(float v) { return roundf(v * 4.0f) * 0.25f; }

// Opens a positioned <svg> box at whole pixels (x, y) of size (w, h) whose
// user space is its pixels, with one stroked path; the caller writes the
// path data and calls out_svg_close.
static void out_svg_open(DtHtml *o, float x, float y, float w, float h, float sw, uint32_t argb) {
    out_bytes(o, "<div class=\"dt\" style=\"", 23);
    out_box(o, x, y, w, h);
    out_fmt(o, "\"><svg width=\"%.0f\" height=\"%.0f\" viewBox=\"0 0 %.0f %.0f\" fill=\"none\" stroke=\"",
            w, h, w, h);
    out_color(o, argb);
    out_fmt(o, "\" stroke-width=\"%.2f\" stroke-linecap=\"round\" stroke-linejoin=\"round\"><path d=\"", sw);
}

// Closes what out_svg_open opened.
static void out_svg_close(DtHtml *o) { out_bytes(o, "\"/></svg></div>", 15); }

// draw_line callback. Axis-aligned lines (nearly all of them) are one box;
// a diagonal is a stroked <svg> path.
static void html_line(void *ctx, float x1, float y1, float x2, float y2, float sw, uint32_t argb) {
    DtHtml *o = (DtHtml *)ctx;
    if ((argb >> 24) == 0 || sw <= 0.0f) return;
    float dx = x2 - x1, dy = y2 - y1;
    if (fabsf(dy) < 0.01f) {
        out_fill(o, fminf(x1, x2), y1 - sw * 0.5f, fabsf(dx), sw, 0.0f, argb);
        return;
    }
    if (fabsf(dx) < 0.01f) {
        out_fill(o, x1 - sw * 0.5f, fminf(y1, y2), sw, fabsf(dy), 0.0f, argb);
        return;
    }
    // A box one stroke wider than the segment on every side, on whole pixels.
    float pad = ceilf(sw);
    float box_x = floorf(fminf(x1, x2) - pad), box_y = floorf(fminf(y1, y2) - pad);
    float box_w = ceilf(fmaxf(x1, x2) + pad) - box_x, box_h = ceilf(fmaxf(y1, y2) + pad) - box_y;
    out_svg_open(o, box_x, box_y, box_w, box_h, sw, argb);
    out_fmt(o, "M%g %gL%g %g", quarter_px(x1 - box_x), quarter_px(y1 - box_y),
            quarter_px(x2 - box_x), quarter_px(y2 - box_y));
    out_svg_close(o);
}

// draw_icon callback: the shared 16x16 icon path, scaled to `size` px.
static void html_icon(void *ctx, HokkaDevToolsPanel icon_id, float x, float y, float size, uint32_t argb) {
    DtHtml *o = (DtHtml *)ctx;
    const char *path = hokka_devtools_icon_path(icon_id);
    if ((argb >> 24) == 0 || size <= 0.0f || !path[0]) return;
    float px = roundf(size);
    out_bytes(o, "<div class=\"dt\" style=\"", 23);
    out_box(o, roundf(x), roundf(y), px, px);
    // The path is ours, never page text: it goes out unescaped.
    out_fmt(o, "\"><svg width=\"%.0f\" height=\"%.0f\" viewBox=\"0 0 16 16\" fill=\"none\" stroke=\"", px, px);
    out_color(o, argb);
    out_fmt(o, "\" stroke-width=\"1.3\" stroke-linecap=\"round\" stroke-linejoin=\"round\"><path d=\"%s", path);
    out_svg_close(o);
}

// measure_text callback: the core's measure, in the family the markup names.
static float html_measure(void *ctx, const char *utf8, size_t len, float size, int weight, int mono) {
    (void)ctx;
    if (!utf8 || len == 0) return 0.0f;
    const char *family = mono ? kMonoFamily : kUiFamily;
    return hokka_measure_text_px((const uint8_t *)utf8, (int64_t)len, size, (uint32_t)weight,
                                 (uint8_t)(mono ? 1 : 0), 0, (const uint8_t *)family,
                                 (int64_t)strlen(family));
}

// Length of the longest UTF-8 prefix of `s` that fits `room` px, without
// trailing spaces (the "…" follows). Binary search over byte offsets.
static size_t fitting_prefix(const char *s, size_t n, float room, float size, int weight, int mono) {
    size_t lo = 0, hi = n;
    while (lo < hi) {
        size_t mid = (lo + hi + 1) / 2;
        while (mid > lo && ((unsigned char)s[mid] & 0xC0) == 0x80) mid--;
        if (mid == lo) break;
        if (html_measure(NULL, s, mid, size, weight, mono) <= room) lo = mid;
        else hi = mid - 1;
    }
    while (lo > 0 && ((unsigned char)s[lo] & 0xC0) == 0x80) lo--;
    while (lo > 0 && s[lo - 1] == ' ') lo--;
    return lo;
}

// draw_text callback: one line vertically centred in (x, y, w, h), cut with
// "…" when wider, as the native painters' trimming does. Flex centres it:
// the engine's painter ignores half-leading, so line-height cannot.
static void html_text(void *ctx, float x, float y, float w, float h, const char *utf8, size_t len,
                      float size, int weight, int mono, uint32_t argb) {
    DtHtml *o = (DtHtml *)ctx;
    if (!utf8 || len == 0 || w <= 1.0f || h <= 1.0f || (argb >> 24) == 0) return;
    out_bytes(o, "<div class=\"dtt", 15);
    if (mono) out_bytes(o, " dtm", 4);
    out_bytes(o, "\" style=\"", 9);
    out_box(o, x, y, w, h);
    out_fmt(o, "font-size:%.2fpx;", size);
    if (weight != 400) out_fmt(o, "font-weight:%d;", weight);
    out_bytes(o, "color:", 6);
    out_color(o, argb);
    out_bytes(o, "\"><span>", 8);
    if (html_measure(NULL, utf8, len, size, weight, mono) <= w + 0.5f) {
        out_text(o, utf8, len);
    } else {
        float room = w - html_measure(NULL, "\xE2\x80\xA6", 3, size, weight, mono);
        out_text(o, utf8, fitting_prefix(utf8, len, room, size, weight, mono));
        out_bytes(o, "\xE2\x80\xA6", 3);
    }
    out_bytes(o, "</span></div>", 13);
}

// push_clip callback: opens an overflow:hidden box; later boxes are placed
// relative to it. Past MAX_CLIP_DEPTH the clip is skipped, not the content.
static void html_push_clip(void *ctx, float x, float y, float w, float h) {
    DtHtml *o = (DtHtml *)ctx;
    if (o->depth >= MAX_CLIP_DEPTH) { o->depth++; return; }
    out_bytes(o, "<div class=\"dt\" style=\"overflow:hidden;", 39);
    out_box(o, x, y, w > 0.0f ? w : 0.0f, h > 0.0f ? h : 0.0f);
    out_bytes(o, "\">", 2);
    o->depth++;
    o->origin_x[o->depth] = x;
    o->origin_y[o->depth] = y;
}

// pop_clip callback: closes the innermost clip box; unmatched pops are ignored.
static void html_pop_clip(void *ctx) {
    DtHtml *o = (DtHtml *)ctx;
    if (o->depth <= 0) return;
    o->depth--;
    if (o->depth < MAX_CLIP_DEPTH) out_bytes(o, "</div>", 6);
}

const char *hokka_devtools_html(HokkaDevToolsUI *ui, const HokkaDevTools *dt,
                                float w, float h, int dark, size_t *len) {
    if (len) *len = 0;
    if (!ui || !dt || w <= 0.0f || h <= 0.0f) return NULL;
    DtHtml *o = &g_out;
    o->len = 0;
    o->failed = 0;
    o->depth = 0;
    o->origin_x[0] = 0.0f;
    o->origin_y[0] = 0.0f;
    HokkaDevToolsPainter painter = {
        o, html_fill_rect, html_fill_rrect, html_stroke_rrect, html_line,
        html_text, html_measure, html_push_clip, html_pop_clip, html_icon,
    };
    hokka_devtools_ui_render(ui, dt, &painter, w, h, dark);
    while (o->depth > 0) html_pop_clip(o);     // a render that left clips open
    if (o->failed || o->len == 0) return NULL;
    if (len) *len = o->len;
    return o->data;
}
