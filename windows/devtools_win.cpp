// ============================================================================
// windows/devtools_win.cpp — Native Direct2D + DirectWrite DevTools painter
// ============================================================================
//
// WHY
//   Implements the 9 leaf drawing/measurement callbacks of HokkaDevToolsPainter
//   over Direct2D + DirectWrite so Windows renders all 9 DevTools panels, the
//   Console dock, and the Ortam popover with crisp vector icons and ClearType
//   typography matching devtools.py [M:Y5] [M:0.5.2§10b].
//
// WHAT
//   - Resolves Segoe UI Variable Text (fallback Segoe UI) and Cascadia Mono
//     (fallback Consolas) with a fixed-size IDWriteTextFormat cache.
//   - Parses the exact 9 SVG icon paths from devtools.py into D2D geometries.
//   - Implements fill_rect, fill_rounded_rect, stroke_rounded_rect, draw_line,
//     draw_text, measure_text, push_clip, pop_clip, and draw_icon.
//   - Maps palette tokens to Windows High Contrast system colors when active.
//
// WHERE
//   windows/hokka_ui.cpp, windows/main.cpp ──calls──▶ windows/devtools_win.cpp
//
// INVARIANTS
//   - Leaf C++ only: zero Goose exports called from any callback [M:Y8].
//   - Length-safe UTF-8 -> UTF-16 conversion using explicit `len`.
//   - Clip stack depth is tracked so mismatched clips never fault Direct2D.
//
// MONOGRAPH   [M:Y5] [M:Y8] [M:0.5.2§10b] [M:M1c]
// ============================================================================

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <windows.h>
#include <d2d1.h>
#include <d2d1helper.h>
#include <dwrite.h>
#include <wincodec.h>

#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include "devtools_win.h"
#include "hokka_theme.h"

