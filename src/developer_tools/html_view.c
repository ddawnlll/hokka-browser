// ============================================================================
// src/developer_tools/html_view.c — DevTools drawn as Hokka UI markup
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
// On Apple the core does not keep SVG rasters yet (core/image.c), so there
// icons fall back to devtools_ui.c's geometric ones and diagonals to runs of
// small squares.
//
// MONOGRAPH   [M:HOKKA_UI] [M:Y5] [M:Y8]
// ============================================================================
#include "developer_tools/html_view.h"

#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// The core's text measure (a platform leaf: DirectWrite, CoreText, HarfBuzz).
float hokka_measure_text_px(const uint8_t *utf8, int64_t len, float font_size, uint32_t font_weight,
                            uint8_t is_mono, uint8_t is_italic, const uint8_t *font_family, int64_t ff_len);

#ifdef __APPLE__
enum { SVG_RASTERS_KEPT = 0 };
#else
enum { SVG_RASTERS_KEPT = 1 };
#endif

enum { MAX_CLIP_DEPTH = 32, MAX_LINE_DOTS = 256 };

// Fonts named in the markup and in every measure, so both agree.
static const char ui_font_family[]   = "Segoe UI Variable Text";
static const char mono_font_family[] = "Cascadia Mono";

// The markup being built, plus the clip origin stack: children of a clip
// <div> are positioned relative to it.
typedef struct {
    char  *data;
    size_t length, capacity;
    int    failed;                   // an allocation failed: nothing is shown
    int    clip_depth;               // open clip <div>s
    float  origin_x[MAX_CLIP_DEPTH + 1];
    float  origin_y[MAX_CLIP_DEPTH + 1];
} DevToolsMarkup;

static DevToolsMarkup g_markup;

// Appends `count` bytes, growing the buffer; marks the markup failed when out of memory.
static void out_bytes(DevToolsMarkup *markup, const char *bytes, size_t count) {
    if (markup->failed) return;
    if (markup->length + count + 1 > markup->capacity) {
        size_t capacity = markup->capacity ? markup->capacity : 65536;
        while (markup->length + count + 1 > capacity) capacity *= 2;
        char *grown = (char *)realloc(markup->data, capacity);
        if (!grown) { markup->failed = 1; return; }
        markup->data = grown;
        markup->capacity = capacity;
    }
    memcpy(markup->data + markup->length, bytes, count);
    markup->length += count;
    markup->data[markup->length] = 0;
}

// Appends formatted markup (numbers and fixed strings only, never page text).
static void out_format(DevToolsMarkup *markup, const char *format, ...) {
    char formatted[512];
    va_list arguments;
    va_start(arguments, format);
    int written = vsnprintf(formatted, sizeof(formatted), format, arguments);
    va_end(arguments);
    if (written < 0 || (size_t)written >= sizeof(formatted)) { markup->failed = 1; return; }
    out_bytes(markup, formatted, (size_t)written);
}

// Appends `count` bytes of page-controlled text escaped; control bytes become
// spaces. Text boxes are nowrap, which still collapses spaces, so a leading
// space or a space after a space becomes U+00A0 to keep it.
static void out_text(DevToolsMarkup *markup, const char *text, size_t count) {
    size_t plain_start = 0;   // start of the pending unescaped run
    int keep_space = 1;       // the next space would collapse: write U+00A0
    for (size_t index = 0; index < count; index++) {
        unsigned char byte = (unsigned char)text[index];
        const char *replacement = NULL;
        if (byte < 0x20 || byte == 0x7F) { byte = ' '; replacement = " "; }
        if (byte == ' ') {
            if (keep_space) replacement = "\xC2\xA0";
            keep_space = 1;
        } else {
            keep_space = 0;
        }
        if (byte == '&') replacement = "&amp;";
        else if (byte == '<') replacement = "&lt;";
        else if (byte == '>') replacement = "&gt;";
        if (!replacement) continue;
        out_bytes(markup, text + plain_start, index - plain_start);
        out_bytes(markup, replacement, strlen(replacement));
        plain_start = index + 1;
    }
    out_bytes(markup, text + plain_start, count - plain_start);
}

