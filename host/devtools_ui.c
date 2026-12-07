// ============================================================================
// host/devtools_ui.c — Portable native DevTools UI renderer & input engine
// ============================================================================
//
// WHY
//   Renders the complete DevTools.dc.html specification using leaf drawing
//   callbacks (HokkaDevToolsPainter) and handles clicks, hover, wheel scroll,
//   and keyboard/REPL input identically across Windows, macOS, and Linux [M:Y5].
//
// WHAT
//   - Exact Light & Dark color palettes matching devtools.py.
//   - Top grouped tab bar (44px), panel toolbar (40px), "Şimdi" next card,
//     all 9 Görsel split-pane panels, Metin plain-text mode, Console dock,
//     floating Ortam popover, and bottom status bar (28px).
//   - Zero-allocation hit-box table updated each render pass.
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

#include "devtools_ui.h"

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
    HIT_ORTAM_CLOSE
};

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

// Draws UTF-8 text into the given layout box via the leaf painter.
static void p_text(const HokkaDevToolsPainter *pt, float x, float y, float w, float h,
                   const char *txt, float sz, int weight, int mono, uint32_t col) {
    if (!pt || !pt->draw_text || !txt || !txt[0] || w <= 1.0f || h <= 1.0f) return;
    pt->draw_text(pt->ctx, x, y, w, h, txt, strlen(txt), sz, weight, mono, col);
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
    hb->x = x; hb->y = y; hb->w = w; hb->h = h;
    hb->kind = kind; hb->arg = arg;
    if (ref && ref[0]) snprintf(hb->ref, sizeof(hb->ref), "%s", ref);
    else hb->ref[0] = '\0';
}

// ----------------------------------------------------------------------------
// UI lifecycle
// ----------------------------------------------------------------------------

// Initializes UI state to defaults (Sayfa, Görsel, Yan mode).
void hokka_devtools_ui_init(HokkaDevToolsUI *ui) {
    if (!ui) return;
    memset(ui, 0, sizeof(*ui));
    ui->panel = HOKKA_DT_PANEL_SAYFA;
    ui->window_mode = HOKKA_DT_WIN_SIDE;
    ui->hover_idx = -1;
}

// ----------------------------------------------------------------------------
// Top bar (44px) & Status bar (28px)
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

// Measures total width required by all 9 panel tabs under a given density mode.
static float measure_tabs_width(const HokkaDevTools *dt, const HokkaDevToolsPainter *pt,
                                float font_sz, float icon_sz, float pad_x, float gap,
                                int show_groups, float div_w, int show_badges, int bad_only) {
    float tx = 4.0f;
    HokkaDevToolsGroup prev_g = (HokkaDevToolsGroup)-1;
    for (int i = 0; i < HOKKA_DT_PANEL_COUNT; i++) {
        HokkaDevToolsPanel pid = (HokkaDevToolsPanel)i;
        HokkaDevToolsGroup g = hokka_devtools_panel_group(pid);
        if (g != prev_g) {
            if (prev_g != (HokkaDevToolsGroup)-1) tx += div_w;
            if (show_groups) {
                const char *gn = hokka_devtools_group_name(g);
                tx += p_measure(pt, gn, 10.0f, 700, 0) + 8.0f;
            }
            prev_g = g;
        }
        const char *pname = hokka_devtools_panel_name(pid);
        char badge[24];
        int is_bad = 0;
        panel_badge(dt, pid, badge, sizeof(badge), &is_bad);
        if (!show_badges || (bad_only && !is_bad)) badge[0] = '\0';
        float nw = p_measure(pt, pname, font_sz, 600, 0);
        float bw = badge[0] ? (p_measure(pt, badge, 10.0f, 600, 0) + 4.0f) : 0.0f;
        float iw = (icon_sz > 0.0f) ? (icon_sz + gap) : 0.0f;
        tx += pad_x + iw + nw + bw + pad_x;
    }
    return tx;
}

// Renders the 9 panel tabs into [0, max_x] x [0, row_h] with adaptive density.
static void render_panel_tabs(HokkaDevToolsUI *ui, const HokkaDevTools *dt,
                              const HokkaDevToolsPainter *pt, const HokkaDevToolsPalette *c,
                              float max_x, float row_h, int allow_groups) {
    float avail = max_x - 4.0f;
    float font_sz = 12.0f, icon_sz = 14.0f, pad_x = 7.0f, gap = 4.0f, div_w = 8.0f;
    int show_groups = allow_groups, show_badges = 1, bad_only = 0;

    if (measure_tabs_width(dt, pt, font_sz, icon_sz, pad_x, gap, show_groups, div_w, show_badges, bad_only) > avail) {
        show_groups = 0;
        font_sz = 11.5f; icon_sz = 13.0f; pad_x = 5.0f; gap = 3.5f; div_w = 6.0f;
    }
    if (measure_tabs_width(dt, pt, font_sz, icon_sz, pad_x, gap, show_groups, div_w, show_badges, bad_only) > avail) {
        font_sz = 11.0f; icon_sz = 12.0f; pad_x = 4.0f; gap = 3.0f; div_w = 5.0f;
    }
    if (measure_tabs_width(dt, pt, font_sz, icon_sz, pad_x, gap, show_groups, div_w, show_badges, bad_only) > avail) {
        bad_only = 1; pad_x = 3.5f; gap = 2.5f; div_w = 4.0f;
    }
    if (measure_tabs_width(dt, pt, font_sz, icon_sz, pad_x, gap, show_groups, div_w, show_badges, bad_only) > avail) {
        icon_sz = 0.0f; pad_x = 3.5f; div_w = 3.0f;
    }
    if (measure_tabs_width(dt, pt, font_sz, icon_sz, pad_x, gap, show_groups, div_w, show_badges, bad_only) > avail) {
        show_badges = 0; font_sz = 10.5f; pad_x = 3.0f;
    }

    p_clip(pt, 0, 0, max_x, row_h);
    float tx = 4.0f;
    HokkaDevToolsGroup prev_g = (HokkaDevToolsGroup)-1;
    for (int i = 0; i < HOKKA_DT_PANEL_COUNT; i++) {
        HokkaDevToolsPanel pid = (HokkaDevToolsPanel)i;
        HokkaDevToolsGroup g = hokka_devtools_panel_group(pid);
        if (g != prev_g) {
            if (prev_g != (HokkaDevToolsGroup)-1) {
                p_line(pt, tx + div_w * 0.5f, 10.0f, tx + div_w * 0.5f, row_h - 10.0f, 1.0f, c->line);
                tx += div_w;
            }
            if (show_groups) {
                const char *gn = hokka_devtools_group_name(g);
                float gw = p_measure(pt, gn, 10.0f, 700, 0) + 6.0f;
                p_text(pt, tx, 0.0f, gw, row_h, gn, 10.0f, 700, 0, c->soft);
                tx += gw + 2.0f;
            }
            prev_g = g;
        }
        const char *pname = hokka_devtools_panel_name(pid);
        char badge[24];
        int is_bad = 0;
        panel_badge(dt, pid, badge, sizeof(badge), &is_bad);
        if (!show_badges || (bad_only && !is_bad)) badge[0] = '\0';

        float nw = p_measure(pt, pname, font_sz, 600, 0);
        float bw = badge[0] ? (p_measure(pt, badge, 10.0f, 600, 0) + 4.0f) : 0.0f;
        float iw = (icon_sz > 0.0f) ? (icon_sz + gap) : 0.0f;
        float tw = pad_x + iw + nw + bw + pad_x;
        int active = (ui->panel == pid);
        if (active) {
            p_rect(pt, tx, 0, tw, row_h - 1.0f, c->row_on);
            p_rect(pt, tx, row_h - 2.5f, tw, 2.5f, c->taze);
        }
        uint32_t fg = active ? c->taze : c->ink;
        float cx = tx + pad_x;
        if (icon_sz > 0.0f) {
            p_icon(pt, pid, cx, (row_h - icon_sz) * 0.5f, icon_sz, fg);
            cx += icon_sz + gap;
        }
        p_text(pt, cx, 0.0f, nw + 2.0f, row_h, pname, font_sz, 600, 0, fg);
        if (badge[0]) {
            p_text(pt, cx + nw + 3.0f, 0.0f, bw, row_h, badge, 10.0f, 600, 0,
                   is_bad ? c->bad : c->soft);
        }
        add_hit(ui, tx, 0.0f, tw, row_h, HIT_PANEL_TAB, i, NULL);
        tx += tw;
    }
    p_unclip(pt);
}

// Renders the right-aligned tool controls (search pill, Görsel|Metin, Yan|Pen|Tam, Konsol, Ortam)
// inside [min_left, w] at vertical band [row_y, row_y + row_h]. Returns left edge of tools.
static float render_top_tools(HokkaDevToolsUI *ui, const HokkaDevTools *dt,
                              const HokkaDevToolsPainter *pt, const HokkaDevToolsPalette *c,
                              float w, float row_y, float row_h, int two_row) {
    int compact = two_row ? (w < 580.0f) : (w < 1100.0f);
    float tool_font = compact ? 11.0f : 11.5f;
    float tool_pad  = compact ? 10.0f : 14.0f;
    float tool_gap  = compact ? 4.0f : 6.0f;
    float btn_h     = two_row ? 24.0f : 26.0f;
    float seg_h     = 24.0f;
    float by        = row_y + (row_h - btn_h) * 0.5f;
    float sy        = row_y + (row_h - seg_h) * 0.5f;
    float rx        = w - 8.0f;

    // 1. Ortam button
    char ortam_lbl[32];
    if (dt->ortam.ortam_override_count > 0) snprintf(ortam_lbl, sizeof(ortam_lbl), "Ortam (%d)", dt->ortam.ortam_override_count);
    else snprintf(ortam_lbl, sizeof(ortam_lbl), "Ortam");
    float ow = p_measure(pt, ortam_lbl, tool_font, 500, 0) + tool_pad;
    rx -= ow;
    if (ui->ortam_open || dt->ortam.ortam_override_count > 0) {
        p_rrect(pt, rx, by, ow, btn_h, 6.0f, c->row_on);
    }
    p_text(pt, rx + tool_pad * 0.5f, by, ow - tool_pad, btn_h, ortam_lbl, tool_font, 500, 0,
           (ui->ortam_open || dt->ortam.ortam_override_count > 0) ? c->taze : c->ink);
    add_hit(ui, rx, by, ow, btn_h, HIT_TOGGLE_ORTAM, 0, NULL);
    rx -= tool_gap;

    // 2. Konsol dock toggle
    float kw = p_measure(pt, "Konsol", tool_font, 500, 0) + tool_pad;
    rx -= kw;
    if (ui->dock_open) p_rrect(pt, rx, by, kw, btn_h, 6.0f, c->row_on);
    p_text(pt, rx + tool_pad * 0.5f, by, kw - tool_pad, btn_h, "Konsol", tool_font, 500, 0,
           ui->dock_open ? c->taze : c->ink);
    add_hit(ui, rx, by, kw, btn_h, HIT_TOGGLE_DOCK, 0, NULL);
    rx -= tool_gap;

    // 3. Window mode segment: Yan | Pencere | Tam ekran (NEVER hidden!)
    {
        const char *mnames_full[3] = { "Yan", "Pencere", "Tam ekran" };
        const char *mnames_cmp[3]  = { "Yan", "Pen", "Tam" };
        int use_short = compact || (two_row && w < 620.0f);
        const char **mnames = use_short ? mnames_cmp : mnames_full;
        float seg_pad = use_short ? 9.0f : 13.0f;
        float mw[3];
        float m_tot = 4.0f;
        for (int i = 0; i < 3; i++) {
            mw[i] = p_measure(pt, mnames[i], tool_font, 500, 0) + seg_pad;
            m_tot += mw[i];
        }
        rx -= m_tot;
        p_rrect(pt, rx, sy, m_tot, seg_h, 7.0f, c->field);
        float sx = rx + 2.0f;
        for (int i = 0; i < 3; i++) {
            int on = ((int)ui->window_mode == i);
            if (on) p_rrect(pt, sx, sy + 2.0f, mw[i], seg_h - 4.0f, 5.0f, c->pane);
            p_text(pt, sx + seg_pad * 0.5f, sy + 2.0f, mw[i] - seg_pad, seg_h - 4.0f,
                   mnames[i], tool_font, 500, 0, on ? c->ink : c->soft);
            add_hit(ui, sx, sy, mw[i], seg_h, HIT_WIN_MODE, i, NULL);
            sx += mw[i];
        }
        rx -= tool_gap;
    }

    // 4. View mode segment: Görsel | Metin
    float vseg_pad = compact ? 9.0f : 13.0f;
    float vw0 = p_measure(pt, "Görsel", tool_font, 500, 0) + vseg_pad;
    float vw1 = p_measure(pt, "Metin", tool_font, 500, 0) + vseg_pad;
    float vtot = vw0 + vw1 + 4.0f;
    rx -= vtot;
    p_rrect(pt, rx, sy, vtot, seg_h, 7.0f, c->field);
    if (!ui->text_mode) p_rrect(pt, rx + 2.0f, sy + 2.0f, vw0, seg_h - 4.0f, 5.0f, c->pane);
    else p_rrect(pt, rx + 2.0f + vw0, sy + 2.0f, vw1, seg_h - 4.0f, 5.0f, c->pane);
    p_text(pt, rx + 2.0f + vseg_pad * 0.5f, sy + 2.0f, vw0 - vseg_pad, seg_h - 4.0f,
           "Görsel", tool_font, 500, 0, !ui->text_mode ? c->ink : c->soft);
    p_text(pt, rx + 2.0f + vw0 + vseg_pad * 0.5f, sy + 2.0f, vw1 - vseg_pad, seg_h - 4.0f,
           "Metin", tool_font, 500, 0, ui->text_mode ? c->ink : c->soft);
    add_hit(ui, rx + 2.0f, sy, vw0, seg_h, HIT_SEG_VIS, 0, NULL);
    add_hit(ui, rx + 2.0f + vw0, sy, vw1, seg_h, HIT_SEG_TXT, 0, NULL);
    rx -= tool_gap;

    // 5. Search pill: full width left of tools in 2-row mode, or compact pill when w >= 1020
    if (two_row) {
        float qx = 8.0f;
        float qw = rx - qx;
        if (qw >= 72.0f) {
            if (qw > 260.0f) qw = 260.0f;
            p_rrect(pt, qx, sy, qw, seg_h, 7.0f, c->field);
            if (ui->query_focused) p_stroke_rrect(pt, qx, sy, qw, seg_h, 7.0f, 1.2f, c->taze);
            const char *qtxt = dt->query[0] ? dt->query : (qw >= 140.0f ? "Ara… (@n, #r)" : "Ara…");
            p_text(pt, qx + 8.0f, sy, qw - 42.0f, seg_h, qtxt, 11.5f, 400, 1,
                   dt->query[0] ? c->ink : c->soft);
            p_text(pt, qx + qw - 34.0f, sy, 28.0f, seg_h, "⌘K", 10.5f, 500, 0, c->soft);
            add_hit(ui, qx, sy, qw, seg_h, HIT_QUERY_PILL, 0, NULL);
        }
    } else if (rx >= 580.0f) {
        float qw = (w >= 1160.0f) ? 148.0f : 124.0f;
        rx -= qw;
        p_rrect(pt, rx, sy, qw, seg_h, 7.0f, c->field);
        if (ui->query_focused) p_stroke_rrect(pt, rx, sy, qw, seg_h, 7.0f, 1.2f, c->taze);
        const char *qtxt = dt->query[0] ? dt->query : "Ara… (@n, #r)";
        p_text(pt, rx + 8.0f, sy, qw - 44.0f, seg_h, qtxt, 11.5f, 400, 1,
               dt->query[0] ? c->ink : c->soft);
        p_text(pt, rx + qw - 34.0f, sy, 28.0f, seg_h, "⌘K", 10.5f, 500, 0, c->soft);
        add_hit(ui, rx, sy, qw, seg_h, HIT_QUERY_PILL, 0, NULL);
        rx -= tool_gap;
    }
    return rx;
}

