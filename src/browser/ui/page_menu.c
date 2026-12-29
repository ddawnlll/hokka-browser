// ============================================================================
// src/browser/ui/page_menu.c — Page right-click menu and "save as", shared by every shell
// ============================================================================
//
// WHY
//   See page_menu.h.
//
// WHAT
//   Entry list, plain drawing over the DevTools painter (for X11), file name
//   from a URL, and URL → file.
//
// WHERE
//   shells ──calls──▶ this file ──calls──▶ hokka_net_fetch (host/net_broker.h)
//
// INVARIANTS
//   - Leaf C only [M:Y8]; no globals.
//
// MONOGRAPH   [M:Y8] [M:M2]
// ============================================================================

#include "browser/ui/page_menu.h"
#include "services/networking/broker.h"
#include "base/localization/localization.h"
#include "base/localization/tables.h"

#include <stdio.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#endif

#define PM_ROW_H 28.0f
#define PM_SEP_H 9.0f
#define PM_PAD   4.0f

// Appends one entry while there is room.
static void add_item(HokkaPageMenuItem *out, int cap, int *n, int cmd,
                     const char *label, const char *shortcut, int enabled) {
    if (*n >= cap) return;
    HokkaPageMenuItem it = { cmd, label, shortcut, enabled };
    out[(*n)++] = it;
}

// Appends a divider after a group.
static void add_separator(HokkaPageMenuItem *out, int cap, int *n) {
    add_item(out, cap, n, HOKKA_PM_SEPARATOR, "", "", 0);
}

int hokka_page_menu_build(const HokkaPageContext *ctx, HokkaPageMenuItem *out, int cap) {
    if (!ctx || !out) return 0;
    int n = 0;
    if (ctx->has_link) {
        add_item(out, cap, &n, HOKKA_PM_LINK_NEW_TAB, hokka_l10n_text(HOKKA_L10N_ID_MENU_OPEN_LINK_NEW_TAB), "Ctrl+Enter", 1);
        add_item(out, cap, &n, HOKKA_PM_LINK_SLEEPING_TAB, hokka_l10n_text(HOKKA_L10N_ID_MENU_OPEN_LINK_SLEEPING_TAB), "", 1);
        add_item(out, cap, &n, HOKKA_PM_LINK_SAVE, hokka_l10n_text(HOKKA_L10N_ID_MENU_SAVE_LINK_AS), "", 1);
        add_item(out, cap, &n, HOKKA_PM_LINK_COPY, hokka_l10n_text(HOKKA_L10N_ID_MENU_COPY_LINK_ADDRESS), "", 1);
        add_item(out, cap, &n, HOKKA_PM_LINK_AGENT, hokka_l10n_text(HOKKA_L10N_ID_MENU_ASK_AGENT_LINK), "", 1);
        add_separator(out, cap, &n);
    }
    if (ctx->has_image) {
        add_item(out, cap, &n, HOKKA_PM_IMAGE_NEW_TAB, hokka_l10n_text(HOKKA_L10N_ID_MENU_OPEN_IMAGE_NEW_TAB), "", 1);
        add_item(out, cap, &n, HOKKA_PM_IMAGE_SAVE, hokka_l10n_text(HOKKA_L10N_ID_MENU_SAVE_IMAGE_AS), "", 1);
        add_item(out, cap, &n, HOKKA_PM_IMAGE_COPY_URL, hokka_l10n_text(HOKKA_L10N_ID_MENU_COPY_IMAGE_ADDRESS), "", 1);
        add_separator(out, cap, &n);
    }
    if (ctx->has_selection) {
        add_item(out, cap, &n, HOKKA_PM_COPY, hokka_l10n_text(HOKKA_L10N_ID_MENU_COPY_SELECTION), "Ctrl+C", 1);
        // The search label embeds the selection preview ({selection});
        // format it here so no shell shows the raw placeholder. The
        // buffer is static because menu labels are borrowed pointers
        // with the same lifetime as the catalog tables.
        static char search_label[256];
        const char *preview = ctx->selection_text ? ctx->selection_text : "";
        HokkaL10nArg search_args[1];
        search_args[0].name = "selection";
        search_args[0].text_value = preview;
        search_args[0].int_value = 0;
        hokka_l10n_format(HOKKA_L10N_ID_MENU_SEARCH_SELECTION, search_args, 1,
                          search_label, sizeof(search_label));
        add_item(out, cap, &n, HOKKA_PM_SEARCH, search_label, "", 1);
        add_separator(out, cap, &n);
    }
    // The page entries show only when nothing more specific was clicked.
    if (!ctx->has_link && !ctx->has_image && !ctx->has_selection) {
        add_item(out, cap, &n, HOKKA_PM_BACK, hokka_l10n_text(HOKKA_L10N_ID_MENU_BACK), "Alt+←", ctx->can_back);
        add_item(out, cap, &n, HOKKA_PM_FORWARD, hokka_l10n_text(HOKKA_L10N_ID_MENU_FORWARD), "Alt+→", ctx->can_forward);
        add_item(out, cap, &n, HOKKA_PM_RELOAD, hokka_l10n_text(HOKKA_L10N_ID_MENU_RELOAD), "Ctrl+R", 1);
        add_separator(out, cap, &n);
        add_item(out, cap, &n, HOKKA_PM_SAVE_PAGE, hokka_l10n_text(HOKKA_L10N_ID_MENU_SAVE_PAGE_AS), "Ctrl+S", 1);
        add_item(out, cap, &n, HOKKA_PM_SELECT_ALL, hokka_l10n_text(HOKKA_L10N_ID_MENU_SELECT_ALL), "Ctrl+A", 1);
        add_item(out, cap, &n, HOKKA_PM_COPY_PAGE_URL, hokka_l10n_text(HOKKA_L10N_ID_MENU_COPY_PAGE_ADDRESS), "", 1);
        add_item(out, cap, &n, HOKKA_PM_VIEW_SOURCE, hokka_l10n_text(HOKKA_L10N_ID_MENU_VIEW_PAGE_SOURCE), "Ctrl+U", 1);
        add_separator(out, cap, &n);
    }
    add_item(out, cap, &n, HOKKA_PM_INSPECT, hokka_l10n_text(HOKKA_L10N_ID_MENU_INSPECT), "F12", 1);
    add_item(out, cap, &n, HOKKA_PM_SHOW_IR, hokka_l10n_text(HOKKA_L10N_ID_MENU_SHOW_IN_SEMANTIC_IR), "", 1);
    return n;
}

