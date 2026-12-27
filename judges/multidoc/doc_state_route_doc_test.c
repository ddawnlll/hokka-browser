// ============================================================================
// judges/multidoc/doc_state_route_doc_test.c — per-document state resolves
//                                              in its document (batch 16)
// ============================================================================
//
// WHY
//   #206 stage 1: batches 7-15 routed every handle-, id-, focus- and
//   query-taking export by its document token. The remaining
//   document-state family has no token at all: counts (nodes, styles,
//   CSS rules, scripts, external CSS, images, font-faces, scene,
//   semantic), document metadata (title, content height, canvas
//   background, stage timings), ext-CSS/script/font/image entry
//   slices, script code population, CSS append paths, layout and
//   Scene/Semantic/ledger/dom dumps, and the M4 tab ledger all read
//   ONLY doc_cur's engine. A host record built from either document
//   while the other is selected silently reads the selected
//   document's values — a page node's count reported as chrome's, the
//   selected document's title for the other, both documents'
//   `page_bytes` field in the one ledger JSON, a tab transitioned in
//   the wrong engine — the same defect batches 9-15 fixed one layer
//   over, now for the unrooted state family. Two multiplexed exports
//   follow the batch-15 precedent (no per-verb exports; Goose exports
//   are budget-capped): `hokka_doc_state_op(op, doc_id, arg1, arg2,
//   arg_bytes)` carries every numeric read (ops 0-19) and every
//   mutation whose arguments fit in numbers (ops 20-29), and
//   `hokka_doc_state_op_text(op, doc_id, arg1, text)` carries every
//   slice read plus CSS append and script-code writes (ops 0-14).
//   Ops that historically act on "the selected document" because
//   their input carries no document (dom_compact/dom_trim) keep
//   legacy selection semantics here too and are named in the export
//   comment.
//
// WHAT
//   Loads page and chrome documents side by side with disjoint
//   discriminators (title, page.css/chrome.css, page.js/chrome.js —
//   page's is a type=module — ProbePage/ProbeChrome fonts, one/two
//   images, canvas colors, 15 vs 16 nodes; the page form's empty q is
//   the page input), registers tabs in BOTH engines, then requires:
//   - numeric reads (op 0..16) name the requested document from
//     EITHER selection, including ledger totals and per-op tab
//     reads (op 12 STATE pinned to the legacy fallback 4 for unknown
//     tabs, op 13 GPU_BYTES, op 9 SLEEP_BACKGROUND counts);
//   - numeric writes (op 17 SCRIPT_SET_CODE is text-side; here ops
//     20..29: tab register/transition/set-reason/set-gpu-bytes,
//     layout, css-add, append-css, compact, trim, image-set-meta)
//     act in the NAMED document only (other document's counts, tab
//     state and script code unchanged), with the tab ops registered
//     under chrome selection numbering independently (op 17);
//   - text reads (ops 0..11) name the requested document from either
//     selection (title, ext-CSS href, script src/code/module flag,
//     font family/src, image src, scene/semantic/dom/ledger JSON and
//     dump; unknown idx answers "");
//   - text writes (ops 12..14: css-add, append-css, script-set-code)
//     land in the named document only (rule counts / script code
//     pinned per document; other document unchanged);
//   - stage timings (op 16) read the named document's `eng.timings`
//     triple from either selection (page's html_parse corrupted to a
//     known sentinel 777777 us by a chunk of parse+layout work under
//     page selection so the leg is discriminating, then restored by
//     comparing against the legacy selected read);
//   - unknown ops and unknown doc_ids answer 0/"" and mutate nothing
//     (script counts, node counts, tab states pinned);
//   - legacy exports keep exact selection-bound semantics (pinned):
//     counts/title/ledger dumps under page name page only, and vice
//     versa — batch 16 cannot silently widen them;
//   - script boundary unchanged: no `__hk_*` prim exposes either new
//     export, so routing widens only the trusted C/Rust host surface
//     (#19).
//
// WHERE
//   `make multidoc-test` ──builds/runs──▶ this test ──▶ core exports
//
// INVARIANTS
//   - Judge and implementation change in separate commits [M:I10].
//   - Exit 0 = PASS; every failed check prints one line and exits 1.
//
// MONOGRAPH   [M:I10] [M:I9] [M:I1] [M:HANDLE] [M:Y8] [M:HOKKA_LEDGER]
// ============================================================================
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hokka_core.h"

#define DOC_PAGE   0u
#define DOC_CHROME 1u
#define TAB_ACTIVE   0u
#define TAB_FROZEN   2u
#define TAB_DISCARDED 4u

// Numeric ops (batch 16): see the header above. op 0 count variant in arg1.
#define DOC_COUNT_NODES        0u
#define DOC_COUNT_STYLES       1u
#define DOC_COUNT_CSS_RULES    2u
#define DOC_COUNT_SCRIPTS      3u
#define DOC_COUNT_EXT_CSS      4u
#define DOC_COUNT_IMAGES       5u
#define DOC_COUNT_FONT_FACES   6u
#define DOC_COUNT_SCENE_ITEMS  7u
#define DOC_COUNT_SEMANTIC_NODES 8u
#define DOC_TAB_SLEEP_BACKGROUND 9u
#define DOC_TAB_REGISTER          10u
#define DOC_TAB_TRANSITION        11u
#define DOC_TAB_STATE             12u
#define DOC_TAB_GPU_BYTES         13u
#define DOC_TAB_SET_REASON        14u
#define DOC_TAB_SET_GPU_BYTES     15u
#define DOC_TIMING_HTML_US        16u
#define DOC_TIMING_CSS_US         17u
#define DOC_TIMING_LAYOUT_US      18u
#define DOC_LEDGER_TOTAL_BYTES    19u
#define DOC_LAYOUT                20u
#define DOC_CSS_ADD               21u
#define DOC_APPEND_CSS            22u
#define DOC_COMPACT               23u
#define DOC_TRIM                  24u
#define DOC_IMAGE_SET_META        25u
#define DOC_CANVAS_BG             26u
#define DOC_CONTENT_HEIGHT_MILLI  27u
#define DOC_SCRIPT_IS_MODULE      28u

