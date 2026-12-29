// ============================================================================
// src/developer_tools/ui.c — Portable native DevTools UI renderer & input engine
// ============================================================================
//
// WHY
//   Renders the complete DevTools.dc.html specification using leaf drawing
//   callbacks (HokkaDevToolsPainter) and handles clicks, hover, wheel scroll,
//   and keyboard/REPL input identically across Windows, macOS, and Linux [M:Y5].
//
// WHAT
//   - Light & Dark palettes matching devtools.py.
//   - An IDE shell in the manner of VS Code: activity bar on the left (one
//     labelled button per panel, red dot on errors, tooltip with the English
//     name and shortcut), a command centre on top (search / go to @n #r
//     :dosya), a bottom panel (KONSOL / SORUNLAR / AĞ, Ctrl+J), and an accent
//     status bar whose problem counts open SORUNLAR.
//   - Inside it, panels follow DevTools.dc.html metric for metric: panel bar
//     with title, chips and actions, the "Şimdi" next-step card, all 9 Görsel
//     panels, Metin plain-text mode, Ortam popover.
//   - Gezgin: Sayfa, Kod and Depo share one activity button and an explorer
//     tree (KAYNAKLAR · DOM · DEPO) that picks what the right side shows;
//     Ctrl+B or the button again hides the tree. Formats and CLI keep the
//     nine panels.
//   - Kod is an editor for the document and its inline <style>/<script>:
//     click to place the caret, type, select with Shift+arrows or the mouse
//     (drag, Shift+click, double-click word, triple-click line), Ctrl+Z/Y,
//     Ctrl+C/X/V through the host, Ctrl+S asks the host to apply (save the
//     file or override the URL, then reload). Buffers live in devtools_core.
//     Dividers drag-resize the tree, the detail column, the console dock and
//     the side panel itself. The picker (Ctrl+Shift+C), tree rows and HTML
//     source lines highlight the element on the page.
//     Ctrl+F finds, Ctrl+H replaces, Tab/Shift+Tab indent, brackets at the
//     caret are boxed, long lines scroll sideways. External CSS/JS is editable
//     when the host handed over its bytes (hokka_devtools_set_resource).
//     SKIP: one caret only; CSS edits reload the page.
//   - Panels draw from x = 0; a shifted painter (DtShift) and ui->origin_x
//     place them right of the activity bar without touching their code.
//   - Text is wrapped (text_wrap) and ellipsized (p_text) here, so painters
//     only ever draw one centred line and every platform looks the same.
//   - Zero-allocation hit-box table rebuilt each render pass.
//
// WHERE
//   windows/hokka_ui.cpp, macos/ ──calls──▶ host/devtools_ui.c
//
// INVARIANTS
//   - Pure C11, ZERO OS headers, zero VLAs, zero GNU extensions.
//   - Never calls Goose directly [M:Y8]; returns HokkaDevToolsAction to host.
//   - Zero heap allocations during hokka_devtools_ui_render().
//
// MONOGRAPH   [M:Y5] [M:Y8] [M:0.5.2§10b]
// ============================================================================

#include "developer_tools/ui.h"

#include "base/localization/localization.h"
#include "base/localization/tables.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// ----------------------------------------------------------------------------
// Hit-box kinds & layout constants
// ----------------------------------------------------------------------------

enum {
    HIT_NONE = 0,
    HIT_PANEL_TAB,
    HIT_QUERY_PILL,
    HIT_SEG_VIS,
    HIT_SEG_TXT,
    HIT_WIN_MODE,
    HIT_TOGGLE_DOCK,
    HIT_TOGGLE_ORTAM,
    HIT_CHIP,
    HIT_DOM_ROW,
    HIT_NET_ROW,
    HIT_SOURCE_ROW,
    HIT_FRAME_BAR,
    HIT_LEDGER_ROW,
    HIT_SCENE_PRIM,
    HIT_ISSUE_ROW,
    HIT_ISSUE_JUMP,
    HIT_DEPO_CAT,
    HIT_REF_LINK,
    HIT_DOCK_TAB,
    HIT_REPL_INPUT,
    HIT_ACT_BTN,
    HIT_COPY_AGENT,
    HIT_ORTAM_DEVICE,
    HIT_ORTAM_NET,
    HIT_ORTAM_CPU,
    HIT_ORTAM_SCHEME,
    HIT_ORTAM_MOTION,
    HIT_ORTAM_CLOSE,
    HIT_DOM_FOLD,
    HIT_STATUS_PROBLEMS,
    HIT_CODE_AREA,
    HIT_AB_WORKSPACE,
    HIT_WS_SECTION,
    HIT_WS_DOM,
    HIT_WS_RESIZE,
    HIT_FIND_FIELD,
    HIT_FIND_BTN,
    HIT_STORE_EDIT,
    HIT_STORE_DEL,
    HIT_CLEAR_OVERRIDES,
    HIT_SPLIT,
    HIT_DOCK_RESIZE,
    HIT_SIDE_RESIZE,
    HIT_SAHNE_RESIZE,
    HIT_PICK,
    HIT_ASSET_ROW,
    HIT_MENU_BG,
    HIT_MENU_ITEM,
    HIT_PROMPT_BG
};

// Right-click menu: what it was opened on, and its entries.
enum { MT_NONE = 0, MT_SOURCE, MT_ASSET, MT_DOM, MT_CODE, MT_TREE };
enum {
    MI_OPEN, MI_LOCATE, MI_SHOW_SOURCE, MI_COPY, MI_COPY_URL, MI_CUT, MI_PASTE, MI_SELECT_ALL, MI_EXPORT,
    MI_IMPORT, MI_REPLACE, MI_NEW, MI_DELETE, MI_EDIT_TAG, MI_EDIT_TEXT, MI_EDIT_HTML, MI_ADD_CHILD,
    MI_ADD_AFTER, MI_DUPLICATE
};
enum { PR_NONE = 0, PR_TAG, PR_TEXT, PR_CHILD, PR_AFTER, PR_NEWFILE, PR_IMPORT, PR_REPLACE };

enum { FIND_PREV = 0, FIND_NEXT, FIND_CLOSE, FIND_ONE, FIND_ALL };

enum {
    ACT_RECLAIM_MEM    = 1,
    ACT_SCROLL_BENCH   = 2,
    ACT_BLOCK_NET      = 3,
    ACT_REPLAY_NET     = 4,
    ACT_CLEAR_CONSOLE  = 5,
    ACT_COPY_PANEL_TXT = 6,
    ACT_CLEAR_STORAGE  = 7,
    ACT_PRESERVE_LOG   = 8,
    ACT_TOGGLE_NET_REC = 9
};

// Clamps `v` into `[lo, hi]`.
static float clampf(float v, float lo, float hi) {
    return (v < lo) ? lo : (v > hi) ? hi : v;
}

// Case-insensitive ASCII substring search (returns 1 if needle is empty or found).
static int ui_ascii_istr(const char *hay, const char *needle) {
    if (!hay || !needle || !needle[0]) return 1;
    size_t nlen = strlen(needle);
    for (const char *p = hay; *p; p++) {
        size_t i = 0;
        while (i < nlen && p[i]) {
            int a = (unsigned char)p[i];
            int b = (unsigned char)needle[i];
            if (a >= 'A' && a <= 'Z') a += 32;
            if (b >= 'A' && b <= 'Z') b += 32;
            if (a != b) break;
            i++;
        }
        if (i == nlen) return 1;
    }
    return 0;
}

// Formats a byte count as B, KB, or MB into `out`.
static void format_kb_mb(uint64_t bytes, char *out, size_t cap) {
    if (bytes >= 1024ULL * 1024ULL) {
        snprintf(out, cap, "%.1f MB", (double)bytes / (1024.0 * 1024.0));
    } else if (bytes >= 1024ULL) {
        double kb = (double)bytes / 1024.0;
        if (kb < 10.0) snprintf(out, cap, "%.1f KB", kb);
        else snprintf(out, cap, "%.0f KB", kb);
    } else {
        snprintf(out, cap, "%llu B", (unsigned long long)bytes);
    }
}

// ----------------------------------------------------------------------------
// Palettes (exact values from devtools.py)
// ----------------------------------------------------------------------------

// Returns the Light or Dark DevTools palette matching devtools.py.
HokkaDevToolsPalette hokka_devtools_palette(int dark) {
    HokkaDevToolsPalette p;
    if (dark) {
        p.desk    = 0xFF3A4047u;
        p.pane    = 0xFF1A1D22u;
        p.side    = 0xFF1E2227u;
        p.ink     = 0xFFE6E8EAu;
        p.soft    = 0xFF99A0A8u;
        p.line    = 0x1CE6E8EAu;
        p.taze    = 0xFF7C92F7u;
        p.on_taze = 0xFF15181Cu;
        p.card    = 0x0DE6E8EAu;
        p.field   = 0x12E6E8EAu;
        p.row_on  = 0x247C92F7u;
        p.glass   = 0xDB24282Eu;
        p.bad     = 0xFFF97066u;
        p.warn    = 0xFFE3B341u;
        p.good    = 0xFF57C27Au;
        p.err_bg  = 0x14F97066u;
        p.warn_bg = 0x14E3B341u;
        p.str     = 0xFF7CC49Au;
        p.num     = 0xFFD59BE0u;
        p.prop    = 0xFFE3A3D0u;
    } else {
        p.desk    = 0xFFAEB3B8u;
        p.pane    = 0xFFFBFBFCu;
        p.side    = 0xFFEEF0F2u;
        p.ink     = 0xFF16191Du;
        p.soft    = 0xFF5E646Bu;
        p.line    = 0x1A16191Du;
        p.taze    = 0xFF20368Fu;
        p.on_taze = 0xFFFFFFFFu;
        p.card    = 0x0916191Du;
        p.field   = 0x0D16191Du;
        p.row_on  = 0x1420368Fu;
        p.glass   = 0xE0F6F7F8u;
        p.bad     = 0xFFB42318u;
        p.warn    = 0xFF9A6700u;
        p.good    = 0xFF1A7F37u;
        p.err_bg  = 0x0DB42318u;
        p.warn_bg = 0x0F9A6700u;
        p.str     = 0xFF1F6F43u;
        p.num     = 0xFF8A2D7Eu;
        p.prop    = 0xFF8A2D7Eu;
    }
    return p;
}

// ----------------------------------------------------------------------------
// Drawing wrappers & fallback icons
// ----------------------------------------------------------------------------

// Fills an axis-aligned rectangle via the leaf painter.
static void p_rect(const HokkaDevToolsPainter *pt, float x, float y, float w, float h, uint32_t col) {
    if (pt && pt->fill_rect && w > 0.0f && h > 0.0f) pt->fill_rect(pt->ctx, x, y, w, h, col);
}

// Fills a rounded rectangle (falling back to fill_rect when rounded callback is absent).
static void p_rrect(const HokkaDevToolsPainter *pt, float x, float y, float w, float h, float r, uint32_t col) {
    if (!pt || w <= 0.0f || h <= 0.0f) return;
    if (pt->fill_rounded_rect) pt->fill_rounded_rect(pt->ctx, x, y, w, h, r, col);
    else if (pt->fill_rect) pt->fill_rect(pt->ctx, x, y, w, h, col);
}

// Strokes a rounded rectangle border (falling back to 4 lines when absent).
static void p_stroke_rrect(const HokkaDevToolsPainter *pt, float x, float y, float w, float h,
                           float r, float sw, uint32_t col) {
    if (!pt || w <= 0.0f || h <= 0.0f) return;
    if (pt->stroke_rounded_rect) {
        pt->stroke_rounded_rect(pt->ctx, x, y, w, h, r, sw, col);
    } else if (pt->draw_line) {
        pt->draw_line(pt->ctx, x, y, x + w, y, sw, col);
        pt->draw_line(pt->ctx, x + w, y, x + w, y + h, sw, col);
        pt->draw_line(pt->ctx, x + w, y + h, x, y + h, sw, col);
        pt->draw_line(pt->ctx, x, y + h, x, y, sw, col);
    }
}

// Draws a 2D line segment via the leaf painter.
static void p_line(const HokkaDevToolsPainter *pt, float x1, float y1, float x2, float y2,
                   float sw, uint32_t col) {
    if (pt && pt->draw_line) pt->draw_line(pt->ctx, x1, y1, x2, y2, sw, col);
}

// Draws a dashed rectangle outline using `p_line` segments.
static void p_dashed_rect(const HokkaDevToolsPainter *pt, float x, float y, float w, float h, uint32_t col) {
    if (!pt || !pt->draw_line || w <= 2.0f || h <= 2.0f) return;
    const float dash = 4.0f, step = 7.0f;
    for (float dx = 0.0f; dx < w; dx += step) {
        float x1 = x + dx;
        float x2 = (dx + dash < w) ? (x + dx + dash) : (x + w);
        p_line(pt, x1, y, x2, y, 1.0f, col);
        p_line(pt, x1, y + h, x2, y + h, 1.0f, col);
    }
    for (float dy = 0.0f; dy < h; dy += step) {
        float y1 = y + dy;
        float y2 = (dy + dash < h) ? (y + dy + dash) : (y + h);
        p_line(pt, x, y1, x, y2, 1.0f, col);
        p_line(pt, x + w, y1, x + w, y2, 1.0f, col);
    }
}

// Draws one line of UTF-8 text in the box. Text wider than `w` is cut at a
// character boundary and ends in "…", here rather than in the painter, so
// every platform shows the same thing [portable: no painter ellipsis or wrap].
static void p_text(const HokkaDevToolsPainter *pt, float x, float y, float w, float h,
                   const char *txt, float sz, int weight, int mono, uint32_t col) {
    if (!pt || !pt->draw_text || !txt || !txt[0] || w <= 1.0f || h <= 1.0f) return;
    size_t n = strlen(txt);
    if (!pt->measure_text || pt->measure_text(pt->ctx, txt, n, sz, weight, mono) <= w + 0.5f) {
        pt->draw_text(pt->ctx, x, y, w, h, txt, n, sz, weight, mono, col);
        return;
    }
    // 1. Longest prefix that leaves room for "…" (binary search on bytes,
    //    snapped back to a UTF-8 lead byte).
    float room = w - pt->measure_text(pt->ctx, "…", 3, sz, weight, mono);
    size_t lo = 0, hi = n;
    while (lo < hi) {
        size_t mid = (lo + hi + 1) / 2;
        while (mid > lo && ((unsigned char)txt[mid] & 0xC0) == 0x80) mid--;
        if (mid == lo) { hi = lo; break; }
        if (pt->measure_text(pt->ctx, txt, mid, sz, weight, mono) <= room) lo = mid;
        else hi = mid - 1;
    }
    while (lo > 0 && ((unsigned char)txt[lo] & 0xC0) == 0x80) lo--;
    while (lo > 0 && txt[lo - 1] == ' ') lo--;               // no space before the ellipsis
    // 2. Prefix + ellipsis, in a bounded stack buffer.
    char buf[1024];
    if (lo > sizeof(buf) - 4) lo = sizeof(buf) - 4;
    while (lo > 0 && ((unsigned char)txt[lo] & 0xC0) == 0x80) lo--;
    memcpy(buf, txt, lo);
    memcpy(buf + lo, "…", 3);
    pt->draw_text(pt->ctx, x, y, w, h, buf, lo + 3, sz, weight, mono, col);
}

// Measures UTF-8 text advance width (or approximates when measure_text is NULL).
static float p_measure(const HokkaDevToolsPainter *pt, const char *txt, float sz, int weight, int mono) {
    if (!txt || !txt[0]) return 0.0f;
    if (pt && pt->measure_text) return pt->measure_text(pt->ctx, txt, strlen(txt), sz, weight, mono);
    return (float)strlen(txt) * sz * (mono ? 0.60f : 0.54f);
}

// Pushes a clip rectangle onto the painter stack.
static void p_clip(const HokkaDevToolsPainter *pt, float x, float y, float w, float h) {
    if (pt && pt->push_clip) pt->push_clip(pt->ctx, x, y, w, h);
}

// Pops the active clip rectangle from the painter stack.
static void p_unclip(const HokkaDevToolsPainter *pt) {
    if (pt && pt->pop_clip) pt->pop_clip(pt->ctx);
}

// Draws either the host icon callback or a clean geometric vector icon.
static void p_icon(const HokkaDevToolsPainter *pt, HokkaDevToolsPanel id,
                   float x, float y, float sz, uint32_t col) {
    if (!pt) return;
    if (pt->draw_icon) { pt->draw_icon(pt->ctx, id, x, y, sz, col); return; }
    float u = sz / 16.0f;
    switch (id) {
    case HOKKA_DT_PANEL_SAYFA:
        p_stroke_rrect(pt, x + 2.5f * u, y + 3.5f * u, 11 * u, 9 * u, 1.5f * u, 1.2f, col);
        p_line(pt, x + 2.5f * u, y + 6.5f * u, x + 13.5f * u, y + 6.5f * u, 1.1f, col);
        break;
    case HOKKA_DT_PANEL_KONSOL:
        p_line(pt, x + 3 * u, y + 4.5f * u, x + 6 * u, y + 7.5f * u, 1.3f, col);
        p_line(pt, x + 6 * u, y + 7.5f * u, x + 3 * u, y + 10.5f * u, 1.3f, col);
        p_line(pt, x + 8 * u, y + 11.5f * u, x + 13 * u, y + 11.5f * u, 1.3f, col);
        break;
    case HOKKA_DT_PANEL_AG:
        p_stroke_rrect(pt, x + 2.5f * u, y + 2.5f * u, 11 * u, 11 * u, 5.5f * u, 1.2f, col);
        p_line(pt, x + 2.5f * u, y + 8 * u, x + 13.5f * u, y + 8 * u, 1.1f, col);
        p_line(pt, x + 8 * u, y + 2.5f * u, x + 8 * u, y + 13.5f * u, 1.1f, col);
        break;
    case HOKKA_DT_PANEL_KOD:
        p_line(pt, x + 6 * u, y + 4 * u, x + 2.5f * u, y + 8 * u, 1.3f, col);
        p_line(pt, x + 2.5f * u, y + 8 * u, x + 6 * u, y + 12 * u, 1.3f, col);
        p_line(pt, x + 10 * u, y + 4 * u, x + 13.5f * u, y + 8 * u, 1.3f, col);
        p_line(pt, x + 13.5f * u, y + 8 * u, x + 10 * u, y + 12 * u, 1.3f, col);
        break;
    case HOKKA_DT_PANEL_ZAMAN:
        p_stroke_rrect(pt, x + 2.5f * u, y + 2.5f * u, 11 * u, 11 * u, 5.5f * u, 1.2f, col);
        p_line(pt, x + 8 * u, y + 5 * u, x + 8 * u, y + 8 * u, 1.3f, col);
        p_line(pt, x + 8 * u, y + 8 * u, x + 10.5f * u, y + 9.5f * u, 1.3f, col);
        break;
    case HOKKA_DT_PANEL_BELLEK:
        p_stroke_rrect(pt, x + 3.5f * u, y + 5 * u, 9 * u, 6 * u, 1 * u, 1.2f, col);
        p_line(pt, x + 5.5f * u, y + 3 * u, x + 5.5f * u, y + 5 * u, 1.1f, col);
        p_line(pt, x + 8 * u, y + 3 * u, x + 8 * u, y + 5 * u, 1.1f, col);
        p_line(pt, x + 10.5f * u, y + 3 * u, x + 10.5f * u, y + 5 * u, 1.1f, col);
        break;
    case HOKKA_DT_PANEL_SAHNE:
        p_line(pt, x + 2.5f * u, y + 5 * u, x + 8 * u, y + 2.5f * u, 1.2f, col);
        p_line(pt, x + 8 * u, y + 2.5f * u, x + 13.5f * u, y + 5 * u, 1.2f, col);
        p_line(pt, x + 2.5f * u, y + 8.5f * u, x + 8 * u, y + 11 * u, 1.2f, col);
        p_line(pt, x + 8 * u, y + 11 * u, x + 13.5f * u, y + 8.5f * u, 1.2f, col);
        break;
    case HOKKA_DT_PANEL_DENETIM:
        p_stroke_rrect(pt, x + 3 * u, y + 2.5f * u, 10 * u, 11 * u, 3 * u, 1.2f, col);
        p_line(pt, x + 5.8f * u, y + 8 * u, x + 7.4f * u, y + 9.8f * u, 1.3f, col);
        p_line(pt, x + 7.4f * u, y + 9.8f * u, x + 10.5f * u, y + 6.4f * u, 1.3f, col);
        break;
    default: // DEPO
        p_stroke_rrect(pt, x + 3 * u, y + 3 * u, 10 * u, 10 * u, 2 * u, 1.2f, col);
        p_line(pt, x + 3 * u, y + 7 * u, x + 13 * u, y + 7 * u, 1.1f, col);
        p_line(pt, x + 3 * u, y + 10 * u, x + 13 * u, y + 10 * u, 1.1f, col);
        break;
    }
}

// Records a clickable hit rectangle into `ui->hits` for input dispatch.
static void add_hit(HokkaDevToolsUI *ui, float x, float y, float w, float h,
                    int kind, int arg, const char *ref) {
    if (!ui || ui->hit_count >= HOKKA_DT_UI_MAX_HITS || w <= 0.0f || h <= 0.0f) return;
    HokkaDtUiHitBox *hb = &ui->hits[ui->hit_count++];
    hb->x = x + ui->origin_x; hb->y = y; hb->w = w; hb->h = h;   // origin: shifted regions
    hb->kind = kind; hb->arg = arg;
    if (ref && ref[0]) snprintf(hb->ref, sizeof(hb->ref), "%s", ref);
    else hb->ref[0] = '\0';
}

// True if the pointer (last on_mouse_move) is inside the rectangle. Every
// hoverable thing also owns a hit box, so on_mouse_move already asks for the
// redraw that shows it.
static int hovered(const HokkaDevToolsUI *ui, float x, float y, float w, float h) {
    float mx = ui->mouse_x - ui->origin_x;   // region-local, like the caller's x
    return mx >= x && mx < x + w && ui->mouse_y >= y && ui->mouse_y < y + h;
}

// Opaque ARGB colour `t` of the way from `base` to the RGB colour `rgb`.
static uint32_t mix_rgb(uint32_t base, uint32_t rgb, float t) {
    uint32_t out = 0xFF000000u;
    for (int sh = 0; sh <= 16; sh += 8) {
        float b0 = (float)((base >> sh) & 0xFFu), c0 = (float)((rgb >> sh) & 0xFFu);
        out |= (uint32_t)(b0 + (c0 - b0) * t + 0.5f) << sh;
    }
    return out;
}

// Search shortcut label in the platform's own notation.
#if defined(__APPLE__)
#define DT_SEARCH_KEY "⌘K"
#define DT_MOD        "⌘"
#else
#define DT_SEARCH_KEY "Ctrl+K"
#define DT_MOD        "Ctrl+"
#endif

// ----------------------------------------------------------------------------
// UI lifecycle
// ----------------------------------------------------------------------------

