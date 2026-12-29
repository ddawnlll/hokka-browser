// ============================================================================
// src/browser/ui/ui_shell.c — the whole browser window as one Hokka UI document
// ============================================================================
//
// WHY / WHAT / WHERE / INVARIANTS: see host/ui_shell.h.
//
// GEOMETRY
//   The numbers below come from the removed native Windows chrome, named in
//   the comment beside each, so the window kept its look. windows/hokka_ui.cpp
//   still lays out the page and DevTools rects and hit-tests the frame with
//   the same sizes, and hokka_ui_shell_place() lays them out for Linux and
//   macOS: change all three together.
//
// MONOGRAPH   [M:HOKKA_UI] [M:I9] [M:Y8]
// ============================================================================
#include "browser/ui/ui_shell.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "browser/ui/ui_document.h"
#include "hokka_core.h"
#include "base/localization/localization.h"
#include "base/localization/tables.h"

#define DOC_CHROME 1u

// Native chrome metrics in DIPs (windows/hokka_ui.cpp k* constants).
#define TITLEBAR_H    48.0f
#define SIDEBAR_W     272.0f
#define TAB_ROW_H     36.0f
#define CARD_RADIUS   8.0f
#define INFO_BAR_H    56.0f
#define INFO_MARGIN   12.0f
#define CMD_BAR_MAX_W 580.0f
#define CMD_BAR_H     40.0f
#define CMD_BAR_BOTTOM 20.0f
#define MEM_FLYOUT_W  380.0f
#define MENU_W        340.0f
#define MENU_ROW_H    28.0f
#define SETTINGS_W    280.0f

// Growable HTML text.
typedef struct {
    char  *data;
    size_t len, cap;
    int    failed;      // an allocation failed: the document is not shown
} Html;

static Html     g_html;            // the last generated document
static float    g_width;           // layout width of the loaded document (DIPs)
static uint64_t g_loaded_hash;     // FNV-1a of the loaded document, 0 = none
static uint32_t g_over_first;      // first floating-layer Scene IR item

// Appends `n` bytes, growing the buffer; marks the text failed when out of memory.
static void put_bytes(Html *h, const char *s, size_t n) {
    if (h->failed) return;
    if (h->len + n + 1 > h->cap) {
        size_t cap = h->cap ? h->cap : 16384;
        while (h->len + n + 1 > cap) cap *= 2;
        char *grown = (char *)realloc(h->data, cap);
        if (!grown) { h->failed = 1; return; }
        h->data = grown;
        h->cap = cap;
    }
    memcpy(h->data + h->len, s, n);
    h->len += n;
    h->data[h->len] = 0;
}

// Appends formatted text (markup and numbers only, never view strings).
static void put(Html *h, const char *fmt, ...) {
    char tmp[1024];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(tmp, sizeof(tmp), fmt, ap);
    va_end(ap);
    if (n < 0) { h->failed = 1; return; }
    put_bytes(h, tmp, (size_t)n < sizeof(tmp) ? (size_t)n : sizeof(tmp) - 1);
}

// Appends `s` HTML-escaped: view strings may come from web pages.
static void put_text(Html *h, const char *s) {
    for (; s && *s; s++) {
        switch (*s) {
        case '&':  put_bytes(h, "&amp;", 5); break;
        case '<':  put_bytes(h, "&lt;", 4); break;
        case '>':  put_bytes(h, "&gt;", 4); break;
        case '"':  put_bytes(h, "&quot;", 6); break;
        default:   put_bytes(h, s, 1); break;
        }
    }
}

// The core's text measure (a platform leaf: DirectWrite, CoreText, HarfBuzz).
float hokka_measure_text_px(const uint8_t *utf8, int64_t len, float font_size, uint32_t font_weight,
                            uint8_t is_mono, uint8_t is_italic, const uint8_t *font_family, int64_t ff_len);

// Width of `n` bytes of UTF-8 in the chrome font at `size` px and `weight`.
static float text_width(const char *s, size_t n, float size, uint32_t weight) {
    static const char family[] = "Segoe UI Variable Text";
    return hokka_measure_text_px((const uint8_t *)s, (int64_t)n, size, weight, 0, 0,
                                 (const uint8_t *)family, (int64_t)(sizeof(family) - 1));
}

// Appends `s` escaped, cut at a character boundary and ended with "…" when it
// is wider than `max_w`: the native chrome's DirectWrite ellipsis trimming,
// done here because the engine has no text-overflow (#148).
static void put_fitted(Html *h, const char *s, float max_w, float size, uint32_t weight) {
    size_t n = s ? strlen(s) : 0;
    if (n == 0 || text_width(s, n, size, weight) <= max_w) {
        put_text(h, s);
        return;
    }
    static const char ellipsis[] = "\xE2\x80\xA6";
    float tail = text_width(ellipsis, 3, size, weight);
    // Halve the search range: the cut is the longest prefix that still fits.
    size_t lo = 0, hi = n;
    while (lo < hi) {
        size_t mid = (lo + hi + 1) / 2;
        while (mid > lo && ((unsigned char)s[mid] & 0xC0) == 0x80) mid--;
        if (mid == lo) break;
        if (text_width(s, mid, size, weight) + tail <= max_w) lo = mid;
        else hi = mid - 1;
    }
    while (lo > 0 && ((unsigned char)s[lo] & 0xC0) == 0x80) lo--;
    while (lo > 0 && s[lo - 1] == ' ') lo--;
    char buf[1024];
    if (lo >= sizeof(buf) - 4) lo = sizeof(buf) - 4;
    memcpy(buf, s, lo);
    memcpy(buf + lo, ellipsis, 4);
    put_text(h, buf);
}

// Appends an ARGB color as CSS rgba().
static void put_color(Html *h, uint32_t argb) {
    put(h, "rgba(%u,%u,%u,%.3f)", (argb >> 16) & 0xFFu, (argb >> 8) & 0xFFu, argb & 0xFFu,
        (double)((argb >> 24) & 0xFFu) / 255.0);
}

// `top` composited over `under`, opaque: the color a near-opaque native
// flyout shows over the page card, without letting the page's pixels through.
static uint32_t blend_opaque(uint32_t top, uint32_t under) {
    uint32_t a = (top >> 24) & 0xFFu, out = 0xFF000000u;
    for (int shift = 0; shift <= 16; shift += 8) {
        uint32_t t = (top >> shift) & 0xFFu, u = (under >> shift) & 0xFFu;
        out |= ((t * a + u * (255u - a) + 127u) / 255u) << shift;
    }
    return out;
}

// Appends "left:..;top:..;width:..;height:.." for an absolute box.
static void put_box(Html *h, float x, float y, float w, float hh) {
    put(h, "left:%.2fpx;top:%.2fpx;width:%.2fpx;height:%.2fpx;", x, y, w, hh);
}

// Formats bytes like windows/hokka_theme.h hokka_win_format_mb.
static void format_mb(uint64_t bytes, char *buf, size_t cap) {
    hokka_browser_ui_format_mb(bytes, buf, cap);
}

// Localized text by ID (borrowed from the catalog tables, #238).
static const char *loc(int message_id) {
    return hokka_l10n_text(message_id);
}

// Formats catalog message `message_id` with {text} arguments {names} into
// `out`; the result is trusted catalog text, so it is appended unescaped
// (arguments are numbers/sizes formatted by the shell itself).
static void format_loc(char *buf, size_t cap, int message_id,
                       const char *names[], const char *values[], int count) {
    HokkaL10nArg args[4];
    if (count > 4) count = 4;
    for (int i = 0; i < count; i++) {
        args[i].name = names[i];
        args[i].text_value = values[i];
        args[i].int_value = 0;
    }
    hokka_l10n_format(message_id, args, count, buf, cap);
}

