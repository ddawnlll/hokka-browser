// ============================================================================
// judges/multidoc/node_read_doc_test.c — node reads resolve in their document
// ============================================================================
//
// WHY
//   #206 stage 1: batch 9 routed `hokka_dom_node_info` to the engine the
//   handle's document tag names, but the read-side handle queries beside
//   it still trust the `doc_cur` selection: `hokka_dom_get_text`,
//   `hokka_dom_get_attr`, `hokka_dom_tag_name`, `hokka_dom_is_alive` and
//   `hokka_dom_attr_at` resolve the handle only in the selected engine.
//   A host record (DevTools inspection, `hk_js_tag_name` /
//   `hk_js_get_text` / `hk_js_get_attr` / `hk_js_attr_at` /
//   `hk_js_is_alive` for a script in either realm) that carries a page
//   handle across a chrome selection therefore reads ""/0 — or, on a
//   coincidental slot match, the *other* document's node: the same
//   defect batch 9 fixed for node_info, one layer over. Handles already
//   name their engine in the top bit (batch 7), so the reads can route
//   the same way `hokka_dom_node_info` does.
//
// WHAT
//   Loads a page and a chrome document side by side, captures handles and
//   their in-selection answers (tag name, text content, attribute name
//   and value, get-by-name), then selects the OTHER document and requires
//   the identical answers for the captured handles: page nodes read as
//   page nodes from chrome selection and chrome nodes as chrome nodes
//   from page selection. A cross-document read must never return the
//   other document's bytes. Also pins: a null handle still reports
//   empty/0, and `hokka_dom_is_alive` still reports 0 for a destroyed
//   (stale) handle from either selection.
//
// WHERE
//   `make multidoc-test` ──builds/runs──▶ this test ──▶ core exports
//
// INVARIANTS
//   - Judge and implementation change in separate commits [M:I10].
//   - Exit 0 = PASS; every failed check prints one line and exits 1.
//
// MONOGRAPH   [M:I10] [M:I9] [M:I1] [M:HANDLE]
// ============================================================================
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hokka_core.h"

#define DOC_PAGE   0u
#define DOC_CHROME 1u

static int g_fail = 0;

// Records one failed check.
static void check(int ok, const char *what) {
    if (!ok) { printf("FAIL %s\n", what); g_fail = 1; }
}

// Copies a core text slice into a NUL-terminated buffer ("" when empty).
// `len` is a byte length, not a NUL-terminated C string: the slice may
// contain no terminator, so copy exactly `len` bytes and terminate.
// Callers must read the slice first and pass the settled length: the
// length argument is read before the callee writes it (C does not
// sequence argument evaluations), so
// `copy_text(hokka_dom_tag_name(h, &len), len, ...)` would copy with
// the stale length. Host callers use two statements for this reason
// (`host/js_prims.c`, `judges/memory_panel`).
static void copy_text(const uint8_t *ptr, int64_t len, char *out, size_t out_size) {
    size_t count = 0;
    if (ptr && len > 0) {
        count = (size_t)len;
        if (count >= out_size) count = out_size - 1;
        memcpy(out, ptr, count);
    }
    out[count] = '\0';
}

// True when the core slice equals `want` exactly.
static int slice_eq(const uint8_t *ptr, int64_t len, const char *want) {
    size_t want_len = strlen(want);
    if (len < 0 || (uint64_t)len != want_len) return 0;
    if (want_len == 0) return 1;
    return ptr && memcmp(ptr, want, want_len) == 0;
}

// Loads `html` into the selected document at a 1024 px viewport.
static uint32_t load_frame(const char *html, int64_t len) {
    hokka_doc_reset();
    sl_u8 text = { (uint8_t *)html, len };
    return hokka_load_html(text, 1024.0f);
}

static const char kChromeHtml[] =
    "<!doctype html><html><head><style>"
    "body{margin:0;font:13px sans-serif;background:#202124;color:#e8eaed}"
    "nav{display:flex;gap:8px;padding:6px}button{padding:2px 8px}"
    "</style></head><body><nav><button id=back>Back</button>"
    "<button id=fwd>Forward</button><input id=addr value=\"hokka://chrome\">"
    "<span id=tab>Tab 1</span></nav></body></html>";