namespace {

enum { kFormatCacheCap = 48 };

struct DtFormatEntry {
    int                size_tenths;
    int                weight;
    int                mono;
    int                wrap;
    IDWriteTextFormat *fmt;
};

// Exact SVG paths from devtools.py (viewBox 0 0 16 16) indexed by HokkaDevToolsPanel.
static const char *const kPanelIconPaths[HOKKA_DT_PANEL_COUNT] = {
    "M2.5 3.5h11v9h-11z M2.5 6h11", // SAYFA
    "M3 4.5l3 3-3 3 M8 11.5h5", // KONSOL
    "M2.5 8a5.5 5.5 0 1 0 11 0a5.5 5.5 0 1 0 -11 0 M2.5 8h11 M8 2.5c-2.4 2-2.4 9 0 11 M8 2.5c2.4 2 2.4 9 0 11", // AG
    "M6 4L2.5 8 6 12 M10 4l3.5 4-3.5 4", // KOD
    "M2.5 8a5.5 5.5 0 1 0 11 0a5.5 5.5 0 1 0 -11 0 M8 5v3l2.2 1.6", // ZAMAN
    "M3.5 5h9v6h-9z M5.5 3v2 M8 3v2 M10.5 3v2 M5.5 11v2 M8 11v2 M10.5 11v2", // BELLEK
    "M2.5 5.2L8 2.6l5.5 2.6L8 7.8z M2.5 8.2L8 10.8l5.5-2.6 M2.5 11.2L8 13.8l5.5-2.6", // SAHNE
    "M8 2.5l5 2v3.4c0 3-2.2 5-5 6-2.8-1-5-3-5-6V4.5z M5.8 8l1.6 1.6 3-3.2", // DENETIM
    "M3 4.6c0-1 2.2-1.8 5-1.8s5 .8 5 1.8v6.8c0 1-2.2 1.8-5 1.8s-5-.8-5-1.8z M3 4.6c0 1 2.2 1.8 5 1.8s5-.8 5-1.8 M3 8c0 1 2.2 1.8 5 1.8s5-.8 5-1.8", // DEPO
};

struct DtRenderCtx {
    HokkaDevToolsWin    *owner;
    ID2D1RenderTarget   *rt;
    ID2D1SolidColorBrush *brush;
    bool                 high_contrast;
    HokkaDevToolsPalette pal;
    int                  clip_depth;
};

// Reads the next floating-point coordinate from an SVG `d` string.
static float parse_svg_num(const char **p, bool *ok) {
    while (**p == ' ' || **p == ',') ++*p;
    char *end = nullptr;
    float v = strtof(*p, &end);
    if (end == *p) *ok = false;
    *p = end;
    return v;
}

// Parses an SVG path `d` string (M/L/H/V/A/C/S/Z) into an ID2D1PathGeometry.
static ID2D1PathGeometry *build_svg_geometry(ID2D1Factory *f, const char *d) {
    if (!f || !d) return nullptr;
    ID2D1PathGeometry *geo = nullptr;
    ID2D1GeometrySink *sink = nullptr;
    if (FAILED(f->CreatePathGeometry(&geo))) return nullptr;
    if (FAILED(geo->Open(&sink))) { geo->Release(); return nullptr; }

    float x = 0, y = 0, x0 = 0, y0 = 0, c2x = 0, c2y = 0;
    bool in_fig = false, ok = true, had_cubic = false;
    char cmd = 0;
    const char *p = d;
    while (ok) {
        while (*p == ' ' || *p == ',') ++p;
        if (!*p) break;
        if (isalpha((unsigned char)*p)) cmd = *p++;
        else if (cmd == 'M') cmd = 'L';
        else if (cmd == 'm') cmd = 'l';
        bool rel = islower((unsigned char)cmd) != 0;
        float ox = rel ? x : 0.0f, oy = rel ? y : 0.0f;
        char k = (char)toupper((unsigned char)cmd);
        bool cubic = false;

        if (k == 'Z') {
            if (in_fig) sink->EndFigure(D2D1_FIGURE_END_CLOSED);
            in_fig = false; x = x0; y = y0;
        } else if (k == 'M') {
            if (in_fig) sink->EndFigure(D2D1_FIGURE_END_OPEN);
            x = x0 = ox + parse_svg_num(&p, &ok);
            y = y0 = oy + parse_svg_num(&p, &ok);
            sink->BeginFigure(D2D1::Point2F(x, y), D2D1_FIGURE_BEGIN_HOLLOW);
            in_fig = true;
        } else if (!in_fig) {
            break;
        } else if (k == 'L' || k == 'H' || k == 'V') {
            if (k != 'V') x = ox + parse_svg_num(&p, &ok);
            if (k != 'H') y = oy + parse_svg_num(&p, &ok);
            sink->AddLine(D2D1::Point2F(x, y));
        } else if (k == 'A') {
            float rx = parse_svg_num(&p, &ok), ry = parse_svg_num(&p, &ok);
            float rot = parse_svg_num(&p, &ok), large = parse_svg_num(&p, &ok);
            float sweep = parse_svg_num(&p, &ok);
            x = ox + parse_svg_num(&p, &ok);
            y = oy + parse_svg_num(&p, &ok);
            sink->AddArc(D2D1::ArcSegment(
                D2D1::Point2F(x, y), D2D1::SizeF(rx, ry), rot,
                sweep != 0.0f ? D2D1_SWEEP_DIRECTION_CLOCKWISE : D2D1_SWEEP_DIRECTION_COUNTER_CLOCKWISE,
                large != 0.0f ? D2D1_ARC_SIZE_LARGE : D2D1_ARC_SIZE_SMALL));
        } else if (k == 'C' || k == 'S') {
            float c1x = had_cubic ? 2.0f * x - c2x : x;
            float c1y = had_cubic ? 2.0f * y - c2y : y;
            if (k == 'C') { c1x = ox + parse_svg_num(&p, &ok); c1y = oy + parse_svg_num(&p, &ok); }
            c2x = ox + parse_svg_num(&p, &ok); c2y = oy + parse_svg_num(&p, &ok);
            x = ox + parse_svg_num(&p, &ok);   y = oy + parse_svg_num(&p, &ok);
            sink->AddBezier(D2D1::BezierSegment(D2D1::Point2F(c1x, c1y), D2D1::Point2F(c2x, c2y),
                                                D2D1::Point2F(x, y)));
            cubic = true;
        } else {
            break;
        }
        had_cubic = cubic;
    }
    if (in_fig) sink->EndFigure(D2D1_FIGURE_END_OPEN);
    HRESULT hr = sink->Close();
    sink->Release();
    if (FAILED(hr)) { geo->Release(); return nullptr; }
    return geo;
}

// Converts 0xAARRGGBB into D2D1_COLOR_F.
static inline D2D1_COLOR_F argb_to_d2d(uint32_t argb) {
    D2D1_COLOR_F c;
    c.a = (float)((argb >> 24) & 0xFFu) / 255.0f;
    c.r = (float)((argb >> 16) & 0xFFu) / 255.0f;
    c.g = (float)((argb >> 8) & 0xFFu) / 255.0f;
    c.b = (float)(argb & 0xFFu) / 255.0f;
    return c;
}

// Resolves `argb` to a D2D1_COLOR_F, mapping translucent/palette colors onto
// opaque Windows system colors when High Contrast mode is enabled [M:I1].
static D2D1_COLOR_F resolve_color(const DtRenderCtx *ctx, uint32_t argb) {
    if (!ctx->high_contrast) return argb_to_d2d(argb);
    const HokkaDevToolsPalette &p = ctx->pal;
    if (argb == p.pane || argb == p.side || argb == p.glass ||
        argb == p.err_bg || argb == p.warn_bg) {
        return hokka_syscolor(COLOR_WINDOW);
    }
    if (argb == p.card || argb == p.field || argb == p.row_on ||
        ((argb & 0x00FFFFFFu) == (p.taze & 0x00FFFFFFu) && (argb >> 24) < 0x80u)) {
        return hokka_syscolor(COLOR_3DFACE);
    }
    if (argb == p.taze)    return hokka_syscolor(COLOR_HIGHLIGHT);
    if (argb == p.on_taze) return hokka_syscolor(COLOR_HIGHLIGHTTEXT);
    if (argb == p.ink || argb == p.soft || argb == p.line ||
        argb == p.bad || argb == p.warn || argb == p.good ||
        argb == p.str || argb == p.num  || argb == p.prop) {
        return hokka_syscolor(COLOR_WINDOWTEXT);
    }
    D2D1_COLOR_F c = argb_to_d2d(argb);
    c.a = (c.a > 0.0f) ? 1.0f : 0.0f;
    return c;
}

// Maps numeric CSS weight (400..700) to DirectWrite font weight.
static DWRITE_FONT_WEIGHT to_dwrite_weight(int weight) {
    if (weight >= 700) return DWRITE_FONT_WEIGHT_BOLD;
    if (weight >= 600) return DWRITE_FONT_WEIGHT_SEMI_BOLD;
    if (weight >= 500) return DWRITE_FONT_WEIGHT_MEDIUM;
    return DWRITE_FONT_WEIGHT_NORMAL;
}

// Converts UTF-8 bytes of explicit length `len` into UTF-16 `out`.
static int utf8_to_utf16_buf(const char *utf8, size_t len, wchar_t *stack_buf,
                             size_t stack_cap, wchar_t **heap_out) {
    *heap_out = nullptr;
    if (!utf8 || len == 0) return 0;
    int need = MultiByteToWideChar(CP_UTF8, 0, utf8, (int)len, nullptr, 0);
    if (need <= 0) return 0;
    if ((size_t)need < stack_cap) {
        int written = MultiByteToWideChar(CP_UTF8, 0, utf8, (int)len, stack_buf, (int)stack_cap - 1);
        stack_buf[written > 0 ? written : 0] = L'\0';
        return written;
    }
    wchar_t *buf = (wchar_t *)malloc(((size_t)need + 1) * sizeof(wchar_t));
    if (!buf) return 0;
    int written = MultiByteToWideChar(CP_UTF8, 0, utf8, (int)len, buf, need);
    buf[written > 0 ? written : 0] = L'\0';
    *heap_out = buf;
    return written;
}

} // namespace