// Renders the adaptive top bar (44px single-row >= 1020px, 72px 2-row < 1020px) and returns its height.
static float render_top_bar(HokkaDevToolsUI *ui, const HokkaDevTools *dt,
                            const HokkaDevToolsPainter *pt, const HokkaDevToolsPalette *c, float w) {
    if (w < 1020.0f) {
        const float h = 72.0f;
        p_rect(pt, 0, 0, w, h, c->side);
        p_line(pt, 0, 38.0f, w, 38.0f, 1.0f, c->line);
        p_line(pt, 0, h - 0.5f, w, h - 0.5f, 1.0f, c->line);
        render_panel_tabs(ui, dt, pt, c, w - 4.0f, 38.0f, 0);
        (void)render_top_tools(ui, dt, pt, c, w, 38.0f, 34.0f, 1);
        return h;
    }

    const float h = 44.0f;
    p_rect(pt, 0, 0, w, h, c->side);
    p_line(pt, 0, h - 0.5f, w, h - 0.5f, 1.0f, c->line);
    float rx = render_top_tools(ui, dt, pt, c, w, 0.0f, h, 0);
    render_panel_tabs(ui, dt, pt, c, rx, h, (w >= 1220.0f));
    return h;
}

// Renders the 28px bottom status bar with selection summary, ref legend, CLI command, and copy button.
static void render_status_bar(HokkaDevToolsUI *ui, const HokkaDevTools *dt,
                              const HokkaDevToolsPainter *pt, const HokkaDevToolsPalette *c,
                              float w, float y) {
    const float h = 28.0f;
    p_rect(pt, 0, y, w, h, c->side);
    p_line(pt, 0, y, w, y, 1.0f, c->line);

    char sel[128], cmd[256];
    hokka_devtools_status_sel(dt, ui->panel, sel, sizeof(sel));
    hokka_devtools_status_cmd(dt, ui->panel, cmd, sizeof(cmd));

    float sw = p_measure(pt, sel, 11.0f, 500, 0);
    p_text(pt, 10.0f, y, sw + 4.0f, h, sel, 11.0f, 500, 0, c->soft);

    float bw = p_measure(pt, "Ajan için kopyala", 11.0f, 500, 0) + 16.0f;
    float bx = w - 8.0f - bw;
    p_rrect(pt, bx, y + 4.0f, bw, 20.0f, 4.0f, c->card);
    p_stroke_rrect(pt, bx, y + 4.0f, bw, 20.0f, 4.0f, 0.7f, c->line);
    p_text(pt, bx + 8.0f, y + 4.0f, bw - 16.0f, 20.0f, "Ajan için kopyala", 11.0f, 500, 0, c->ink);
    add_hit(ui, bx, y + 4.0f, bw, 20.0f, HIT_COPY_AGENT, 0, NULL);

    float cmd_max = clampf(w * 0.30f, 120.0f, 280.0f);
    float cw = p_measure(pt, cmd, 10.5f, 400, 1);
    float draw_cw = cw < cmd_max ? cw : cmd_max;
    float cmd_x = bx - 10.0f - draw_cw;
    if (cmd_x > 10.0f + sw + 24.0f) {
        p_text(pt, cmd_x, y, draw_cw, h, cmd, 10.5f, 400, 1, c->ink);
    } else {
        cmd_x = bx - 8.0f;
    }

    // Fit full or compact reference legend into the gap between `sel` and `cmd`.
    float leg_x = 10.0f + sw + 12.0f;
    float gap_w = (cmd_x - 10.0f) - leg_x;
    const char *full_leg  = "@n öğe · #r istek · :dosya:satır · &m bellek · !s sorun · @p sahne";
    const char *short_leg = "@n · #r · :dosya:satır · &m · !s · @p";
    float full_w  = p_measure(pt, full_leg, 10.5f, 400, 0);
    float short_w = p_measure(pt, short_leg, 10.5f, 400, 0);
    if (gap_w >= full_w) {
        p_text(pt, leg_x, y, gap_w, h, full_leg, 10.5f, 400, 0, c->soft);
    } else if (gap_w >= short_w) {
        p_text(pt, leg_x, y, gap_w, h, short_leg, 10.5f, 400, 0, c->soft);
    }
}

// ----------------------------------------------------------------------------
// Panel toolbar (40px) + "Şimdi" next card
// ----------------------------------------------------------------------------

// Draws a toolbar filter chip and registers its click target.
static void draw_chip(HokkaDevToolsUI *ui, const HokkaDevToolsPainter *pt, const HokkaDevToolsPalette *c,
                      float *x, float y, const char *label, int on, int hit_kind, int arg) {
    float cw = p_measure(pt, label, 12.0f, 500, 0) + 18.0f;
    if (on) p_rrect(pt, *x, y + 8.0f, cw, 24.0f, 6.0f, c->row_on);
    p_text(pt, *x + 9.0f, y + 8.0f, cw - 18.0f, 24.0f, label, 12.0f, 500, 0,
           on ? c->ink : c->soft);
    add_hit(ui, *x, y + 8.0f, cw, 24.0f, hit_kind, arg, NULL);
    *x += cw + 4.0f;
}

// Draws a right-aligned toolbar action button and registers its click target.
static void draw_act_btn(HokkaDevToolsUI *ui, const HokkaDevToolsPainter *pt, const HokkaDevToolsPalette *c,
                         float *rx, float y, const char *label, int act_arg) {
    float bw = p_measure(pt, label, 12.0f, 500, 0) + 18.0f;
    *rx -= bw;
    p_rrect(pt, *rx, y + 7.0f, bw, 26.0f, 6.0f, c->card);
    p_stroke_rrect(pt, *rx, y + 7.0f, bw, 26.0f, 6.0f, 0.6f, c->line);
    p_text(pt, *rx + 9.0f, y + 7.0f, bw - 18.0f, 26.0f, label, 12.0f, 500, 0, c->soft);
    add_hit(ui, *rx, y + 7.0f, bw, 26.0f, HIT_ACT_BTN, act_arg, NULL);
    *rx -= 6.0f;
}

// Renders the 40px panel toolbar (title, chips, actions) and "Şimdi" next-action card.
static float render_toolbar_and_next(HokkaDevToolsUI *ui, const HokkaDevTools *dt,
                                     const HokkaDevToolsPainter *pt, const HokkaDevToolsPalette *c,
                                     float y, float w) {
    const float bar_h = 40.0f;
    p_rect(pt, 0, y, w, bar_h, c->pane);
    p_line(pt, 0, y + bar_h - 0.5f, w, y + bar_h - 0.5f, 1.0f, c->line);

    const char *title = hokka_devtools_panel_name(ui->panel);
    const char *sub = hokka_devtools_panel_en(ui->panel);
    float tw = p_measure(pt, title, 14.0f, 700, 0);
    p_text(pt, 14.0f, y, tw + 4.0f, bar_h, title, 14.0f, 700, 0, c->ink);
    float x = 14.0f + tw + 10.0f;
    if (w > 980.0f) {
        float sw = p_measure(pt, sub, 11.5f, 400, 0);
        p_text(pt, x, y, sw + 4.0f, bar_h, sub, 11.5f, 400, 0, c->soft);
        x += sw + 16.0f;
    }

    if (ui->panel == HOKKA_DT_PANEL_SAYFA) {
        draw_chip(ui, pt, c, &x, y, "Ağaç", dt->sayfa_subtab == 0, HIT_CHIP, 0);
        draw_chip(ui, pt, c, &x, y, "Erişilebilirlik ağacı", dt->sayfa_subtab == 1, HIT_CHIP, 1);
    } else if (ui->panel == HOKKA_DT_PANEL_KONSOL) {
        draw_chip(ui, pt, c, &x, y, "Tümü", dt->console_filter == 0, HIT_CHIP, 0);
        draw_chip(ui, pt, c, &x, y, "Hata", dt->console_filter == 1, HIT_CHIP, 1);
        draw_chip(ui, pt, c, &x, y, "Uyarı", dt->console_filter == 2, HIT_CHIP, 2);
        draw_chip(ui, pt, c, &x, y, "Bilgi", dt->console_filter == 3, HIT_CHIP, 3);
    } else if (ui->panel == HOKKA_DT_PANEL_AG) {
        draw_chip(ui, pt, c, &x, y, "Tümü", dt->net_filter == 0, HIT_CHIP, 0);
        draw_chip(ui, pt, c, &x, y, "Belge", dt->net_filter == 1, HIT_CHIP, 1);
        draw_chip(ui, pt, c, &x, y, "js", dt->net_filter == 2, HIT_CHIP, 2);
        draw_chip(ui, pt, c, &x, y, "css", dt->net_filter == 3, HIT_CHIP, 3);
        draw_chip(ui, pt, c, &x, y, "img", dt->net_filter == 4, HIT_CHIP, 4);
        draw_chip(ui, pt, c, &x, y, "Hatalı", dt->net_filter == 5, HIT_CHIP, 5);
        draw_chip(ui, pt, c, &x, y, "Engellenen", dt->net_filter == 6, HIT_CHIP, 6);
    } else if (ui->panel == HOKKA_DT_PANEL_BELLEK) {
        draw_chip(ui, pt, c, &x, y, "Defter", dt->bellek_subtab == 0, HIT_CHIP, 0);
        draw_chip(ui, pt, c, &x, y, "JS yığını", dt->bellek_subtab == 1, HIT_CHIP, 1);
    } else if (ui->panel == HOKKA_DT_PANEL_DENETIM) {
        draw_chip(ui, pt, c, &x, y, "Tümü", dt->issue_filter == 0, HIT_CHIP, 0);
        draw_chip(ui, pt, c, &x, y, "Hata", dt->issue_filter == 1, HIT_CHIP, 1);
        draw_chip(ui, pt, c, &x, y, "Bellek", dt->issue_filter == 2, HIT_CHIP, 2);
        draw_chip(ui, pt, c, &x, y, "Erişim", dt->issue_filter == 3, HIT_CHIP, 3);
    }

    float rx = w - 12.0f;
    if (ui->panel == HOKKA_DT_PANEL_KONSOL) {
        draw_act_btn(ui, pt, c, &rx, y, "Temizle", ACT_CLEAR_CONSOLE);
        draw_act_btn(ui, pt, c, &rx, y, dt->console_preserve ? "Koru ✓" : "Koru", ACT_PRESERVE_LOG);
    } else if (ui->panel == HOKKA_DT_PANEL_AG) {
        draw_act_btn(ui, pt, c, &rx, y, dt->net_recording ? "Kaydediliyor ●" : "Duraklatıldı", ACT_TOGGLE_NET_REC);
    } else if (ui->panel == HOKKA_DT_PANEL_ZAMAN) {
        draw_act_btn(ui, pt, c, &rx, y, dt->scroll_bench_running ? "Kaydediliyor…" : "Kaydırma testi · 8 sn", ACT_SCROLL_BENCH);
    } else if (ui->panel == HOKKA_DT_PANEL_DENETIM) {
        draw_act_btn(ui, pt, c, &rx, y, "Metin olarak kopyala", ACT_COPY_PANEL_TXT);
    } else if (ui->panel == HOKKA_DT_PANEL_DEPO) {
        draw_act_btn(ui, pt, c, &rx, y, "Site verisini temizle", ACT_CLEAR_STORAGE);
    }

    // "Şimdi" / "Sıradaki" highlight card (soft translucent accent fill & border matching devtools.py:644)
    float ny = y + bar_h + 6.0f;
    float nh = 34.0f;
    uint32_t next_bg = (c->taze & 0x00FFFFFFu) | 0x17000000u;
    uint32_t next_bd = (c->taze & 0x00FFFFFFu) | 0x2E000000u;
    p_rrect(pt, 12.0f, ny, w - 24.0f, nh, 10.0f, next_bg);
    p_stroke_rrect(pt, 12.0f, ny, w - 24.0f, nh, 10.0f, 1.0f, next_bd);
    p_text(pt, 24.0f, ny, 54.0f, nh, "ŞİMDİ", 10.5f, 700, 0, c->taze);
    char hint[256];
    hokka_devtools_next_hint(dt, ui->panel, hint, sizeof(hint));
    p_text(pt, 78.0f, ny, w - 104.0f, nh, hint, 12.0f, 500, 0, c->ink);

    return ny + nh + 8.0f;
}

// ----------------------------------------------------------------------------
// Individual panel visual renderers
// ----------------------------------------------------------------------------

// Draws a key-value row in an inspector detail sidebar.
static void draw_kv_row(const HokkaDevToolsPainter *pt, const HokkaDevToolsPalette *c,
                        float x, float *y, float w, const char *k, const char *v, int mono_v, uint32_t vcol) {
    float kw = (w < 250.0f) ? 68.0f : 108.0f;
    p_text(pt, x, *y, kw, 20.0f, k, 12.0f, 400, 0, c->soft);
    p_text(pt, x + kw + 4.0f, *y, w - kw - 4.0f, 20.0f, v, 11.5f, 400, mono_v, vcol);
    *y += 22.0f;
}

