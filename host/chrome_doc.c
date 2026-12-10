// ============================================================================
// host/chrome_doc.c — the privileged chrome document beside the page (#197)
// ============================================================================
//
// WHY / WHAT / WHERE / INVARIANTS: see host/chrome_doc.h.
//
// MONOGRAPH   [M:HOKKA_UI] [M:I9] [M:Y8]
// ============================================================================
#include "chrome_doc.h"

#include <string.h>

#include "hokka_core.h"

#define DOC_CHROME 1u

// Allowlist of chrome commands. A name not listed here does nothing.
static const struct { const char *name; HokkaChromeCmd cmd; } kCommands[] = {
    { "back",    HOKKA_CHROME_CMD_BACK },
    { "forward", HOKKA_CHROME_CMD_FORWARD },
    { "reload",  HOKKA_CHROME_CMD_RELOAD },
    { "home",    HOKKA_CHROME_CMD_HOME },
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