// Glyph of `icon` in the system icon font (Segoe Fluent Icons / MDL2).
static const char *icon_glyph(int icon) {
    switch (icon) {
    case HOKKA_SHELL_ICON_TAB:    return "\xEE\x9F\x83";   // U+E7C3 Page
    case HOKKA_SHELL_ICON_LINK:   return "\xEE\x9C\x9B";   // U+E71B Link
    case HOKKA_SHELL_ICON_SEARCH: return "\xEE\x9C\xA1";   // U+E721 Search
    case HOKKA_SHELL_ICON_MOON:   return "\xEE\x9C\x88";   // U+E708 QuietHours
    case HOKKA_SHELL_ICON_AGENT:  return "\xEE\x9D\xBB";   // U+E77B Contact
    case HOKKA_SHELL_ICON_CODE:   return "\xEE\xA5\x83";   // U+E943 Code
    case HOKKA_SHELL_ICON_OPEN:   return "\xEE\xA2\xA7";   // U+E8A7 OpenInNewWindow
    case HOKKA_SHELL_ICON_COPY:   return "\xEE\xA3\x88";   // U+E8C8 Copy
    case HOKKA_SHELL_ICON_TREE:   return "\xEE\xA3\xBD";   // U+E8FD BulletedList
    case HOKKA_SHELL_ICON_SHARE:  return "\xEE\x9C\xAD";   // U+E72D Share
    default:                      return "";
    }
}

// Appends the 3-pass soft shadow of draw_drop_shadow() under `x, y, w, h`.
static void put_shadow(Html *h, const HokkaShellView *v, float x, float y, float w, float hh, float radius) {
    float base_a = v->dark ? 0.34f : 0.14f;
    for (int pass = 3; pass >= 1; --pass) {
        float expand = (float)pass * 2.0f;
        float dy = (float)pass * 2.0f;
        uint32_t a = (uint32_t)(base_a * (0.25f / (float)pass) * 255.0f + 0.5f);
        put(h, "<div class=\"abs\" style=\"");
        put_box(h, x - expand, y + dy - expand * 0.5f, w + expand * 2.0f, hh + expand * 1.5f);
        put(h, "border-radius:%.2fpx;background:", radius + expand);
        put_color(h, a << 24);
        put(h, "\"></div>");
    }
}

// Appends an acrylic flyout panel box (shadow, fill, hairline) and opens it.
static void open_panel(Html *h, const HokkaShellView *v, const char *id, float x, float y, float w, float hh,
                       float radius) {
    put_shadow(h, v, x, y, w, hh, radius);
    put(h, "<div id=\"%s\" class=\"abs panel\" role=\"dialog\" style=\"", id);
    put_box(h, x, y, w - 2.0f, hh - 2.0f);
    put(h, "border-radius:%.2fpx\">", radius);
}

// CSS of the DevTools markup (host/devtools_html.c): boxes and flex-centred text.
static void put_devtools_style(Html *h) {
    put(h, ".dt{position:absolute}.dtt{position:absolute;display:flex;align-items:center;"
           "overflow:hidden;white-space:nowrap}.dtm{font-family:\"Cascadia Mono\",Consolas,monospace}");
}

// The CSS shared by every part of the window.
static void put_style(Html *h, const HokkaShellView *v) {
    const HokkaShellTheme *c = &v->colors;
    put(h, "<style>html,body{margin:0;padding:0;overflow:hidden}");
    put(h, "body{position:relative;width:%.2fpx;height:%.2fpx;background:", v->width, v->height);
    put_color(h, c->mica);
    put(h, ";color:");
    put_color(h, c->ink);
    put(h, ";font:14px \"Segoe UI Variable Text\",\"Segoe UI\",system-ui,sans-serif}");
    put(h, ".abs{position:absolute}");
    put(h, ".t12{font-size:12px}.t14{font-size:14px}.semi{font-weight:600}");
    put(h, ".soft{color:");
    put_color(h, c->soft);
    put(h, "}.mono{font-family:Consolas,monospace;font-size:12px}");
    put(h, ".ic{font-family:\"Segoe Fluent Icons\",\"Segoe MDL2 Assets\";font-size:16px;width:16px;text-align:center;position:relative;top:2px}");
    put(h, ".row{display:flex;align-items:center;border-radius:4px;white-space:nowrap;overflow:hidden}");
    put(h, ".row:hover{background:");
    put_color(h, c->row_hover);
    put(h, "}.on,.on:hover{background:");
    put_color(h, c->row_on);
    put(h, "}.grow{flex:1;overflow:hidden;white-space:nowrap}");
    put(h, ".bar{position:absolute;width:3px;height:16px;border-radius:1.5px;background:");
    put_color(h, c->taze);
    put(h, "}.panel{background:");
    put_color(h, blend_opaque(c->acrylic, v->page_bg ? v->page_bg : c->page));
    put(h, ";border:1px solid ");
    put_color(h, c->line);
    put(h, "}.cap{text-align:center;font-family:\"Segoe Fluent Icons\",\"Segoe MDL2 Assets\";font-size:10px}");
    put(h, ".cap:hover{background:");
    put_color(h, c->row_hover);
    put(h, "}.capx:hover{background:");
    put_color(h, c->close_hover);
    put(h, ";color:#ffffff}");
    put_devtools_style(h);
    put(h, ".btn{background:");
    put_color(h, c->btn);
    put(h, ";border:1px solid ");
    put_color(h, c->line);
    put(h, ";border-radius:4px}.btn:hover{background:");
    put_color(h, c->row_on);
    put(h, "}</style>");
}