// Renders the Sayfa panel (DOM/a11y tree + Styles/Box/A11y/Scene inspector).
static void render_sayfa_panel(HokkaDevToolsUI *ui, const HokkaDevTools *dt,
                               const HokkaDevToolsPainter *pt, const HokkaDevToolsPalette *c,
                               float y, float w, float h) {
    float det_w = clampf(w * 0.38f, 260.0f, 420.0f);
    float list_w = w - det_w;
    p_line(pt, list_w, y, list_w, y + h, 1.0f, c->line);

    p_clip(pt, 0, y, list_w, h - 28.0f);
    float ry = y + 4.0f - ui->scroll_left;
    for (uint32_t i = 0; i < dt->dom_count; i++) {
        const HokkaDtDomNode *dn = &dt->dom_nodes[i];
        if (dt->sayfa_subtab == 1 && !dn->a11y_role[0]) continue;
        if (dt->query[0] && !ui_ascii_istr(dn->tag, dt->query) && !ui_ascii_istr(dn->text_preview, dt->query) &&
            !ui_ascii_istr(dn->id_attr, dt->query)) {
            continue;
        }
        if (ry + 24.0f >= y && ry <= y + h) {
            int on = ((int)i == dt->selected_dom_idx);
            if (on) {
                p_rect(pt, 0, ry, list_w, 24.0f, c->row_on);
                p_rect(pt, 0, ry, 2.5f, 24.0f, c->taze);
            }
            char ref[16] = "";
            if (dn->kind == 1) snprintf(ref, sizeof(ref), "@n%u", dn->slot_id);
            p_text(pt, 14.0f, ry, 44.0f, 24.0f, ref, 11.0f, 500, 1, c->soft);
            float ind = 60.0f + (float)(dn->depth < 14 ? dn->depth : 14) * 14.0f;
            float max_lbl_w = list_w - ind - (dn->issue_ref[0] ? 54.0f : 12.0f);
            char lbl[160];
            if (dt->sayfa_subtab == 1) {
                snprintf(lbl, sizeof(lbl), "%s \"%s\"", dn->a11y_role, dn->a11y_name);
                p_text(pt, ind, ry, max_lbl_w, 24.0f, lbl, 11.5f, 500, 1, c->ink);
            } else if (dn->kind == 1) {
                snprintf(lbl, sizeof(lbl), "<%s%s%s>", dn->tag,
                         dn->id_attr[0] ? "#" : "", dn->id_attr);
                float tw = p_measure(pt, lbl, 11.5f, 500, 1);
                p_text(pt, ind, ry, max_lbl_w, 24.0f, lbl, 11.5f, 500, 1, c->taze);
                if (dn->text_preview[0] && ind + tw + 8.0f < list_w - 56.0f) {
                    p_text(pt, ind + tw + 8.0f, ry, max_lbl_w - tw - 8.0f, 24.0f,
                           dn->text_preview, 11.5f, 400, 0, c->soft);
                }
            } else if (dn->kind == 2) {
                snprintf(lbl, sizeof(lbl), "\"%s\"", dn->text_preview);
                p_text(pt, ind, ry, max_lbl_w, 24.0f, lbl, 11.5f, 400, 1, c->ink);
            } else {
                snprintf(lbl, sizeof(lbl), "%s", dn->tag);
                p_text(pt, ind, ry, max_lbl_w, 24.0f, lbl, 11.5f, 500, 1, c->ink);
            }
            if (dn->issue_ref[0]) {
                p_text(pt, list_w - 46.0f, ry, 36.0f, 24.0f, dn->issue_ref, 11.0f, 600, 1, c->bad);
            }
            add_hit(ui, 0, ry, list_w, 24.0f, HIT_DOM_ROW, (int)i, NULL);
        }
        ry += 24.0f;
    }
    p_unclip(pt);

    // Breadcrumb strip
    p_line(pt, 0, y + h - 28.0f, list_w, y + h - 28.0f, 1.0f, c->line);
    if (dt->selected_dom_idx >= 0 && (uint32_t)dt->selected_dom_idx < dt->dom_count) {
        const HokkaDtDomNode *dn = &dt->dom_nodes[dt->selected_dom_idx];
        char crumb[160];
        snprintf(crumb, sizeof(crumb), "html › body › %s%s%s", dn->tag,
                 dn->id_attr[0] ? "#" : "", dn->id_attr);
        p_text(pt, 14.0f, y + h - 28.0f, list_w - 28.0f, 28.0f, crumb, 11.5f, 500, 0, c->ink);
    }

    // Right inspector
    p_clip(pt, list_w, y, det_w, h);
    float dx = list_w + 16.0f;
    float dy = y + 12.0f - ui->scroll_right;
    float dw = det_w - 32.0f;
    if (dt->selected_dom_idx >= 0 && (uint32_t)dt->selected_dom_idx < dt->dom_count) {
        const HokkaDtDomNode *dn = &dt->dom_nodes[dt->selected_dom_idx];
        char head[96], ref[16];
        snprintf(head, sizeof(head), "%s%s%s", dn->tag, dn->id_attr[0] ? "#" : "", dn->id_attr);
        snprintf(ref, sizeof(ref), "@n%u", dn->slot_id);
        p_text(pt, dx, dy, dw - 52.0f, 22.0f, head, 14.5f, 700, 1, c->taze);
        p_text(pt, dx + dw - 48.0f, dy, 48.0f, 22.0f, ref, 11.5f, 500, 1, c->soft);
        dy += 26.0f;

        char lead[192];
        snprintf(lead, sizeof(lead), "%.0f × %.0f · konum %.0f, %.0f", dn->w, dn->h, dn->x, dn->y);
        p_text(pt, dx, dy, dw, 20.0f, lead, 12.0f, 400, 0, c->soft);
        dy += 28.0f;

        p_text(pt, dx, dy, dw, 16.0f, "STİLLER", 10.5f, 700, 0, c->soft);
        dy += 22.0f;

        // Parse `;`-separated `prop: val` pairs into structured .rule rows.
        struct { char prop[48]; char val[96]; } decls[12];
        int nd = 0;
        const char *cs_src = dn->computed_style[0] ? dn->computed_style : "display: block";
        const char *sp = cs_src;
        while (*sp && nd < 12) {
            const char *semi = strchr(sp, ';');
            const char *endp = semi ? semi : (sp + strlen(sp));
            const char *colp = NULL;
            for (const char *q = sp; q < endp; q++) {
                if (*q == ':') { colp = q; break; }
            }
            if (colp && colp > sp) {
                const char *ps = sp, *pe = colp;
                while (ps < pe && *ps == ' ') ps++;
                while (pe > ps && pe[-1] == ' ') pe--;
                const char *vs = colp + 1, *ve = endp;
                while (vs < ve && *vs == ' ') vs++;
                while (ve > vs && ve[-1] == ' ') ve--;
                if (pe > ps) {
                    size_t pn = (size_t)(pe - ps);
                    if (pn >= sizeof(decls[nd].prop)) pn = sizeof(decls[nd].prop) - 1;
                    memcpy(decls[nd].prop, ps, pn);
                    decls[nd].prop[pn] = '\0';
                    size_t vn = (size_t)(ve - vs);
                    if (vn >= sizeof(decls[nd].val)) vn = sizeof(decls[nd].val) - 1;
                    memcpy(decls[nd].val, vs, vn);
                    decls[nd].val[vn] = '\0';
                    nd++;
                }
            }
            if (!semi) break;
            sp = semi + 1;
        }

        float rule_h = 26.0f + (float)nd * 19.0f + 8.0f;
        p_rrect(pt, dx, dy, dw, rule_h, 8.0f, c->card);
        p_stroke_rrect(pt, dx, dy, dw, rule_h, 8.0f, 0.7f, c->line);
        p_text(pt, dx + 10.0f, dy + 6.0f, dw * 0.55f, 18.0f, head, 11.5f, 600, 1, c->taze);
        p_text(pt, dx + dw - 76.0f, dy + 6.0f, 66.0f, 18.0f, "hesaplanan", 10.5f, 400, 0, c->soft);
        float prop_w = clampf(dw * 0.44f, 88.0f, 130.0f);
        float rrow_y = dy + 26.0f;
        for (int k = 0; k < nd; k++) {
            p_text(pt, dx + 10.0f, rrow_y, prop_w, 19.0f, decls[k].prop, 11.0f, 400, 1, c->prop);
            p_text(pt, dx + 14.0f + prop_w, rrow_y, dw - prop_w - 24.0f, 19.0f, decls[k].val, 11.0f, 400, 1, c->ink);
            rrow_y += 19.0f;
        }
        dy += rule_h + 12.0f;

        p_text(pt, dx, dy, dw, 16.0f, "KUTU", 10.5f, 700, 0, c->soft);
        dy += 22.0f;
        // 4-layer concentric CSS box model: margin (dashed) -> border (solid) -> padding (dashed) -> content (taze tint)
        p_dashed_rect(pt, dx, dy, dw, 118.0f, c->line);
        p_text(pt, dx + 8.0f, dy + 1.0f, dw - 16.0f, 15.0f, "margin", 10.0f, 400, 0, c->soft);

        p_rrect(pt, dx + 14.0f, dy + 17.0f, dw - 28.0f, 86.0f, 3.0f, c->card);
        p_stroke_rrect(pt, dx + 14.0f, dy + 17.0f, dw - 28.0f, 86.0f, 3.0f, 1.0f, c->line);
        p_text(pt, dx + 20.0f, dy + 18.0f, dw - 40.0f, 15.0f, "border", 10.0f, 400, 0, c->soft);

        p_dashed_rect(pt, dx + 28.0f, dy + 34.0f, dw - 56.0f, 54.0f, c->line);
        p_text(pt, dx + 34.0f, dy + 35.0f, dw - 68.0f, 15.0f, "padding", 10.0f, 400, 0, c->soft);

        uint32_t content_bg = (c->taze & 0x00FFFFFFu) | 0x29000000u;
        p_rrect(pt, dx + 42.0f, dy + 52.0f, dw - 84.0f, 24.0f, 3.0f, content_bg);
        char box_sz[64];
        snprintf(box_sz, sizeof(box_sz), "%.0f × %.0f", dn->w, dn->h);
        float bsz_w = p_measure(pt, box_sz, 11.5f, 600, 1);
        float bsz_x = dx + (dw - bsz_w) * 0.5f;
        if (bsz_x < dx + 44.0f) bsz_x = dx + 44.0f;
        p_text(pt, bsz_x, dy + 54.0f, dw - 88.0f, 20.0f, box_sz, 11.5f, 600, 1, c->ink);
        dy += 130.0f;

        p_text(pt, dx, dy, dw, 16.0f, "ERİŞİLEBİLİRLİK", 10.5f, 700, 0, c->soft);
        dy += 22.0f;
        draw_kv_row(pt, c, dx, &dy, dw, "rol", dn->a11y_role[0] ? dn->a11y_role : "—", 0, c->ink);
        draw_kv_row(pt, c, dx, &dy, dw, "ad", dn->a11y_name[0] ? dn->a11y_name : "—", 0, c->ink);
        if (dn->contrast_ratio > 0.0) {
            char cr[48];
            snprintf(cr, sizeof(cr), "%.1f : 1 %s", dn->contrast_ratio,
                     dn->contrast_ratio >= 4.5 ? "yeterli" : "düşük");
            draw_kv_row(pt, c, dx, &dy, dw, "kontrast", cr, 0,
                        dn->contrast_ratio >= 4.5 ? c->good : c->bad);
        }

        if (dn->first_scene_idx != UINT32_MAX) {
            dy += 8.0f;
            p_text(pt, dx, dy, dw, 16.0f, "OLAYLAR VE SAHNE", 10.5f, 700, 0, c->soft);
            dy += 22.0f;
            char sref[48];
            snprintf(sref, sizeof(sref), "@p%u (%u ilkel) → Sahne", dn->first_scene_idx, dn->scene_prim_count);
            draw_kv_row(pt, c, dx, &dy, dw, "sahnede", sref, 1, c->taze);
            snprintf(sref, sizeof(sref), "@p%u", dn->first_scene_idx);
            add_hit(ui, dx + 110.0f, dy - 22.0f, dw - 110.0f, 22.0f, HIT_REF_LINK, 0, sref);
        }
    }
    p_unclip(pt);
}

// Renders the Konsol panel (logs, "null nereden geldi?" hint, REPL history & prompt).
static void render_konsol_panel(HokkaDevToolsUI *ui, const HokkaDevTools *dt,
                                const HokkaDevToolsPainter *pt, const HokkaDevToolsPalette *c,
                                float y, float w, float h) {
    p_clip(pt, 0, y, w, h);
    float ry = y + 4.0f - ui->scroll_left;
    for (uint32_t i = 0; i < dt->log_count; i++) {
        const HokkaDtLogEntry *le = &dt->logs[i];
        if (dt->console_filter == 1 && le->level != HOKKA_DT_LOG_ERROR) continue;
        if (dt->console_filter == 2 && le->level != HOKKA_DT_LOG_WARN) continue;
        if (dt->console_filter == 3 && le->level != HOKKA_DT_LOG_INFO) continue;
        if (dt->query[0] && !ui_ascii_istr(le->message, dt->query) && !ui_ascii_istr(le->source, dt->query)) continue;

        uint32_t row_bg = (le->level == HOKKA_DT_LOG_ERROR) ? c->err_bg
                        : (le->level == HOKKA_DT_LOG_WARN) ? c->warn_bg : 0;
        uint32_t lv_col = (le->level == HOKKA_DT_LOG_ERROR) ? c->bad
                        : (le->level == HOKKA_DT_LOG_WARN) ? c->warn : c->soft;
        const char *lv = (le->level == HOKKA_DT_LOG_ERROR) ? "hata"
                       : (le->level == HOKKA_DT_LOG_WARN) ? "uyarı" : "bilgi";

        if (row_bg) p_rect(pt, 0, ry, w, 28.0f, row_bg);
        p_text(pt, 14.0f, ry, 52.0f, 28.0f, lv, 11.0f, 600, 0, lv_col);
        p_text(pt, 72.0f, ry, w - 240.0f, 28.0f, le->message, 11.5f, 400, 1, c->ink);
        char sbuf[180];
        if (le->line > 0) snprintf(sbuf, sizeof(sbuf), "%s:%u", le->source, le->line);
        else snprintf(sbuf, sizeof(sbuf), "%s", le->source);
        p_text(pt, w - 160.0f, ry, 146.0f, 28.0f, sbuf, 11.0f, 400, 1, c->soft);
        p_line(pt, 0, ry + 27.5f, w, ry + 27.5f, 1.0f, c->line);
        ry += 28.0f;

        if (le->level == HOKKA_DT_LOG_ERROR && le->null_origin_expr[0]) {
            p_rrect(pt, 74.0f, ry + 2.0f, w - 92.0f, 42.0f, 6.0f, c->card);
            p_rect(pt, 74.0f, ry + 2.0f, 2.5f, 42.0f, c->bad);
            p_text(pt, 84.0f, ry + 4.0f, 150.0f, 18.0f, "null nereden geldi?", 11.5f, 700, 0, c->bad);
            p_text(pt, 224.0f, ry + 4.0f, w - 250.0f, 18.0f, le->null_origin_expr, 11.5f, 400, 1, c->ink);
            if (le->null_nearest_match[0]) {
                char nm[160];
                snprintf(nm, sizeof(nm), "en yakın eşleşme: %s", le->null_nearest_match);
                p_text(pt, 84.0f, ry + 22.0f, w - 110.0f, 18.0f, nm, 11.5f, 500, 1, c->taze);
            }
            ry += 48.0f;
        }
    }

    for (uint32_t i = 0; i < dt->repl_count; i++) {
        p_text(pt, 14.0f, ry, 28.0f, 22.0f, "›", 13.0f, 700, 1, c->taze);
        p_text(pt, 46.0f, ry, w - 60.0f, 22.0f, dt->repl[i].expr, 11.5f, 400, 1, c->ink);
        ry += 22.0f;
        p_text(pt, 46.0f, ry, w - 60.0f, 22.0f, dt->repl[i].result, 11.5f, 400, 1,
               dt->repl[i].is_error ? c->bad : c->str);
        p_line(pt, 0, ry + 21.5f, w, ry + 21.5f, 1.0f, c->line);
        ry += 24.0f;
    }

    // Live REPL prompt row
    p_rrect(pt, 10.0f, ry + 4.0f, w - 20.0f, 30.0f, 6.0f, c->field);
    if (ui->repl_focused) p_stroke_rrect(pt, 10.0f, ry + 4.0f, w - 20.0f, 30.0f, 6.0f, 1.2f, c->taze);
    p_text(pt, 20.0f, ry + 4.0f, 18.0f, 30.0f, "›", 14.0f, 700, 1, c->taze);
    const char *rtxt = ui->repl_input[0] ? ui->repl_input : "JS ifadesi veya @n12 yazıp Enter'a bas…";
    p_text(pt, 40.0f, ry + 4.0f, w - 60.0f, 30.0f, rtxt, 12.0f, 400, 1,
           ui->repl_input[0] ? c->ink : c->soft);
    add_hit(ui, 10.0f, ry + 4.0f, w - 20.0f, 30.0f, HIT_REPL_INPUT, 0, NULL);
    p_unclip(pt);
}