float hokka_page_menu_height(const HokkaPageMenuItem *items, int count) {
    float h = PM_PAD * 2.0f;
    for (int i = 0; i < count; i++) h += items[i].cmd == HOKKA_PM_SEPARATOR ? PM_SEP_H : PM_ROW_H;
    return h;
}

int hokka_page_menu_hit(const HokkaPageMenuItem *items, int count, float x, float y) {
    if (x < 0.0f || x >= HOKKA_PAGE_MENU_W) return -1;
    float top = PM_PAD;
    for (int i = 0; i < count; i++) {
        float h = items[i].cmd == HOKKA_PM_SEPARATOR ? PM_SEP_H : PM_ROW_H;
        if (y >= top && y < top + h)
            return items[i].cmd != HOKKA_PM_SEPARATOR && items[i].enabled ? i : -1;
        top += h;
    }
    return -1;
}

void hokka_page_menu_draw(const HokkaDevToolsPainter *pt, const HokkaPageMenuItem *items,
                          int count, float x, float y, int hover, int dark) {
    if (!pt || !items) return;
    HokkaDevToolsPalette c = hokka_devtools_palette(dark);
    float h = hokka_page_menu_height(items, count);
    pt->fill_rounded_rect(pt->ctx, x, y, HOKKA_PAGE_MENU_W, h, 8.0f, c.pane | 0xFF000000u);
    pt->stroke_rounded_rect(pt->ctx, x, y, HOKKA_PAGE_MENU_W, h, 8.0f, 1.0f, c.line);
    float top = y + PM_PAD;
    for (int i = 0; i < count; i++) {
        const HokkaPageMenuItem *it = &items[i];
        if (it->cmd == HOKKA_PM_SEPARATOR) {
            pt->draw_line(pt->ctx, x + PM_PAD, top + PM_SEP_H * 0.5f,
                          x + HOKKA_PAGE_MENU_W - PM_PAD, top + PM_SEP_H * 0.5f, 1.0f, c.line);
            top += PM_SEP_H;
            continue;
        }
        if (i == hover && it->enabled)
            pt->fill_rounded_rect(pt->ctx, x + PM_PAD, top, HOKKA_PAGE_MENU_W - PM_PAD * 2.0f,
                                  PM_ROW_H, 4.0f, (c.ink & 0x00FFFFFFu) | 0x1F000000u);
        uint32_t ink = it->enabled ? c.ink : (c.ink & 0x00FFFFFFu) | 0x66000000u;
        pt->draw_text(pt->ctx, x + 14.0f, top + 6.0f, 200.0f, 16.0f,
                      it->label, strlen(it->label), 13.0f, 400, 0, ink);
        if (it->shortcut[0]) {
            float w = pt->measure_text(pt->ctx, it->shortcut, strlen(it->shortcut), 11.0f, 400, 0);
            pt->draw_text(pt->ctx, x + HOKKA_PAGE_MENU_W - 12.0f - w, top + 7.0f, w + 2.0f, 14.0f,
                          it->shortcut, strlen(it->shortcut), 11.0f, 400, 0,
                          (c.ink & 0x00FFFFFFu) | 0x99000000u);
        }
        top += PM_ROW_H;
    }
}