// Titlebar: Hokka mark, title, memory chip, caption buttons (draw_titlebar).
static void put_titlebar(Html *h, const HokkaShellView *v) {
    const HokkaShellTheme *c = &v->colors;
    // 1. Mark (favicon.svg paths at 16 DIP) and the title.
    float inset = v->title_inset_x > 0.0f ? v->title_inset_x : 0.0f;
    put(h, "<div class=\"abs\" style=\"left:%.2fpx;top:16px;width:16px;height:16px\">"
           "<svg width=\"16\" height=\"16\" viewBox=\"0 0 64 64\"><path fill=\"", 16.0f + inset);
    put_color(h, c->ink);
    put(h, "\" d=\"M47.59 13.42A24.25 24.25 0 1 1 27.79 8.12A4.25 4.25 0 0 1 29.27 16.49"
           "A15.75 15.75 0 1 0 42.12 19.93A4.25 4.25 0 0 1 47.59 13.42Z\"/><path fill=\"");
    put_color(h, c->taze);
    put(h, "\" d=\"M40.03 20.53C42.77 27.95 36.46 36.96 29.21 38.59L26.76 36.87C25.82 29.5 32.12 20.49 "
           "40.03 20.53ZM26.96 37.02L29.01 38.45L23.97 43.47Z\"/></svg></div>");
    put(h, "<div class=\"abs t12\" style=\"left:%.2fpx;top:0;height:48px;display:flex;align-items:center\">"
           "<span>%s</span></div>", 44.0f + inset, loc(HOKKA_L10N_ID_APP_TITLE));

    // 2. Memory chip: localized label · 44x4 bar · "X MB", 8 DIP to the buttons.
    uint64_t budget = v->budget_bytes ? v->budget_bytes : (1024ull * 1024ull * 1024ull);
    float ratio = (float)((double)v->used_bytes / (double)budget);
    if (ratio < 0.0f) ratio = 0.0f;
    if (ratio > 1.0f) ratio = 1.0f;
    float fill_w = ratio * 44.0f;
    if (fill_w < 2.0f) fill_w = 2.0f;
    char mb[32];
    format_mb(v->used_bytes, mb, sizeof(mb));
    // Without caption buttons (Linux, macOS) the chip sits 8 DIP from the edge.
    float buttons_left = v->caption_w > 0.0f ? v->caption_x : v->width;
    float chip_right = v->width - (buttons_left - 8.0f);
    char chip_label[96];
    {
        const char *chip_names[] = { "value" };
        const char *chip_values[] = { mb };
        format_loc(chip_label, sizeof(chip_label), HOKKA_L10N_ID_CHROME_MEMORY_CHIP_LABEL, chip_names, chip_values, 1);
    }
    put(h, "<div class=\"abs btn%s\" role=\"button\" aria-label=\"%s\" data-hokka-command=\"memory\" "
           "style=\"right:%.2fpx;top:9px;height:28px;display:flex;align-items:center;padding:0 10px 0 12px\">",
        v->overlay == HOKKA_SHELL_OVERLAY_MEMORY ? " on" : "", chip_label, chip_right);
    put(h, "<span class=\"t12\">%s</span><div style=\"width:44px;height:4px;margin:0 8px;border-radius:2px;background:", loc(HOKKA_L10N_ID_CHROME_MEMORY));
    put_color(h, c->track);
    put(h, "\"><div style=\"width:%.2fpx;height:4px;border-radius:2px;background:", fill_w);
    put_color(h, c->taze);
    put(h, "\"></div></div><span class=\"mono soft\">%s</span></div>", mb);

    // 3. Caption buttons where the system ones are; the page window hides those.
    if (v->caption_w <= 0.0f) return;
    float bw = v->caption_w / 3.0f;
    const char *glyph[3] = { "\xEE\xA4\xA1", v->maximized ? "\xEE\xA4\xA3" : "\xEE\xA4\xA2", "\xEE\xA2\xBB" };
    const char *cmd[3] = { "minimize", "maximize", "close" };
    const char *label[3] = { loc(HOKKA_L10N_ID_CHROME_MINIMIZE), v->maximized ? loc(HOKKA_L10N_ID_CHROME_RESTORE_DOWN) : loc(HOKKA_L10N_ID_CHROME_MAXIMIZE), loc(HOKKA_L10N_ID_CHROME_CLOSE) };
    for (int i = 0; i < 3; i++) {
        put(h, "<div class=\"abs cap%s\" role=\"button\" aria-label=\"%s\" data-hokka-command=\"%s\" style=\"",
            i == 2 ? " capx" : "", label[i], cmd[i]);
        put_box(h, v->caption_x + bw * (float)i, 0.0f, bw, v->caption_h);
        put(h, "display:flex;align-items:center;justify-content:center\"><span>%s</span></div>", glyph[i]);
    }
}

// Sidebar order: active awake tab, other awake tabs, then asleep / on disk
// (build_sidebar_order). Returns the count; `asleep_from` gets the first asleep slot.
static int sidebar_order(const HokkaShellView *v, int *order, int *asleep_from) {
    int count = v->tab_count < 0 ? 0 : (v->tab_count > HOKKA_SHELL_MAX_TABS ? HOKKA_SHELL_MAX_TABS : v->tab_count);
    int n = 0;
    if (v->active_tab >= 0 && v->active_tab < count && v->tabs[v->active_tab].state == HOKKA_SHELL_TAB_AWAKE)
        order[n++] = v->active_tab;
    for (int i = 0; i < count; i++)
        if (i != v->active_tab && v->tabs[i].state == HOKKA_SHELL_TAB_AWAKE) order[n++] = i;
    *asleep_from = n;
    for (int i = 0; i < count; i++)
        if (v->tabs[i].state != HOKKA_SHELL_TAB_AWAKE) order[n++] = i;
    return n;
}

// Sidebar: group headers, tab rows, "New tab", "Settings" (layout_sidebar, draw_sidebar).
static void put_sidebar(Html *h, const HokkaShellView *v) {
    if (!v->sidebar_visible) return;
    const HokkaShellTheme *c = &v->colors;
    float new_top = v->height - 8.0f - TAB_ROW_H * 2.0f - 2.0f;
    float set_top = v->height - 8.0f - TAB_ROW_H;

    // 1. Tab list, clipped above the pinned buttons; children sit in list coordinates.
    put(h, "<div class=\"abs\" role=\"list\" aria-label=\"%s\" style=\"", loc(HOKKA_L10N_ID_CHROME_TABS));
    put_box(h, 0.0f, TITLEBAR_H, SIDEBAR_W, new_top - 4.0f - TITLEBAR_H);
    put(h, "overflow:hidden\">");
    put(h, "<div class=\"abs t14 semi\" style=\"left:20px;top:14px;height:20px;display:flex;align-items:center\"><span>%s</span></div>", loc(HOKKA_L10N_ID_CHROME_TABS_AWAKE));
    int order[HOKKA_SHELL_MAX_TABS];
    int asleep_from = 0;
    int n = sidebar_order(v, order, &asleep_from);
    float y = 4.0f + 34.0f;
    for (int k = 0; k < n; k++) {
        if (k == asleep_from) {
            y += 18.0f + 20.0f + 6.0f;
            put(h, "<div class=\"abs t14 semi\" style=\"left:20px;top:%.2fpx;height:20px;display:flex;align-items:center\"><span>%s</span></div>",
                y - 26.0f, loc(HOKKA_L10N_ID_CHROME_TABS_ASLEEP));
        }
        int idx = order[k];
        const HokkaShellTab *t = &v->tabs[idx];
        int active = idx == v->active_tab;
        const char *label = t->title[0] ? t->title : (t->host[0] ? t->host : loc(HOKKA_L10N_ID_CHROME_NEW_TAB));
        char mb[32];
        if (t->state == HOKKA_SHELL_TAB_ONDISK) snprintf(mb, sizeof(mb), "%s", loc(HOKKA_L10N_ID_CHROME_DISK_LABEL));
        else snprintf(mb, sizeof(mb), "%u MB", (unsigned)t->mb);
        put(h, "<div class=\"abs row%s\" role=\"listitem\" data-hokka-command=\"tab:%d\" aria-label=\"",
            active ? " on" : "", idx);
        put_text(h, label);
        put(h, ", %s\" style=\"", mb);
        put_box(h, 8.0f, y, SIDEBAR_W - 16.0f - 28.0f, TAB_ROW_H);
        put(h, "padding:0 12px 0 16px\">");
        if (active) put(h, "<div class=\"bar\" style=\"left:0;top:10px\"></div>");
        put(h, "<span class=\"grow t14\" style=\"color:");
        put_color(h, active || t->state == HOKKA_SHELL_TAB_AWAKE ? c->ink : c->soft);
        put(h, "%s\">", t->state == HOKKA_SHELL_TAB_ONDISK ? ";font-style:italic" : "");
        // Row content is 256 - 28 padding; the size label and its 8 DIP gap come off.
        put_fitted(h, label, SIDEBAR_W - 16.0f - 28.0f - 8.0f - text_width(mb, strlen(mb), 12.0f, 400), 14.0f, 400);
        put(h, "</span><span class=\"t12 soft\" style=\"margin-left:8px\">%s</span></div>", mb);
        y += TAB_ROW_H + 2.0f;
    }
    put(h, "</div>");

    // 2. Pinned buttons.
    put(h, "<div class=\"abs row\" role=\"button\" aria-label=\"%s\" data-hokka-command=\"new-tab\" style=\"", loc(HOKKA_L10N_ID_CHROME_NEW_TAB));
    put_box(h, 8.0f, new_top, SIDEBAR_W - 16.0f - 16.0f, TAB_ROW_H);
    put(h, "padding-left:16px\"><span class=\"ic\">\xEE\x9C\x90</span><span class=\"t14\" style=\"margin-left:12px\">%s</span></div>", loc(HOKKA_L10N_ID_CHROME_NEW_TAB));
    put(h, "<div class=\"abs row%s\" role=\"button\" aria-label=\"%s\" data-hokka-command=\"settings\" style=\"",
        v->overlay == HOKKA_SHELL_OVERLAY_SETTINGS ? " on" : "", loc(HOKKA_L10N_ID_CHROME_SETTINGS));
    put_box(h, 8.0f, set_top, SIDEBAR_W - 16.0f - 16.0f, TAB_ROW_H);
    put(h, "padding-left:16px\"><span class=\"ic\">\xEE\x9C\x93</span><span class=\"t14\" style=\"margin-left:12px\">%s</span></div>", loc(HOKKA_L10N_ID_CHROME_SETTINGS));
}

