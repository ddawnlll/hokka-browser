// ============================================================================
// host/chrome_doc.c — the privileged chrome document beside the page (#197)
// ============================================================================
//
// WHY / WHAT / WHERE / INVARIANTS: see host/chrome_doc.h.
//
// MONOGRAPH   [M:HOKKA_UI] [M:I9] [M:Y8]
// ============================================================================
#include "chrome_doc.h"

#include <stdio.h>
#include <string.h>

#include "hokka_core.h"

#define DOC_CHROME 1u

// Allowlist of chrome commands. A name not listed here does nothing.
static const struct { const char *name; HokkaChromeCmd cmd; } kCommands[] = {
    { "back",    HOKKA_CHROME_CMD_BACK },
    { "forward", HOKKA_CHROME_CMD_FORWARD },
    { "reload",  HOKKA_CHROME_CMD_RELOAD },
    { "home",    HOKKA_CHROME_CMD_HOME },
    { "memory",  HOKKA_CHROME_CMD_MEMORY },
    { "sleep-background", HOKKA_CHROME_CMD_SLEEP_BACKGROUND },
};

// Maps a data-hokka-cmd value to a command; unknown names are NONE.
HokkaChromeCmd hokka_chrome_cmd_from_name(const uint8_t *name, int64_t len) {
    if (!name || len <= 0) return HOKKA_CHROME_CMD_NONE;
    for (size_t i = 0; i < sizeof(kCommands) / sizeof(kCommands[0]); i++) {
        size_t n = strlen(kCommands[i].name);
        if ((int64_t)n == len && memcmp(kCommands[i].name, name, n) == 0) return kCommands[i].cmd;
    }
    return HOKKA_CHROME_CMD_NONE;
}

// Strip height of the laid-out chrome document; caller has it selected.
static float strip_height(void) {
    return hokka_scene_count() > 0 ? hokka_content_height() : 0.0f;
}

// Loads `html` into the chrome engine at width `vw` (see chrome_doc.h).
float hokka_chrome_doc_load(const uint8_t *html, size_t len, float vw) {
    if (!html || len == 0) return 0.0f;
    uint32_t prev = hokka_doc_select(DOC_CHROME);
    hokka_doc_reset();
    sl_u8 s = { (uint8_t *)html, (int64_t)len };
    hokka_load_html(s, vw);
    float h = strip_height();
    hokka_doc_select(prev);
    return h;
}

// Re-lays out the chrome document at width `vw` (see chrome_doc.h).
float hokka_chrome_doc_relayout(float vw) {
    uint32_t prev = hokka_doc_select(DOC_CHROME);
    hokka_layout(vw);
    float h = strip_height();
    hokka_doc_select(prev);
    return h;
}

// Shows `url` in the chrome's #addr element and re-lays out (see chrome_doc.h).
void hokka_chrome_doc_set_address(const char *url, float vw) {
    if (!url) return;
    uint32_t prev = hokka_doc_select(DOC_CHROME);
    uint64_t addr = hokka_dom_get_by_id((sl_u8){ (uint8_t *)"addr", 4 });
    if (addr != 0) {
        hokka_dom_set_text(addr, (sl_u8){ (uint8_t *)url, (int64_t)strlen(url) });
        hokka_recompute_and_layout(vw);
    }
    hokka_doc_select(prev);
}

// Maps a hit at chrome coordinates to an allowlisted command (see chrome_doc.h).
HokkaChromeCmd hokka_chrome_doc_command_at(float x, float y) {
    uint32_t prev = hokka_doc_select(DOC_CHROME);
    int64_t len = 0;
    const uint8_t *name = hokka_hit_test_attr(x, y, (sl_u8){ (uint8_t *)"data-hokka-cmd", 14 }, &len);
    HokkaChromeCmd cmd = hokka_chrome_cmd_from_name(name, len);
    hokka_doc_select(prev);
    return cmd;
}

// Formats bytes like windows/hokka_theme.h hokka_win_format_mb (panel parity).
void hokka_chrome_format_mb(uint64_t bytes, char *buf, size_t cap) {
    if (!buf || cap == 0) return;
    double mb = (double)bytes / (1024.0 * 1024.0);
    if (mb >= 10.0)         snprintf(buf, cap, "%.0f MB", mb);
    else if (mb >= 0.1)     snprintf(buf, cap, "%.1f MB", mb);
    else if (bytes >= 1024) snprintf(buf, cap, "%.0f KB", (double)bytes / 1024.0);
    else                    snprintf(buf, cap, "0 MB");
}

// Wraps a C string as a Goose slice.
static sl_u8 str_slice(const char *s) {
    return (sl_u8){ (uint8_t *)s, (int64_t)strlen(s) };
}