// Renders the Ağ panel (transfer/decoded summary, request table, waterfall, timing inspector).
static void render_ag_panel(HokkaDevToolsUI *ui, const HokkaDevTools *dt,
                            const HokkaDevToolsPainter *pt, const HokkaDevToolsPalette *c,
                            float y, float w, float h) {
    // Summary strip
    uint64_t xfer = 0, dec = 0;
    for (uint32_t i = 0; i < dt->net_count; i++) {
        xfer += dt->net_reqs[i].transfer_bytes;
        dec += dt->net_reqs[i].decoded_bytes;
    }
    char xb[32], db[32], sum[256];
    format_kb_mb(xfer, xb, sizeof(xb));
    format_kb_mb(dec, db, sizeof(db));
    snprintf(sum, sizeof(sum), "%u istek · %s aktarıldı · %s bellekte açıldı · yük %.0f ms",
             dt->net_count, xb, db, dt->load_ms);
    p_text(pt, 14.0f, y, w - 28.0f, 28.0f, sum, 12.0f, 500, 0, c->soft);
    p_line(pt, 0, y + 27.5f, w, y + 27.5f, 1.0f, c->line);
    y += 28.0f;
    h -= 28.0f;

    float det_w = clampf(w * 0.34f, 224.0f, 340.0f);
    float list_w = w - det_w;
    int compact = (list_w < 540.0f);
    p_line(pt, list_w, y, list_w, y + h, 1.0f, c->line);

    // Table header (drop secondary method/decoded columns on narrow splits so names never collide)
    if (compact) {
        float x_ak = list_w - 142.0f;
        float x_zm = list_w - 82.0f;
        float ad_w = x_ak - 142.0f;
        if (ad_w < 40.0f) ad_w = 40.0f;
        p_text(pt, 12.0f, y, 34.0f, 26.0f, "ref", 11.0f, 600, 0, c->soft);
        p_text(pt, 48.0f, y, 42.0f, 26.0f, "durum", 11.0f, 600, 0, c->soft);
        p_text(pt, 94.0f, y, 40.0f, 26.0f, "tür", 11.0f, 600, 0, c->soft);
        p_text(pt, 138.0f, y, ad_w, 26.0f, "ad", 11.0f, 600, 0, c->soft);
        p_text(pt, x_ak, y, 56.0f, 26.0f, "aktarım", 11.0f, 600, 0, c->soft);
        p_text(pt, x_zm, y, 72.0f, 26.0f, "zaman", 11.0f, 600, 0, c->soft);
    } else {
        p_text(pt, 14.0f, y, 36.0f, 26.0f, "ref", 11.0f, 600, 0, c->soft);
        p_text(pt, 54.0f, y, 44.0f, 26.0f, "durum", 11.0f, 600, 0, c->soft);
        p_text(pt, 102.0f, y, 48.0f, 26.0f, "yöntem", 11.0f, 600, 0, c->soft);
        p_text(pt, 154.0f, y, 44.0f, 26.0f, "tür", 11.0f, 600, 0, c->soft);
        p_text(pt, 202.0f, y, list_w - 440.0f, 26.0f, "ad", 11.0f, 600, 0, c->soft);
        p_text(pt, list_w - 234.0f, y, 60.0f, 26.0f, "aktarım", 11.0f, 600, 0, c->soft);
        p_text(pt, list_w - 170.0f, y, 64.0f, 26.0f, "bellekte", 11.0f, 600, 0, c->soft);
        p_text(pt, list_w - 102.0f, y, 90.0f, 26.0f, "zaman / akış", 11.0f, 600, 0, c->soft);
    }
    p_line(pt, 0, y + 25.5f, list_w, y + 25.5f, 1.0f, c->line);

    float max_ms = (float)(dt->load_ms > 100.0 ? dt->load_ms : 100.0);
    p_clip(pt, 0, y + 26.0f, list_w, h - 26.0f);
    float ry = y + 28.0f - ui->scroll_left;
    for (uint32_t i = 0; i < dt->net_count; i++) {
        const HokkaDtNetRequest *nr = &dt->net_reqs[i];
        if (dt->net_filter == 1 && nr->kind != HOKKA_DT_NET_DOC) continue;
        if (dt->net_filter == 2 && nr->kind != HOKKA_DT_NET_JS) continue;
        if (dt->net_filter == 3 && nr->kind != HOKKA_DT_NET_CSS) continue;
        if (dt->net_filter == 4 && nr->kind != HOKKA_DT_NET_IMG) continue;
        if (dt->net_filter == 5 && nr->ok) continue;
        if (dt->net_filter == 6 && !nr->blocked) continue;
        if (dt->query[0] && !ui_ascii_istr(nr->url, dt->query)) continue;

        if (ry + 24.0f >= y + 26.0f && ry <= y + h) {
            int on = ((int)i == dt->selected_net_idx);
            if (on) {
                p_rect(pt, 0, ry, list_w, 24.0f, c->row_on);
                p_rect(pt, 0, ry, 2.5f, 24.0f, c->taze);
            }
            char rid[16], st[16], tx[24], mem[24], dur[24];
            snprintf(rid, sizeof(rid), "#r%u", nr->id);
            if (nr->blocked) snprintf(st, sizeof(st), "engel");
            else snprintf(st, sizeof(st), "%ld", nr->status_code);
            format_kb_mb(nr->transfer_bytes, tx, sizeof(tx));
            format_kb_mb(nr->decoded_bytes, mem, sizeof(mem));
            snprintf(dur, sizeof(dur), "%.0fms", nr->total_us / 1000.0);
            uint32_t scol = nr->blocked ? c->soft : (!nr->ok ? c->bad : c->ink);

            const char *kname = nr->kind == HOKKA_DT_NET_DOC ? "belge" :
                                nr->kind == HOKKA_DT_NET_JS ? "js" : nr->kind == HOKKA_DT_NET_CSS ? "css" :
                                nr->kind == HOKKA_DT_NET_IMG ? "img" : "font";
            float wfx = compact ? (list_w - 82.0f) : (list_w - 102.0f);
            float wfw = compact ? 70.0f : 86.0f;
            if (compact) {
                float x_ak = list_w - 142.0f;
                float ad_w = x_ak - 142.0f;
                if (ad_w < 40.0f) ad_w = 40.0f;
                p_text(pt, 12.0f, ry, 34.0f, 24.0f, rid, 11.0f, 500, 1, c->soft);
                p_text(pt, 48.0f, ry, 42.0f, 24.0f, st, 11.5f, 600, 1, scol);
                p_text(pt, 94.0f, ry, 40.0f, 24.0f, kname, 11.0f, 400, 0, c->soft);
                p_text(pt, 138.0f, ry, ad_w, 24.0f, nr->short_name, 11.5f, 400, 1, c->ink);
                p_text(pt, x_ak, ry, 56.0f, 24.0f, nr->blocked ? "—" : tx, 11.0f, 400, 1, c->ink);
            } else {
                p_text(pt, 14.0f, ry, 36.0f, 24.0f, rid, 11.0f, 500, 1, c->soft);
                p_text(pt, 54.0f, ry, 44.0f, 24.0f, st, 11.5f, 600, 1, scol);
                p_text(pt, 102.0f, ry, 48.0f, 24.0f, nr->method, 11.0f, 400, 1, c->soft);
                p_text(pt, 154.0f, ry, 44.0f, 24.0f, kname, 11.0f, 400, 0, c->soft);
                p_text(pt, 202.0f, ry, list_w - 440.0f, 24.0f, nr->short_name, 11.5f, 400, 1, c->ink);
                p_text(pt, list_w - 234.0f, ry, 60.0f, 24.0f, nr->blocked ? "—" : tx, 11.0f, 400, 1, c->ink);
                p_text(pt, list_w - 170.0f, ry, 64.0f, 24.0f, nr->blocked ? "—" : mem, 11.0f, 400, 1, c->ink);
            }

            // Waterfall bar
            float bar_l = (float)(nr->start_offset_ms / max_ms) * wfw;
            float bar_w = (float)((nr->total_us / 1000.0) / max_ms) * wfw;
            if (bar_w < 3.0f && !nr->blocked) bar_w = 3.0f;
            if (!nr->blocked) p_rrect(pt, wfx + clampf(bar_l, 0.0f, wfw - 3.0f), ry + 9.0f,
                                      clampf(bar_w, 3.0f, wfw), 6.0f, 2.0f, c->taze);
            add_hit(ui, 0, ry, list_w, 24.0f, HIT_NET_ROW, (int)i, NULL);
        }
        ry += 24.0f;
    }
    p_unclip(pt);

    // Detail pane
    p_clip(pt, list_w, y, det_w, h);
    float dx = list_w + 16.0f;
    float dy = y + 12.0f - ui->scroll_right;
    float dw = det_w - 32.0f;
    if (dt->selected_net_idx >= 0 && (uint32_t)dt->selected_net_idx < dt->net_count) {
        const HokkaDtNetRequest *nr = &dt->net_reqs[dt->selected_net_idx];
        char st[32], rid[16];
        snprintf(st, sizeof(st), "%ld %s", nr->status_code, nr->short_name);
        snprintf(rid, sizeof(rid), "#r%u", nr->id);
        p_text(pt, dx, dy, dw - 44.0f, 22.0f, st, 14.0f, 700, 0, nr->ok ? c->ink : c->bad);
        p_text(pt, dx + dw - 40.0f, dy, 40.0f, 22.0f, rid, 11.5f, 500, 1, c->soft);
        dy += 24.0f;
        p_text(pt, dx, dy, dw, 20.0f, nr->url, 11.5f, 400, 1, c->soft);
        dy += 28.0f;

        p_text(pt, dx, dy, dw, 16.0f, "ZAMANLAMA", 10.5f, 700, 0, c->soft);
        dy += 22.0f;
        double tot = nr->total_us > 1.0 ? nr->total_us : 1.0;
        const char *tn[4] = { "dns", "bağlantı", "bekleme", "indirme" };
        double tv[4] = { nr->dns_us, nr->connect_us, nr->ttfb_us, nr->download_us };
        for (int k = 0; k < 4; k++) {
            char ms[24];
            snprintf(ms, sizeof(ms), "%.1f ms", tv[k] / 1000.0);
            p_text(pt, dx, dy, 68.0f, 20.0f, tn[k], 11.5f, 400, 0, c->soft);
            float bw = (float)(tv[k] / tot) * (dw - 134.0f);
            if (bw < 2.0f && tv[k] > 0.0) bw = 2.0f;
            p_rrect(pt, dx + 70.0f, dy + 6.0f, bw, 8.0f, 2.0f, c->taze);
            p_text(pt, dx + dw - 58.0f, dy, 58.0f, 20.0f, ms, 11.5f, 500, 1, c->soft);
            dy += 22.0f;
        }

        dy += 10.0f;
        p_text(pt, dx, dy, dw, 16.0f, "YANIT BAŞLIKLARI", 10.5f, 700, 0, c->soft);
        dy += 20.0f;
        draw_kv_row(pt, c, dx, &dy, dw, "content-type", nr->content_type[0] ? nr->content_type : "—", 1, c->ink);

        dy += 10.0f;
        float bx = dx;
        p_rrect(pt, bx, dy, 96.0f, 26.0f, 6.0f, c->card);
        p_stroke_rrect(pt, bx, dy, 96.0f, 26.0f, 6.0f, 0.6f, c->line);
        p_text(pt, bx + 10.0f, dy, 76.0f, 26.0f, "Tekrar gönder", 11.5f, 500, 0, c->ink);
        add_hit(ui, bx, dy, 96.0f, 26.0f, HIT_ACT_BTN, ACT_REPLAY_NET, nr->url);

        bx += 104.0f;
        p_rrect(pt, bx, dy, 74.0f, 26.0f, 6.0f, c->card);
        p_stroke_rrect(pt, bx, dy, 74.0f, 26.0f, 6.0f, 0.6f, c->line);
        p_text(pt, bx + 14.0f, dy, 46.0f, 26.0f, "Engelle", 11.5f, 500, 0, c->bad);
        add_hit(ui, bx, dy, 74.0f, 26.0f, HIT_ACT_BTN, ACT_BLOCK_NET, nr->short_name);
    }
    p_unclip(pt);
}

