// ============================================================================
// judges/multidoc/canvas_bg_node_route_doc_test.c — the per-document
//                                              canvas-background origin
//                                              node resolves in the
//                                              named document (batch 38)
// ============================================================================
//
// WHY
//   #206 stage 1: batches 31-37 gave the last per-document stamped
//   host scalars and text slices a named-document read
//   (`hokka_doc_mode_op` ops 0-21: quirks / scripting / js_enabled /
//   preferred_dark / semantic_epoch / budget_bytes / the sixteen
//   SandboxLimits ceilings; batch-16 text ops 0-25: title, ext-css
//   hrefs, script src/code, font-face family/src, image src, scene /
//   semantic / ledger JSON, dom + html5lib dumps, the css append and
//   script-set-code writes, semantic table, scene text/font, tab
//   reason, the four DocMeta slices, the armed charset hint). One
//   per-document stamped node handle still has NO named-document
//   read at all:
//   - `Engine.canvas_bg_node` (`u32` dense index, core/types.goose)
//     — the node whose background propagated to the canvas, stamped
//     by `resolve_canvas_background` (core/css.goose, CSS
//     Backgrounds §2.11.2) on every style recompute: the `<html>`
//     element when its background wins, else the `<body>` element
//     when `<html>` is transparent and `<body>` propagates, else
//     `NONE_U32` (default canvas colour, or an `display:none` /
//     `display:contents` `<html>` — neither propagates). Its
//     companion colour `Engine.canvas_bg` already has a routed
//     read (batch-16 numeric op 26, pinned by the batch-16 judge),
//     but the ORIGIN node does not: a trusted host driver composing
//     page+chrome under one selection cannot tell whether the
//     chrome canvas colour came from its `<html>`, from its
//     `<body>`, or from the default — it must switch selection and
//     re-derive the answer from the painted scene, and a colour
//     equal to the default (e.g. an explicit white `<html>`) reads
//     identically to no propagation at all. The handle is one u64
//     and rides the batch-31 numeric multiplex as one new op (no
//     new export, no widening of any pinned op, no signature
//     change):
//       op 22 -> the named document's canvas-background origin as
//                a generational node handle minted in that
//                document (0 when nothing propagated)
//   Ops 0-21 keep their exact batch-31..35 semantics (pinned by
//   the batch-31..35 judges and re-pinned here for ops 0/5). An
//   unknown doc_id answers 0 and an unknown op answers 0; neither
//   mutates either engine (reading the origin writes nothing). No
//   legacy read export exists for this field — only the legacy
//   `hokka_canvas_bg_color` (selection-bound colour) — so nothing
//   changes semantics; the read widens only the trusted C/Rust
//   host surface.
//
// WHAT
//   Loads disjoint documents side by side (page: `<body>`
//   background #112233 propagates; chrome: `<html>` background
//   #445566 wins), then requires, from EITHER selection:
//   - op 22 names the requested document: it answers that
//     document's origin handle exactly (page == its `<body>`
//     handle, chrome == its `<html>` handle, both minted in their
//     own document and resolving there) while the companion
//     batch-16 colour op 26 answers that document's canvas colour;
//   - a document with no propagating background (plain page
//     reloaded) answers 0, and so does a `<html display:none>`
//     document whose `<body>` background must not propagate
//     (CSS Backgrounds §2.11.2), while the other document's origin
//     and colour stand pinned;
//   - `dom_reset` clears the origin: a routed reset of the page
//     answers 0 there while its accounted bytes clip to 0, and the
//     other document's origin and colour stay pinned (mirror image
//     from chrome selection);
//   - unknown doc_id / unknown op answer 0 and mutate nothing
//     (both origins and both node counts pinned across the refusal);
//   - legacy pin: the legacy selection-bound
//     `hokka_canvas_bg_color`, the batch-16 routed colour op 26,
//     and batch-31..37 mode/text ops 0/5/0/25 stand untouched.
//
// WHERE
//   `make multidoc-test` ──builds/runs──▶ this test ──▶ core exports
//
// INVARIANTS
//   - Judge and implementation change in separate commits [M:I10].
//   - Exit 0 = PASS; every failed check prints one line and exits 1.
//
// MONOGRAPH   [M:I10] [M:I9] [M:I1] [M:Y8]
// ============================================================================
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hokka_core.h"