// Page card: page-colored sheet with a hairline and an 8 DIP top-left corner
// (render_chrome step 2, draw_page_card_border). Its right and bottom edges sit
// past the window, so only the top-left corner shows rounded.
static void put_card(Html *h, const HokkaShellView *v) {
    float page_x = v->sidebar_visible ? SIDEBAR_W : 0.0f;
    uint32_t bg = (v->page_bg >> 24) ? v->page_bg : v->colors.page;
    put(h, "<div class=\"abs\" style=\"");
    put_box(h, page_x, TITLEBAR_H, v->width - page_x + 2.0f * CARD_RADIUS, v->height - TITLEBAR_H + 2.0f * CARD_RADIUS);
    put(h, "border-radius:%.2fpx;background:", CARD_RADIUS);
    put_color(h, bg);
    put(h, ";border:1px solid ");
    put_color(h, v->colors.line);
    put(h, "\"></div>");
}

// Memory-pressure InfoBar at the top of the card (layout_infobar, draw_pressure_infobar).
static void put_infobar(Html *h, const HokkaShellView *v) {
    if (v->overlay != HOKKA_SHELL_OVERLAY_PRESSURE) return;
    const HokkaShellTheme *c = &v->colors;
    float page_x = v->sidebar_visible ? SIDEBAR_W : 0.0f;
    float right = v->page_x + v->page_w;
    float x = page_x + INFO_MARGIN, y = TITLEBAR_H + INFO_MARGIN;
    float w = right - INFO_MARGIN - x;
    if (w < 120.0f) w = 120.0f;
    put(h, "<div class=\"abs\" role=\"alert\" style=\"");
    put_box(h, x, y, w - 2.0f, INFO_BAR_H - 2.0f);
    put(h, "display:flex;align-items:center;border-radius:4px;background:");
    put_color(h, c->warn_bg);
    put(h, ";border:1px solid ");
    put_color(h, c->line);
    put(h, "\"><div style=\"width:15px;height:15px;margin-left:16px;border-radius:7.5px;text-align:center;"
           "display:flex;align-items:center;justify-content:center;font-size:11px;font-weight:700;color:#ffffff;background:");
    put_color(h, c->warn_icon);
    put(h, "\"><span>!</span></div><span class=\"t14 semi\" style=\"margin-left:13px\">%s</span>", loc(HOKKA_L10N_ID_CHROME_INFO_MEMORY_70_PERCENT));
    char summary[192];
    if (v->recovered_tabs > 0 || v->recovered_bytes > 0) {
        char recovered[32];
        format_mb(v->recovered_bytes, recovered, sizeof(recovered));
        HokkaL10nArg recovered_args[2];
        recovered_args[0].name = "count";
        recovered_args[0].text_value = NULL;
        recovered_args[0].int_value = v->recovered_tabs;
        recovered_args[1].name = "recovered";
        recovered_args[1].text_value = recovered;
        recovered_args[1].int_value = 0;
        hokka_l10n_format(HOKKA_L10N_ID_CHROME_INFO_RECOVERED_FORMAT, recovered_args, 2, summary, sizeof(summary));
    } else {
        snprintf(summary, sizeof(summary), "%s", loc(HOKKA_L10N_ID_CHROME_INFO_BACKGROUND_SLEEPING));
    }
    put(h, "<span class=\"grow t14\" style=\"margin-left:12px\">");
    put_text(h, summary);
    put(h, "</span><div class=\"btn t14\" role=\"button\" data-hokka-command=\"memory\" style=\"width:106px;height:30px;"
           "display:flex;align-items:center;justify-content:center\"><span>%s</span></div>", loc(HOKKA_L10N_ID_CHROME_MEMORY_PANEL_ACCESSIBLE));
    put(h, "<div class=\"cap row\" role=\"button\" aria-label=\"%s\" data-hokka-command=\"info-close\" style=\"width:32px;"
           "height:32px;display:flex;align-items:center;margin:0 8px;\"><span>\xEE\xA2\xBB</span></div></div>", loc(HOKKA_L10N_ID_CHROME_CLOSE));
}

// Bottom command bar geometry (layout_command_bar).
static void command_bar_rect(const HokkaShellView *v, float *x, float *y, float *w) {
    float page_x = v->sidebar_visible ? SIDEBAR_W : 0.0f;
    float page_r = v->page_x + v->page_w;
    float page_w = page_r - page_x;
    float max_avail = page_w - 24.0f;
    if (max_avail < 80.0f) max_avail = page_w > 0.0f ? page_w : 80.0f;
    float bar_w = page_w - 40.0f;
    if (bar_w > CMD_BAR_MAX_W) bar_w = CMD_BAR_MAX_W;
    if (bar_w < 240.0f) bar_w = 240.0f;
    if (bar_w > max_avail) bar_w = max_avail;
    float bx = page_x + (page_w - bar_w) * 0.5f;
    if (bx < page_x + 12.0f) bx = page_x + 12.0f;
    if (bx + bar_w > page_r - 12.0f) bx = page_r - 12.0f - bar_w;
    if (bx < page_x) bx = page_x;
    *x = bx;
    *y = v->height - CMD_BAR_BOTTOM - CMD_BAR_H;
    *w = bar_w;
}

// Command flyout above the bar (layout_command_flyout, draw_command_overlay).
static void put_command_flyout(Html *h, const HokkaShellView *v, float bx, float by, float bw) {
    const HokkaShellTheme *c = &v->colors;
    float total = 8.0f;
    for (int i = 0; i < v->row_count; i++) total += v->rows[i].header ? 28.0f : 48.0f;
    float bottom = by - 10.0f;
    float top = bottom - total;
    if (top < TITLEBAR_H + 8.0f) top = TITLEBAR_H + 8.0f;
    open_panel(h, v, "palette", bx, top, bw, bottom - top, 8.0f);
    put(h, "<div role=\"listbox\" aria-label=\"%s\">", loc(HOKKA_L10N_ID_CHROME_SUGGESTIONS));
    float y = 3.0f;
    int ordinal = 0;
    for (int i = 0; i < v->row_count && i < HOKKA_SHELL_MAX_ROWS; i++) {
        const HokkaShellRow *r = &v->rows[i];
        if (r->header) {
            put(h, "<div class=\"abs t12 semi soft\" style=\"");
            put_box(h, 15.0f, y + 4.0f, bw - 32.0f, 24.0f);
            put(h, "display:flex;align-items:center;white-space:nowrap;overflow:hidden\"><span>");
            put_text(h, r->title);
            put(h, "</span></div>");
            y += 28.0f;
            continue;
        }
        int selected = ordinal == v->row_selected;
        ordinal++;
        put(h, "<div class=\"abs row%s\" role=\"option\" data-hokka-command=\"cmd-row:%d\" aria-label=\"",
            selected ? " on" : "", i);
        put_text(h, r->title);
        put(h, "\" style=\"");
        put_box(h, 3.0f, y, bw - 8.0f - 28.0f, 48.0f);
        put(h, "padding:0 12px 0 16px\">");
        if (selected) put(h, "<div class=\"bar\" style=\"left:0;top:16px\"></div>");
        put(h, "<span class=\"ic\" style=\"font-size:14px;color:");
        put_color(h, selected ? c->taze : c->soft);
        put(h, "\">%s</span><div class=\"grow\" style=\"margin-left:12px\"><div class=\"t14\" style=\"height:20px;"
               "display:flex;align-items:center;overflow:hidden\"><span>", icon_glyph(r->icon));
        // Row content: width minus padding, icon and its gap, and the shortcut.
        float text_w = bw - 8.0f - 28.0f - 28.0f -
                       (r->kbd[0] ? 12.0f + text_width(r->kbd, strlen(r->kbd), 12.0f, 400) : 0.0f);
        put_fitted(h, r->title, text_w, 14.0f, 400);
        put(h, "</span></div><div class=\"t12 soft\" style=\"height:20px;display:flex;align-items:center;overflow:hidden\"><span>");
        put_fitted(h, r->sub, text_w, 12.0f, 400);
        put(h, "</span></div></div>");
        if (r->kbd[0]) {
            put(h, "<span class=\"t12 soft\" style=\"margin-left:12px\">");
            put_text(h, r->kbd);
            put(h, "</span>");
        }
        put(h, "</div>");
        y += 48.0f;
    }
    put(h, "</div></div>");
}