// Exact SVG paths from devtools.py (viewBox 0 0 16 16) indexed by HokkaDevToolsPanel.
static const char *const panel_icon_paths[HOKKA_DT_PANEL_COUNT] = {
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

// The 16x16 SVG path data of panel icon `id`, stroked 1.3 wide with round
// caps and joins; "" for an unknown id.
const char *hokka_devtools_icon_path(HokkaDevToolsPanel id) {
    if ((int)id < 0 || (int)id >= HOKKA_DT_PANEL_COUNT) return "";
    return panel_icon_paths[id];
}

// Initializes UI state to defaults (Sayfa, Görsel, Yan mode).
void hokka_devtools_ui_init(HokkaDevToolsUI *ui) {
    if (!ui) return;
    memset(ui, 0, sizeof(*ui));
    ui->panel = HOKKA_DT_PANEL_SAYFA;
    ui->ws_last = HOKKA_DT_PANEL_SAYFA;
    ui->window_mode = HOKKA_DT_WIN_SIDE;
    ui->hover_idx = -1;
    ui->pick_node = -1;
    ui->pin_node = -1;
    ui->mouse_x = -1.0f;   // no hover until the pointer enters
    ui->mouse_y = -1.0f;
}

// ----------------------------------------------------------------------------
// Design tokens (DevTools.dc.html) and shared pieces
// ----------------------------------------------------------------------------
//
// Every size below is read from the design's CSS so all shells (Win32,
// macOS, Linux) draw the same thing. Shells draw single lines only; wrapping
// and ellipsis live here.

#define DT_TOP_H     38.0f   // .top: command centre + tools
#define DT_AB_W      48.0f   // .act: activity bar
#define DT_BAR_H     44.0f   // .bar (40px) + padding-top 4
#define DT_STATUS_H  22.0f   // .status (accent, VS Code style)
#define DT_ROW_H     24.0f   // .row min-height
#define DT_PAD       14.0f   // horizontal padding of rows and panes

static const uint32_t DT_GLASS_BG = 0x47FFFFFFu;   // .btn/.tb: #fff 28%
static const uint32_t DT_GLASS_BD = 0x66FFFFFFu;   // .btn/.tb/.seg border: #fff 40%
static const uint32_t DT_TEAL     = 0xFF2E9E8Fu;   // images, upload, GPU
static const uint32_t DT_VIOLET   = 0xFF8E6CD8u;   // layout

// Group labels as the design prints them (uppercase, letter-spaced).

// `argb` with its alpha replaced by `a` (0..255).
static uint32_t with_alpha(uint32_t argb, uint32_t a) { return (argb & 0x00FFFFFFu) | (a << 24); }

// Row hover tint: ink at 4%.
static uint32_t hover_bg(const HokkaDevToolsPalette *c) { return with_alpha(c->ink, 0x0A); }

// Section heading colour: ink at 55% opacity (.h).
static uint32_t head_col(const HokkaDevToolsPalette *c) { return with_alpha(c->ink, 0x8C); }

// Draws `txt` at *x (clipped at xmax) and advances *x by its width + `gap`.
static void run(const HokkaDevToolsPainter *pt, float *x, float xmax, float y, float h,
                const char *txt, float sz, int weight, int mono, uint32_t col, float gap) {
    if (!txt || !txt[0] || *x >= xmax) return;
    float tw = p_measure(pt, txt, sz, weight, mono);
    p_text(pt, *x, y, xmax - *x, h, txt, sz, weight, mono, col);
    *x += tw + gap;
}

// Draws `txt` right-aligned so it ends at `right`.
static void text_right(const HokkaDevToolsPainter *pt, float right, float y, float maxw, float h,
                       const char *txt, float sz, int weight, int mono, uint32_t col) {
    float tw = p_measure(pt, txt, sz, weight, mono);
    if (tw > maxw) tw = maxw;
    p_text(pt, right - tw, y, tw + 1.0f, h, txt, sz, weight, mono, col);
}

// Word-wraps `txt` into lines of height `lh` within width `w`, at most
// `max_lines` (the last line is ellipsized). Returns the height used.
static float text_wrap(const HokkaDevToolsPainter *pt, float x, float y, float w, float lh,
                       const char *txt, float sz, int weight, int mono, uint32_t col, int max_lines) {
    if (!txt || !txt[0]) return 0.0f;
    char line[512];
    size_t ll = 0;
    int lines = 0;
    const char *p = txt;
    while (*p && lines < max_lines) {
        const char *ws = p;
        while (*p && *p != ' ') p++;
        size_t wl = (size_t)(p - ws);
        char cand[512];
        if (ll + wl + 2 >= sizeof(cand)) wl = sizeof(cand) - ll - 2;
        memcpy(cand, line, ll);
        size_t cl = ll;
        if (cl) cand[cl++] = ' ';
        memcpy(cand + cl, ws, wl);
        cl += wl;
        cand[cl] = '\0';
        if (ll && p_measure(pt, cand, sz, weight, mono) > w && lines + 1 < max_lines) {
            line[ll] = '\0';
            p_text(pt, x, y + lh * (float)lines, w, lh, line, sz, weight, mono, col);
            lines++;
            memcpy(line, ws, wl);
            ll = wl;
        } else {
            memcpy(line, cand, cl);
            ll = cl;
        }
        while (*p == ' ') p++;
    }
    if (ll && lines < max_lines) {
        if (*p && ll + 1 < sizeof(line)) {           // ran out of lines: keep the rest on the last one
            size_t rest = strlen(p);
            if (ll + 1 + rest >= sizeof(line)) rest = sizeof(line) - ll - 2;
            line[ll++] = ' ';
            memcpy(line + ll, p, rest);
            ll += rest;
        }
        line[ll] = '\0';
        p_text(pt, x, y + lh * (float)lines, w, lh, line, sz, weight, mono, col);
        lines++;
    }
    return lh * (float)lines;
}

// Wraps text that has no spaces (URLs, paths) at any character, like CSS
// `word-break: break-all`, into at most `max_lines` lines; the last line
// ellipsizes. Returns the height used.
static float text_wrap_chars(const HokkaDevToolsPainter *pt, float x, float y, float w, float lh,
                             const char *txt, float sz, int weight, int mono, uint32_t col, int max_lines) {
    if (!txt || !txt[0]) return 0.0f;
    int lines = 0;
    const char *p = txt;
    while (*p && lines < max_lines) {
        size_t n = strlen(p), take = n;
        if (lines + 1 < max_lines && pt->measure_text) {
            // Longest UTF-8-safe prefix that fits (binary search on bytes).
            size_t lo = 1, hi = n;
            while (lo < hi) {
                size_t mid = (lo + hi + 1) / 2;
                while (mid > lo && ((unsigned char)p[mid] & 0xC0) == 0x80) mid--;
                if (mid == lo) break;
                if (pt->measure_text(pt->ctx, p, mid, sz, weight, mono) <= w) lo = mid;
                else hi = mid - 1;
            }
            while (lo < n && ((unsigned char)p[lo] & 0xC0) == 0x80) lo++;
            take = lo;
        }
        char buf[512];
        size_t k = take < sizeof(buf) - 1 ? take : sizeof(buf) - 1;
        memcpy(buf, p, k);
        buf[k] = '\0';
        p_text(pt, x, y + lh * (float)lines, w, lh, buf, sz, weight, mono, col);
        lines++;
        p += take;
    }
    return lh * (float)lines;
}

// Dashed horizontal line from x1 to x2.
static void p_dashed_hline(const HokkaDevToolsPainter *pt, float x1, float x2, float y, uint32_t col) {
    for (float x = x1; x < x2; x += 7.0f) p_line(pt, x, y, (x + 4.0f < x2) ? x + 4.0f : x2, y, 1.0f, col);
}

// Section heading (.h): 18px above, uppercase 10.5px bold at 55% ink, 8px below.
static void sec(const HokkaDevToolsPainter *pt, const HokkaDevToolsPalette *c,
                float x, float *y, float w, const char *label) {
    *y += 16.0f;
    p_text(pt, x, *y, w, 14.0f, label, 10.5f, 700, 0, head_col(c));
    *y += 22.0f;
}

// One .kv row: soft key in a 112px column, value beside it (wraps to 3 lines).
static void kv(const HokkaDevToolsPainter *pt, const HokkaDevToolsPalette *c,
               float x, float *y, float w, const char *key, const char *val, int mono, uint32_t col) {
    float kw = (w < 260.0f) ? 88.0f : 112.0f;
    p_text(pt, x, *y, kw, 18.0f, key, 12.0f, 400, 0, c->soft);
    float hgt = text_wrap(pt, x + kw + 10.0f, *y, w - kw - 10.0f, 18.0f,
                          (val && val[0]) ? val : "—", mono ? 11.5f : 12.0f, 500, mono, col, 3);
    *y += (hgt > 18.0f ? hgt : 18.0f) + 5.0f;
}

// Background for a list row: selected (.row.on: tinted, rounded, 2px accent
// edge) or hovered (ink 4%).
static void row_bg(const HokkaDevToolsUI *ui, const HokkaDevToolsPainter *pt,
                   const HokkaDevToolsPalette *c, float x, float y, float w, float h, int on) {
    if (on) {
        p_rrect(pt, x, y, w, h, 8.0f, c->row_on);
        p_rrect(pt, x, y + 3.0f, 2.5f, h - 6.0f, 1.25f, c->taze);
    } else if (hovered(ui, x, y, w, h)) {
        p_rrect(pt, x, y, w, h, 8.0f, hover_bg(c));
    }
}

// .btn: 26px glass button, or filled accent when `pri`. Flows left to right
// from *x and wraps to a new line at xmax (back to x0).
static void btn(HokkaDevToolsUI *ui, const HokkaDevToolsPainter *pt, const HokkaDevToolsPalette *c,
                float *x, float *y, float x0, float xmax, const char *label, int pri,
                int hit_kind, int arg, const char *ref, uint32_t fg) {
    const float bh = 26.0f;
    float bw = p_measure(pt, label, 12.0f, 500, 0) + 20.0f;
    if (*x + bw > xmax && *x > x0) { *x = x0; *y += bh + 6.0f; }
    int hot = hovered(ui, *x, *y, bw, bh);
    if (pri) {
        p_rrect(pt, *x, *y, bw, bh, 6.0f, c->taze);
        if (hot) p_rrect(pt, *x, *y, bw, bh, 6.0f, 0x14FFFFFFu);
    } else {
        p_rrect(pt, *x, *y, bw, bh, 6.0f, DT_GLASS_BG);
        if (hot) p_rrect(pt, *x, *y, bw, bh, 6.0f, with_alpha(c->ink, 0x12));
        p_stroke_rrect(pt, *x, *y, bw, bh, 6.0f, 1.0f, DT_GLASS_BD);
    }
    p_text(pt, *x + 10.0f, *y, bw - 20.0f, bh, label, 12.0f, 500, 0, pri ? c->on_taze : fg);
    add_hit(ui, *x, *y, bw, bh, hit_kind, arg, ref);
    *x += bw + 6.0f;
}

// .seg: segmented control at (x, y) with `n` buttons; button i is "on" when
// i == on. Registers hit_kind with args[i]. Returns its width.
static float seg(HokkaDevToolsUI *ui, const HokkaDevToolsPainter *pt, const HokkaDevToolsPalette *c,
                 float x, float y, float h, const char *const *labels, int n, int on,
                 int hit_kind, const int *args) {
    float bw[8], tot = 4.0f;
    for (int i = 0; i < n && i < 8; i++) {
        bw[i] = p_measure(pt, labels[i], 12.0f, 500, 0) + 20.0f;
        tot += bw[i];
    }
    p_rrect(pt, x, y, tot, h, 7.0f, with_alpha(c->ink, 0x0F));
    p_stroke_rrect(pt, x, y, tot, h, 7.0f, 1.0f, with_alpha(DT_GLASS_BD, 0x40));
    float bx = x + 2.0f;
    for (int i = 0; i < n && i < 8; i++) {
        int is_on = (i == on);
        if (is_on) p_rrect(pt, bx, y + 2.0f, bw[i], h - 4.0f, 5.0f, c->pane);
        else if (hovered(ui, bx, y, bw[i], h)) p_rrect(pt, bx, y + 2.0f, bw[i], h - 4.0f, 5.0f, hover_bg(c));
        p_text(pt, bx + 10.0f, y + 2.0f, bw[i] - 20.0f, h - 4.0f, labels[i], 12.0f, 500, 0,
               is_on ? c->ink : c->soft);
        add_hit(ui, bx, y, bw[i], h, hit_kind, args ? args[i] : i, NULL);
        bx += bw[i];
    }
    return tot;
}

// Formats a millisecond figure the way the design writes it ("412 ms", "0.98 sn").
static void fmt_ms(double ms, char *out, size_t cap) {
    if (ms >= 1000.0) snprintf(out, cap, "%.2f sn", ms / 1000.0);
    else if (ms >= 10.0) snprintf(out, cap, "%.0f ms", ms);
    else snprintf(out, cap, "%.1f ms", ms);
}

// ----------------------------------------------------------------------------
// Top strip (.top 38px): command centre + tools; activity bar; tooltip
// ----------------------------------------------------------------------------

// Formats the badge text and severity flag for panel tab `p`.
static void panel_badge(const HokkaDevTools *dt, HokkaDevToolsPanel p,
                        char *out, size_t cap, int *out_bad) {
    out[0] = '\0';
    *out_bad = 0;
    switch (p) {
    case HOKKA_DT_PANEL_KONSOL: {
        uint32_t errs = 0;
        for (uint32_t i = 0; i < dt->log_count; i++) if (dt->logs[i].level == HOKKA_DT_LOG_ERROR) errs++;
        if (errs > 0) { snprintf(out, cap, "%u", errs); *out_bad = 1; }
        else if (dt->log_count > 0) snprintf(out, cap, "%u", dt->log_count);
        break;
    }
    case HOKKA_DT_PANEL_AG:
        if (dt->net_count > 0) snprintf(out, cap, "%u", dt->net_count);
        break;
    case HOKKA_DT_PANEL_BELLEK:
        if (dt->total_mem_bytes > 0) {
            snprintf(out, cap, "%.0fM", (double)dt->total_mem_bytes / (1024.0 * 1024.0));
        }
        break;
    case HOKKA_DT_PANEL_SAHNE:
        if (dt->scene_count > 0) snprintf(out, cap, "%u", dt->scene_count);
        break;
    case HOKKA_DT_PANEL_DENETIM:
        if (dt->issue_count > 0) {
            snprintf(out, cap, "%u", dt->issue_count);
            for (uint32_t i = 0; i < dt->issue_count; i++) {
                if (dt->issues[i].kind == HOKKA_DT_ISSUE_ERROR) { *out_bad = 1; break; }
            }
        }
        break;
    default: break;
    }
}


// ----------------------------------------------------------------------------
// Shifted painter: draws a region at an x offset without touching its code
// ----------------------------------------------------------------------------

// A painter that forwards to `base` with every x moved right by `dx`. Lets
// the panels keep drawing from x = 0 while the activity bar sits to their
// left. Lives on the stack for one render pass (no heap).
typedef struct {
    const HokkaDevToolsPainter *base;
    float                       dx;
} DtShift;

// Shifted fill_rect.
static void sh_fill_rect(void *ctx, float x, float y, float w, float h, uint32_t argb) {
    const DtShift *s = (const DtShift *)ctx;
    s->base->fill_rect(s->base->ctx, x + s->dx, y, w, h, argb);
}

// Shifted fill_rounded_rect.
static void sh_fill_rrect(void *ctx, float x, float y, float w, float h, float r, uint32_t argb) {
    const DtShift *s = (const DtShift *)ctx;
    s->base->fill_rounded_rect(s->base->ctx, x + s->dx, y, w, h, r, argb);
}

// Shifted stroke_rounded_rect.
static void sh_stroke_rrect(void *ctx, float x, float y, float w, float h, float r, float sw, uint32_t argb) {
    const DtShift *s = (const DtShift *)ctx;
    s->base->stroke_rounded_rect(s->base->ctx, x + s->dx, y, w, h, r, sw, argb);
}

// Shifted draw_line.
static void sh_line(void *ctx, float x1, float y1, float x2, float y2, float sw, uint32_t argb) {
    const DtShift *s = (const DtShift *)ctx;
    s->base->draw_line(s->base->ctx, x1 + s->dx, y1, x2 + s->dx, y2, sw, argb);
}

// Shifted draw_text.
static void sh_text(void *ctx, float x, float y, float w, float h, const char *utf8, size_t len,
                    float size, int weight, int mono, uint32_t argb) {
    const DtShift *s = (const DtShift *)ctx;
    s->base->draw_text(s->base->ctx, x + s->dx, y, w, h, utf8, len, size, weight, mono, argb);
}

// measure_text is position-free: forwarded as is.
static float sh_measure(void *ctx, const char *utf8, size_t len, float size, int weight, int mono) {
    const DtShift *s = (const DtShift *)ctx;
    return s->base->measure_text(s->base->ctx, utf8, len, size, weight, mono);
}

// Shifted push_clip.
static void sh_clip(void *ctx, float x, float y, float w, float h) {
    const DtShift *s = (const DtShift *)ctx;
    s->base->push_clip(s->base->ctx, x + s->dx, y, w, h);
}

// pop_clip has no geometry: forwarded as is.
static void sh_unclip(void *ctx) {
    const DtShift *s = (const DtShift *)ctx;
    s->base->pop_clip(s->base->ctx);
}

// Shifted draw_icon.
static void sh_icon(void *ctx, HokkaDevToolsPanel id, float x, float y, float size, uint32_t argb) {
    const DtShift *s = (const DtShift *)ctx;
    s->base->draw_icon(s->base->ctx, id, x + s->dx, y, size, argb);
}

// Builds `out`, a painter that draws through `base` moved right by `sh->dx`.
// Callbacks the base lacks stay NULL, so the p_* fallbacks still apply.
static void make_shifted(HokkaDevToolsPainter *out, DtShift *sh, const HokkaDevToolsPainter *base) {
    memset(out, 0, sizeof(*out));
    sh->base = base;
    out->ctx = sh;
    if (base->fill_rect)           out->fill_rect = sh_fill_rect;
    if (base->fill_rounded_rect)   out->fill_rounded_rect = sh_fill_rrect;
    if (base->stroke_rounded_rect) out->stroke_rounded_rect = sh_stroke_rrect;
    if (base->draw_line)           out->draw_line = sh_line;
    if (base->draw_text)           out->draw_text = sh_text;
    if (base->measure_text)        out->measure_text = sh_measure;
    if (base->push_clip)           out->push_clip = sh_clip;
    if (base->pop_clip)            out->pop_clip = sh_unclip;
    if (base->draw_icon)           out->draw_icon = sh_icon;
}

// ----------------------------------------------------------------------------
// Activity bar (left, VS Code style): Gezgin + one button per other panel
// ----------------------------------------------------------------------------
//
// Sayfa, Kod and Depo are one workspace ("Gezgin"): a single activity button
// and an explorer tree that switches between them. The panels themselves,
// their text/JSON formats and the CLI stay separate.

// Activity slots top to bottom. HOKKA_DT_PANEL_SAYFA stands for Gezgin.
static const HokkaDevToolsPanel k_ab_slots[] = {
    HOKKA_DT_PANEL_SAYFA, HOKKA_DT_PANEL_KONSOL, HOKKA_DT_PANEL_AG,
    HOKKA_DT_PANEL_ZAMAN, HOKKA_DT_PANEL_BELLEK, HOKKA_DT_PANEL_SAHNE,
    HOKKA_DT_PANEL_DENETIM
};
#define DT_AB_SLOTS ((int)(sizeof(k_ab_slots) / sizeof(k_ab_slots[0])))

// True for the panels shown inside the Gezgin workspace.
static int is_workspace(HokkaDevToolsPanel p) {
    return p == HOKKA_DT_PANEL_SAYFA || p == HOKKA_DT_PANEL_KOD || p == HOKKA_DT_PANEL_DEPO;
}

// Activity-bar geometry for the current height: labelled 44px buttons when
// they fit, icon-only 36px buttons when the window is short.
typedef struct {
    float btn_h;    // button height
    float step;     // button height + gap
    int   labels;   // small name under each icon
} DtAbLayout;

// Picks the activity-bar layout for the band [top, bottom].
static DtAbLayout ab_layout(float top, float bottom) {
    DtAbLayout l = { 44.0f, 46.0f, 1 };
    float need = 8.0f + (float)DT_AB_SLOTS * l.step + 2.0f * 11.0f;
    if (bottom - top < need) { l.btn_h = 36.0f; l.step = 39.0f; l.labels = 0; }
    return l;
}

// Top y of activity slot `i` (group separators add 11px each).
static float ab_slot_y(DtAbLayout l, float top, int i) {
    float y = top + 6.0f;
    HokkaDevToolsGroup prev = hokka_devtools_panel_group(k_ab_slots[0]);
    for (int k = 0; k < i; k++) {
        y += l.step;
        HokkaDevToolsGroup g = hokka_devtools_panel_group(k_ab_slots[k + 1]);
        if (g != prev) { y += 11.0f; prev = g; }
    }
    return y;
}

// True if panel `p` has an error worth a red dot on its button.
static int panel_has_error(const HokkaDevTools *dt, HokkaDevToolsPanel p) {
    char badge[24];
    int bad = 0;
    panel_badge(dt, p, badge, sizeof(badge), &bad);
    return bad;
}

// Name and English subtitle of activity slot `i`.
static const char *ab_name(int i) {
    return k_ab_slots[i] == HOKKA_DT_PANEL_SAYFA ? "Gezgin" : hokka_devtools_panel_name(k_ab_slots[i]);
}
static const char *ab_en(int i) {
    return k_ab_slots[i] == HOKKA_DT_PANEL_SAYFA ? "Explorer · Elements · Sources · Storage"
                                                 : hokka_devtools_panel_en(k_ab_slots[i]);
}

// True if slot `i` is the one showing now.
static int ab_slot_on(const HokkaDevToolsUI *ui, int i) {
    return k_ab_slots[i] == HOKKA_DT_PANEL_SAYFA ? is_workspace(ui->panel) : ui->panel == k_ab_slots[i];
}

// Renders the activity bar in [0, DT_AB_W] x [top, bottom].
static void render_activity_bar(HokkaDevToolsUI *ui, const HokkaDevTools *dt,
                                const HokkaDevToolsPainter *pt, const HokkaDevToolsPalette *c,
                                float top, float bottom) {
    p_rect(pt, 0, top, DT_AB_W, bottom - top, c->side);
    p_line(pt, DT_AB_W - 0.5f, top, DT_AB_W - 0.5f, bottom, 1.0f, c->line);
    DtAbLayout l = ab_layout(top, bottom);
    const float bx = (DT_AB_W - 40.0f) * 0.5f, bw = 40.0f;
    HokkaDevToolsGroup prev = hokka_devtools_panel_group(k_ab_slots[0]);
    for (int i = 0; i < DT_AB_SLOTS; i++) {
        HokkaDevToolsPanel pid = k_ab_slots[i];
        float y = ab_slot_y(l, top, i);
        HokkaDevToolsGroup g = hokka_devtools_panel_group(pid);
        if (g != prev) {                                  // .ab-sep between groups
            p_line(pt, DT_AB_W * 0.5f - 11.0f, y - 6.0f, DT_AB_W * 0.5f + 11.0f, y - 6.0f, 1.0f, c->line);
            prev = g;
        }
        if (y + l.btn_h > bottom) break;                  // too short: drop the tail
        int on = ab_slot_on(ui, i);
        int hot = hovered(ui, bx, y, bw, l.btn_h);
        int ws = (pid == HOKKA_DT_PANEL_SAYFA);

        // 1. State: accent edge + tint when active, ink 5% on hover.
        if (on) {
            p_rrect(pt, bx, y, bw, l.btn_h, 7.0f, c->row_on);
            p_rrect(pt, 0, y + 7.0f, 2.0f, l.btn_h - 14.0f, 1.0f, c->taze);
        } else if (hot) {
            p_rrect(pt, bx, y, bw, l.btn_h, 7.0f, hover_bg(c));
        }
        uint32_t fg = on ? c->ink : (hot ? c->ink : c->soft);

        // 2. Icon, then the name under it when there is room.
        float isz = l.labels ? 17.0f : 18.0f;
        float iy = l.labels ? y + 6.0f : y + (l.btn_h - isz) * 0.5f;
        p_icon(pt, pid, (DT_AB_W - isz) * 0.5f, iy, isz, on ? c->taze : fg);
        if (l.labels) {
            const char *name = ab_name(i);
            float nw = p_measure(pt, name, 9.5f, on ? 600 : 500, 0);
            if (nw > bw) nw = bw;
            p_text(pt, (DT_AB_W - nw) * 0.5f, y + 25.0f, nw + 1.0f, 14.0f, name, 9.5f, on ? 600 : 500, 0, fg);
        }

        // 3. Red dot when the panel (or, for Gezgin, any of its three) has errors.
        int err = ws ? (panel_has_error(dt, HOKKA_DT_PANEL_SAYFA) || panel_has_error(dt, HOKKA_DT_PANEL_KOD) ||
                        panel_has_error(dt, HOKKA_DT_PANEL_DEPO))
                     : panel_has_error(dt, pid);
        if (err) p_rrect(pt, DT_AB_W * 0.5f + 6.0f, y + 4.0f, 6.0f, 6.0f, 3.0f, c->bad);
        add_hit(ui, bx, y, bw, l.btn_h, ws ? HIT_AB_WORKSPACE : HIT_PANEL_TAB, (int)pid, NULL);
    }
}

// Draws the tooltip of the hovered activity button: name, English
// equivalent, shortcut. Drawn last so it sits over the panel.
static void render_activity_tip(const HokkaDevToolsUI *ui, const HokkaDevTools *dt,
                                const HokkaDevToolsPainter *pt, const HokkaDevToolsPalette *c,
                                float top, float bottom, float w) {
    (void)dt;
    if (ui->mouse_x < 0.0f || ui->mouse_x >= DT_AB_W) return;
    DtAbLayout l = ab_layout(top, bottom);
    for (int i = 0; i < DT_AB_SLOTS; i++) {
        float y = ab_slot_y(l, top, i);
        if (y + l.btn_h > bottom) break;
        if (ui->mouse_y < y || ui->mouse_y >= y + l.btn_h) continue;
        const char *name = ab_name(i), *en = ab_en(i);
        char key[24];
        snprintf(key, sizeof(key), DT_MOD "%d", i + 1);
        float nw = p_measure(pt, name, 12.0f, 600, 0), ew = p_measure(pt, en, 11.5f, 400, 0);
        float kw = p_measure(pt, key, 11.0f, 500, 0);
        float tw = 12.0f + nw + 8.0f + ew + 12.0f + kw + 12.0f;
        float tx = DT_AB_W + 6.0f, ty = y + (l.btn_h - 28.0f) * 0.5f;
        if (tx + tw > w - 6.0f) tw = w - 6.0f - tx;
        p_rrect(pt, tx, ty, tw, 28.0f, 7.0f, c->side);
        p_rrect(pt, tx, ty, tw, 28.0f, 7.0f, with_alpha(c->ink, 0x0A));
        p_stroke_rrect(pt, tx, ty, tw, 28.0f, 7.0f, 1.0f, with_alpha(c->ink, 0x26));
        float x = tx + 12.0f, xmax = tx + tw - 12.0f - kw - 12.0f;
        run(pt, &x, xmax, ty, 28.0f, name, 12.0f, 600, 0, c->ink, 8.0f);
        run(pt, &x, xmax, ty, 28.0f, en, 11.5f, 400, 0, c->soft, 0.0f);
        p_text(pt, tx + tw - 12.0f - kw, ty, kw + 1.0f, 28.0f, key, 11.0f, 500, 0, c->soft);
        return;
    }
}

// Switches to activity slot `slot` (Ctrl+1.., activity clicks). Gezgin
// returns to the workspace panel used last; when already there it shows or
// hides the explorer, like VS Code's Explorer button.
static void ab_activate(HokkaDevToolsUI *ui, HokkaDevToolsPanel slot) {
    HokkaDevToolsPanel next = slot;
    if (slot == HOKKA_DT_PANEL_SAYFA) {
        if (is_workspace(ui->panel)) { ui->ws_hidden = !ui->ws_hidden; return; }
        next = is_workspace(ui->ws_last) ? ui->ws_last : HOKKA_DT_PANEL_SAYFA;
        ui->ws_hidden = 0;
    }
    if (next != ui->panel) { ui->scroll_left = 0.0f; ui->scroll_right = 0.0f; }
    ui->panel = next;
}


// .tb: 24px glass toggle button ending at *rx; moves *rx left past it.
static void tool_btn(HokkaDevToolsUI *ui, const HokkaDevToolsPainter *pt, const HokkaDevToolsPalette *c,
                     float *rx, float y, const char *label, int on, int hit_kind) {
    const float bh = 24.0f;
    float bw = p_measure(pt, label, 12.0f, 500, 0) + 20.0f;
    *rx -= bw;
    if (on) {
        p_rrect(pt, *rx, y, bw, bh, 6.0f, c->row_on);
    } else {
        p_rrect(pt, *rx, y, bw, bh, 6.0f, DT_GLASS_BG);
        if (hovered(ui, *rx, y, bw, bh)) p_rrect(pt, *rx, y, bw, bh, 6.0f, with_alpha(c->ink, 0x12));
        p_stroke_rrect(pt, *rx, y, bw, bh, 6.0f, 1.0f, DT_GLASS_BD);
    }
    p_text(pt, *rx + 10.0f, y, bw - 20.0f, bh, label, 12.0f, 500, 0, on ? c->taze : c->ink);
    add_hit(ui, *rx, y, bw, bh, hit_kind, 0, NULL);
    *rx -= 6.0f;
}

// Renders the tools (.tools): search, Görsel|Metin, Yan|Pencere|Tam ekran,
// Konsol, Ortam, right-aligned in [x0, w] on the band [y, y + h].
// Returns the left edge of what it drew.
static float render_top_tools(HokkaDevToolsUI *ui, const HokkaDevTools *dt,
                              const HokkaDevToolsPainter *pt, const HokkaDevToolsPalette *c,
                              float x0, float w, float y, float h, int own_row) {
    float by = y + (h - 24.0f) * 0.5f;
    float rx = w - 8.0f;

    char ortam_lbl[32];
    if (dt->ortam.ortam_override_count > 0) snprintf(ortam_lbl, sizeof(ortam_lbl), "Ortam · %d", dt->ortam.ortam_override_count);
    else snprintf(ortam_lbl, sizeof(ortam_lbl), "Ortam");
    tool_btn(ui, pt, c, &rx, by, ortam_lbl, ui->ortam_open || dt->ortam.ortam_override_count > 0, HIT_TOGGLE_ORTAM);
    tool_btn(ui, pt, c, &rx, by, "Konsol", ui->dock_open, HIT_TOGGLE_DOCK);

    // Window mode: shortened labels when space is tight, never hidden.
    static const char *const mode_full[3] = { "Yan", "Pencere", "Tam ekran" };
    static const char *const mode_short[3] = { "Yan", "Pen.", "Tam" };
    int short_modes = (w - x0) < 560.0f;
    const char *const *ml = short_modes ? mode_short : mode_full;
    float mw = 4.0f;
    for (int i = 0; i < 3; i++) mw += p_measure(pt, ml[i], 12.0f, 500, 0) + 20.0f;
    rx -= mw;
    seg(ui, pt, c, rx, by, 24.0f, ml, 3, (int)ui->window_mode, HIT_WIN_MODE, NULL);
    rx -= 6.0f;

    static const char *const view[2] = { "Görsel", "Metin" };
    float vw = 4.0f + p_measure(pt, view[0], 12.0f, 500, 0) + p_measure(pt, view[1], 12.0f, 500, 0) + 40.0f;
    rx -= vw;
    {
        float bx = rx + 2.0f;
        float b0 = p_measure(pt, view[0], 12.0f, 500, 0) + 20.0f;
        p_rrect(pt, rx, by, vw, 24.0f, 7.0f, with_alpha(c->ink, 0x0F));
        p_stroke_rrect(pt, rx, by, vw, 24.0f, 7.0f, 1.0f, with_alpha(DT_GLASS_BD, 0x40));
        p_rrect(pt, ui->text_mode ? bx + b0 : bx, by + 2.0f, ui->text_mode ? vw - 4.0f - b0 : b0, 20.0f, 5.0f, c->pane);
        p_text(pt, bx + 10.0f, by + 2.0f, b0 - 20.0f, 20.0f, view[0], 12.0f, 500, 0, ui->text_mode ? c->soft : c->ink);
        p_text(pt, bx + b0 + 10.0f, by + 2.0f, vw - b0 - 24.0f, 20.0f, view[1], 12.0f, 500, 0, ui->text_mode ? c->ink : c->soft);
        add_hit(ui, bx, by, b0, 24.0f, HIT_SEG_VIS, 0, NULL);
        add_hit(ui, bx + b0, by, vw - 4.0f - b0, 24.0f, HIT_SEG_TXT, 0, NULL);
    }
    rx -= 6.0f;

    // Element picker, left of the search.
    {
        const char *lbl = (w - x0) < 560.0f ? "⌖" : "⌖ Öğe seç";
        float bw = p_measure(pt, lbl, 12.0f, 500, 0) + 20.0f;
        float bx = x0 + 8.0f;
        if (ui->pick_mode) p_rrect(pt, bx, by, bw, 24.0f, 7.0f, c->row_on);
        else if (hovered(ui, bx, by, bw, 24.0f)) p_rrect(pt, bx, by, bw, 24.0f, 7.0f, hover_bg(c));
        p_stroke_rrect(pt, bx, by, bw, 24.0f, 7.0f, 1.0f, ui->pick_mode ? c->taze : c->line);
        p_text(pt, bx + 10.0f, by, bw - 18.0f, 24.0f, lbl, 12.0f, 500, 0, ui->pick_mode ? c->taze : c->ink);
        add_hit(ui, bx, by, bw, 24.0f, HIT_PICK, 0, NULL);
        x0 = bx + bw;
    }

    // Search (.q) as a command centre: centred in the free space, up to 360px.
    (void)own_row;
    float qw = rx - x0 - 12.0f;
    if (qw > 360.0f) qw = 360.0f;
    if (qw >= 90.0f) {
        float qx = x0 + (rx - x0 - qw) * 0.5f;
        p_rrect(pt, qx, by, qw, 24.0f, 8.0f, c->field);
        p_stroke_rrect(pt, qx, by, qw, 24.0f, 8.0f, 1.0f, ui->query_focused ? c->taze : c->line);
        float kw = p_measure(pt, DT_SEARCH_KEY, 11.0f, 400, 0);
        if (dt->query[0]) {
            p_text(pt, qx + 10.0f, by, qw - kw - 26.0f, 24.0f, dt->query, 12.0f, 500, 1, c->ink);
        } else {
            p_text(pt, qx + 10.0f, by, qw - kw - 26.0f, 24.0f, "Ara ya da git: @n12, #r3, :dosya", 12.0f, 400, 0, c->soft);
        }
        if (ui->query_focused) {
            float cx = qx + 10.0f + (dt->query[0] ? p_measure(pt, dt->query, 12.0f, 500, 1) : 0.0f);
            p_rect(pt, cx, by + 5.0f, 1.5f, 14.0f, c->ink);
        }
        p_text(pt, qx + qw - kw - 10.0f, by, kw + 2.0f, 24.0f, DT_SEARCH_KEY, 11.0f, 400, 0, c->soft);
        add_hit(ui, qx, by, qw, 24.0f, HIT_QUERY_PILL, 0, NULL);
        rx = qx;
    }
    return rx;
}

// Renders the 38px top strip: the command centre (search / go to ref) and
// the view tools. Panels live in the activity bar, so it is one row always.
static float render_top_bar(HokkaDevToolsUI *ui, const HokkaDevTools *dt,
                            const HokkaDevToolsPainter *pt, const HokkaDevToolsPalette *c, float w) {
    p_rect(pt, 0, 0, w, DT_TOP_H, c->side);
    p_line(pt, 0, DT_TOP_H - 0.5f, w, DT_TOP_H - 0.5f, 1.0f, c->line);
    (void)render_top_tools(ui, dt, pt, c, DT_AB_W, w, 0.0f, DT_TOP_H, 1);
    return DT_TOP_H;
}

// ----------------------------------------------------------------------------
// Panel bar (.bar), "Şimdi" card (.next), status bar (.status)
// ----------------------------------------------------------------------------

// .chip: filter chip with an optional bold count. Advances *x.
static void chip(HokkaDevToolsUI *ui, const HokkaDevToolsPainter *pt, const HokkaDevToolsPalette *c,
                 float *x, float xmax, float y, const char *label, int count, int on, int arg) {
    char cnt[16] = "";
    if (count >= 0) snprintf(cnt, sizeof(cnt), "%d", count);
    float lw = p_measure(pt, label, 12.0f, 500, 0);
    float cw = cnt[0] ? p_measure(pt, cnt, 12.0f, 600, 0) + 5.0f : 0.0f;
    float w = lw + cw + 18.0f;
    if (*x + w > xmax) { *x = xmax + 1.0f; return; }
    if (on) p_rrect(pt, *x, y, w, 24.0f, 6.0f, c->row_on);
    else if (hovered(ui, *x, y, w, 24.0f)) p_rrect(pt, *x, y, w, 24.0f, 6.0f, hover_bg(c));
    uint32_t fg = on ? c->ink : c->soft;
    p_text(pt, *x + 9.0f, y, lw + 1.0f, 24.0f, label, 12.0f, 500, 0, fg);
    if (cnt[0]) p_text(pt, *x + 9.0f + lw + 5.0f, y, cw, 24.0f, cnt, 12.0f, 600, 0, fg);
    add_hit(ui, *x, y, w, 24.0f, HIT_CHIP, arg, NULL);
    *x += w + 4.0f;
}

// .act: plain soft text action ending at *rx; moves *rx left past it.
static void bar_act(HokkaDevToolsUI *ui, const HokkaDevToolsPainter *pt, const HokkaDevToolsPalette *c,
                    float *rx, float y, const char *label, int act_arg) {
    float w = p_measure(pt, label, 12.0f, 500, 0) + 18.0f;
    *rx -= w;
    int hot = hovered(ui, *rx, y, w, 26.0f);
    if (hot) p_rrect(pt, *rx, y, w, 26.0f, 6.0f, with_alpha(c->ink, 0x12));
    p_text(pt, *rx + 9.0f, y, w - 18.0f, 26.0f, label, 12.0f, 500, 0, hot ? c->ink : c->soft);
    add_hit(ui, *rx, y, w, 26.0f, HIT_ACT_BTN, act_arg, NULL);
    *rx -= 4.0f;
}

// Counts console entries of `level` (-1 = all).
static int count_logs(const HokkaDevTools *dt, int level) {
    int n = 0;
    for (uint32_t i = 0; i < dt->log_count; i++) if (level < 0 || (int)dt->logs[i].level == level) n++;
    return n;
}

// Counts issues of `kind` (-1 = all).
static int count_issues(const HokkaDevTools *dt, int kind) {
    int n = 0;
    for (uint32_t i = 0; i < dt->issue_count; i++) if (kind < 0 || (int)dt->issues[i].kind == kind) n++;
    return n;
}

// Renders the panel bar (title, English subtitle, chips, actions) and the
// "Şimdi" next-step card under it. Returns the y where the panel body starts.
static float render_panel_bar(HokkaDevToolsUI *ui, const HokkaDevTools *dt,
                              const HokkaDevToolsPainter *pt, const HokkaDevToolsPalette *c,
                              float y, float w) {
    float cy = y + 4.0f + (40.0f - 24.0f) * 0.5f;      // chip band
    float ay = y + 4.0f + (40.0f - 26.0f) * 0.5f;      // action band

    // 1. Actions, right-aligned, so chips know where to stop.
    float rx = w - DT_PAD + 4.0f;
    switch (ui->panel) {
    case HOKKA_DT_PANEL_KONSOL:
        bar_act(ui, pt, c, &rx, ay, "Temizle", ACT_CLEAR_CONSOLE);
        bar_act(ui, pt, c, &rx, ay, dt->console_preserve ? "Koru ✓" : "Koru", ACT_PRESERVE_LOG);
        break;
    case HOKKA_DT_PANEL_AG:
        bar_act(ui, pt, c, &rx, ay, dt->net_recording ? "● Kaydediliyor" : "Duraklatıldı", ACT_TOGGLE_NET_REC);
        break;
    case HOKKA_DT_PANEL_DENETIM:
        bar_act(ui, pt, c, &rx, ay, "Hepsini metin olarak kopyala", ACT_COPY_PANEL_TXT);
        break;
    case HOKKA_DT_PANEL_DEPO:
        bar_act(ui, pt, c, &rx, ay, "Site verisini temizle", ACT_CLEAR_STORAGE);
        break;
    default: break;
    }

    // 2. Title (.pt 16/700) and subtitle (.ps), subtitle only when there is room.
    const char *title = hokka_devtools_panel_name(ui->panel);
    float tw = p_measure(pt, title, 16.0f, 700, 0);
    p_text(pt, DT_PAD, y + 4.0f, tw + 2.0f, 40.0f, title, 16.0f, 700, 0, c->ink);
    float x = DT_PAD + tw + 8.0f;
    const char *sub = hokka_devtools_panel_en(ui->panel);
    float sw = p_measure(pt, sub, 11.5f, 400, 0);
    if (x + sw + 220.0f < rx) {
        p_text(pt, x, y + 5.0f, sw + 2.0f, 40.0f, sub, 11.5f, 400, 0, c->soft);
        x += sw;
    }
    x += 18.0f;

    // 3. Chips.
    float cmax = rx - 8.0f;
    switch (ui->panel) {
    case HOKKA_DT_PANEL_SAYFA:
        chip(ui, pt, c, &x, cmax, cy, "Ağaç", -1, dt->sayfa_subtab == 0, 0);
        chip(ui, pt, c, &x, cmax, cy, "Erişilebilirlik ağacı", -1, dt->sayfa_subtab == 1, 1);
        break;
    case HOKKA_DT_PANEL_KONSOL:
        chip(ui, pt, c, &x, cmax, cy, "Tümü", count_logs(dt, -1), dt->console_filter == 0, 0);
        chip(ui, pt, c, &x, cmax, cy, "Hata", count_logs(dt, HOKKA_DT_LOG_ERROR), dt->console_filter == 1, 1);
        chip(ui, pt, c, &x, cmax, cy, "Uyarı", count_logs(dt, HOKKA_DT_LOG_WARN), dt->console_filter == 2, 2);
        chip(ui, pt, c, &x, cmax, cy, "Bilgi", count_logs(dt, HOKKA_DT_LOG_INFO), dt->console_filter == 3, 3);
        break;
    case HOKKA_DT_PANEL_AG: {
        int bad = 0, blk = 0;
        for (uint32_t i = 0; i < dt->net_count; i++) {
            if (dt->net_reqs[i].blocked) blk++;
            else if (!dt->net_reqs[i].ok) bad++;
        }
        chip(ui, pt, c, &x, cmax, cy, "Tümü", (int)dt->net_count, dt->net_filter == 0, 0);
        chip(ui, pt, c, &x, cmax, cy, "Belge", -1, dt->net_filter == 1, 1);
        chip(ui, pt, c, &x, cmax, cy, "js", -1, dt->net_filter == 2, 2);
        chip(ui, pt, c, &x, cmax, cy, "css", -1, dt->net_filter == 3, 3);
        chip(ui, pt, c, &x, cmax, cy, "img", -1, dt->net_filter == 4, 4);
        chip(ui, pt, c, &x, cmax, cy, "Hatalı", bad ? bad : -1, dt->net_filter == 5, 5);
        chip(ui, pt, c, &x, cmax, cy, "Engellenen", blk ? blk : -1, dt->net_filter == 6, 6);
        break;
    }
    case HOKKA_DT_PANEL_BELLEK:
        chip(ui, pt, c, &x, cmax, cy, "Defter", -1, dt->bellek_subtab == 0, 0);
        chip(ui, pt, c, &x, cmax, cy, "JS yığını", -1, dt->bellek_subtab == 1, 1);
        break;
    case HOKKA_DT_PANEL_DENETIM:
        chip(ui, pt, c, &x, cmax, cy, "Tümü", count_issues(dt, -1), dt->issue_filter == 0, 0);
        chip(ui, pt, c, &x, cmax, cy, "Hata", count_issues(dt, HOKKA_DT_ISSUE_ERROR), dt->issue_filter == 1, 1);
        chip(ui, pt, c, &x, cmax, cy, "Bellek", count_issues(dt, HOKKA_DT_ISSUE_MEMORY), dt->issue_filter == 2, 2);
        chip(ui, pt, c, &x, cmax, cy, "Erişim", count_issues(dt, HOKKA_DT_ISSUE_ACCESS), dt->issue_filter == 3, 3);
        break;
    default: break;
    }

    // 4. "Şimdi" card (.next): accent-tinted, rounded, one line.
    float ny = y + DT_BAR_H + 2.0f;
    const float nh = 36.0f;
    p_rrect(pt, 8.0f, ny, w - 16.0f, nh, 12.0f, with_alpha(c->taze, 0x17));
    p_stroke_rrect(pt, 8.0f, ny, w - 16.0f, nh, 12.0f, 1.0f, with_alpha(c->taze, 0x2E));
    float lw = p_measure(pt, "ŞİMDİ", 10.5f, 700, 0);
    p_text(pt, 20.0f, ny, lw + 2.0f, nh, "ŞİMDİ", 10.5f, 700, 0, c->taze);
    char hint[256];
    hokka_devtools_next_hint(dt, ui->panel, hint, sizeof(hint));
    p_text(pt, 20.0f + lw + 10.0f, ny, w - 48.0f - lw, nh, hint, 12.0f, 500, 0, c->ink);
    return ny + nh + 12.0f;
}

// Draws the "⊗ n" error mark (circle with a cross) at (x, cy).
static void mark_error(const HokkaDevToolsPainter *pt, float x, float cy, uint32_t col) {
    p_stroke_rrect(pt, x, cy - 5.5f, 11.0f, 11.0f, 5.5f, 1.2f, col);
    p_line(pt, x + 3.5f, cy - 2.0f, x + 7.5f, cy + 2.0f, 1.2f, col);
    p_line(pt, x + 7.5f, cy - 2.0f, x + 3.5f, cy + 2.0f, 1.2f, col);
}

// Draws the "⚠ n" warning mark (triangle with a bar) at (x, cy).
static void mark_warn(const HokkaDevToolsPainter *pt, float x, float cy, uint32_t col) {
    p_line(pt, x + 5.5f, cy - 5.5f, x + 11.0f, cy + 4.5f, 1.2f, col);
    p_line(pt, x + 11.0f, cy + 4.5f, x, cy + 4.5f, 1.2f, col);
    p_line(pt, x, cy + 4.5f, x + 5.5f, cy - 5.5f, 1.2f, col);
    p_line(pt, x + 5.5f, cy - 1.5f, x + 5.5f, cy + 1.5f, 1.2f, col);
}

// Renders the accent status bar (VS Code style): problem counts (click opens
// SORUNLAR), selection, ref legend, CLI command, copy button.
static void render_status_bar(HokkaDevToolsUI *ui, const HokkaDevTools *dt,
                              const HokkaDevToolsPainter *pt, const HokkaDevToolsPalette *c,
                              float w, float y) {
    const float h = DT_STATUS_H;
    const uint32_t fg = c->on_taze, dim = with_alpha(c->on_taze, 0xB3);
    p_rect(pt, 0, y, w, h, c->taze);

    char sel[128], cmd[256];
    hokka_devtools_status_sel(dt, ui->panel, sel, sizeof(sel));
    if (dt->edit_status[0]) snprintf(sel, sizeof(sel), "%s", dt->edit_status);
    hokka_devtools_status_cmd(dt, ui->panel, cmd, sizeof(cmd));

    // 1. Problems: errors (console + issues) and warnings; opens the panel.
    int errs = count_logs(dt, HOKKA_DT_LOG_ERROR) + count_issues(dt, HOKKA_DT_ISSUE_ERROR);
    int warns = count_logs(dt, HOKKA_DT_LOG_WARN) + count_issues(dt, HOKKA_DT_ISSUE_WARN);
    char e[12], wn[12];
    snprintf(e, sizeof(e), "%d", errs);
    snprintf(wn, sizeof(wn), "%d", warns);
    float pw = 8.0f + 11.0f + 4.0f + p_measure(pt, e, 11.0f, 600, 0) + 10.0f + 11.0f + 4.0f +
               p_measure(pt, wn, 11.0f, 600, 0) + 8.0f;
    if (hovered(ui, 4.0f, y, pw, h)) p_rect(pt, 4.0f, y, pw, h, with_alpha(c->on_taze, 0x1F));
    float x = 12.0f;
    mark_error(pt, x, y + h * 0.5f, fg);
    x += 15.0f;
    run(pt, &x, w, y, h, e, 11.0f, 600, 0, fg, 10.0f);
    mark_warn(pt, x, y + h * 0.5f, fg);
    x += 15.0f;
    run(pt, &x, w, y, h, wn, 11.0f, 600, 0, fg, 0.0f);
    add_hit(ui, 4.0f, y, pw, h, HIT_STATUS_PROBLEMS, 0, NULL);
    float left = 4.0f + pw + 10.0f;

    // 2. Copy button (.sb-btn), far right.
    float bw = p_measure(pt, "Ajan için kopyala", 11.0f, 500, 0) + 16.0f;
    float bx = w - 8.0f - bw;
    p_rrect(pt, bx, y + 3.0f, bw, 18.0f, 4.0f, with_alpha(c->on_taze, hovered(ui, bx, y, bw, h) ? 0x38 : 0x1F));
    p_text(pt, bx + 8.0f, y + 3.0f, bw - 16.0f, 18.0f, "Ajan için kopyala", 11.0f, 500, 0, fg);
    add_hit(ui, bx, y + 3.0f, bw, 18.0f, HIT_COPY_AGENT, 0, NULL);

    // 3. Selection after the problems.
    float sw = p_measure(pt, sel, 11.0f, 500, 0);
    if (sw > bx - 12.0f - left) sw = bx - 12.0f - left;
    p_text(pt, left, y, sw + 1.0f, h, sel, 11.0f, 500, 0, fg);
    left += sw + 14.0f;

    // 4. CLI command before the button, shrunk to fit.
    float cw = p_measure(pt, cmd, 11.0f, 500, 1);
    float cmax = bx - 10.0f - left;
    if (cmax < 80.0f) return;
    if (cw > cmax) cw = cmax;
    p_text(pt, bx - 10.0f - cw, y, cw, h, cmd, 11.0f, 500, 1, fg);

    // 5. Ref legend in what is left: refs bold, words dimmed.
    static const char *const refs[6]  = { "@n", "#r", ":dosya:satır", "&m", "!s", "@p" };
    static const char *const words[6] = { " öğe", " istek", "", " bellek", " sorun", " sahne" };
    float need = 0.0f;
    for (int i = 0; i < 6; i++) {
        need += p_measure(pt, refs[i], 11.0f, 600, 1) + p_measure(pt, words[i], 11.0f, 400, 0);
        if (i < 5) need += p_measure(pt, " · ", 11.0f, 400, 0);
    }
    if (need > (bx - 10.0f - cw - 16.0f) - left) return;
    x = left;
    for (int i = 0; i < 6; i++) {
        run(pt, &x, x + 400.0f, y, h, refs[i], 11.0f, 600, 1, fg, 0.0f);
        run(pt, &x, x + 400.0f, y, h, words[i], 11.0f, 400, 0, dim, 0.0f);
        if (i < 5) run(pt, &x, x + 40.0f, y, h, " · ", 11.0f, 400, 0, dim, 0.0f);
    }
}

// ----------------------------------------------------------------------------
// Sayfa (Elements)
// ----------------------------------------------------------------------------

// True if Sayfa tree row `i` is folded (its descendants hidden).
static int dom_is_folded(const HokkaDevToolsUI *ui, uint32_t i) {
    return i < HOKKA_DT_UI_MAX_FOLD && (ui->dom_folded[i >> 3] & (1u << (i & 7))) != 0;
}

// True if node `i` has child rows (children follow their parent, one deeper).
static int dom_has_kids(const HokkaDevTools *dt, uint32_t i) {
    return i + 1 < dt->dom_count && dt->dom_nodes[i + 1].depth > dt->dom_nodes[i].depth;
}

// Number of direct children of node `i` (the "… 14" on a folded row).
static int dom_kid_count(const HokkaDevTools *dt, uint32_t i) {
    int n = 0;
    uint16_t d = dt->dom_nodes[i].depth;
    for (uint32_t k = i + 1; k < dt->dom_count && dt->dom_nodes[k].depth > d; k++) {
        if (dt->dom_nodes[k].depth == d + 1) n++;
    }
    return n;
}

// True if element `i`'s only child is one short text node, so the row reads
// `<h1 …> Wu wei</h1>` as in the design instead of taking two rows.
static int dom_inline_text(const HokkaDevTools *dt, uint32_t i) {
    if (i + 1 >= dt->dom_count) return 0;
    const HokkaDtDomNode *t = &dt->dom_nodes[i + 1];
    if (t->kind != 2 || t->depth != dt->dom_nodes[i].depth + 1) return 0;
    if (i + 2 < dt->dom_count && dt->dom_nodes[i + 2].depth > dt->dom_nodes[i].depth) return 0;
    return strlen(t->text_preview) <= 80;
}

// New snapshot: forget folds (indices now name other nodes) and fold <head>,
// as the design shows it.
static void dom_reset_folds(HokkaDevToolsUI *ui, const HokkaDevTools *dt) {
    memset(ui->dom_folded, 0, sizeof(ui->dom_folded));
    ui->dom_fold_count = dt->dom_count;
    for (uint32_t i = 0; i < dt->dom_count && i < HOKKA_DT_UI_MAX_FOLD; i++) {
        if (dt->dom_nodes[i].kind == 1 && strcmp(dt->dom_nodes[i].tag, "head") == 0 && dom_has_kids(dt, i)) {
            ui->dom_folded[i >> 3] |= (uint8_t)(1u << (i & 7));
        }
    }
}

// Writes node `i`'s short selector: tag#id.firstclass.
static void dom_selector(const HokkaDtDomNode *dn, char *out, size_t cap) {
    char cls[64] = "";
    if (dn->class_attr[0]) {
        size_t k = 0;
        while (dn->class_attr[k] && dn->class_attr[k] != ' ' && k + 1 < sizeof(cls)) { cls[k] = dn->class_attr[k]; k++; }
        cls[k] = '\0';
    }
    snprintf(out, cap, "%s%s%s%s%s", dn->tag, dn->id_attr[0] ? "#" : "", dn->id_attr, cls[0] ? "." : "", cls);
}

// Draws the breadcrumb (.crumbs): ancestors soft, the selected node bold.
static void dom_crumbs(const HokkaDevToolsPainter *pt, const HokkaDevToolsPalette *c,
                       const HokkaDevTools *dt, int idx, float x, float xmax, float y, float h) {
    int chain[24];
    int n = 0;
    for (int k = idx; k >= 0 && n < 24; k = dt->dom_nodes[k].parent_idx) {
        if (dt->dom_nodes[k].kind == 1) chain[n++] = k;
    }
    for (int j = n - 1; j >= 0; j--) {
        char s[96];
        dom_selector(&dt->dom_nodes[chain[j]], s, sizeof(s));
        if (j == 0) run(pt, &x, xmax, y, h, s, 11.5f, 600, 0, c->ink, 0.0f);
        else {
            run(pt, &x, xmax, y, h, s, 11.5f, 400, 0, c->soft, 0.0f);
            run(pt, &x, xmax, y, h, " › ", 11.5f, 400, 0, c->soft, 0.0f);
        }
    }
}

// Draws the small fold chevron (▸ folded, ▾ open) centred at (cx, cy).
static void fold_mark(const HokkaDevToolsPainter *pt, float cx, float cy, int folded, uint32_t col) {
    if (folded) {
        p_line(pt, cx - 1.5f, cy - 3.5f, cx + 2.0f, cy, 1.3f, col);
        p_line(pt, cx + 2.0f, cy, cx - 1.5f, cy + 3.5f, 1.3f, col);
    } else {
        p_line(pt, cx - 3.5f, cy - 1.5f, cx, cy + 2.0f, 1.3f, col);
        p_line(pt, cx, cy + 2.0f, cx + 3.5f, cy - 1.5f, 1.3f, col);
    }
}

// ----------------------------------------------------------------------------
// Gezgin: workspace explorer tree (KAYNAKLAR · DOM · DEPO)
// ----------------------------------------------------------------------------

enum { WS_SEC_SOURCES = 0, WS_SEC_DOM = 1, WS_SEC_DEPO = 2, WS_SEC_ASSETS = 3 };  // + asset kind
#define DT_WS_ROW_H 23.0f

// Explorer width for a main area `mw` wide (0 when hidden with Ctrl+B).
static float ws_width(const HokkaDevToolsUI *ui, float mw) {
    if (ui->ws_hidden) return 0.0f;
    if (ui->ws_user_w > 0.0f) return clampf(ui->ws_user_w, 140.0f, mw * 0.5f > 140.0f ? mw * 0.5f : 140.0f);
    return clampf(mw * 0.24f, 156.0f, 240.0f);
}

// Hit box of an explorer row, cut to the scrolled view (add_hit drops empty ones).
static void ws_hit(HokkaDevToolsUI *ui, float y, float w, int kind, int arg) {
    float y0 = y > ui->ws_top ? y : ui->ws_top;
    float y1 = y + DT_WS_ROW_H < ui->ws_bottom ? y + DT_WS_ROW_H : ui->ws_bottom;
    add_hit(ui, 0, y0, w, y1 - y0, kind, arg, NULL);
}

// Draws a collapsible section header ("▾ KAYNAKLAR  3") and registers its hit.
static void ws_section(HokkaDevToolsUI *ui, const HokkaDevToolsPainter *pt, const HokkaDevToolsPalette *c,
                       float *y, float w, int sec, const char *title, int count) {
    int folded = (ui->ws_folded >> sec) & 1;
    if (hovered(ui, 0, *y, w, DT_WS_ROW_H)) p_rect(pt, 0, *y, w, DT_WS_ROW_H, hover_bg(c));
    fold_mark(pt, 12.0f, *y + DT_WS_ROW_H * 0.5f, folded, c->soft);
    p_text(pt, 22.0f, *y, w - 60.0f, DT_WS_ROW_H, title, 10.5f, 700, 0, c->ink);
    if (count >= 0) {
        char n[12];
        snprintf(n, sizeof(n), "%d", count);
        text_right(pt, w - 12.0f, *y, 40.0f, DT_WS_ROW_H, n, 10.5f, 600, 0, c->soft);
    }
    ws_hit(ui, *y, w, HIT_WS_SECTION, sec);
    *y += DT_WS_ROW_H;
}

// Draws one explorer item: selection, a small coloured type tag, the label,
// an optional right-hand note, and its hit (kind, arg).
static void ws_item(HokkaDevToolsUI *ui, const HokkaDevToolsPainter *pt, const HokkaDevToolsPalette *c,
                    float *y, float w, int on, const char *tag, uint32_t tag_col, const char *label,
                    uint32_t label_col, const char *note, uint32_t note_col, int kind, int arg) {
    row_bg(ui, pt, c, 4.0f, *y, w - 8.0f, DT_WS_ROW_H, on);
    float x = 26.0f;
    if (tag && tag[0]) {
        p_text(pt, x, *y, 24.0f, DT_WS_ROW_H, tag, 9.5f, 700, 1, tag_col);
        x += 24.0f;
    }
    float nw = note && note[0] ? p_measure(pt, note, 10.5f, 600, 0) + 6.0f : 0.0f;
    p_text(pt, x, *y, w - x - 10.0f - nw, DT_WS_ROW_H, label, 11.5f, on ? 600 : 400, 0, label_col);
    if (nw > 0.0f) text_right(pt, w - 12.0f, *y, nw, DT_WS_ROW_H, note, 10.5f, 600, 0, note_col);
    ws_hit(ui, *y, w, kind, arg);
    *y += DT_WS_ROW_H;
}

// The file name part of a URL (the whole URL if it ends in a slash).
static const char *url_name(const char *url) {
    const char *s = strrchr(url, '/');
    return s && s[1] ? s + 1 : url;
}

// Renders the Gezgin explorer in [0, w] x [y, y + h] (main-area coords).
static void render_workspace_tree(HokkaDevToolsUI *ui, const HokkaDevTools *dt,
                                  const HokkaDevToolsPainter *pt, const HokkaDevToolsPalette *c,
                                  float y, float w, float h) {
    p_rect(pt, 0, y, w, h, c->side);
    p_line(pt, w - 0.5f, y, w - 0.5f, y + h, 1.0f, c->line);
    p_clip(pt, 0, y, w, h);

    // 1. Title: GEZGİN, and the page's host as the workspace root.
    char host[96];
    if (strncmp(dt->doc_url, "file://", 7) == 0 || !dt->doc_url[0]) snprintf(host, sizeof(host), "%s", hokka_l10n_text(HOKKA_L10N_ID_DEVTOOLS_LOCAL_FILE));
    else {
        const char *p = strstr(dt->doc_url, "://");
        p = p ? p + 3 : dt->doc_url;
        size_t n = strcspn(p, "/?#");
        if (n >= sizeof(host)) n = sizeof(host) - 1;
        memcpy(host, p, n);
        host[n] = '\0';
    }
    p_text(pt, 14.0f, y, w - 28.0f, 30.0f, "GEZGİN", 10.5f, 700, 0, c->soft);
    text_right(pt, w - 12.0f, y, w * 0.6f, 30.0f, host, 10.5f, 500, 0, c->soft);

    // The rows scroll under the title. Their height is known before drawing,
    // so a folded section cannot leave the tree scrolled past its end.
    int rows = 3;
    int kinds[HOKKA_DT_ASSET_KINDS] = { 0 };
    for (uint32_t i = 0; i < dt->asset_count; i++) kinds[dt->assets[i].kind]++;
    for (int k = 0; k < HOKKA_DT_ASSET_KINDS; k++)
        if (kinds[k]) rows += 1 + (((ui->ws_folded >> (WS_SEC_ASSETS + k)) & 1) ? 0 : kinds[k]);
    if (!((ui->ws_folded >> WS_SEC_SOURCES) & 1)) rows += dt->source_count ? (int)dt->source_count : 1;
    if (!((ui->ws_folded >> WS_SEC_DOM) & 1)) rows += 2;
    if (!((ui->ws_folded >> WS_SEC_DEPO) & 1)) rows += 4;
    ui->ws_top = y + 30.0f;
    ui->ws_bottom = y + h;
    float view = h - 30.0f, content = (float)rows * DT_WS_ROW_H + 6.0f;
    ui->ws_max = content > view ? content - view : 0.0f;
    ui->scroll_ws = clampf(ui->scroll_ws, 0.0f, ui->ws_max);
    p_clip(pt, 0, ui->ws_top, w, view);
    float ry = ui->ws_top - ui->scroll_ws;

    // 2. KAYNAKLAR: document, inline blocks, external files (read-only, dimmed).
    ws_section(ui, pt, c, &ry, w, WS_SEC_SOURCES, "KAYNAKLAR", (int)dt->source_count);
    if (!((ui->ws_folded >> WS_SEC_SOURCES) & 1)) {
        for (uint32_t i = 0; i < dt->source_count; i++) {
            const HokkaDtSourceFile *sf = &dt->sources[i];
            const HokkaDtEditBuf *eb = NULL;
            (void)hokka_devtools_source_text(dt, (int)i, NULL, &eb);
            int on = ui->panel == HOKKA_DT_PANEL_KOD && (int)i == dt->selected_source_idx;
            const char *tag = sf->is_html ? "<>" : (sf->is_css ? "#" : "JS");
            uint32_t tcol = sf->is_html ? c->taze : (sf->is_css ? c->prop : c->warn);
            int ext = !(sf->is_inline || sf->is_html);
            int ro = ext && !sf->res_url[0];
            const char *note = (eb && eb->dirty) ? "●" : (ext ? "harici" : "");
            ws_item(ui, pt, c, &ry, w, on, tag, tcol, sf->name, ro ? c->soft : c->ink,
                    note, (eb && eb->dirty) ? c->warn : c->soft, HIT_SOURCE_ROW, (int)i);
        }
        if (!dt->source_count) ws_item(ui, pt, c, &ry, w, 0, "", 0, "Kaynak yok", c->soft, "", 0, HIT_NONE, 0);
    }

    // 2b. Files the page uses, one section per kind (only the kinds it has).
    static const char *const asset_title[HOKKA_DT_ASSET_KINDS] = { "RESİMLER", "SES VE VİDEO", "YAZI TİPLERİ" };
    static const char *const asset_tag[HOKKA_DT_ASSET_KINDS] = { "img", "av", "Aa" };
    for (int k = 0; k < HOKKA_DT_ASSET_KINDS; k++) {
        if (!kinds[k]) continue;
        ws_section(ui, pt, c, &ry, w, WS_SEC_ASSETS + k, asset_title[k], kinds[k]);
        if ((ui->ws_folded >> (WS_SEC_ASSETS + k)) & 1) continue;
        for (uint32_t i = 0; i < dt->asset_count; i++) {
            if (dt->assets[i].kind != k) continue;
            ws_item(ui, pt, c, &ry, w, ui->menu_target == MT_ASSET && ui->menu_arg == (int)i, asset_tag[k], c->str,
                    url_name(dt->assets[i].url), c->ink, "", 0, HIT_ASSET_ROW, (int)i);
        }
    }

    // 3. DOM: element tree and accessibility tree (they open in Sayfa).
    ws_section(ui, pt, c, &ry, w, WS_SEC_DOM, "DOM", (int)dt->dom_count);
    if (!((ui->ws_folded >> WS_SEC_DOM) & 1)) {
        int issues = 0;
        for (uint32_t i = 0; i < dt->dom_count; i++) issues += dt->dom_nodes[i].issue_ref[0] ? 1 : 0;
        char n[16];
        snprintf(n, sizeof(n), issues ? "%d sorun" : "", issues);
        ws_item(ui, pt, c, &ry, w, ui->panel == HOKKA_DT_PANEL_SAYFA && dt->sayfa_subtab == 0,
                "@n", c->taze, "Öğe ağacı", c->ink, n, c->bad, HIT_WS_DOM, 0);
        ws_item(ui, pt, c, &ry, w, ui->panel == HOKKA_DT_PANEL_SAYFA && dt->sayfa_subtab == 1,
                "ax", c->good, "Erişilebilirlik ağacı", c->ink, "", 0, HIT_WS_DOM, 1);
    }

    // 4. DEPO: cookies, localStorage, sessionStorage with counts; connection.
    static const char *const cats[4] = { "Çerezler", "Yerel depo", "Oturum deposu", "Bağlantı" };
    static const char *const tags[4] = { "ck", "ls", "ss", "tls" };
    int counts[3] = { 0, 0, 0 };
    for (uint32_t i = 0; i < dt->storage_count; i++) if (dt->storage[i].kind < 3) counts[dt->storage[i].kind]++;
    ws_section(ui, pt, c, &ry, w, WS_SEC_DEPO, "DEPO", (int)dt->storage_count);
    if (!((ui->ws_folded >> WS_SEC_DEPO) & 1)) {
        for (int i = 0; i < 4; i++) {
            char n[12] = "";
            if (i < 3) snprintf(n, sizeof(n), "%d", counts[i]);
            ws_item(ui, pt, c, &ry, w, ui->panel == HOKKA_DT_PANEL_DEPO && dt->depo_category == i,
                    tags[i], c->num, cats[i], c->ink, n, c->soft, HIT_DEPO_CAT, i);
        }
    }
    p_unclip(pt);
    if (ui->ws_max > 0.0f && view > 0.0f) {                  // scroll thumb
        float thumb = view * view / content;
        p_rrect(pt, w - 4.0f, ui->ws_top + ui->scroll_ws * (view - thumb) / ui->ws_max,
                3.0f, thumb, 1.5f, with_alpha(c->ink, 0x40));
    }
    p_unclip(pt);
}

// Splits computed_style "prop: val; …" into up to `cap` pairs. Returns the count.
static int parse_decls(const char *src, char (*prop)[48], char (*val)[96], int cap) {
    int nd = 0;
    const char *sp = src;
    while (*sp && nd < cap) {
        const char *semi = strchr(sp, ';');
        const char *endp = semi ? semi : sp + strlen(sp);
        const char *colp = NULL;
        for (const char *q = sp; q < endp; q++) if (*q == ':') { colp = q; break; }
        if (colp && colp > sp) {
            const char *ps = sp, *pe = colp, *vs = colp + 1, *ve = endp;
            while (ps < pe && *ps == ' ') ps++;
            while (pe > ps && pe[-1] == ' ') pe--;
            while (vs < ve && *vs == ' ') vs++;
            while (ve > vs && ve[-1] == ' ') ve--;
            if (pe > ps) {
                size_t pn = (size_t)(pe - ps), vn = (size_t)(ve - vs);
                if (pn > 47) pn = 47;
                if (vn > 95) vn = 95;
                memcpy(prop[nd], ps, pn); prop[nd][pn] = '\0';
                memcpy(val[nd], vs, vn);  val[nd][vn] = '\0';
                nd++;
            }
        }
        if (!semi) break;
        sp = semi + 1;
    }
    return nd;
}

// Renders the Sayfa inspector (right pane) for the selected node.
static void render_sayfa_detail(HokkaDevToolsUI *ui, const HokkaDevTools *dt,
                                const HokkaDevToolsPainter *pt, const HokkaDevToolsPalette *c,
                                float dx, float dy, float dw) {
    if (dt->selected_dom_idx < 0 || (uint32_t)dt->selected_dom_idx >= dt->dom_count) {
        p_text(pt, dx, dy, dw, 20.0f, "Ağaçtan bir öğe seç.", 12.0f, 400, 0, c->soft);
        return;
    }
    const HokkaDtDomNode *dn = &dt->dom_nodes[dt->selected_dom_idx];

    // 1. Head (.dh): selector + ref; lead line under it.
    char head[128], ref[16], lead[256];
    dom_selector(dn, head, sizeof(head));
    snprintf(ref, sizeof(ref), "@n%u", dn->slot_id);
    float hx = dx;
    run(pt, &hx, dx + dw - 40.0f, dy, 22.0f, head, 14.0f, 500, 1, c->taze, 10.0f);
    run(pt, &hx, dx + dw, dy, 22.0f, ref, 11.0f, 500, 1, c->soft, 0.0f);
    dy += 28.0f;
    if (dn->text_preview[0]) {
        snprintf(lead, sizeof(lead), "%.0f × %.0f · konum %.0f, %.0f · metin “%s”",
                 dn->w, dn->h, dn->x, dn->y, dn->text_preview);
    } else {
        snprintf(lead, sizeof(lead), "%.0f × %.0f · konum %.0f, %.0f", dn->w, dn->h, dn->x, dn->y);
    }
    dy += text_wrap(pt, dx, dy, dw, 18.0f, lead, 12.0f, 400, 0, c->soft, 2);

    // 2. Styles: one rule card (.rule) with the computed declarations.
    sec(pt, c, dx, &dy, dw, "STİLLER");
    char prop[14][48], val[14][96];
    int nd = parse_decls(dn->computed_style[0] ? dn->computed_style : "display: block", prop, val, 14);
    float rh = 8.0f + 20.0f + (float)nd * 19.5f + 8.0f;
    p_rrect(pt, dx, dy, dw, rh, 14.0f, with_alpha(c->ink, 0x08));
    p_stroke_rrect(pt, dx, dy, dw, rh, 14.0f, 1.0f, with_alpha(DT_GLASS_BD, 0x73));
    p_text(pt, dx + 10.0f, dy + 8.0f, dw - 110.0f, 18.0f, head, 11.5f, 500, 1, c->taze);
    text_right(pt, dx + dw - 10.0f, dy + 8.0f, 96.0f, 18.0f, "hesaplanan", 11.0f, 400, 1, c->soft);
    float ry = dy + 30.0f;
    for (int k = 0; k < nd; k++) {
        p_text(pt, dx + 10.0f, ry, 96.0f, 19.5f, prop[k], 11.5f, 400, 1, c->prop);
        float vx = dx + 114.0f;
        int is_fg = strcmp(prop[k], "color") == 0, is_bg = strcmp(prop[k], "background-color") == 0;
        if (is_fg || is_bg) {    // colour values get a swatch from the resolved colour
            uint32_t sw = is_fg ? dn->color_argb : dn->bg_argb;
            if (sw >> 24) p_rrect(pt, vx, ry + 5.0f, 10.0f, 10.0f, 2.0f, sw);
            p_stroke_rrect(pt, vx, ry + 5.0f, 10.0f, 10.0f, 2.0f, 1.0f, c->line);
            vx += 15.0f;
        }
        p_text(pt, vx, ry, dx + dw - 10.0f - vx, 19.5f, val[k], 11.5f, 400, 1, c->ink);
        ry += 19.5f;
    }
    dy += rh;

    // 3. Box model (.box/.bb/.bp/.bc): margin dashed, border solid, padding dashed.
    sec(pt, c, dx, &dy, dw, "KUTU");
    {
        const float bh = 122.0f;
        p_stroke_rrect(pt, dx, dy, dw, bh, 6.0f, 1.0f, c->line);
        p_dashed_rect(pt, dx, dy, dw, bh, c->line);
        p_text(pt, dx, dy + 2.0f, dw, 14.0f, "", 10.5f, 400, 0, c->soft);
        float mlw = p_measure(pt, "margin", 10.5f, 400, 0);
        p_text(pt, dx + (dw - mlw) * 0.5f, dy + 2.0f, mlw + 2.0f, 14.0f, "margin", 10.5f, 400, 0, c->soft);
        float bx = dx + 18.0f, by = dy + 18.0f, bw = dw - 36.0f, bbh = bh - 36.0f;
        p_rect(pt, bx, by, bw, bbh, c->card);
        p_stroke_rrect(pt, bx, by, bw, bbh, 0.0f, 1.0f, c->line);
        float blw = p_measure(pt, "border", 10.5f, 400, 0);
        p_text(pt, bx + (bw - blw) * 0.5f, by + 1.0f, blw + 2.0f, 14.0f, "border", 10.5f, 400, 0, c->soft);
        float px = bx + 16.0f, py = by + 16.0f, pw = bw - 32.0f, ph = bbh - 32.0f;
        p_dashed_rect(pt, px, py, pw, ph, c->line);
        float plw = p_measure(pt, "padding", 10.5f, 400, 0);
        p_text(pt, px + (pw - plw) * 0.5f, py + 1.0f, plw + 2.0f, 14.0f, "padding", 10.5f, 400, 0, c->soft);
        float cx = px + 14.0f, cyy = py + 14.0f, cw = pw - 28.0f, ch = ph - 28.0f;
        p_rrect(pt, cx, cyy, cw, ch, 3.0f, with_alpha(c->taze, 0x29));
        char sz[48];
        snprintf(sz, sizeof(sz), "%.0f × %.0f", dn->w, dn->h);
        float szw = p_measure(pt, sz, 11.0f, 600, 0);
        p_text(pt, cx + (cw - szw) * 0.5f, cyy, szw + 2.0f, ch, sz, 11.0f, 600, 0, c->ink);
        dy += bh;
    }

    // 4. Accessibility.
    sec(pt, c, dx, &dy, dw, "ERİŞİLEBİLİRLİK");
    char role[64], name[160];
    if (dn->a11y_role[0] && dn->a11y_level) snprintf(role, sizeof(role), "%s, seviye %u", dn->a11y_role, dn->a11y_level);
    else snprintf(role, sizeof(role), "%s", dn->a11y_role[0] ? dn->a11y_role : "—");
    if (dn->a11y_name[0]) snprintf(name, sizeof(name), "“%s”", dn->a11y_name);
    else snprintf(name, sizeof(name), "—");
    kv(pt, c, dx, &dy, dw, "rol", role, 0, c->ink);
    kv(pt, c, dx, &dy, dw, "ad", name, 0, c->ink);
    if (dn->contrast_ratio > 0.0) {
        float kw = (dw < 260.0f) ? 88.0f : 112.0f;
        char cr[32];
        snprintf(cr, sizeof(cr), "%.1f : 1", dn->contrast_ratio);
        p_text(pt, dx, dy, kw, 18.0f, "kontrast", 12.0f, 400, 0, c->soft);
        float vx = dx + kw + 10.0f;
        run(pt, &vx, dx + dw, dy, 18.0f, cr, 12.0f, 500, 0, c->ink, 5.0f);
        run(pt, &vx, dx + dw, dy, 18.0f, dn->contrast_ratio >= 4.5 ? "yeterli" : "düşük", 12.0f, 500, 0,
            dn->contrast_ratio >= 4.5 ? c->good : c->bad, 0.0f);
        dy += 23.0f;
    }

    // 5. Where it lands in the scene, linking to Sahne.
    if (dn->first_scene_idx != UINT32_MAX) {
        sec(pt, c, dx, &dy, dw, "OLAYLAR VE SAHNE");
        float kw = (dw < 260.0f) ? 88.0f : 112.0f;
        char cnt[48], link[48], sref[24];
        snprintf(cnt, sizeof(cnt), "%u ilkel", dn->scene_prim_count);
        snprintf(link, sizeof(link), "@p%u → Sahne", dn->first_scene_idx);
        snprintf(sref, sizeof(sref), "@p%u", dn->first_scene_idx);
        p_text(pt, dx, dy, kw, 18.0f, "sahnede", 12.0f, 400, 0, c->soft);
        float vx = dx + kw + 10.0f;
        run(pt, &vx, dx + dw, dy, 18.0f, cnt, 12.0f, 500, 0, c->ink, 6.0f);
        float lx = vx;
        run(pt, &vx, dx + dw, dy, 18.0f, link, 12.0f, 500, 0, c->taze, 0.0f);
        add_hit(ui, lx, dy, vx - lx, 18.0f, HIT_REF_LINK, 0, sref);
        dy += 23.0f;
    }
}

// Detail column width: `def` until the user drags the divider, then theirs,
// leaving the list at least 220px.
static float det_width(HokkaDevToolsUI *ui, float w, float def) {
    float max_w = w - 220.0f > 160.0f ? w - 220.0f : 160.0f;
    float v = ui->det_user_w[ui->panel] > 0.0f ? clampf(ui->det_user_w[ui->panel], 160.0f, max_w) : def;
    ui->det_cur_w = v;
    return v;
}

// Renders the Sayfa panel: DOM tree (ref column, tag rows, crumbs) and inspector.
static void render_sayfa_panel(HokkaDevToolsUI *ui, const HokkaDevTools *dt,
                               const HokkaDevToolsPainter *pt, const HokkaDevToolsPalette *c,
                               float y, float w, float h) {
    float det_w = det_width(ui, w, clampf(w * 0.42f, w < 560.0f ? 190.0f : 250.0f, 420.0f));   // narrow: tree keeps room
    float list_w = w - det_w;
    ui->split_x = list_w;
    p_line(pt, list_w, y, list_w, y + h, 1.0f, c->line);
    if (ui->dom_fold_count != dt->dom_count) dom_reset_folds(ui, dt);
    int tree = (dt->sayfa_subtab == 0 && !dt->query[0]);   // folding applies to the plain tree

    const float crumb_h = 32.0f;
    p_clip(pt, 0, y, list_w, h - crumb_h);
    float ry = y + 4.0f - ui->scroll_left;
    int hide_below = -1;
    for (uint32_t i = 0; i < dt->dom_count; i++) {
        const HokkaDtDomNode *dn = &dt->dom_nodes[i];
        if (dn->kind == 0) continue;                       // #document is implied
        if (tree && hide_below >= 0) {
            if ((int)dn->depth > hide_below) continue;
            hide_below = -1;
        }
        if (dt->sayfa_subtab == 1 && !dn->a11y_role[0]) continue;
        if (dt->query[0] && !ui_ascii_istr(dn->tag, dt->query) && !ui_ascii_istr(dn->text_preview, dt->query) &&
            !ui_ascii_istr(dn->id_attr, dt->query) && !ui_ascii_istr(dn->class_attr, dt->query)) continue;
        int folded = tree && dn->kind == 1 && dom_is_folded(ui, i) && dom_has_kids(dt, i);
        int inl = tree && dn->kind == 1 && dom_inline_text(dt, i);
        if (folded) hide_below = dn->depth;

        if (ry + DT_ROW_H >= y && ry <= y + h) {
            int on = ((int)i == dt->selected_dom_idx);
            int hot = hovered(ui, 0, ry, list_w, DT_ROW_H);
            row_bg(ui, pt, c, 4.0f, ry, list_w - 8.0f, DT_ROW_H, on);

            // .dom: 44px ref column, then the tag indented 14px per level.
            if (dn->kind == 1) {
                char ref[16];
                snprintf(ref, sizeof(ref), "@n%u", dn->slot_id);
                p_text(pt, DT_PAD, ry, 44.0f, DT_ROW_H, ref, 11.0f, 500, 1, c->soft);
            }
            int depth = dn->depth > 0 ? dn->depth - 1 : 0;
            float x = DT_PAD + 44.0f + 10.0f + (float)(depth < 24 ? depth : 24) * 14.0f;
            float xmax = list_w - (dn->issue_ref[0] ? 50.0f : 10.0f);
            int foldable = tree && dn->kind == 1 && dom_has_kids(dt, i) && !inl;
            if (foldable && (hot || on || folded)) fold_mark(pt, x - 7.0f, ry + DT_ROW_H * 0.5f, folded, c->soft);

            if (dt->sayfa_subtab == 1) {
                char lbl[200];
                snprintf(lbl, sizeof(lbl), "%s “%s”", dn->a11y_role, dn->a11y_name);
                run(pt, &x, xmax, ry, DT_ROW_H, lbl, 11.5f, 500, 1, c->ink, 0.0f);
            } else if (dn->kind == 1) {
                char open[200], close[48];
                snprintf(open, sizeof(open), "<%s%s%s>", dn->tag, dn->attr_summary[0] ? " " : "", dn->attr_summary);
                snprintf(close, sizeof(close), "</%s>", dn->tag);
                run(pt, &x, xmax, ry, DT_ROW_H, open, 11.5f, 500, 1, c->taze, 6.0f);
                if (inl) {
                    run(pt, &x, xmax, ry, DT_ROW_H, dt->dom_nodes[i + 1].text_preview, 11.5f, 400, 1, c->ink, 0.0f);
                    run(pt, &x, xmax, ry, DT_ROW_H, close, 11.5f, 500, 1, c->taze, 0.0f);
                } else if (folded) {
                    char more[24];
                    snprintf(more, sizeof(more), "… %d", dom_kid_count(dt, i));
                    run(pt, &x, xmax, ry, DT_ROW_H, more, 11.5f, 400, 1, c->soft, 0.0f);
                }
            } else {
                char lbl[160];
                snprintf(lbl, sizeof(lbl), "“%s”", dn->text_preview);
                run(pt, &x, xmax, ry, DT_ROW_H, lbl, 11.5f, 400, 1, c->ink, 0.0f);
            }
            if (dn->issue_ref[0]) p_text(pt, list_w - 46.0f, ry, 36.0f, DT_ROW_H, dn->issue_ref, 11.0f, 600, 1, c->bad);

            // on_click scans hits from the end, so the fold cell added after
            // the row hit wins inside it.
            add_hit(ui, 0, ry, list_w, DT_ROW_H, HIT_DOM_ROW, (int)i, NULL);
            if (foldable) {
                float fx = DT_PAD + 44.0f + 10.0f + (float)(depth < 24 ? depth : 24) * 14.0f;
                add_hit(ui, fx - 14.0f, ry, 14.0f, DT_ROW_H, HIT_DOM_FOLD, (int)i, NULL);
            }
        }
        ry += DT_ROW_H;
        if (inl) i++;   // the text child was drawn inline on this row
    }
    p_unclip(pt);

    // Crumbs (.crumbs): right under the rows, pinned to the bottom when they overflow.
    float cy = ry + 10.0f;
    if (cy > y + h - crumb_h) cy = y + h - crumb_h;
    p_rect(pt, 0, cy, list_w, crumb_h, c->pane);
    p_line(pt, 0, cy + 0.5f, list_w, cy + 0.5f, 1.0f, c->line);
    if (dt->selected_dom_idx >= 0 && (uint32_t)dt->selected_dom_idx < dt->dom_count) {
        dom_crumbs(pt, c, dt, dt->selected_dom_idx, DT_PAD, list_w - DT_PAD, cy, crumb_h);
    }

    p_clip(pt, list_w, y, det_w, h);
    render_sayfa_detail(ui, dt, pt, c, list_w + 16.0f, y + 14.0f - ui->scroll_right, det_w - 32.0f);
    p_unclip(pt);
}

// ----------------------------------------------------------------------------
// Konsol (Console)
// ----------------------------------------------------------------------------

// Colour for a REPL result: strings green, numbers violet, errors red.
static uint32_t repl_value_col(const HokkaDevToolsPalette *c, const HokkaDtReplEntry *r) {
    if (r->is_error) return c->bad;
    char f = r->result[0];
    if (f == '"' || f == '\'') return c->str;
    if ((f >= '0' && f <= '9') || (f == '-' && r->result[1] >= '0' && r->result[1] <= '9')) return c->num;
    return c->ink;
}

// Renders the Konsol panel: log rows (.log), null-origin card (.why),
// REPL history (.io) and the live prompt (.input).
static void render_konsol_panel(HokkaDevToolsUI *ui, const HokkaDevTools *dt,
                                const HokkaDevToolsPainter *pt, const HokkaDevToolsPalette *c,
                                float y, float w, float h) {
    ui->split_x = w;
    p_clip(pt, 0, y, w, h);
    float ry = y - ui->scroll_left;
    const float lv_x = DT_PAD, msg_x = DT_PAD + 52.0f + 12.0f;
    for (uint32_t i = 0; i < dt->log_count; i++) {
        const HokkaDtLogEntry *le = &dt->logs[i];
        if (dt->console_filter == 1 && le->level != HOKKA_DT_LOG_ERROR) continue;
        if (dt->console_filter == 2 && le->level != HOKKA_DT_LOG_WARN) continue;
        if (dt->console_filter == 3 && le->level != HOKKA_DT_LOG_INFO) continue;
        if (dt->query[0] && !ui_ascii_istr(le->message, dt->query) && !ui_ascii_istr(le->source, dt->query)) continue;

        int err = le->level == HOKKA_DT_LOG_ERROR, warn = le->level == HOKKA_DT_LOG_WARN;
        const float rh = 30.0f;
        if (err) p_rect(pt, 0, ry, w, rh, with_alpha(c->bad, 0x14));
        else if (warn) p_rect(pt, 0, ry, w, rh, with_alpha(c->warn, 0x14));
        p_text(pt, lv_x, ry, 52.0f, rh, err ? "hata" : warn ? "uyarı" : "bilgi", 11.0f,
               (err || warn) ? 600 : 400, 0, err ? c->bad : warn ? c->warn : c->soft);

        char src[200];
        if (le->line > 0) snprintf(src, sizeof(src), "%s:%u", le->source, le->line);
        else snprintf(src, sizeof(src), "%s", le->source);
        float sw = p_measure(pt, src, 11.0f, 400, 1);
        if (sw > w * 0.3f) sw = w * 0.3f;
        text_right(pt, w - DT_PAD, ry, sw, rh, src, 11.0f, 400, 1, c->soft);
        float mx = msg_x, mmax = w - DT_PAD - sw - 12.0f;
        run(pt, &mx, mmax, ry, rh, le->message, 11.5f, 500, 1, c->ink, 6.0f);
        if (le->issue_ref[0]) run(pt, &mx, mmax, ry, rh, le->issue_ref, 11.0f, 400, 1, c->soft, 0.0f);
        p_line(pt, 0, ry + rh - 0.5f, w, ry + rh - 0.5f, 1.0f, c->line);
        ry += rh;

        // .why: where the null came from, under the error that hit it.
        if (err && le->null_origin_expr[0]) {
            float bx = msg_x, bw = w - msg_x - DT_PAD;
            float tx = bx + 12.0f, tmax = bx + bw - 12.0f;
            float bh = le->null_nearest_match[0] ? 60.0f : 40.0f;
            p_rrect(pt, bx, ry, bw, bh, 7.0f, c->card);
            p_rect(pt, bx, ry, 2.0f, bh, c->bad);
            float ty = ry + 10.0f;
            run(pt, &tx, tmax, ty, 19.0f, "null nereden geldi?", 12.0f, 700, 0, c->ink, 6.0f);
            run(pt, &tx, tmax, ty, 19.0f, le->null_origin_expr, 11.5f, 500, 1, c->ink, 0.0f);
            if (le->null_nearest_match[0]) {
                tx = bx + 12.0f;
                ty += 20.0f;
                run(pt, &tx, tmax, ty, 19.0f, "en yakın eşleşme", 12.0f, 400, 0, c->ink, 6.0f);
                run(pt, &tx, tmax, ty, 19.0f, le->null_nearest_match, 11.5f, 500, 1, c->ink, 10.0f);
                float lx = tx;
                run(pt, &tx, tmax, ty, 19.0f, "Kod'da aç", 12.0f, 500, 0, c->taze, 0.0f);
                if (le->source[0]) {
                    char ref[200];
                    snprintf(ref, sizeof(ref), ":%s:%u", le->source, le->line);
                    add_hit(ui, lx, ty, tx - lx, 19.0f, HIT_REF_LINK, 0, ref);
                }
            }
            ry += bh + 6.0f;
        }
    }

    // .io: REPL history, prompt right-aligned in the level column.
    for (uint32_t i = 0; i < dt->repl_count; i++) {
        text_right(pt, lv_x + 52.0f, ry + 4.0f, 20.0f, 20.0f, "›", 12.0f, 500, 1, c->taze);
        p_text(pt, msg_x, ry + 4.0f, w - msg_x - DT_PAD, 20.0f, dt->repl[i].expr, 11.5f, 500, 1, c->ink);
        p_text(pt, msg_x, ry + 24.0f, w - msg_x - DT_PAD, 20.0f, dt->repl[i].result, 11.5f, 500, 1,
               repl_value_col(c, &dt->repl[i]));
        ry += 52.0f;
        p_line(pt, 0, ry - 0.5f, w, ry - 0.5f, 1.0f, c->line);
    }

    // .input: the live prompt with a caret when focused.
    const float ih = 40.0f;
    if (ui->repl_focused) p_rect(pt, 0, ry, w, ih, with_alpha(c->taze, 0x0A));
    text_right(pt, lv_x + 52.0f, ry, 20.0f, ih, "›", 12.0f, 500, 1, c->taze);
    float ix = msg_x;
    if (ui->repl_input[0]) run(pt, &ix, w - DT_PAD, ry, ih, ui->repl_input, 11.5f, 500, 1, c->ink, 0.0f);
    else if (!ui->repl_focused) p_text(pt, ix, ry, w - ix - DT_PAD, ih, "JS ifadesi ya da @n12 yaz, Enter", 12.0f, 400, 0, c->soft);
    if (ui->repl_focused) p_rect(pt, ix + 1.0f, ry + 13.0f, 1.5f, 14.0f, c->ink);
    add_hit(ui, 0, ry, w, ih, HIT_REPL_INPUT, 0, NULL);
    p_unclip(pt);
}

// ----------------------------------------------------------------------------
// Ağ (Network)
// ----------------------------------------------------------------------------

// Short type label for a request kind, as the design prints it.
static const char *net_kind_name(HokkaDevToolsNetKind k) {
    switch (k) {
    case HOKKA_DT_NET_DOC:  return "belge";
    case HOKKA_DT_NET_CSS:  return "css";
    case HOKKA_DT_NET_JS:   return "js";
    case HOKKA_DT_NET_IMG:  return "img";
    case HOKKA_DT_NET_FONT: return "font";
    case HOKKA_DT_NET_PING: return "ping";
    default:                return "diğer";
    }
}

// True if request `nr` passes the Ağ filter chips and the query.
static int net_visible(const HokkaDevTools *dt, const HokkaDtNetRequest *nr) {
    switch (dt->net_filter) {
    case 1: if (nr->kind != HOKKA_DT_NET_DOC) return 0; break;
    case 2: if (nr->kind != HOKKA_DT_NET_JS) return 0; break;
    case 3: if (nr->kind != HOKKA_DT_NET_CSS) return 0; break;
    case 4: if (nr->kind != HOKKA_DT_NET_IMG) return 0; break;
    case 5: if (nr->ok || nr->blocked) return 0; break;
    case 6: if (!nr->blocked) return 0; break;
    default: break;
    }
    return !dt->query[0] || ui_ascii_istr(nr->url, dt->query);
}

// Renders the selected request's detail pane (status, timing, headers, actions).
static void render_ag_detail(HokkaDevToolsUI *ui, const HokkaDevTools *dt,
                             const HokkaDevToolsPainter *pt, const HokkaDevToolsPalette *c,
                             float dx, float dy, float dw) {
    if (dt->selected_net_idx < 0 || (uint32_t)dt->selected_net_idx >= dt->net_count) {
        p_text(pt, dx, dy, dw, 20.0f, "Bir istek seç.", 12.0f, 400, 0, c->soft);
        return;
    }
    const HokkaDtNetRequest *nr = &dt->net_reqs[dt->selected_net_idx];
    char st[16], rid[16];
    if (nr->blocked) snprintf(st, sizeof(st), "engel");
    else snprintf(st, sizeof(st), "%ld", nr->status_code);
    snprintf(rid, sizeof(rid), "#r%u", nr->id);
    float x = dx;
    run(pt, &x, dx + dw, dy, 24.0f, st, 15.0f, 600, 0, nr->ok ? c->good : c->bad, 8.0f);
    run(pt, &x, dx + dw - 40.0f, dy, 24.0f, nr->short_name, 15.0f, 600, 0, c->ink, 8.0f);
    run(pt, &x, dx + dw, dy, 24.0f, rid, 11.0f, 500, 1, c->soft, 0.0f);
    dy += 30.0f;
    dy += text_wrap_chars(pt, dx, dy, dw, 17.0f, nr->url, 11.5f, 400, 1, c->soft, 3) + 8.0f;
    if (nr->initiator_ref[0]) kv(pt, c, dx, &dy, dw, "kim istedi", nr->initiator_ref, 1, c->taze);
    if (nr->error[0]) kv(pt, c, dx, &dy, dw, "sorun", nr->error, 0, c->bad);
    else if (nr->issue_ref[0]) kv(pt, c, dx, &dy, dw, "sorun", nr->issue_ref, 1, c->bad);

    // Timing (.tm): phases laid end to end on one shared scale.
    char head[48], tot[24];
    fmt_ms(nr->total_us / 1000.0, tot, sizeof(tot));
    snprintf(head, sizeof(head), "ZAMANLAMA · %s", tot);
    for (char *p = head; *p; p++) if (*p >= 'a' && *p <= 'z') *p = (char)(*p - 32);
    sec(pt, c, dx, &dy, dw, head);
    static const char *const names[5] = { "dns", "bağlantı", "tls", "bekleme", "indirme" };
    double v[5] = { nr->dns_us, nr->connect_us, nr->tls_us, nr->ttfb_us, nr->download_us };
    double total = 0.0;
    for (int k = 0; k < 5; k++) total += v[k];
    if (total <= 0.0) total = 1.0;
    float lw = 70.0f, vw = 60.0f, bx = dx + lw + 10.0f, bw = dw - lw - vw - 20.0f;
    double off = 0.0;
    for (int k = 0; k < 5; k++) {
        if (k == 2 && v[k] <= 0.0) continue;             // plain HTTP: no TLS row
        char ms[24];
        fmt_ms(v[k] / 1000.0, ms, sizeof(ms));
        p_text(pt, dx, dy, lw, 22.0f, names[k], 12.0f, 400, 0, c->soft);
        float sx = bx + (float)(off / total) * bw, sw = (float)(v[k] / total) * bw;
        if (v[k] > 0.0 && sw < 2.0f) sw = 2.0f;
        if (v[k] > 0.0) p_rrect(pt, sx, dy + 7.0f, sw, 8.0f, 2.0f, c->taze);
        else p_dashed_hline(pt, bx, bx + bw, dy + 11.0f, c->line);
        text_right(pt, dx + dw, dy, vw, 22.0f, ms, 11.5f, 500, 0, c->soft);
        off += v[k];
        dy += 22.0f;
    }

    // Response headers: one kv row per "name: value" line, up to 8.
    sec(pt, c, dx, &dy, dw, "YANIT BAŞLIKLARI");
    const char *hp = nr->resp_headers;
    int shown = 0;
    while (*hp && shown < 8) {
        const char *nl = strchr(hp, '\n');
        size_t ln = nl ? (size_t)(nl - hp) : strlen(hp);
        const char *colon = memchr(hp, ':', ln);
        if (colon && colon > hp) {
            char k[64], vbuf[192];
            size_t kl = (size_t)(colon - hp);
            if (kl > 63) kl = 63;
            memcpy(k, hp, kl); k[kl] = '\0';
            const char *vs = colon + 1;
            while (vs < hp + ln && *vs == ' ') vs++;
            size_t vl = (size_t)(hp + ln - vs);
            while (vl > 0 && (vs[vl - 1] == '\r' || vs[vl - 1] == ' ')) vl--;
            if (vl > 191) vl = 191;
            memcpy(vbuf, vs, vl); vbuf[vl] = '\0';
            kv(pt, c, dx, &dy, dw, k, vbuf, 1, c->ink);
            shown++;
        }
        if (!nl) break;
        hp = nl + 1;
    }
    if (!shown) kv(pt, c, dx, &dy, dw, "content-type", nr->content_type, 1, c->ink);

    // Actions (.btns).
    dy += 10.0f;
    float ax = dx;
    btn(ui, pt, c, &ax, &dy, dx, dx + dw, "Tekrar gönder", 0, HIT_ACT_BTN, ACT_REPLAY_NET, nr->url, c->ink);
    btn(ui, pt, c, &ax, &dy, dx, dx + dw, "Engelle", 0, HIT_ACT_BTN, ACT_BLOCK_NET, nr->short_name, c->bad);
}

// Renders the Ağ panel: summary (.sum), request table (.net) with waterfall, detail.
static void render_ag_panel(HokkaDevToolsUI *ui, const HokkaDevTools *dt,
                            const HokkaDevToolsPainter *pt, const HokkaDevToolsPalette *c,
                            float y, float w, float h) {
    // 1. Summary: bold figures in a soft sentence.
    uint64_t xfer = 0, dec = 0;
    for (uint32_t i = 0; i < dt->net_count; i++) {
        xfer += dt->net_reqs[i].transfer_bytes;
        dec += dt->net_reqs[i].decoded_bytes;
    }
    char n[24], xb[24], db[24], dcl[24], load[24];
    snprintf(n, sizeof(n), "%u istek · ", dt->net_count);
    format_kb_mb(xfer, xb, sizeof(xb));
    format_kb_mb(dec, db, sizeof(db));
    fmt_ms(dt->dom_content_loaded_ms, dcl, sizeof(dcl));
    fmt_ms(dt->load_ms, load, sizeof(load));
    float sx = DT_PAD, smax = w - DT_PAD;
    const float sh = 34.0f;
    run(pt, &sx, smax, y, sh, n, 12.0f, 400, 0, c->soft, 0.0f);
    run(pt, &sx, smax, y, sh, xb, 12.0f, 600, 0, c->ink, 4.0f);
    run(pt, &sx, smax, y, sh, "aktarıldı · ", 12.0f, 400, 0, c->soft, 0.0f);
    run(pt, &sx, smax, y, sh, db, 12.0f, 600, 0, c->ink, 4.0f);
    run(pt, &sx, smax, y, sh, "bellekte açıldı · DOMContentLoaded ", 12.0f, 400, 0, c->soft, 0.0f);
    run(pt, &sx, smax, y, sh, dcl, 12.0f, 400, 0, c->soft, 0.0f);
    run(pt, &sx, smax, y, sh, " · yük ", 12.0f, 400, 0, c->soft, 0.0f);
    run(pt, &sx, smax, y, sh, load, 12.0f, 400, 0, c->soft, 0.0f);
    p_line(pt, 0, y + sh - 0.5f, w, y + sh - 0.5f, 1.0f, c->line);
    y += sh;
    h -= sh;

    float det_w = det_width(ui, w, clampf(w * 0.375f, 240.0f, 330.0f));
    float list_w = w - det_w;
    ui->split_x = list_w;
    p_line(pt, list_w, y, list_w, y + h, 1.0f, c->line);

    // 2. Columns (.net): drop waterfall, then method and decoded size, when narrow.
    int show_wf = list_w >= 660.0f, show_wide = list_w >= 520.0f;
    float x_ref = DT_PAD, x_st = x_ref + 34.0f + 10.0f, x_m = x_st + 38.0f + 10.0f;
    float x_t = show_wide ? x_m + 44.0f + 10.0f : x_m;
    float x_name = x_t + 36.0f + 10.0f;
    float r_end = list_w - DT_PAD - (show_wf ? 140.0f : 0.0f);
    float r_dur = r_end, r_mem = r_dur - 60.0f, r_xfer = show_wide ? r_mem - 70.0f : r_mem;
    float name_max = r_xfer - 54.0f - 10.0f;

    const float hh = 28.0f;
    p_text(pt, x_ref, y, 34.0f, hh, "ref", 11.0f, 400, 0, c->soft);
    p_text(pt, x_st, y, 38.0f, hh, "durum", 11.0f, 400, 0, c->soft);
    if (show_wide) p_text(pt, x_m, y, 44.0f, hh, "yöntem", 11.0f, 400, 0, c->soft);
    p_text(pt, x_t, y, 36.0f, hh, "tür", 11.0f, 400, 0, c->soft);
    p_text(pt, x_name, y, name_max - x_name, hh, "ad", 11.0f, 400, 0, c->soft);
    text_right(pt, r_xfer, y, 54.0f, hh, "aktarım", 11.0f, 400, 0, c->soft);
    if (show_wide) text_right(pt, r_mem, y, 60.0f, hh, "bellekte", 11.0f, 400, 0, c->soft);
    text_right(pt, r_dur, y, 50.0f, hh, "süre", 11.0f, 400, 0, c->soft);
    double max_ms = dt->load_ms > 100.0 ? dt->load_ms : 100.0;
    for (uint32_t i = 0; i < dt->net_count; i++) {
        double end = dt->net_reqs[i].start_offset_ms + dt->net_reqs[i].total_us / 1000.0;
        if (end > max_ms) max_ms = end;
    }
    float wf_x = list_w - DT_PAD - 130.0f, wf_w = 130.0f;
    if (show_wf) {
        char mid[16], end[16];
        snprintf(mid, sizeof(mid), "%.0f", max_ms * 0.5);
        snprintf(end, sizeof(end), "%.0f ms", max_ms);
        p_text(pt, wf_x, y, 20.0f, hh, "0", 11.0f, 400, 0, c->soft);
        float mw = p_measure(pt, mid, 11.0f, 400, 0);
        p_text(pt, wf_x + (wf_w - mw) * 0.5f, y, mw + 2.0f, hh, mid, 11.0f, 400, 0, c->soft);
        text_right(pt, wf_x + wf_w, y, 60.0f, hh, end, 11.0f, 400, 0, c->soft);
    }
    p_line(pt, 0, y + hh - 0.5f, list_w, y + hh - 0.5f, 1.0f, c->line);

    // 3. Rows.
    p_clip(pt, 0, y + hh, list_w, h - hh);
    float ry = y + hh + 4.0f - ui->scroll_left;
    for (uint32_t i = 0; i < dt->net_count; i++) {
        const HokkaDtNetRequest *nr = &dt->net_reqs[i];
        if (!net_visible(dt, nr)) continue;
        if (ry + DT_ROW_H >= y + hh && ry <= y + h) {
            int on = ((int)i == dt->selected_net_idx);
            row_bg(ui, pt, c, 4.0f, ry, list_w - 8.0f, DT_ROW_H, on);
            char rid[16], st[16], tx[24], mem[24], dur[24];
            snprintf(rid, sizeof(rid), "#r%u", nr->id);
            if (nr->blocked) snprintf(st, sizeof(st), "engel");
            else snprintf(st, sizeof(st), "%ld", nr->status_code);
            format_kb_mb(nr->transfer_bytes, tx, sizeof(tx));
            format_kb_mb(nr->decoded_bytes, mem, sizeof(mem));
            snprintf(dur, sizeof(dur), "%.0f ms", nr->total_us / 1000.0);
            p_text(pt, x_ref, ry, 34.0f, DT_ROW_H, rid, 11.0f, 500, 1, c->soft);
            p_text(pt, x_st, ry, 38.0f, DT_ROW_H, st, 11.5f, 600, 1,
                   nr->blocked ? c->soft : (nr->ok ? c->ink : c->bad));
            if (show_wide) p_text(pt, x_m, ry, 44.0f, DT_ROW_H, nr->method, 11.5f, 400, 1, c->soft);
            p_text(pt, x_t, ry, 36.0f, DT_ROW_H, net_kind_name(nr->kind), 11.5f, 400, 1, c->soft);
            p_text(pt, x_name, ry, name_max - x_name, DT_ROW_H, nr->short_name, 11.5f, 500, 1, c->ink);
            text_right(pt, r_xfer, ry, 54.0f, DT_ROW_H, nr->blocked ? "—" : tx, 11.5f, 600, 1, c->ink);
            if (show_wide) text_right(pt, r_mem, ry, 60.0f, DT_ROW_H, nr->blocked ? "—" : mem, 11.5f, 600, 1, c->ink);
            text_right(pt, r_dur, ry, 50.0f, DT_ROW_H, nr->blocked ? "—" : dur, 11.5f, 400, 1, c->soft);
            if (show_wf && !nr->blocked) {
                float bl = (float)(nr->start_offset_ms / max_ms) * wf_w;
                float bw = (float)((nr->total_us / 1000.0) / max_ms) * wf_w;
                if (bw < 3.0f) bw = 3.0f;
                p_rrect(pt, wf_x + clampf(bl, 0.0f, wf_w - 3.0f), ry + 9.0f, clampf(bw, 3.0f, wf_w), 6.0f, 2.0f,
                        with_alpha(c->taze, on ? 0xFF : 0xBF));
            }
            add_hit(ui, 0, ry, list_w, DT_ROW_H, HIT_NET_ROW, (int)i, NULL);
        }
        ry += DT_ROW_H;
    }
    if (dt->net_count == 0) p_text(pt, DT_PAD, y + hh + 8.0f, list_w - 28.0f, 20.0f, "Henüz istek yok.", 12.0f, 400, 0, c->soft);
    p_unclip(pt);

    p_clip(pt, list_w, y, det_w, h);
    render_ag_detail(ui, dt, pt, c, list_w + 16.0f, y + 14.0f - ui->scroll_right, det_w - 32.0f);
    p_unclip(pt);
}

// ----------------------------------------------------------------------------
// Kod (Sources)
// ----------------------------------------------------------------------------

// True if `w` (length n) is a JS/CSS keyword the design paints bold pink.
static int code_is_keyword(const char *w, size_t n) {
    static const char *const kw[] = {
        "function", "const", "let", "var", "return", "if", "else", "for", "while", "new",
        "class", "import", "export", "from", "async", "await", "try", "catch", "throw",
        "null", "undefined", "true", "false", "this", "typeof", "of", "in", "switch", "case",
        "break", "continue", "default", "@media", "@import", "!important", NULL
    };
    for (int i = 0; kw[i]; i++) if (strlen(kw[i]) == n && memcmp(kw[i], w, n) == 0) return 1;
    return 0;
}

// Draws one source line with a small portable tokenizer: comments soft,
// strings green, numbers violet, keywords bold pink, HTML tags accent.
// `in_comment` carries a /* … */ or <!-- … --> across lines.
static void draw_code_line(const HokkaDevToolsPainter *pt, const HokkaDevToolsPalette *c,
                           float x, float xmax, float y, float h, const char *src, size_t n,
                           int html, int *in_comment) {
    char line[2048];     // SKIP: bytes past 2 KiB of one line are not drawn
    size_t ln = 0;
    for (size_t i = 0; i < n && ln + 4 < sizeof(line); i++) {    // expand tabs to 4 spaces
        if (src[i] == '\t') { memcpy(line + ln, "    ", 4); ln += 4; }
        else if (src[i] != '\r') line[ln++] = src[i];
    }
    line[ln] = '\0';

    size_t i = 0;
    while (i < ln && x < xmax) {
        size_t s = i;
        uint32_t col = c->ink;
        int wt = 400;
        if (*in_comment) {
            const char *close = html ? "-->" : "*/";
            const char *e = strstr(line + i, close);
            i = e ? (size_t)(e - line) + strlen(close) : ln;
            if (e) *in_comment = 0;
            col = c->soft;
        } else if (!html && line[i] == '/' && line[i + 1] == '/') {
            i = ln; col = c->soft;
        } else if ((!html && line[i] == '/' && line[i + 1] == '*') ||
                   (html && strncmp(line + i, "<!--", 4) == 0)) {
            *in_comment = 1;
            continue;
        } else if (line[i] == '"' || line[i] == '\'' || line[i] == '`') {
            char q = line[i++];
            while (i < ln && line[i] != q) { if (line[i] == '\\' && i + 1 < ln) i++; i++; }
            if (i < ln) i++;
            col = c->str;
        } else if (html && line[i] == '<') {
            while (i < ln && line[i] != ' ' && line[i] != '>') i++;
            if (i < ln && line[i] == '>') i++;
            col = c->taze; wt = 500;
        } else if (html && line[i] == '>') {
            i++; col = c->taze; wt = 500;
        } else if (line[i] >= '0' && line[i] <= '9') {
            while (i < ln && ((line[i] >= '0' && line[i] <= '9') || line[i] == '.' ||
                              (line[i] >= 'a' && line[i] <= 'z') || line[i] == '%')) i++;
            col = c->num;
        } else if ((line[i] >= 'a' && line[i] <= 'z') || (line[i] >= 'A' && line[i] <= 'Z') ||
                   line[i] == '_' || line[i] == '$' || line[i] == '@' || line[i] == '!' ||
                   (unsigned char)line[i] >= 0x80) {
            while (i < ln && ((line[i] >= 'a' && line[i] <= 'z') || (line[i] >= 'A' && line[i] <= 'Z') ||
                              (line[i] >= '0' && line[i] <= '9') || line[i] == '_' || line[i] == '$' ||
                              line[i] == '-' || line[i] == '@' || line[i] == '!' ||
                              (unsigned char)line[i] >= 0x80)) i++;
            if (!html && code_is_keyword(line + s, i - s)) { col = c->prop; wt = 600; }
            else if (html && i < ln && line[i] == '=') col = c->prop;   // attribute name
        } else {
            while (i < ln && strchr(" \t(){}[];:,.=+-*/<>&|?", line[i]) && !(line[i] == '/' &&
                   (line[i + 1] == '/' || line[i + 1] == '*')) && !(html && (line[i] == '<' || line[i] == '>'))) i++;
            if (i == s) i++;
        }
        char tok[2048];
        size_t tl = i - s;
        if (tl == 0) continue;
        memcpy(tok, line + s, tl);
        tok[tl] = '\0';
        float tw = p_measure(pt, tok, 12.0f, wt, 1);
        p_text(pt, x, y, xmax - x, h, tok, 12.0f, wt, 1, col);
        x += tw;
    }
}

// Copies the host part of `url` ("https://a.b/c" → "a.b"); the localized
// "local file" label when it has none (file:// and bare paths).
static void url_host(const char *url, char *out, size_t cap) {
    const char *p = strstr(url, "://");
    size_t n = p ? strcspn(p + 3, "/?#") : 0;
    if (!n) { snprintf(out, cap, "%s", hokka_l10n_text(HOKKA_L10N_ID_DEVTOOLS_LOCAL_FILE)); return; }
    p += 3;
    if (n >= cap) n = cap - 1;
    memcpy(out, p, n);
    out[n] = '\0';
}

// ----------------------------------------------------------------------------
// Kod editor: caret movement, editing keys, click-to-caret
// ----------------------------------------------------------------------------
//
// Positions are byte offsets into the edit buffer. The caret never sits
// inside a UTF-8 sequence or between \r and \n. Columns are "visual": one per
// code point, four per tab, matching draw_code_line.

// True if source `i` can be edited (the document or one of its inline blocks).
static int source_editable(const HokkaDevTools *dt, int i) {
    if (i < 0 || (uint32_t)i >= dt->source_count) return 0;
    const HokkaDtSourceFile *sf = &dt->sources[i];
    return sf->code != NULL && (sf->is_inline || sf->is_html || sf->res_url[0]);
}

// The edit buffer of the selected source (created on first use), or NULL.
// Also records it as dt->edit_active, so refreshes keep it selected.
static HokkaDtEditBuf *active_edit(HokkaDevTools *dt) {
    if (!source_editable(dt, dt->selected_source_idx)) return NULL;
    HokkaDtEditBuf *eb = hokka_devtools_edit_open(dt, dt->selected_source_idx);
    if (eb) snprintf(dt->edit_active, sizeof(dt->edit_active), "%s", eb->name);
    return eb;
}

// Start of the line holding `pos`.
static size_t ed_line_start(const char *t, size_t pos) {
    while (pos > 0 && t[pos - 1] != '\n') pos--;
    return pos;
}

// End of the line holding `pos` (before \r\n or \n).
static size_t ed_line_end(const char *t, size_t len, size_t pos) {
    size_t e = pos;
    while (e < len && t[e] != '\n') e++;
    if (e > pos && t[e - 1] == '\r') e--;
    return e;
}

// Position after the code point (or \r\n) at `pos`.
static size_t ed_next(const char *t, size_t len, size_t pos) {
    if (pos >= len) return len;
    if (t[pos] == '\r' && pos + 1 < len && t[pos + 1] == '\n') return pos + 2;
    pos++;
    while (pos < len && ((unsigned char)t[pos] & 0xC0u) == 0x80u) pos++;
    return pos;
}

// Position of the code point (or \r\n) before `pos`.
static size_t ed_prev(const char *t, size_t pos) {
    if (pos == 0) return 0;
    pos--;
    while (pos > 0 && ((unsigned char)t[pos] & 0xC0u) == 0x80u) pos--;
    if (t[pos] == '\n' && pos > 0 && t[pos - 1] == '\r') pos--;
    return pos;
}

// True for identifier bytes (UTF-8 lead/continuation bytes count as letters).
static int ed_word(char ch) {
    unsigned char u = (unsigned char)ch;
    return (u >= 'a' && u <= 'z') || (u >= 'A' && u <= 'Z') || (u >= '0' && u <= '9') ||
           u == '_' || u == '$' || u == '-' || u >= 0x80u;
}

// Ctrl+Left: start of the previous word.
static size_t ed_word_left(const char *t, size_t pos) {
    while (pos > 0 && !ed_word(t[pos - 1])) pos = ed_prev(t, pos);
    while (pos > 0 && ed_word(t[pos - 1])) pos--;
    return pos;
}

// Ctrl+Right: end of the next word.
static size_t ed_word_right(const char *t, size_t len, size_t pos) {
    while (pos < len && !ed_word(t[pos])) pos = ed_next(t, len, pos);
    while (pos < len && ed_word(t[pos])) pos++;
    return pos;
}

// Visual column of `pos` in the line starting at `ls`.
static uint32_t ed_col(const char *t, size_t ls, size_t pos) {
    uint32_t col = 0;
    for (size_t i = ls; i < pos; i++) {
        if (t[i] == '\t') col += 4;
        else if (t[i] != '\r' && ((unsigned char)t[i] & 0xC0u) != 0x80u) col++;
    }
    return col;
}

// Position in the line starting at `ls` closest to visual column `col`.
static size_t ed_at_col(const char *t, size_t len, size_t ls, uint32_t col) {
    size_t le = ed_line_end(t, len, ls), p = ls;
    while (p < le && ed_col(t, ls, ed_next(t, len, p)) <= col) p = ed_next(t, len, p);
    return p;
}

// Moves `pos` up (delta < 0) or down by |delta| lines, keeping the column.
static size_t ed_line_move(const char *t, size_t len, size_t pos, int delta) {
    size_t ls = ed_line_start(t, pos);
    uint32_t col = ed_col(t, ls, pos);
    for (; delta < 0; delta++) {
        if (ls == 0) return 0;                       // first line: go to its start
        ls = ed_line_start(t, ls - 1);
    }
    for (; delta > 0; delta--) {
        const char *nl = (const char *)memchr(t + ls, '\n', len - ls);
        if (!nl) return len;                         // last line: go to its end
        ls = (size_t)(nl - t) + 1;
    }
    return ed_at_col(t, len, ls, col);
}

// Zero-based line index of `pos`.
static uint32_t ed_line_of(const char *t, size_t pos) {
    uint32_t n = 0;
    for (size_t i = 0; i < pos; i++) n += (t[i] == '\n');
    return n;
}

// Scrolls the code view so the caret line is fully visible.
static void code_reveal(HokkaDevToolsUI *ui, const HokkaDtEditBuf *eb) {
    if (ui->code_lh <= 0.0f || ui->code_view_h <= 0.0f) return;
    float top = 6.0f + (float)ed_line_of(eb->text, eb->caret) * ui->code_lh;
    if (top - ui->scroll_left < 0.0f) ui->scroll_left = top - 6.0f;
    else if (top + ui->code_lh - ui->scroll_left > ui->code_view_h)
        ui->scroll_left = top + ui->code_lh + 6.0f - ui->code_view_h;
    if (ui->scroll_left < 0.0f) ui->scroll_left = 0.0f;

    // Sideways: keep a few characters of room around the caret.
    float cw = ui->code_cw > 0.0f ? ui->code_cw : 7.2f;
    size_t ls = ed_line_start(eb->text, eb->caret);
    float px = (float)ed_col(eb->text, ls, eb->caret) * cw;
    if (px < ui->scroll_x) ui->scroll_x = px - 4.0f * cw;
    else if (ui->code_view_w > 0.0f && px > ui->scroll_x + ui->code_view_w - 2.0f * cw)
        ui->scroll_x = px - ui->code_view_w + 4.0f * cw;
    if (ui->scroll_x < 0.0f) ui->scroll_x = 0.0f;
}

// Byte position under the point (x, y) in the code view (window coords).
static size_t code_pos_at(const HokkaDevToolsUI *ui, const char *text, size_t len, float x, float y) {
    float rel = y - ui->code_view_y - 6.0f + ui->scroll_left;
    uint32_t line = rel > 0.0f && ui->code_lh > 0.0f ? (uint32_t)(rel / ui->code_lh) : 0;
    size_t p = 0;
    for (uint32_t k = 0; k < line && p < len; p++) k += (text[p] == '\n');
    p = ed_line_start(text, p);
    float cw = ui->code_cw > 0.0f ? ui->code_cw : 7.2f;
    float col = (x - ui->code_text_x + ui->scroll_x) / cw + 0.5f;
    return ed_at_col(text, len, p, col > 0.0f ? (uint32_t)col : 0);
}

// Replaces the selection with `s` (also deletes it when n == 0).
static void ed_insert(HokkaDtEditBuf *eb, const char *s, size_t n) {
    size_t a = eb->caret < eb->anchor ? eb->caret : eb->anchor;
    size_t b = eb->caret < eb->anchor ? eb->anchor : eb->caret;
    (void)hokka_devtools_edit_replace(eb, a, b - a, s, n);
}

// Enter: newline in the buffer's own style, keeping the line's indent and
// adding two spaces after an opening bracket.
static void ed_newline(HokkaDtEditBuf *eb) {
    size_t a = eb->caret < eb->anchor ? eb->caret : eb->anchor;
    char buf[80];
    size_t n = 0;
    if (strstr(eb->text, "\r\n")) buf[n++] = '\r';
    buf[n++] = '\n';
    size_t ls = ed_line_start(eb->text, a);
    for (size_t i = ls; i < a && n < 64 && (eb->text[i] == ' ' || eb->text[i] == '\t'); i++) buf[n++] = eb->text[i];
    size_t q = a;
    while (q > ls && (eb->text[q - 1] == ' ' || eb->text[q - 1] == '\t')) q--;
    if (q > ls && strchr("{([", eb->text[q - 1])) { buf[n++] = ' '; buf[n++] = ' '; }
    ed_insert(eb, buf, n);
}

// Typing '}' on a blank indented line removes one indent level first.
static void ed_type(HokkaDtEditBuf *eb, const char *s, size_t n) {
    if (n == 1 && (s[0] == '}' || s[0] == ']' || s[0] == ')') && eb->caret == eb->anchor && eb->caret >= 2) {
        size_t ls = ed_line_start(eb->text, eb->caret), i = ls;
        while (i < eb->caret && eb->text[i] == ' ') i++;
        if (i == eb->caret && eb->caret - ls >= 2) {
            (void)hokka_devtools_edit_replace(eb, eb->caret - 2, 2, s, 1);
            return;
        }
    }
    ed_insert(eb, s, n);
}

// Caret-movement keys. Returns 1 if `key` moved the caret (Shift extends).
static int code_move(HokkaDevToolsUI *ui, HokkaDtEditBuf *eb, int key, int accel, int shift) {
    const char *t = eb->text;
    size_t len = eb->len, p = eb->caret;
    size_t a = eb->caret < eb->anchor ? eb->caret : eb->anchor;
    size_t b = eb->caret < eb->anchor ? eb->anchor : eb->caret;
    int page = ui->code_lh > 0.0f ? (int)(ui->code_view_h / ui->code_lh) - 1 : 20;
    if (page < 1) page = 1;
    switch (key) {
    case HOKKA_DT_KEY_LEFT:  p = (!shift && a != b) ? a : (accel ? ed_word_left(t, p) : ed_prev(t, p)); break;
    case HOKKA_DT_KEY_RIGHT: p = (!shift && a != b) ? b : (accel ? ed_word_right(t, len, p) : ed_next(t, len, p)); break;
    case HOKKA_DT_KEY_UP:    p = ed_line_move(t, len, p, -1); break;
    case HOKKA_DT_KEY_DOWN:  p = ed_line_move(t, len, p, 1); break;
    case HOKKA_DT_KEY_PGUP:  p = ed_line_move(t, len, p, -page); break;
    case HOKKA_DT_KEY_PGDN:  p = ed_line_move(t, len, p, page); break;
    case HOKKA_DT_KEY_HOME: {
        if (accel) { p = 0; break; }
        size_t ls = ed_line_start(t, p), fb = ls;    // smart Home: first non-blank, then column 0
        while (fb < len && (t[fb] == ' ' || t[fb] == '\t')) fb++;
        p = (p == fb) ? ls : fb;
        break;
    }
    case HOKKA_DT_KEY_END: p = accel ? len : ed_line_end(t, len, p); break;
    default: return 0;
    }
    eb->caret = p;
    if (!shift) eb->anchor = p;
    return 1;
}

// Tab / Shift+Tab over every line the selection touches, as one undo step.
static void ed_indent(HokkaDtEditBuf *eb, int outdent) {
    size_t a = eb->caret < eb->anchor ? eb->caret : eb->anchor;
    size_t b = eb->caret < eb->anchor ? eb->anchor : eb->caret;
    int multi = memchr(eb->text + a, '\n', b - a) != NULL;
    if (!multi && !outdent) { ed_insert(eb, "  ", 2); return; }
    size_t s = ed_line_start(eb->text, a);
    size_t e = ed_line_end(eb->text, eb->len, (b > a && eb->text[b - 1] == '\n') ? b - 1 : b);
    char *out = (char *)malloc((e - s) * 3 + 3);             // every byte could be a line
    if (!out) return;
    size_t n = 0, first_cut = 0;
    for (size_t p = s; ; ) {
        size_t cut = 0;
        if (outdent) {
            if (p < e && eb->text[p] == '\t') cut = 1;
            else while (cut < 2 && p + cut < e && eb->text[p + cut] == ' ') cut++;
        } else if (p < e && eb->text[p] != '\n' && eb->text[p] != '\r') {
            out[n++] = ' ';
            out[n++] = ' ';
        }
        if (p == s) first_cut = cut;
        p += cut;
        while (p < e && eb->text[p] != '\n') out[n++] = eb->text[p++];
        if (p >= e) break;
        out[n++] = eb->text[p++];
    }
    size_t caret = eb->caret;
    if (n != e - s) (void)hokka_devtools_edit_replace(eb, s, e - s, out, n);
    free(out);
    if (multi) { eb->anchor = s; eb->caret = s + n; }
    else eb->caret = eb->anchor = caret >= s + first_cut ? caret - first_cut : s;
}

// Partner of the bracket at `pos`, or (size_t)-1.
// SKIP: brackets inside strings and comments count too.
static size_t ed_match(const char *t, size_t len, size_t pos) {
    static const char open[] = "([{", close[] = ")]}";
    if (pos >= len || !t[pos]) return (size_t)-1;
    const char *o = strchr(open, t[pos]), *c = strchr(close, t[pos]);
    if (!o && !c) return (size_t)-1;
    char self = t[pos], other = o ? close[o - open] : open[c - close];
    int depth = 0;
    for (size_t i = pos; ; ) {
        if (t[i] == self) depth++;
        else if (t[i] == other && --depth == 0) return i;
        if (o) { if (++i >= len) break; }
        else if (i-- == 0) break;
    }
    return (size_t)-1;
}

// True if `needle` (ASCII case ignored) starts at `pos`.
static int ed_at(const HokkaDtEditBuf *eb, size_t pos, const char *needle, size_t n) {
    if (!n || pos + n > eb->len) return 0;
    for (size_t i = 0; i < n; i++) {
        unsigned char a = (unsigned char)eb->text[pos + i], b = (unsigned char)needle[i];
        if (a >= 'A' && a <= 'Z') a += 32;
        if (b >= 'A' && b <= 'Z') b += 32;
        if (a != b) return 0;
    }
    return 1;
}

// Selects the next (dir > 0) or previous match from `from`, wrapping around.
static void find_from(HokkaDevToolsUI *ui, HokkaDtEditBuf *eb, size_t from, int dir) {
    size_t n = strlen(ui->find_text);
    if (!n || n > eb->len) return;
    size_t last = eb->len - n;
    if (dir > 0 && from > last) from = 0;
    if (dir < 0) from = (from == 0 || from - 1 > last) ? last : from - 1;
    for (size_t k = 0; k <= last; k++) {
        size_t p = dir > 0 ? (from + k) % (last + 1) : (from + last + 1 - k) % (last + 1);
        if (!ed_at(eb, p, ui->find_text, n)) continue;
        eb->anchor = p;
        eb->caret = p + n;
        code_reveal(ui, eb);
        return;
    }
}

// Enter / arrows of the find bar: step from the selection.
static void find_step(HokkaDevToolsUI *ui, HokkaDtEditBuf *eb, int dir) {
    size_t a = eb->caret < eb->anchor ? eb->caret : eb->anchor;
    size_t b = eb->caret < eb->anchor ? eb->anchor : eb->caret;
    find_from(ui, eb, dir > 0 ? b : a, dir);
}

// Replaces the selected match, then moves to the next one.
static void find_replace_one(HokkaDevToolsUI *ui, HokkaDtEditBuf *eb) {
    size_t n = strlen(ui->find_text);
    size_t a = eb->caret < eb->anchor ? eb->caret : eb->anchor;
    size_t b = eb->caret < eb->anchor ? eb->anchor : eb->caret;
    if (b - a == n && ed_at(eb, a, ui->find_text, n)) {
        (void)hokka_devtools_edit_replace(eb, a, n, ui->sub_text, strlen(ui->sub_text));
        eb->caret = eb->anchor = a + strlen(ui->sub_text);
    }
    find_step(ui, eb, 1);
}

// Replaces every match as one undo step; returns how many.
static uint32_t find_replace_all(HokkaDevToolsUI *ui, HokkaDtEditBuf *eb) {
    size_t n = strlen(ui->find_text), rn = strlen(ui->sub_text);
    if (!n) return 0;
    char *out = (char *)malloc(eb->len + (eb->len / n) * rn + 1);
    if (!out) return 0;
    size_t o = 0;
    uint32_t count = 0;
    for (size_t p = 0; p < eb->len; ) {
        if (ed_at(eb, p, ui->find_text, n)) { memcpy(out + o, ui->sub_text, rn); o += rn; p += n; count++; }
        else out[o++] = eb->text[p++];
    }
    if (count) {
        (void)hokka_devtools_edit_replace(eb, 0, eb->len, out, o);
        if (eb->caret > eb->len) eb->caret = eb->len;
        eb->anchor = eb->caret;
    }
    free(out);
    return count;
}

// Runs one find-bar button.
static void find_button(HokkaDevToolsUI *ui, HokkaDevTools *dt, HokkaDtEditBuf *eb, int btn_id) {
    if (btn_id == FIND_PREV) find_step(ui, eb, -1);
    else if (btn_id == FIND_NEXT) find_step(ui, eb, 1);
    else if (btn_id == FIND_ONE) find_replace_one(ui, eb);
    else if (btn_id == FIND_ALL) {
        uint32_t k = find_replace_all(ui, eb);
        snprintf(dt->edit_status, sizeof(dt->edit_status), "%u yer değiştirildi", k);
    } else {
        ui->find_open = 0;
        ui->find_field = -1;
    }
}

// Opens the find bar (replace row too when `with_replace`), seeded from a
// one-line selection.
static void find_start(HokkaDevToolsUI *ui, const HokkaDtEditBuf *eb, int with_replace) {
    size_t a = eb->caret < eb->anchor ? eb->caret : eb->anchor;
    size_t b = eb->caret < eb->anchor ? eb->anchor : eb->caret;
    if (b > a && b - a < sizeof(ui->find_text) && !memchr(eb->text + a, '\n', b - a)) {
        memcpy(ui->find_text, eb->text + a, b - a);
        ui->find_text[b - a] = '\0';
    }
    ui->code_focused = 1;
    ui->find_open = 1;
    if (with_replace) ui->find_replace = 1;
    ui->find_field = 0;
}

// Appends typed or pasted bytes to the focused find field (one line only).
static void find_type(HokkaDevToolsUI *ui, HokkaDtEditBuf *eb, const char *s, size_t n) {
    char *dst = ui->find_field == 1 ? ui->sub_text : ui->find_text;
    size_t cur = strlen(dst), take = 0;
    while (take < n && s[take] != '\n' && s[take] != '\r' && s[take]) take++;
    if (cur + take >= sizeof(ui->find_text)) return;
    memcpy(dst + cur, s, take);
    dst[cur + take] = '\0';
    if (ui->find_field == 0) find_from(ui, eb, eb->caret < eb->anchor ? eb->caret : eb->anchor, 1);
}

// Keys while a find field has the keyboard. Returns 1 if consumed.
static int find_on_key(HokkaDevToolsUI *ui, HokkaDevTools *dt, HokkaDtEditBuf *eb,
                       int key, int accel, int shift, HokkaDevToolsAction *act) {
    if (accel) {
        if (key == 'V') { act->kind = HOKKA_DT_ACT_PASTE; return 1; }
        return 0;                                            // Ctrl+S, Ctrl+Z… work as usual
    }
    char *dst = ui->find_field == 1 ? ui->sub_text : ui->find_text;
    switch (key) {
    case HOKKA_DT_KEY_ESCAPE: find_button(ui, dt, eb, FIND_CLOSE); break;
    case HOKKA_DT_KEY_RETURN: find_button(ui, dt, eb, ui->find_field == 1 ? FIND_ONE : (shift ? FIND_PREV : FIND_NEXT)); break;
    case HOKKA_DT_KEY_TAB:    if (ui->find_replace) ui->find_field ^= 1; break;
    case HOKKA_DT_KEY_BACKSPACE: {
        size_t len = strlen(dst);
        while (len > 0 && ((unsigned char)dst[len - 1] & 0xC0u) == 0x80u) len--;
        if (len > 0) dst[len - 1] = '\0';
        break;
    }
    default: break;               // other keys must not edit the file behind the bar
    }
    return 1;
}

// Handles a key while the Kod editor has focus. Returns 1 if consumed and
// fills `act` (REDRAW, or a clipboard / save request for the host).
static int code_on_key(HokkaDevToolsUI *ui, HokkaDevTools *dt, int key, int mods, HokkaDevToolsAction *act) {
    HokkaDtEditBuf *eb = active_edit(dt);
    if (!eb) { ui->code_focused = 0; return 0; }
    int accel = (mods & (HOKKA_DT_MOD_CTRL | HOKKA_DT_MOD_META)) != 0;
    int shift = (mods & HOKKA_DT_MOD_SHIFT) != 0;
    if (key >= 'a' && key <= 'z') key -= 32;
    act->kind = HOKKA_DT_ACT_REDRAW;
    ui->caret_off = 0;
    if (ui->find_open && ui->find_field >= 0 && find_on_key(ui, dt, eb, key, accel, shift, act)) return 1;
    if (accel && key == HOKKA_DT_KEY_RETURN && ui->find_open) { find_button(ui, dt, eb, FIND_ALL); return 1; }

    // 1. Shortcuts: undo/redo, select all, clipboard (the host owns it).
    if (accel && key >= 'A' && key <= 'Z') {
        switch (key) {
        case 'Z': (void)hokka_devtools_edit_undo(eb, shift ? 1 : -1); break;
        case 'Y': (void)hokka_devtools_edit_undo(eb, 1); break;
        case 'A': eb->anchor = 0; eb->caret = eb->len; return 1;
        case 'C': act->kind = HOKKA_DT_ACT_COPY_SELECTION; return 1;
        case 'X': act->kind = HOKKA_DT_ACT_COPY_SELECTION; act->int_arg = 1; return 1;  // host deletes after copying
        case 'V': act->kind = HOKKA_DT_ACT_PASTE; return 1;
        default: act->kind = HOKKA_DT_ACT_NONE; return 0;                             // Ctrl+S etc.: caller
        }
        code_reveal(ui, eb);
        return 1;
    }

    // 2. Caret movement.
    if (code_move(ui, eb, key, accel, shift)) { code_reveal(ui, eb); return 1; }

    // 3. Editing keys.
    size_t a = eb->caret < eb->anchor ? eb->caret : eb->anchor;
    size_t b = eb->caret < eb->anchor ? eb->anchor : eb->caret;
    switch (key) {
    case HOKKA_DT_KEY_BACKSPACE:
        if (a == b) a = accel ? ed_word_left(eb->text, a) : ed_prev(eb->text, a);
        (void)hokka_devtools_edit_replace(eb, a, b - a, "", 0);
        break;
    case HOKKA_DT_KEY_DELETE:
        if (a == b) b = accel ? ed_word_right(eb->text, eb->len, b) : ed_next(eb->text, eb->len, b);
        (void)hokka_devtools_edit_replace(eb, a, b - a, "", 0);
        break;
    case HOKKA_DT_KEY_RETURN: ed_newline(eb); break;
    case HOKKA_DT_KEY_TAB:    ed_indent(eb, shift); break;
    case HOKKA_DT_KEY_ESCAPE:
        if (ui->find_open) ui->find_open = 0;
        else ui->code_focused = 0;
        return 1;
    default: act->kind = HOKKA_DT_ACT_NONE; return 0;
    }
    code_reveal(ui, eb);
    return 1;
}

// Width of the first `n` bytes of a code line as draw_code_line lays them out.
static float code_prefix_w(const HokkaDevToolsPainter *pt, const char *src, size_t n) {
    char line[2048];
    size_t ln = 0;
    for (size_t i = 0; i < n && ln + 4 < sizeof(line); i++) {
        if (src[i] == '\t') { memcpy(line + ln, "    ", 4); ln += 4; }
        else if (src[i] != '\r') line[ln++] = src[i];
    }
    line[ln] = '\0';
    return ln ? p_measure(pt, line, 12.0f, 400, 1) : 0.0f;
}

// One labelled input of the find bar.
static void find_input(HokkaDevToolsUI *ui, const HokkaDevToolsPainter *pt, const HokkaDevToolsPalette *c,
                       float x, float y, float w, int field, const char *text, const char *placeholder) {
    int on = ui->code_focused && ui->find_field == field;
    p_rrect(pt, x, y + 3.0f, w, 22.0f, 5.0f, c->field);
    p_stroke_rrect(pt, x, y + 3.0f, w, 22.0f, 5.0f, 1.0f, on ? c->taze : c->line);
    p_text(pt, x + 7.0f, y + 3.0f, w - 14.0f, 22.0f, text[0] ? text : placeholder, 11.5f, 400, 1, text[0] ? c->ink : c->soft);
    if (on && !ui->caret_off) {
        float tw = text[0] ? p_measure(pt, text, 11.5f, 400, 1) : 0.0f;
        if (tw < w - 14.0f) p_rect(pt, x + 7.0f + tw, y + 7.0f, 1.5f, 14.0f, c->taze);
    }
    add_hit(ui, x, y, w, 28.0f, HIT_FIND_FIELD, field, NULL);
}

// One find-bar button; returns the x after it.
static float find_btn(HokkaDevToolsUI *ui, const HokkaDevToolsPainter *pt, const HokkaDevToolsPalette *c,
                      float x, float y, float w, const char *label, int id) {
    if (hovered(ui, x, y + 3.0f, w, 22.0f)) p_rrect(pt, x, y + 3.0f, w, 22.0f, 5.0f, hover_bg(c));
    float tw = p_measure(pt, label, 11.5f, 500, 0);
    p_text(pt, x + (w - tw) * 0.5f, y + 3.0f, tw + 1.0f, 22.0f, label, 11.5f, 500, 0, c->ink);
    add_hit(ui, x, y, w, 28.0f, HIT_FIND_BTN, id, NULL);
    return x + w + 2.0f;
}

// Draws the Ctrl+F / Ctrl+H bar and returns its height (0 when closed).
static float render_find_bar(HokkaDevToolsUI *ui, const HokkaDevToolsPainter *pt, const HokkaDevToolsPalette *c,
                             const HokkaDtEditBuf *eb, float x, float y, float w) {
    if (!ui->find_open) return 0.0f;
    float h = ui->find_replace ? 56.0f : 28.0f;
    p_rect(pt, x, y, w, h, c->side);
    p_line(pt, x, y + h - 0.5f, x + w, y + h - 0.5f, 1.0f, c->line);
    float iw = clampf(w - 190.0f, 60.0f, 260.0f);
    find_input(ui, pt, c, x + 10.0f, y, iw, 0, ui->find_text, "Bul");

    // "3/7": which match is selected, out of how many.
    size_t n = strlen(ui->find_text), a = 0;
    uint32_t total = 0, at = 0;
    if (eb) a = eb->caret < eb->anchor ? eb->caret : eb->anchor;
    for (size_t p = 0; eb && n && p + n <= eb->len; ) {
        if (ed_at(eb, p, ui->find_text, n)) { total++; if (p == a) at = total; p += n; }
        else p++;
    }
    char count[32] = "";
    if (n) {
        if (total) snprintf(count, sizeof(count), "%u/%u", at, total);
        else snprintf(count, sizeof(count), "yok");
    }
    float bx = x + iw + 16.0f;
    p_text(pt, bx, y, 52.0f, 28.0f, count, 11.0f, 500, 0, c->soft);
    bx += 54.0f;
    bx = find_btn(ui, pt, c, bx, y, 24.0f, "‹", FIND_PREV);
    bx = find_btn(ui, pt, c, bx, y, 24.0f, "›", FIND_NEXT);
    (void)find_btn(ui, pt, c, bx, y, 24.0f, "×", FIND_CLOSE);
    if (ui->find_replace) {
        find_input(ui, pt, c, x + 10.0f, y + 28.0f, iw, 1, ui->sub_text, "Değiştir");
        float rx = find_btn(ui, pt, c, x + iw + 16.0f, y + 28.0f, 64.0f, "Değiştir", FIND_ONE);
        (void)find_btn(ui, pt, c, rx, y + 28.0f, 48.0f, "Tümü", FIND_ALL);
    }
    return h;
}

// Renders the Kod debugger pane: paused card, call stack, breakpoints.
static void render_kod_detail(HokkaDevToolsUI *ui, const HokkaDevTools *dt,
                              const HokkaDevToolsPainter *pt, const HokkaDevToolsPalette *c,
                              float dx, float dy, float dw) {
    // 1. State card: paused (warn) or ready.
    float bh = dt->kod_paused ? 52.0f : 34.0f;
    p_rrect(pt, dx, dy, dw, bh, 12.0f, dt->kod_paused ? with_alpha(c->warn, 0x24) : c->card);
    p_stroke_rrect(pt, dx, dy, dw, bh, 12.0f, 1.0f, dt->kod_paused ? with_alpha(c->warn, 0x40) : c->line);
    if (dt->kod_paused) {
        p_text(pt, dx + 12.0f, dy + 8.0f, dw - 24.0f, 16.0f, "DURAKLADI", 10.5f, 700, 0, c->warn);
        p_text(pt, dx + 12.0f, dy + 26.0f, dw - 24.0f, 18.0f, dt->kod_pause_reason, 12.0f, 500, 0, c->ink);
    } else {
        p_text(pt, dx + 12.0f, dy, dw - 24.0f, bh, "Hata ayıklayıcı hazır", 12.0f, 500, 0, c->soft);
    }
    dy += bh;

    // 2. Call stack: the latest error's stack, one frame per line ("at f (file:l)").
    sec(pt, c, dx, &dy, dw, "ÇAĞRI YIĞINI");
    const HokkaDtLogEntry *err = NULL;
    for (uint32_t i = dt->log_count; i-- > 0;) {
        if (dt->logs[i].level == HOKKA_DT_LOG_ERROR) { err = &dt->logs[i]; break; }
    }
    int frames = 0;
    if (err && err->stack[0]) {
        const char *p = err->stack;
        while (*p && frames < 6) {
            const char *nl = strchr(p, '\n');
            size_t n = nl ? (size_t)(nl - p) : strlen(p);
            char fr[192];
            const char *s = p;
            while (n && (*s == ' ' || *s == '\t')) { s++; n--; }
            if (n >= 3 && strncmp(s, "at ", 3) == 0) { s += 3; n -= 3; }
            if (n >= sizeof(fr)) n = sizeof(fr) - 1;
            memcpy(fr, s, n);
            fr[n] = '\0';
            if (fr[0]) {
                row_bg(ui, pt, c, dx - 6.0f, dy, dw + 12.0f, 22.0f, frames == 0);
                p_text(pt, dx + 4.0f, dy, dw - 8.0f, 22.0f, fr, 11.5f, frames == 0 ? 500 : 400, 1,
                       frames == 0 ? c->ink : c->soft);
                dy += 22.0f;
                frames++;
            }
            if (!nl) break;
            p = nl + 1;
        }
    } else if (err) {
        char fr[200];
        snprintf(fr, sizeof(fr), "%s:%u", err->source, err->line);
        p_text(pt, dx, dy, dw, 22.0f, fr, 11.5f, 500, 1, c->ink);
        dy += 22.0f;
        frames = 1;
    }
    if (!frames) { p_text(pt, dx, dy, dw, 20.0f, "Duraklama yok.", 12.0f, 400, 0, c->soft); dy += 22.0f; }

    // 3. Breakpoints: every source with a break line.
    sec(pt, c, dx, &dy, dw, "KESME NOKTALARI");
    int bps = 0;
    for (uint32_t i = 0; i < dt->source_count; i++) {
        const HokkaDtSourceFile *sf = &dt->sources[i];
        if (!sf->break_line) continue;
        char where[200];
        snprintf(where, sizeof(where), "%s:%u", sf->name, sf->break_line);
        p_rrect(pt, dx, dy + 6.0f, 10.0f, 10.0f, 2.0f, c->taze);
        p_text(pt, dx + 18.0f, dy, dw - 18.0f, 22.0f, where, 11.5f, 400, 1, c->ink);
        add_hit(ui, dx, dy, dw, 22.0f, HIT_SOURCE_ROW, (int)i, NULL);
        dy += 22.0f;
        bps++;
    }
    if (dt->override_count) {                 // appended below the breakpoint rows
        float oy = dy + (bps ? 0.0f : 22.0f);
        sec(pt, c, dx, &oy, dw, "OVERRIDE'LAR");
        for (uint32_t i = 0; i < dt->override_count; i++, oy += 22.0f)
            p_text(pt, dx, oy, dw, 22.0f, dt->overrides[i], 11.0f, 400, 1, c->ink);
        p_text(pt, dx, oy, dw, 22.0f, "Tümünü temizle", 11.5f, 600, 0, c->taze);
        add_hit(ui, dx, oy, dw, 22.0f, HIT_CLEAR_OVERRIDES, 0, NULL);
    }
    if (!bps) p_text(pt, dx, dy, dw, 20.0f, "Yok. Hata olunca otomatik eklenir.", 12.0f, 400, 0, c->soft);
}

// Renders the Kod panel: the code view (.ctab, .cl) and the debugger pane.
// The file list lives in the Gezgin explorer.
static void render_kod_panel(HokkaDevToolsUI *ui, const HokkaDevTools *dt,
                             const HokkaDevToolsPainter *pt, const HokkaDevToolsPalette *c,
                             float y, float w, float h) {
    // Files are listed in the Gezgin explorer; this is the editor and debugger.
    float det_w = clampf(w * 0.28f, 220.0f, 300.0f);
    if (w - det_w < 360.0f) det_w = 0.0f;                     // narrow: code wins
    else det_w = det_width(ui, w, det_w);
    float code_x = 0.0f, code_w = w - det_w;
    ui->split_x = det_w > 0.0f ? code_x + code_w : w;
    if (det_w > 0.0f) p_line(pt, code_x + code_w, y, code_x + code_w, y + h, 1.0f, c->line);

    // 2. Code: tab header, then 21px lines with a 52px gutter. Editable
    //    sources show their edit buffer, with caret and selection when focused.
    p_clip(pt, code_x, y, code_w, h);
    if (dt->selected_source_idx >= 0 && (uint32_t)dt->selected_source_idx < dt->source_count) {
        const HokkaDtSourceFile *sf = &dt->sources[dt->selected_source_idx];
        const HokkaDtEditBuf *eb = NULL;
        size_t tlen = 0;
        const char *text = hokka_devtools_source_text(dt, dt->selected_source_idx, &tlen, &eb);
        int editable = source_editable(dt, dt->selected_source_idx);
        int focused = ui->code_focused && eb != NULL;
        float th = 30.0f;
        const float lh = 21.0f, gutter = 54.0f, tx = code_x + 60.0f;
        if (ui->code_src != dt->selected_source_idx) {
            ui->code_src = dt->selected_source_idx;
            ui->scroll_x = 0.0f;
        }

        // 2a. Tab: name (+ ● when unsaved), and on the right what to do next.
        char tname[200];
        snprintf(tname, sizeof(tname), "%s%s", sf->name, (eb && eb->dirty) ? "  ●" : "");
        float tw = p_measure(pt, tname, 11.5f, 500, 1) + 28.0f;
        if (tw > code_w - 8.0f) tw = code_w - 8.0f;
        p_rect(pt, code_x, y, code_w, th, c->side);
        p_rect(pt, code_x, y, tw, th, c->pane);
        p_rect(pt, code_x, y + th - 2.0f, tw, 2.0f, c->taze);
        p_text(pt, code_x + 14.0f, y, tw - 20.0f, th, tname, 11.5f, 500, 1, c->ink);
        const char *hint;
        uint32_t hcol = c->soft;
        if (eb && eb->dirty) { hint = "Kaydedilmedi · " DT_MOD "S uygula · " DT_MOD "Z geri al"; hcol = c->warn; }
        else if (dt->edit_status[0]) { hint = dt->edit_status; hcol = c->good; }
        else if (focused) hint = "Yazarak düzenle · " DT_MOD "S sayfaya uygular";
        else if (dt->override_count) hint = "Override etkin · temizlemek için tıkla";
        else if (editable) hint = "Düzenlemek için koda tıkla";
        else hint = "Salt okunur · yenile (F5), düzenlenebilsin";
        float hw = p_measure(pt, hint, 11.0f, 500, 0);
        float hmax = code_w - tw - 24.0f;
        if (hmax > 60.0f) {
            if (hw > hmax) hw = hmax;
            p_text(pt, code_x + code_w - 12.0f - hw, y, hw + 1.0f, th, hint, 11.0f, 500, 0, hcol);
            if (strncmp(hint, "Override", 8) == 0)
                add_hit(ui, code_x + code_w - 12.0f - hw, y, hw, th, HIT_CLEAR_OVERRIDES, 0, NULL);
        }
        p_line(pt, code_x, y + th - 0.5f, code_x + code_w, y + th - 0.5f, 1.0f, c->line);

        if (editable) th += render_find_bar(ui, pt, c, eb, code_x, y + th, code_w);

        // 2b. Geometry the input handlers need (window coordinates).
        ui->code_text_x = tx + ui->origin_x;
        ui->code_view_y = y + th;
        ui->code_view_h = h - th;
        ui->code_lh = lh;
        ui->code_cw = p_measure(pt, "0", 12.0f, 400, 1);
        ui->code_view_w = code_w - 68.0f;
        if (editable) add_hit(ui, code_x, y + th, code_w, h - th, HIT_CODE_AREA, 0, NULL);

        size_t lines = 0;
        uint32_t widest = 0;
        for (size_t ls = 0; text; ) {
            const char *nl = strchr(text + ls, '\n');
            size_t le = nl ? (size_t)(nl - text) : ls + strlen(text + ls);
            uint32_t col = ed_col(text, ls, le);
            if (col > widest) widest = col;
            lines++;
            if (!nl) break;
            ls = le + 1;
        }
        ui->code_max = clampf((float)lines * lh + 12.0f - (h - th), 0.0f, 1e7f);
        ui->code_max_x = clampf((float)(widest + 4) * ui->code_cw - ui->code_view_w, 0.0f, 1e7f);
        const float lx = tx - ui->scroll_x;
        size_t br_a = (size_t)-1, br_b = (size_t)-1;          // bracket pair at the caret
        if (focused) {
            br_a = eb->caret;
            br_b = ed_match(eb->text, eb->len, br_a);
            if (br_b == (size_t)-1 && eb->caret > 0) {
                br_a = eb->caret - 1;
                br_b = ed_match(eb->text, eb->len, br_a);
            }
            if (br_b == (size_t)-1) br_a = br_b;
        }

        // 2c. Lines: highlight, selection, text, caret.
        p_clip(pt, code_x, y + th, code_w, h - th);
        float cy = y + th + 6.0f - ui->scroll_left;
        size_t sa = 0, sb = 0, caret = 0;
        if (focused) {
            caret = eb->caret;
            sa = eb->caret < eb->anchor ? eb->caret : eb->anchor;
            sb = eb->caret < eb->anchor ? eb->anchor : eb->caret;
        }
        if (text && (tlen > 0 || eb)) {
            const char *p = text;
            uint32_t line = 1;
            int in_comment = 0;
            for (;;) {
                if (cy >= y + h) break;
                const char *nl = strchr(p, '\n');
                size_t lsz = nl ? (size_t)(nl - p) : strlen(p);
                size_t ls = (size_t)(p - text), le = ls + lsz;
                int stop = (!eb && sf->stop_line && line == sf->stop_line);
                int brk = (!eb && sf->break_line && line == sf->break_line);
                int vis = (cy + lh >= y + th);
                int cur = focused && caret >= ls && caret <= le;
                if (vis && stop) p_rect(pt, code_x, cy, code_w, lh, with_alpha(c->warn, 0x2E));
                if (vis && cur && sa == sb) p_rect(pt, code_x, cy, code_w, lh, with_alpha(c->ink, 0x0A));
                if (vis && (brk || stop)) p_rrect(pt, code_x + 10.0f, cy + 3.5f, 22.0f, 14.0f, 3.0f, c->taze);
                char lnum[16];
                snprintf(lnum, sizeof(lnum), "%u", line);
                if (vis) text_right(pt, code_x + 44.0f, cy, 40.0f, lh, lnum, 11.0f, (brk || stop || cur) ? 600 : 400, 1,
                                    (brk || stop) ? c->on_taze : (cur ? c->ink : c->soft));
                // Everything right of the gutter scrolls sideways under its own clip.
                p_clip(pt, code_x + gutter, y + th, code_w - gutter, h - th);
                if (vis && sa < sb && sa <= le && sb > ls) {        // selection on this line
                    size_t s0 = (sa > ls ? sa : ls) - ls, s1 = (sb < le ? sb : le) - ls;
                    float x0 = lx + code_prefix_w(pt, p, s0), x1 = lx + code_prefix_w(pt, p, s1);
                    if (sb > le) x1 += 6.0f;                         // newline is selected too
                    p_rect(pt, x0, cy + 1.0f, x1 - x0, lh - 2.0f, with_alpha(c->taze, 0x47));
                }
                for (int k = 0; vis && k < 2; k++) {
                    size_t br = k ? br_b : br_a;
                    if (br == (size_t)-1 || br < ls || br >= le) continue;
                    p_stroke_rrect(pt, lx + code_prefix_w(pt, p, br - ls), cy + 2.0f, ui->code_cw, lh - 4.0f,
                                   2.0f, 1.0f, c->taze);
                }
                draw_code_line(pt, c, lx, code_x + code_w - 8.0f, cy, lh, p, lsz, sf->is_html, &in_comment);
                if (vis && cur && !ui->caret_off && !(ui->find_open && ui->find_field >= 0))
                    p_rect(pt, lx + code_prefix_w(pt, p, caret - ls) - 0.5f, cy + 2.0f, 2.0f, lh - 4.0f, c->taze);
                p_unclip(pt);
                if (!nl) break;
                p = nl + 1;
                line++;
                cy += lh;
            }
        } else {
            p_text(pt, code_x + 16.0f, y + th + 12.0f, code_w - 32.0f, 20.0f,
                   "Kaynak henüz yüklenmedi.", 12.0f, 400, 0, c->soft);
        }
        p_unclip(pt);
    }
    p_unclip(pt);

    if (det_w > 0.0f) {
        p_clip(pt, code_x + code_w, y, det_w, h);
        render_kod_detail(ui, dt, pt, c, code_x + code_w + 16.0f, y + 14.0f - ui->scroll_right, det_w - 32.0f);
        p_unclip(pt);
    }
}

// ----------------------------------------------------------------------------
// Zaman (Performance)
// ----------------------------------------------------------------------------

// Returns the frame at logical position `pos` (0 = oldest kept), or NULL.
static const HokkaDtFrameSample *frame_at(const HokkaDevTools *dt, int pos) {
    if (pos < 0 || (uint32_t)pos >= dt->frame_count) return NULL;
    uint32_t idx = (dt->frame_head + HOKKA_DT_FRAME_RING_CAP - dt->frame_count + (uint32_t)pos) % HOKKA_DT_FRAME_RING_CAP;
    return &dt->frames[idx];
}

// Lane title: bold name plus a dim note, on its own 24px line.
static void lane_title(const HokkaDevToolsPainter *pt, const HokkaDevToolsPalette *c,
                       float x, float y, float xmax, const char *name, const char *note) {
    run(pt, &x, xmax, y, 24.0f, name, 12.0f, 600, 0, c->ink, 8.0f);
    run(pt, &x, xmax, y, 24.0f, note, 11.5f, 400, 0, c->soft, 0.0f);
}

// One flame bar (21px, r3): `col` mixed into the pane, label inside when it fits.
static void flame_bar(const HokkaDevToolsPainter *pt, const HokkaDevToolsPalette *c,
                      float x, float y, float w, uint32_t col, float t, const char *label, int bold) {
    if (w < 1.0f) return;
    p_rrect(pt, x, y, w - 1.0f, 21.0f, 3.0f, mix_rgb(c->pane, col & 0x00FFFFFFu, t) | 0xFF000000u);
    if (label && w > p_measure(pt, label, 11.0f, bold ? 600 : 500, 0) + 10.0f) {
        p_text(pt, x + 6.0f, y, w - 10.0f, 21.0f, label, 11.0f, bold ? 600 : 500, 0, c->ink);
    }
}

// Renders the selected frame's detail: verdict, stage breakdown, frame plan, bench.
static void render_zaman_detail(HokkaDevToolsUI *ui, const HokkaDevTools *dt,
                                const HokkaDevToolsPainter *pt, const HokkaDevToolsPalette *c,
                                const HokkaDtFrameSample *fs, float dx, float dy, float dw) {
    if (!fs) { p_text(pt, dx, dy, dw, 20.0f, "Henüz kare yok.", 12.0f, 400, 0, c->soft); return; }
    char fh[32], fb[64];
    snprintf(fh, sizeof(fh), "Kare #%u", fs->frame_id);
    float x = dx;
    run(pt, &x, dx + dw, dy, 24.0f, fh, 15.0f, 600, 0, c->ink, 8.0f);
    if (fs->total_ms > 8.3f) snprintf(fb, sizeof(fb), "%.1f ms · bütçenin %.1f katı", fs->total_ms, fs->total_ms / 8.3f);
    else snprintf(fb, sizeof(fb), "%.1f ms · bütçe içinde", fs->total_ms);
    run(pt, &x, dx + dw, dy, 24.0f, fb, 12.0f, 500, 0, fs->total_ms > 8.3f ? c->bad : c->good, 0.0f);
    dy += 30.0f;

    // 1. Lead: which stage cost the most.
    struct { const char *n; float ms; } st[6] = {
        { "Düzen", fs->layout_ms }, { "Sahne", fs->scene_ms }, { "Kare planı", fs->frame_plan_ms },
        { "CPU raster", fs->raster_ms }, { "Yükleme", fs->upload_ms }, { "GPU sunum", fs->gpu_present_ms }
    };
    int big = 0;
    for (int k = 1; k < 6; k++) if (st[k].ms > st[big].ms) big = k;
    if (fs->total_ms > 0.05f) {
        char lead[160];
        snprintf(lead, sizeof(lead), "En büyük pay %s: %.1f ms, karenin %%%.0f'i.", st[big].n, st[big].ms,
                 100.0f * st[big].ms / fs->total_ms);
        dy += text_wrap(pt, dx, dy, dw, 18.0f, lead, 12.0f, 400, 0, c->soft, 3);
    }

    // 2. Breakdown and frame plan.
    sec(pt, c, dx, &dy, dw, "DAĞILIM");
    for (int k = 0; k < 6; k++) {
        char v[24];
        snprintf(v, sizeof(v), "%.2f ms", st[k].ms);
        kv(pt, c, dx, &dy, dw, st[k].n, v, 1, k == big ? c->ink : c->soft);
    }
    sec(pt, c, dx, &dy, dw, "KARE PLANI");
    char p0[24], p1[24], p2[24];
    snprintf(p0, sizeof(p0), "%u ilkel", fs->plan_stats.total_items);
    snprintf(p1, sizeof(p1), "%u", fs->plan_stats.drawn_items);
    snprintf(p2, sizeof(p2), "%u", fs->plan_stats.culled_items);
    kv(pt, c, dx, &dy, dw, "sahnede", p0, 0, c->ink);
    kv(pt, c, dx, &dy, dw, "çizilen", p1, 0, c->ink);
    kv(pt, c, dx, &dy, dw, "atlanan", p2, 0, c->ink);

    dy += 10.0f;
    float bx = dx;
    btn(ui, pt, c, &bx, &dy, dx, dx + dw, dt->scroll_bench_running ? "Ölçülüyor…" : "Kaydırma testi · 8 sn",
        0, HIT_ACT_BTN, ACT_SCROLL_BENCH, NULL, c->ink);
}

// Renders the Zaman panel: frames lane (bars + dashed budget), main-thread flame,
// GPU lane, vitals row, and the frame detail.
static void render_zaman_panel(HokkaDevToolsUI *ui, const HokkaDevTools *dt,
                               const HokkaDevToolsPainter *pt, const HokkaDevToolsPalette *c,
                               float y, float w, float h) {
    float det_w = det_width(ui, w, clampf(w * 0.32f, 250.0f, 330.0f));
    float lw = w - det_w;
    ui->split_x = lw;
    p_line(pt, lw, y, lw, y + h, 1.0f, c->line);
    const float x0 = DT_PAD, cw = lw - 2.0f * DT_PAD;
    uint32_t n = dt->frame_count;
    int sel = dt->selected_frame_pos;
    if (sel < 0 || (uint32_t)sel >= n) sel = n ? (int)n - 1 : -1;   // -1 = latest
    const HokkaDtFrameSample *fs = frame_at(dt, sel);

    // 1. Frames lane: bars on a shared scale, dashed 8.3 ms budget line.
    float ly = y + 6.0f;
    lane_title(pt, c, x0, ly, lw - DT_PAD, "Kareler", "ms · bütçe 8.3 (120 Hz)");
    ly += 26.0f;
    const float chart_h = 84.0f;
    float max_ms = 16.6f;
    for (uint32_t i = 0; i < n; i++) { const HokkaDtFrameSample *f = frame_at(dt, (int)i); if (f->total_ms > max_ms) max_ms = f->total_ms; }
    float budget_y = ly + chart_h - (8.3f / max_ms) * chart_h;
    float slot = cw / (float)HOKKA_DT_FRAME_RING_CAP;
    for (uint32_t i = 0; i < n; i++) {
        const HokkaDtFrameSample *f = frame_at(dt, (int)i);
        float bh = clampf((f->total_ms / max_ms) * chart_h, 2.0f, chart_h);
        float bx = x0 + (float)i * slot, bw = slot > 3.0f ? slot - 2.0f : slot;
        int on = ((int)i == sel);
        uint32_t col = on ? c->bad : f->total_ms > 8.3f ? c->warn : with_alpha(c->taze, 0x73);
        p_rrect(pt, bx, ly + chart_h - bh, bw, bh, 2.0f, col);
        if (on) p_stroke_rrect(pt, bx - 1.0f, ly + chart_h - bh - 1.0f, bw + 2.0f, bh + 2.0f, 3.0f, 1.0f, c->ink);
        add_hit(ui, bx, ly, slot, chart_h, HIT_FRAME_BAR, (int)i, NULL);
    }
    p_dashed_hline(pt, x0, x0 + cw, budget_y, with_alpha(c->ink, 0x66));
    text_right(pt, x0 + cw, budget_y - 16.0f, 60.0f, 14.0f, "8.3", 10.5f, 500, 1, c->soft);
    if (!n) p_text(pt, x0, ly, cw, chart_h, "Kare kaydı yok; sayfayı kaydır ya da testi başlat.", 12.0f, 400, 0, c->soft);
    ly += chart_h + 12.0f;
    p_line(pt, 0, ly, lw, ly, 1.0f, c->line);

    // 2. Main thread: task, stages, raster split.
    ly += 6.0f;
    char note[64] = "";
    if (fs) snprintf(note, sizeof(note), "kare #%u · %.1f ms", fs->frame_id, fs->total_ms);
    lane_title(pt, c, x0, ly, lw - DT_PAD, "Ana iş parçacığı", note);
    ly += 28.0f;
    if (fs) {
        float sum = fs->layout_ms + fs->scene_ms + fs->frame_plan_ms + fs->raster_ms + fs->upload_ms;
        float tot = fs->total_ms > sum ? fs->total_ms : sum;
        if (tot < 0.05f) tot = 1.0f;
        char task[48];
        snprintf(task, sizeof(task), "Görev · %.1f ms", fs->total_ms);
        flame_bar(pt, c, x0, ly, cw * (sum > 0.0f ? sum / tot : 1.0f), c->soft, 0.22f, task, 1);
        struct { const char *n; float ms; uint32_t col; float t; } sg[5] = {
            { "Düzen", fs->layout_ms, DT_VIOLET, 0.30f }, { "Sahne", fs->scene_ms, c->taze, 0.30f },
            { "Plan", fs->frame_plan_ms, c->taze, 0.18f }, { "CPU raster", fs->raster_ms, c->warn, 0.38f },
            { "Yükleme", fs->upload_ms, DT_TEAL, 0.30f }
        };
        float sx = x0, rx = 0.0f, rw = 0.0f;
        for (int k = 0; k < 5; k++) {
            float sw = (sg[k].ms / tot) * cw;
            if (sg[k].ms > 0.0f && sw < 3.0f) sw = 3.0f;
            if (k == 3) { rx = sx; rw = sw; }
            flame_bar(pt, c, sx, ly + 24.0f, sw, sg[k].col, sg[k].t, sg[k].n, k == 3);
            sx += sw;
        }
        float rs = fs->raster_text_ms + fs->raster_image_ms + fs->raster_rect_ms;
        if (rw > 6.0f && rs > 0.0001f) {
            struct { const char *n; float ms; } rsub[3] = {
                { "Metin", fs->raster_text_ms }, { "Görüntü", fs->raster_image_ms }, { "Dikdörtgen", fs->raster_rect_ms }
            };
            float qx = rx;
            for (int k = 0; k < 3; k++) {
                float qw = (rsub[k].ms / rs) * rw;
                flame_bar(pt, c, qx, ly + 48.0f, qw, c->warn, 0.20f, rsub[k].n, 0);
                qx += qw;
            }
        }
        ly += 76.0f;
        p_line(pt, 0, ly, lw, ly, 1.0f, c->line);

        // 3. GPU lane: present at the end of the frame.
        ly += 6.0f;
        lane_title(pt, c, x0, ly, lw - DT_PAD, "GPU", "sunum");
        ly += 28.0f;
        float gw = clampf((fs->gpu_present_ms / tot) * cw, fs->gpu_present_ms > 0.0f ? 50.0f : 0.0f, cw * 0.5f);
        char gl[32];
        snprintf(gl, sizeof(gl), "Sun %.1f", fs->gpu_present_ms);
        flame_bar(pt, c, x0 + cw - gw, ly, gw, DT_TEAL, 0.30f, gl, 0);
        ly += 30.0f;
    } else {
        ly += 30.0f;
    }
    p_line(pt, 0, ly, lw, ly, 1.0f, c->line);

    // 4. Vitals row: label soft, figure bold.
    ly += 4.0f;
    char v0[24], v1[24], v2[24], v3[24], v4[24];
    snprintf(v0, sizeof(v0), "%.2f sn", dt->lcp_ms / 1000.0f);
    snprintf(v1, sizeof(v1), "%.2f", dt->cls);
    snprintf(v2, sizeof(v2), "%.0f ms", dt->inp_ms);
    snprintf(v3, sizeof(v3), "%.1f ms", dt->p50_ms);
    snprintf(v4, sizeof(v4), "%.1f ms", dt->p95_ms);
    const char *vl[5] = { "LCP", "CLS", "INP", "p50", "p95" };
    const char *vv[5] = { v0, v1, v2, v3, v4 };
    float vx = x0;
    for (int k = 0; k < 5; k++) {
        run(pt, &vx, lw - DT_PAD, ly, 30.0f, vl[k], 12.0f, 400, 0, c->soft, 5.0f);
        run(pt, &vx, lw - DT_PAD, ly, 30.0f, vv[k], 12.0f, 600, 0, c->ink, 18.0f);
    }

    p_clip(pt, lw, y, det_w, h);
    render_zaman_detail(ui, dt, pt, c, fs, lw + 16.0f, y + 14.0f - ui->scroll_right, det_w - 32.0f);
    p_unclip(pt);
}

// ----------------------------------------------------------------------------
// Bellek (Memory)
// ----------------------------------------------------------------------------

// Renders the Bellek panel: total + release button, stacked bar, ledger, JS heap.
static void render_bellek_panel(HokkaDevToolsUI *ui, const HokkaDevTools *dt,
                                const HokkaDevToolsPainter *pt, const HokkaDevToolsPalette *c,
                                float y, float w, float h) {
    ui->split_x = w;
    p_clip(pt, 0, y, w, h);
    float ty = y + 6.0f - ui->scroll_left;
    const float x0 = DT_PAD, cw = w - 2.0f * DT_PAD;

    // 1. Total (.big) and the primary release action.
    char tot[32], rec[32], rb[64], sub[160];
    format_kb_mb(dt->total_mem_bytes, tot, sizeof(tot));
    format_kb_mb(dt->total_reclaimable_bytes, rec, sizeof(rec));
    snprintf(rb, sizeof(rb), "Şimdi %s bırak", rec);
    snprintf(sub, sizeof(sub), "sekme %u · %s", dt->tab_idx, dt->doc_origin[0] ? dt->doc_origin : hokka_l10n_text(HOKKA_L10N_ID_DEVTOOLS_LOCAL));
    float x = x0;
    float bw = p_measure(pt, rb, 12.0f, 500, 0) + 20.0f;
    run(pt, &x, w - DT_PAD - bw - 12.0f, ty, 34.0f, tot, 24.0f, 600, 0, c->ink, 10.0f);
    run(pt, &x, w - DT_PAD - bw - 12.0f, ty + 3.0f, 34.0f, sub, 12.0f, 400, 0, c->soft, 0.0f);
    if (dt->total_reclaimable_bytes > 0) {
        float bx = w - DT_PAD - bw, by = ty + 4.0f;
        btn(ui, pt, c, &bx, &by, bx, w, rb, 1, HIT_ACT_BTN, ACT_RECLAIM_MEM, NULL, c->ink);
    }
    ty += 44.0f;

    if (dt->bellek_subtab != 1) {
        // 2. Stacked bar: one segment per ledger item, 2px gaps.
        double denom = dt->total_mem_bytes ? (double)dt->total_mem_bytes : 1.0;
        float sx = x0;
        for (int i = 0; i < HOKKA_DT_LEDGER_COUNT; i++) {
            float sw = (float)((double)dt->ledger[i].bytes / denom) * cw;
            if (dt->ledger[i].bytes && sw < 3.0f) sw = 3.0f;
            if (sw <= 0.0f) continue;
            if (sx + sw > x0 + cw) sw = x0 + cw - sx;
            p_rrect(pt, sx, ty, sw > 2.0f ? sw - 2.0f : sw, 14.0f, 3.0f, dt->ledger[i].color_argb);
            sx += sw;
        }
        ty += 26.0f;

        // 3. Ledger (.mem): 40 ref | 170 name | 70 size | reason | 90 reclaimable.
        float c_ref = x0, c_name = c_ref + 40.0f + 10.0f, c_size = c_name + 170.0f + 10.0f;
        float c_why = c_size + 70.0f + 10.0f, c_rec = w - DT_PAD;
        int show_why = (c_rec - 90.0f - c_why) > 80.0f;
        p_text(pt, c_ref, ty, 40.0f, 26.0f, "ref", 11.0f, 400, 0, c->soft);
        p_text(pt, c_name, ty, 170.0f, 26.0f, "ne", 11.0f, 400, 0, c->soft);
        text_right(pt, c_size + 70.0f, ty, 70.0f, 26.0f, "boyut", 11.0f, 400, 0, c->soft);
        if (show_why) p_text(pt, c_why, ty, c_rec - 100.0f - c_why, 26.0f, "neden tutuluyor", 11.0f, 400, 0, c->soft);
        text_right(pt, c_rec, ty, 90.0f, 26.0f, "bırakılabilir", 11.0f, 400, 0, c->soft);
        p_line(pt, 0, ty + 25.5f, w, ty + 25.5f, 1.0f, c->line);
        ty += 28.0f;
        for (int i = 0; i < HOKKA_DT_LEDGER_COUNT; i++) {
            const HokkaDtMemoryItem *m = &dt->ledger[i];
            const float rh = 28.0f;
            row_bg(ui, pt, c, 4.0f, ty, w - 8.0f, rh, i == dt->selected_ledger_idx);
            char sz[24], rv[24];
            format_kb_mb(m->bytes, sz, sizeof(sz));
            if (m->reclaimable_bytes) format_kb_mb(m->reclaimable_bytes, rv, sizeof(rv));
            else snprintf(rv, sizeof(rv), "—");
            p_text(pt, c_ref, ty, 40.0f, rh, m->ref, 11.0f, 500, 1, c->soft);
            p_rrect(pt, c_name, ty + 9.5f, 9.0f, 9.0f, 2.5f, m->color_argb);
            p_text(pt, c_name + 16.0f, ty, 154.0f, rh, m->name, 12.0f, 500, 0, c->ink);
            text_right(pt, c_size + 70.0f, ty, 70.0f, rh, sz, 11.5f, 600, 1, c->ink);
            if (show_why) p_text(pt, c_why, ty, c_rec - 100.0f - c_why, rh, m->reason, 12.0f, 400, 0, c->soft);
            text_right(pt, c_rec, ty, 90.0f, rh, rv, 11.5f, 600, 1, m->reclaimable_bytes ? c->good : c->soft);
            add_hit(ui, 0, ty, w, rh, HIT_LEDGER_ROW, i, NULL);
            ty += rh;
        }
    }

    // 4. JS heap (V8).
    sec(pt, c, x0, &ty, cw, "JS YIĞINI (V8)");
    if (dt->v8_heap.valid && dt->v8_heap.total_heap_bytes) {
        char u[24], t[24], l[24], d[32];
        format_kb_mb(dt->v8_heap.used_heap_bytes, u, sizeof(u));
        format_kb_mb(dt->v8_heap.total_heap_bytes, t, sizeof(t));
        format_kb_mb(dt->v8_heap.heap_limit_bytes, l, sizeof(l));
        uint64_t ad = (uint64_t)(dt->v8_heap_delta_bytes < 0 ? -dt->v8_heap_delta_bytes : dt->v8_heap_delta_bytes);
        char dm[24];
        format_kb_mb(ad, dm, sizeof(dm));
        snprintf(d, sizeof(d), "%s%s", dt->v8_heap_delta_bytes < 0 ? "−" : "+", dm);
        kv(pt, c, x0, &ty, cw, "kullanılan", u, 1, c->ink);
        kv(pt, c, x0, &ty, cw, "ayrılan", t, 1, c->ink);
        kv(pt, c, x0, &ty, cw, "sınır", l, 1, c->soft);
        kv(pt, c, x0, &ty, cw, "son değişim", d, 1, dt->v8_heap_delta_bytes > 0 ? c->warn : c->good);
    } else {
        p_text(pt, x0, ty, cw, 20.0f, "JS kapalı ya da betik çalışmadı.", 12.0f, 400, 0, c->soft);
    }
    p_unclip(pt);
}

// ----------------------------------------------------------------------------
// Sahne (Scene IR)
// ----------------------------------------------------------------------------

// Name of a scene primitive kind, as the design prints it.
static const char *prim_kind_name(uint8_t k) {
    return k == 2 ? "metin dizisi" : k == 3 ? "görüntü" : "dikdörtgen";
}

// Renders the Sahne panel: counts list, wireframe card, legend, primitive detail.
static void render_sahne_panel(HokkaDevToolsUI *ui, const HokkaDevTools *dt,
                               const HokkaDevToolsPainter *pt, const HokkaDevToolsPalette *c,
                               float y, float w, float h) {
    float left_w = (w < 760.0f) ? 168.0f : 200.0f;
    if (ui->sahne_user_w > 0.0f) left_w = clampf(ui->sahne_user_w, 120.0f, w * 0.4f > 120.0f ? w * 0.4f : 120.0f);
    ui->sahne_cur_w = left_w;
    float det_w = det_width(ui, w - left_w + 168.0f, clampf(w * 0.30f, 230.0f, 320.0f));
    float mid_x = left_w, mid_w = w - left_w - det_w;
    ui->split_x = mid_x + mid_w;
    p_rect(pt, 0, y, left_w, h, c->side);
    p_line(pt, left_w, y, left_w, y + h, 1.0f, c->line);
    p_line(pt, mid_x + mid_w, y, mid_x + mid_w, y + h, 1.0f, c->line);

    // 1. Counts.
    struct { const char *n; uint32_t v; } rows[5] = {
        { "Metin dizisi", dt->scene_text_count }, { "Dikdörtgen", dt->scene_rect_count },
        { "Kenarlık", dt->scene_border_count }, { "Kırpma", dt->scene_clip_count },
        { "Görüntü", dt->scene_image_count }
    };
    float ry = y + 8.0f;
    for (int i = 0; i < 5; i++) {
        char num[16];
        snprintf(num, sizeof(num), "%u", rows[i].v);
        p_text(pt, 12.0f, ry, left_w - 60.0f, DT_ROW_H, rows[i].n, 12.0f, 400, 0, c->ink);
        text_right(pt, left_w - 12.0f, ry, 48.0f, DT_ROW_H, num, 11.5f, 600, 1, c->ink);
        ry += DT_ROW_H;
    }
    p_line(pt, 12.0f, ry + 4.0f, left_w - 12.0f, ry + 4.0f, 1.0f, c->line);
    ry += 8.0f;
    char tot[16], vis[16], cul[16];
    snprintf(tot, sizeof(tot), "%u", dt->scene_count);
    snprintf(vis, sizeof(vis), "%u", dt->scene_visible_count);
    snprintf(cul, sizeof(cul), "%u", dt->scene_culled_count);
    p_text(pt, 12.0f, ry, left_w - 60.0f, DT_ROW_H, "Toplam", 12.0f, 600, 0, c->ink);
    text_right(pt, left_w - 12.0f, ry, 48.0f, DT_ROW_H, tot, 11.5f, 700, 1, c->ink);
    ry += DT_ROW_H;
    p_text(pt, 12.0f, ry, left_w - 60.0f, DT_ROW_H, "bu karede", 12.0f, 400, 0, c->soft);
    text_right(pt, left_w - 12.0f, ry, 48.0f, DT_ROW_H, vis, 11.5f, 500, 1, c->soft);
    ry += DT_ROW_H;
    p_text(pt, 12.0f, ry, left_w - 60.0f, DT_ROW_H, "atlanan", 12.0f, 400, 0, c->soft);
    text_right(pt, left_w - 12.0f, ry, 48.0f, DT_ROW_H, cul, 11.5f, 500, 1, c->soft);

    // 2. Wireframe card, scaled to the scene bounds.
    const float legend_h = 28.0f;
    float wx = mid_x + 16.0f, wy = y + 14.0f, ww = mid_w - 32.0f, wh = h - 28.0f - legend_h;
    if (ww > 40.0f && wh > 40.0f) {
        p_rrect(pt, wx, wy, ww, wh, 12.0f, c->card);
        p_stroke_rrect(pt, wx, wy, ww, wh, 12.0f, 1.0f, c->line);
        float mx = 1.0f, my = 1.0f;
        for (uint32_t i = 0; i < dt->scene_count; i++) {
            const HokkaDtScenePrim *sp = &dt->scene_prims[i];
            if (sp->x + sp->w > mx) mx = sp->x + sp->w;
            if (sp->y + sp->h > my) my = sp->y + sp->h;
        }
        float s = fminf((ww - 32.0f) / mx, (wh - 40.0f) / my);
        if (s <= 0.0f) s = 1.0f;
        float ox = wx + (ww - mx * s) * 0.5f, oy = wy + 24.0f;
        int has_sel = 0;
        float sel_x = 0.0f, sel_y = 0.0f;
        uint32_t sel_ref = 0;
        p_clip(pt, wx, wy, ww, wh);
        for (uint32_t i = 0; i < dt->scene_count && i < 400; i++) {
            const HokkaDtScenePrim *sp = &dt->scene_prims[i];
            float rx = ox + sp->x * s, rr = oy + sp->y * s;
            float rw = sp->w * s < 2.0f ? 2.0f : sp->w * s, rh = sp->h * s < 2.0f ? 2.0f : sp->h * s;
            int on = ((int)i == dt->selected_scene_idx);
            uint32_t col = sp->kind == 3 ? DT_TEAL : sp->kind == 2 ? with_alpha(c->taze, 0x8C) : c->line;
            if (on) {
                p_rrect(pt, rx, rr, rw, rh, 2.0f, c->row_on);
                p_stroke_rrect(pt, rx, rr, rw, rh, 2.0f, 2.0f, c->taze);
                has_sel = 1; sel_x = rx; sel_y = rr; sel_ref = sp->index;
            } else if (sp->culled) {
                p_dashed_rect(pt, rx, rr, rw, rh, with_alpha(c->soft, 0x66));
            } else {
                if (sp->kind == 3) p_rrect(pt, rx, rr, rw, rh, 2.0f, with_alpha(DT_TEAL, 0x1F));
                p_stroke_rrect(pt, rx, rr, rw, rh, 2.0f, 1.0f, col);
            }
            add_hit(ui, rx, rr, rw, rh, HIT_SCENE_PRIM, (int)i, NULL);
        }
        if (has_sel) {
            char pill[16];
            snprintf(pill, sizeof(pill), "@p%u", sel_ref);
            float pw = p_measure(pt, pill, 10.5f, 600, 1) + 12.0f;
            float px = clampf(sel_x, wx + 4.0f, wx + ww - pw - 4.0f);
            float py = sel_y - 20.0f >= wy + 4.0f ? sel_y - 20.0f : sel_y + 2.0f;
            p_rrect(pt, px, py, pw, 17.0f, 8.5f, c->taze);
            p_text(pt, px + 6.0f, py, pw - 12.0f, 17.0f, pill, 10.5f, 600, 1, c->on_taze);
        }
        p_unclip(pt);

        // 3. Legend under the card.
        float gx = wx, gy = wy + wh + 6.0f;
        struct { const char *n; uint32_t col; int dashed; } lg[4] = {
            { "metin", with_alpha(c->taze, 0x8C), 0 }, { "görüntü", DT_TEAL, 0 },
            { "dikdörtgen", c->line, 0 }, { "atlandı", with_alpha(c->soft, 0x66), 1 }
        };
        for (int k = 0; k < 4; k++) {
            if (gx + 17.0f + p_measure(pt, lg[k].n, 11.5f, 400, 0) > wx + ww) break;   // narrow: drop the rest
            if (lg[k].dashed) p_dashed_rect(pt, gx, gy + 8.0f, 12.0f, 9.0f, lg[k].col);
            else p_stroke_rrect(pt, gx, gy + 8.0f, 12.0f, 9.0f, 2.0f, 1.2f, lg[k].col);
            gx += 17.0f;
            run(pt, &gx, wx + ww, gy, 24.0f, lg[k].n, 11.5f, 400, 0, c->soft, 14.0f);
        }
    }

    // 4. Detail.
    float dx = mid_x + mid_w + 16.0f, dw = det_w - 32.0f, dy = y + 14.0f - ui->scroll_right;
    p_clip(pt, mid_x + mid_w, y, det_w, h);
    if (dt->selected_scene_idx >= 0 && (uint32_t)dt->selected_scene_idx < dt->scene_count) {
        const HokkaDtScenePrim *sp = &dt->scene_prims[dt->selected_scene_idx];
        char pref[16], bnd[64], clr[16], node[24];
        snprintf(pref, sizeof(pref), "@p%u", sp->index);
        float x = dx;
        run(pt, &x, dx + dw - 40.0f, dy, 24.0f, prim_kind_name(sp->kind), 15.0f, 600, 0, c->ink, 8.0f);
        run(pt, &x, dx + dw, dy, 24.0f, pref, 11.0f, 500, 1, c->soft, 0.0f);
        dy += 28.0f;
        if (sp->text_preview[0]) {
            char q[128];
            snprintf(q, sizeof(q), "“%s”", sp->text_preview);
            dy += text_wrap(pt, dx, dy, dw, 18.0f, q, 12.0f, 400, 0, c->soft, 2);
        }
        sec(pt, c, dx, &dy, dw, "İLKEL");
        snprintf(bnd, sizeof(bnd), "%.0f, %.0f · %.0f × %.0f", sp->x, sp->y, sp->w, sp->h);
        snprintf(clr, sizeof(clr), "#%06X", sp->color_argb & 0xFFFFFFu);
        kv(pt, c, dx, &dy, dw, "sınır", bnd, 1, c->ink);
        if (sp->font_family[0]) {
            char f[96];
            snprintf(f, sizeof(f), "%s · %.0f px", sp->font_family, sp->font_size);
            kv(pt, c, dx, &dy, dw, "font", f, 0, c->ink);
        }
        kv(pt, c, dx, &dy, dw, "renk", clr, 1, c->ink);
        kv(pt, c, dx, &dy, dw, "durum", sp->culled ? "atlandı (görünüm dışı)" : "çizildi", 0, sp->culled ? c->soft : c->good);
        if (sp->dom_slot != UINT32_MAX) {
            float kw = (dw < 260.0f) ? 88.0f : 112.0f;
            snprintf(node, sizeof(node), "@n%u", sp->dom_slot);
            p_text(pt, dx, dy, kw, 18.0f, "kaynak", 12.0f, 400, 0, c->soft);
            float lx = dx + kw + 10.0f, ex = lx;
            run(pt, &ex, dx + dw, dy, 18.0f, node, 11.5f, 500, 1, c->taze, 6.0f);
            run(pt, &ex, dx + dw, dy, 18.0f, "→ Sayfa", 12.0f, 500, 0, c->taze, 0.0f);
            add_hit(ui, lx, dy, ex - lx, 18.0f, HIT_REF_LINK, 0, node);
            dy += 23.0f;
        }
    } else {
        p_text(pt, dx, dy, dw, 20.0f, "Çizimden bir ilkel seç.", 12.0f, 400, 0, c->soft);
    }
    p_unclip(pt);
}

// ----------------------------------------------------------------------------
// Denetim (Issues)
// ----------------------------------------------------------------------------

// Level word and colour for an issue kind.
static const char *issue_level(const HokkaDevToolsPalette *c, HokkaDevToolsIssueKind k, uint32_t *col) {
    switch (k) {
    case HOKKA_DT_ISSUE_ERROR:  *col = c->bad;  return "hata";
    case HOKKA_DT_ISSUE_WARN:   *col = c->warn; return "uyarı";
    case HOKKA_DT_ISSUE_MEMORY: *col = c->soft; return "bellek";
    default:                    *col = c->soft; return "erişim";
    }
}

// Renders the Denetim panel: issue rows (.iss) with a jump link, and the summary pane.
static void render_denetim_panel(HokkaDevToolsUI *ui, const HokkaDevTools *dt,
                                 const HokkaDevToolsPainter *pt, const HokkaDevToolsPalette *c,
                                 float y, float w, float h) {
    float det_w = det_width(ui, w, clampf(w * 0.30f, 240.0f, 300.0f));
    float lw = w - det_w;
    ui->split_x = lw;
    p_line(pt, lw, y, lw, y + h, 1.0f, c->line);

    p_clip(pt, 0, y, lw, h);
    float ry = y - ui->scroll_left;
    int shown = 0;
    for (uint32_t i = 0; i < dt->issue_count; i++) {
        const HokkaDtIssue *is = &dt->issues[i];
        if (dt->issue_filter == 1 && is->kind != HOKKA_DT_ISSUE_ERROR) continue;
        if (dt->issue_filter == 2 && is->kind != HOKKA_DT_ISSUE_MEMORY) continue;
        if (dt->issue_filter == 3 && is->kind != HOKKA_DT_ISSUE_ACCESS) continue;
        const float rh = is->detail[0] ? 58.0f : 40.0f;
        shown++;
        if (ry + rh >= y && ry <= y + h) {
            uint32_t lc;
            const char *lv = issue_level(c, is->kind, &lc);
            int on = ((int)i == dt->selected_issue_idx);
            if (on) p_rect(pt, 0, ry, lw, rh, c->row_on);
            else if (hovered(ui, 0, ry, lw, rh)) p_rect(pt, 0, ry, lw, rh, hover_bg(c));
            if (on) p_rect(pt, 0, ry, 2.5f, rh, c->taze);
            char go[40];
            snprintf(go, sizeof(go), "%s →", hokka_devtools_panel_name(is->target_panel));
            float gw = p_measure(pt, go, 12.0f, 500, 0) + 16.0f;
            p_text(pt, DT_PAD, ry + 11.0f, 52.0f, 18.0f, lv, 11.0f, 600, 0, lc);
            float tx = DT_PAD + 52.0f + 12.0f, tmax = lw - DT_PAD - gw - 8.0f;
            float x = tx;
            run(pt, &x, tmax, ry + 11.0f, 18.0f, is->title, 12.5f, 600, 0, c->ink, 8.0f);
            run(pt, &x, tmax, ry + 11.0f, 18.0f, is->ref, 11.0f, 500, 1, c->soft, 0.0f);
            if (is->detail[0]) p_text(pt, tx, ry + 31.0f, tmax - tx, 18.0f, is->detail, 12.0f, 400, 0, c->soft);
            int hot = hovered(ui, lw - DT_PAD - gw, ry + 8.0f, gw, 26.0f);
            if (hot) p_rrect(pt, lw - DT_PAD - gw, ry + 8.0f, gw, 26.0f, 6.0f, with_alpha(c->taze, 0x1F));
            p_text(pt, lw - DT_PAD - gw + 8.0f, ry + 8.0f, gw - 16.0f, 26.0f, go, 12.0f, 500, 0, c->taze);
            add_hit(ui, 0, ry, lw, rh, HIT_ISSUE_ROW, (int)i, NULL);
            add_hit(ui, lw - DT_PAD - gw, ry + 8.0f, gw, 26.0f, HIT_ISSUE_JUMP, (int)i, NULL);
            p_line(pt, 0, ry + rh - 0.5f, lw, ry + rh - 0.5f, 1.0f, c->line);
        }
        ry += rh;
    }
    if (!shown) p_text(pt, DT_PAD, y + 12.0f, lw - 28.0f, 20.0f, "Sorun yok.", 12.0f, 400, 0, c->soft);
    p_unclip(pt);

    // Summary pane: counts, connection, and a note on what was checked.
    float dx = lw + 16.0f, dw = det_w - 32.0f, dy = y + 2.0f - ui->scroll_right;
    p_clip(pt, lw, y, det_w, h);
    sec(pt, c, dx, &dy, dw, "ÖZET");
    char s[4][16];
    for (int k = 0; k < 4; k++) snprintf(s[k], sizeof(s[k]), "%d", count_issues(dt, k));
    kv(pt, c, dx, &dy, dw, "hata", s[0], 0, count_issues(dt, 0) ? c->bad : c->ink);
    kv(pt, c, dx, &dy, dw, "uyarı", s[1], 0, count_issues(dt, 1) ? c->warn : c->ink);
    kv(pt, c, dx, &dy, dw, "bellek", s[2], 0, c->ink);
    kv(pt, c, dx, &dy, dw, "erişim", s[3], 0, c->ink);
    sec(pt, c, dx, &dy, dw, "BAĞLANTI");
    kv(pt, c, dx, &dy, dw, "protokol", dt->tls_protocol[0] ? dt->tls_protocol : hokka_l10n_text(HOKKA_L10N_ID_DEVTOOLS_LOCAL), 0, c->ink);
    kv(pt, c, dx, &dy, dw, "sertifika", dt->tls_cert_valid ? "geçerli" : "yok", 0, dt->tls_cert_valid ? c->good : c->warn);
    kv(pt, c, dx, &dy, dw, "karışık içerik", dt->mixed_content ? "var" : "yok", 0, dt->mixed_content ? c->bad : c->ink);
    sec(pt, c, dx, &dy, dw, "SON TAM DENETİM");
    text_wrap(pt, dx, dy, dw, 18.0f, "Puan yok: her satır bir düzeltme. Sayfa her yüklendiğinde yeniden bakılır.",
              12.0f, 400, 0, c->soft, 4);
    p_unclip(pt);
}

// ----------------------------------------------------------------------------
// Depo (Storage)
// ----------------------------------------------------------------------------

// Renders the Depo panel: category list with counts, entry table, connection view.
static void render_depo_panel(HokkaDevToolsUI *ui, const HokkaDevTools *dt,
                              const HokkaDevToolsPainter *pt, const HokkaDevToolsPalette *c,
                              float y, float w, float h) {
    // Categories are picked in the Gezgin explorer (DEPO section).
    const float side_w = 0.0f;
    ui->split_x = w;

    float tx = side_w + DT_PAD, tw = w - side_w - 2.0f * DT_PAD;
    if (dt->depo_category != 3) tw -= 100.0f;                 // "düzenle  sil" at the right edge
    if (dt->depo_category == 3) {
        float dy = y + 2.0f;
        sec(pt, c, tx, &dy, tw, "BAĞLANTI VE SERTİFİKA");
        kv(pt, c, tx, &dy, tw, "köken", dt->doc_origin[0] ? dt->doc_origin : dt->doc_url, 1, c->ink);
        kv(pt, c, tx, &dy, tw, "protokol", dt->tls_protocol[0] ? dt->tls_protocol : hokka_l10n_text(HOKKA_L10N_ID_DEVTOOLS_LOCAL_FILE), 0, c->ink);
        kv(pt, c, tx, &dy, tw, "sertifika", dt->tls_cert_valid ? "geçerli" : "yok", 0, dt->tls_cert_valid ? c->good : c->warn);
        return;
    }

    // 2. Table: ad | değer | alan | süre | bayraklar (dropped when narrow).
    float c0 = tx, w0 = clampf(tw * 0.22f, 90.0f, 160.0f);
    float c1 = c0 + w0 + 10.0f, w1 = clampf(tw * 0.30f, 90.0f, 240.0f);
    float c2 = c1 + w1 + 10.0f, w2 = clampf(tw * 0.20f, 80.0f, 160.0f);
    float c3 = c2 + w2 + 10.0f, w3 = 80.0f;
    float c4 = c3 + w3 + 10.0f, w4 = tx + tw - c4;
    int show_flags = w4 >= 60.0f;
    const float hh = 28.0f;
    p_text(pt, c0, y, w0, hh, "ad", 11.0f, 400, 0, c->soft);
    p_text(pt, c1, y, w1, hh, "değer", 11.0f, 400, 0, c->soft);
    p_text(pt, c2, y, w2, hh, "alan", 11.0f, 400, 0, c->soft);
    p_text(pt, c3, y, w3, hh, "süre", 11.0f, 400, 0, c->soft);
    if (show_flags) p_text(pt, c4, y, w4, hh, "bayraklar", 11.0f, 400, 0, c->soft);
    p_line(pt, side_w, y + hh - 0.5f, w, y + hh - 0.5f, 1.0f, c->line);

    p_clip(pt, side_w, y + hh, w - side_w, h - hh);
    float ry = y + hh + 2.0f - ui->scroll_left;
    int shown = 0;
    for (uint32_t i = 0; i < dt->storage_count; i++) {
        const HokkaDtStorageItem *it = &dt->storage[i];
        if (it->kind != (uint8_t)dt->depo_category) continue;
        row_bg(ui, pt, c, side_w + 4.0f, ry, w - side_w - 8.0f, 26.0f, 0);
        p_text(pt, c0, ry, w0, 26.0f, it->key, 11.5f, 500, 1, c->ink);
        p_text(pt, c1, ry, w1, 26.0f, it->value, 11.5f, 400, 1, c->str);
        p_text(pt, c2, ry, w2, 26.0f, it->domain, 11.5f, 400, 1, c->soft);
        p_text(pt, c3, ry, w3, 26.0f, it->expires, 11.5f, 400, 1, c->soft);
        if (show_flags) p_text(pt, c4, ry, w4, 26.0f, it->flags, 11.5f, 400, 1, c->soft);
        // A cut-off key would name another entry, so it gets no actions.
        if (strlen(it->key) + 1 < sizeof(it->key) && ry >= y + hh && ry + 26.0f <= y + h) {
            float ax = tx + tw + 8.0f;
            p_text(pt, ax, ry, 54.0f, 26.0f, "düzenle", 11.5f, 500, 0, c->taze);
            add_hit(ui, ax, ry, 54.0f, 26.0f, HIT_STORE_EDIT, (int)i, NULL);
            p_text(pt, ax + 62.0f, ry, 28.0f, 26.0f, "sil", 11.5f, 500, 0, c->bad);
            add_hit(ui, ax + 62.0f, ry, 30.0f, 26.0f, HIT_STORE_DEL, (int)i, NULL);
        }
        ry += 26.0f;
        shown++;
    }
    if (!shown) {
        p_text(pt, c0, ry + 6.0f, tw, 20.0f, "Bu depoda kayıt yok.", 12.0f, 400, 0, c->soft);
        ry += 32.0f;
    }
    p_unclip(pt);
}

// ----------------------------------------------------------------------------
// Metin view, console dock, Ortam popover
// ----------------------------------------------------------------------------

// Renders the Metin plain-text view of the current panel.
static void render_text_view(HokkaDevToolsUI *ui, const HokkaDevTools *dt,
                             const HokkaDevToolsPainter *pt, const HokkaDevToolsPalette *c,
                             float y, float w, float h) {
    char buf[8192];
    size_t n = hokka_devtools_format_panel_text(dt, ui->panel, buf, sizeof(buf));
    ui->split_x = w;
    p_clip(pt, 0, y, w, h);
    float ly = y + 10.0f - ui->scroll_left;
    const char *p = buf, *end = buf + n;
    while (p < end && ly < y + h) {
        const char *nl = (const char *)memchr(p, '\n', (size_t)(end - p));
        const char *le = nl ? nl : end;
        if (ly + 19.0f >= y) {
            char line[320];
            size_t ln = (size_t)(le - p);
            if (ln >= sizeof(line)) ln = sizeof(line) - 1;
            memcpy(line, p, ln);
            line[ln] = '\0';
            p_text(pt, 18.0f, ly, w - 36.0f, 19.0f, line, 12.0f, 400, 1, c->ink);
        }
        p = nl ? nl + 1 : end;
        ly += 19.0f;
    }
    p_unclip(pt);
}

// Renders the bottom panel (VS Code style): KONSOL / SORUNLAR / AĞ tabs with
// count pills and a close button, the chosen tab's rows, and a prompt.
static void render_dock(HokkaDevToolsUI *ui, const HokkaDevTools *dt,
                        const HokkaDevToolsPainter *pt, const HokkaDevToolsPalette *c,
                        float y, float w, float h) {
    p_rect(pt, 0, y, w, h, c->pane);
    p_line(pt, 0, y + 0.5f, w, y + 0.5f, 1.0f, c->line);

    // 1. Tabs (VS Code panel): uppercase label, count pill, close at right.
    static const char *const tabs[3] = { "KONSOL", "SORUNLAR", "AĞ" };
    int counts[3] = { (int)dt->log_count, (int)dt->issue_count, (int)dt->net_count };
    float tx = 8.0f;
    for (int i = 0; i < 3; i++) {
        char cnt[12];
        snprintf(cnt, sizeof(cnt), "%d", counts[i]);
        int on = (ui->dock_tab == i), hot = 0;
        float lw = p_measure(pt, tabs[i], 11.0f, 600, 0), cw = p_measure(pt, cnt, 10.5f, 600, 0) + 10.0f;
        float tw = lw + (counts[i] ? cw + 6.0f : 0.0f) + 16.0f;
        hot = hovered(ui, tx, y, tw, 30.0f);
        if (on) p_rect(pt, tx + 6.0f, y + 28.0f, tw - 12.0f, 2.0f, c->taze);
        p_text(pt, tx + 8.0f, y, lw + 1.0f, 30.0f, tabs[i], 11.0f, 600, 0, (on || hot) ? c->ink : c->soft);
        if (counts[i]) {
            float px = tx + 8.0f + lw + 6.0f;
            int bad = (i == 1 && count_issues(dt, HOKKA_DT_ISSUE_ERROR)) ||
                      (i == 0 && count_logs(dt, HOKKA_DT_LOG_ERROR));
            p_rrect(pt, px, y + 8.0f, cw, 14.0f, 7.0f, bad ? c->bad : with_alpha(c->ink, 0x1F));
            p_text(pt, px + 5.0f, y + 8.0f, cw - 10.0f + 1.0f, 14.0f, cnt, 10.5f, 600, 0, bad ? c->on_taze : c->ink);
        }
        add_hit(ui, tx, y, tw, 30.0f, HIT_DOCK_TAB, i, NULL);
        tx += tw + 4.0f;
    }
    {   // close (×), like VS Code's panel
        float cx = w - 32.0f;
        if (hovered(ui, cx, y + 3.0f, 24.0f, 24.0f)) p_rrect(pt, cx, y + 3.0f, 24.0f, 24.0f, 5.0f, hover_bg(c));
        p_line(pt, cx + 8.0f, y + 11.0f, cx + 16.0f, y + 19.0f, 1.3f, c->soft);
        p_line(pt, cx + 16.0f, y + 11.0f, cx + 8.0f, y + 19.0f, 1.3f, c->soft);
        add_hit(ui, cx, y + 3.0f, 24.0f, 24.0f, HIT_TOGGLE_DOCK, 0, NULL);
    }

    // 2. Rows of the chosen tab, newest last, above the prompt.
    const float rh = 22.0f, ih = 30.0f;
    float top = y + 32.0f, bottom = y + h - ih;
    int fit = (int)((bottom - top) / rh);
    p_clip(pt, 0, top, w, bottom - top);
    float ry = top;
    if (ui->dock_tab == 0) {
        uint32_t s = dt->log_count > (uint32_t)fit ? dt->log_count - (uint32_t)fit : 0;
        for (uint32_t i = s; i < dt->log_count; i++, ry += rh) {
            const HokkaDtLogEntry *le = &dt->logs[i];
            int err = le->level == HOKKA_DT_LOG_ERROR, warn = le->level == HOKKA_DT_LOG_WARN;
            p_text(pt, DT_PAD, ry, 52.0f, rh, err ? "hata" : warn ? "uyarı" : "bilgi", 11.0f, 600, 0,
                   err ? c->bad : warn ? c->warn : c->soft);
            p_text(pt, DT_PAD + 64.0f, ry, w - DT_PAD * 2.0f - 64.0f, rh, le->message, 11.5f, 400, 1, c->ink);
        }
    } else if (ui->dock_tab == 1) {
        for (uint32_t i = 0; i < dt->issue_count && (int)i < fit; i++, ry += rh) {
            uint32_t lc;
            const char *lv = issue_level(c, dt->issues[i].kind, &lc);
            p_text(pt, DT_PAD, ry, 52.0f, rh, lv, 11.0f, 600, 0, lc);
            p_text(pt, DT_PAD + 64.0f, ry, w - DT_PAD * 2.0f - 64.0f, rh, dt->issues[i].title, 12.0f, 500, 0, c->ink);
        }
    } else {
        uint32_t s = dt->net_count > (uint32_t)fit ? dt->net_count - (uint32_t)fit : 0;
        for (uint32_t i = s; i < dt->net_count; i++, ry += rh) {
            const HokkaDtNetRequest *nr = &dt->net_reqs[i];
            char st[16];
            if (nr->blocked) snprintf(st, sizeof(st), "engel");
            else snprintf(st, sizeof(st), "%ld", nr->status_code);
            p_text(pt, DT_PAD, ry, 52.0f, rh, st, 11.5f, 600, 1, nr->ok ? c->ink : c->bad);
            p_text(pt, DT_PAD + 64.0f, ry, w - DT_PAD * 2.0f - 64.0f, rh, nr->short_name, 11.5f, 400, 1, c->ink);
        }
    }
    p_unclip(pt);

    // 3. Prompt.
    float iy = y + h - ih;
    p_line(pt, 0, iy + 0.5f, w, iy + 0.5f, 1.0f, c->line);
    p_text(pt, DT_PAD, iy, 20.0f, ih, "›", 12.0f, 500, 1, c->taze);
    float ix = DT_PAD + 22.0f;
    if (ui->repl_input[0]) run(pt, &ix, w - DT_PAD, iy, ih, ui->repl_input, 11.5f, 500, 1, c->ink, 0.0f);
    else if (!ui->repl_focused) p_text(pt, ix, iy, w - ix - DT_PAD, ih, "Konsol komutu…", 12.0f, 400, 0, c->soft);
    if (ui->repl_focused) p_rect(pt, ix + 1.0f, iy + 8.0f, 1.5f, 14.0f, c->ink);
    add_hit(ui, 0, iy, w, ih, HIT_REPL_INPUT, 0, NULL);
}

// One Ortam row: soft label in a 96px column, a segmented control beside it.
static void ortam_row(HokkaDevToolsUI *ui, const HokkaDevToolsPainter *pt, const HokkaDevToolsPalette *c,
                      float x, float *y, const char *label, const char *const *opts, int n, int on,
                      int hit_kind, const int *args) {
    p_text(pt, x, *y, 96.0f, 24.0f, label, 12.0f, 400, 0, c->soft);
    seg(ui, pt, c, x + 104.0f, *y, 24.0f, opts, n, on, hit_kind, args);
    *y += 32.0f;
}

// Renders the floating Ortam (emulation) popover under the top strip.
static void render_ortam_popover(HokkaDevToolsUI *ui, const HokkaDevTools *dt,
                                 const HokkaDevToolsPainter *pt, const HokkaDevToolsPalette *c,
                                 float top_y, float w) {
    const HokkaDevToolsOrtam *o = &dt->ortam;
    float pw = w - 16.0f < 420.0f ? w - 16.0f : 420.0f, ph = 46.0f + 5.0f * 32.0f + 2.0f + 2.0f * 23.0f + 10.0f;
    float px = w - pw - 8.0f, py = top_y + 6.0f;
    float x = px + 16.0f;

    // 1. Glass card over an opaque base so the panel below never shows through.
    p_rrect(pt, px, py, pw, ph, 14.0f, c->side);
    p_rrect(pt, px, py, pw, ph, 14.0f, with_alpha(c->ink, 0x08));
    p_stroke_rrect(pt, px, py, pw, ph, 14.0f, 1.0f, with_alpha(DT_GLASS_BD, 0x59));
    p_text(pt, x, py + 12.0f, pw - 60.0f, 22.0f, "Ortam", 14.0f, 700, 0, c->ink);
    float sx = x + p_measure(pt, "Ortam", 14.0f, 700, 0) + 8.0f;
    p_text(pt, sx, py + 13.0f, pw - (sx - px) - 40.0f, 22.0f, "tüm panellere uygulanır", 11.5f, 400, 0, c->soft);
    int hot = hovered(ui, px + pw - 36.0f, py + 10.0f, 26.0f, 26.0f);
    if (hot) p_rrect(pt, px + pw - 36.0f, py + 10.0f, 26.0f, 26.0f, 6.0f, hover_bg(c));
    p_line(pt, px + pw - 28.0f, py + 18.0f, px + pw - 18.0f, py + 28.0f, 1.4f, c->soft);
    p_line(pt, px + pw - 18.0f, py + 18.0f, px + pw - 28.0f, py + 28.0f, 1.4f, c->soft);
    add_hit(ui, px + pw - 36.0f, py + 10.0f, 26.0f, 26.0f, HIT_ORTAM_CLOSE, 0, NULL);

    // 2. One segmented row per setting.
    float ry = py + 46.0f;
    static const char *const dev[3] = { "Masaüstü", "Mobil", "Tablet" };
    static const char *const net[4] = { "Kısıtsız", "4G", "3G", "Çevrimdışı" };
    static const char *const cpu[3] = { "1×", "4×", "6×" };
    static const int cpu_v[3] = { 1, 4, 6 };
    static const char *const sch[3] = { "Açık", "Koyu", "Sistem" };
    static const char *const mot[2] = { "Normal", "Azaltılmış" };
    int cpu_on = o->cpu_slowdown == 6 ? 2 : o->cpu_slowdown == 4 ? 1 : 0;
    ortam_row(ui, pt, c, x, &ry, "cihaz", dev, 3, (int)o->device, HIT_ORTAM_DEVICE, NULL);
    ortam_row(ui, pt, c, x, &ry, "ağ", net, 4, (int)o->net_profile, HIT_ORTAM_NET, NULL);
    ortam_row(ui, pt, c, x, &ry, "işlemci", cpu, 3, cpu_on, HIT_ORTAM_CPU, cpu_v);
    ortam_row(ui, pt, c, x, &ry, "renk şeması", sch, 3, (int)o->color_scheme, HIT_ORTAM_SCHEME, NULL);
    ortam_row(ui, pt, c, x, &ry, "hareket", mot, 2, o->reduced_motion ? 1 : 0, HIT_ORTAM_MOTION, NULL);

    // 3. Read-only facts.
    char ltz[128], mb[32];
    snprintf(ltz, sizeof(ltz), "%s · %s", o->locale, o->timezone);
    snprintf(mb, sizeof(mb), "%u MB", o->memory_budget_mb);
    ry += 2.0f;
    kv(pt, c, x, &ry, pw - 32.0f, "dil · saat", ltz, 0, c->ink);
    kv(pt, c, x, &ry, pw - 32.0f, "bellek bütçesi", mb, 0, c->ink);
}

// ----------------------------------------------------------------------------
// Main render entry point
// ----------------------------------------------------------------------------

static void render_menu(HokkaDevToolsUI *ui, const HokkaDevTools *dt, const HokkaDevToolsPainter *pt,
                        const HokkaDevToolsPalette *c, float width, float height);
static void render_prompt(HokkaDevToolsUI *ui, const HokkaDevToolsPainter *pt, const HokkaDevToolsPalette *c,
                          float width, float height);
static void reveal_node(HokkaDevToolsUI *ui, HokkaDevTools *dt, int idx);

// A draggable divider: a thin accent line while hovered or being dragged.
static void splitter(HokkaDevToolsUI *ui, const HokkaDevToolsPainter *pt, const HokkaDevToolsPalette *c,
                     float x, float y, float w, float h, int kind, int drag) {
    if (hovered(ui, x, y, w, h) || ui->code_drag == drag) {
        if (w < h) p_rect(pt, x + w * 0.5f - 1.0f, y, 2.0f, h, c->taze);
        else p_rect(pt, x, y + h * 0.5f - 1.0f, w, 2.0f, c->taze);
    }
    add_hit(ui, x, y, w, h, kind, 0, NULL);
}

// Renders the complete DevTools interface into [0, width] x [0, height].
//
// Called by   each platform shell's paint handler, with its painter.
// Cost        O(visible rows); no heap allocation.
void hokka_devtools_ui_render(HokkaDevToolsUI *ui, const HokkaDevTools *dt,
                              const HokkaDevToolsPainter *painter,
                              float width, float height, int dark) {
    if (!ui || !dt || !painter || width <= 0.0f || height <= 0.0f) return;
    ui->hit_count = 0;
    ui->dark = dark;
    ui->last_w = width;
    ui->last_h = height;

    HokkaDevToolsPalette c = hokka_devtools_palette(dark);
    ui->origin_x = 0.0f;
    p_rect(painter, 0, 0, width, height, c.pane);

    // 1. Shell: top strip, activity bar (left), accent status bar (bottom).
    float top_h = render_top_bar(ui, dt, painter, &c, width);
    float status_y = height - DT_STATUS_H;
    render_activity_bar(ui, dt, painter, &c, top_h, status_y);

    // 2. Main area right of the activity bar: panels draw from x = 0 through
    //    a shifted painter, and their hits/hover use the same origin.
    DtShift shift = { NULL, DT_AB_W };
    HokkaDevToolsPainter sp;
    make_shifted(&sp, &shift, painter);
    const HokkaDevToolsPainter *mp = &sp;
    float mw = width - DT_AB_W;
    ui->origin_x = DT_AB_W;

    // 2a. Gezgin: Sayfa, Kod and Depo share an explorer tree on the left; the
    //     selected panel draws to its right through a second shift.
    float ew = 0.0f;
    ui->ws_right = 0.0f;
    if (is_workspace(ui->panel)) {
        ui->ws_last = ui->panel;
        ew = ws_width(ui, mw);
        if (ew > 0.0f) {
            ui->ws_right = DT_AB_W + ew;
            render_workspace_tree(ui, dt, mp, &c, top_h, ew, status_y - top_h);
            if (hovered(ui, ew - 6.0f, top_h, 6.0f, status_y - top_h) || ui->code_drag == 3)
                p_rect(mp, ew - 2.0f, top_h, 2.0f, status_y - top_h, c.taze);
            add_hit(ui, ew - 6.0f, top_h, 6.0f, status_y - top_h, HIT_WS_RESIZE, 0, NULL);
        }
    }
    DtShift wshift = { NULL, ew };
    HokkaDevToolsPainter wp;
    make_shifted(&wp, &wshift, mp);
    if (ew > 0.0f) mp = &wp;
    mw -= ew;
    ui->origin_x = DT_AB_W + ew;
    ui->split_x = mw * 0.64f;
    if (mw > 40.0f) {
        p_clip(mp, 0, top_h, mw, status_y - top_h);
        float dock_h = ui->dock_open ? clampf(height * 0.28f, 120.0f, 220.0f) : 0.0f;
        if (ui->dock_open && ui->dock_user_h > 0.0f)
            dock_h = clampf(ui->dock_user_h, 90.0f, height * 0.7f > 90.0f ? height * 0.7f : 90.0f);
        ui->dock_cur_h = dock_h;
        ui->det_cur_w = 0.0f;
        ui->sahne_cur_w = 0.0f;
        float body_top = render_panel_bar(ui, dt, mp, &c, top_h, mw);
        float body_h = status_y - dock_h - body_top;
        if (body_h > 20.0f) {
            if (ui->text_mode) {
                render_text_view(ui, dt, mp, &c, body_top, mw, body_h);
            } else {
                switch (ui->panel) {
                case HOKKA_DT_PANEL_SAYFA:   render_sayfa_panel(ui, dt, mp, &c, body_top, mw, body_h); break;
                case HOKKA_DT_PANEL_KONSOL:  render_konsol_panel(ui, dt, mp, &c, body_top, mw, body_h); break;
                case HOKKA_DT_PANEL_AG:      render_ag_panel(ui, dt, mp, &c, body_top, mw, body_h); break;
                case HOKKA_DT_PANEL_KOD:     render_kod_panel(ui, dt, mp, &c, body_top, mw, body_h); break;
                case HOKKA_DT_PANEL_ZAMAN:   render_zaman_panel(ui, dt, mp, &c, body_top, mw, body_h); break;
                case HOKKA_DT_PANEL_BELLEK:  render_bellek_panel(ui, dt, mp, &c, body_top, mw, body_h); break;
                case HOKKA_DT_PANEL_SAHNE:   render_sahne_panel(ui, dt, mp, &c, body_top, mw, body_h); break;
                case HOKKA_DT_PANEL_DENETIM: render_denetim_panel(ui, dt, mp, &c, body_top, mw, body_h); break;
                case HOKKA_DT_PANEL_DEPO:    render_depo_panel(ui, dt, mp, &c, body_top, mw, body_h); break;
                default: break;
                }
            }
        }
        // Dividers are recorded after the panel so their strip wins over rows.
        if (body_h > 20.0f && !ui->text_mode && ui->det_cur_w > 0.0f)
            splitter(ui, mp, &c, ui->split_x - 3.0f, body_top, 6.0f, body_h, HIT_SPLIT, 4);
        if (body_h > 20.0f && !ui->text_mode && ui->sahne_cur_w > 0.0f)
            splitter(ui, mp, &c, ui->sahne_cur_w - 3.0f, body_top, 6.0f, body_h, HIT_SAHNE_RESIZE, 7);
        if (ui->dock_open) {
            render_dock(ui, dt, mp, &c, status_y - dock_h, mw, dock_h);
            splitter(ui, mp, &c, 0.0f, status_y - dock_h - 3.0f, mw, 6.0f, HIT_DOCK_RESIZE, 5);
        }
        p_unclip(mp);
    }
    ui->split_x += DT_AB_W + ew;               // on_wheel compares window x
    ui->origin_x = 0.0f;

    // 3. Status bar, then overlays last so their hits win (on_click scans
    //    from the end): Ortam popover, activity tooltip.
    render_status_bar(ui, dt, painter, &c, width, status_y);
    if (ui->window_mode == HOKKA_DT_WIN_SIDE)
        splitter(ui, painter, &c, 0.0f, 0.0f, 5.0f, height, HIT_SIDE_RESIZE, 6);
    if (ui->ortam_open) render_ortam_popover(ui, dt, painter, &c, top_h, width);
    render_activity_tip(ui, dt, painter, &c, top_h, status_y, width);
    if (ui->menu_target) render_menu(ui, dt, painter, &c, width, height);
    if (ui->prompt_op) render_prompt(ui, painter, &c, width, height);
}

// ----------------------------------------------------------------------------
// Context menu, input box, and the commands they run
// ----------------------------------------------------------------------------

// Fills `items` with the menu for what was right-clicked; returns how many.
static int menu_items(const HokkaDevToolsUI *ui, const HokkaDevTools *dt, int *items) {
    static const int src[] = { MI_OPEN, MI_LOCATE, MI_COPY, MI_PASTE, MI_EXPORT, MI_REPLACE, MI_IMPORT, MI_NEW,
                               MI_DELETE };
    static const int asset[] = { MI_LOCATE, MI_SHOW_SOURCE, MI_COPY_URL, MI_EXPORT, MI_REPLACE, MI_DELETE };
    static const int dom[] = { MI_EDIT_TAG, MI_EDIT_TEXT, MI_EDIT_HTML, MI_ADD_CHILD, MI_ADD_AFTER, MI_DUPLICATE,
                               MI_COPY, MI_PASTE, MI_LOCATE, MI_DELETE };
    static const int text[] = { MI_EDIT_TEXT, MI_EDIT_HTML, MI_COPY, MI_LOCATE };
    static const int code[] = { MI_CUT, MI_COPY, MI_PASTE, MI_SELECT_ALL };
    static const int tree[] = { MI_NEW, MI_IMPORT };
    const int *list = tree;
    int n = 2;
    switch (ui->menu_target) {
    case MT_SOURCE: list = src; n = 9; break;
    case MT_ASSET:  list = asset; n = 6; break;
    case MT_DOM:
        if ((uint32_t)ui->menu_arg < dt->dom_count && dt->dom_nodes[ui->menu_arg].kind == 2) { list = text; n = 4; }
        else { list = dom; n = 10; }
        break;
    case MT_CODE:   list = code; n = 4; break;
    default: break;
    }
    memcpy(items, list, (size_t)n * sizeof(int));
    return n;
}

// The label of a menu entry in this menu.
static const char *menu_label(const HokkaDevToolsUI *ui, int item) {
    switch (item) {
    case MI_OPEN:        return "Aç";
    case MI_LOCATE:      return "Konumunu göster";
    case MI_SHOW_SOURCE: return "Kaynakta göster";
    case MI_COPY:        return ui->menu_target == MT_DOM ? "HTML'i kopyala" : "Kopyala";
    case MI_COPY_URL:    return "Adresi kopyala";
    case MI_CUT:         return "Kes";
    case MI_PASTE:       return ui->menu_target == MT_DOM ? "Panoyu içine yapıştır…" : "Yapıştır";
    case MI_SELECT_ALL:  return "Tümünü seç";
    case MI_EXPORT:      return "Dışa aktar (İndirilenler)";
    case MI_IMPORT:      return "Sayfaya dosya ekle…";
    case MI_REPLACE:     return "Dosyayla değiştir…";
    case MI_NEW:         return "Yeni dosya…";
    case MI_DELETE:      return ui->menu_confirm ? "Silmeyi onayla" : "Sil";
    case MI_EDIT_TAG:    return "Etiketi ve nitelikleri düzenle";
    case MI_EDIT_TEXT:   return "Metni düzenle";
    case MI_EDIT_HTML:   return "HTML olarak düzenle";
    case MI_ADD_CHILD:   return "İçine öğe ekle…";
    case MI_ADD_AFTER:   return "Sonrasına ekle…";
    case MI_DUPLICATE:   return "Çoğalt";
    default:             return "";
    }
}

// Opaque surface for menus and boxes (the card token is translucent glass).
static uint32_t popup_bg(const HokkaDevToolsPalette *c) { return mix_rgb(c->pane, c->ink & 0xFFFFFFu, 0.07f); }

// Draws the right-click menu; the full-window hit under it closes it.
static void render_menu(HokkaDevToolsUI *ui, const HokkaDevTools *dt, const HokkaDevToolsPainter *pt,
                        const HokkaDevToolsPalette *c, float width, float height) {
    int items[16], n = menu_items(ui, dt, items);
    const float rh = 23.0f, w = 218.0f, h = (float)n * rh + 8.0f;
    float x = ui->menu_x + w > width ? width - w - 2.0f : ui->menu_x;
    float y = ui->menu_y + h > height ? height - h - 2.0f : ui->menu_y;
    if (x < 0.0f) x = 0.0f;
    if (y < 0.0f) y = 0.0f;
    add_hit(ui, 0, 0, width, height, HIT_MENU_BG, 0, NULL);
    p_rrect(pt, x, y, w, h, 6.0f, popup_bg(c));
    p_stroke_rrect(pt, x, y, w, h, 6.0f, 1.0f, c->line);
    for (int i = 0; i < n; i++) {
        float ry = y + 4.0f + (float)i * rh;
        if (hovered(ui, x, ry, w, rh)) p_rect(pt, x + 3.0f, ry, w - 6.0f, rh, c->row_on);
        p_text(pt, x + 12.0f, ry, w - 20.0f, rh, menu_label(ui, items[i]), 11.5f, 500, 0,
               items[i] == MI_DELETE ? c->bad : c->ink);
        add_hit(ui, x, ry, w, rh, HIT_MENU_ITEM, items[i], NULL);
    }
}

// Draws the input box (Enter applies, Esc cancels).
// SKIP: the caret stays at the end; longer edits go through "HTML olarak düzenle".
static void render_prompt(HokkaDevToolsUI *ui, const HokkaDevToolsPainter *pt, const HokkaDevToolsPalette *c,
                          float width, float height) {
    static const char *const title[] = { "", "Etiket ve nitelikler", "Metin", "İçine eklenecek HTML",
        "Sonrasına eklenecek HTML", "Yeni dosya adı (.css, .js, .html, .txt)", "Eklenecek dosyanın yolu",
        "Yeni içeriğin dosya yolu" };
    float w = clampf(width - 40.0f, 200.0f, 620.0f), x = (width - w) * 0.5f, y = 44.0f;
    add_hit(ui, 0, 0, width, height, HIT_PROMPT_BG, 0, NULL);
    p_rrect(pt, x, y, w, 88.0f, 8.0f, popup_bg(c));
    p_stroke_rrect(pt, x, y, w, 88.0f, 8.0f, 1.0f, c->taze);
    p_text(pt, x + 12.0f, y + 6.0f, w - 24.0f, 20.0f, title[ui->prompt_op], 11.0f, 700, 0, c->soft);
    p_rrect(pt, x + 10.0f, y + 30.0f, w - 20.0f, 28.0f, 4.0f, c->field);
    // One line, showing the end of the text where the typing happens.
    char line[HOKKA_DT_PROMPT_CAP];
    size_t n = 0;
    for (const char *s = ui->prompt_text; *s && n + 1 < sizeof(line); s++)
        line[n++] = (*s == '\n' || *s == '\r' || *s == '\t') ? ' ' : *s;
    line[n] = '\0';
    float room = w - 38.0f;
    const char *shown = line;
    while (*shown && p_measure(pt, shown, 12.0f, 400, 1) > room) {
        shown++;
        while (((unsigned char)*shown & 0xC0u) == 0x80u) shown++;
    }
    p_text(pt, x + 16.0f, y + 30.0f, room + 4.0f, 28.0f, shown, 12.0f, 400, 1, c->ink);
    float cx = x + 16.0f + p_measure(pt, shown, 12.0f, 400, 1) + 1.0f;
    p_rect(pt, cx, y + 36.0f, 1.5f, 16.0f, c->taze);
    p_text(pt, x + 12.0f, y + 62.0f, w - 24.0f, 20.0f, "Enter: uygula    Esc: vazgeç", 10.5f, 500, 0, c->soft);
}

// Opens the input box with `text` already in it.
static void prompt_open(HokkaDevToolsUI *ui, int op, int arg, const char *text, size_t len) {
    ui->prompt_op = op;
    ui->prompt_arg = arg;
    ui->query_focused = ui->repl_focused = ui->code_focused = 0;
    if (len >= sizeof(ui->prompt_text)) len = 0;
    if (len) memcpy(ui->prompt_text, text, len);
    ui->prompt_text[len] = '\0';
}

// Appends typed or pasted bytes to the input box.
static int prompt_append(HokkaDevToolsUI *ui, const char *s, size_t n) {
    size_t cur = strlen(ui->prompt_text);
    if (cur + n >= sizeof(ui->prompt_text)) return 0;
    memcpy(ui->prompt_text + cur, s, n);
    ui->prompt_text[cur + n] = '\0';
    return 1;
}

// Shows `src` in the code editor with bytes [a, b) selected and in view.
static void jump_to_source(HokkaDevToolsUI *ui, HokkaDevTools *dt, int src, size_t a, size_t b) {
    if (src < 0 || (uint32_t)src >= dt->source_count) return;
    ui->panel = HOKKA_DT_PANEL_KOD;
    ui->text_mode = 0;
    dt->selected_source_idx = src;
    dt->selected_source_line = 1;
    snprintf(dt->edit_active, sizeof(dt->edit_active), "%s", dt->sources[src].name);
    ui->scroll_left = ui->scroll_x = 0.0f;
    HokkaDtEditBuf *eb = hokka_devtools_edit_open(dt, src);
    if (!eb || a > eb->len) return;
    eb->anchor = a;
    eb->caret = b <= eb->len ? b : eb->len;
    ui->code_focused = 1;
    ui->find_field = -1;
    float lh = ui->code_lh > 0.0f ? ui->code_lh : 18.0f;
    float top = (float)ed_line_of(eb->text, a) * lh - ui->last_h * 0.25f;
    ui->scroll_left = top > 0.0f ? top : 0.0f;
}

// The element's place in the HTML source (current edit buffer).
static const char *doc_range(HokkaDevTools *dt, int node, HokkaDtSrcRange *r, int *src) {
    size_t len = 0;
    *src = hokka_devtools_doc_source(dt);
    const char *text = hokka_devtools_source_text(dt, *src, &len, NULL);
    return text && hokka_devtools_source_range(dt, text, len, node, r) ? text : NULL;
}

// Highlights element `node` on the page and asks the host to scroll to it.
static void locate_node(HokkaDevToolsUI *ui, HokkaDevTools *dt, int node, HokkaDevToolsAction *act) {
    float box[4];
    if (node < 0 || (uint32_t)node >= dt->dom_count) return;
    reveal_node(ui, dt, node);
    if (!hokka_devtools_node_box(dt, node, box)) {
        snprintf(dt->edit_status, sizeof(dt->edit_status), "Bu öğe sayfada görünmüyor");
        return;
    }
    ui->pin_node = node;
    act->kind = HOKKA_DT_ACT_SCROLL_PAGE;
    act->int_arg = box[1] > 80.0f ? (int)(box[1] - 80.0f) : 0;
}

// "Where is this file used": the place in the HTML that names or holds it.
static void locate_source(HokkaDevToolsUI *ui, HokkaDevTools *dt, int idx) {
    int doc = hokka_devtools_doc_source(dt);
    size_t len = 0;
    const char *html = hokka_devtools_source_text(dt, doc, &len, NULL);
    if (idx < 0 || (uint32_t)idx >= dt->source_count) return;
    const HokkaDtSourceFile *sf = &dt->sources[idx];
    const char *what = sf->is_inline ? sf->code : url_name(sf->res_url[0] ? sf->res_url : sf->name);
    const char *hit = (idx != doc && html && what && what[0]) ? strstr(html, what) : NULL;
    if (hit) { jump_to_source(ui, dt, doc, (size_t)(hit - html), (size_t)(hit - html) + strlen(what)); return; }
    jump_to_source(ui, dt, idx, 0, 0);
    if (idx != doc) snprintf(dt->edit_status, sizeof(dt->edit_status), "HTML'de geçtiği yer bulunamadı");
}

// Opens a stylesheet (or the HTML) where an asset is named.
static void show_asset_source(HokkaDevToolsUI *ui, HokkaDevTools *dt, const HokkaDtAsset *a) {
    HokkaDtSrcRange r;
    int src = a->source_idx;
    if (a->dom_idx >= 0 && doc_range(dt, a->dom_idx, &r, &src)) {
        jump_to_source(ui, dt, src, r.start, r.open_end);
        return;
    }
    size_t len = 0;
    const char *text = hokka_devtools_source_text(dt, src, &len, NULL);
    const char *hit = text ? strstr(text, a->url) : NULL;
    if (hit) jump_to_source(ui, dt, src, (size_t)(hit - text), (size_t)(hit - text) + strlen(a->url));
}

// Starts editing element `node`: its start tag or its text in the input box;
// anything that does not fit in one box goes to the code editor instead.
static void edit_element(HokkaDevToolsUI *ui, HokkaDevTools *dt, int node, int op) {
    if (node < 0 || (uint32_t)node >= dt->dom_count) return;
    int elem = dt->dom_nodes[node].kind == 2 ? dt->dom_nodes[node].parent_idx : node;
    HokkaDtSrcRange r;
    int src;
    const char *text = doc_range(dt, elem, &r, &src);
    if (!text) {
        snprintf(dt->edit_status, sizeof(dt->edit_status), "Bu öğe HTML kaynağında yok (betikle eklenmiş olabilir)");
        return;
    }
    size_t a = op == PR_TAG ? r.start : r.open_end, b = op == PR_TAG ? r.open_end : r.close_start;
    if (b - a >= sizeof(ui->prompt_text) || (op == PR_TEXT && memchr(text + a, '<', b - a))) {
        jump_to_source(ui, dt, src, r.start, r.end);
        return;
    }
    prompt_open(ui, op, elem, text + a, b - a);
}

// Asks for a file for `cmd`: the host's open dialog, or a typed path.
static void ask_file(HokkaDevToolsUI *ui, int cmd, HokkaDevToolsAction *act) {
    if (ui->native_picker) {
        act->kind = HOKKA_DT_ACT_PICK_FILE;
        act->int_arg = cmd;
    } else {
        prompt_open(ui, cmd == HOKKA_DT_FILE_IMPORT ? PR_IMPORT : PR_REPLACE, 0, "", 0);
    }
}

// Menu entries on an element.
static void menu_dom(HokkaDevToolsUI *ui, HokkaDevTools *dt, int node, int item, HokkaDevToolsAction *act) {
    HokkaDtSrcRange r;
    int src;
    switch (item) {
    case MI_EDIT_TAG:  edit_element(ui, dt, node, PR_TAG); break;
    case MI_EDIT_TEXT: edit_element(ui, dt, node, PR_TEXT); break;
    case MI_EDIT_HTML:
        if (doc_range(dt, node, &r, &src)) jump_to_source(ui, dt, src, r.start, r.end);
        break;
    case MI_ADD_CHILD: prompt_open(ui, PR_CHILD, node, "<div></div>", 11); break;
    case MI_ADD_AFTER: prompt_open(ui, PR_AFTER, node, "<div></div>", 11); break;
    case MI_DUPLICATE:
    case MI_DELETE:
        if (hokka_devtools_element_edit(dt, node, item == MI_DELETE ? HOKKA_DT_ELEM_DELETE
                                                                    : HOKKA_DT_ELEM_DUPLICATE, NULL))
            act->kind = HOKKA_DT_ACT_APPLY_EDITS;
        break;
    case MI_COPY: {
        int elem = dt->dom_nodes[node].kind == 2 ? dt->dom_nodes[node].parent_idx : node;
        const char *text = doc_range(dt, elem, &r, &src);
        if (text) {
            hokka_devtools_set_clip(dt, text + r.start, r.end - r.start);
            act->kind = HOKKA_DT_ACT_COPY_SELECTION;
        }
        break;
    }
    case MI_PASTE:
        prompt_open(ui, PR_CHILD, node, "", 0);
        act->kind = HOKKA_DT_ACT_PASTE;
        break;
    case MI_LOCATE: locate_node(ui, dt, node, act); break;
    default: break;
    }
}

// Runs the chosen menu entry.
static HokkaDevToolsAction menu_run(HokkaDevToolsUI *ui, HokkaDevTools *dt, int item) {
    HokkaDevToolsAction act = { HOKKA_DT_ACT_REDRAW, 0, {0} };
    int target = ui->menu_target, arg = ui->menu_arg;
    if (item == MI_DELETE && !ui->menu_confirm) {       // deleting takes a second click
        ui->menu_confirm = 1;
        return act;
    }
    ui->menu_target = MT_NONE;
    ui->menu_confirm = 0;
    dt->edit_status[0] = '\0';
    ui->file_kind = target == MT_SOURCE ? HOKKA_DT_TARGET_SOURCE
                  : target == MT_ASSET ? HOKKA_DT_TARGET_ASSET : HOKKA_DT_TARGET_NONE;
    ui->file_idx = arg;

    // 1. Entries that mean the same on a file, an asset and the empty tree.
    switch (item) {
    case MI_EXPORT: act.kind = HOKKA_DT_ACT_FILE; act.int_arg = HOKKA_DT_FILE_EXPORT; return act;
    case MI_IMPORT: ask_file(ui, HOKKA_DT_FILE_IMPORT, &act); return act;
    case MI_REPLACE: ask_file(ui, HOKKA_DT_FILE_REPLACE, &act); return act;
    case MI_NEW: prompt_open(ui, PR_NEWFILE, 0, "", 0); return act;
    default: break;
    }
    if (target == MT_DOM) {
        if ((uint32_t)arg < dt->dom_count) menu_dom(ui, dt, arg, item, &act);
        return act;
    }
    if (item == MI_DELETE) { act.kind = HOKKA_DT_ACT_FILE; act.int_arg = HOKKA_DT_FILE_DELETE; return act; }

    // 2. Assets.
    if (target == MT_ASSET && (uint32_t)arg < dt->asset_count) {
        const HokkaDtAsset *a = &dt->assets[arg];
        if (item == MI_COPY_URL) {
            hokka_devtools_set_clip(dt, a->url, strlen(a->url));
            act.kind = HOKKA_DT_ACT_COPY_SELECTION;
        } else if (item == MI_LOCATE && a->dom_idx >= 0) {
            locate_node(ui, dt, a->dom_idx, &act);
        } else {
            show_asset_source(ui, dt, a);
        }
        return act;
    }

    // 3. Source files and the editor.
    if (target == MT_SOURCE && (uint32_t)arg < dt->source_count) {
        if (item == MI_LOCATE) { locate_source(ui, dt, arg); return act; }
        if (item == MI_COPY) {
            size_t len = 0;
            const char *text = hokka_devtools_source_text(dt, arg, &len, NULL);
            hokka_devtools_set_clip(dt, text, len);
            act.kind = HOKKA_DT_ACT_COPY_SELECTION;
            return act;
        }
        jump_to_source(ui, dt, arg, 0, 0);              // open; paste goes to the top of the file
        if (item == MI_PASTE) act.kind = HOKKA_DT_ACT_PASTE;
        return act;
    }
    if (target == MT_CODE) {
        HokkaDtEditBuf *eb = active_edit(dt);
        if (!eb) return act;
        ui->code_focused = 1;
        ui->find_field = -1;
        if (item == MI_SELECT_ALL) { eb->anchor = 0; eb->caret = eb->len; }
        if (item == MI_COPY || item == MI_CUT) act.kind = HOKKA_DT_ACT_COPY_SELECTION;
        if (item == MI_CUT) act.int_arg = 1;
        if (item == MI_PASTE) act.kind = HOKKA_DT_ACT_PASTE;
    }
    return act;
}

// Enter in the input box.
static HokkaDevToolsAction prompt_submit(HokkaDevToolsUI *ui, HokkaDevTools *dt) {
    HokkaDevToolsAction act = { HOKKA_DT_ACT_REDRAW, 0, {0} };
    int op = ui->prompt_op;
    ui->prompt_op = PR_NONE;
    if (op >= PR_TAG && op <= PR_AFTER) {
        static const int elem_op[] = { 0, HOKKA_DT_ELEM_SET_TAG, HOKKA_DT_ELEM_SET_TEXT, HOKKA_DT_ELEM_ADD_CHILD,
                                       HOKKA_DT_ELEM_INSERT_AFTER };
        if (hokka_devtools_element_edit(dt, ui->prompt_arg, elem_op[op], ui->prompt_text))
            act.kind = HOKKA_DT_ACT_APPLY_EDITS;
        return act;
    }
    if (!ui->prompt_text[0]) return act;
    if (strlen(ui->prompt_text) >= sizeof(act.text)) {
        snprintf(dt->edit_status, sizeof(dt->edit_status), "Yol çok uzun");
        return act;
    }
    act.kind = HOKKA_DT_ACT_FILE;
    act.int_arg = op == PR_NEWFILE ? HOKKA_DT_FILE_NEW : op == PR_IMPORT ? HOKKA_DT_FILE_IMPORT
                                                                         : HOKKA_DT_FILE_REPLACE;
    memcpy(act.text, ui->prompt_text, strlen(ui->prompt_text) + 1);
    return act;
}

HokkaDevToolsAction hokka_devtools_ui_on_context(HokkaDevToolsUI *ui, HokkaDevTools *dt, float x, float y) {
    HokkaDevToolsAction act = { HOKKA_DT_ACT_NONE, 0, {0} };
    if (!ui || !dt || ui->prompt_op) return act;
    ui->menu_target = MT_NONE;
    ui->menu_confirm = 0;
    ui->code_drag = 0;
    ui->pin_node = -1;
    act.kind = HOKKA_DT_ACT_REDRAW;
    int i = (int)ui->hit_count - 1;                     // topmost hit, looking through an open menu
    for (; i >= 0; i--) {
        const HokkaDtUiHitBox *hb = &ui->hits[i];
        if (hb->kind != HIT_MENU_BG && hb->kind != HIT_MENU_ITEM &&
            x >= hb->x && x < hb->x + hb->w && y >= hb->y && y < hb->y + hb->h) break;
    }
    int kind = i >= 0 ? ui->hits[i].kind : HIT_NONE, arg = i >= 0 ? ui->hits[i].arg : 0;
    int target = MT_NONE;
    if (kind == HIT_SOURCE_ROW) target = MT_SOURCE;
    else if (kind == HIT_ASSET_ROW) target = MT_ASSET;
    else if (kind == HIT_DOM_ROW || kind == HIT_DOM_FOLD) { target = MT_DOM; dt->selected_dom_idx = arg; }
    else if (kind == HIT_CODE_AREA) {
        HokkaDtEditBuf *eb = active_edit(dt);
        if (eb) {
            target = MT_CODE;
            size_t p = code_pos_at(ui, eb->text, eb->len, x, y);
            size_t a = eb->caret < eb->anchor ? eb->caret : eb->anchor;
            size_t b = eb->caret < eb->anchor ? eb->anchor : eb->caret;
            if (p < a || p >= b) eb->caret = eb->anchor = p;     // outside the selection: move there
            ui->code_focused = 1;
        }
    } else if (ui->ws_right > 0.0f && x >= DT_AB_W && x < ui->ws_right) {
        target = MT_TREE;
    }
    ui->menu_target = target;
    ui->menu_arg = arg;
    ui->menu_x = x;
    ui->menu_y = y;
    return act;
}

// ----------------------------------------------------------------------------
// Input handling (click, hover, wheel, key, char)
// ----------------------------------------------------------------------------

// Appends `s` to out[*n] as a double-quoted JS string. Returns 0 if it does
// not fit. Keys and values come from the page, so everything is escaped.
static int js_quote(char *out, size_t cap, size_t *n, const char *s) {
    size_t o = *n;
    if (o + 2 >= cap) return 0;
    out[o++] = '"';
    for (; *s; s++) {
        unsigned char u = (unsigned char)*s;
        if (o + 6 >= cap) return 0;
        if (u == '"' || u == '\\') { out[o++] = '\\'; out[o++] = (char)u; }
        else if (u < 32) o += (size_t)snprintf(out + o, cap - o, "\\x%02x", u);
        else out[o++] = (char)u;
    }
    out[o++] = '"';
    out[o] = '\0';
    *n = o;
    return 1;
}

// The JS that deletes (value == NULL) or sets one storage entry. Returns 0 if
// it does not fit in `out` (cap must be at least 64).
static int storage_script(const HokkaDtStorageItem *it, const char *value, char *out, size_t cap) {
    size_t n;
    if (it->kind == 0) {                                      // cookie, through document.cookie
        n = (size_t)snprintf(out, cap, "document.cookie=");
        if (!js_quote(out, cap, &n, it->key)) return 0;
        if (!value) {
            int w = snprintf(out + n, cap - n, "+\"=; expires=Thu, 01 Jan 1970 00:00:00 GMT; path=/\"");
            return w > 0 && (size_t)w < cap - n;
        }
        if (n + 8 >= cap) return 0;
        n += (size_t)snprintf(out + n, cap - n, "+\"=\"+");
        return js_quote(out, cap, &n, value);
    }
    n = (size_t)snprintf(out, cap, "%s.%s(", it->kind == 1 ? "localStorage" : "sessionStorage",
                         value ? "setItem" : "removeItem");
    if (!js_quote(out, cap, &n, it->key)) return 0;
    if (value) {
        if (n + 2 >= cap) return 0;
        out[n++] = ',';
        if (!js_quote(out, cap, &n, value)) return 0;
    }
    if (n + 2 >= cap) return 0;
    out[n++] = ')';
    out[n] = '\0';
    return 1;
}

// Maps an Ortam network profile preset to latency and offline settings.
static void apply_ortam_net_profile(HokkaDevToolsOrtam *o, HokkaDevToolsNetProfile prof) {
    o->net_profile = prof;
    if (prof == HOKKA_DT_NET_UNLIMITED) { o->added_latency_ms = 0; o->offline = 0; }
    else if (prof == HOKKA_DT_NET_FAST_4G) { o->added_latency_ms = 120; o->offline = 0; }
    else if (prof == HOKKA_DT_NET_SLOW_3G) { o->added_latency_ms = 450; o->offline = 0; }
    else { o->added_latency_ms = 0; o->offline = 1; }
}

// Starts a mouse selection when the press lands in the Kod editor.
int hokka_devtools_ui_on_press(HokkaDevToolsUI *ui, HokkaDevTools *dt,
                               float x, float y, int mods, int clicks) {
    if (!ui || !dt) return 0;
    ui->code_drag = 0;
    int i = (int)ui->hit_count - 1;                       // topmost hit wins, as in on_click
    while (i >= 0) {
        const HokkaDtUiHitBox *hb = &ui->hits[i];
        if (x >= hb->x && x < hb->x + hb->w && y >= hb->y && y < hb->y + hb->h) break;
        i--;
    }
    if (i >= 0 && ui->hits[i].kind == HIT_DOM_ROW && clicks == 2 && (uint32_t)ui->hits[i].arg < dt->dom_count) {
        int node = ui->hits[i].arg;
        dt->selected_dom_idx = node;
        edit_element(ui, dt, node, dt->dom_nodes[node].kind == 2 ? PR_TEXT : PR_TAG);
        ui->code_drag = 8;                                // swallows the release
        return 1;
    }
    if (i >= 0) {
        switch (ui->hits[i].kind) {
        case HIT_WS_RESIZE:    ui->code_drag = 3; return 1;
        case HIT_SPLIT:        ui->code_drag = 4; ui->drag_from = x; ui->drag_size = ui->det_cur_w; return 1;
        case HIT_DOCK_RESIZE:  ui->code_drag = 5; ui->drag_from = y; ui->drag_size = ui->dock_cur_h; return 1;
        case HIT_SIDE_RESIZE:  ui->code_drag = 6; ui->drag_from = x; return 1;
        case HIT_SAHNE_RESIZE: ui->code_drag = 7; ui->drag_from = x; ui->drag_size = ui->sahne_cur_w; return 1;
        default: break;
        }
    }
    if (i < 0 || ui->hits[i].kind != HIT_CODE_AREA) return 0;
    HokkaDtEditBuf *eb = active_edit(dt);
    if (!eb) return 0;

    ui->query_focused = 0;
    ui->repl_focused = 0;
    ui->code_focused = 1;
    ui->find_field = -1;
    ui->caret_off = 0;
    dt->edit_status[0] = '\0';
    size_t p = code_pos_at(ui, eb->text, eb->len, x, y);
    int shift = (mods & HOKKA_DT_MOD_SHIFT) != 0;
    if (!shift && clicks == 2) {                          // word
        size_t a = p, b = p;
        while (a > 0 && ed_word(eb->text[a - 1])) a--;
        while (b < eb->len && ed_word(eb->text[b])) b++;
        eb->anchor = a;
        eb->caret = b;
        ui->code_drag = 2;
    } else if (!shift && clicks >= 3) {                   // line with its newline
        size_t e = ed_line_end(eb->text, eb->len, p);
        eb->anchor = ed_line_start(eb->text, p);
        while (e < eb->len && eb->text[e] != '\n') e++;
        eb->caret = e < eb->len ? e + 1 : e;
        ui->code_drag = 2;
    } else {
        eb->caret = p;
        if (!shift) eb->anchor = p;
        ui->code_drag = 1;
    }
    return 1;
}

// Drags a divider or the caret end of a mouse selection to (x, y). Returns 1 to
// repaint, 2 when the side panel's width changed and the host must relayout.
int hokka_devtools_ui_on_drag(HokkaDevToolsUI *ui, HokkaDevTools *dt, float x, float y) {
    if (!ui || !dt) return 0;
    switch (ui->code_drag) {
    case 3: ui->ws_user_w = x - DT_AB_W; return 1;                    // Gezgin edge
    case 4: ui->det_user_w[ui->panel] = ui->drag_size + (ui->drag_from - x); return 1;
    case 5: ui->dock_user_h = ui->drag_size + (ui->drag_from - y); return 1;
    case 6:   // the panel's left edge moves with it, so x stays relative to the grab point
        if (x == ui->drag_from) return 0;
        ui->side_user_w = ui->side_w - (x - ui->drag_from);
        if (ui->side_user_w < 1.0f) ui->side_user_w = 1.0f;
        return 2;
    case 7: ui->sahne_user_w = ui->drag_size + (x - ui->drag_from); return 1;
    default: break;
    }
    if (ui->code_drag != 1) return 0;
    HokkaDtEditBuf *eb = active_edit(dt);
    if (!eb) return 0;
    size_t p = code_pos_at(ui, eb->text, eb->len, x, y);
    if (p == eb->caret) return 0;
    eb->caret = p;
    code_reveal(ui, eb);
    return 1;
}

// Dispatches a left mouse click at (x, y) against recorded hit rectangles.
HokkaDevToolsAction hokka_devtools_ui_on_click(HokkaDevToolsUI *ui, HokkaDevTools *dt,
                                               float x, float y) {
    HokkaDevToolsAction act = { HOKKA_DT_ACT_NONE, 0, {0} };
    if (!ui || !dt) return act;
    if (ui->code_drag) {          // release of a press on_press already handled
        ui->code_drag = 0;
        act.kind = HOKKA_DT_ACT_REDRAW;
        return act;
    }

    hokka_devtools_set_clip(dt, NULL, 0);
    ui->pin_node = -1;
    if (ui->prompt_op) {          // a click outside the box cancels it
        if (y < 44.0f || y > 132.0f) ui->prompt_op = PR_NONE;
        act.kind = HOKKA_DT_ACT_REDRAW;
        return act;
    }
    if (ui->menu_target) {
        for (int i = (int)ui->hit_count - 1; i >= 0; i--) {
            const HokkaDtUiHitBox *hb = &ui->hits[i];
            if (hb->kind == HIT_MENU_ITEM && x >= hb->x && x < hb->x + hb->w && y >= hb->y && y < hb->y + hb->h)
                return menu_run(ui, dt, hb->arg);
        }
        ui->menu_target = MT_NONE;
        act.kind = HOKKA_DT_ACT_REDRAW;
        return act;
    }

    ui->query_focused = 0;
    ui->repl_focused = 0;
    ui->code_focused = 0;

    for (int i = (int)ui->hit_count - 1; i >= 0; i--) {
        const HokkaDtUiHitBox *hb = &ui->hits[i];
        if (x < hb->x || x >= hb->x + hb->w || y < hb->y || y >= hb->y + hb->h) continue;

        switch (hb->kind) {
        case HIT_FIND_FIELD:
            ui->code_focused = 1;
            ui->find_field = hb->arg;
            act.kind = HOKKA_DT_ACT_REDRAW;
            return act;
        case HIT_FIND_BTN: {
            HokkaDtEditBuf *eb = active_edit(dt);
            ui->code_focused = 1;
            if (eb) find_button(ui, dt, eb, hb->arg);
            act.kind = HOKKA_DT_ACT_REDRAW;
            return act;
        }
        case HIT_PICK:
            ui->pick_mode = !ui->pick_mode;
            ui->pick_node = -1;
            act.kind = HOKKA_DT_ACT_REDRAW;
            if (ui->pick_mode && ui->window_mode == HOKKA_DT_WIN_MAX) {   // the page must be visible
                act.kind = HOKKA_DT_ACT_SET_WINDOW_MODE;
                act.int_arg = HOKKA_DT_WIN_SIDE;
            }
            return act;
        case HIT_CLEAR_OVERRIDES:
            act.kind = HOKKA_DT_ACT_CLEAR_OVERRIDES;
            return act;
        case HIT_STORE_DEL:
            if ((uint32_t)hb->arg < dt->storage_count &&
                storage_script(&dt->storage[hb->arg], NULL, act.text, sizeof(act.text)))
                act.kind = HOKKA_DT_ACT_EVAL_CONSOLE;
            return act;
        case HIT_STORE_EDIT:                  // put the setter in the console for the user to change
            if ((uint32_t)hb->arg < dt->storage_count) {
                const HokkaDtStorageItem *it = &dt->storage[hb->arg];
                // A cut-off value would be saved cut off: start from empty instead.
                const char *val = strlen(it->value) + 1 < sizeof(it->value) ? it->value : "";
                if (!storage_script(it, val, ui->repl_input, sizeof(ui->repl_input)) &&
                    !storage_script(it, "", ui->repl_input, sizeof(ui->repl_input))) ui->repl_input[0] = '\0';
                ui->dock_open = 1;
                ui->dock_tab = 0;
                ui->repl_focused = 1;
            }
            act.kind = HOKKA_DT_ACT_REDRAW;
            return act;
        case HIT_PANEL_TAB:
        case HIT_AB_WORKSPACE:
            ab_activate(ui, (HokkaDevToolsPanel)hb->arg);
            act.kind = HOKKA_DT_ACT_REDRAW;
            return act;
        case HIT_WS_SECTION:
            ui->ws_folded ^= 1 << hb->arg;
            act.kind = HOKKA_DT_ACT_REDRAW;
            return act;
        case HIT_WS_DOM:
            if (ui->panel != HOKKA_DT_PANEL_SAYFA) { ui->scroll_left = 0.0f; ui->scroll_right = 0.0f; }
            ui->panel = HOKKA_DT_PANEL_SAYFA;
            dt->sayfa_subtab = hb->arg;
            act.kind = HOKKA_DT_ACT_REDRAW;
            return act;
        case HIT_QUERY_PILL:
            ui->query_focused = 1;
            act.kind = HOKKA_DT_ACT_REDRAW;
            return act;
        case HIT_REPL_INPUT:
            ui->repl_focused = 1;
            act.kind = HOKKA_DT_ACT_REDRAW;
            return act;
        case HIT_SEG_VIS:
            ui->text_mode = 0;
            act.kind = HOKKA_DT_ACT_REDRAW;
            return act;
        case HIT_SEG_TXT:
            ui->text_mode = 1;
            act.kind = HOKKA_DT_ACT_REDRAW;
            return act;
        case HIT_WIN_MODE:
            ui->window_mode = (HokkaDevToolsWindowMode)hb->arg;
            act.kind = HOKKA_DT_ACT_SET_WINDOW_MODE;
            act.int_arg = hb->arg;
            return act;
        case HIT_TOGGLE_DOCK:
            ui->dock_open = !ui->dock_open;
            act.kind = HOKKA_DT_ACT_REDRAW;
            return act;
        case HIT_TOGGLE_ORTAM:
            ui->ortam_open = !ui->ortam_open;
            act.kind = HOKKA_DT_ACT_REDRAW;
            return act;
        case HIT_ORTAM_CLOSE:
            ui->ortam_open = 0;
            act.kind = HOKKA_DT_ACT_REDRAW;
            return act;
        case HIT_CHIP:
            if (ui->panel == HOKKA_DT_PANEL_SAYFA) dt->sayfa_subtab = hb->arg;
            else if (ui->panel == HOKKA_DT_PANEL_KONSOL) dt->console_filter = hb->arg;
            else if (ui->panel == HOKKA_DT_PANEL_AG) dt->net_filter = hb->arg;
            else if (ui->panel == HOKKA_DT_PANEL_BELLEK) dt->bellek_subtab = hb->arg;
            else if (ui->panel == HOKKA_DT_PANEL_DENETIM) dt->issue_filter = hb->arg;
            act.kind = HOKKA_DT_ACT_REDRAW;
            return act;
        case HIT_DOM_FOLD:
            if ((uint32_t)hb->arg < HOKKA_DT_UI_MAX_FOLD) {
                ui->dom_folded[hb->arg >> 3] ^= (uint8_t)(1u << (hb->arg & 7));
            }
            act.kind = HOKKA_DT_ACT_REDRAW;
            return act;
        case HIT_ASSET_ROW:                       // a click shows where it is used
            if ((uint32_t)hb->arg < dt->asset_count) {
                const HokkaDtAsset *a = &dt->assets[hb->arg];
                act.kind = HOKKA_DT_ACT_REDRAW;
                if (a->dom_idx >= 0) locate_node(ui, dt, a->dom_idx, &act);
                else show_asset_source(ui, dt, a);
            }
            return act;
        case HIT_DOM_ROW:
            dt->selected_dom_idx = hb->arg;
            act.kind = HOKKA_DT_ACT_REDRAW;
            return act;
        case HIT_NET_ROW:
            dt->selected_net_idx = hb->arg;
            act.kind = HOKKA_DT_ACT_REDRAW;
            return act;
        case HIT_SOURCE_ROW:
            if (dt->selected_source_idx != hb->arg || ui->panel != HOKKA_DT_PANEL_KOD) ui->scroll_left = 0.0f;
            ui->panel = HOKKA_DT_PANEL_KOD;
            dt->selected_source_idx = hb->arg;
            dt->selected_source_line = 1;
            if ((uint32_t)hb->arg < dt->source_count)   // keep this file selected across refreshes
                snprintf(dt->edit_active, sizeof(dt->edit_active), "%s", dt->sources[hb->arg].name);
            act.kind = HOKKA_DT_ACT_REDRAW;
            return act;
        case HIT_CODE_AREA: {
            HokkaDtEditBuf *eb = active_edit(dt);
            if (eb) {
                ui->code_focused = 1;
                ui->find_field = -1;
                eb->caret = eb->anchor = code_pos_at(ui, eb->text, eb->len, x, y);
                dt->edit_status[0] = '\0';
            }
            act.kind = HOKKA_DT_ACT_REDRAW;
            return act;
        }
        case HIT_FRAME_BAR:
            dt->selected_frame_pos = hb->arg;
            act.kind = HOKKA_DT_ACT_REDRAW;
            return act;
        case HIT_LEDGER_ROW:
            dt->selected_ledger_idx = hb->arg;
            act.kind = HOKKA_DT_ACT_REDRAW;
            return act;
        case HIT_SCENE_PRIM:
            dt->selected_scene_idx = hb->arg;
            act.kind = HOKKA_DT_ACT_REDRAW;
            return act;
        case HIT_ISSUE_ROW:
            dt->selected_issue_idx = hb->arg;
            act.kind = HOKKA_DT_ACT_REDRAW;
            return act;
        case HIT_ISSUE_JUMP:
            if (hb->arg >= 0 && (uint32_t)hb->arg < dt->issue_count) {
                ui->panel = dt->issues[hb->arg].target_panel;
                if (dt->issues[hb->arg].source_ref[0] == '@' ||
                    dt->issues[hb->arg].source_ref[0] == '#' ||
                    dt->issues[hb->arg].source_ref[0] == ':') {
                    (void)hokka_devtools_select_ref(dt, dt->issues[hb->arg].source_ref);
                }
            }
            act.kind = HOKKA_DT_ACT_REDRAW;
            return act;
        case HIT_DEPO_CAT:
            if (ui->panel != HOKKA_DT_PANEL_DEPO) ui->scroll_left = 0.0f;
            ui->panel = HOKKA_DT_PANEL_DEPO;
            dt->depo_category = hb->arg;
            act.kind = HOKKA_DT_ACT_REDRAW;
            return act;
        case HIT_REF_LINK:
            ui->panel = hokka_devtools_select_ref(dt, hb->ref);
            act.kind = HOKKA_DT_ACT_REDRAW;
            return act;
        case HIT_STATUS_PROBLEMS:
            if (ui->dock_open && ui->dock_tab == 1) ui->dock_open = 0;
            else { ui->dock_open = 1; ui->dock_tab = 1; }
            act.kind = HOKKA_DT_ACT_REDRAW;
            return act;
        case HIT_DOCK_TAB:
            ui->dock_tab = hb->arg;
            act.kind = HOKKA_DT_ACT_REDRAW;
            return act;
        case HIT_COPY_AGENT:
            act.kind = HOKKA_DT_ACT_COPY_AGENT;
            hokka_devtools_format_agent_bundle(dt, ui->panel, act.text, sizeof(act.text));
            return act;
        case HIT_ACT_BTN:
            if (hb->arg == ACT_RECLAIM_MEM) { act.kind = HOKKA_DT_ACT_RECLAIM_MEMORY; return act; }
            if (hb->arg == ACT_SCROLL_BENCH) { act.kind = HOKKA_DT_ACT_RUN_SCROLL_BENCH; return act; }
            if (hb->arg == ACT_BLOCK_NET) {
                act.kind = HOKKA_DT_ACT_BLOCK_NET_REQ;
                snprintf(act.text, sizeof(act.text), "%s", hb->ref);
                return act;
            }
            if (hb->arg == ACT_REPLAY_NET) {
                act.kind = HOKKA_DT_ACT_REPLAY_NET_REQ;
                act.int_arg = dt->selected_net_idx;
                snprintf(act.text, sizeof(act.text), "%s", hb->ref);
                return act;
            }
            if (hb->arg == ACT_CLEAR_CONSOLE) {
                hokka_devtools_clear_console(dt);
                act.kind = HOKKA_DT_ACT_CLEAR_CONSOLE;
                return act;
            }
            if (hb->arg == ACT_COPY_PANEL_TXT) {
                act.kind = HOKKA_DT_ACT_COPY_TEXT;
                hokka_devtools_format_panel_text(dt, ui->panel, act.text, sizeof(act.text));
                return act;
            }
            if (hb->arg == ACT_CLEAR_STORAGE) { act.kind = HOKKA_DT_ACT_CLEAR_STORAGE; return act; }
            if (hb->arg == ACT_PRESERVE_LOG) { dt->console_preserve = !dt->console_preserve; act.kind = HOKKA_DT_ACT_REDRAW; return act; }
            if (hb->arg == ACT_TOGGLE_NET_REC) { dt->net_recording = !dt->net_recording; act.kind = HOKKA_DT_ACT_REDRAW; return act; }
            break;
        case HIT_ORTAM_DEVICE:
            dt->ortam.device = (HokkaDevToolsDevicePreset)hb->arg;
            if (hb->arg == HOKKA_DT_DEV_MOBILE) { dt->ortam.viewport_w = 390; dt->ortam.viewport_h = 844; }
            else if (hb->arg == HOKKA_DT_DEV_TABLET) { dt->ortam.viewport_w = 768; dt->ortam.viewport_h = 1024; }
            else { dt->ortam.viewport_w = 1020; dt->ortam.viewport_h = 800; }
            hokka_devtools_apply_ortam(dt, &dt->ortam);
            act.kind = HOKKA_DT_ACT_APPLY_ORTAM;
            return act;
        case HIT_ORTAM_NET:
            apply_ortam_net_profile(&dt->ortam, (HokkaDevToolsNetProfile)hb->arg);
            hokka_devtools_apply_ortam(dt, &dt->ortam);
            act.kind = HOKKA_DT_ACT_APPLY_ORTAM;
            return act;
        case HIT_ORTAM_CPU:
            dt->ortam.cpu_slowdown = (uint32_t)hb->arg;
            hokka_devtools_apply_ortam(dt, &dt->ortam);
            act.kind = HOKKA_DT_ACT_APPLY_ORTAM;
            return act;
        case HIT_ORTAM_SCHEME:
            dt->ortam.color_scheme = (HokkaDevToolsColorScheme)hb->arg;
            hokka_devtools_apply_ortam(dt, &dt->ortam);
            act.kind = HOKKA_DT_ACT_TOGGLE_DARK;
            act.int_arg = (hb->arg == HOKKA_DT_SCHEME_DARK) ? 1 : 0;
            return act;
        case HIT_ORTAM_MOTION:
            dt->ortam.reduced_motion = hb->arg;
            hokka_devtools_apply_ortam(dt, &dt->ortam);
            act.kind = HOKKA_DT_ACT_APPLY_ORTAM;
            return act;
        default: break;
        }
    }
    return act;
}

// Tracks pointer hover state and returns 1 when hover target changed.
int hokka_devtools_ui_on_mouse_move(HokkaDevToolsUI *ui, float x, float y) {
    if (!ui) return 0;
    ui->mouse_x = x;
    ui->mouse_y = y;
    int hit = -1;
    for (int i = (int)ui->hit_count - 1; i >= 0; i--) {
        const HokkaDtUiHitBox *hb = &ui->hits[i];
        if (x >= hb->x && x < hb->x + hb->w && y >= hb->y && y < hb->y + hb->h) {
            hit = i;
            break;
        }
    }
    if (hit != ui->hover_idx) {
        ui->hover_idx = hit;
        return 1;
    }
    return 0;
}

// Scrolls the list or detail pane under (x, y) by `delta_y`.
int hokka_devtools_ui_on_wheel(HokkaDevToolsUI *ui, float x, float y, float delta_y) {
    if (!ui) return 0;
    (void)y;
    float split_x = ui->split_x > 0.0f ? ui->split_x : ui->last_w * 0.64f;
    if (ui->ws_right > 0.0f && x >= DT_AB_W && x < ui->ws_right) {          // Gezgin tree
        ui->scroll_ws = clampf(ui->scroll_ws - delta_y, 0.0f, ui->ws_max);
    } else if (x >= split_x && !ui->text_mode) {
        ui->scroll_right = clampf(ui->scroll_right - delta_y, 0.0f, 4000.0f);
    } else {
        float end = (ui->panel == HOKKA_DT_PANEL_KOD && !ui->text_mode) ? ui->code_max : 8000.0f;
        ui->scroll_left = clampf(ui->scroll_left - delta_y, 0.0f, end);
    }
    return 1;
}

// Scrolls the code view sideways.
int hokka_devtools_ui_on_hwheel(HokkaDevToolsUI *ui, float x, float y, float delta_x) {
    if (!ui || ui->panel != HOKKA_DT_PANEL_KOD || ui->text_mode) return 0;
    (void)y;
    if (x < ui->ws_right || x >= ui->split_x) return 0;
    float next = clampf(ui->scroll_x + delta_x, 0.0f, ui->code_max_x);
    if (next == ui->scroll_x) return 0;
    ui->scroll_x = next;
    return 1;
}

// Toggles the caret while the editor (or its find bar) has the keyboard.
int hokka_devtools_ui_on_blink(HokkaDevToolsUI *ui) {
    if (!ui || !ui->code_focused || ui->panel != HOKKA_DT_PANEL_KOD) return 0;
    ui->caret_off = !ui->caret_off;
    return 1;
}

// Handles navigation, shortcut, and editing keys; returns host action.
HokkaDevToolsAction hokka_devtools_ui_on_key(HokkaDevToolsUI *ui, HokkaDevTools *dt,
                                             int key_code, int mods) {
    HokkaDevToolsAction act = { HOKKA_DT_ACT_NONE, 0, {0} };
    if (!ui || !dt) return act;

    int accel = (mods & (HOKKA_DT_MOD_CTRL | HOKKA_DT_MOD_META)) != 0;
    hokka_devtools_set_clip(dt, NULL, 0);
    if (ui->prompt_op) {                                    // the box has the keyboard
        act.kind = HOKKA_DT_ACT_REDRAW;
        if (key_code == HOKKA_DT_KEY_RETURN) return prompt_submit(ui, dt);
        if (key_code == HOKKA_DT_KEY_ESCAPE) ui->prompt_op = PR_NONE;
        else if (accel && (key_code == 'V' || key_code == 'v')) act.kind = HOKKA_DT_ACT_PASTE;
        else if (accel && (key_code == 'A' || key_code == 'a')) ui->prompt_text[0] = '\0';   // select all + type
        else if (accel && (key_code == 'C' || key_code == 'c')) {
            hokka_devtools_set_clip(dt, ui->prompt_text, strlen(ui->prompt_text));
            act.kind = HOKKA_DT_ACT_COPY_SELECTION;
        } else if (key_code == HOKKA_DT_KEY_BACKSPACE) {
            size_t len = strlen(ui->prompt_text);
            if (len > 0) len--;
            while (len > 0 && ((unsigned char)ui->prompt_text[len] & 0xC0u) == 0x80u) len--;
            if (accel) len = 0;
            ui->prompt_text[len] = '\0';
        }
        return act;
    }
    if (ui->menu_target && key_code == HOKKA_DT_KEY_ESCAPE) {
        ui->menu_target = MT_NONE;
        act.kind = HOKKA_DT_ACT_REDRAW;
        return act;
    }
    if (accel && (key_code == 'J' || key_code == 'j' || key_code == '`')) {   // VS Code: toggle panel
        ui->dock_open = !ui->dock_open;
        act.kind = HOKKA_DT_ACT_REDRAW;
        return act;
    }
    int palette = (mods & HOKKA_DT_MOD_SHIFT) && (key_code == 'P' || key_code == 'p');   // VS Code: Ctrl+Shift+P
    if (accel && (key_code == 'K' || key_code == 'k' || palette)) {
        ui->query_focused = 1;
        ui->repl_focused = 0;
        ui->code_focused = 0;
        act.kind = HOKKA_DT_ACT_REDRAW;
        return act;
    }
    if (accel && key_code >= '1' && key_code < '1' + DT_AB_SLOTS) {   // activity slots, top to bottom
        HokkaDevToolsPanel slot = k_ab_slots[key_code - '1'];
        if (slot == HOKKA_DT_PANEL_SAYFA && is_workspace(ui->panel)) ui->ws_hidden = 0;   // Ctrl+1 shows, never hides
        else ab_activate(ui, slot);
        act.kind = HOKKA_DT_ACT_REDRAW;
        return act;
    }
    if (accel && (key_code == 'B' || key_code == 'b') && !ui->code_focused) {   // VS Code: toggle the explorer
        if (is_workspace(ui->panel)) ui->ws_hidden = !ui->ws_hidden;
        act.kind = HOKKA_DT_ACT_REDRAW;
        return act;
    }
    if (ui->pick_mode && key_code == HOKKA_DT_KEY_ESCAPE) {
        ui->pick_mode = 0;
        act.kind = HOKKA_DT_ACT_REDRAW;
        return act;
    }
    if (accel && (mods & HOKKA_DT_MOD_SHIFT) && (key_code == 'C' || key_code == 'c')) {
        ui->pick_mode = !ui->pick_mode;
        ui->pick_node = -1;
        act.kind = HOKKA_DT_ACT_REDRAW;
        if (ui->pick_mode && ui->window_mode == HOKKA_DT_WIN_MAX) {
            act.kind = HOKKA_DT_ACT_SET_WINDOW_MODE;
            act.int_arg = HOKKA_DT_WIN_SIDE;
        }
        return act;
    }
    int find_key = key_code == 'F' || key_code == 'f', repl_key = key_code == 'H' || key_code == 'h';
    if (accel && (find_key || repl_key) && ui->panel == HOKKA_DT_PANEL_KOD) {
        HokkaDtEditBuf *eb = active_edit(dt);
        if (eb) {
            find_start(ui, eb, repl_key);
            act.kind = HOKKA_DT_ACT_REDRAW;
        }
        return act;
    }
    if (ui->code_focused && ui->panel == HOKKA_DT_PANEL_KOD && code_on_key(ui, dt, key_code, mods, &act)) return act;
    if (accel && (key_code == 'S' || key_code == 's') && ui->panel == HOKKA_DT_PANEL_KOD) {   // VS Code: save
        if (hokka_devtools_dirty_count(dt)) act.kind = HOKKA_DT_ACT_APPLY_EDITS;
        else { snprintf(dt->edit_status, sizeof(dt->edit_status), "Kaydedilecek değişiklik yok"); act.kind = HOKKA_DT_ACT_REDRAW; }
        return act;
    }
    if (key_code == HOKKA_DT_KEY_ESCAPE) {
        if (ui->ortam_open) { ui->ortam_open = 0; act.kind = HOKKA_DT_ACT_REDRAW; return act; }
        if (ui->query_focused || ui->repl_focused) {
            ui->query_focused = 0; ui->repl_focused = 0;
            act.kind = HOKKA_DT_ACT_REDRAW; return act;
        }
        act.kind = HOKKA_DT_ACT_CLOSE;
        return act;
    }
    if (key_code == HOKKA_DT_KEY_BACKSPACE) {
        char *dst = ui->query_focused ? dt->query : (ui->repl_focused ? ui->repl_input : NULL);
        if (dst) {
            size_t len = strlen(dst);
            if (len > 0) {
                while (len > 0 && (((unsigned char)dst[len - 1] & 0xC0u) == 0x80u)) len--;
                if (len > 0) dst[len - 1] = '\0';
            }
            act.kind = HOKKA_DT_ACT_REDRAW;
        }
        return act;
    }
    if (key_code == HOKKA_DT_KEY_RETURN) {
        if (ui->query_focused && dt->query[0]) {
            if (dt->query[0] == '@' || dt->query[0] == '#' || dt->query[0] == ':' ||
                dt->query[0] == '&' || dt->query[0] == '!') {
                ui->panel = hokka_devtools_select_ref(dt, dt->query);
            }
            act.kind = HOKKA_DT_ACT_REDRAW;
            return act;
        }
        if (ui->repl_focused && ui->repl_input[0]) {
            act.kind = HOKKA_DT_ACT_EVAL_CONSOLE;
            snprintf(act.text, sizeof(act.text), "%s", ui->repl_input);
            ui->repl_input[0] = '\0';
            return act;
        }
    }
    return act;
}

// Appends a typed UTF-32 codepoint into the focused query or REPL field.
HokkaDevToolsAction hokka_devtools_ui_on_char(HokkaDevToolsUI *ui, HokkaDevTools *dt,
                                              uint32_t codepoint) {
    HokkaDevToolsAction act = { HOKKA_DT_ACT_NONE, 0, {0} };
    if (!ui || !dt || codepoint < 32u || codepoint == 127u) return act;

    char *dst = ui->query_focused ? dt->query : (ui->repl_focused ? ui->repl_input : NULL);
    size_t cap = ui->query_focused ? sizeof(dt->query) : sizeof(ui->repl_input);
    HokkaDtEditBuf *eb = (!dst && ui->code_focused && ui->panel == HOKKA_DT_PANEL_KOD) ? active_edit(dt) : NULL;
    if (!dst && !eb && !ui->prompt_op) return act;

    char utf8[5];
    size_t n = 0;
    if (codepoint < 0x80u) {
        utf8[0] = (char)codepoint; n = 1;
    } else if (codepoint < 0x800u) {
        utf8[0] = (char)(0xC0u | (codepoint >> 6));
        utf8[1] = (char)(0x80u | (codepoint & 0x3Fu));
        n = 2;
    } else if (codepoint < 0x10000u) {
        utf8[0] = (char)(0xE0u | (codepoint >> 12));
        utf8[1] = (char)(0x80u | ((codepoint >> 6) & 0x3Fu));
        utf8[2] = (char)(0x80u | (codepoint & 0x3Fu));
        n = 3;
    } else {
        utf8[0] = (char)(0xF0u | (codepoint >> 18));
        utf8[1] = (char)(0x80u | ((codepoint >> 12) & 0x3Fu));
        utf8[2] = (char)(0x80u | ((codepoint >> 6) & 0x3Fu));
        utf8[3] = (char)(0x80u | (codepoint & 0x3Fu));
        n = 4;
    }
    if (ui->prompt_op) {
        if (prompt_append(ui, utf8, n)) act.kind = HOKKA_DT_ACT_REDRAW;
        return act;
    }
    if (eb) {
        ui->caret_off = 0;
        if (ui->find_open && ui->find_field >= 0) {
            find_type(ui, eb, utf8, n);
            act.kind = HOKKA_DT_ACT_REDRAW;
            return act;
        }
        ed_type(eb, utf8, n);
        dt->edit_status[0] = '\0';
        code_reveal(ui, eb);
        act.kind = HOKKA_DT_ACT_REDRAW;
        return act;
    }
    size_t cur = strlen(dst);
    if (cur + n < cap) {
        memcpy(dst + cur, utf8, n);
        dst[cur + n] = '\0';
        act.kind = HOKKA_DT_ACT_REDRAW;
    }
    return act;
}

// Inserts pasted text into the Kod editor in the buffer's line-ending style.
void hokka_devtools_ui_on_paste(HokkaDevToolsUI *ui, HokkaDevTools *dt, const char *utf8, size_t len) {
    if (!ui || !dt) return;
    if (ui->prompt_op) {
        if (utf8 && len && !prompt_append(ui, utf8, len))
            snprintf(dt->edit_status, sizeof(dt->edit_status), "Pano bu kutuya sığmıyor: HTML olarak düzenle");
        return;
    }
    if (!ui->code_focused || ui->panel != HOKKA_DT_PANEL_KOD) return;
    HokkaDtEditBuf *eb = active_edit(dt);
    if (!eb) return;
    if (ui->find_open && ui->find_field >= 0) {
        if (utf8 && len) find_type(ui, eb, utf8, len);
        return;
    }
    if (!utf8 || !len) { ed_insert(eb, "", 0); code_reveal(ui, eb); return; }
    int crlf = strstr(eb->text, "\r\n") != NULL;
    char *buf = (char *)malloc(len * 2 + 1);   // worst case: every \n becomes \r\n
    if (!buf) return;
    size_t n = 0;
    for (size_t i = 0; i < len; i++) {
        if (utf8[i] == '\r' || utf8[i] == '\0') continue;
        if (utf8[i] == '\n' && crlf) buf[n++] = '\r';
        buf[n++] = utf8[i];
    }
    ed_insert(eb, buf, n);
    free(buf);
    dt->edit_status[0] = '\0';
    code_reveal(ui, eb);
}

// ----------------------------------------------------------------------------
// Side panel width, pointer shape, element picker and page highlight
// ----------------------------------------------------------------------------

float hokka_devtools_ui_side_width(HokkaDevToolsUI *ui, float window_w) {
    if (!ui) return 0.0f;
    float max_w = window_w - 320.0f;       // the page keeps the 320px layout never goes below
    float v = ui->side_user_w;
    if (v <= 0.0f) {                                              // until dragged: most of a wide window
        v = clampf(window_w * 0.64f, 440.0f, 880.0f);
        if (window_w - v < 360.0f && window_w >= 800.0f) v = window_w - 360.0f;
    }
    v = max_w < 320.0f ? (max_w > 120.0f ? max_w : 120.0f) : clampf(v, 320.0f, max_w);
    ui->side_w = (float)(int)(v + 0.5f);
    return ui->side_w;
}

int hokka_devtools_ui_cursor(const HokkaDevToolsUI *ui) {
    if (!ui) return HOKKA_DT_CURSOR_ARROW;
    if (ui->code_drag == 5) return HOKKA_DT_CURSOR_ROW;
    if (ui->code_drag >= 3 && ui->code_drag <= 7) return HOKKA_DT_CURSOR_COL;
    if (ui->hover_idx < 0 || (uint32_t)ui->hover_idx >= ui->hit_count) return HOKKA_DT_CURSOR_ARROW;
    switch (ui->hits[ui->hover_idx].kind) {
    case HIT_WS_RESIZE: case HIT_SPLIT: case HIT_SIDE_RESIZE: case HIT_SAHNE_RESIZE: return HOKKA_DT_CURSOR_COL;
    case HIT_DOCK_RESIZE: return HOKKA_DT_CURSOR_ROW;
    case HIT_CODE_AREA:   return HOKKA_DT_CURSOR_TEXT;
    default:              return HOKKA_DT_CURSOR_ARROW;
    }
}

int hokka_devtools_ui_pick_move(HokkaDevToolsUI *ui, HokkaDevTools *dt, float doc_x, float doc_y) {
    if (!ui || !dt || !ui->pick_mode) return 0;
    int n = hokka_devtools_node_at(dt, doc_x, doc_y);
    if (n == ui->pick_node) return 0;
    ui->pick_node = n;
    return 1;
}

// Selects `idx` in the element tree: opens its ancestors and scrolls to it.
static void reveal_node(HokkaDevToolsUI *ui, HokkaDevTools *dt, int idx) {
    ui->panel = HOKKA_DT_PANEL_SAYFA;
    ui->text_mode = 0;
    dt->sayfa_subtab = 0;
    dt->query[0] = '\0';
    dt->selected_dom_idx = idx;
    if (ui->dom_fold_count != dt->dom_count) dom_reset_folds(ui, dt);
    for (int p = dt->dom_nodes[idx].parent_idx; p >= 0; p = dt->dom_nodes[p].parent_idx)
        if (p < HOKKA_DT_UI_MAX_FOLD) ui->dom_folded[p >> 3] &= (uint8_t)~(1u << (p & 7));
    int row = 0, hide_below = -1;                      // rows drawn above it, as render_sayfa_panel does
    for (int i = 0; i < idx; i++) {
        const HokkaDtDomNode *dn = &dt->dom_nodes[i];
        if (dn->kind == 0) continue;
        if (hide_below >= 0) {
            if ((int)dn->depth > hide_below) continue;
            hide_below = -1;
        }
        if (dn->kind == 1 && dom_is_folded(ui, (uint32_t)i) && dom_has_kids(dt, (uint32_t)i)) hide_below = dn->depth;
        row++;
    }
    float room = ui->last_h > 0.0f ? ui->last_h * 0.4f : 240.0f;   // not drawn yet: assume a normal window
    float down = (float)row * DT_ROW_H - room;                     // keep it mid-view, not at the top
    ui->scroll_left = down > 0.0f ? down : 0.0f;
}

HokkaDevToolsAction hokka_devtools_ui_pick_click(HokkaDevToolsUI *ui, HokkaDevTools *dt,
                                                 float doc_x, float doc_y) {
    HokkaDevToolsAction act = { HOKKA_DT_ACT_NONE, 0, {0} };
    if (!ui || !dt || !ui->pick_mode) return act;
    hokka_devtools_ui_inspect(ui, dt, doc_x, doc_y);
    act.kind = HOKKA_DT_ACT_REDRAW;
    return act;
}

int hokka_devtools_ui_view_source(HokkaDevToolsUI *ui, HokkaDevTools *dt) {
    if (!ui || !dt) return 0;
    for (uint32_t i = 0; i < dt->source_count; i++) {
        if (!dt->sources[i].is_html) continue;
        ui->menu_target = 0;
        ui->prompt_op = 0;
        jump_to_source(ui, dt, (int)i, 0, 0);
        return 1;
    }
    return 0;
}

void hokka_devtools_ui_inspect(HokkaDevToolsUI *ui, HokkaDevTools *dt, float doc_x, float doc_y) {
    if (!ui || !dt) return;
    ui->pick_mode = 0;
    ui->pick_node = -1;
    ui->menu_target = 0;
    ui->prompt_op = 0;
    int n = hokka_devtools_node_at(dt, doc_x, doc_y);
    if (n >= 0) reveal_node(ui, dt, n);
    else ui->panel = HOKKA_DT_PANEL_SAYFA;
}

// The element under the pointer inside the panel: a tree row or an HTML source line.
static int hovered_node(const HokkaDevToolsUI *ui, const HokkaDevTools *dt) {
    if (ui->hover_idx < 0 || (uint32_t)ui->hover_idx >= ui->hit_count) return -1;
    const HokkaDtUiHitBox *hb = &ui->hits[ui->hover_idx];
    if (ui->mouse_x < hb->x || ui->mouse_x >= hb->x + hb->w || ui->mouse_y < hb->y || ui->mouse_y >= hb->y + hb->h)
        return -1;
    if (hb->kind == HIT_DOM_ROW || hb->kind == HIT_DOM_FOLD) return hb->arg;
    int idx = dt->selected_source_idx;
    if (ui->panel != HOKKA_DT_PANEL_KOD || ui->text_mode || idx < 0 || (uint32_t)idx >= dt->source_count ||
        !dt->sources[idx].is_html) return -1;
    if (ui->mouse_x < ui->ws_right || ui->mouse_x >= ui->split_x || ui->mouse_y < ui->code_view_y ||
        ui->mouse_y >= ui->code_view_y + ui->code_view_h) return -1;
    size_t len = 0;
    const char *text = hokka_devtools_source_text(dt, idx, &len, NULL);
    return text ? hokka_devtools_node_for_source(dt, text, len, code_pos_at(ui, text, len, ui->mouse_x, ui->mouse_y))
                : -1;
}

int hokka_devtools_ui_sync_highlight(HokkaDevToolsUI *ui, const HokkaDevTools *dt, int open) {
    if (!ui) return 0;
    float box[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    if (open && dt) {
        int n = ui->pick_mode ? ui->pick_node : hovered_node(ui, dt);
        if (n < 0 && !ui->pick_mode) n = ui->pin_node;
        if (n >= 0) (void)hokka_devtools_node_box(dt, n, box);
    } else {
        ui->pick_mode = 0;
    }
    if (memcmp(box, ui->hl_box, sizeof(box)) == 0) return 0;
    memcpy(ui->hl_box, box, sizeof(box));
    hokka_paint_set_highlight(box[0], box[1], box[2], box[3]);
    return 1;
}
