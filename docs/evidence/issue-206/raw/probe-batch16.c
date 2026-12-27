// Probe (#206 batch 16): legacy per-document read behavior + _Static asserts.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stddef.h>
#include "hokka_core.h"

#define DOC_PAGE   0u
#define DOC_CHROME 1u

typedef struct { uint32_t op; uint32_t doc_id; uint32_t tab_id; uint32_t idx; } ProbeArgs;

_Static_assert(offsetof(ProbeArgs, op) == 0, "op offset");
_Static_assert(offsetof(ProbeArgs, doc_id) == 4, "doc_id offset");
_Static_assert(offsetof(ProbeArgs, tab_id) == 8, "tab_id offset");
_Static_assert(offsetof(ProbeArgs, idx) == 12, "idx offset");
_Static_assert(sizeof(ProbeArgs) == 16, "ProbeArgs packing");

static uint8_t *g_probe_args = NULL;
static int64_t g_probe_len = 100;

static uint32_t load_frame(const char *html, int64_t len) {
    hokka_doc_reset();
    sl_u8 text = {(uint8_t *)html, (int64_t)len};
    return hokka_load_html(text, 1024.0f);
}

static const char kPageHtml[] =
    "<!doctype html><html><head><title>Page Title</title><style>"
    "@font-face{font-family:ProbePage;src:url(probe-page.woff2)}"
    "body{background:#123456}</style>"
    "<link rel=stylesheet href=page.css>"
    "<script src=page.js>var _x=1;</script></head><body>"
    "<p id=marker>page-text</p><img src=page.png>"
    "</body></html>";

static const char kChromeHtml[] =
    "<!doctype html><html><head><title>Chrome Title</title><style>"
    "@font-face{font-family:ProbeChrome;src:url(probe-chrome.woff2)}"
    "body{background:#abcdef}</style>"
    "<link rel=stylesheet href=chrome.css>"
    "<script src=chrome.js>var _y=2;</script></head><body>"
    "<p id=marker>chrome-text</p><img src=chrome.png>"
    "<img src=chrome2.png>"
    "</body></html>";

static void show_slice(const char *label, const uint8_t *p, int64_t len) {
    printf("%s len=%lld text='", label, (long long)len);
    for (int64_t i = 0; i < len && i < 200; i++) putchar(p[i]);
    printf("'\n");
}

static void show_state(const char *tag) {
    int64_t len = 0;
    const uint8_t *s;
    printf("== %s sel=%u nodes=%u styles=%u css_rules=%u scripts=%u "
           "ext_css=%u images=%u fonts=%u scene=%u sem=%u height=%f canvas=0x%x "
           "ledger_total=%llu\n",
           tag, hokka_doc_current(), hokka_dom_node_count(), hokka_style_count(),
           hokka_css_rule_count(), hokka_script_count(), hokka_ext_css_count(),
           hokka_image_count(), hokka_font_face_count(), hokka_scene_count(),
           hokka_semantic_count(), (double)hokka_content_height(),
           hokka_canvas_bg_color(), (unsigned long long)hokka_ledger_total_bytes());
    s = hokka_doc_title(&len); show_slice(" title", s, len);
    s = hokka_ext_css_href(0, &len); show_slice(" ext_css[0]", s, len);
    s = hokka_script_src(0, &len); show_slice(" script_src[0]", s, len);
    s = hokka_script_code(0, &len); show_slice(" script_code[0]", s, len);
    printf(" script_is_module[0]=%u\n", hokka_script_is_module(0));
    s = hokka_font_face_family(0, &len); show_slice(" font_family[0]", s, len);
    s = hokka_font_face_src(0, &len); show_slice(" font_src[0]", s, len);
    s = hokka_image_src(0, &len); show_slice(" image_src[0]", s, len);
    int64_t n = 0;
    s = hokka_scene_json(&n);
    printf(" scene_json len=%lld doc0=%d doc1=%d\n", (long long)n,
           strstr((const char *)s, "\"doc_id\": 0") != NULL,
           strstr((const char *)s, "\"doc_id\": 1") != NULL);
    s = hokka_semantic_json(&n);
    printf(" semantic_json len=%lld contains 'Page Title'=%d 'Chrome Title'=%d\n",
           (long long)n, strstr((const char *)s, "Page Title") != NULL,
           strstr((const char *)s, "Chrome Title") != NULL);
    s = hokka_dom_dump(&n);
    printf(" dom_dump len=%lld contains page-text=%d chrome-text=%d\n",
           (long long)n, strstr((const char *)s, "page-text") != NULL,
           strstr((const char *)s, "chrome-text") != NULL);
    s = hokka_ledger_json(&n);
    printf(" ledger_json len=%lld\n", (long long)n);
    printf(" timings html=%f css=%f layout=%f\n",
           (double)hokka_stage_timings().html_parse_us_g,
           (double)hokka_stage_timings().css_compute_us_g,
           (double)hokka_stage_timings().layout_us_g);
    StageTimings_g tm = hokka_stage_timings();
    printf(" timings struct direct html=%f css=%f layout=%f\n",
           (double)tm.html_parse_us_g, (double)tm.css_compute_us_g,
           (double)tm.layout_us_g);
}