struct HokkaDevToolsWin {
    ID2D1Factory      *d2d;
    IDWriteFactory    *dw;
    wchar_t            ui_family[64];
    wchar_t            mono_family[64];
    DtFormatEntry      formats[kFormatCacheCap];
    int                format_next;
    ID2D1PathGeometry *icons[HOKKA_DT_PANEL_COUNT];
    ID2D1StrokeStyle  *round_stroke;
};

// Returns a cached IDWriteTextFormat for `(size, weight, mono, wrap)`.
static IDWriteTextFormat *get_dt_text_format(HokkaDevToolsWin *w, float size,
                                             int weight, int mono, int wrap) {
    if (!w || !w->dw) return nullptr;
    if (size < 8.0f) size = 8.0f;
    int st = (int)lroundf(size * 10.0f);
    for (int i = 0; i < kFormatCacheCap; i++) {
        const DtFormatEntry &e = w->formats[i];
        if (e.fmt && e.size_tenths == st && e.weight == weight &&
            e.mono == mono && e.wrap == wrap) {
            return e.fmt;
        }
    }
    const wchar_t *fam = mono ? w->mono_family : w->ui_family;
    IDWriteTextFormat *fmt = nullptr;
    HRESULT hr = w->dw->CreateTextFormat(
        fam, nullptr, to_dwrite_weight(weight), DWRITE_FONT_STYLE_NORMAL,
        DWRITE_FONT_STRETCH_NORMAL, (float)st / 10.0f, L"", &fmt);
    if (FAILED(hr) || !fmt) return nullptr;

    fmt->SetWordWrapping(wrap ? DWRITE_WORD_WRAPPING_WRAP : DWRITE_WORD_WRAPPING_NO_WRAP);
    fmt->SetParagraphAlignment(wrap ? DWRITE_PARAGRAPH_ALIGNMENT_NEAR : DWRITE_PARAGRAPH_ALIGNMENT_CENTER);

    DtFormatEntry &slot = w->formats[w->format_next];
    w->format_next = (w->format_next + 1) % kFormatCacheCap;
    if (slot.fmt) slot.fmt->Release();
    slot.size_tenths = st;
    slot.weight = weight;
    slot.mono = mono;
    slot.wrap = wrap;
    slot.fmt = fmt;
    return fmt;
}

