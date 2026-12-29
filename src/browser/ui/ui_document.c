// ============================================================================
// src/browser/ui/ui_document.c — the privileged chrome document beside the page (#197)
// ============================================================================
//
// WHY / WHAT / WHERE / INVARIANTS: see src/browser/ui/ui_document.h.
//
// MONOGRAPH   [M:HOKKA_UI] [M:I9] [M:Y8]
// ============================================================================
#include "browser/ui/ui_document.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hokka_core.h"
#include "base/localization/localization.h"
#include "base/localization/tables.h"

#define DOC_CHROME 1u

static uint64_t g_mem_hash = 0;   // memory panel's view fingerprint now (0 = closed)

// Allowlist of chrome commands. A name not listed here does nothing.
static const struct { const char *name; HokkaBrowserUiCmd cmd; } kCommands[] = {
    { "back",    HOKKA_BROWSER_UI_CMD_BACK },
    { "forward", HOKKA_BROWSER_UI_CMD_FORWARD },
    { "reload",  HOKKA_BROWSER_UI_CMD_RELOAD },
    { "home",    HOKKA_BROWSER_UI_CMD_HOME },
    { "memory",  HOKKA_BROWSER_UI_CMD_MEMORY },
    { "sleep-background", HOKKA_BROWSER_UI_CMD_SLEEP_BACKGROUND },
    { "tab",       HOKKA_BROWSER_UI_CMD_TAB },
    { "new-tab",   HOKKA_BROWSER_UI_CMD_NEW_TAB },
    { "settings",  HOKKA_BROWSER_UI_CMD_SETTINGS },
    { "command",   HOKKA_BROWSER_UI_CMD_COMMAND },
    { "cmd-row",   HOKKA_BROWSER_UI_CMD_COMMAND_ROW },
    { "menu",      HOKKA_BROWSER_UI_CMD_MENU },
    { "theme",     HOKKA_BROWSER_UI_CMD_THEME },
    { "show-ir",   HOKKA_BROWSER_UI_CMD_SHOW_IR },
    { "js-toggle", HOKKA_BROWSER_UI_CMD_JS_TOGGLE },
    { "devtools",  HOKKA_BROWSER_UI_CMD_DEVTOOLS },
    { "info-close", HOKKA_BROWSER_UI_CMD_INFO_CLOSE },
    { "language", HOKKA_BROWSER_UI_CMD_LANGUAGE },
    { "minimize",  HOKKA_BROWSER_UI_CMD_MINIMIZE },
    { "maximize",  HOKKA_BROWSER_UI_CMD_MAXIMIZE },
    { "close",     HOKKA_BROWSER_UI_CMD_CLOSE },
};

// Length of the command name in a "name" or "name:arg" value.
static int64_t cmd_name_len(const uint8_t *value, int64_t len) {
    for (int64_t i = 0; i < len; i++) if (value[i] == ':') return i;
    return len;
}

// Maps a data-hokka-command value ("name" or "name:arg") to a command; unknown
// names are NONE.
HokkaBrowserUiCmd hokka_browser_ui_cmd_from_name(const uint8_t *name, int64_t len) {
    if (!name || len <= 0) return HOKKA_BROWSER_UI_CMD_NONE;
    len = cmd_name_len(name, len);
    for (size_t i = 0; i < sizeof(kCommands) / sizeof(kCommands[0]); i++) {
        size_t n = strlen(kCommands[i].name);
        if ((int64_t)n == len && memcmp(kCommands[i].name, name, n) == 0) return kCommands[i].cmd;
    }
    return HOKKA_BROWSER_UI_CMD_NONE;
}

// The integer after ':' in a "name:arg" value: optional '-' and up to 9
// digits. Returns -1 when there is none or it is malformed.
int32_t hokka_browser_ui_cmd_arg(const uint8_t *value, int64_t len) {
    if (!value || len <= 0) return -1;
    int64_t i = cmd_name_len(value, len);
    if (i >= len) return -1;
    i++;
    int negative = i < len && value[i] == '-';
    if (negative) i++;
    if (i >= len || len - i > 9) return -1;
    int32_t n = 0;
    for (; i < len; i++) {
        if (value[i] < '0' || value[i] > '9') return -1;
        n = n * 10 + (int32_t)(value[i] - '0');
    }
    return negative ? -n : n;
}