// Value of a hex digit, or -1.
static int hex_value(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if ((c | 0x20) >= 'a' && (c | 0x20) <= 'f') return (c | 0x20) - 'a' + 10;
    return -1;
}

void hokka_page_save_name(const char *url, int is_page, char *out, size_t cap) {
    if (!out || cap < 16) return;
    const char *s = url ? url : "";
    const char *scheme = strstr(s, "://");
    if (scheme) s = scheme + 3;
    size_t len = strcspn(s, "?#");

    // 1. Last path segment; a bare host or a trailing slash has none.
    size_t start = len;
    while (start > 0 && s[start - 1] != '/' && s[start - 1] != '\\') start--;
    if (scheme && start == 0) start = len;

    // 2. Decode %XX, then keep only characters every file system accepts.
    size_t n = 0, i = start;
    while (i < len && n + 8 < cap && n < 120) {
        unsigned char ch = (unsigned char)s[i++];
        if (ch == '%' && i + 1 < len && hex_value(s[i]) >= 0 && hex_value(s[i + 1]) >= 0) {
            ch = (unsigned char)(hex_value(s[i]) * 16 + hex_value(s[i + 1]));
            i += 2;
        }
        if (n == 0 && (ch == '.' || ch == ' ')) continue;
        out[n++] = (ch < 32 || ch == 127 || strchr("<>:\"/\\|?*", ch)) ? '_' : (char)ch;
    }
    // A name cut short must not end inside a UTF-8 character.
    if (i < len) {
        while (n > 0 && ((unsigned char)out[n - 1] & 0xC0) == 0x80) n--;
        if (n > 0 && (unsigned char)out[n - 1] >= 0xC0) n--;
    }
    out[n] = '\0';

    // 3. Fall back, and give a page an extension.
    if (n == 0) snprintf(out, cap, "%s", is_page ? hokka_l10n_text(HOKKA_L10N_ID_SAVE_PAGE_FALLBACK_NAME) : hokka_l10n_text(HOKKA_L10N_ID_SAVE_FILE_FALLBACK_NAME));
    else if (is_page && !strchr(out, '.')) snprintf(out + n, cap - n, ".html");
}

// True if `s` starts with the lower-case ASCII `prefix`, in any case.
static int has_prefix(const char *s, const char *prefix) {
    for (; *prefix; s++, prefix++)
        if ((*s | 0x20) != (*prefix | 0x20)) return 0;
    return 1;
}

// fopen for a UTF-8 path.
static FILE *open_utf8(const char *path) {
#ifdef _WIN32
    wchar_t wpath[4160];
    if (!MultiByteToWideChar(CP_UTF8, 0, path, -1, wpath, 4160)) return NULL;
    return _wfopen(wpath, L"wb");
#else
    return fopen(path, "wb");
#endif
}

int hokka_page_save(const char *page_url, const char *url, const char *dest_path) {
    if (!url || !url[0] || !dest_path || !dest_path[0]) return 0;
    // A remote page must not copy local files around.
    if (has_prefix(url, "file:") && !(page_url && has_prefix(page_url, "file:"))) return 0;
    HokkaFetchResult r = hokka_net_fetch(url, HOKKA_NET_PUBLIC, NULL);
    int ok = r.ok && r.status_code < 400;
    if (ok) {
        FILE *f = open_utf8(dest_path);
        ok = f != NULL && (r.len == 0 || fwrite(r.data, 1, r.len, f) == r.len);
        if (f && fclose(f) != 0) ok = 0;
    }
    hokka_net_free(&r);
    return ok;
}