#define DOC_PAGE    0u
#define DOC_CHROME  1u
#define DOC_UNKNOWN 9u

// Batch-18 routed lifecycle ops used here: reset (numeric), charset
// write (text op 2, pinned).
#define LIFE_RESET            0u
#define LIFE_TEXT_SET_CHARSET 2u

// Batch-16 routed node-count + canvas-colour reads (ops 0, 26).
#define DOC_NODE_COUNT 0u
#define DOC_CANVAS_BG  26u

// Batch-31..37 doc-mode ops re-pinned here: 0 quirks, 5 budget_bytes;
// 22 the canvas-background origin node (batch 38).
#define MODE_QUIRKS       0u
#define MODE_BUDGET_BYTES 5u
#define MODE_CANVAS_BG_NODE 22u

// Batch-16..37 text ops: 0 title (re-pinned), 25 charset hint
// (re-pinned).
#define DOC_TEXT_TITLE   0u
#define DOC_TEXT_CHARSET 25u

// The 1 GiB Hokka contract figure stamped in Engine.budget_bytes
// (core/types.goose, [M:0.5.2§6.3]); batch-34 pin.
#define BUDGET_CONTRACT_BYTES 1073741824ULL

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
    sl_u8 slice = { (uint8_t *)text, (int64_t)strlen(text) };
    return slice;
}

// Legacy load of `html` into the selected document (fixture setup only).
static uint32_t legacy_load(const char *html) {
    hokka_doc_reset();
    return hokka_load_html(slice_of(html), 800.0f);
}

// Disjoint fixtures: page propagates its <body> background, chrome
// its <html> background (explicit <html> wins, §2.11.2).
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-canvas</title><style>"
    "body{background:#112233}</style></head><body>"
    "<p id=pagebtn>PageBtn</p></body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-canvas</title><style>"
    "html{background:#445566}</style></head><body>"
    "<p id=chromebtn>ChromeBtn</p></body></html>";
static const char kPlainHtml[] =
    "<!doctype html><html><head><title>plain-canvas</title></head><body>"
    "<p id=plainbtn>PlainBtn</p></body></html>";