// The bottom command bar: address when closed, the typed text when open (draw_command_overlay).
static void put_command_bar(Html *h, const HokkaShellView *v) {
    const HokkaShellTheme *c = &v->colors;
    float bx, by, bw;
    command_bar_rect(v, &bx, &by, &bw);
    int open = v->overlay == HOKKA_SHELL_OVERLAY_COMMAND;
    if (open) put_command_flyout(h, v, bx, by, bw);

    put_shadow(h, v, bx, by, bw, CMD_BAR_H, 6.0f);
    put(h, "<div id=\"cmdbar\" class=\"abs panel\" role=\"%s\" aria-label=\"%s\" data-hokka-command=\"command\" style=\"",
        open ? "combobox" : "button", loc(HOKKA_L10N_ID_CHROME_ADDRESS_AND_COMMANDS));
    put_box(h, bx, by, bw - 2.0f, CMD_BAR_H - 2.0f);
    put(h, "border-radius:6px;display:flex;align-items:center\">");
    put(h, "<span class=\"ic soft\" style=\"font-size:14px;width:14px;margin-left:11px\">\xEE\x9C\xAE</span>");
    put(h, "<div class=\"grow\" style=\"margin-left:10px;display:flex;align-items:center\">");
    if (open) {
        if (v->command_text[0]) {
            put(h, "<span class=\"t14\" style=\"white-space:nowrap");
            if (v->command_selected_all) {
                put(h, ";background:");
                put_color(h, c->taze);
                put(h, ";color:");
                put_color(h, c->on_taze);
            }
            put(h, "\">");
            put_text(h, v->command_text);
            put(h, "</span>");
        }
        put(h, "<div style=\"width:1.5px;height:20px;background:");
        put_color(h, c->taze);
        put(h, "\"></div>");
        if (!v->command_text[0]) put(h, "<span class=\"t14 soft\" style=\"margin-left:4px\">%s</span>", loc(HOKKA_L10N_ID_CHROME_ADDRESS_OR_SEARCH_PLACEHOLDER));
    } else if (v->active_tab >= 0 && v->active_tab < v->tab_count) {
        const HokkaShellTab *t = &v->tabs[v->active_tab];
        put(h, "<span class=\"t14 semi\" style=\"white-space:nowrap\">");
        put_text(h, t->host);
        put(h, "</span><span class=\"t14 soft\" style=\"margin-left:6px;white-space:nowrap\">");
        // Bar minus lock, gaps, host and the Ctrl+L key (about 64 DIP).
        float path_w = bw - 2.0f - 35.0f - 6.0f - 70.0f - text_width(t->host, strlen(t->host), 14.0f, 600);
        put_fitted(h, t->path, path_w, 14.0f, 400);
        put(h, "</span>");
    }
    put(h, "</div><div class=\"t12 soft\" style=\"margin:0 11px 0 10px;padding:0 7px;height:20px;display:flex;align-items:center;"
           "border-radius:4px;border:1px solid ");
    put_color(h, c->line);
    put(h, "\"><span>Ctrl+L</span></div>");
    if (open) {
        put(h, "<div class=\"abs\" style=\"left:2px;top:%.2fpx;width:%.2fpx;height:2px;background:", CMD_BAR_H - 4.0f, bw - 8.0f);
        put_color(h, c->taze);
        put(h, "\"></div>");
    }
    put(h, "</div>");
}

// The why-line under a memory row; the same texts as draw_memory_flyout.
static const char *tab_why(const HokkaShellView *v, int i) {
    const HokkaShellTab *t = &v->tabs[i];
    if (i == v->active_tab)                   return loc(HOKKA_L10N_ID_CHROME_IN_FRONT_AWAKE);
    if (t->state == HOKKA_SHELL_TAB_AWAKE)    return t->live ? loc(HOKKA_L10N_ID_CHROME_LIVE_KEPT_AWAKE) : loc(HOKKA_L10N_ID_CHROME_AWAKE);
    if (t->reason[0])                         return t->reason;
    if (t->state == HOKKA_SHELL_TAB_ASLEEP)   return loc(HOKKA_L10N_ID_CHROME_ASLEEP_SWITCHED);
    return loc(HOKKA_L10N_ID_CHROME_ON_DISK_LONG_UNSEEN);
}