// Renders the Kod panel (source file list, syntax-colored code view, debugger sidebar).
static void render_kod_panel(HokkaDevToolsUI *ui, const HokkaDevTools *dt,
                             const HokkaDevToolsPainter *pt, const HokkaDevToolsPalette *c,
                             float y, float w, float h) {
    float side_w = 200.0f;
    float det_w = clampf(w * 0.28f, 240.0f, 320.0f);
    float code_w = w - side_w - det_w;
    if (code_w < 200.0f) { side_w = 140.0f; det_w = 220.0f; code_w = w - side_w - det_w; }

    p_line(pt, side_w, y, side_w, y + h, 1.0f, c->line);
    p_line(pt, side_w + code_w, y, side_w + code_w, y + h, 1.0f, c->line);

    // File tree
    p_clip(pt, 0, y, side_w, h);
    float fy = y + 6.0f;
    for (uint32_t i = 0; i < dt->source_count; i++) {
        int on = ((int)i == dt->selected_source_idx);
        if (on) {
            p_rect(pt, 0, fy, side_w, 26.0f, c->row_on);
            p_rect(pt, 0, fy, 2.5f, 26.0f, c->taze);
        }
        p_text(pt, 12.0f, fy, side_w - 24.0f, 26.0f, dt->sources[i].name, 12.0f, 500, 1, c->ink);
        add_hit(ui, 0, fy, side_w, 26.0f, HIT_SOURCE_ROW, (int)i, NULL);
        fy += 26.0f;
    }
    p_unclip(pt);

    // Source lines
    p_clip(pt, side_w, y, code_w, h);
    if (dt->selected_source_idx >= 0 && (uint32_t)dt->selected_source_idx < dt->source_count) {
        const HokkaDtSourceFile *sf = &dt->sources[dt->selected_source_idx];
        p_text(pt, side_w + 14.0f, y, code_w - 28.0f, 30.0f, sf->name, 12.0f, 600, 1, c->ink);
        p_line(pt, side_w, y + 29.5f, side_w + code_w, y + 29.5f, 1.0f, c->line);

        float cy = y + 34.0f - ui->scroll_left;
        if (sf->code && sf->code_len > 0) {
            const char *p = sf->code;
            uint32_t line = 1;
            while (*p && cy < y + h + 21.0f) {
                const char *nl = strchr(p, '\n');
                size_t lsz = nl ? (size_t)(nl - p) : strlen(p);
                while (lsz > 0 && p[lsz - 1] == '\r') lsz--;
                if (cy + 21.0f >= y + 30.0f) {
                    int stop = (line == sf->stop_line && sf->stop_line > 0);
                    if (stop) {
                        p_rect(pt, side_w, cy, code_w, 21.0f, c->warn_bg);
                        p_rrect(pt, side_w + 8.0f, cy + 3.0f, 26.0f, 15.0f, 3.0f, c->taze);
                    }
                    char lnum[16];
                    snprintf(lnum, sizeof(lnum), "%u", line);
                    p_text(pt, side_w + 8.0f, cy, 32.0f, 21.0f, lnum, 11.0f, stop ? 700 : 400, 1,
                           stop ? c->on_taze : c->soft);
                    char ltxt[200];
                    size_t cpy = lsz < sizeof(ltxt) - 1 ? lsz : sizeof(ltxt) - 1;
                    memcpy(ltxt, p, cpy);
                    ltxt[cpy] = '\0';
                    const char *trim = ltxt;
                    while (*trim == ' ' || *trim == '\t') trim++;
                    uint32_t lcol = c->ink;
                    if (sf->is_html) {
                        if (strncmp(trim, "<!--", 4) == 0) lcol = c->soft;
                        else if (trim[0] == '<') lcol = c->taze;
                    } else if (sf->is_css) {
                        if (strncmp(trim, "/*", 2) == 0) lcol = c->soft;
                        else if (strchr(trim, ':') && trim[strlen(trim) - 1] == ';') lcol = c->prop;
                        else if (strchr(trim, '{')) lcol = c->taze;
                    } else {
                        if (strncmp(trim, "//", 2) == 0) lcol = c->soft;
                        else if (strstr(trim, "function") || strstr(trim, "const ") || strstr(trim, "let ")) lcol = c->prop;
                    }
                    p_text(pt, side_w + 52.0f, cy, code_w - 60.0f, 21.0f, ltxt, 12.0f, 400, 1, lcol);
                }
                if (!nl) break;
                p = nl + 1;
                line++;
                cy += 21.0f;
            }
        } else {
            p_text(pt, side_w + 16.0f, y + 44.0f, code_w - 32.0f, 24.0f,
                   "(kaynak kodu henüz yüklenmedi veya dış stil)", 12.0f, 400, 0, c->soft);
        }
    }
    p_unclip(pt);

    // Debugger sidebar
    float dx = side_w + code_w + 14.0f;
    float dy = y + 12.0f;
    float dw = det_w - 28.0f;
    p_rrect(pt, dx, dy, dw, 32.0f, 7.0f, dt->kod_paused ? c->warn_bg : c->card);
    p_text(pt, dx + 10.0f, dy, dw - 20.0f, 32.0f,
           dt->kod_paused ? dt->kod_pause_reason : "Hata ayıklayıcı hazır", 12.0f, 600, 0,
           dt->kod_paused ? c->warn : c->soft);
    dy += 44.0f;

    p_text(pt, dx, dy, dw, 16.0f, "ÇAĞRI YIĞINI", 10.5f, 700, 0, c->soft);
    dy += 22.0f;
    for (uint32_t i = 0; i < dt->log_count && i < 4; i++) {
        if (dt->logs[i].level == HOKKA_DT_LOG_ERROR) {
            p_text(pt, dx, dy, dw, 20.0f, dt->logs[i].source, 11.5f, 500, 1, c->ink);
            dy += 20.0f;
        }
    }
}

// Renders the Zaman panel (frame bar chart + 8.3ms budget line, flame bars, Web Vitals, detail).
static void render_zaman_panel(HokkaDevToolsUI *ui, const HokkaDevTools *dt,
                               const HokkaDevToolsPainter *pt, const HokkaDevToolsPalette *c,
                               float y, float w, float h) {
    float det_w = clampf(w * 0.30f, 260.0f, 340.0f);
    float left_w = w - det_w;
    p_line(pt, left_w, y, left_w, y + h, 1.0f, c->line);

    // Lane 1: Frame bar chart + 8.3ms (120 Hz) budget line
    p_text(pt, 14.0f, y + 8.0f, left_w - 28.0f, 18.0f, "Kareler   ms · bütçe 8.3 (120 Hz)", 11.5f, 600, 0, c->ink);
    float chart_y = y + 32.0f;
    float chart_h = 86.0f;
    float chart_w = left_w - 28.0f;
    float max_ms = 32.0f;
    if (dt->worst_ms > max_ms) max_ms = dt->worst_ms;
    float budget_y = chart_y + chart_h - (8.3f / max_ms) * chart_h;
    p_line(pt, 14.0f, budget_y, 14.0f + chart_w, budget_y, 1.0f, c->soft);

    uint32_t n = dt->frame_count;
    float slot_w = chart_w / (float)HOKKA_DT_FRAME_RING_CAP;
    for (uint32_t i = 0; i < n; i++) {
        uint32_t idx = (dt->frame_head + HOKKA_DT_FRAME_RING_CAP - n + i) % HOKKA_DT_FRAME_RING_CAP;
        const HokkaDtFrameSample *fs = &dt->frames[idx];
        float bh = clampf((fs->total_ms / max_ms) * chart_h, 3.0f, chart_h);
        float bx = 14.0f + (float)i * slot_w;
        float by = chart_y + chart_h - bh;
        int on = ((int)i == dt->selected_frame_pos);
        uint32_t bcol = on ? c->bad : (fs->total_ms > 8.3f ? c->warn : c->taze);
        p_rrect(pt, bx, by, (slot_w > 3.0f ? slot_w - 2.0f : 2.0f), bh, 1.5f, bcol);
        if (on) p_stroke_rrect(pt, bx - 1.0f, by - 1.0f, slot_w, bh + 2.0f, 2.0f, 1.2f, c->ink);
        add_hit(ui, bx, chart_y, slot_w, chart_h, HIT_FRAME_BAR, (int)i, NULL);
    }
    p_line(pt, 0, chart_y + chart_h + 10.0f, left_w, chart_y + chart_h + 10.0f, 1.0f, c->line);

    // Lane 2: Main thread multi-row flame chart (Görev -> stages -> raster breakdown) + GPU lane
    float fy = chart_y + chart_h + 18.0f;
    if (n > 0 && dt->selected_frame_pos >= 0 && (uint32_t)dt->selected_frame_pos < n) {
        uint32_t idx = (dt->frame_head + HOKKA_DT_FRAME_RING_CAP - n +
                        (uint32_t)dt->selected_frame_pos) % HOKKA_DT_FRAME_RING_CAP;
        const HokkaDtFrameSample *fs = &dt->frames[idx];
        char mth[96];
        snprintf(mth, sizeof(mth), "Ana iş parçacığı   kare #%u · %.1f ms", fs->frame_id, fs->total_ms);
        p_text(pt, 14.0f, fy, left_w - 28.0f, 18.0f, mth, 11.5f, 600, 0, c->ink);
        fy += 22.0f;

        float sum_stages = fs->layout_ms + fs->scene_ms + fs->frame_plan_ms +
                           fs->raster_ms + fs->upload_ms + fs->gpu_present_ms;
        float tot = (fs->total_ms > sum_stages) ? fs->total_ms : sum_stages;
        if (tot < 0.05f) tot = 1.0f;

        p_rrect(pt, 14.0f, fy, chart_w, 21.0f, 3.0f, c->row_on);
        char top_lbl[64];
        snprintf(top_lbl, sizeof(top_lbl), "Görev · kare #%u (%.1f ms)", fs->frame_id, fs->total_ms);
        p_text(pt, 20.0f, fy, chart_w - 12.0f, 21.0f, top_lbl, 11.0f, 500, 0, c->ink);

        uint32_t col_layout = 0x4D8E6CD8u;
        uint32_t col_scene  = (c->taze & 0x00FFFFFFu) | 0x4D000000u;
        uint32_t col_plan   = (c->taze & 0x00FFFFFFu) | 0x36000000u;
        uint32_t col_rast   = (c->warn & 0x00FFFFFFu) | 0x61000000u;
        uint32_t col_rast2  = (c->warn & 0x00FFFFFFu) | 0x33000000u;
        uint32_t col_up     = 0x4D2E9E8Fu;

        struct { const char *name; float ms; uint32_t col; } segs[5] = {
            { "Düzen",      fs->layout_ms,     col_layout },
            { "Sahne",      fs->scene_ms,      col_scene  },
            { "Plan",       fs->frame_plan_ms, col_plan   },
            { "CPU raster", fs->raster_ms,     col_rast   },
            { "Yükleme",    fs->upload_ms,     col_up     }
        };
        float sx = 14.0f;
        float rast_x = 14.0f, rast_w = 0.0f;
        for (int k = 0; k < 5; k++) {
            float sw = (segs[k].ms / tot) * chart_w;
            if (segs[k].ms > 0.0f && sw < 4.0f) sw = 4.0f;
            if (sx + sw > 14.0f + chart_w) sw = (14.0f + chart_w) - sx;
            if (sw <= 1.0f) continue;
            if (k == 3) { rast_x = sx; rast_w = sw; }
            p_rrect(pt, sx, fy + 24.0f, sw - 1.0f, 21.0f, 3.0f, segs[k].col);
            if (sw > 30.0f) {
                p_text(pt, sx + 4.0f, fy + 24.0f, sw - 8.0f, 21.0f,
                       segs[k].name, 10.5f, (k == 3) ? 600 : 500, 0, c->ink);
            }
            sx += sw;
        }

        // Row 3: CPU raster sub-spans (Metin / Görüntü / Dikdörtgen) under CPU raster
        if (rast_w > 4.0f) {
            float rt_sum = fs->raster_text_ms + fs->raster_image_ms + fs->raster_rect_ms;
            if (rt_sum <= 0.0001f) rt_sum = fs->raster_ms > 0.0f ? fs->raster_ms : 1.0f;
            struct { const char *name; float ms; } rsubs[3] = {
                { "Metin",      fs->raster_text_ms },
                { "Görüntü",    fs->raster_image_ms },
                { "Dikdörtgen", fs->raster_rect_ms }
            };
            float rx2 = rast_x;
            for (int k = 0; k < 3; k++) {
                float rsw = (rsubs[k].ms / rt_sum) * rast_w;
                if (rsubs[k].ms > 0.0f && rsw < 3.0f) rsw = 3.0f;
                if (rx2 + rsw > rast_x + rast_w) rsw = (rast_x + rast_w) - rx2;
                if (rsw <= 1.0f) continue;
                p_rrect(pt, rx2, fy + 48.0f, rsw - 1.0f, 21.0f, 3.0f, col_rast2);
                if (rsw > 28.0f) {
                    p_text(pt, rx2 + 4.0f, fy + 48.0f, rsw - 8.0f, 21.0f,
                           rsubs[k].name, 10.5f, 500, 0, c->ink);
                }
                rx2 += rsw;
            }
        }

        // Lane 3: GPU Present lane
        float gy = fy + 76.0f;
        p_line(pt, 0, gy, left_w, gy, 1.0f, c->line);
        p_text(pt, 14.0f, gy + 8.0f, 44.0f, 20.0f, "GPU", 11.5f, 600, 0, c->ink);
        float gw = (fs->gpu_present_ms / tot) * chart_w;
        if (fs->gpu_present_ms > 0.0f && gw < 54.0f) gw = 54.0f;
        if (gw > chart_w * 0.4f) gw = chart_w * 0.4f;
        float gx = 14.0f + chart_w - gw;
        if (gx < 64.0f) gx = 64.0f;
        char glbl[32];
        snprintf(glbl, sizeof(glbl), "Sun %.1f", fs->gpu_present_ms);
        p_rrect(pt, gx, gy + 8.0f, (14.0f + chart_w) - gx, 21.0f, 3.0f, col_up);
        p_text(pt, gx + 6.0f, gy + 8.0f, (14.0f + chart_w) - gx - 10.0f, 21.0f, glbl, 10.5f, 500, 0, c->ink);
        fy = gy + 36.0f;
    } else {
        p_text(pt, 14.0f, fy, left_w - 28.0f, 18.0f, "Ana iş parçacığı", 11.5f, 600, 0, c->ink);
        fy += 60.0f;
    }
    p_line(pt, 0, fy, left_w, fy, 1.0f, c->line);

    // Web Vitals strip
    char vit[160];
    snprintf(vit, sizeof(vit), "LCP %.2f sn   ·   CLS %.2f   ·   INP %.0f ms   ·   p50 %.1f ms   ·   p95 %.1f ms",
             dt->lcp_ms / 1000.0f, dt->cls, dt->inp_ms, dt->p50_ms, dt->p95_ms);
    p_text(pt, 14.0f, fy + 8.0f, left_w - 28.0f, 24.0f, vit, 12.0f, 500, 0, c->ink);

    // Right detail
    float dx = left_w + 16.0f;
    float dy = y + 12.0f;
    float dw = det_w - 32.0f;
    if (n > 0 && dt->selected_frame_pos >= 0 && (uint32_t)dt->selected_frame_pos < n) {
        uint32_t idx = (dt->frame_head + HOKKA_DT_FRAME_RING_CAP - n +
                        (uint32_t)dt->selected_frame_pos) % HOKKA_DT_FRAME_RING_CAP;
        const HokkaDtFrameSample *fs = &dt->frames[idx];
        char fh[64], fb[48];
        snprintf(fh, sizeof(fh), "Kare #%u", fs->frame_id);
        snprintf(fb, sizeof(fb), "%.1f ms %s", fs->total_ms, fs->total_ms > 8.3f ? "· bütçe aşıldı" : "· bütçe içi");
        p_text(pt, dx, dy, 96.0f, 22.0f, fh, 14.5f, 700, 0, c->ink);
        p_text(pt, dx + 98.0f, dy, dw - 98.0f, 22.0f, fb, 11.5f, 600, 0, fs->total_ms > 8.3f ? c->bad : c->good);
        dy += 30.0f;

        p_text(pt, dx, dy, dw, 16.0f, "DAĞILIM", 10.5f, 700, 0, c->soft);
        dy += 22.0f;
        char b0[32], b1[32], b2[32], b3[32], b4[32], b5[32], rsub[96];
        snprintf(b0, sizeof(b0), "%.2f ms", fs->layout_ms);
        snprintf(b1, sizeof(b1), "%.2f ms", fs->scene_ms);
        snprintf(b2, sizeof(b2), "%.2f ms", fs->frame_plan_ms);
        snprintf(b3, sizeof(b3), "%.2f ms", fs->raster_ms);
        snprintf(rsub, sizeof(rsub), "metin %.2f · gör %.2f · dik %.2f",
                 fs->raster_text_ms, fs->raster_image_ms, fs->raster_rect_ms);
        snprintf(b4, sizeof(b4), "%.2f ms", fs->upload_ms);
        snprintf(b5, sizeof(b5), "%.2f ms", fs->gpu_present_ms);
        draw_kv_row(pt, c, dx, &dy, dw, "Düzen", b0, 1, c->ink);
        draw_kv_row(pt, c, dx, &dy, dw, "Sahne", b1, 1, c->ink);
        draw_kv_row(pt, c, dx, &dy, dw, "Kare planı", b2, 1, c->ink);
        draw_kv_row(pt, c, dx, &dy, dw, "CPU raster", b3, 1, c->ink);
        p_text(pt, dx + 8.0f, dy - 4.0f, dw - 8.0f, 16.0f, rsub, 10.5f, 400, 1, c->soft);
        dy += 16.0f;
        draw_kv_row(pt, c, dx, &dy, dw, "Yükleme", b4, 1, c->ink);
        draw_kv_row(pt, c, dx, &dy, dw, "GPU Sun", b5, 1, c->ink);

        dy += 10.0f;
        p_text(pt, dx, dy, dw, 16.0f, "KARE PLANI", 10.5f, 700, 0, c->soft);
        dy += 22.0f;
        char p0[32], p1[32], p2[32];
        snprintf(p0, sizeof(p0), "%u ilkel", fs->plan_stats.total_items);
        snprintf(p1, sizeof(p1), "%u görünür", fs->plan_stats.drawn_items);
        snprintf(p2, sizeof(p2), "%u örtülü", fs->plan_stats.culled_items);
        draw_kv_row(pt, c, dx, &dy, dw, "sahnede", p0, 0, c->ink);
        draw_kv_row(pt, c, dx, &dy, dw, "çizilen", p1, 0, c->ink);
        draw_kv_row(pt, c, dx, &dy, dw, "atlanan", p2, 0, c->ink);
    }
}