// Requires the five read-side queries to still describe `handle` as the
// captured answers say, whichever document is selected now:
//   - tag name, text content and attribute `attr_name` = `attr_value`
//   - attribute at index 0 = (`attr0_name`, `attr0_value`)
//   - the handle is alive
// `what` prefixes every failure so one FAIL line names the broken leg.
static void check_reads(uint64_t handle, const char *tag, const char *text,
                        const char *attr_name, const char *attr_value,
                        const char *attr0_name, const char *attr0_value,
                        const char *what) {
    char label[256];
    int64_t len = 0;
    const uint8_t *slice;

    snprintf(label, sizeof(label), "%s: is_alive", what);
    check(handle != 0 && hokka_dom_is_alive(handle) == 1, label);

    // Each slice is read in its own statement before its length is
    // compared: `slice_eq(hokka_dom_tag_name(h, &len), len, ...)` would
    // compare with the stale length for the same reason copy_text
    // documents above.
    snprintf(label, sizeof(label), "%s: tag_name", what);
    slice = hokka_dom_tag_name(handle, &len);
    check(slice_eq(slice, len, tag), label);

    snprintf(label, sizeof(label), "%s: get_text", what);
    slice = hokka_dom_get_text(handle, &len);
    check(slice_eq(slice, len, text), label);

    snprintf(label, sizeof(label), "%s: get_attr(%s)", what, attr_name);
    slice = hokka_dom_get_attr(handle, (sl_u8){ (uint8_t *)attr_name,
                          (int64_t)strlen(attr_name) }, &len);
    check(slice_eq(slice, len, attr_value), label);

    snprintf(label, sizeof(label), "%s: attr_at op0 idx0", what);
    slice = hokka_dom_attr_at(0, handle, 0, &len);
    check(slice_eq(slice, len, attr0_name), label);

    snprintf(label, sizeof(label), "%s: attr_at op1 idx0", what);
    slice = hokka_dom_attr_at(1, handle, 0, &len);
    check(slice_eq(slice, len, attr0_value), label);
}

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";

    FILE *page_file = fopen(page_path, "rb");
    if (!page_file) { fprintf(stderr, "missing %s\n", page_path); return 2; }
    fseek(page_file, 0, SEEK_END);
    long page_len = ftell(page_file);
    fseek(page_file, 0, SEEK_SET);
    char *page_html = (char *)malloc((size_t)page_len);
    if (!page_html || fread(page_html, 1, (size_t)page_len, page_file) != (size_t)page_len) {
        fclose(page_file); return 2;
    }
    fclose(page_file);

    // 1. Page alone: capture the page root's in-selection answers. The
    //    document root reports the generic tag "elem" (tag_name's
    //    fallback for a non-element root); that is the answer pinned
    //    across selections below, never the other document's bytes.
    check(load_frame(page_html, page_len) > 0, "page renders");
    uint64_t page_root = hokka_dom_doc_root();
    check(page_root != 0, "page root resolves");
    check(hokka_dom_node_doc_id(page_root) == DOC_PAGE, "page root names the page");

    char page_tag[64], page_text[128];
    int64_t len = 0;
    const uint8_t *slice = hokka_dom_tag_name(page_root, &len);
    copy_text(slice, len, page_tag, sizeof(page_tag));
    slice = hokka_dom_get_text(page_root, &len);
    copy_text(slice, len, page_text, sizeof(page_text));
    check(strcmp(page_tag, "elem") == 0, "page root tag captured");
    check(strcmp(page_text, "hokka://chrome") != 0,
          "page root text is not the chrome address");

    uint64_t page_title = hokka_dom_query_selector((sl_u8){ (uint8_t *)"title", 5 });
    check(page_title != 0, "page finds its title element");
    char page_title_text[128];
    slice = hokka_dom_get_text(page_title, &len);
    copy_text(slice, len, page_title_text, sizeof(page_title_text));
    check(page_title_text[0] != '\0', "page title text captured");
    check(strcmp(page_title_text, "hokka://chrome") != 0,
          "page title text is not the chrome address");

    // 2. Chrome next to it: capture #addr's answers in chrome selection.
    check(hokka_doc_select(DOC_CHROME) == DOC_PAGE, "select chrome returns previous doc");
    check(load_frame(kChromeHtml, (int64_t)sizeof(kChromeHtml) - 1) > 0, "chrome renders");
    uint64_t chrome_addr = hokka_dom_get_by_id((sl_u8){ (uint8_t *)"addr", 4 });
    check(chrome_addr != 0, "chrome finds its own #addr");
    check(hokka_dom_node_doc_id(chrome_addr) == DOC_CHROME, "chrome #addr names chrome");

    char chrome_tag[64], chrome_text[128], chrome_addr_value[128];
    char chrome_attr0_name[64], chrome_attr0_value[128];
    slice = hokka_dom_tag_name(chrome_addr, &len);
    copy_text(slice, len, chrome_tag, sizeof(chrome_tag));
    slice = hokka_dom_get_text(chrome_addr, &len);
    copy_text(slice, len, chrome_text, sizeof(chrome_text));
    slice = hokka_dom_attr_at(0, chrome_addr, 0, &len);
    copy_text(slice, len, chrome_attr0_name, sizeof(chrome_attr0_name));
    slice = hokka_dom_attr_at(1, chrome_addr, 0, &len);
    copy_text(slice, len, chrome_attr0_value, sizeof(chrome_attr0_value));
    slice = hokka_dom_get_attr(chrome_addr, (sl_u8){ (uint8_t *)"value", 5 }, &len);
    copy_text(slice, len, chrome_addr_value, sizeof(chrome_addr_value));
    check(strcmp(chrome_tag, "input") == 0, "chrome #addr tag captured");
    check(strcmp(chrome_addr_value, "hokka://chrome") == 0,
          "chrome #addr value captured");

    // 3. Discriminating legs, baseline: each document reads correctly in
    //    its own selection (chrome is selected now).
    check_reads(chrome_addr, chrome_tag, chrome_text, "value", chrome_addr_value,
                chrome_attr0_name, chrome_attr0_value,
                "chrome #addr in chrome selection");
    check(hokka_dom_is_alive(page_root) == 1,
          "page root alive from chrome selection");

    // 4. Discriminating legs: reads follow the handle, not the selection.
    //    Pre-fix these resolve only in the selected engine, so the
    //    unselected document's reads come back empty (or the other
    //    document's bytes on a slot match).
    slice = hokka_dom_tag_name(page_root, &len);
    check(slice_eq(slice, len, page_tag),
          "page root tag readable from chrome selection");
    slice = hokka_dom_get_text(page_title, &len);
    check(slice_eq(slice, len, page_title_text),
          "page title text readable from chrome selection");

    check(hokka_doc_select(DOC_PAGE) == DOC_CHROME, "select page returns previous doc");
    check_reads(chrome_addr, chrome_tag, chrome_text, "value", chrome_addr_value,
                chrome_attr0_name, chrome_attr0_value,
                "chrome #addr from page selection");
    slice = hokka_dom_get_text(page_title, &len);
    check(slice_eq(slice, len, page_title_text),
          "page title text readable from page selection");

    // 5. Null and stale handles stay empty/0 from either selection: a
    //    destroyed handle must not resurrect bytes from the other
    //    document. The doomed node is created (and destroyed) detached
    //    in the page, then read from chrome selection.
    check(hokka_dom_is_alive(0) == 0, "null handle not alive from page selection");
    slice = hokka_dom_get_text(0, &len);
    check(slice_eq(slice, len, ""), "null handle text empty from page selection");
    slice = hokka_dom_tag_name(0, &len);
    check(slice_eq(slice, len, ""), "null handle tag empty from page selection");
    uint64_t doomed = hokka_dom_create_by_name((sl_u8){ (uint8_t *)"div", 3 });
    check(doomed != 0, "page creates a detached node");
    check(hokka_dom_destroy(doomed) == 1, "page destroys the detached node");
    check(hokka_dom_is_alive(doomed) == 0, "destroyed handle not alive from page selection");
    slice = hokka_dom_get_text(doomed, &len);
    check(slice_eq(slice, len, ""),
          "destroyed handle text empty from page selection");

    hokka_doc_select(DOC_CHROME);
    check(hokka_dom_is_alive(0) == 0, "null handle not alive from chrome selection");
    check(hokka_dom_is_alive(doomed) == 0, "destroyed handle not alive from chrome selection");
    slice = hokka_dom_get_text(doomed, &len);
    check(slice_eq(slice, len, ""),
          "destroyed handle text empty from chrome selection");
    slice = hokka_dom_tag_name(page_root, &len);
    check(slice_eq(slice, len, page_tag),
          "page root tag readable from chrome selection after destroy leg");

    free(page_html);
    if (g_fail) return 1;
    printf("node_read_doc (#206) PASS: node reads resolve in the handle's owning document, selection-independent\n");
    return 0;
}