// Appends "left:..;top:..;width:..;height:.." for a box at pane coordinates,
// made relative to the innermost open clip.
static void out_box(DevToolsMarkup *markup, float x, float y, float width, float height) {
    out_format(markup, "left:%.2fpx;top:%.2fpx;width:%.2fpx;height:%.2fpx;",
               x - markup->origin_x[markup->clip_depth], y - markup->origin_y[markup->clip_depth],
               width, height);
}

// Appends an ARGB color as CSS rgba().
static void out_color(DevToolsMarkup *markup, uint32_t argb) {
    out_format(markup, "rgba(%u,%u,%u,%.3f)", (argb >> 16) & 0xFFu, (argb >> 8) & 0xFFu, argb & 0xFFu,
               (double)((argb >> 24) & 0xFFu) / 255.0);
}

// Appends one filled box; `radius` 0 is square.
static void out_fill(DevToolsMarkup *markup, float x, float y, float width, float height, float radius,
                     uint32_t argb) {
    if ((argb >> 24) == 0 || width <= 0.0f || height <= 0.0f) return;
    out_bytes(markup, "<div class=\"dt\" style=\"", 23);
    out_box(markup, x, y, width, height);
    if (radius > 0.0f) out_format(markup, "border-radius:%.2fpx;", radius);
    out_bytes(markup, "background:", 11);
    out_color(markup, argb);
    out_bytes(markup, "\"></div>", 8);
}

// fill_rect callback.
static void html_fill_rect(void *ctx, float x, float y, float width, float height, uint32_t argb) {
    out_fill((DevToolsMarkup *)ctx, x, y, width, height, 0.0f, argb);
}

// fill_rounded_rect callback.
static void html_fill_rounded_rect(void *ctx, float x, float y, float width, float height, float radius,
                                   uint32_t argb) {
    out_fill((DevToolsMarkup *)ctx, x, y, width, height, radius, argb);
}

// stroke_rounded_rect callback: a border box whose stroke straddles the edge,
// as a Direct2D stroke does.
static void html_stroke_rounded_rect(void *ctx, float x, float y, float width, float height, float radius,
                                     float stroke_width, uint32_t argb) {
    DevToolsMarkup *markup = (DevToolsMarkup *)ctx;
    if ((argb >> 24) == 0 || width <= 0.0f || height <= 0.0f || stroke_width <= 0.0f) return;
    float inner_width = width - stroke_width, inner_height = height - stroke_width;
    if (inner_width < 0.0f) inner_width = 0.0f;
    if (inner_height < 0.0f) inner_height = 0.0f;
    out_bytes(markup, "<div class=\"dt\" style=\"", 23);
    out_box(markup, x - stroke_width * 0.5f, y - stroke_width * 0.5f, inner_width, inner_height);
    out_format(markup, "border-radius:%.2fpx;border:%.2fpx solid ", radius + stroke_width * 0.5f, stroke_width);
    out_color(markup, argb);
    out_bytes(markup, "\"></div>", 8);
}

// Rounds `value` to the quarter-pixel grid SVG paths are drawn on.
static float quarter_px(float value) { return roundf(value * 4.0f) * 0.25f; }

// Opens a positioned box at whole pixels holding an <svg> whose user space
// is `view_size` units square (0 = the box's own pixels), stroked in `argb`;
// the caller writes the path data and calls out_svg_close. The <svg> is a
// block: inline, a small one would sit on the line's baseline, not the top.
static void out_svg_open(DevToolsMarkup *markup, float x, float y, float width, float height,
                         float view_size, float stroke_width, uint32_t argb) {
    out_bytes(markup, "<div class=\"dt\" style=\"", 23);
    out_box(markup, x, y, width, height);
    float view_width = view_size > 0.0f ? view_size : width;
    float view_height = view_size > 0.0f ? view_size : height;
    out_format(markup, "\"><svg style=\"display:block\" width=\"%.0f\" height=\"%.0f\" viewBox=\"0 0 %.0f %.0f\" "
                       "fill=\"none\" stroke=\"", width, height, view_width, view_height);
    out_color(markup, argb);
    out_format(markup, "\" stroke-width=\"%.2f\" stroke-linecap=\"round\" stroke-linejoin=\"round\"><path d=\"",
               stroke_width);
}

// Closes what out_svg_open opened.
static void out_svg_close(DevToolsMarkup *markup) { out_bytes(markup, "\"/></svg></div>", 15); }