// Memory flyout under the chip (layout_memory_flyout, draw_memory_flyout).
static void put_memory_flyout(Html *h, const HokkaShellView *v) {
    const HokkaShellTheme *c = &v->colors;
    float page_x = v->sidebar_visible ? SIDEBAR_W : 0.0f;
    float fw = MEM_FLYOUT_W;
    if (fw > v->width - page_x - 24.0f) fw = v->width - page_x - 24.0f;
    if (fw < 240.0f) fw = 240.0f;
    int count = v->tab_count < HOKKA_SHELL_MAX_TABS ? v->tab_count : HOKKA_SHELL_MAX_TABS;
    int max_rows = (int)((v->height - TITLEBAR_H - 24.0f - 32.0f - 46.0f - 42.0f) / 56.0f);
    if (max_rows < 1) max_rows = 1;
    int vis = count < max_rows ? count : max_rows;
    float fh = 32.0f + 46.0f + (float)vis * 56.0f + 42.0f;
    float x = v->width - 12.0f - fw, y = TITLEBAR_H + 8.0f;
    open_panel(h, v, "memory", x, y, fw, fh, 8.0f);
    put(h, "<div class=\"abs t14 semi\" style=\"left:15px;top:13px;height:20px;display:flex;align-items:center\"><span>%s</span></div>", loc(HOKKA_L10N_ID_CHROME_MEMORY_PANEL_TITLE));
    uint64_t budget = v->budget_bytes ? v->budget_bytes : (1024ull * 1024ull * 1024ull);
    char used[32], bud[32];
    format_mb(v->used_bytes, used, sizeof(used));
    format_mb(budget, bud, sizeof(bud));
    char used_line[128];
    {
        const char *used_names[] = { "used", "budget" };
        const char *used_values[] = { used, bud };
        format_loc(used_line, sizeof(used_line), HOKKA_L10N_ID_CHROME_MEMORY_USED_BUDGET, used_names, used_values, 2);
    }
    put(h, "<div class=\"abs t12 soft\" style=\"left:15px;top:33px;height:18px;display:flex;align-items:center\"><span>%s</span></div>",
        used_line);
    uint32_t max_mb = 160;
    for (int i = 0; i < vis; i++) if (v->tabs[i].mb > max_mb) max_mb = v->tabs[i].mb;
    float inner = fw - 32.0f;
    put(h, "<div role=\"list\">");
    float ry = 61.0f;
    for (int i = 0; i < vis; i++) {
        const HokkaShellTab *t = &v->tabs[i];
        const char *name = t->title[0] ? t->title : t->host;
        char mb[32];
        if (t->state == HOKKA_SHELL_TAB_ONDISK) snprintf(mb, sizeof(mb), "%s", loc(HOKKA_L10N_ID_CHROME_DISK_LABEL));
        else snprintf(mb, sizeof(mb), "%u MB", (unsigned)t->mb);
        put(h, "<div class=\"abs\" role=\"listitem\" aria-label=\"");
        put_text(h, name);
        put(h, ", %s, ", mb);
        put_text(h, tab_why(v, i));
        put(h, "\" style=\"");
        put_box(h, 15.0f, ry, inner, 56.0f);
        put(h, "\"><div style=\"height:1px;background:");
        put_color(h, c->line);
        put(h, "\"></div><div style=\"height:20px;display:flex;align-items:center;margin-top:5px\"><span class=\"grow t14\">");
        put_fitted(h, name, inner - 10.0f - text_width(mb, strlen(mb), 12.0f, 400), 14.0f, 400);
        put(h, "</span><span class=\"t12 soft\" style=\"margin-left:10px\">%s</span></div>", mb);
        float pct = (float)t->mb / (float)max_mb;
        if (pct > 1.0f) pct = 1.0f;
        float fwid = inner * pct;
        if (fwid < 3.0f) fwid = 3.0f;
        put(h, "<div style=\"height:4px;margin-top:2px;border-radius:2px;background:");
        put_color(h, c->track);
        put(h, "\">");
        if (t->state != HOKKA_SHELL_TAB_ONDISK && pct > 0.0f) {
            put(h, "<div style=\"width:%.2fpx;height:4px;border-radius:2px;background:", fwid);
            put_color(h, i == v->active_tab ? c->taze : c->ink);
            put(h, "\"></div>");
        }
        put(h, "</div><div class=\"t12 soft\" style=\"height:16px;display:flex;align-items:center;margin-top:4px;white-space:nowrap;overflow:hidden\"><span>");
        put_text(h, tab_why(v, i));
        put(h, "</span></div></div>");
        ry += 56.0f;
    }
    put(h, "</div><div class=\"abs t14\" role=\"button\" data-hokka-command=\"sleep-background\" style=\"");
    put_box(h, 15.0f, fh - 16.0f - 32.0f - 1.0f, inner, 32.0f);
    put(h, "display:flex;align-items:center;justify-content:center;border-radius:4px;color:");
    put_color(h, c->on_taze);
    put(h, ";background:");
    put_color(h, c->taze);
    put(h, "\"><span>%s</span></div></div>", loc(HOKKA_L10N_ID_CHROME_SLEEP_BACKGROUND_NOW));
}

// Page context menu at the anchor (layout_context_menu, draw_context_menu).
static void put_context_menu(Html *h, const HokkaShellView *v) {
    const HokkaShellTheme *c = &v->colors;
    int n = v->menu_count < HOKKA_SHELL_MAX_MENU ? v->menu_count : HOKKA_SHELL_MAX_MENU;
    float total = 8.0f;
    for (int i = 0; i < n; i++) total += v->menu[i].cmd < 0 ? 9.0f : MENU_ROW_H;
    float page_x = v->sidebar_visible ? SIDEBAR_W : 0.0f;
    float mw = MENU_W;
    if (mw > v->width - page_x - 16.0f) mw = v->width - page_x - 16.0f;
    float x = v->menu_x, y = v->menu_y;
    if (x + mw > v->width - 8.0f) x = v->width - 8.0f - mw;
    if (x < page_x + 8.0f) x = page_x + 8.0f;
    if (y + total > v->height - 8.0f) y = v->height - 8.0f - total;
    if (y < TITLEBAR_H + 8.0f) y = TITLEBAR_H + 8.0f;
    open_panel(h, v, "menu", x, y, mw, total, 8.0f);
    put(h, "<div role=\"menu\">");
    float ry = 3.0f;
    for (int i = 0; i < n; i++) {
        const HokkaShellMenuItem *m = &v->menu[i];
        if (m->cmd < 0) {
            put(h, "<div class=\"abs\" style=\"left:3px;top:%.2fpx;width:%.2fpx;height:1px;background:", ry + 4.0f, mw - 10.0f);
            put_color(h, c->line);
            put(h, "\"></div>");
            ry += 9.0f;
            continue;
        }
        int on = m->enabled && i == v->menu_selected;
        put(h, "<div class=\"abs row%s\" role=\"menuitem\"", on ? " on" : "");
        if (m->enabled) put(h, " data-hokka-command=\"menu:%d\"", m->cmd);
        put(h, " style=\"");
        put_box(h, 3.0f, ry, mw - 10.0f - 24.0f, MENU_ROW_H);
        put(h, "padding:0 12px 0 12px;color:");
        put_color(h, m->enabled ? c->ink : c->soft);
        put(h, "\">");
        if (on) put(h, "<div class=\"bar\" style=\"left:0;top:6px\"></div>");
        put(h, "<span class=\"ic\" style=\"font-size:14px\">%s</span><span class=\"grow t14\" style=\"margin-left:12px\">", icon_glyph(m->icon));
        put_text(h, m->label);
        put(h, "</span>");
        if (m->kbd[0]) {
            put(h, "<span class=\"t12 soft\" style=\"margin-left:12px\">");
            put_text(h, m->kbd);
            put(h, "</span>");
        }
        put(h, "</div>");
        ry += MENU_ROW_H;
    }
    put(h, "</div></div>");
}