static const char kHiddenHtml[] =
    "<!doctype html><html style=\"display:none\"><head><title>hidden</title>"
    "<style>body{background:#112233}</style></head><body>"
    "<p id=hiddenbtn>Hidden</p></body></html>";

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    char label[512];
    int64_t slen = 0;
    const uint8_t *slice = 0;
    uint64_t page_body_h = 0, page_html_h = 0;
    uint64_t chrome_body_h = 0, chrome_html_h = 0;

    // 1. Page and chrome side by side (legacy loads under each
    //    selection — fixture setup). Record each document's own
    //    <html>/<body> handles under its selection, then op 22
    //    names each document's origin from page selection.
    {
        (void)hokka_doc_select(DOC_PAGE);
        check(legacy_load(kPageHtml) > 0, "page loads (setup)");
        page_body_h = hokka_dom_query_selector(slice_of("body"));
        page_html_h = hokka_dom_query_selector(slice_of("html"));
        check(page_body_h != 0 && page_html_h != 0 && page_body_h != page_html_h,
              "page html/body handles resolve (setup)");
        (void)hokka_doc_select(DOC_CHROME);
        check(legacy_load(kChromeHtml) > 0, "chrome loads (setup)");
        chrome_body_h = hokka_dom_query_selector(slice_of("body"));
        chrome_html_h = hokka_dom_query_selector(slice_of("html"));
        check(chrome_body_h != 0 && chrome_html_h != 0 && chrome_body_h != chrome_html_h,
              "chrome html/body handles resolve (setup)");

        (void)hokka_doc_select(DOC_PAGE);
        uint64_t origin = hokka_doc_mode_op(MODE_CANVAS_BG_NODE, DOC_PAGE);
        snprintf(label, sizeof(label),
                 "doc_mode_op(canvas_bg_node, page) is page <body> from page selection");
        check(origin == page_body_h, label);
        origin = hokka_doc_mode_op(MODE_CANVAS_BG_NODE, DOC_CHROME);
        check(origin == chrome_html_h,
              "doc_mode_op(canvas_bg_node, chrome) is chrome <html> from page selection");
        check(hokka_doc_state_op(DOC_CANVAS_BG, DOC_PAGE, 0, 0, 0) == 0xFF112233ULL &&
              hokka_doc_state_op(DOC_CANVAS_BG, DOC_CHROME, 0, 0, 0) == 0xFF445566ULL,
              "routed canvas colours name their documents (pinned op 26)");
    }

    // 2. Mirror image from chrome selection: every origin read
    //    still names each document's own node; repeated reads never
    //    write either engine (both origins and both node counts
    //    pinned across the reads).
    {
        (void)hokka_doc_select(DOC_CHROME);
        uint64_t page_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t page_origin = hokka_doc_mode_op(MODE_CANVAS_BG_NODE, DOC_PAGE);
        uint64_t chrome_origin = hokka_doc_mode_op(MODE_CANVAS_BG_NODE, DOC_CHROME);
        int ok = (page_origin == page_body_h && chrome_origin == chrome_html_h);
        check(ok, "canvas_bg_node op names each document from chrome selection (pinned)");
        check(hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes0 &&
              hokka_doc_mode_op(MODE_CANVAS_BG_NODE, DOC_PAGE) == page_body_h &&
              hokka_doc_mode_op(MODE_CANVAS_BG_NODE, DOC_CHROME) == chrome_html_h,
              "repeated canvas_bg_node reads never mutate either engine");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 3. No propagation answers 0: reload page plain (default
    //    canvas, no origin) and then with <html display:none> (the
    //    <body> background must not propagate, §2.11.2); chrome's
    //    origin and colour stand pinned throughout.
    {
        uint64_t chrome_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        (void)hokka_doc_select(DOC_PAGE);
        check(legacy_load(kPlainHtml) > 0, "plain page loads (setup)");
        check(hokka_doc_mode_op(MODE_CANVAS_BG_NODE, DOC_PAGE) == 0,
              "plain page canvas origin answers 0 (nothing propagated)");
        check(hokka_doc_state_op(DOC_CANVAS_BG, DOC_PAGE, 0, 0, 0) == 0xFFFFFFFFULL,
              "plain page canvas is the default white (pinned op 26)");
        check(legacy_load(kHiddenHtml) >= 0 &&
              hokka_dom_query_selector(slice_of("html")) != 0,
              "hidden-html page loads (setup; <html> resolves, scene may be empty)");
        check(hokka_doc_mode_op(MODE_CANVAS_BG_NODE, DOC_PAGE) == 0,
              "display:none <html> page canvas origin answers 0 (body must not propagate)");
        check(hokka_doc_mode_op(MODE_CANVAS_BG_NODE, DOC_CHROME) == chrome_html_h &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes0,
              "page reloads leave chrome origin and nodes pinned");
        // Restore the propagating page fixture for the legs below.
        check(legacy_load(kPageHtml) > 0, "page fixture restores (setup)");
        page_body_h = hokka_dom_query_selector(slice_of("body"));
        check(hokka_doc_mode_op(MODE_CANVAS_BG_NODE, DOC_PAGE) == page_body_h,
              "restored page origin is its <body> again");
    }

    // 4. `dom_reset` clears the origin: a routed reset of the page
    //    from page selection answers 0 there while its accounted
    //    bytes clip to 0; chrome stands pinned. Mirror image from
    //    chrome selection: a routed reset of chrome answers 0 there,
    //    page's origin standing pinned.
    {
        (void)hokka_doc_select(DOC_PAGE);
        uint64_t chrome_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0);
        check(w == 1, "routed RESET return stays 1 (pinned)");
        check(hokka_doc_mode_op(MODE_CANVAS_BG_NODE, DOC_PAGE) == 0,
              "page canvas origin answers 0 after its routed reset (dom_reset clears it)");
        check(hokka_ledger_doc_bytes(DOC_PAGE) == 0,
              "accounted page bytes clip to 0 after the routed reset (pinned)");
        check(hokka_doc_mode_op(MODE_CANVAS_BG_NODE, DOC_CHROME) == chrome_html_h &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes0,
              "page reset leaves chrome origin and nodes pinned");
    }
    {
        (void)hokka_doc_select(DOC_CHROME);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_CHROME, 0, 0, 0);
        check(w == 1, "routed chrome RESET return stays 1 (pinned)");
        check(hokka_doc_mode_op(MODE_CANVAS_BG_NODE, DOC_CHROME) == 0,
              "chrome canvas origin answers 0 after its routed reset");
        check(hokka_ledger_doc_bytes(DOC_CHROME) == 0,
              "accounted chrome bytes clip to 0 after the routed reset (pinned)");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 5. Unknown doc_id / unknown op answer 0 and mutate nothing
    //    (both origins snapshotted immediately before, node counts
    //    and accounted bytes pinned across the refusal). Rebuild
    //    both fixtures first so the pins are live.
    {
        (void)hokka_doc_select(DOC_PAGE);
        check(legacy_load(kPageHtml) > 0, "page rebuilds (setup)");
        page_body_h = hokka_dom_query_selector(slice_of("body"));
        (void)hokka_doc_select(DOC_CHROME);
        check(legacy_load(kChromeHtml) > 0, "chrome rebuilds (setup)");
        chrome_html_h = hokka_dom_query_selector(slice_of("html"));
        (void)hokka_doc_select(DOC_PAGE);

        uint64_t page_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t page_bytes = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes = hokka_ledger_doc_bytes(DOC_CHROME);
        check(hokka_doc_mode_op(MODE_CANVAS_BG_NODE, DOC_UNKNOWN) == 0,
              "doc_mode_op(canvas_bg_node) with unknown doc_id answers 0");
        int unknown_op_zero =
            hokka_doc_mode_op(99, DOC_PAGE) == 0 &&
            hokka_doc_mode_op(99, DOC_CHROME) == 0;
        check(unknown_op_zero, "doc_mode_op with unknown op answers 0");
        check(hokka_doc_mode_op(MODE_CANVAS_BG_NODE, DOC_PAGE) == page_body_h &&
              hokka_doc_mode_op(MODE_CANVAS_BG_NODE, DOC_CHROME) == chrome_html_h &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes,
              "unknown-doc/op canvas_bg_node reads mutate no origin, nodes or bytes");
    }

    // 6. Legacy pin: the legacy selection-bound canvas colour, the
    //    batch-16 routed colour, and batch-31..37 mode/text ops
    //    stand untouched on both documents.
    {
        (void)hokka_doc_select(DOC_PAGE);
        check(hokka_canvas_bg_color() == 0xFF112233u,
              "legacy canvas colour under page names page (pinned)");
        slice = hokka_doc_title(&slen);
        check(slice_eq(slice, slen, "page-canvas"),
              "legacy title under page names page (pinned)");
        (void)hokka_doc_lifecycle_op_text(
            LIFE_TEXT_SET_CHARSET, DOC_PAGE, 0, 0, slice_of("windows-1254"), &slen);
        slice = hokka_doc_state_op_text(DOC_TEXT_CHARSET, DOC_PAGE, 0, slice_of(""), &slen);
        int charset_ok = slice_eq(slice, slen, "windows-1254");
        slice = hokka_doc_state_op_text(DOC_TEXT_CHARSET, DOC_CHROME, 0, slice_of(""), &slen);
        charset_ok = charset_ok && slice_eq(slice, slen, "");
        check(charset_ok && hokka_doc_mode_op(MODE_QUIRKS, DOC_PAGE) == 0 &&
              hokka_doc_mode_op(MODE_BUDGET_BYTES, DOC_PAGE) == BUDGET_CONTRACT_BYTES &&
              hokka_doc_mode_op(MODE_QUIRKS, DOC_CHROME) == 0 &&
              hokka_doc_mode_op(MODE_BUDGET_BYTES, DOC_CHROME) == BUDGET_CONTRACT_BYTES &&
              hokka_doc_state_op(DOC_CANVAS_BG, DOC_CHROME, 0, 0, 0) == 0xFF445566ULL,
              "legacy/batch-16..37 colour, charset and mode ops stand untouched (pinned)");
        (void)hokka_doc_select(DOC_CHROME);
        check(hokka_canvas_bg_color() == 0xFF445566u,
              "legacy canvas colour under chrome names chrome (pinned)");
        slice = hokka_doc_state_op_text(DOC_TEXT_TITLE, DOC_PAGE, 0, slice_of(""), &slen);
        check(slice_eq(slice, slen, "page-canvas"),
              "routed title names page from chrome selection (pinned)");
        (void)hokka_doc_select(DOC_PAGE);
    }

    if (g_fail) {
        printf("RESULT FAIL\n");
        return 1;
    }
    printf("RESULT PASS\n");
    return 0;
}