// Strip height of the laid-out chrome document; caller has it selected.
static float strip_height(void) {
    return hokka_scene_count() > 0 ? hokka_content_height() : 0.0f;
}

// Loads `html` into the chrome engine at width `vw` (see ui_document.h).
// {{semantic.id}} tokens are substituted from the catalog first (#238),
// so the bundled strip follows the active locale; unknown tokens and
// the synthetic {{app.locale_tag}} viewport tag resolve gracefully.
float hokka_browser_ui_doc_load(const uint8_t *html, size_t len, float vw) {
    if (!html || len == 0) return 0.0f;
    uint32_t prev = hokka_doc_select(DOC_CHROME);
    hokka_doc_reset();
    g_mem_hash = 0;     // a fresh document has an empty panel
    // Substitute {{name}} tokens into a bounded scratch buffer. Documents
    // without tokens take the borrowed fast path unchanged.
    static uint8_t substituted[65536];
    const uint8_t *bytes = html;
    size_t byte_len = len;
    int has_token = 0;
    for (size_t i = 0; i + 1 < len; i++) {
        if (html[i] == '{' && html[i + 1] == '{') { has_token = 1; break; }
    }
    if (has_token) {
        size_t out_len = 0;
        size_t cursor = 0;
        while (cursor < len && out_len < sizeof(substituted)) {
            if (cursor + 2 < len && html[cursor] == '{' && html[cursor + 1] == '{') {
                size_t end = cursor + 2;
                while (end + 1 < len && !(html[end] == '}' && html[end + 1] == '}')) end++;
                if (end + 1 < len) {
                    char name[64];
                    size_t name_len = end - (cursor + 2);
                    if (name_len >= sizeof(name)) name_len = sizeof(name) - 1;
                    memcpy(name, html + cursor + 2, name_len);
                    name[name_len] = '\0';
                    const char *replacement = NULL;
                    char tag_buffer[16];
                    if (strcmp(name, "app.locale_tag") == 0) {
                        const char *tag = hokka_l10n_tag_for_locale(hokka_l10n_current_locale());
                        size_t tag_len = strlen(tag);
                        if (tag_len >= sizeof(tag_buffer)) tag_len = sizeof(tag_buffer) - 1;
                        memcpy(tag_buffer, tag, tag_len);
                        tag_buffer[tag_len] = '\0';
                        replacement = tag_buffer;
                    } else {
                        replacement = hokka_l10n_text_for_name(name);
                    }
                    size_t replacement_len = strlen(replacement);
                    if (out_len + replacement_len > sizeof(substituted)) replacement_len = sizeof(substituted) - out_len;
                    memcpy(substituted + out_len, replacement, replacement_len);
                    out_len += replacement_len;
                    cursor = end + 2;
                    continue;
                }
            }
            substituted[out_len++] = html[cursor++];
        }
        bytes = substituted;
        byte_len = out_len;
    }
    sl_u8 s = { (uint8_t *)bytes, (int64_t)byte_len };
    hokka_load_html(s, vw);
    float h = strip_height();
    hokka_doc_select(prev);
    return h;
}

// Re-lays out the chrome document at width `vw` (see ui_document.h).
float hokka_browser_ui_doc_relayout(float vw) {
    uint32_t prev = hokka_doc_select(DOC_CHROME);
    hokka_layout(vw);
    float h = strip_height();
    hokka_doc_select(prev);
    return h;
}

// Shows `url` in the chrome's #addr element and re-lays out (see ui_document.h).
void hokka_browser_ui_doc_set_address(const char *url, float vw) {
    if (!url) return;
    uint32_t prev = hokka_doc_select(DOC_CHROME);
    uint64_t addr = hokka_dom_get_by_id((sl_u8){ (uint8_t *)"addr", 4 });
    if (addr != 0) {
        hokka_dom_set_text(addr, (sl_u8){ (uint8_t *)url, (int64_t)strlen(url) });
        hokka_recompute_and_layout(vw);
    }
    hokka_doc_select(prev);
}