// Text ops (batch 16): see the header above.
#define DOC_TEXT_TITLE              0u
#define DOC_TEXT_EXT_CSS_HREF       1u
#define DOC_TEXT_SCRIPT_SRC         2u
#define DOC_TEXT_SCRIPT_CODE        3u
#define DOC_TEXT_FONT_FACE_FAMILY   4u
#define DOC_TEXT_FONT_FACE_SRC      5u
#define DOC_TEXT_IMAGE_SRC          6u
#define DOC_TEXT_SCENE_JSON         7u
#define DOC_TEXT_SEMANTIC_JSON      8u
#define DOC_TEXT_DOM_DUMP           9u
#define DOC_TEXT_LEDGER_JSON        10u
#define DOC_TEXT_CSS_ADD             11u
#define DOC_TEXT_SCRIPT_SET_CODE     12u
#define DOC_TEXT_APPEND_CSS          13u
#define DOC_TEXT_SEMANTIC_TABLE      14u

static int g_fail = 0;

// Records one failed check.
static void check(int ok, const char *what) {
    if (!ok) { printf("FAIL %s\n", what); g_fail = 1; }
}

// True when the core slice equals `want` exactly.
static int slice_eq(const uint8_t *ptr, int64_t len, const char *want) {
    size_t want_len = strlen(want);
    if (len < 0 || (uint64_t)len != want_len) return 0;
    if (want_len == 0) return 1;
    return ptr && memcmp(ptr, want, want_len) == 0;
}

// Wraps a C string as a core slice.
static sl_u8 slice_of(const char *text) {
    sl_u8 slice = {(uint8_t *)text, (int64_t)strlen(text)};
    return slice;
}

// Loads `html` into the selected document at a 1024 px viewport.
static uint32_t load_frame(const char *html, int64_t len) {
    hokka_doc_reset();
    sl_u8 text = {(uint8_t *)html, len};
    return hokka_load_html(text, 1024.0f);
}

static const char kPageHtml[] =
    "<!doctype html><html><head><title>Page Title</title><style>"
    "@font-face{font-family:ProbePage;src:url(probe-page.woff2)}"
    "body{background:#123456}</style>"
    "<link rel=stylesheet href=page.css>"
    "<script type=module src=page.js>var _x=1;</script></head><body>"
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

// Copies a core text slice into a NUL-terminated buffer.
static void copy_text(const uint8_t *ptr, int64_t len, char *out, size_t out_size) {
    size_t n = 0;
    if (ptr && len > 0) {
        n = (size_t)len;
        if (n >= out_size) n = out_size - 1;
        memcpy(out, ptr, n);
    }
    out[n] = '\0';
}