// Settings popover above "Settings" (layout_settings_popover, draw_settings_popover).
static void put_settings(Html *h, const HokkaShellView *v) {
    const HokkaShellTheme *c = &v->colors;
    float ph = 252.0f;
    float x = 8.0f, y = v->height - 8.0f - TAB_ROW_H - 4.0f - ph;
    if (y < TITLEBAR_H + 8.0f) y = TITLEBAR_H + 8.0f;
    open_panel(h, v, "settings", x, y, SETTINGS_W, ph, 8.0f);
    put(h, "<div class=\"abs t14 semi\" style=\"left:11px;top:9px;height:20px;display:flex;align-items:center\"><span>%s</span></div>", loc(HOKKA_L10N_ID_CHROME_SETTINGS));
    put(h, "<div class=\"abs t12 soft\" style=\"left:11px;top:33px;height:16px;display:flex;align-items:center\"><span>%s</span></div>", loc(HOKKA_L10N_ID_CHROME_SETTINGS_APPEARANCE));
    const char *labels[3] = { loc(HOKKA_L10N_ID_CHROME_THEME_SYSTEM), loc(HOKKA_L10N_ID_CHROME_THEME_LIGHT), loc(HOKKA_L10N_ID_CHROME_THEME_DARK) };
    float seg_w = (SETTINGS_W - 24.0f - 8.0f) / 3.0f;
    for (int i = 0; i < 3; i++) {
        int on = v->theme_choice == i - 1;
        put(h, "<div class=\"abs t12 semi%s\" role=\"radio\" aria-checked=\"%s\" data-hokka-command=\"theme:%d\" style=\"",
            on ? "" : " btn", on ? "true" : "false", i - 1);
        put_box(h, 11.0f + (float)i * (seg_w + 4.0f), 53.0f, seg_w - 2.0f, 28.0f);
        put(h, "display:flex;align-items:center;justify-content:center");
        if (on) {
            put(h, ";border-radius:4px;border:1px solid ");
            put_color(h, c->line);
            put(h, ";background:");
            put_color(h, c->taze);
            put(h, ";color:");
            put_color(h, c->on_taze);
        }
        put(h, "\"><span>%s</span></div>", labels[i]);
    }
    put(h, "<div class=\"abs\" style=\"left:11px;top:90px;width:%.2fpx;height:1px;background:", SETTINGS_W - 24.0f);
    put_color(h, c->line);
    put(h, "\"></div>");
    struct { float top; const char *cmd, *label; } rows[3] = {
        { 97.0f, "show-ir", loc(HOKKA_L10N_ID_CHROME_SHOW_SEMANTIC_IR) },
        { 135.0f, "js-toggle", loc(HOKKA_L10N_ID_CHROME_JAVASCRIPT) },
        { 171.0f, "devtools", loc(HOKKA_L10N_ID_CHROME_DEVELOPER_TOOLS) },
    };
    for (int i = 0; i < 3; i++) {
        put(h, "<div class=\"abs row\" role=\"button\" data-hokka-command=\"%s\" style=\"", rows[i].cmd);
        put_box(h, 11.0f, rows[i].top, SETTINGS_W - 24.0f - 16.0f, 32.0f);
        put(h, "padding:0 8px\"><span class=\"grow t14\">%s</span>", rows[i].label);
        if (i == 1) {
            put(h, "<span class=\"t12 semi\" style=\"color:");
            put_color(h, v->js_enabled ? c->taze : c->soft);
            put(h, "\">%s</span>", v->js_enabled ? loc(HOKKA_L10N_ID_CHROME_ON) : loc(HOKKA_L10N_ID_CHROME_OFF));
        } else if (i == 2) {
            put(h, "<span class=\"t12 soft\">F12</span>");
        }
        put(h, "</div>");
    }
    // Language row (#238): cycles en -> tr -> de -> en. The shell handles
    // "language" by switching the core locale and persisting it; this
    // document rebuilds with the new strings on the next show().
    put(h, "<div class=\"abs t12 soft\" style=\"left:11px;top:209px;height:16px;display:flex;align-items:center\"><span>%s</span></div>", loc(HOKKA_L10N_ID_CHROME_LANGUAGE));
    {
        int current_locale = hokka_l10n_current_locale();
        const char *language_name = current_locale == HOKKA_L10N_TR_TR ? loc(HOKKA_L10N_ID_CHROME_LANGUAGE_NAME_TR)
                                : current_locale == HOKKA_L10N_DE_DE ? loc(HOKKA_L10N_ID_CHROME_LANGUAGE_NAME_DE)
                                : loc(HOKKA_L10N_ID_CHROME_LANGUAGE_NAME_EN);
        put(h, "<div class=\"abs row\" role=\"button\" data-hokka-command=\"language\" style=\"");
        put_box(h, 11.0f, 225.0f, SETTINGS_W - 24.0f - 16.0f, 24.0f);
        put(h, "padding:0 8px\"><span class=\"grow t14\">%s</span></div>", language_name);
    }
    put(h, "</div>");
    put(h, "</div>");
}

// Docked DevTools pane and its hairline, from the shell's markup (#201).
static void put_devtools(Html *h, const HokkaShellView *v) {
    if (!v->devtools_html || v->devtools_len == 0) return;
    if (v->devtools_divider_x >= 0.0f) {
        put(h, "<div class=\"abs\" style=\"");
        put_box(h, v->devtools_divider_x, v->devtools_y, 1.0f, v->devtools_h);
        put(h, "background:");
        put_color(h, v->colors.line);
        put(h, "\"></div>");
    }
    put(h, "<div id=\"devtools\" class=\"abs\" role=\"region\" aria-label=\"%s\" style=\"overflow:hidden;", loc(HOKKA_L10N_ID_CHROME_DEVELOPER_TOOLS));
    put_box(h, v->devtools_x, v->devtools_y, v->devtools_w, v->devtools_h);
    put(h, "\">");
    put_bytes(h, v->devtools_html, v->devtools_len);   // escaped by devtools_html.c
    put(h, "</div>");
}

// Builds the whole document for `v` into `h`.
static void build_document(Html *h, const HokkaShellView *v) {
    h->len = 0;
    h->failed = 0;
    put(h, "<!DOCTYPE html><html lang=\"%s\"><head><meta charset=\"utf-8\"><title>%s</title>", hokka_l10n_tag_for_locale(hokka_l10n_current_locale()), loc(HOKKA_L10N_ID_APP_TITLE));
    put_style(h, v);
    put(h, "</head><body>");
    // 1. Below the page: card, titlebar, sidebar, InfoBar.
    put_card(h, v);
    put_titlebar(h, v);
    put_sidebar(h, v);
    put_infobar(h, v);
    // 2. Above the page: everything inside #over paints after the page (#148).
    put(h, "<div id=\"over\">");
    put_devtools(h, v);
    put_command_bar(h, v);
    if (v->overlay == HOKKA_SHELL_OVERLAY_MEMORY)   put_memory_flyout(h, v);
    if (v->overlay == HOKKA_SHELL_OVERLAY_CONTEXT)  put_context_menu(h, v);
    if (v->overlay == HOKKA_SHELL_OVERLAY_SETTINGS) put_settings(h, v);
    put(h, "</div></body></html>");
}

// FNV-1a over `n` bytes.
static uint64_t fnv1a(const char *p, size_t n) {
    uint64_t hash = 1469598103934665603ull;
    for (size_t i = 0; i < n; i++) { hash ^= (uint8_t)p[i]; hash *= 1099511628211ull; }
    return hash ? hash : 1;
}

// Wraps a C string as a Goose slice.
static sl_u8 c_slice(const char *s) {
    return (sl_u8){ (uint8_t *)s, (int64_t)strlen(s) };
}

// Finds the first Scene IR item of #over's subtree; the chrome is selected.
// Every node under #over is collected by slot, then the items are scanned.
static uint32_t find_over_first(void) {
    uint32_t count = hokka_scene_count();
    uint64_t over = hokka_dom_get_by_id(c_slice("over"));
    if (over == 0) return count;
    enum { MAX_SLOTS = 4096 };
    static uint32_t slots[MAX_SLOTS];
    int n = 0;
    // 1. Preorder walk of the subtree with first-child / next-sibling / parent.
    uint64_t cur = over;
    while (cur != 0 && n < MAX_SLOTS) {
        slots[n++] = (uint32_t)(cur & 0xFFFFFFFFu);
        uint64_t next = hokka_dom_node_info(cur, 2);           // first child
        while (next == 0 && cur != over) {
            next = hokka_dom_node_info(cur, 5);                // next sibling
            if (next == 0) cur = hokka_dom_node_info(cur, 1);  // up to the parent
        }
        cur = next;
    }
    // 2. The first item painted by any of those nodes.
    for (uint32_t i = 0; i < count; i++) {
        SceneItem_g it = hokka_scene_item(i);
        for (int k = 0; k < n; k++) if (slots[k] == it.dom_slot_g) return i;
    }
    return count;
}

// Loads g_html into the chrome engine at `width` unless it is the loaded
// document already. Returns 1 when it (re)loaded.
static int load_if_changed(float width) {
    if (g_html.failed || g_html.len == 0) return 0;
    uint64_t hash = fnv1a(g_html.data, g_html.len);
    if (hash == g_loaded_hash) return 0;
    g_loaded_hash = hash;
    g_width = width;
    hokka_browser_ui_doc_load((const uint8_t *)g_html.data, g_html.len, width);
    uint32_t prev = hokka_doc_select(DOC_CHROME);
    g_over_first = find_over_first();
    hokka_doc_select(prev);
    return 1;
}