// Maps a hit at chrome coordinates to an allowlisted command (see ui_document.h).
HokkaBrowserUiCmd hokka_browser_ui_doc_command_at(float x, float y) {
    uint32_t prev = hokka_doc_select(DOC_CHROME);
    int64_t len = 0;
    const uint8_t *name = hokka_hit_test_attr(x, y, (sl_u8){ (uint8_t *)"data-hokka-command", 18 }, &len);  // length of "data-hokka-command"
    HokkaBrowserUiCmd cmd = hokka_browser_ui_cmd_from_name(name, len);
    hokka_doc_select(prev);
    return cmd;
}

// Formats bytes like windows/hokka_theme.h hokka_win_format_mb (panel parity).
void hokka_browser_ui_format_mb(uint64_t bytes, char *buf, size_t cap) {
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
static const char *tab_why(const HokkaBrowserUiMemTab *t) {
    if (t->active)                         return hokka_l10n_text(HOKKA_L10N_ID_CHROME_IN_FRONT_AWAKE);
    if (t->state == HOKKA_BROWSER_UI_TAB_AWAKE) {
        return t->live ? hokka_l10n_text(HOKKA_L10N_ID_CHROME_LIVE_KEPT_AWAKE)
                       : hokka_l10n_text(HOKKA_L10N_ID_CHROME_AWAKE);
    }
    if (t->reason && t->reason[0])         return t->reason;
    if (t->state == HOKKA_BROWSER_UI_TAB_ASLEEP) return hokka_l10n_text(HOKKA_L10N_ID_CHROME_ASLEEP_SWITCHED);
    return hokka_l10n_text(HOKKA_L10N_ID_CHROME_ON_DISK_LONG_UNSEEN);
}

// Drops a UTF-8 sequence cut off at the end of `s` by truncation, so a
// screen reader never gets half a character (U+FFFD).
static void trim_partial_utf8(char *s) {
    size_t n = strlen(s);
    size_t lead = n;
    while (lead > 0 && ((unsigned char)s[lead - 1] & 0xC0) == 0x80) lead--;
    if (lead == 0) return;
    unsigned char c = (unsigned char)s[lead - 1];
    size_t need = (c >= 0xF0) ? 4 : (c >= 0xE0) ? 3 : (c >= 0xC0) ? 2 : 1;
    if (n - (lead - 1) < need) s[lead - 1] = 0;
}

// Builds one tab row <li> (name, MB, bar, why-line) under `panel`; `max_mb` scales the bar.
static void add_tab_row(uint64_t panel, const HokkaBrowserUiMemTab *t, uint32_t max_mb) {
    uint64_t row = add_el(panel, "li", "row", NULL);
    uint64_t head = add_el(row, "div", "head", NULL);
    char mb[32];
    if (t->state == HOKKA_BROWSER_UI_TAB_ONDISK) snprintf(mb, sizeof mb, "%s", hokka_l10n_text(HOKKA_L10N_ID_CHROME_DISK_LABEL));
    else snprintf(mb, sizeof mb, "%u MB", (unsigned)t->mb);
    add_el(head, "span", "name", (t->title && t->title[0]) ? t->title : hokka_l10n_text(HOKKA_L10N_ID_WINDOW_UNTITLED_NEW_TAB));
    add_el(head, "span", "mb", mb);

    // Bar: share of the largest tab, at least 160 MB wide, as the native panel.
    uint64_t track = add_el(row, "div", "track", NULL);
    if (t->state != HOKKA_BROWSER_UI_TAB_ONDISK && t->mb > 0) {
        uint64_t fill = add_el(track, "div", t->active ? "fill on" : "fill", NULL);
        char style[48];
        double pct = 100.0 * (double)t->mb / (double)max_mb;
        snprintf(style, sizeof style, "width: %.1f%%", pct > 100.0 ? 100.0 : pct);
        hokka_dom_set_attr(fill, str_slice("style"), str_slice(style));
    }
    add_el(row, "div", "why", tab_why(t));

    // Screen readers get "name, MB, why" with separators (content folding
    // would run the parts together).
    char label[HOKKA_BROWSER_UI_A11Y_NAME];
    int n = snprintf(label, sizeof label, "%s, %s, %s",
                     (t->title && t->title[0]) ? t->title : hokka_l10n_text(HOKKA_L10N_ID_WINDOW_UNTITLED_NEW_TAB), mb, tab_why(t));
    if (n >= (int)sizeof label) trim_partial_utf8(label);
    hokka_dom_set_attr(row, str_slice("aria-label"), str_slice(label));
}

// FNV-1a over `n` bytes, continuing from `h`.
static uint64_t fnv(uint64_t h, const void *p, size_t n) {
    const unsigned char *b = (const unsigned char *)p;
    for (size_t i = 0; i < n; i++) { h ^= b[i]; h *= 1099511628211ULL; }
    return h;
}

// Fingerprint of everything the panel shows; 0 means closed.
static uint64_t view_hash(const HokkaBrowserUiMemView *v) {
    if (!v) return 0;
    uint64_t h = fnv(1469598103934665603ULL, &v->used_bytes, sizeof v->used_bytes);
    h = fnv(h, &v->budget_bytes, sizeof v->budget_bytes);
    h = fnv(h, &v->tab_count, sizeof v->tab_count);
    for (int i = 0; i < v->tab_count; i++) {
        const HokkaBrowserUiMemTab *t = &v->tabs[i];
        h = fnv(h, &t->mb, sizeof t->mb);
        uint8_t flags[3] = { t->state, t->live, t->active };
        h = fnv(h, flags, sizeof flags);
        // A NULL string hashes as one marker byte, so a NULL/"x" swap between
        // title and reason still changes the fingerprint.
        static const unsigned char kNull = 0xFF;
        h = t->title ? fnv(h, t->title, strlen(t->title) + 1) : fnv(h, &kNull, 1);
        h = t->reason ? fnv(h, t->reason, strlen(t->reason) + 1) : fnv(h, &kNull, 1);
    }
    return h | 1;   // never 0
}

// Fills or empties the memory panel and re-lays out (see ui_document.h).
// An unchanged view is a no-op beyond returning the strip height.
// SKIP: rebuilt panel text and attributes append to the chrome engine's text
// buffer, which nothing compacts yet (~1.4 KiB per rebuild, judges/memory_panel).
// Unchanged views are not rebuilt; add text-buffer compaction to the core when
// long sessions show it.
float hokka_browser_ui_doc_show_memory(const HokkaBrowserUiMemView *v, float vw) {
    uint32_t prev = hokka_doc_select(DOC_CHROME);
    uint64_t want = view_hash(v);
    uint64_t mem = (want == g_mem_hash) ? 0 : hokka_dom_get_by_id(str_slice("mem"));
    if (mem != 0) {
        g_mem_hash = want;
        // 1. Destroy the old panel (host-owned nodes) and compact the chrome
        //    engine, so open/close cycles do not pile up dead nodes that every
        //    restyle walks. NULL leaves it closed.
        if (hokka_dom_destroy_children(mem) > 0) hokka_compact();
        if (v) {
            // 2. Header: title and "used · budget", as the native flyout.
            uint64_t panel = add_el(mem, "div", "panel", NULL);
            hokka_dom_set_attr(panel, str_slice("role"), str_slice("region"));
            hokka_dom_set_attr(panel, str_slice("aria-label"), str_slice(hokka_l10n_text(HOKKA_L10N_ID_CHROME_MEMORY_PANEL_ACCESSIBLE)));
            add_el(panel, "h2", NULL, hokka_l10n_text(HOKKA_L10N_ID_CHROME_MEMORY_PANEL_TITLE));
            char used[32], bud[32], sub[96];
            hokka_browser_ui_format_mb(v->used_bytes, used, sizeof used);
            hokka_browser_ui_format_mb(v->budget_bytes ? v->budget_bytes : 1024ULL * 1024ULL * 1024ULL,
                                   bud, sizeof bud);
            {
                HokkaL10nArg used_args[2];
                used_args[0].name = "used";
                used_args[0].text_value = used;
                used_args[0].int_value = 0;
                used_args[1].name = "budget";
                used_args[1].text_value = bud;
                used_args[1].int_value = 0;
                hokka_l10n_format(HOKKA_L10N_ID_CHROME_MEMORY_USED_BUDGET, used_args, 2, sub, sizeof(sub));
            }
            add_el(panel, "p", "sub", sub);

            // 3. One row per tab, then the sleep command.
            uint32_t max_mb = 160;
            for (int i = 0; i < v->tab_count; i++) {
                if (v->tabs[i].mb > max_mb) max_mb = v->tabs[i].mb;
            }
            uint64_t list = add_el(panel, "ul", NULL, NULL);
            for (int i = 0; i < v->tab_count; i++) add_tab_row(list, &v->tabs[i], max_mb);
            uint64_t btn = add_el(panel, "span", "sleep", hokka_l10n_text(HOKKA_L10N_ID_CHROME_SLEEP_BACKGROUND_NOW));
            hokka_dom_set_attr(btn, str_slice("role"), str_slice("button"));
            hokka_dom_set_attr(btn, str_slice("data-hokka-command"), str_slice("sleep-background"));
        }
        hokka_recompute_and_layout(vw);
    }
    float h = strip_height();
    hokka_doc_select(prev);
    return h;
}

// Copies the field [p, end) into dst (cap bytes, NUL-terminated), cutting at a
// UTF-8 character boundary.
static void copy_field(char *dst, size_t cap, const char *p, const char *end) {
    size_t n = (size_t)(end - p);
    if (n >= cap) {
        n = cap - 1;
        while (n > 0 && ((unsigned char)p[n] & 0xC0) == 0x80) n--;
    }
    memcpy(dst, p, n);
    dst[n] = 0;
}

// Snapshots the chrome Semantic IR (see ui_document.h). Parses the core's
// tab-separated table: role, parent, x, y, w, h, focusable, cmd, name.
int hokka_browser_ui_doc_a11y(HokkaBrowserUiA11yNode *out, int cap) {
    if (!out || cap <= 0) return 0;
    uint32_t prev = hokka_doc_select(DOC_CHROME);
    int64_t len = 0;
    const char *t = (const char *)hokka_semantic_table(str_slice("data-hokka-command"), &len);
    const char *end = t + (len > 0 ? len : 0);
    int n = 0;
    while (t && t < end && n < cap) {
        const char *eol = memchr(t, '\n', (size_t)(end - t));
        if (!eol) eol = end;
        const char *f[9];
        const char *q = t;
        int k = 0;
        f[k++] = q;
        while (k < 9 && q < eol) {
            if (*q == '\t') f[k++] = q + 1;
            q++;
        }
        if (k == 9) {
            HokkaBrowserUiA11yNode *o = &out[n];
            memset(o, 0, sizeof *o);
            copy_field(o->role, sizeof o->role, f[0], f[1] - 1);
            o->parent = (int32_t)strtol(f[1], NULL, 10);
            o->x = strtof(f[2], NULL);
            o->y = strtof(f[3], NULL);
            o->w = strtof(f[4], NULL);
            o->h = strtof(f[5], NULL);
            o->focusable = (uint8_t)(f[6][0] == '1');
            o->cmd = hokka_browser_ui_cmd_from_name((const uint8_t *)f[7], (int64_t)(f[8] - 1 - f[7]));
            o->arg = hokka_browser_ui_cmd_arg((const uint8_t *)f[7], (int64_t)(f[8] - 1 - f[7]));
            copy_field(o->name, sizeof o->name, f[8], eol);
            n++;
        }
        t = eol + 1;
    }
    hokka_doc_select(prev);
    return n;
}