// draw_line callback. Axis-aligned lines (nearly all of them) are one box;
// a diagonal is a stroked <svg> path.
static void html_line(void *ctx, float x1, float y1, float x2, float y2, float stroke_width, uint32_t argb) {
    DevToolsMarkup *markup = (DevToolsMarkup *)ctx;
    if ((argb >> 24) == 0 || stroke_width <= 0.0f) return;
    float dx = x2 - x1, dy = y2 - y1;
    if (fabsf(dy) < 0.01f) {
        out_fill(markup, fminf(x1, x2), y1 - stroke_width * 0.5f, fabsf(dx), stroke_width, 0.0f, argb);
        return;
    }
    if (fabsf(dx) < 0.01f) {
        out_fill(markup, x1 - stroke_width * 0.5f, fminf(y1, y2), stroke_width, fabsf(dy), 0.0f, argb);
        return;
    }
    if (!SVG_RASTERS_KEPT) {
        // SKIP: on Apple a diagonal is a run of small squares until the core
        // keeps SVG rasters there.
        float length = sqrtf(dx * dx + dy * dy);
        int dots = (int)ceilf(length);
        if (dots > MAX_LINE_DOTS) dots = MAX_LINE_DOTS;
        for (int dot = 0; dot <= dots; dot++) {
            float t = dots > 0 ? (float)dot / (float)dots : 0.0f;
            out_fill(markup, x1 + dx * t - stroke_width * 0.5f, y1 + dy * t - stroke_width * 0.5f,
                     stroke_width, stroke_width, stroke_width * 0.5f, argb);
        }
        return;
    }
    // A box one stroke wider than the segment on every side, on whole pixels.
    float pad = ceilf(stroke_width);
    float box_x = floorf(fminf(x1, x2) - pad), box_y = floorf(fminf(y1, y2) - pad);
    float box_width = ceilf(fmaxf(x1, x2) + pad) - box_x, box_height = ceilf(fmaxf(y1, y2) + pad) - box_y;
    out_svg_open(markup, box_x, box_y, box_width, box_height, 0.0f, stroke_width, argb);
    out_format(markup, "M%g %gL%g %g", quarter_px(x1 - box_x), quarter_px(y1 - box_y),
               quarter_px(x2 - box_x), quarter_px(y2 - box_y));
    out_svg_close(markup);
}

// draw_icon callback: the shared 16x16 icon path, scaled to `size` px.
static void html_icon(void *ctx, HokkaDevToolsPanel icon_id, float x, float y, float size, uint32_t argb) {
    DevToolsMarkup *markup = (DevToolsMarkup *)ctx;
    const char *path = hokka_devtools_icon_path(icon_id);
    if ((argb >> 24) == 0 || size <= 0.0f || !path[0]) return;
    float size_px = roundf(size);
    out_svg_open(markup, roundf(x), roundf(y), size_px, size_px, 16.0f, 1.3f, argb);
    // The path comes from a static table, never from the page: it goes out unescaped.
    out_bytes(markup, path, strlen(path));
    out_svg_close(markup);
}

// measure_text callback: the core's measure, in the family the markup names.
static float html_measure(void *ctx, const char *utf8, size_t len, float size, int weight, int mono) {
    (void)ctx;
    if (!utf8 || len == 0) return 0.0f;
    const char *family = mono ? mono_font_family : ui_font_family;
    return hokka_measure_text_px((const uint8_t *)utf8, (int64_t)len, size, (uint32_t)weight,
                                 (uint8_t)(mono ? 1 : 0), 0, (const uint8_t *)family,
                                 (int64_t)strlen(family));
}

// True if byte `index` of `text` (length `count`) continues a UTF-8 sequence.
static int is_continuation(const char *text, size_t count, size_t index) {
    return index < count && ((unsigned char)text[index] & 0xC0) == 0x80;
}

// Length of the longest UTF-8 prefix of `text` that fits `room` px, without
// trailing spaces (the "…" follows). Binary search over byte offsets.
static size_t fitting_prefix(const char *text, size_t count, float room, float size, int weight, int mono) {
    size_t low = 0, high = count;
    while (low < high) {
        size_t middle = (low + high + 1) / 2;
        while (middle > low && is_continuation(text, count, middle)) middle--;
        if (middle == low) break;
        if (html_measure(NULL, text, middle, size, weight, mono) <= room) low = middle;
        else high = middle - 1;
    }
    while (low > 0 && is_continuation(text, count, low)) low--;
    while (low > 0 && text[low - 1] == ' ') low--;
    return low;
}