// Renders the Bellek panel (total/reclaimable header, 8-segment stacked bar, &m1..&m8 ledger).
static void render_bellek_panel(HokkaDevToolsUI *ui, const HokkaDevTools *dt,
                                const HokkaDevToolsPainter *pt, const HokkaDevToolsPalette *c,
                                float y, float w, float h) {
    p_clip(pt, 0, y, w, h);
    char tot[32], rec[32], rbtn[64];
    format_kb_mb(dt->total_mem_bytes, tot, sizeof(tot));
    format_kb_mb(dt->total_reclaimable_bytes, rec, sizeof(rec));
    snprintf(rbtn, sizeof(rbtn), "Şimdi %s bırak", rec);

    p_text(pt, 14.0f, y + 10.0f, 140.0f, 30.0f, tot, 22.0f, 700, 0, c->ink);
    char sub[128];
    snprintf(sub, sizeof(sub), "sekme %u · %s", dt->tab_idx, dt->doc_origin[0] ? dt->doc_origin : "yerel");
    p_text(pt, 154.0f, y + 16.0f, w - 340.0f, 22.0f, sub, 12.0f, 400, 0, c->soft);

    float bw = p_measure(pt, rbtn, 12.0f, 600, 0) + 24.0f;
    p_rrect(pt, w - 16.0f - bw, y + 12.0f, bw, 28.0f, 6.0f, c->taze);
    p_text(pt, w - 4.0f - bw, y + 12.0f, bw - 24.0f, 28.0f, rbtn, 12.0f, 600, 0, c->on_taze);
    add_hit(ui, w - 16.0f - bw, y + 12.0f, bw, 28.0f, HIT_ACT_BTN, ACT_RECLAIM_MEM, NULL);

    // 8-segment stacked bar
    float sx = 14.0f;
    float bar_w = w - 28.0f;
    double denom = dt->total_mem_bytes > 0 ? (double)dt->total_mem_bytes : 1.0;
    for (int i = 0; i < HOKKA_DT_LEDGER_COUNT; i++) {
        float sw = (float)((double)dt->ledger[i].bytes / denom) * bar_w;
        if (sw < 2.0f && dt->ledger[i].bytes > 0) sw = 2.0f;
        p_rrect(pt, sx, y + 50.0f, sw > 2.0f ? sw - 2.0f : sw, 14.0f, 2.0f, dt->ledger[i].color_argb);
        sx += sw;
    }

    float ry = y + 76.0f;
    p_text(pt, 14.0f, ry, 44.0f, 24.0f, "ref", 11.0f, 600, 0, c->soft);
    p_text(pt, 62.0f, ry, 170.0f, 24.0f, "ne", 11.0f, 600, 0, c->soft);
    p_text(pt, 236.0f, ry, 80.0f, 24.0f, "boyut", 11.0f, 600, 0, c->soft);
    p_text(pt, 324.0f, ry, w - 450.0f, 24.0f, "neden tutuluyor", 11.0f, 600, 0, c->soft);
    p_text(pt, w - 110.0f, ry, 96.0f, 24.0f, "bırakılabilir", 11.0f, 600, 0, c->soft);
    p_line(pt, 0, ry + 23.5f, w, ry + 23.5f, 1.0f, c->line);
    ry += 26.0f;

    for (int i = 0; i < HOKKA_DT_LEDGER_COUNT; i++) {
        const HokkaDtMemoryItem *m = &dt->ledger[i];
        int on = (i == dt->selected_ledger_idx);
        if (on) {
            p_rect(pt, 0, ry, w, 28.0f, c->row_on);
            p_rect(pt, 0, ry, 2.5f, 28.0f, c->taze);
        }
        char sz[24], rb[24];
        format_kb_mb(m->bytes, sz, sizeof(sz));
        if (m->reclaimable_bytes > 0) format_kb_mb(m->reclaimable_bytes, rb, sizeof(rb));
        else snprintf(rb, sizeof(rb), "—");
        p_text(pt, 14.0f, ry, 44.0f, 28.0f, m->ref, 11.0f, 500, 1, c->soft);
        p_rrect(pt, 62.0f, ry + 10.0f, 8.0f, 8.0f, 2.0f, m->color_argb);
        p_text(pt, 76.0f, ry, 156.0f, 28.0f, m->name, 12.0f, 500, 0, c->ink);
        p_text(pt, 236.0f, ry, 80.0f, 28.0f, sz, 12.0f, 500, 1, c->ink);
        p_text(pt, 324.0f, ry, w - 450.0f, 28.0f, m->reason, 12.0f, 400, 0, c->soft);
        p_text(pt, w - 110.0f, ry, 96.0f, 28.0f, rb, 12.0f, 600, 1,
               m->reclaimable_bytes > 0 ? c->good : c->soft);
        add_hit(ui, 0, ry, w, 28.0f, HIT_LEDGER_ROW, i, NULL);
        ry += 28.0f;
    }

    ry += 12.0f;
    p_text(pt, 14.0f, ry, w - 28.0f, 18.0f, "JS YIĞINI (V8)", 10.5f, 700, 0, c->soft);
    ry += 22.0f;
    if (dt->v8_heap.valid && dt->v8_heap.total_heap_bytes > 0) {
        char u[32], t[32], l[32], vline[160];
        format_kb_mb(dt->v8_heap.used_heap_bytes, u, sizeof(u));
        format_kb_mb(dt->v8_heap.total_heap_bytes, t, sizeof(t));
        format_kb_mb(dt->v8_heap.heap_limit_bytes, l, sizeof(l));
        snprintf(vline, sizeof(vline), "kullanılan %s  ·  ayrılan %s  ·  sınır %s", u, t, l);
        p_text(pt, 14.0f, ry, w - 28.0f, 22.0f, vline, 12.0f, 400, 1, c->ink);
    } else {
        p_text(pt, 14.0f, ry, w - 28.0f, 22.0f,
               "JS kapalı veya betik çalışmadı (V8 yığını 0 B)", 12.0f, 400, 0, c->soft);
    }
    p_unclip(pt);
}

// Renders the Sahne panel (primitive counts, Scene IR wireframe, selected @p inspector).
static void render_sahne_panel(HokkaDevToolsUI *ui, const HokkaDevTools *dt,
                               const HokkaDevToolsPainter *pt, const HokkaDevToolsPalette *c,
                               float y, float w, float h) {
    float left_w = (w < 760.0f) ? 168.0f : 210.0f;
    float det_w = clampf(w * 0.30f, 232.0f, 320.0f);
    float mid_w = w - left_w - det_w;
    p_line(pt, left_w, y, left_w, y + h, 1.0f, c->line);
    p_line(pt, left_w + mid_w, y, left_w + mid_w, y + h, 1.0f, c->line);

    // Primitive counts
    struct { const char *n; uint32_t v; } rows[6] = {
        { "Metin dizisi", dt->scene_text_count },
        { "Dikdörtgen",   dt->scene_rect_count },
        { "Kenarlık",     dt->scene_border_count },
        { "Kırpma",       dt->scene_clip_count },
        { "Görüntü",      dt->scene_image_count },
        { "Toplam",       dt->scene_count }
    };
    float ry = y + 8.0f;
    for (int i = 0; i < 6; i++) {
        char num[16];
        snprintf(num, sizeof(num), "%u", rows[i].v);
        if (i == 5) p_line(pt, 10.0f, ry, left_w - 10.0f, ry, 1.0f, c->line);
        p_text(pt, 12.0f, ry, left_w - 68.0f, 26.0f, rows[i].n, 12.0f, i == 5 ? 700 : 400, 0, c->ink);
        p_text(pt, left_w - 56.0f, ry, 44.0f, 26.0f, num, 12.0f, i == 5 ? 700 : 400, 1, c->soft);
        ry += 26.0f;
    }
    char vis[64];
    snprintf(vis, sizeof(vis), "Bu karede %u görünür", dt->scene_visible_count);
    p_text(pt, 12.0f, ry + 6.0f, left_w - 24.0f, 22.0f, vis, 11.0f, 400, 0, c->soft);

    // Wireframe canvas with uniform aspect-preserving scaling from actual scene bounds
    float wx = left_w + 14.0f;
    float wy = y + 14.0f;
    float ww = mid_w - 28.0f;
    float wh = h - 48.0f;
    p_rrect(pt, wx, wy, ww, wh, 6.0f, c->pane);
    p_stroke_rrect(pt, wx, wy, ww, wh, 6.0f, 1.0f, c->line);

    float max_x = 0.0f, max_y = 0.0f;
    for (uint32_t i = 0; i < dt->scene_count; i++) {
        float ex = dt->scene_prims[i].x + dt->scene_prims[i].w;
        float ey = dt->scene_prims[i].y + dt->scene_prims[i].h;
        if (ex > max_x) max_x = ex;
        if (ey > max_y) max_y = ey;
    }
    if (max_x < 1.0f) max_x = 360.0f;
    if (max_y < 1.0f) max_y = 480.0f;
    float s = fminf((ww - 24.0f) / max_x, (wh - 28.0f) / max_y);
    if (s <= 0.0f) s = 1.0f;
    float ox = wx + (ww - max_x * s) * 0.5f;
    float oy = wy + (wh - max_y * s) * 0.5f + 4.0f;

    float sel_rx = 0.0f, sel_ry = 0.0f;
    uint32_t sel_idx_val = 0;
    int has_sel_prim = 0;

    p_clip(pt, wx, wy, ww, wh);
    for (uint32_t i = 0; i < dt->scene_count && i < 140; i++) {
        const HokkaDtScenePrim *sp = &dt->scene_prims[i];
        float rx = ox + sp->x * s;
        float ry2 = oy + sp->y * s;
        float rw = clampf(sp->w * s, 2.0f, ww);
        float rh = clampf(sp->h * s, 2.0f, wh);
        int on = ((int)i == dt->selected_scene_idx);
        uint32_t col = on ? c->taze : (sp->culled ? c->soft : (sp->kind == 3 ? c->good : c->line));
        if (on) {
            p_rrect(pt, rx, ry2, rw, rh, 2.0f, c->row_on);
            sel_rx = rx; sel_ry = ry2; sel_idx_val = sp->index; has_sel_prim = 1;
        }
        p_stroke_rrect(pt, rx, ry2, rw, rh, 2.0f, on ? 1.8f : 1.0f, col);
        add_hit(ui, rx, ry2, rw, rh, HIT_SCENE_PRIM, (int)i, NULL);
    }
    if (has_sel_prim) {
        char pill[16];
        snprintf(pill, sizeof(pill), "@p%u", sel_idx_val);
        float pw = p_measure(pt, pill, 10.0f, 600, 1) + 10.0f;
        float py = (sel_ry - 18.0f >= wy + 2.0f) ? (sel_ry - 18.0f) : (sel_ry + 2.0f);
        float px = clampf(sel_rx, wx + 2.0f, wx + ww - pw - 2.0f);
        p_rrect(pt, px, py, pw, 16.0f, 3.0f, c->taze);
        p_text(pt, px + 5.0f, py, pw - 10.0f, 16.0f, pill, 10.0f, 600, 1, c->on_taze);
    }
    p_unclip(pt);
    p_text(pt, wx, wy + wh + 6.0f, ww, 22.0f, "görünür ilkel  ·  yeşil: görüntü  ·  gri: atlandı",
           11.0f, 400, 0, c->soft);

    // Right inspector
    float dx = left_w + mid_w + 14.0f;
    float dy = y + 12.0f;
    float dw = det_w - 28.0f;
    if (dt->selected_scene_idx >= 0 && (uint32_t)dt->selected_scene_idx < dt->scene_count) {
        const HokkaDtScenePrim *sp = &dt->scene_prims[dt->selected_scene_idx];
        char pref[16], bnd[64], clr[32];
        snprintf(pref, sizeof(pref), "@p%u", sp->index);
        p_text(pt, dx, dy, dw - 50.0f, 22.0f,
               sp->kind == 2 ? "metin dizisi" : sp->kind == 3 ? "görüntü" : "dikdörtgen",
               14.5f, 700, 0, c->ink);
        p_text(pt, dx + dw - 48.0f, dy, 48.0f, 22.0f, pref, 11.5f, 500, 1, c->soft);
        dy += 28.0f;
        snprintf(bnd, sizeof(bnd), "%.0f, %.0f · %.0f × %.0f", sp->x, sp->y, sp->w, sp->h);
        snprintf(clr, sizeof(clr), "#%06X", sp->color_argb & 0xFFFFFFu);
        float skw = 56.0f;
        p_text(pt, dx, dy, skw, 20.0f, "sınır", 12.0f, 400, 0, c->soft);
        p_text(pt, dx + skw + 4.0f, dy, dw - skw - 4.0f, 20.0f, bnd, 11.5f, 400, 1, c->ink);
        dy += 22.0f;
        if (sp->font_family[0]) {
            p_text(pt, dx, dy, skw, 20.0f, "font", 12.0f, 400, 0, c->soft);
            p_text(pt, dx + skw + 4.0f, dy, dw - skw - 4.0f, 20.0f, sp->font_family, 11.5f, 400, 0, c->ink);
            dy += 22.0f;
        }
        p_text(pt, dx, dy, skw, 20.0f, "renk", 12.0f, 400, 0, c->soft);
        p_text(pt, dx + skw + 4.0f, dy, dw - skw - 4.0f, 20.0f, clr, 11.5f, 400, 1, c->ink);
        dy += 22.0f;
        p_text(pt, dx, dy, skw, 20.0f, "durum", 12.0f, 400, 0, c->soft);
        p_text(pt, dx + skw + 4.0f, dy, dw - skw - 4.0f, 20.0f,
               sp->culled ? "atlandı (görünüm dışı)" : "görünür", 11.5f, 400, 0,
               sp->culled ? c->soft : c->good);
    }
}