// Appends <tag class=cls>text</tag> to `parent`; returns the new handle or 0.
static uint64_t add_el(uint64_t parent, const char *tag, const char *cls, const char *text) {
    uint64_t h = hokka_dom_create_by_name(str_slice(tag));
    if (h == 0) return 0;
    if (cls && cls[0]) hokka_dom_set_attr(h, str_slice("class"), str_slice(cls));
    if (text && text[0]) hokka_dom_set_text(h, str_slice(text));
    hokka_dom_append_child(parent, h);
    return h;
}

// The why-line under a tab row; the same texts as the native panel.
static const char *tab_why(const HokkaChromeMemTab *t) {
    if (t->active)                         return "\xC3\x96n\xC3\xBCnde \xC2\xB7 uyan\xC4\xB1k";
    if (t->state == HOKKA_CHROME_TAB_AWAKE) {
        return t->live ? "Canl\xC4\xB1 ba\xC4\x9Flant\xC4\xB1 \xC2\xB7 uyan\xC4\xB1k tutuluyor"
                       : "Uyan\xC4\xB1k";
    }
    if (t->reason && t->reason[0])         return t->reason;
    if (t->state == HOKKA_CHROME_TAB_ASLEEP) return "Uyutuldu \xC2\xB7 ba\xC5\x9Fka sekmeye ge\xC3\xA7tin";
    return "Diske al\xC4\xB1nd\xC4\xB1 \xC2\xB7 uzun s\xC3\xBCredir bak\xC4\xB1lmad\xC4\xB1";
}

// Builds one tab row (name, MB, bar, why-line) under `panel`; `max_mb` scales the bar.
static void add_tab_row(uint64_t panel, const HokkaChromeMemTab *t, uint32_t max_mb) {
    uint64_t row = add_el(panel, "div", "row", NULL);
    uint64_t head = add_el(row, "div", "head", NULL);
    char mb[32];
    if (t->state == HOKKA_CHROME_TAB_ONDISK) snprintf(mb, sizeof mb, "diskte");
    else snprintf(mb, sizeof mb, "%u MB", (unsigned)t->mb);
    add_el(head, "span", "name", (t->title && t->title[0]) ? t->title : "Yeni sekme");
    add_el(head, "span", "mb", mb);

    // Bar: share of the largest tab, at least 160 MB wide, as the native panel.
    uint64_t track = add_el(row, "div", "track", NULL);
    if (t->state != HOKKA_CHROME_TAB_ONDISK && t->mb > 0) {
        uint64_t fill = add_el(track, "div", t->active ? "fill on" : "fill", NULL);
        char style[48];
        double pct = 100.0 * (double)t->mb / (double)max_mb;
        snprintf(style, sizeof style, "width: %.1f%%", pct > 100.0 ? 100.0 : pct);
        hokka_dom_set_attr(fill, str_slice("style"), str_slice(style));
    }
    add_el(row, "div", "why", tab_why(t));
}

// Fills or empties the memory panel and re-lays out (see chrome_doc.h).
// SKIP: set_text/create append to the chrome engine's text buffer, which only
// compaction reclaims (~1.4 KiB per open/close, judges/memory_panel); patch
// rows in place or compact the chrome engine when it shows up in use.
float hokka_chrome_doc_show_memory(const HokkaChromeMemView *v, float vw) {
    uint32_t prev = hokka_doc_select(DOC_CHROME);
    uint64_t mem = hokka_dom_get_by_id(str_slice("mem"));
    if (mem != 0) {
        // 1. Clear the old panel; NULL leaves it closed.
        hokka_dom_set_text(mem, (sl_u8){ (uint8_t *)"", 0 });
        if (v) {
            // 2. Header: title and "used · budget", as the native flyout.
            uint64_t panel = add_el(mem, "div", "panel", NULL);
            add_el(panel, "h2", NULL, "Bellek");
            char used[32], bud[32], sub[96];
            hokka_chrome_format_mb(v->used_bytes, used, sizeof used);
            hokka_chrome_format_mb(v->budget_bytes ? v->budget_bytes : 1024ULL * 1024ULL * 1024ULL,
                                   bud, sizeof bud);
            snprintf(sub, sizeof sub, "%s kullan\xC4\xB1l\xC4\xB1yor \xC2\xB7 b\xC3\xBCt\xC3\xA7" "e %s", used, bud);
            add_el(panel, "div", "sub", sub);

            // 3. One row per tab, then the sleep command.
            uint32_t max_mb = 160;
            for (int i = 0; i < v->tab_count; i++) {
                if (v->tabs[i].mb > max_mb) max_mb = v->tabs[i].mb;
            }
            for (int i = 0; i < v->tab_count; i++) add_tab_row(panel, &v->tabs[i], max_mb);
            uint64_t btn = add_el(panel, "span", "sleep", "Arka plandakileri \xC5\x9Fimdi uyut");
            hokka_dom_set_attr(btn, str_slice("data-hokka-cmd"), str_slice("sleep-background"));
        }
        hokka_recompute_and_layout(vw);
    }
    float h = strip_height();
    hokka_doc_select(prev);
    return h;
}