int main(int argc, char **argv) {
    goose_init(argc, argv);
    hokka_doc_select(DOC_PAGE);
    load_frame(kPageHtml, (int64_t)sizeof(kPageHtml) - 1);
    show_state("PAGE under PAGE");

    hokka_doc_select(DOC_CHROME);
    load_frame(kChromeHtml, (int64_t)sizeof(kChromeHtml) - 1);
    show_state("CHROME under CHROME");

    // Level 2: expand macro inline
#define RUN_LEVEL2(tag, expr) do { printf("%s: ", tag); expr; printf("\n"); } while(0)

    // Tabs probe under PAGE selection.
    printf("\n-- tabs probe (page selection) --\n");
    hokka_doc_select(DOC_PAGE);
    uint32_t t1 = hokka_tab_register(4096);
    uint32_t t2 = hokka_tab_register(8192);
    printf("registered t1=%u t2=%u\n", t1, t2);
    printf("state t1=%u (Active=0?) reason='%s' gpu=%llu\n", hokka_tab_state(t1),
           hokka_tab_reason(t1, &g_probe_len), (unsigned long long)hokka_tab_gpu_bytes(t1));
    printf("transition t1->Frozen(2)=%u state=%u gpu=%llu reason='%s'\n",
           hokka_tab_transition(t1, 2), hokka_tab_state(t1),
           (unsigned long long)hokka_tab_gpu_bytes(t1), hokka_tab_reason(t1, &g_probe_len));
    hokka_tab_set_reason(t1, 3);
    printf("set_reason(3=Idle?) -> '%s'\n", hokka_tab_reason(t1, &g_probe_len));
    hokka_tab_set_gpu_bytes(t2, 12345);
    printf("set_gpu_bytes t2=12345 -> %llu\n", (unsigned long long)hokka_tab_gpu_bytes(t2));
    printf("state unknown 999=%u gpu unknown=%llu reason unknown len=%lld\n",
           hokka_tab_state(999), (unsigned long long)hokka_tab_gpu_bytes(999),
           (long long)g_probe_len);
    printf("sleep_background(active=t2)=%u state t1=%u t2=%u\n",
           hokka_tabs_sleep_background(t2), hokka_tab_state(t1), hokka_tab_state(t2));
    // Chrome tabs independent?
    hokka_doc_select(DOC_CHROME);
    printf("chrome tabs: state(1)=%u gpu(1)=%llu reason len=%lld\n",
           hokka_tab_state(1), (unsigned long long)hokka_tab_gpu_bytes(1),
           (long long)g_probe_len);
    uint32_t ct = hokka_tab_register(777);
    printf("chrome registered ct=%u state=%u gpu=%llu\n", ct, hokka_tab_state(ct),
           (unsigned long long)hokka_tab_gpu_bytes(ct));
    hokka_doc_select(DOC_PAGE);
    printf("page tabs after chrome register: t1 state=%u t2 state=%u gpu t2=%llu\n",
           hokka_tab_state(t1), hokka_tab_state(t2),
           (unsigned long long)hokka_tab_gpu_bytes(t2));

    /* Level 2: expanded inline probe (tab_state etc already shown) */
    RUN_LEVEL2("probe done", printf("x"));

    // Mutations probe: layout / append_css / css_add / compact / trim / set_code / set_preferred_dark / set_js_enabled
    printf("\n-- mutation probe --\n");
    hokka_doc_select(DOC_PAGE);
    printf("layout(1024) under page -> %u (scene again)\n", hokka_layout(1024.0f));
    printf("append_css under page -> %u\n",
           hokka_append_css((sl_u8){(uint8_t *)"p{color:red}", 12}, 1024.0f));
    hokka_css_add((sl_u8){(uint8_t *)"p{color:blue}", 13});
    printf("css_rules after css_add=%u\n", hokka_css_rule_count());
    printf("compact under page -> %u\n", hokka_compact());
    printf("trim under page -> %u\n", hokka_trim());
    printf("script_set_code page idx0 -> %u\n",
           hokka_script_set_code(0, (sl_u8){(uint8_t *)"var q=1;", 8}));
    { int64_t l; const uint8_t *s = hokka_script_code(0, &l); printf(" page script_code now len=%lld\n", (long long)l); (void)s; }
    hokka_set_preferred_dark(1);
    printf("preferred dark page set; canvas now 0x%x\n", hokka_canvas_bg_color());
    hokka_set_js_enabled(0);
    printf("set_js_enabled(0) page ok\n");
    // Chrome untouched?
    hokka_doc_select(DOC_CHROME);
    printf("chrome css_rules=%u script_code len? canvas=0x%x\n",
           hokka_css_rule_count(), hokka_canvas_bg_color());
    { int64_t l; const uint8_t *s = hokka_script_code(0, &l); printf(" chrome script_code[0] len=%lld\n", (long long)l); (void)s; }

    // Pointer/selection probe pointers
    printf("\n-- pointer probe --\n");
    hokka_doc_select(DOC_PAGE);
    printf("pointer_move(10,10) page -> %u needs_layout=%u sel_rects=%u\n",
           hokka_pointer_move(10.0f, 10.0f), hokka_pointer_needs_layout(),
           hokka_selection_rect_count());
    hokka_pointer_select_click(10.0f, 10.0f, 1);
    { int64_t l; const uint8_t *s = hokka_selection_text(&l); printf(" sel text len=%lld\n", (long long)l); (void)s; }
    printf("selection_all=%u\n", hokka_selection_all());
    printf("input_at(10,10)=%u\n", hokka_input_at(10.0f, 10.0f));
    hokka_doc_select(DOC_CHROME);
    printf("chrome pointer_move(10,10)=%u sel_rects=%u\n",
           hokka_pointer_move(10.0f, 10.0f), hokka_selection_rect_count());
    printf("chrome input_at=%u\n", hokka_input_at(10.0f, 10.0f));

    return 0;
}
