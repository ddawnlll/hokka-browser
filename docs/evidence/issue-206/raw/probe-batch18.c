// probe-batch18.c — THROWAWAY probe (evidence): semantics of the legacy
// selection-bound lifecycle exports, to pin judge expectations.
//   - does js_enabled=0 vs 1 change script collection / noscript text?
//   - does preferred_dark change canvas_bg / scene on relayout?
//   - does doc_charset="windows-1254" decode 0xFD as ş (U+015F)?
//   - does stress_alloc grow ledger_doc_bytes / total?
//   - load/reset node counts + title observability via routed reads.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "hokka_core.h"
#define DOC_PAGE 0u
#define DOC_CHROME 1u
static void show(const char *label, const uint8_t *p, int64_t len) {
    char buf[256]; size_t n = (len > 0 && (size_t)len < sizeof(buf)) ? (size_t)len : 0;
    if (p && len > 0) { memcpy(buf, p, n); buf[n] = 0; printf("%s len=%lld bytes:", label, (long long)len);
        for (int64_t i = 0; i < len; i++) printf(" %02x", p[i]); printf(" |%s|\n", buf); }
    else printf("%s empty/null\n", label);
}
int main(int argc, char **argv) {
    goose_init(argc, argv);
    int64_t len = 0; const uint8_t *s = 0;
    const char *script = "<html><head><title>probe-doc</title></head><body><script>var x=1;</script><p>hello</p></body></html>";
    // js disabled (default)
    hokka_doc_reset(); (void)hokka_load_html((sl_u8){(uint8_t*)script, (int64_t)strlen(script)}, 800.0f);
    printf("js-off load scene.. scripts=%u title=", hokka_script_count());
    s = hokka_doc_title(&len); show("js-off title", s, len);
    s = hokka_script_code(0, &len); show("js-off script0", s, len);
    s = hokka_dom_dump(&len); show("js-off dump", s, len);
    // js enabled
    hokka_doc_reset(); hokka_set_js_enabled(1);
    (void)hokka_load_html((sl_u8){(uint8_t*)script, (int64_t)strlen(script)}, 800.0f);
    printf("js-on scripts=%u\n", hokka_script_count());
    s = hokka_script_code(0, &len); show("js-on script0", s, len);
    s = hokka_dom_dump(&len); show("js-on dump", s, len);
    // noscript
    const char *noscript = "<html><body><noscript><p>noscript-text</p></noscript><p>main</p></body></html>";
    hokka_doc_reset(); hokka_set_js_enabled(0);
    (void)hokka_load_html((sl_u8){(uint8_t*)noscript, (int64_t)strlen(noscript)}, 800.0f);
    s = hokka_dom_dump(&len); show("noscript js-off dump", s, len);
    printf("js-off noscript contains text=%d\n", (s && len > 0 && memmem(s, len, "noscript-text", 13)) ? 1 : 0);
    hokka_doc_reset(); hokka_set_js_enabled(1);
    (void)hokka_load_html((sl_u8){(uint8_t*)noscript, (int64_t)strlen(noscript)}, 800.0f);
    s = hokka_dom_dump(&len); show("noscript js-on dump", s, len);
    printf("js-on noscript contains text=%d\n", (s && len > 0 && memmem(s, len, "noscript-text", 13)) ? 1 : 0);
    // dark
    const char *dark = "<html><head><style>@media (prefers-color-scheme: dark){ body { background: #101010 } } p { color: #ffffff }</style></head><body><p>darkprobe</p></body></html>";
    hokka_doc_reset(); hokka_set_js_enabled(0); hokka_set_preferred_dark(0);
    (void)hokka_load_html((sl_u8){(uint8_t*)dark, (int64_t)strlen(dark)}, 800.0f);
    printf("light canvas=%08x scene=%u\n", hokka_canvas_bg_color(), hokka_scene_count());
    hokka_set_preferred_dark(1); uint32_t n = hokka_recompute_and_layout(800.0f);
    printf("dark-after-recompute n=%u canvas=%08x scene=%u\n", n, hokka_canvas_bg_color(), hokka_scene_count());
    hokka_doc_reset(); hokka_set_preferred_dark(1);
    (void)hokka_load_html((sl_u8){(uint8_t*)dark, (int64_t)strlen(dark)}, 800.0f);
    printf("dark-load canvas=%08x scene=%u\n", hokka_canvas_bg_color(), hokka_scene_count());
    // charset: windows-1254 0xFD = ş (U+015F, UTF-8 c5 9f); invalid-as-utf8 byte
    char page[128]; const char *pre = "<html><body><p>char"; const char *post = "</p></body></html>";
    size_t pl = strlen(pre), ql = strlen(post);
    memcpy(page, pre, pl); page[pl] = (char)0xFD; memcpy(page + pl + 1, post, ql);
    hokka_doc_reset(); hokka_set_doc_charset((sl_u8){(uint8_t*)"windows-1254", 12});
    (void)hokka_load_html((sl_u8){(uint8_t*)page, (int64_t)(pl + 1 + ql)}, 800.0f);
    s = hokka_dom_dump(&len); show("charset-1254 dump", s, len);
    printf("contains c5 9f? %d\n", (s && len > 1 && memmem(s, len, "\xc5\x9f", 2)) ? 1 : 0);
    hokka_doc_reset();
    (void)hokka_load_html((sl_u8){(uint8_t*)page, (int64_t)(pl + 1 + ql)}, 800.0f);
    s = hokka_dom_dump(&len); show("charset-none dump", s, len);
    printf("no-charset contains c5 9f? %d\n", (s && len > 1 && memmem(s, len, "\xc5\x9f", 2)) ? 1 : 0);
    // stress + ledger
    hokka_doc_reset(); (void)hokka_load_html((sl_u8){(uint8_t*)script, (int64_t)strlen(script)}, 800.0f);
    printf("ledger_doc(page)=%llu total=%llu dom_nodes_op0=%llu\n",
        (unsigned long long)hokka_ledger_doc_bytes(DOC_PAGE),
        (unsigned long long)hokka_ledger_total_bytes(),
        (unsigned long long)hokka_doc_state_op(0, DOC_PAGE, 0, 0, 0));
    uint32_t got = hokka_stress_alloc(4096);
    printf("stress_alloc(4096)=%u ledger_doc(page)=%llu total=%llu\n", got,
        (unsigned long long)hokka_ledger_doc_bytes(DOC_PAGE),
        (unsigned long long)hokka_ledger_total_bytes());
    s = hokka_ledger_json(&len); show("ledger json after stress", s, len);
    // parse_html_only vs load_html: styles/scene?
    hokka_doc_reset(); hokka_set_js_enabled(1);
    uint32_t nodes = hokka_parse_html_only((sl_u8){(uint8_t*)script, (int64_t)strlen(script)});
    printf("parse_only nodes=%u scripts=%u styles=%u scene=%u title=", nodes, hokka_script_count(), hokka_style_count(), hokka_scene_count());
    s = hokka_doc_title(&len); show("parse_only title", s, len);
    // reset observability
    hokka_doc_reset();
    printf("after reset: doc_bytes=%llu nodes_op0=%llu title_len=", (unsigned long long)hokka_ledger_doc_bytes(DOC_PAGE),
        (unsigned long long)hokka_doc_state_op(0, DOC_PAGE, 0, 0, 0));
    s = hokka_doc_title(&len); printf("%lld\n", (long long)len);
    printf("PROBE DONE\n");
    return 0;
}