// draw_text callback: one line vertically centred in (x, y, width, height),
// cut with "…" when wider, as the native painters' trimming does. Flex
// centres it: the engine's painter ignores half-leading, so line-height cannot.
static void html_text(void *ctx, float x, float y, float width, float height, const char *utf8, size_t len,
                      float size, int weight, int mono, uint32_t argb) {
    DevToolsMarkup *markup = (DevToolsMarkup *)ctx;
    if (!utf8 || len == 0 || width <= 1.0f || height <= 1.0f || (argb >> 24) == 0) return;
    out_bytes(markup, "<div class=\"dtt", 15);
    if (mono) out_bytes(markup, " dtm", 4);
    out_bytes(markup, "\" style=\"", 9);
    out_box(markup, x, y, width, height);
    out_format(markup, "font-size:%.2fpx;", size);
    if (weight != 400) out_format(markup, "font-weight:%d;", weight);
    out_bytes(markup, "color:", 6);
    out_color(markup, argb);
    out_bytes(markup, "\"><span>", 8);
    if (html_measure(NULL, utf8, len, size, weight, mono) <= width + 0.5f) {
        out_text(markup, utf8, len);
    } else {
        float room = width - html_measure(NULL, "\xE2\x80\xA6", 3, size, weight, mono);
        out_text(markup, utf8, fitting_prefix(utf8, len, room, size, weight, mono));
        out_bytes(markup, "\xE2\x80\xA6", 3);
    }
    out_bytes(markup, "</span></div>", 13);
}

// push_clip callback: opens an overflow:hidden box; later boxes are placed
// relative to it. Past MAX_CLIP_DEPTH the clip is skipped, not the content.
static void html_push_clip(void *ctx, float x, float y, float width, float height) {
    DevToolsMarkup *markup = (DevToolsMarkup *)ctx;
    if (markup->clip_depth >= MAX_CLIP_DEPTH) { markup->clip_depth++; return; }
    out_bytes(markup, "<div class=\"dt\" style=\"overflow:hidden;", 39);
    out_box(markup, x, y, width > 0.0f ? width : 0.0f, height > 0.0f ? height : 0.0f);
    out_bytes(markup, "\">", 2);
    markup->clip_depth++;
    markup->origin_x[markup->clip_depth] = x;
    markup->origin_y[markup->clip_depth] = y;
}

// pop_clip callback: closes the innermost clip box; unmatched pops are ignored.
static void html_pop_clip(void *ctx) {
    DevToolsMarkup *markup = (DevToolsMarkup *)ctx;
    if (markup->clip_depth <= 0) return;
    markup->clip_depth--;
    if (markup->clip_depth < MAX_CLIP_DEPTH) out_bytes(markup, "</div>", 6);
}

const char *hokka_devtools_html(HokkaDevToolsUI *ui, const HokkaDevTools *devtools,
                                float width, float height, int dark, size_t *markup_length) {
    if (markup_length) *markup_length = 0;
    if (!ui || !devtools || width <= 0.0f || height <= 0.0f) return NULL;
    DevToolsMarkup *markup = &g_markup;
    markup->length = 0;
    markup->failed = 0;
    markup->clip_depth = 0;
    markup->origin_x[0] = 0.0f;
    markup->origin_y[0] = 0.0f;
    HokkaDevToolsPainter painter = {
        markup, html_fill_rect, html_fill_rounded_rect, html_stroke_rounded_rect, html_line,
        html_text, html_measure, html_push_clip, html_pop_clip,
        SVG_RASTERS_KEPT ? html_icon : NULL,   // NULL: devtools_ui.c draws geometric icons
    };
    hokka_devtools_ui_render(ui, devtools, &painter, width, height, dark);
    while (markup->clip_depth > 0) html_pop_clip(markup);   // a render that left clips open
    if (markup->failed || markup->length == 0) return NULL;
    if (markup_length) *markup_length = markup->length;
    return markup->data;
}