// Leaf callback: fills an axis-aligned rectangle (Y8).
static void dt_fill_rect(void *ctx, float x, float y, float w, float h, uint32_t argb) {
    DtRenderCtx *c = (DtRenderCtx *)ctx;
    if (!c || !c->rt || !c->brush || (argb >> 24) == 0 || w <= 0.0f || h <= 0.0f) return;
    c->brush->SetColor(resolve_color(c, argb));
    c->rt->FillRectangle(D2D1::RectF(x, y, x + w, y + h), c->brush);
}

// Leaf callback: fills a rounded rectangle (Y8).
static void dt_fill_rounded_rect(void *ctx, float x, float y, float w, float h,
                                 float r, uint32_t argb) {
    DtRenderCtx *c = (DtRenderCtx *)ctx;
    if (!c || !c->rt || !c->brush || (argb >> 24) == 0 || w <= 0.0f || h <= 0.0f) return;
    c->brush->SetColor(resolve_color(c, argb));
    c->rt->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x, y, x + w, y + h), r, r),
                                c->brush);
}

// Leaf callback: strokes a rounded rectangle (Y8).
static void dt_stroke_rounded_rect(void *ctx, float x, float y, float w, float h,
                                   float r, float stroke_w, uint32_t argb) {
    DtRenderCtx *c = (DtRenderCtx *)ctx;
    if (!c || !c->rt || !c->brush || (argb >> 24) == 0 || w <= 0.0f || h <= 0.0f) return;
    c->brush->SetColor(resolve_color(c, argb));
    c->rt->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x, y, x + w, y + h), r, r),
                                c->brush, stroke_w);
}

// Leaf callback: draws a straight line (Y8).
static void dt_draw_line(void *ctx, float x1, float y1, float x2, float y2,
                         float stroke_w, uint32_t argb) {
    DtRenderCtx *c = (DtRenderCtx *)ctx;
    if (!c || !c->rt || !c->brush || (argb >> 24) == 0) return;
    c->brush->SetColor(resolve_color(c, argb));
    c->rt->DrawLine(D2D1::Point2F(x1, y1), D2D1::Point2F(x2, y2), c->brush, stroke_w);
}