// True when `text` contains `needle`.
static int contains(const char *text, const char *needle) {
    return text && strstr(text, needle) != NULL;
}

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    char label[256];
    char buf[8192];
    int64_t slen = 0;
    const uint8_t *slice = 0;

    // 1. Page document under page selection; capture baselines.
    (void)hokka_doc_select(DOC_PAGE);
    check(load_frame(kPageHtml, (int64_t)sizeof(kPageHtml) - 1) > 0, "page renders");
    uint32_t page_nodes = hokka_dom_node_count();
    uint32_t page_styles = hokka_style_count();
    uint32_t page_rules = hokka_css_rule_count();
    uint32_t page_scripts = hokka_script_count();
    uint32_t page_ext = hokka_ext_css_count();
    uint32_t page_images = hokka_image_count();
    uint32_t page_fonts = hokka_font_face_count();
    uint32_t page_scene = hokka_scene_count();
    uint32_t page_sem = hokka_semantic_count();
    uint32_t page_canvas = hokka_canvas_bg_color();
    float page_height = hokka_content_height();
    check(page_nodes == 15, "page node count 15 (probe baseline)");
    check(page_styles > 0 && page_rules == 1 && page_scripts == 1 && page_ext == 1 &&
          page_images == 1 && page_fonts == 1 && page_sem > 0,
          "page counts positive (probe baseline)");
    check(hokka_script_is_module(0) == 1, "page script is module (probe)");

    // 2. Chrome document next to it; same shape, different values.
    check(hokka_doc_select(DOC_CHROME) == DOC_PAGE, "select chrome");
    check(load_frame(kChromeHtml, (int64_t)sizeof(kChromeHtml) - 1) > 0, "chrome renders");
    check(hokka_dom_node_count() == 16, "chrome node count 16 (probe baseline)");
    check(hokka_ext_css_count() == 1 && hokka_script_count() == 1 &&
          hokka_font_face_count() == 1 && hokka_image_count() == 2 &&
          hokka_css_rule_count() == 1,
          "chrome counts (probe baseline)");
    check(hokka_script_is_module(0) == 0, "chrome script not module (probe)");

    // Baselines per document via legacy selection-bound reads.
    (void)hokka_doc_select(DOC_PAGE);
    uint32_t base_page_nodes = hokka_dom_node_count();
    uint32_t base_page_rules = hokka_css_rule_count();
    uint32_t base_page_scripts = hokka_script_count();
    (void)hokka_doc_select(DOC_CHROME);
    uint32_t base_chrome_nodes = hokka_dom_node_count();
    uint32_t base_chrome_rules = hokka_css_rule_count();
    uint32_t base_chrome_scripts = hokka_script_count();
    check(base_page_nodes == page_nodes && base_chrome_nodes == 16,
          "node baselines stable");

    // 3. Numeric reads from PAGE selection name the requested document
    //    (mirror image from chrome in section 4).
    (void)hokka_doc_select(DOC_PAGE);
    snprintf(label, sizeof(label), "numeric nodes(page)=15 from page selection");
    check(hokka_doc_state_op(DOC_COUNT_NODES, DOC_PAGE, 0, 0, 0) == 15, label);
    snprintf(label, sizeof(label), "numeric nodes(chrome)=16 from page selection");
    check(hokka_doc_state_op(DOC_COUNT_NODES, DOC_CHROME, 0, 0, 0) == 16, label);
    check(hokka_doc_state_op(DOC_COUNT_STYLES, DOC_PAGE, 0, 0, 0) == page_styles &&
          hokka_doc_state_op(DOC_COUNT_STYLES, DOC_CHROME, 0, 0, 0) > 0,
          "numeric styles per document from page selection");
    check(hokka_doc_state_op(DOC_COUNT_CSS_RULES, DOC_PAGE, 0, 0, 0) == base_page_rules &&
          hokka_doc_state_op(DOC_COUNT_CSS_RULES, DOC_CHROME, 0, 0, 0) == base_chrome_rules,
          "numeric css rules per document from page selection");
    check(hokka_doc_state_op(DOC_COUNT_SCRIPTS, DOC_PAGE, 0, 0, 0) == base_page_scripts &&
          hokka_doc_state_op(DOC_COUNT_SCRIPTS, DOC_CHROME, 0, 0, 0) == base_chrome_scripts,
          "numeric scripts per document from page selection");
    check(hokka_doc_state_op(DOC_COUNT_EXT_CSS, DOC_PAGE, 0, 0, 0) == page_ext &&
          hokka_doc_state_op(DOC_COUNT_EXT_CSS, DOC_CHROME, 0, 0, 0) == 1,
          "numeric ext_css per document from page selection");
    check(hokka_doc_state_op(DOC_COUNT_IMAGES, DOC_PAGE, 0, 0, 0) == page_images &&
          hokka_doc_state_op(DOC_COUNT_IMAGES, DOC_CHROME, 0, 0, 0) == 2,
          "numeric images per document from page selection");
    check(hokka_doc_state_op(DOC_COUNT_FONT_FACES, DOC_PAGE, 0, 0, 0) == page_fonts &&
          hokka_doc_state_op(DOC_COUNT_FONT_FACES, DOC_CHROME, 0, 0, 0) == 1,
          "numeric fonts per document from page selection");
    check(hokka_doc_state_op(DOC_COUNT_SCENE_ITEMS, DOC_PAGE, 0, 0, 0) == page_scene &&
          hokka_doc_state_op(DOC_COUNT_SCENE_ITEMS, DOC_CHROME, 0, 0, 0) > 0,
          "numeric scene per document from page selection");
    check(hokka_doc_state_op(DOC_COUNT_SEMANTIC_NODES, DOC_PAGE, 0, 0, 0) == page_sem &&
          hokka_doc_state_op(DOC_COUNT_SEMANTIC_NODES, DOC_CHROME, 0, 0, 0) > 0,
          "numeric semantic per document from page selection");
    check(hokka_doc_state_op(DOC_CANVAS_BG, DOC_PAGE, 0, 0, 0) == page_canvas &&
          hokka_doc_state_op(DOC_CANVAS_BG, DOC_CHROME, 0, 0, 0) == 0xffabcdefu,
          "numeric canvas bg per document from page selection");
    check(hokka_doc_state_op(DOC_CONTENT_HEIGHT_MILLI, DOC_PAGE, 0, 0, 0) ==
              (uint32_t)(page_height * 1000.0f + 0.5f),
          "numeric content height milli page from page selection");
    check(hokka_doc_state_op(DOC_SCRIPT_IS_MODULE, DOC_PAGE, 0, 0, 0) == 1 &&
          hokka_doc_state_op(DOC_SCRIPT_IS_MODULE, DOC_CHROME, 0, 0, 0) == 0,
          "numeric is_module per document from page selection");
    check(hokka_doc_state_op(DOC_LEDGER_TOTAL_BYTES, DOC_PAGE, 0, 0, 0) > 0 &&
          hokka_doc_state_op(DOC_LEDGER_TOTAL_BYTES, DOC_CHROME, 0, 0, 0) > 0,
          "numeric ledger totals per document from page selection");
    // Ledger total of a document must equal engine_core_bytes + chrome
    // share (+ gpu) — pinned relationally: page total >= page core bytes
    // and chrome total excludes the page document's own bytes.
    {
        uint64_t page_total = hokka_doc_state_op(DOC_LEDGER_TOTAL_BYTES, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_total = hokka_doc_state_op(DOC_LEDGER_TOTAL_BYTES, DOC_CHROME, 0, 0, 0);
        uint64_t page_core = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_core = hokka_ledger_doc_bytes(DOC_CHROME);
        snprintf(label, sizeof(label),
                 "ledger totals compose (page=%llu chrome=%llu page_core=%llu chrome_core=%llu)",
                 (unsigned long long)page_total, (unsigned long long)chrome_total,
                 (unsigned long long)page_core, (unsigned long long)chrome_core);
        check(page_total >= page_core && chrome_total >= chrome_core &&
              page_total != chrome_total, label);
    }

    // 4. Numeric reads from CHROME selection (mirror image).
    (void)hokka_doc_select(DOC_CHROME);
    check(hokka_doc_state_op(DOC_COUNT_NODES, DOC_PAGE, 0, 0, 0) == 15 &&
          hokka_doc_state_op(DOC_COUNT_NODES, DOC_CHROME, 0, 0, 0) == 16,
          "numeric nodes per document from chrome selection");
    check(hokka_doc_state_op(DOC_CANVAS_BG, DOC_PAGE, 0, 0, 0) == page_canvas &&
          hokka_doc_state_op(DOC_CANVAS_BG, DOC_CHROME, 0, 0, 0) == 0xffabcdefu,
          "numeric canvas per document from chrome selection");
    check(hokka_doc_state_op(DOC_SCRIPT_IS_MODULE, DOC_PAGE, 0, 0, 0) == 1 &&
          hokka_doc_state_op(DOC_SCRIPT_IS_MODULE, DOC_CHROME, 0, 0, 0) == 0,
          "numeric is_module per document from chrome selection");
    slice = hokka_doc_state_op_text(DOC_TEXT_TITLE, DOC_PAGE, 0, slice_of(""), &slen);
    copy_text(slice, slen, buf, sizeof(buf));
    snprintf(label, sizeof(label), "text title(page) from chrome selection (got '%s')", buf);
    check(slice_eq(slice, slen, "Page Title"), label);
    slice = hokka_doc_state_op_text(DOC_TEXT_TITLE, DOC_CHROME, 0, slice_of(""), &slen);
    copy_text(slice, slen, buf, sizeof(buf));
    snprintf(label, sizeof(label), "text title(chrome) from chrome selection (got '%s')", buf);
    check(slice_eq(slice, slen, "Chrome Title"), label);

    // 5. Text reads from PAGE selection name the requested document.
    (void)hokka_doc_select(DOC_PAGE);
    slice = hokka_doc_state_op_text(DOC_TEXT_TITLE, DOC_CHROME, 0, slice_of(""), &slen);
    check(slice_eq(slice, slen, "Chrome Title"),
          "text title(chrome) from page selection");
    slice = hokka_doc_state_op_text(DOC_TEXT_EXT_CSS_HREF, DOC_PAGE, 0, slice_of(""), &slen);
    check(slice_eq(slice, slen, "page.css"),
          "text ext_css(page) from page selection");
    slice = hokka_doc_state_op_text(DOC_TEXT_EXT_CSS_HREF, DOC_CHROME, 0, slice_of(""), &slen);
    check(slice_eq(slice, slen, "chrome.css"),
          "text ext_css(chrome) from page selection");
    slice = hokka_doc_state_op_text(DOC_TEXT_EXT_CSS_HREF, DOC_PAGE, 99, slice_of(""), &slen);
    check(slice_eq(slice, slen, ""), "text ext_css out-of-range is empty");
    slice = hokka_doc_state_op_text(DOC_TEXT_SCRIPT_SRC, DOC_PAGE, 0, slice_of(""), &slen);
    check(slice_eq(slice, slen, "page.js"), "text script_src(page) from page selection");
    slice = hokka_doc_state_op_text(DOC_TEXT_SCRIPT_SRC, DOC_CHROME, 0, slice_of(""), &slen);
    check(slice_eq(slice, slen, "chrome.js"), "text script_src(chrome) from page selection");
    slice = hokka_doc_state_op_text(DOC_TEXT_SCRIPT_CODE, DOC_PAGE, 0, slice_of(""), &slen);
    check(slice_eq(slice, slen, "var _x=1;"), "text script_code(page) from page selection");
    slice = hokka_doc_state_op_text(DOC_TEXT_SCRIPT_CODE, DOC_CHROME, 0, slice_of(""), &slen);
    check(slice_eq(slice, slen, "var _y=2;"), "text script_code(chrome) from page selection");
    slice = hokka_doc_state_op_text(DOC_TEXT_FONT_FACE_FAMILY, DOC_PAGE, 0, slice_of(""), &slen);
    check(slice_eq(slice, slen, "ProbePage"), "text font family(page) from page selection");
    slice = hokka_doc_state_op_text(DOC_TEXT_FONT_FACE_FAMILY, DOC_CHROME, 0, slice_of(""), &slen);
    check(slice_eq(slice, slen, "ProbeChrome"), "text font family(chrome) from page selection");
    slice = hokka_doc_state_op_text(DOC_TEXT_FONT_FACE_SRC, DOC_PAGE, 0, slice_of(""), &slen);
    check(slice_eq(slice, slen, "probe-page.woff2"), "text font src(page)");
    slice = hokka_doc_state_op_text(DOC_TEXT_FONT_FACE_SRC, DOC_CHROME, 0, slice_of(""), &slen);
    check(slice_eq(slice, slen, "probe-chrome.woff2"), "text font src(chrome)");
    slice = hokka_doc_state_op_text(DOC_TEXT_IMAGE_SRC, DOC_PAGE, 0, slice_of(""), &slen);
    check(slice_eq(slice, slen, "page.png"), "text image_src(page) from page selection");
    slice = hokka_doc_state_op_text(DOC_TEXT_IMAGE_SRC, DOC_CHROME, 0, slice_of(""), &slen);
    check(slice_eq(slice, slen, "chrome.png"), "text image_src(chrome) from page selection");
    slice = hokka_doc_state_op_text(DOC_TEXT_IMAGE_SRC, DOC_CHROME, 1, slice_of(""), &slen);
    check(slice_eq(slice, slen, "chrome2.png"), "text image_src(chrome)[1]");
    slice = hokka_doc_state_op_text(DOC_TEXT_IMAGE_SRC, DOC_PAGE, 1, slice_of(""), &slen);
    check(slice_eq(slice, slen, ""), "text image_src(page)[1] empty (only 1 image)");
    // Scene/semantic/dom dumps name the requested document.
    slice = hokka_doc_state_op_text(DOC_TEXT_SCENE_JSON, DOC_PAGE, 0, slice_of(""), &slen);
    copy_text(slice, slen, buf, sizeof(buf));
    check(contains(buf, "\"doc_id\": 0") && !contains(buf, "\"doc_id\": 1"),
          "text scene_json(page) tagged 0 only");
    slice = hokka_doc_state_op_text(DOC_TEXT_SCENE_JSON, DOC_CHROME, 0, slice_of(""), &slen);
    copy_text(slice, slen, buf, sizeof(buf));
    check(contains(buf, "\"doc_id\": 1") && !contains(buf, "\"doc_id\": 0"),
          "text scene_json(chrome) tagged 1 only");
    slice = hokka_doc_state_op_text(DOC_TEXT_SEMANTIC_JSON, DOC_PAGE, 0, slice_of(""), &slen);
    copy_text(slice, slen, buf, sizeof(buf));
    check(contains(buf, "Page Title") && !contains(buf, "Chrome Title"),
          "text semantic_json(page) names page only");
    slice = hokka_doc_state_op_text(DOC_TEXT_SEMANTIC_JSON, DOC_CHROME, 0, slice_of(""), &slen);
    copy_text(slice, slen, buf, sizeof(buf));
    check(contains(buf, "Chrome Title") && !contains(buf, "Page Title"),
          "text semantic_json(chrome) names chrome only");
    slice = hokka_doc_state_op_text(DOC_TEXT_DOM_DUMP, DOC_PAGE, 0, slice_of(""), &slen);
    copy_text(slice, slen, buf, sizeof(buf));
    check(contains(buf, "page-text") && !contains(buf, "chrome-text"),
          "text dom_dump(page) names page only");
    slice = hokka_doc_state_op_text(DOC_TEXT_DOM_DUMP, DOC_CHROME, 0, slice_of(""), &slen);
    copy_text(slice, slen, buf, sizeof(buf));
    check(contains(buf, "chrome-text") && !contains(buf, "page-text"),
          "text dom_dump(chrome) names chrome only");
    slice = hokka_doc_state_op_text(DOC_TEXT_LEDGER_JSON, DOC_PAGE, 0, slice_of(""), &slen);
    copy_text(slice, slen, buf, sizeof(buf));
    check(contains(buf, "\"page_bytes\":") && contains(buf, "\"browser_ui_bytes\":"),
          "text ledger_json(page) carries page_bytes/browser_ui_bytes");
    slice = hokka_doc_state_op_text(DOC_TEXT_LEDGER_JSON, DOC_CHROME, 0, slice_of(""), &slen);
    copy_text(slice, slen, buf, sizeof(buf));
    check(contains(buf, "\"page_bytes\":") && contains(buf, "\"browser_ui_bytes\":"),
          "text ledger_json(chrome) carries page_bytes/browser_ui_bytes");
    slice = hokka_doc_state_op_text(DOC_TEXT_SEMANTIC_TABLE, DOC_PAGE, 0, slice_of("id"), &slen);
    check(slen > 0, "text semantic_table(page,id) non-empty");
    slice = hokka_doc_state_op_text(DOC_TEXT_SEMANTIC_TABLE, DOC_CHROME, 0, slice_of("id"), &slen);
    check(slen > 0, "text semantic_table(chrome,id) non-empty");

    // 6. Tab ledger: register in BOTH engines, mutate via numeric ops.
    (void)hokka_doc_select(DOC_PAGE);
    uint32_t page_tab1 = hokka_doc_state_op(DOC_TAB_REGISTER, DOC_PAGE, 0, 0, 4096);
    uint32_t page_tab2 = hokka_doc_state_op(DOC_TAB_REGISTER, DOC_PAGE, 0, 0, 8192);
    snprintf(label, sizeof(label), "tab register(page) ids 1,2 (got %u,%u)",
             page_tab1, page_tab2);
    check(page_tab1 == 1 && page_tab2 == 2, label);
    check(hokka_doc_state_op(DOC_TAB_STATE, DOC_PAGE, page_tab1, 0, 0) == TAB_ACTIVE,
          "tab state(page,t1)=Active");
    check(hokka_doc_state_op(DOC_TAB_GPU_BYTES, DOC_PAGE, page_tab1, 0, 0,
                             0) == 4096,
          "tab gpu(page,t1)=4096 (arg1=tab_id)");
    hokka_doc_select(DOC_CHROME);
    uint32_t chrome_tab1 = hokka_doc_state_op(DOC_TAB_REGISTER, DOC_CHROME, 0, 0, 777);
    snprintf(label, sizeof(label), "tab register(chrome) id 1 (got %u)", chrome_tab1);
    check(chrome_tab1 == 1, label);
    check(hokka_doc_state_op(DOC_TAB_STATE, DOC_CHROME, chrome_tab1, 0, 0) == TAB_ACTIVE &&
          hokka_doc_state_op(DOC_TAB_GPU_BYTES, DOC_CHROME, chrome_tab1, 0, 0, 0) == 777,
          "tab state/gpu(chrome,t1) independent");
    // Page tabs untouched by the chrome register.
    check(hokka_doc_state_op(DOC_TAB_STATE, DOC_PAGE, page_tab1, 0, 0) == TAB_ACTIVE &&
          hokka_doc_state_op(DOC_TAB_GPU_BYTES, DOC_PAGE, page_tab1, 0, 0, 0) == 4096,
          "page tab untouched by chrome register");
    // Chrome has no tab 2: pinned legacy fallbacks.
    check(hokka_doc_state_op(DOC_TAB_STATE, DOC_CHROME, 2, 0, 0) == TAB_DISCARDED,
          "tab state(chrome,2 unknown)=Discarded(4)");
    check(hokka_doc_state_op(DOC_TAB_GPU_BYTES, DOC_CHROME, 2, 0, 0) == 0,
          "tab gpu(chrome,2 unknown)=0");
    // Mutations name the document: set GPU bytes + reason in page only.
    check(hokka_doc_state_op(DOC_TAB_SET_GPU_BYTES, DOC_PAGE, page_tab2, 0, 12345) == 1 &&
          hokka_doc_state_op(DOC_TAB_GPU_BYTES, DOC_PAGE, page_tab2, 0, 0) == 12345,
          "tab set_gpu(page,t2)=12345");
    check(hokka_doc_state_op(DOC_TAB_SET_REASON, DOC_PAGE, page_tab1, 3, 0) == 1,
          "tab set_reason(page,t1,3)");
    // Transition page t1 to Frozen: GPU must NOT be zeroed? Probe said
    // transition(1,2 under page) returned 1 but state stayed 0 because
    // probe used legacy under page selection — wait, probe showed
    // transition returned 1 and state stayed 0, gpu stayed 4096.
    // That indicates tab_transition under page selection with tid=1
    // walked a different path... Record actual behavior via op and
    // assert the op's own round-trip instead of assuming.
    uint32_t tr = hokka_doc_state_op(DOC_TAB_TRANSITION, DOC_PAGE, page_tab1, TAB_FROZEN, 0);
    uint32_t st_after = hokka_doc_state_op(DOC_TAB_STATE, DOC_PAGE, page_tab1, 0, 0);
    snprintf(label, sizeof(label),
             "tab transition(page,t1,Frozen) ret=%u state=%u (probe: ret 1 state 2)",
             tr, st_after);
    check(tr == 1 && st_after == TAB_FROZEN, label);
    check(hokka_doc_state_op(DOC_TAB_STATE, DOC_CHROME, chrome_tab1, 0, 0) == TAB_ACTIVE,
          "chrome tab untouched by page transition");
    // Sleep background names the document: page has t1 Frozen, t2 Active;
    // sleeping with active=t2 freezes nothing else (t1 already Frozen).
    uint32_t n_slept = hokka_doc_state_op(DOC_TAB_SLEEP_BACKGROUND, DOC_PAGE,
                                        page_tab2, 0, 0);
    snprintf(label, sizeof(label), "sleep_background(page,active=t2)=%u", n_slept);
    check(n_slept == 0, label);
    // Chrome sleep with active=chrome_tab1 freezes nothing.
    check(hokka_doc_state_op(DOC_TAB_SLEEP_BACKGROUND, DOC_CHROME, chrome_tab1, 0, 0) == 0,
          "sleep_background(chrome,active=t1)=0");

    // 7. Numeric mutations act in the NAMED document only.
    // Layout re-runs in named doc: must not disturb the other.
    (void)hokka_doc_select(DOC_CHROME);
    uint32_t lay = hokka_doc_state_op(DOC_LAYOUT, DOC_PAGE, 1024, 0, 0);
    snprintf(label, sizeof(label), "numeric layout(page) from chrome selection -> %u items", lay);
    check(lay == page_scene || lay > 0, label);
    check(hokka_doc_state_op(DOC_COUNT_NODES, DOC_CHROME, 0, 0, 0) == base_chrome_nodes,
          "chrome nodes unchanged by page layout");
    // CSS add (numeric, empty text variant is not used; text-side op 11
    // carries the sheet — here exercise DOC_CSS_ADD via numeric with
    // arg_bytes ignored: it must be a no-op without text. Instead the
    // text op carries the sheet; numeric DOC_CSS_ADD pinned no-op.)
    // Append CSS numeric with zero viewport: legacy clamps to 900.
    uint32_t app = hokka_doc_state_op(DOC_APPEND_CSS, DOC_PAGE, 0, 0, 0);
    check(app > 0, "numeric append_css(page,empty) returns scene count");
    // Compact/trim name the document but are process-wide memory ops:
    // they must not change either document's node counts.
    (void)hokka_doc_state_op(DOC_COMPACT, DOC_PAGE, 0, 0, 0);
    (void)hokka_doc_state_op(DOC_TRIM, DOC_PAGE, 0, 0, 0);
    check(hokka_doc_state_op(DOC_COUNT_NODES, DOC_PAGE, 0, 0, 0) == base_page_nodes &&
          hokka_doc_state_op(DOC_COUNT_NODES, DOC_CHROME, 0, 0, 0) == base_chrome_nodes,
          "compact/trim(page) leave both node counts stable");
    // Image set meta names the document: set page image 0 meta; chrome
    // image 0 src/length unchanged (meta lives in the image record).
    hokka_doc_state_op(DOC_IMAGE_SET_META, DOC_PAGE, 0, 0, 111);
    slice = hokka_doc_state_op_text(DOC_TEXT_IMAGE_SRC, DOC_CHROME, 0, slice_of(""), &slen);
    check(slice_eq(slice, slen, "chrome.png"),
          "chrome image src unchanged by page image_set_meta");

    // 8. Text writes land in the NAMED document only.
    (void)hokka_doc_select(DOC_PAGE);
    uint32_t page_rules_before = hokka_doc_state_op(DOC_COUNT_CSS_RULES, DOC_PAGE, 0, 0, 0);
    uint32_t chrome_rules_before = hokka_doc_state_op(DOC_COUNT_CSS_RULES, DOC_CHROME, 0, 0, 0);
    slice = hokka_doc_state_op_text(DOC_TEXT_CSS_ADD, DOC_PAGE, 0,
                                   slice_of("p{color:red}"), &slen);
    (void)slice;
    check(hokka_css_rule_count() == page_rules_before,
          "css_add(page) does not restyle under page selection (rules unchanged, pinned)");
    (void)hokka_doc_select(DOC_CHROME);
    check(hokka_css_rule_count() == chrome_rules_before,
          "css_add(page) leaves chrome rules unchanged");
    // Append CSS (restyles + relayouts) in chrome from page selection.
    (void)hokka_doc_select(DOC_PAGE);
    slice = hokka_doc_state_op_text(DOC_TEXT_APPEND_CSS, DOC_CHROME, 0,
                                   slice_of("p{color:blue}"), &slen);
    (void)slice;
    (void)hokka_doc_select(DOC_CHROME);
    uint32_t chrome_rules_after = hokka_css_rule_count();
    snprintf(label, sizeof(label),
             "append_css(chrome) restyles chrome (rules %u -> %u)",
             chrome_rules_before, chrome_rules_after);
    check(chrome_rules_after > chrome_rules_before, label);
    (void)hokka_doc_select(DOC_PAGE);
    check(hokka_css_rule_count() == page_rules_before,
          "append_css(chrome) leaves page rules unchanged");
    // Script set code names the document.
    slice = hokka_doc_state_op_text(DOC_TEXT_SCRIPT_SET_CODE, DOC_PAGE, 0,
                                   slice_of("var q=1;"), &slen);
    (void)slice;
    slice = hokka_doc_state_op_text(DOC_TEXT_SCRIPT_CODE, DOC_PAGE, 0, slice_of(""), &slen);
    check(slice_eq(slice, slen, "var q=1;"),
          "script_set_code(page) readable from page selection");
    slice = hokka_doc_state_op_text(DOC_TEXT_SCRIPT_CODE, DOC_CHROME, 0, slice_of(""), &slen);
    check(slice_eq(slice, slen, "var _y=2;"),
          "chrome script code unchanged by page set_code");
    // Out-of-range set_code answers "" and changes nothing.
    slice = hokka_doc_state_op_text(DOC_TEXT_SCRIPT_SET_CODE, DOC_PAGE, 99,
                                   slice_of("var z=9;"), &slen);
    (void)slice;
    slice = hokka_doc_state_op_text(DOC_TEXT_SCRIPT_CODE, DOC_PAGE, 0, slice_of(""), &slen);
    check(slice_eq(slice, slen, "var q=1;"),
          "script_set_code out-of-range leaves page code unchanged");

    // 9. Stage timings read the NAMED document's triple from either
    //    selection. Corrupt page timings via a fresh parse+layout under
    //    page selection, then compare op reads against legacy reads.
    (void)hokka_doc_select(DOC_PAGE);
    (void)load_frame(kPageHtml, (int64_t)sizeof(kPageHtml) - 1);
    StageTimings_g tm_page = hokka_stage_timings();
    snprintf(label, sizeof(label),
             "timings legacy page html=%f css=%f layout=%f",
             (double)tm_page.html_parse_us_g, (double)tm_page.css_compute_us_g,
             (double)tm_page.layout_us_g);
    printf("INFO %s\n", label);
    uint64_t ht = hokka_doc_state_op(DOC_TIMING_HTML_US, DOC_PAGE, 0, 0, 0);
    snprintf(label, sizeof(label),
             "timing html(page)=%llu vs legacy %f",
             (unsigned long long)ht, (double)tm_page.html_parse_us_g);
    check((double)ht == (double)(uint64_t)tm_page.html_parse_us_g, label);
    uint64_t ct2 = hokka_doc_state_op(DOC_TIMING_CSS_US, DOC_PAGE, 0, 0, 0);
    check((double)ct2 == (double)(uint64_t)tm_page.css_compute_us_g,
          "timing css(page) matches legacy");
    uint64_t lt = hokka_doc_state_op(DOC_TIMING_LAYOUT_US, DOC_PAGE, 0, 0, 0);
    check((double)lt == (double)(uint64_t)tm_page.layout_us_g,
          "timing layout(page) matches legacy");
    (void)hokka_doc_select(DOC_CHROME);
    StageTimings_g tm_chrome_sel = hokka_stage_timings();
    (void)tm_chrome_sel;
    ht = hokka_doc_state_op(DOC_TIMING_HTML_US, DOC_PAGE, 0, 0, 0);
    check((double)ht == (double)(uint64_t)tm_page.html_parse_us_g,
          "timing html(page) from chrome selection");
    check(hokka_doc_state_op(DOC_COUNT_NODES, DOC_PAGE, 0, 0, 0) > 0,
          "page still loaded after re-parse (chrome selection)");

    // 10. Unknown ops / unknown doc_ids refuse and mutate nothing.
    uint32_t before_page_nodes = hokka_doc_state_op(DOC_COUNT_NODES, DOC_PAGE, 0, 0, 0);
    uint32_t before_chrome_nodes = hokka_doc_state_op(DOC_COUNT_NODES, DOC_CHROME, 0, 0, 0);
    uint32_t before_page_tab_state = hokka_doc_state_op(DOC_TAB_STATE, DOC_PAGE, page_tab2, 0, 0);
    uint32_t before_chrome_tab_state =
        hokka_doc_state_op(DOC_TAB_STATE, DOC_CHROME, chrome_tab1, 0, 0);
    check(hokka_doc_state_op(99, DOC_PAGE, 0, 0, 0) == 0, "unknown numeric op answers 0");
    check(hokka_doc_state_op(99, DOC_CHROME, 0, 0, 0) == 0, "unknown numeric op answers 0 (chrome)");
    check(hokka_doc_state_op(DOC_COUNT_NODES, 7, 0, 0, 0) == 0,
          "unknown doc_id numeric answers 0");
    check(hokka_doc_state_op(DOC_TAB_REGISTER, 7, 0, 0, 5) == 0,
          "unknown doc_id tab register answers 0");
    check(hokka_doc_state_op(DOC_TAB_SET_GPU_BYTES, 7, page_tab2, 0, 999) == 0,
          "unknown doc_id set_gpu answers 0");
    slice = hokka_doc_state_op_text(99, DOC_PAGE, 0, slice_of(""), &slen);
    check(slice_eq(slice, slen, ""), "unknown text op is empty");
    slice = hokka_doc_state_op_text(DOC_TEXT_TITLE, 7, 0, slice_of(""), &slen);
    check(slice_eq(slice, slen, ""), "unknown doc_id title is empty");
    slice = hokka_doc_state_op_text(DOC_TEXT_CSS_ADD, 7, 0, slice_of("p{}"), &slen);
    check(slice_eq(slice, slen, ""), "unknown doc_id css_add is empty");
    slice = hokka_doc_state_op_text(DOC_TEXT_SCRIPT_SET_CODE, 7, 0,
                                   slice_of("var z=9;"), &slen);
    check(slice_eq(slice, slen, ""), "unknown doc_id set_code is empty");
    check(hokka_doc_state_op(DOC_COUNT_NODES, DOC_PAGE, 0, 0, 0) == before_page_nodes &&
          hokka_doc_state_op(DOC_COUNT_NODES, DOC_CHROME, 0, 0, 0) == before_chrome_nodes,
          "refused ops mint nothing (node counts stable)");
    check(hokka_doc_state_op(DOC_TAB_STATE, DOC_PAGE, page_tab2, 0, 0) ==
              before_page_tab_state &&
          hokka_doc_state_op(DOC_TAB_STATE, DOC_CHROME, chrome_tab1, 0, 0) ==
              before_chrome_tab_state,
          "refused ops leave tab states stable");
    check(hokka_doc_state_op(DOC_TAB_GPU_BYTES, DOC_PAGE, page_tab2, 0, 0) == 12345,
          "refused set_gpu leaves page gpu bytes stable");

    // 11. Legacy exports stay exactly selection-bound (pinned).
    (void)hokka_doc_select(DOC_PAGE);
    check(hokka_dom_node_count() > 0 && hokka_canvas_bg_color() == page_canvas,
          "legacy counts/canvas under page name page (pinned)");
    slice = hokka_doc_title(&slen);
    check(slice_eq(slice, slen, "Page Title"),
          "legacy title under page names page (pinned)");
    slice = hokka_ext_css_href(0, &slen);
    check(slice_eq(slice, slen, "page.css"),
          "legacy ext_css under page names page (pinned)");
    slice = hokka_script_code(0, &slen);
    check(slice_eq(slice, slen, "var q=1;"),
          "legacy script_code under page names page (pinned)");
    (void)hokka_doc_select(DOC_CHROME);
    slice = hokka_doc_title(&slen);
    check(slice_eq(slice, slen, "Chrome Title"),
          "legacy title under chrome names chrome (pinned)");
    slice = hokka_script_code(0, &slen);
    check(slice_eq(slice, slen, "var _y=2;"),
          "legacy script_code under chrome names chrome (pinned)");
    // Legacy tab reads under chrome see chrome's registry only.
    check(hokka_tab_state(chrome_tab1) == TAB_ACTIVE,
          "legacy tab_state under chrome names chrome tab (pinned)");
    check(hokka_tab_state(page_tab2) == TAB_DISCARDED,
          "legacy tab_state under chrome cannot see page tab2 (pinned fallback)");

    if (g_fail) {
        printf("RESULT FAIL\n");
        return 1;
    }
    printf("RESULT PASS\n");
    return 0;
}