int hokka_ui_shell_show(const HokkaShellView *view) {
    if (!view || view->width <= 0.0f || view->height <= 0.0f) return 0;
    build_document(&g_html, view);
    return load_if_changed(view->width);
}

int hokka_ui_shell_show_pane(const char *markup, size_t len, float w, float h, uint32_t bg_argb) {
    if (!markup || len == 0 || w <= 0.0f || h <= 0.0f) return 0;
    Html *document = &g_html;
    document->len = 0;
    document->failed = 0;
    put(document, "<!DOCTYPE html><html lang=\"%s\"><head><meta charset=\"utf-8\"><title>%s</title><style>"
                  "html,body{margin:0;padding:0;overflow:hidden}body{position:relative;width:%.2fpx;height:%.2fpx;"
                  "background:", hokka_l10n_tag_for_locale(hokka_l10n_current_locale()), loc(HOKKA_L10N_ID_APP_TITLE), w, h);
    put_color(document, bg_argb);
    put(document, ";font:14px \"Segoe UI Variable Text\",\"Segoe UI\",system-ui,sans-serif}");
    put_devtools_style(document);
    put(document, "</style></head><body><div id=\"devtools\" role=\"region\" aria-label=\"%s\">", loc(HOKKA_L10N_ID_CHROME_DEVELOPER_TOOLS));
    put_bytes(document, markup, len);   // escaped by devtools_html.c
    put(document, "</div></body></html>");
    return load_if_changed(w);
}

// One palette colour as 0xAARRGGBB from 0xRRGGBB and an opacity in [0, 1].
static uint32_t palette_argb(uint32_t rgb, float opacity) {
    uint32_t alpha = (uint32_t)(opacity * 255.0f + 0.5f);
    return (alpha << 24) | (rgb & 0xFFFFFFu);
}

void hokka_ui_shell_theme(int dark, HokkaShellTheme *colors) {
    if (!colors) return;
    if (dark) {
        *colors = (HokkaShellTheme){
            palette_argb(0x202124, 1.0f), palette_argb(0x1F1F1F, 1.0f), palette_argb(0xFFFFFF, 1.0f),
            palette_argb(0xC5C5C5, 1.0f), palette_argb(0xFFFFFF, 0.08f), palette_argb(0x7C92F7, 1.0f),
            palette_argb(0x15181C, 1.0f), palette_argb(0x2C2C2C, 0.98f), palette_argb(0xFFFFFF, 0.06f),
            palette_argb(0xFFFFFF, 0.04f), palette_argb(0xFFFFFF, 0.12f), palette_argb(0x433519, 1.0f),
            palette_argb(0xFCE100, 1.0f), palette_argb(0xFFFFFF, 0.06f), palette_argb(0xC42B1C, 1.0f),
        };
    } else {
        *colors = (HokkaShellTheme){
            palette_argb(0xEEF1F5, 1.0f), palette_argb(0xFFFFFF, 1.0f), palette_argb(0x1A1A1A, 1.0f),
            palette_argb(0x5C5C5C, 1.0f), palette_argb(0x000000, 0.08f), palette_argb(0x20368F, 1.0f),
            palette_argb(0xFFFFFF, 1.0f), palette_argb(0xF9F9F9, 0.98f), palette_argb(0x000000, 0.055f),
            palette_argb(0x000000, 0.035f), palette_argb(0x000000, 0.10f), palette_argb(0xFFF4CE, 1.0f),
            palette_argb(0x9D5D00, 1.0f), palette_argb(0xFFFFFF, 0.80f), palette_argb(0xC42B1C, 1.0f),
        };
    }
}

void hokka_ui_shell_place(HokkaShellView *view, int devtools, float side_width) {
    if (!view) return;
    // 1. The frame: sidebar on the left, titlebar (and InfoBar) on top.
    float left = view->sidebar_visible ? SIDEBAR_W : 0.0f;
    float top = TITLEBAR_H + (view->overlay == HOKKA_SHELL_OVERLAY_PRESSURE ? INFO_MARGIN + INFO_BAR_H : 0.0f);
    // 2. The DevTools pane's left edge (devtools_dip_left).
    float devtools_left = view->width;
    if (devtools == HOKKA_SHELL_DEVTOOLS_MAX) devtools_left = left;
    else if (devtools == HOKKA_SHELL_DEVTOOLS_SIDE && view->width - left > 240.0f) devtools_left = view->width - side_width;
    // 3. The page card interior, 1 DIP inside its border; a side pane shrinks it.
    float page_right = devtools == HOKKA_SHELL_DEVTOOLS_SIDE ? devtools_left : view->width;
    view->page_x = left + 1.0f;
    view->page_y = top + 1.0f;
    view->page_w = page_right - view->page_x > 1.0f ? page_right - view->page_x : 1.0f;
    view->page_h = view->height - view->page_y > 1.0f ? view->height - view->page_y : 1.0f;
    // 4. The pane itself, and the hairline left of a side pane.
    view->devtools_divider_x = -1.0f;
    view->devtools_x = view->devtools_y = view->devtools_w = view->devtools_h = 0.0f;
    if (devtools_left < view->width) {
        view->devtools_x = devtools_left + 1.0f;
        view->devtools_y = top + 1.0f;
        view->devtools_w = view->width - view->devtools_x;
        view->devtools_h = view->height - view->devtools_y;
        if (devtools == HOKKA_SHELL_DEVTOOLS_SIDE) view->devtools_divider_x = devtools_left;
    }
}

void hokka_ui_shell_reset(void) {
    g_loaded_hash = 0;
}

uint32_t hokka_ui_shell_over_first(void) {
    return g_over_first;
}

int hokka_ui_shell_hover(float x, float y) {
    if (g_loaded_hash == 0) return 0;
    uint32_t prev = hokka_doc_select(DOC_CHROME);
    if (x < 0.0f) hokka_pointer_leave();
    else (void)hokka_pointer_move(x, y);
    int changed = hokka_pointer_needs_layout() != 0;
    if (changed) {
        // :hover can add or drop a background item, which shifts the layer split.
        hokka_recompute_and_layout(g_width);
        g_over_first = find_over_first();
    }
    hokka_doc_select(prev);
    return changed;
}

int hokka_ui_shell_over_hit(float x, float y) {
    uint32_t prev = hokka_doc_select(DOC_CHROME);
    uint32_t count = hokka_scene_count();
    int hit = 0;
    for (uint32_t i = g_over_first; i < count && !hit; i++) {
        SceneItem_g it = hokka_scene_item(i);
        if (it.w_g > 0.0f && it.h_g > 0.0f && x >= it.x_g && x < it.x_g + it.w_g && y >= it.y_g && y < it.y_g + it.h_g)
            hit = 1;
    }
    hokka_doc_select(prev);
    return hit;
}

HokkaBrowserUiCmd hokka_ui_shell_command_at(float x, float y, int32_t *arg) {
    if (arg) *arg = -1;
    uint32_t prev = hokka_doc_select(DOC_CHROME);
    int64_t len = 0;
    const uint8_t *value = hokka_hit_test_attr(x, y, c_slice("data-hokka-command"), &len);
    HokkaBrowserUiCmd cmd = hokka_browser_ui_cmd_from_name(value, len);
    if (arg && cmd != HOKKA_BROWSER_UI_CMD_NONE) *arg = hokka_browser_ui_cmd_arg(value, len);
    hokka_doc_select(prev);
    return cmd;
}

const char *hokka_ui_shell_html(size_t *len) {
    if (len) *len = g_html.len;
    return g_html.data ? g_html.data : "";
}