// Leaf callback: draws UTF-8 text inside (x, y, w, h) with DirectWrite (Y8).
static void dt_draw_text(void *ctx, float x, float y, float w, float h,
                         const char *utf8, size_t len, float size, int weight,
                         int mono, uint32_t argb) {
    DtRenderCtx *c = (DtRenderCtx *)ctx;
    if (!c || !c->rt || !c->brush || !c->owner || !utf8 || len == 0 || w <= 1.0f || h <= 1.0f) return;

    wchar_t stack_buf[512];
    wchar_t *heap_buf = nullptr;
    int wlen = utf8_to_utf16_buf(utf8, len, stack_buf, 512, &heap_buf);
    if (wlen <= 0) { free(heap_buf); return; }
    const wchar_t *wstr = heap_buf ? heap_buf : stack_buf;

    // One vertically centred line, like the macOS and Linux painters: the
    // portable UI does its own wrapping (text_wrap) and ellipsis (p_text).
    int wrap = 0;
    IDWriteTextFormat *fmt = get_dt_text_format(c->owner, size, weight, mono, wrap);
    if (fmt) {
        IDWriteTextLayout *layout = nullptr;
        if (SUCCEEDED(c->owner->dw->CreateTextLayout(wstr, (UINT32)wlen, fmt, w, h, &layout)) && layout) {
            if (!wrap) {
                IDWriteInlineObject *trim = nullptr;
                if (SUCCEEDED(c->owner->dw->CreateEllipsisTrimmingSign(fmt, &trim)) && trim) {
                    DWRITE_TRIMMING tr = { DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0 };
                    layout->SetTrimming(&tr, trim);
                    trim->Release();
                }
            }
            c->brush->SetColor(resolve_color(c, argb));
            c->rt->DrawTextLayout(D2D1::Point2F(x, y), layout, c->brush,
                                  D2D1_DRAW_TEXT_OPTIONS_CLIP | D2D1_DRAW_TEXT_OPTIONS_ENABLE_COLOR_FONT);
            layout->Release();
        }
    }
    free(heap_buf);
}

// Leaf callback: measures single-line UTF-8 text advance width with DirectWrite (Y8).
static float dt_measure_text(void *ctx, const char *utf8, size_t len,
                             float size, int weight, int mono) {
    DtRenderCtx *c = (DtRenderCtx *)ctx;
    if (!c || !c->owner || !utf8 || len == 0) return 0.0f;

    wchar_t stack_buf[512];
    wchar_t *heap_buf = nullptr;
    int wlen = utf8_to_utf16_buf(utf8, len, stack_buf, 512, &heap_buf);
    if (wlen <= 0) { free(heap_buf); return 0.0f; }
    const wchar_t *wstr = heap_buf ? heap_buf : stack_buf;

    float out_w = 0.0f;
    IDWriteTextFormat *fmt = get_dt_text_format(c->owner, size, weight, mono, 0);
    if (fmt) {
        IDWriteTextLayout *layout = nullptr;
        if (SUCCEEDED(c->owner->dw->CreateTextLayout(wstr, (UINT32)wlen, fmt, 4096.0f, 256.0f, &layout)) && layout) {
            DWRITE_TEXT_METRICS m = {};
            if (SUCCEEDED(layout->GetMetrics(&m))) out_w = m.widthIncludingTrailingWhitespace;
            layout->Release();
        }
    }
    free(heap_buf);
    return out_w;
}