// Renders the Denetim panel (actionable !s issues + TLS/connection summary; no vanity score).
static void render_denetim_panel(HokkaDevToolsUI *ui, const HokkaDevTools *dt,
                                 const HokkaDevToolsPainter *pt, const HokkaDevToolsPalette *c,
                                 float y, float w, float h) {
    float det_w = clampf(w * 0.30f, 250.0f, 300.0f);
    float list_w = w - det_w;
    p_line(pt, list_w, y, list_w, y + h, 1.0f, c->line);

    p_clip(pt, 0, y, list_w, h);
    float ry = y + 4.0f - ui->scroll_left;
    uint32_t err = 0, warn = 0, mem = 0, acc = 0;
    for (uint32_t i = 0; i < dt->issue_count; i++) {
        const HokkaDtIssue *iss = &dt->issues[i];
        if (iss->kind == HOKKA_DT_ISSUE_ERROR) err++;
        else if (iss->kind == HOKKA_DT_ISSUE_WARN) warn++;
        else if (iss->kind == HOKKA_DT_ISSUE_MEMORY) mem++;
        else acc++;

        if (dt->issue_filter == 1 && iss->kind != HOKKA_DT_ISSUE_ERROR) continue;
        if (dt->issue_filter == 2 && iss->kind != HOKKA_DT_ISSUE_MEMORY) continue;
        if (dt->issue_filter == 3 && iss->kind != HOKKA_DT_ISSUE_ACCESS) continue;

        if (ry + 54.0f >= y && ry <= y + h) {
            uint32_t lcol = (iss->kind == HOKKA_DT_ISSUE_ERROR) ? c->bad
                          : (iss->kind == HOKKA_DT_ISSUE_WARN) ? c->warn : c->soft;
            const char *lv = (iss->kind == HOKKA_DT_ISSUE_ERROR) ? "hata"
                           : (iss->kind == HOKKA_DT_ISSUE_WARN) ? "uyarı"
                           : (iss->kind == HOKKA_DT_ISSUE_MEMORY) ? "bellek" : "erişim";
            if ((int)i == dt->selected_issue_idx) p_rect(pt, 0, ry, list_w, 54.0f, c->row_on);
            p_text(pt, 14.0f, ry + 8.0f, 52.0f, 18.0f, lv, 11.0f, 600, 0, lcol);
            p_text(pt, 70.0f, ry + 8.0f, list_w - 170.0f, 18.0f, iss->title, 12.5f, 600, 0, c->ink);
            p_text(pt, 70.0f, ry + 28.0f, list_w - 170.0f, 18.0f, iss->detail, 11.5f, 400, 0, c->soft);
            char go[32];
            snprintf(go, sizeof(go), "%s →", hokka_devtools_panel_name(iss->target_panel));
            p_text(pt, list_w - 84.0f, ry + 16.0f, 70.0f, 20.0f, go, 12.0f, 600, 0, c->taze);
            add_hit(ui, list_w - 88.0f, ry + 8.0f, 78.0f, 36.0f, HIT_ISSUE_JUMP, (int)i, NULL);
            add_hit(ui, 0, ry, list_w - 88.0f, 54.0f, HIT_ISSUE_ROW, (int)i, NULL);
            p_line(pt, 0, ry + 53.5f, list_w, ry + 53.5f, 1.0f, c->line);
        }
        ry += 54.0f;
    }
    p_unclip(pt);

    // Summary & TLS sidebar (no vanity score!)
    float dx = list_w + 16.0f;
    float dy = y + 12.0f;
    float dw = det_w - 32.0f;
    p_text(pt, dx, dy, dw, 16.0f, "ÖZET", 10.5f, 700, 0, c->soft);
    dy += 22.0f;
    char s0[16], s1[16], s2[32], s3[32];
    snprintf(s0, sizeof(s0), "%u", err);
    snprintf(s1, sizeof(s1), "%u", warn);
    snprintf(s2, sizeof(s2), "%u", mem);
    snprintf(s3, sizeof(s3), "%u", acc);
    draw_kv_row(pt, c, dx, &dy, dw, "hata", s0, 1, err ? c->bad : c->ink);
    draw_kv_row(pt, c, dx, &dy, dw, "uyarı", s1, 1, c->ink);
    draw_kv_row(pt, c, dx, &dy, dw, "bellek önerisi", s2, 1, c->ink);
    draw_kv_row(pt, c, dx, &dy, dw, "erişim önerisi", s3, 1, c->ink);

    dy += 12.0f;
    p_text(pt, dx, dy, dw, 16.0f, "BAĞLANTI", 10.5f, 700, 0, c->soft);
    dy += 22.0f;
    draw_kv_row(pt, c, dx, &dy, dw, "protokol", dt->tls_protocol, 0, c->ink);
    draw_kv_row(pt, c, dx, &dy, dw, "sertifika", dt->tls_cert_valid ? "geçerli" : "yok", 0,
                dt->tls_cert_valid ? c->good : c->warn);
    draw_kv_row(pt, c, dx, &dy, dw, "karışık içerik", dt->mixed_content ? "var" : "yok", 0, c->ink);
}

// Renders the Depo panel (storage categories and cookie/localStorage/sessionStorage table).
static void render_depo_panel(HokkaDevToolsUI *ui, const HokkaDevTools *dt,
                              const HokkaDevToolsPainter *pt, const HokkaDevToolsPalette *c,
                              float y, float w, float h) {
    float side_w = (w < 680.0f) ? 144.0f : 200.0f;
    p_line(pt, side_w, y, side_w, y + h, 1.0f, c->line);
    const char *cats[4] = { "Çerezler", "Yerel depo", "Oturum deposu", "Bağlantı" };
    for (int i = 0; i < 4; i++) {
        float cy = y + 6.0f + (float)i * 28.0f;
        int on = (dt->depo_category == i);
        if (on) {
            p_rect(pt, 0, cy, side_w, 28.0f, c->row_on);
            p_rect(pt, 0, cy, 2.5f, 28.0f, c->taze);
        }
        p_text(pt, 12.0f, cy, side_w - 20.0f, 28.0f, cats[i], 12.0f, 500, 0, c->ink);
        add_hit(ui, 0, cy, side_w, 28.0f, HIT_DEPO_CAT, i, NULL);
    }

    float tx = side_w;
    float tw = w - side_w;
    if (dt->depo_category == 3) {
        p_text(pt, tx + 16.0f, y + 14.0f, tw - 32.0f, 20.0f, "BAĞLANTI VE SERTİFİKA", 11.0f, 700, 0, c->soft);
        p_text(pt, tx + 16.0f, y + 40.0f, tw - 32.0f, 22.0f,
               dt->tls_protocol[0] ? dt->tls_protocol : "yerel dosya", 13.0f, 600, 0,
               dt->tls_cert_valid ? c->good : c->warn);
        p_text(pt, tx + 16.0f, y + 66.0f, tw - 32.0f, 20.0f,
               dt->doc_origin[0] ? dt->doc_origin : dt->doc_url, 12.0f, 400, 1, c->soft);
        return;
    }

    float cw0 = clampf(tw * 0.25f, 92.0f, 150.0f);
    float cw1 = clampf(tw * 0.25f, 92.0f, 150.0f);
    float cw2 = clampf(tw * 0.24f, 84.0f, 140.0f);
    float cw3 = clampf(tw * 0.14f, 50.0f, 70.0f);
    float x0 = tx + 12.0f;
    float x1 = x0 + cw0 + 8.0f;
    float x2 = x1 + cw1 + 8.0f;
    float x3 = x2 + cw2 + 8.0f;
    float x4 = x3 + cw3 + 8.0f;
    float cw4 = (tx + tw - 8.0f) - x4;
    int show_flags = (cw4 >= 44.0f);

    p_text(pt, x0, y, cw0, 28.0f, "ad", 11.0f, 600, 0, c->soft);
    p_text(pt, x1, y, cw1, 28.0f, "değer", 11.0f, 600, 0, c->soft);
    p_text(pt, x2, y, cw2, 28.0f, "alan", 11.0f, 600, 0, c->soft);
    p_text(pt, x3, y, cw3, 28.0f, "süre", 11.0f, 600, 0, c->soft);
    if (show_flags) p_text(pt, x4, y, cw4, 28.0f, "bayraklar", 11.0f, 600, 0, c->soft);
    p_line(pt, tx, y + 27.5f, w, y + 27.5f, 1.0f, c->line);

    float ry = y + 30.0f - ui->scroll_left;
    int shown = 0;
    for (uint32_t i = 0; i < dt->storage_count; i++) {
        const HokkaDtStorageItem *it = &dt->storage[i];
        if (dt->depo_category < 3 && it->kind != (uint8_t)dt->depo_category) continue;
        p_text(pt, x0, ry, cw0, 26.0f, it->key, 11.5f, 500, 1, c->ink);
        p_text(pt, x1, ry, cw1, 26.0f, it->value, 11.5f, 400, 1, c->soft);
        p_text(pt, x2, ry, cw2, 26.0f, it->domain, 11.5f, 400, 0, c->ink);
        p_text(pt, x3, ry, cw3, 26.0f, it->expires, 11.5f, 400, 0, c->ink);
        if (show_flags) p_text(pt, x4, ry, cw4, 26.0f, it->flags, 11.5f, 400, 0, c->soft);
        ry += 26.0f;
        shown++;
    }
    if (shown == 0) {
        p_text(pt, x0, y + 40.0f, tw - 24.0f, 22.0f,
               "Bu kategoride kayıt yok. Soldan başka bir depo seçebilirsin.", 12.0f, 400, 0, c->soft);
    }
}

// Renders the Metin plain-text view using hokka_devtools_format_panel_text().
static void render_text_view(const HokkaDevToolsUI *ui, const HokkaDevTools *dt,
                             const HokkaDevToolsPainter *pt, const HokkaDevToolsPalette *c,
                             float y, float w, float h) {
    char buf[8192];
    size_t n = hokka_devtools_format_panel_text(dt, ui->panel, buf, sizeof(buf));
    p_clip(pt, 0, y, w, h);
    float ly = y + 12.0f - ui->scroll_left;
    const char *p = buf;
    const char *end = buf + n;
    while (p < end && ly < y + h) {
        const char *nl = (const char *)memchr(p, '\n', (size_t)(end - p));
        const char *lend = nl ? nl : end;
        if (ly + 19.0f >= y) {
            char line[256];
            size_t lsz = (size_t)(lend - p);
            if (lsz >= sizeof(line)) lsz = sizeof(line) - 1;
            memcpy(line, p, lsz);
            line[lsz] = '\0';
            p_text(pt, 18.0f, ly, w - 36.0f, 19.0f, line, 12.0f, 400, 1, c->ink);
        }
        p = nl ? (nl + 1) : end;
        ly += 19.0f;
    }
    p_unclip(pt);
}

// ----------------------------------------------------------------------------
// Console dock (170px) & Floating Ortam popover
// ----------------------------------------------------------------------------

// Renders the optional bottom 170px Console dock drawer.
static void render_dock(HokkaDevToolsUI *ui, const HokkaDevTools *dt,
                        const HokkaDevToolsPainter *pt, const HokkaDevToolsPalette *c,
                        float y, float w, float h) {
    p_rect(pt, 0, y, w, h, c->pane);
    p_line(pt, 0, y, w, y, 1.0f, c->line);
    p_rect(pt, 0, y + 1.0f, w, 29.0f, c->side);
    p_line(pt, 0, y + 30.0f, w, y + 30.0f, 1.0f, c->line);

    const char *tabs[3] = { "Konsol", "Sorunlar", "Ağ" };
    float tx = 12.0f;
    for (int i = 0; i < 3; i++) {
        float tw = p_measure(pt, tabs[i], 11.5f, 600, 0) + 12.0f;
        int on = (ui->dock_tab == i);
        if (on) p_rect(pt, tx, y + 28.0f, tw, 2.0f, c->taze);
        p_text(pt, tx + 6.0f, y, tw - 12.0f, 30.0f, tabs[i], 11.5f, 600, 0, on ? c->ink : c->soft);
        add_hit(ui, tx, y, tw, 30.0f, HIT_DOCK_TAB, i, NULL);
        tx += tw + 8.0f;
    }

    float ry = y + 34.0f;
    for (uint32_t i = 0; i < dt->log_count && ry < y + h - 32.0f; i++) {
        const HokkaDtLogEntry *le = &dt->logs[i];
        p_text(pt, 14.0f, ry, 50.0f, 22.0f,
               le->level == HOKKA_DT_LOG_ERROR ? "hata" : le->level == HOKKA_DT_LOG_WARN ? "uyarı" : "bilgi",
               11.0f, 600, 0, le->level == HOKKA_DT_LOG_ERROR ? c->bad : c->soft);
        p_text(pt, 68.0f, ry, w - 180.0f, 22.0f, le->message, 11.5f, 400, 1, c->ink);
        ry += 22.0f;
    }

    p_text(pt, 14.0f, y + h - 26.0f, 18.0f, 22.0f, "›", 13.0f, 700, 1, c->taze);
    p_text(pt, 36.0f, y + h - 26.0f, w - 50.0f, 22.0f,
           ui->repl_input[0] ? ui->repl_input : "Konsol komutu…", 11.5f, 400, 1,
           ui->repl_input[0] ? c->ink : c->soft);
    add_hit(ui, 10.0f, y + h - 28.0f, w - 20.0f, 24.0f, HIT_REPL_INPUT, 0, NULL);
}

// Renders the floating Ortam environment-emulation popover.
static void render_ortam_popover(HokkaDevToolsUI *ui, const HokkaDevTools *dt,
                                 const HokkaDevToolsPainter *pt, const HokkaDevToolsPalette *c,
                                 float top_y, float w) {
    float pw = 400.0f;
    float ph = 278.0f;
    float px = w - pw - 12.0f;
    if (px < 8.0f) px = 8.0f;
    float py = top_y + 6.0f;

    p_rrect(pt, px, py, pw, ph, 12.0f, c->side);
    p_rrect(pt, px, py, pw, ph, 12.0f, c->glass);
    p_stroke_rrect(pt, px, py, pw, ph, 12.0f, 1.0f, c->line);
    p_text(pt, px + 14.0f, py + 12.0f, 180.0f, 20.0f, "Ortam · tüm paneller", 12.5f, 700, 0, c->ink);
    p_text(pt, px + pw - 28.0f, py + 12.0f, 18.0f, 20.0f, "✕", 12.0f, 600, 0, c->soft);
    add_hit(ui, px + pw - 32.0f, py + 8.0f, 24.0f, 24.0f, HIT_ORTAM_CLOSE, 0, NULL);

    float ry = py + 42.0f;
    const HokkaDevToolsOrtam *o = &dt->ortam;

    // Cihaz
    p_text(pt, px + 14.0f, ry, 96.0f, 24.0f, "cihaz", 12.0f, 400, 0, c->soft);
    const char *devs[3] = { "Masaüstü", "Mobil", "Tablet" };
    float cx = px + 114.0f;
    for (int i = 0; i < 3; i++) {
        float dw = p_measure(pt, devs[i], 11.5f, 500, 0) + 14.0f;
        if ((int)o->device == i) p_rrect(pt, cx, ry, dw, 22.0f, 5.0f, c->row_on);
        p_text(pt, cx + 7.0f, ry, dw - 14.0f, 22.0f, devs[i], 11.5f, 500, 0,
               (int)o->device == i ? c->taze : c->ink);
        add_hit(ui, cx, ry, dw, 22.0f, HIT_ORTAM_DEVICE, i, NULL);
        cx += dw + 4.0f;
    }
    ry += 28.0f;

    // Ağ
    p_text(pt, px + 14.0f, ry, 96.0f, 24.0f, "ağ", 12.0f, 400, 0, c->soft);
    const char *nets[4] = { "Kısıtsız", "Hızlı 4G", "Yavaş 3G", "Çevrimdışı" };
    cx = px + 114.0f;
    for (int i = 0; i < 4; i++) {
        float nw = p_measure(pt, nets[i], 11.0f, 500, 0) + 12.0f;
        if ((int)o->net_profile == i) p_rrect(pt, cx, ry, nw, 22.0f, 5.0f, c->row_on);
        p_text(pt, cx + 6.0f, ry, nw - 12.0f, 22.0f, nets[i], 11.0f, 500, 0,
               (int)o->net_profile == i ? c->taze : c->ink);
        add_hit(ui, cx, ry, nw, 22.0f, HIT_ORTAM_NET, i, NULL);
        cx += nw + 3.0f;
    }
    ry += 28.0f;

    // İşlemci
    p_text(pt, px + 14.0f, ry, 96.0f, 24.0f, "işlemci", 12.0f, 400, 0, c->soft);
    const char *cpus[3] = { "1×", "4× yavaş", "6× yavaş" };
    int cpu_vals[3] = { 1, 4, 6 };
    cx = px + 114.0f;
    for (int i = 0; i < 3; i++) {
        float cw = p_measure(pt, cpus[i], 11.5f, 500, 0) + 14.0f;
        if ((int)o->cpu_slowdown == cpu_vals[i]) p_rrect(pt, cx, ry, cw, 22.0f, 5.0f, c->row_on);
        p_text(pt, cx + 7.0f, ry, cw - 14.0f, 22.0f, cpus[i], 11.5f, 500, 0,
               (int)o->cpu_slowdown == cpu_vals[i] ? c->taze : c->ink);
        add_hit(ui, cx, ry, cw, 22.0f, HIT_ORTAM_CPU, cpu_vals[i], NULL);
        cx += cw + 4.0f;
    }
    ry += 28.0f;

    // Renk şeması
    p_text(pt, px + 14.0f, ry, 96.0f, 24.0f, "renk şeması", 12.0f, 400, 0, c->soft);
    const char *sch[3] = { "Açık", "Koyu", "Sistem" };
    cx = px + 114.0f;
    for (int i = 0; i < 3; i++) {
        float sw = p_measure(pt, sch[i], 11.5f, 500, 0) + 14.0f;
        if ((int)o->color_scheme == i) p_rrect(pt, cx, ry, sw, 22.0f, 5.0f, c->row_on);
        p_text(pt, cx + 7.0f, ry, sw - 14.0f, 22.0f, sch[i], 11.5f, 500, 0,
               (int)o->color_scheme == i ? c->taze : c->ink);
        add_hit(ui, cx, ry, sw, 22.0f, HIT_ORTAM_SCHEME, i, NULL);
        cx += sw + 4.0f;
    }
    ry += 28.0f;

    // Hareket
    p_text(pt, px + 14.0f, ry, 96.0f, 24.0f, "hareket", 12.0f, 400, 0, c->soft);
    const char *mot[2] = { "Normal", "Azaltılmış" };
    cx = px + 114.0f;
    for (int i = 0; i < 2; i++) {
        float mw = p_measure(pt, mot[i], 11.5f, 500, 0) + 14.0f;
        if (o->reduced_motion == i) p_rrect(pt, cx, ry, mw, 22.0f, 5.0f, c->row_on);
        p_text(pt, cx + 7.0f, ry, mw - 14.0f, 22.0f, mot[i], 11.5f, 500, 0,
               o->reduced_motion == i ? c->taze : c->ink);
        add_hit(ui, cx, ry, mw, 22.0f, HIT_ORTAM_MOTION, i, NULL);
        cx += mw + 4.0f;
    }
    ry += 28.0f;

    char ltz[128], mb[64];
    snprintf(ltz, sizeof(ltz), "%s · %s", o->locale, o->timezone);
    snprintf(mb, sizeof(mb), "%u MB", o->memory_budget_mb);
    draw_kv_row(pt, c, px + 14.0f, &ry, pw - 28.0f, "dil · saat", ltz, 0, c->ink);
    draw_kv_row(pt, c, px + 14.0f, &ry, pw - 28.0f, "bellek bütçesi", mb, 0, c->ink);
}

// ----------------------------------------------------------------------------
// Main render entry point
// ----------------------------------------------------------------------------

// Renders the complete DevTools interface into [0, width] x [0, height].
void hokka_devtools_ui_render(HokkaDevToolsUI *ui, const HokkaDevTools *dt,
                              const HokkaDevToolsPainter *painter,
                              float width, float height, int dark) {
    if (!ui || !dt || !painter || width <= 0.0f || height <= 0.0f) return;
    ui->hit_count = 0;
    ui->dark = dark;
    ui->last_w = width;
    ui->last_h = height;

    HokkaDevToolsPalette c = hokka_devtools_palette(dark);
    p_rect(painter, 0, 0, width, height, c.pane);

    float top_h = render_top_bar(ui, dt, painter, &c, width);
    float status_y = height - 28.0f;
    float dock_h = ui->dock_open ? 170.0f : 0.0f;
    float body_top = render_toolbar_and_next(ui, dt, painter, &c, top_h, width);
    float body_h = status_y - dock_h - body_top;

    if (body_h > 20.0f) {
        if (ui->text_mode) {
            render_text_view(ui, dt, painter, &c, body_top, width, body_h);
        } else {
            switch (ui->panel) {
            case HOKKA_DT_PANEL_SAYFA:   render_sayfa_panel(ui, dt, painter, &c, body_top, width, body_h); break;
            case HOKKA_DT_PANEL_KONSOL:  render_konsol_panel(ui, dt, painter, &c, body_top, width, body_h); break;
            case HOKKA_DT_PANEL_AG:      render_ag_panel(ui, dt, painter, &c, body_top, width, body_h); break;
            case HOKKA_DT_PANEL_KOD:     render_kod_panel(ui, dt, painter, &c, body_top, width, body_h); break;
            case HOKKA_DT_PANEL_ZAMAN:   render_zaman_panel(ui, dt, painter, &c, body_top, width, body_h); break;
            case HOKKA_DT_PANEL_BELLEK:  render_bellek_panel(ui, dt, painter, &c, body_top, width, body_h); break;
            case HOKKA_DT_PANEL_SAHNE:   render_sahne_panel(ui, dt, painter, &c, body_top, width, body_h); break;
            case HOKKA_DT_PANEL_DENETIM: render_denetim_panel(ui, dt, painter, &c, body_top, width, body_h); break;
            case HOKKA_DT_PANEL_DEPO:    render_depo_panel(ui, dt, painter, &c, body_top, width, body_h); break;
            default: break;
            }
        }
    }

    if (ui->dock_open) {
        render_dock(ui, dt, painter, &c, status_y - dock_h, width, dock_h);
    }
    if (ui->ortam_open) {
        render_ortam_popover(ui, dt, painter, &c, top_h, width);
    }
    render_status_bar(ui, dt, painter, &c, width, status_y);
}

// ----------------------------------------------------------------------------
// Input handling (click, hover, wheel, key, char)
// ----------------------------------------------------------------------------

// Maps an Ortam network profile preset to latency and offline settings.
static void apply_ortam_net_profile(HokkaDevToolsOrtam *o, HokkaDevToolsNetProfile prof) {
    o->net_profile = prof;
    if (prof == HOKKA_DT_NET_UNLIMITED) { o->added_latency_ms = 0; o->offline = 0; }
    else if (prof == HOKKA_DT_NET_FAST_4G) { o->added_latency_ms = 120; o->offline = 0; }
    else if (prof == HOKKA_DT_NET_SLOW_3G) { o->added_latency_ms = 450; o->offline = 0; }
    else { o->added_latency_ms = 0; o->offline = 1; }
}

// Dispatches a left mouse click at (x, y) against recorded hit rectangles.
HokkaDevToolsAction hokka_devtools_ui_on_click(HokkaDevToolsUI *ui, HokkaDevTools *dt,
                                               float x, float y) {
    HokkaDevToolsAction act = { HOKKA_DT_ACT_NONE, 0, {0} };
    if (!ui || !dt) return act;

    ui->query_focused = 0;
    ui->repl_focused = 0;

    for (int i = (int)ui->hit_count - 1; i >= 0; i--) {
        const HokkaDtUiHitBox *hb = &ui->hits[i];
        if (x < hb->x || x >= hb->x + hb->w || y < hb->y || y >= hb->y + hb->h) continue;

        switch (hb->kind) {
        case HIT_PANEL_TAB:
            ui->panel = (HokkaDevToolsPanel)hb->arg;
            ui->scroll_left = 0.0f;
            ui->scroll_right = 0.0f;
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
        case HIT_DOM_ROW:
            dt->selected_dom_idx = hb->arg;
            act.kind = HOKKA_DT_ACT_REDRAW;
            return act;
        case HIT_NET_ROW:
            dt->selected_net_idx = hb->arg;
            act.kind = HOKKA_DT_ACT_REDRAW;
            return act;
        case HIT_SOURCE_ROW:
            dt->selected_source_idx = hb->arg;
            dt->selected_source_line = 1;
            act.kind = HOKKA_DT_ACT_REDRAW;
            return act;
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
            dt->depo_category = hb->arg;
            act.kind = HOKKA_DT_ACT_REDRAW;
            return act;
        case HIT_REF_LINK:
            ui->panel = hokka_devtools_select_ref(dt, hb->ref);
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
    float split_x = ui->last_w * 0.64f;
    if (x >= split_x && ui->last_w > 400.0f && !ui->text_mode) {
        ui->scroll_right = clampf(ui->scroll_right - delta_y, 0.0f, 4000.0f);
    } else {
        ui->scroll_left = clampf(ui->scroll_left - delta_y, 0.0f, 8000.0f);
    }
    return 1;
}

// Handles navigation, shortcut, and editing keys; returns host action.
HokkaDevToolsAction hokka_devtools_ui_on_key(HokkaDevToolsUI *ui, HokkaDevTools *dt,
                                             int key_code, int mods) {
    HokkaDevToolsAction act = { HOKKA_DT_ACT_NONE, 0, {0} };
    if (!ui || !dt) return act;

    int accel = (mods & (HOKKA_DT_MOD_CTRL | HOKKA_DT_MOD_META)) != 0;
    if (accel && (key_code == 'K' || key_code == 'k')) {
        ui->query_focused = 1;
        ui->repl_focused = 0;
        act.kind = HOKKA_DT_ACT_REDRAW;
        return act;
    }
    if (accel && key_code >= '1' && key_code <= '9') {
        ui->panel = (HokkaDevToolsPanel)(key_code - '1');
        act.kind = HOKKA_DT_ACT_REDRAW;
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
    if (!dst) return act;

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
    size_t cur = strlen(dst);
    if (cur + n < cap) {
        memcpy(dst + cur, utf8, n);
        dst[cur + n] = '\0';
        act.kind = HOKKA_DT_ACT_REDRAW;
    }
    return act;
}