// Leaf callback: pushes a DPI-aware Direct2D axis-aligned clip rect (Y8).
static void dt_push_clip(void *ctx, float x, float y, float w, float h) {
    DtRenderCtx *c = (DtRenderCtx *)ctx;
    if (!c || !c->rt) return;
    float rw = (w > 0.0f) ? w : 0.0f;
    float rh = (h > 0.0f) ? h : 0.0f;
    c->rt->PushAxisAlignedClip(D2D1::RectF(x, y, x + rw, y + rh),
                               D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    c->clip_depth++;
}

// Leaf callback: pops the top clip rect (Y8).
static void dt_pop_clip(void *ctx) {
    DtRenderCtx *c = (DtRenderCtx *)ctx;
    if (!c || !c->rt || c->clip_depth <= 0) return;
    c->rt->PopAxisAlignedClip();
    c->clip_depth--;
}

// Leaf callback: draws one of the 9 crisp devtools.py SVG panel icons (Y8).
static void dt_draw_icon(void *ctx, HokkaDevToolsPanel icon_id,
                         float x, float y, float size, uint32_t argb) {
    DtRenderCtx *c = (DtRenderCtx *)ctx;
    if (!c || !c->rt || !c->brush || !c->owner) return;
    int idx = (int)icon_id;
    if (idx < 0 || idx >= HOKKA_DT_PANEL_COUNT || !c->owner->icons[idx]) return;

    float s = size / 16.0f;
    D2D1_MATRIX_3X2_F prev;
    c->rt->GetTransform(&prev);
    c->rt->SetTransform(D2D1::Matrix3x2F::Scale(s, s) *
                        D2D1::Matrix3x2F::Translation(x, y) * prev);
    c->brush->SetColor(resolve_color(c, argb));
    c->rt->DrawGeometry(c->owner->icons[idx], c->brush, 1.3f, c->owner->round_stroke);
    c->rt->SetTransform(prev);
}

// Probes system fonts for best Windows 11/10 UI and monospace font families.
static void detect_font_families(HokkaDevToolsWin *w) {
    wcscpy_s(w->ui_family, 64, L"Segoe UI");
    wcscpy_s(w->mono_family, 64, L"Consolas");
    IDWriteFontCollection *sys_fonts = nullptr;
    if (FAILED(w->dw->GetSystemFontCollection(&sys_fonts, FALSE)) || !sys_fonts) return;

    UINT32 idx = 0;
    BOOL exists = FALSE;
    if (SUCCEEDED(sys_fonts->FindFamilyName(L"Segoe UI Variable Text", &idx, &exists)) && exists) {
        wcscpy_s(w->ui_family, 64, L"Segoe UI Variable Text");
    }
    exists = FALSE;
    if (SUCCEEDED(sys_fonts->FindFamilyName(L"Cascadia Mono", &idx, &exists)) && exists) {
        wcscpy_s(w->mono_family, 64, L"Cascadia Mono");
    }
    sys_fonts->Release();
}

// Creates Direct2D/DirectWrite DevTools painter resources.
// Called by   windows/hokka_ui.cpp and detached DevTools window.
// Fails       returns NULL on invalid factories or D2D stroke failure.
HokkaDevToolsWin *hokka_devtools_win_create(ID2D1Factory *d2d, IDWriteFactory *dw) {
    if (!d2d || !dw) return nullptr;
    HokkaDevToolsWin *w = (HokkaDevToolsWin *)calloc(1, sizeof(HokkaDevToolsWin));
    if (!w) return nullptr;
    w->d2d = d2d;
    w->dw = dw;

    detect_font_families(w);

    D2D1_STROKE_STYLE_PROPERTIES sp = D2D1::StrokeStyleProperties(
        D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_LINE_JOIN_ROUND);
    if (FAILED(d2d->CreateStrokeStyle(sp, nullptr, 0, &w->round_stroke))) {
        hokka_devtools_win_destroy(w);
        return nullptr;
    }

    for (int i = 0; i < HOKKA_DT_PANEL_COUNT; i++) {
        w->icons[i] = build_svg_geometry(d2d, kPanelIconPaths[i]);
    }
    return w;
}

// Releases all DirectWrite formats and Direct2D icon geometries.
void hokka_devtools_win_destroy(HokkaDevToolsWin *w) {
    if (!w) return;
    for (int i = 0; i < kFormatCacheCap; i++) {
        if (w->formats[i].fmt) { w->formats[i].fmt->Release(); w->formats[i].fmt = nullptr; }
    }
    for (int i = 0; i < HOKKA_DT_PANEL_COUNT; i++) {
        if (w->icons[i]) { w->icons[i]->Release(); w->icons[i] = nullptr; }
    }
    if (w->round_stroke) { w->round_stroke->Release(); w->round_stroke = nullptr; }
    free(w);
}

// Renders `ui` + `dt` at (origin_x, origin_y) of size (width, height) DIPs onto `rt`.
void hokka_devtools_win_render(HokkaDevToolsWin *w, HokkaDevToolsUI *ui,
                               const HokkaDevTools *dt, ID2D1RenderTarget *rt,
                               float origin_x, float origin_y,
                               float width, float height, int dark) {
    if (!w || !ui || !dt || !rt || width <= 1.0f || height <= 1.0f) return;

    ID2D1SolidColorBrush *brush = nullptr;
    if (FAILED(rt->CreateSolidColorBrush(D2D1::ColorF(0, 0, 0, 1), &brush)) || !brush) return;

    DtRenderCtx ctx = {};
    ctx.owner = w;
    ctx.rt = rt;
    ctx.brush = brush;
    ctx.high_contrast = hokka_win_is_high_contrast();
    ctx.pal = hokka_devtools_palette(dark);
    ctx.clip_depth = 0;

    HokkaDevToolsPainter painter = {};
    painter.ctx                 = &ctx;
    painter.fill_rect           = dt_fill_rect;
    painter.fill_rounded_rect   = dt_fill_rounded_rect;
    painter.stroke_rounded_rect = dt_stroke_rounded_rect;
    painter.draw_line           = dt_draw_line;
    painter.draw_text           = dt_draw_text;
    painter.measure_text        = dt_measure_text;
    painter.push_clip           = dt_push_clip;
    painter.pop_clip            = dt_pop_clip;
    painter.draw_icon           = dt_draw_icon;

    D2D1_MATRIX_3X2_F prev;
    rt->GetTransform(&prev);
    rt->SetTransform(D2D1::Matrix3x2F::Translation(origin_x, origin_y) * prev);
    rt->PushAxisAlignedClip(D2D1::RectF(0.0f, 0.0f, width, height),
                            D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);

    hokka_devtools_ui_render(ui, dt, &painter, width, height, dark);

    while (ctx.clip_depth > 0) {
        rt->PopAxisAlignedClip();
        ctx.clip_depth--;
    }
    rt->PopAxisAlignedClip();
    rt->SetTransform(prev);
    brush->Release();
}

// Renders `ui` + `dt` onto a fresh WIC bitmap and encodes it as a PNG file.
// Returns 0 on success, non-zero on failure.
int hokka_devtools_win_save_png(HokkaDevToolsWin *w, HokkaDevToolsUI *ui,
                                const HokkaDevTools *dt, IWICImagingFactory *wic,
                                ID2D1Factory *d2d, uint32_t width_px, uint32_t height_px,
                                float dpi_scale, int dark, const wchar_t *png_path) {
    if (!w || !ui || !dt || !wic || !d2d || !png_path || width_px < 1 || height_px < 1) return 1;
    if (dpi_scale <= 0.0f) dpi_scale = 1.0f;

    IWICBitmap *wic_bmp = nullptr;
    ID2D1RenderTarget *wic_rt = nullptr;
    IWICStream *stream = nullptr;
    IWICBitmapEncoder *enc = nullptr;
    IWICBitmapFrameEncode *frame = nullptr;
    IPropertyBag2 *props = nullptr;
    int rc = 1;

    if (FAILED(wic->CreateBitmap(width_px, height_px, GUID_WICPixelFormat32bppPBGRA,
                                 WICBitmapCacheOnLoad, &wic_bmp)) || !wic_bmp) {
        goto done;
    }

    {
        D2D1_RENDER_TARGET_PROPERTIES rtp = D2D1::RenderTargetProperties(
            D2D1_RENDER_TARGET_TYPE_DEFAULT,
            D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED),
            96.0f * dpi_scale, 96.0f * dpi_scale);
        if (FAILED(d2d->CreateWicBitmapRenderTarget(wic_bmp, rtp, &wic_rt)) || !wic_rt) goto done;
    }

    wic_rt->BeginDraw();
    wic_rt->Clear(D2D1::ColorF(0, 0, 0, 1));
    hokka_devtools_win_render(w, ui, dt, wic_rt, 0.0f, 0.0f,
                              (float)width_px / dpi_scale, (float)height_px / dpi_scale, dark);
    if (FAILED(wic_rt->EndDraw())) goto done;

    if (FAILED(wic->CreateStream(&stream))) goto done;
    if (FAILED(stream->InitializeFromFilename(png_path, GENERIC_WRITE))) goto done;
    if (FAILED(wic->CreateEncoder(GUID_ContainerFormatPng, nullptr, &enc))) goto done;
    if (FAILED(enc->Initialize(stream, WICBitmapEncoderNoCache))) goto done;
    if (FAILED(enc->CreateNewFrame(&frame, &props))) goto done;
    if (FAILED(frame->Initialize(props))) goto done;
    if (FAILED(frame->SetSize((UINT)width_px, (UINT)height_px))) goto done;
    if (SUCCEEDED(frame->WriteSource(wic_bmp, nullptr)) &&
        SUCCEEDED(frame->Commit()) &&
        SUCCEEDED(enc->Commit())) {
        rc = 0;
    }

done:
    if (frame)   frame->Release();
    if (props)   props->Release();
    if (enc)     enc->Release();
    if (stream)  stream->Release();
    if (wic_rt)  wic_rt->Release();
    if (wic_bmp) wic_bmp->Release();
    return rc;
}
